/* Mesin virtual bahasa Nusantara — implementasi dari nol.
 * Menjalankan bytecode .nbc persis SPESIFIKASI.md.
 * Tanpa header libc: fungsi pustaka yang dipakai dideklarasikan
 * sendiri di bawah (tersedia di libc Linux maupun bionic Android).
 */

#include "vm.h"

/* --- deklarasi fungsi pustaka (tanpa header) --- */
typedef __SIZE_TYPE__ nus_size_t;
void *malloc(nus_size_t ukuran);
void *realloc(void *p, nus_size_t ukuran);
void free(void *p);
void *memcpy(void *tujuan, const void *sumber, nus_size_t n);
void *memset(void *tujuan, int nilai, nus_size_t n);
nus_size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int snprintf(char *buf, nus_size_t ukuran, const char *format, ...);
double strtod(const char *s, char **akhir);
double pow(double x, double y);
double sqrt(double x);
double sin(double x);
double cos(double x);
double floor(double x);
double fabs(double x);
double fmod(double x, double y);
double log(double x);
double exp(double x);
double tan(double x);
/* Berkas/folder/waktu (stdio + POSIX, tersedia di libc Linux dan
 * bionic Android). Jalur relatif terhadap folder kerja proses;
 * jalur mutlak diberikan host (mis. folder_aplikasi di Android). */
void *fopen(const char *jalur, const char *mode);
nus_size_t fread(void *buf, nus_size_t ukuran, nus_size_t jumlah, void *f);
nus_size_t fwrite(const void *buf, nus_size_t ukuran, nus_size_t jumlah,
                  void *f);
int fclose(void *f);
int fseeko(void *f, long long offset, int asal);
long long ftello(void *f);
int access(const char *jalur, int mode);
int unlink(const char *jalur);
int mkdir(const char *jalur, unsigned int mode);
int open(const char *jalur, int bendera, ...);
int close(int fd);
long syscall(long nomor, ...);
long long time(void *t);

/* --- objek berhitung rujukan --- */
typedef struct {
    int rujukan;
    int panjang;
    char data[1]; /* teks, selalu diakhiri NUL */
} ObjTeks;

typedef struct {
    int rujukan;
    int panjang;
    int kapasitas;
    NusValue *isi;
} ObjDaftar;

/* Lingkup leksikal untuk closure: variabel fungsi yang bisa
 * ditangkap fungsi bersarang dan hidup sesudah fungsi luar kembali.
 * Berhitung rujukan; lingkaran rujukan (fungsi bersarang rekursif
 * menangkap lingkupnya sendiri) dibersihkan paksa saat VM dihancurkan
 * lewat daftar semua lingkup milik VM. */
typedef struct Variabel {
    const char *nama; /* dipinjam dari konstanta/parameter */
    NusValue nilai;
    struct Variabel *berikut;
} Variabel;

typedef struct Lingkup {
    int rujukan;
    Variabel *var;
    struct Lingkup *induk;
    NusVM *pemilik;
    struct Lingkup *berikut_daftar;
    int dipaksa;
} Lingkup;

typedef struct EntriKamus {
    char *kunci;
    NusValue nilai;
    struct EntriKamus *berikut;
} EntriKamus;

typedef struct {
    int rujukan;
    int panjang;
    EntriKamus *kepala;
    EntriKamus *ekor;
} ObjKamus;

typedef struct {
    int rujukan;
    char *nama;
    NusValue induk;   /* kelas induk atau kosong */
    NusValue metode;  /* kamus nama -> closure */
    NusValue bidang;  /* kamus nama -> nilai bawaan */
} ObjKelas;

typedef struct {
    int rujukan;
    NusValue kelas;
    NusValue bidang;  /* kamus */
} ObjObjek;

typedef struct {
    int rujukan;
    int fungsi;
    Lingkup *lingkup;
    NusValue terikat; /* objek `ini` untuk metode terikat */
    int ada_terikat;
} ObjClosure;

static void lingkup_lepas(Lingkup *l);

static char *salin_teks_c(const char *s, unsigned int panjang) {
    char *hasil = (char *)malloc(panjang + 1);
    if (!hasil) return NULL;
    memcpy(hasil, s, panjang);
    hasil[panjang] = 0;
    return hasil;
}

NusValue nus_kosong(void) {
    NusValue v; v.jenis = NUS_KOSONG; v.angka = 0; v.objek = NULL; return v;
}
NusValue nus_angka(double x) {
    NusValue v; v.jenis = NUS_ANGKA; v.angka = x; v.objek = NULL; return v;
}
NusValue nus_benar_salah(int benar) {
    NusValue v; v.jenis = NUS_BENAR_SALAH; v.angka = benar ? 1 : 0;
    v.objek = NULL; return v;
}
NusValue nus_teks_panjang(const char *s, unsigned int panjang) {
    ObjTeks *o = (ObjTeks *)malloc(sizeof(ObjTeks) + panjang);
    NusValue v;
    if (!o) return nus_kosong();
    o->rujukan = 1;
    o->panjang = (int)panjang;
    memcpy(o->data, s, panjang);
    o->data[panjang] = 0;
    v.jenis = NUS_TEKS; v.angka = 0; v.objek = o;
    return v;
}
NusValue nus_teks(const char *s) {
    if (!s) s = "";
    return nus_teks_panjang(s, (unsigned int)strlen(s));
}
NusValue nus_daftar_baru(void) {
    ObjDaftar *o = (ObjDaftar *)malloc(sizeof(ObjDaftar));
    NusValue v;
    if (!o) return nus_kosong();
    o->rujukan = 1; o->panjang = 0; o->kapasitas = 0; o->isi = NULL;
    v.jenis = NUS_DAFTAR; v.angka = 0; v.objek = o;
    return v;
}

NusValue nus_nilai_salin(NusValue v) {
    if (!v.objek) return v;
    switch (v.jenis) {
    case NUS_TEKS: ((ObjTeks *)v.objek)->rujukan++; break;
    case NUS_DAFTAR: ((ObjDaftar *)v.objek)->rujukan++; break;
    case NUS_KAMUS: ((ObjKamus *)v.objek)->rujukan++; break;
    case NUS_KELAS: ((ObjKelas *)v.objek)->rujukan++; break;
    case NUS_OBJEK: ((ObjObjek *)v.objek)->rujukan++; break;
    case NUS_CLOSURE: ((ObjClosure *)v.objek)->rujukan++; break;
    default: break;
    }
    return v;
}

void nus_nilai_lepas(NusValue v) {
    if (!v.objek) return;
    if (v.jenis == NUS_TEKS) {
        ObjTeks *o = (ObjTeks *)v.objek;
        if (--o->rujukan <= 0) free(o);
    } else if (v.jenis == NUS_DAFTAR) {
        ObjDaftar *o = (ObjDaftar *)v.objek;
        if (--o->rujukan <= 0) {
            int i;
            for (i = 0; i < o->panjang; i++) nus_nilai_lepas(o->isi[i]);
            free(o->isi);
            free(o);
        }
    } else if (v.jenis == NUS_KAMUS) {
        ObjKamus *o = (ObjKamus *)v.objek;
        if (--o->rujukan <= 0) {
            EntriKamus *e = o->kepala;
            while (e) {
                EntriKamus *berikut = e->berikut;
                free(e->kunci);
                nus_nilai_lepas(e->nilai);
                free(e);
                e = berikut;
            }
            free(o);
        }
    } else if (v.jenis == NUS_KELAS) {
        ObjKelas *o = (ObjKelas *)v.objek;
        if (--o->rujukan <= 0) {
            free(o->nama);
            nus_nilai_lepas(o->induk);
            nus_nilai_lepas(o->metode);
            nus_nilai_lepas(o->bidang);
            free(o);
        }
    } else if (v.jenis == NUS_OBJEK) {
        ObjObjek *o = (ObjObjek *)v.objek;
        if (--o->rujukan <= 0) {
            nus_nilai_lepas(o->kelas);
            nus_nilai_lepas(o->bidang);
            free(o);
        }
    } else if (v.jenis == NUS_CLOSURE) {
        ObjClosure *o = (ObjClosure *)v.objek;
        if (--o->rujukan <= 0) {
            lingkup_lepas(o->lingkup);
            if (o->ada_terikat) nus_nilai_lepas(o->terikat);
            free(o);
        }
    }
}

static int daftar_tambah(ObjDaftar *o, NusValue v) {
    if (o->panjang >= o->kapasitas) {
        int kap = o->kapasitas ? o->kapasitas * 2 : 8;
        NusValue *baru = (NusValue *)realloc(o->isi,
                                             sizeof(NusValue) * (unsigned long)kap);
        if (!baru) return 0;
        o->isi = baru;
        o->kapasitas = kap;
    }
    o->isi[o->panjang++] = nus_nilai_salin(v);
    return 1;
}

int nus_daftar_tambah(NusValue daftar, NusValue nilai) {
    if (daftar.jenis != NUS_DAFTAR || !daftar.objek) return 0;
    return daftar_tambah((ObjDaftar *)daftar.objek, nilai);
}

double nus_ke_angka(NusValue v) {
    if (v.jenis == NUS_ANGKA || v.jenis == NUS_BENAR_SALAH) return v.angka;
    if (v.jenis == NUS_TEKS && v.objek)
        return strtod(((ObjTeks *)v.objek)->data, NULL);
    return 0;
}
const char *nus_ke_teks(NusValue v) {
    if (v.jenis == NUS_TEKS && v.objek) return ((ObjTeks *)v.objek)->data;
    return NULL;
}
int nus_daftar_panjang(NusValue v) {
    if (v.jenis == NUS_DAFTAR && v.objek) return ((ObjDaftar *)v.objek)->panjang;
    return 0;
}
NusValue nus_daftar_ambil(NusValue v, int indeks) {
    ObjDaftar *o;
    if (v.jenis != NUS_DAFTAR || !v.objek) return nus_kosong();
    o = (ObjDaftar *)v.objek;
    if (indeks < 0 || indeks >= o->panjang) return nus_kosong();
    return o->isi[indeks];
}


/* --- kamus, kelas, objek, closure (v2) --- */
static NusValue kamus_baru(void) {
    ObjKamus *o = (ObjKamus *)malloc(sizeof(ObjKamus));
    NusValue v;
    if (!o) return nus_kosong();
    o->rujukan = 1; o->panjang = 0; o->kepala = NULL; o->ekor = NULL;
    v.jenis = NUS_KAMUS; v.angka = 0; v.objek = o;
    return v;
}
static EntriKamus *kamus_cari(ObjKamus *o, const char *kunci) {
    EntriKamus *e;
    if (!o || !kunci) return NULL;
    for (e = o->kepala; e; e = e->berikut)
        if (strcmp(e->kunci, kunci) == 0) return e;
    return NULL;
}
static void kamus_atur(NusValue kamus, const char *kunci, NusValue nilai) {
    ObjKamus *o;
    EntriKamus *e;
    if (kamus.jenis != NUS_KAMUS || !kamus.objek || !kunci) return;
    o = (ObjKamus *)kamus.objek;
    e = kamus_cari(o, kunci);
    if (e) {
        nus_nilai_lepas(e->nilai);
        e->nilai = nus_nilai_salin(nilai);
        return;
    }
    e = (EntriKamus *)malloc(sizeof(EntriKamus));
    if (!e) return;
    e->kunci = salin_teks_c(kunci, (unsigned int)strlen(kunci));
    e->nilai = nus_nilai_salin(nilai);
    e->berikut = NULL;
    if (o->ekor) o->ekor->berikut = e;
    else o->kepala = e;
    o->ekor = e;
    o->panjang++;
}
static int kamus_hapus(NusValue kamus, const char *kunci) {
    ObjKamus *o;
    EntriKamus *e, *sebelum = NULL;
    if (kamus.jenis != NUS_KAMUS || !kamus.objek || !kunci) return 0;
    o = (ObjKamus *)kamus.objek;
    for (e = o->kepala; e; e = e->berikut) {
        if (strcmp(e->kunci, kunci) == 0) {
            if (sebelum) sebelum->berikut = e->berikut;
            else o->kepala = e->berikut;
            if (o->ekor == e) o->ekor = sebelum;
            free(e->kunci);
            nus_nilai_lepas(e->nilai);
            free(e);
            o->panjang--;
            return 1;
        }
        sebelum = e;
    }
    return 0;
}
static NusValue salin_dalam(NusValue v) {
    int i;
    if (v.jenis == NUS_DAFTAR && v.objek) {
        ObjDaftar *o = (ObjDaftar *)v.objek;
        NusValue hasil = nus_daftar_baru();
        if (hasil.jenis == NUS_DAFTAR)
            for (i = 0; i < o->panjang; i++) {
                NusValue salinan = salin_dalam(o->isi[i]);
                daftar_tambah((ObjDaftar *)hasil.objek, salinan);
                nus_nilai_lepas(salinan);
            }
        return hasil;
    }
    if (v.jenis == NUS_KAMUS && v.objek) {
        ObjKamus *o = (ObjKamus *)v.objek;
        EntriKamus *e;
        NusValue hasil = kamus_baru();
        for (e = o->kepala; e; e = e->berikut) {
            NusValue salinan = salin_dalam(e->nilai);
            kamus_atur(hasil, e->kunci, salinan);
            nus_nilai_lepas(salinan);
        }
        return hasil;
    }
    return nus_nilai_salin(v);
}
static NusValue closure_baru(int fungsi, Lingkup *lingkup,
                             NusValue terikat, int ada_terikat);
static NusValue cari_metode(NusValue kelas, const char *nama) {
    while (kelas.jenis == NUS_KELAS && kelas.objek) {
        ObjKelas *k = (ObjKelas *)kelas.objek;
        EntriKamus *e = (k->metode.jenis == NUS_KAMUS && k->metode.objek)
            ? kamus_cari((ObjKamus *)k->metode.objek, nama) : NULL;
        if (e) return e->nilai; /* dipinjamkan */
        kelas = k->induk;
    }
    return nus_kosong();
}
static NusValue ambil_atribut(NusValue objek, const char *nama) {
    if (objek.jenis == NUS_OBJEK && objek.objek) {
        ObjObjek *o = (ObjObjek *)objek.objek;
        EntriKamus *e = (o->bidang.jenis == NUS_KAMUS && o->bidang.objek)
            ? kamus_cari((ObjKamus *)o->bidang.objek, nama) : NULL;
        NusValue metode;
        if (e) return nus_nilai_salin(e->nilai);
        metode = cari_metode(o->kelas, nama);
        if (metode.jenis == NUS_CLOSURE && metode.objek) {
            ObjClosure *c = (ObjClosure *)metode.objek;
            return closure_baru(c->fungsi, c->lingkup, objek, 1);
        }
        return nus_kosong();
    }
    if (objek.jenis == NUS_KAMUS && objek.objek) {
        EntriKamus *e = kamus_cari((ObjKamus *)objek.objek, nama);
        return e ? nus_nilai_salin(e->nilai) : nus_kosong();
    }
    if (objek.jenis == NUS_KELAS) {
        NusValue metode = cari_metode(objek, nama);
        return nus_nilai_salin(metode);
    }
    return nus_kosong();
}
static void atur_atribut(NusValue objek, const char *nama, NusValue nilai) {
    if (objek.jenis == NUS_OBJEK && objek.objek)
        kamus_atur(((ObjObjek *)objek.objek)->bidang, nama, nilai);
    else if (objek.jenis == NUS_KAMUS)
        kamus_atur(objek, nama, nilai);
}

/* --- penyangga teks tumbuh untuk teks()/cetak --- */
typedef struct { char *data; unsigned int panjang; unsigned int kapasitas; } Penyangga;

static void penyangga_tambah(Penyangga *p, const char *s, unsigned int n) {
    if (p->panjang + n + 1 > p->kapasitas) {
        unsigned int kap = p->kapasitas ? p->kapasitas : 64;
        char *baru;
        while (kap < p->panjang + n + 1) kap *= 2;
        baru = (char *)realloc(p->data, kap);
        if (!baru) return;
        p->data = baru;
        p->kapasitas = kap;
    }
    memcpy(p->data + p->panjang, s, n);
    p->panjang += n;
    p->data[p->panjang] = 0;
}
static void penyangga_teks(Penyangga *p, const char *s) {
    penyangga_tambah(p, s, (unsigned int)strlen(s));
}

static void nilai_ke_penyangga(Penyangga *p, NusValue v, int kedalaman) {
    char buf[64];
    int i;
    switch (v.jenis) {
    case NUS_KOSONG:
        penyangga_teks(p, "kosong");
        break;
    case NUS_BENAR_SALAH:
        penyangga_teks(p, v.angka ? "benar" : "salah");
        break;
    case NUS_ANGKA:
        if (v.angka == floor(v.angka) && fabs(v.angka) < 1e15)
            snprintf(buf, sizeof(buf), "%lld", (long long)v.angka);
        else
            snprintf(buf, sizeof(buf), "%g", v.angka);
        penyangga_teks(p, buf);
        break;
    case NUS_TEKS:
        if (v.objek)
            penyangga_tambah(p, ((ObjTeks *)v.objek)->data,
                             (unsigned int)((ObjTeks *)v.objek)->panjang);
        break;
    case NUS_DAFTAR: {
        ObjDaftar *o = (ObjDaftar *)v.objek;
        if (!o || kedalaman > 16) { penyangga_teks(p, "[...]"); break; }
        penyangga_teks(p, "[");
        for (i = 0; i < o->panjang; i++) {
            if (i) penyangga_teks(p, ", ");
            nilai_ke_penyangga(p, o->isi[i], kedalaman + 1);
        }
        penyangga_teks(p, "]");
        break;
    }
    case NUS_KAMUS: {
        ObjKamus *o = (ObjKamus *)v.objek;
        EntriKamus *e;
        int pertama = 1;
        if (!o || kedalaman > 16) { penyangga_teks(p, "{...}"); break; }
        penyangga_teks(p, "{");
        for (e = o->kepala; e; e = e->berikut) {
            if (!pertama) penyangga_teks(p, ", ");
            pertama = 0;
            penyangga_teks(p, "\"");
            penyangga_teks(p, e->kunci);
            penyangga_teks(p, "\": ");
            nilai_ke_penyangga(p, e->nilai, kedalaman + 1);
        }
        penyangga_teks(p, "}");
        break;
    }
    case NUS_OBJEK: {
        ObjObjek *o = (ObjObjek *)v.objek;
        penyangga_teks(p, "<");
        if (o && o->kelas.jenis == NUS_KELAS && o->kelas.objek)
            penyangga_teks(p, ((ObjKelas *)o->kelas.objek)->nama);
        penyangga_teks(p, ">");
        break;
    }
    case NUS_KELAS: {
        ObjKelas *o = (ObjKelas *)v.objek;
        penyangga_teks(p, "<kelas ");
        if (o) penyangga_teks(p, o->nama);
        penyangga_teks(p, ">");
        break;
    }
    case NUS_CLOSURE:
        penyangga_teks(p, "<fungsi>");
        break;
    default:
        penyangga_teks(p, "kosong");
        break;
    }
}

static NusValue nilai_jadi_teks(NusValue v) {
    Penyangga p;
    NusValue hasil;
    p.data = NULL; p.panjang = 0; p.kapasitas = 0;
    nilai_ke_penyangga(&p, v, 0);
    hasil = nus_teks_panjang(p.data ? p.data : "", p.panjang);
    free(p.data);
    return hasil;
}

static int nilai_benar(NusValue v) {
    if (v.jenis == NUS_KOSONG) return 0;
    if (v.jenis == NUS_BENAR_SALAH) return v.angka != 0;
    if (v.jenis == NUS_ANGKA) return v.angka != 0;
    return 1;
}

static int nilai_sama(NusValue a, NusValue b) {
    if (a.jenis != b.jenis) return 0; /* peka jenis: benar == 1 itu salah */
    if (a.jenis == NUS_ANGKA || a.jenis == NUS_BENAR_SALAH)
        return a.angka == b.angka;
    if (a.jenis == NUS_KOSONG) return 1;
    if (a.jenis == NUS_TEKS) {
        ObjTeks *x = (ObjTeks *)a.objek, *y = (ObjTeks *)b.objek;
        if (!x || !y) return x == y;
        return x->panjang == y->panjang &&
               strcmp(x->data, y->data) == 0;
    }
    return a.objek == b.objek; /* daftar: identitas */
}

/* --- struktur VM --- */
typedef struct {
    char *nama;
    int jumlah_param;
    char **param;
    unsigned int masuk;
} Fungsi;

typedef struct {
    int alamat_kembali;
    Lingkup *lingkup;
    int dasar_tumpukan;
    NusValue hasil_objek; /* konstruktor kelas mengembalikan objek ini */
    int ada_hasil_objek;
} Bingkai;

struct NusVM {
    NusValue *konstanta;
    int jumlah_konstanta;
    Fungsi *fungsi;
    int jumlah_fungsi;
    unsigned char *opcode;
    int *operand;
    int jumlah_instruksi;
    Lingkup *global;
    Lingkup *semua_lingkup; /* daftar untuk bersih paksa lingkaran */
    NusHostFn host;
    void *host_userdata;
    NusCetakFn cetak;
    void *cetak_userdata;
    char galat[512];
    unsigned int benih_acak; /* LCG acak(), sama dgn VM Python */
};

static Lingkup *lingkup_buat(NusVM *vm, Lingkup *induk) {
    Lingkup *l = (Lingkup *)malloc(sizeof(Lingkup));
    if (!l) return NULL;
    l->rujukan = 1;
    l->var = NULL;
    l->induk = induk;
    if (induk) induk->rujukan++;
    l->pemilik = vm;
    l->dipaksa = 0;
    l->berikut_daftar = vm ? vm->semua_lingkup : NULL;
    if (vm) vm->semua_lingkup = l;
    return l;
}
static void lingkup_tambah(Lingkup *l) {
    if (l) l->rujukan++;
}
static void lingkup_lepas(Lingkup *l) {
    Variabel *v;
    Lingkup *induk;
    if (!l) return;
    if (l->dipaksa) { l->rujukan--; return; }
    if (--l->rujukan > 0) return;
    if (l->pemilik) {
        Lingkup **pp = &l->pemilik->semua_lingkup;
        while (*pp && *pp != l) pp = &(*pp)->berikut_daftar;
        if (*pp) *pp = l->berikut_daftar;
    }
    v = l->var;
    induk = l->induk;
    free(l);
    while (v) {
        Variabel *berikut = v->berikut;
        nus_nilai_lepas(v->nilai);
        free(v);
        v = berikut;
    }
    lingkup_lepas(induk);
}
static Lingkup *lingkup_global(NusVM *vm) {
    if (!vm->global) vm->global = lingkup_buat(vm, NULL);
    return vm->global;
}
static NusValue closure_baru(int fungsi, Lingkup *lingkup,
                             NusValue terikat, int ada_terikat) {
    ObjClosure *o = (ObjClosure *)malloc(sizeof(ObjClosure));
    NusValue v;
    if (!o) return nus_kosong();
    o->rujukan = 1;
    o->fungsi = fungsi;
    o->lingkup = lingkup;
    lingkup_tambah(lingkup);
    o->ada_terikat = ada_terikat;
    o->terikat = ada_terikat ? nus_nilai_salin(terikat) : nus_kosong();
    v.jenis = NUS_CLOSURE; v.angka = 0; v.objek = o;
    return v;
}

NusVM *nus_vm_buat(void) {
    NusVM *vm = (NusVM *)malloc(sizeof(NusVM));
    if (!vm) return NULL;
    memset(vm, 0, sizeof(NusVM));
    vm->benih_acak = 123456789u;
    return vm;
}

static void vm_bersihkan_program(NusVM *vm) {
    int i, j;
    for (i = 0; i < vm->jumlah_konstanta; i++)
        nus_nilai_lepas(vm->konstanta[i]);
    free(vm->konstanta); vm->konstanta = NULL; vm->jumlah_konstanta = 0;
    for (i = 0; i < vm->jumlah_fungsi; i++) {
        free(vm->fungsi[i].nama);
        for (j = 0; j < vm->fungsi[i].jumlah_param; j++)
            free(vm->fungsi[i].param[j]);
        free(vm->fungsi[i].param);
    }
    free(vm->fungsi); vm->fungsi = NULL; vm->jumlah_fungsi = 0;
    free(vm->opcode); vm->opcode = NULL;
    free(vm->operand); vm->operand = NULL;
    vm->jumlah_instruksi = 0;
    lingkup_lepas(vm->global); vm->global = NULL;
}

void nus_vm_hancurkan(NusVM *vm) {
    Lingkup *l;
    if (!vm) return;
    vm_bersihkan_program(vm);
    /* Lingkup yang tersisa adalah lingkaran rujukan closure;
     * tandai semuanya dulu, baru bebaskan paksa agar tidak bocor
     * dan tidak menyentuh lingkup yang sudah bebas. */
    {
        Lingkup *kepala = vm->semua_lingkup;
        vm->semua_lingkup = NULL;
        for (l = kepala; l; l = l->berikut_daftar) l->dipaksa = 1;
        for (l = kepala; l; l = l->berikut_daftar) {
            Variabel *v = l->var;
            l->var = NULL;
            while (v) {
                Variabel *berikut_var = v->berikut;
                nus_nilai_lepas(v->nilai);
                free(v);
                v = berikut_var;
            }
        }
        while (kepala) {
            Lingkup *berikut = kepala->berikut_daftar;
            free(kepala);
            kepala = berikut;
        }
    }
    free(vm);
}

void nus_vm_host(NusVM *vm, NusHostFn fn, void *userdata) {
    if (vm) { vm->host = fn; vm->host_userdata = userdata; }
}
void nus_vm_cetak_callback(NusVM *vm, NusCetakFn fn, void *userdata) {
    if (vm) { vm->cetak = fn; vm->cetak_userdata = userdata; }
}
const char *nus_vm_galat(NusVM *vm) { return vm ? vm->galat : "VM kosong"; }

int nus_vm_atur_global_angka(NusVM *vm, const char *nama, double nilai) {
    Variabel *v;
    if (!vm || !nama || !vm->global) return 0;
    for (v = vm->global->var; v; v = v->berikut) {
        if (strcmp(v->nama, nama) == 0) {
            nus_nilai_lepas(v->nilai);
            v->nilai = nus_angka(nilai);
            return 1;
        }
    }
    return 0;
}

int nus_vm_atur_global_teks(NusVM *vm, const char *nama,
                            const char *nilai) {
    Variabel *v;
    if (!vm || !nama || !nilai || !vm->global) return 0;
    for (v = vm->global->var; v; v = v->berikut) {
        if (strcmp(v->nama, nama) == 0) {
            nus_nilai_lepas(v->nilai);
            v->nilai = nus_teks(nilai);
            return 1;
        }
    }
    return 0;
}

static void vm_galat(NusVM *vm, const char *pesan) {
    unsigned int i = 0;
    while (pesan[i] && i < sizeof(vm->galat) - 1) {
        vm->galat[i] = pesan[i];
        i++;
    }
    vm->galat[i] = 0;
}

/* --- pemuatan bytecode --- */
typedef struct {
    const unsigned char *data;
    unsigned int panjang;
    unsigned int posisi;
    int gagal;
} Pembaca;

static unsigned int baca_u32(Pembaca *p) {
    unsigned int v;
    if (p->posisi + 4 > p->panjang) { p->gagal = 1; return 0; }
    v = (unsigned int)p->data[p->posisi] |
        ((unsigned int)p->data[p->posisi + 1] << 8) |
        ((unsigned int)p->data[p->posisi + 2] << 16) |
        ((unsigned int)p->data[p->posisi + 3] << 24);
    p->posisi += 4;
    return v;
}
static unsigned char baca_u8(Pembaca *p) {
    if (p->posisi + 1 > p->panjang) { p->gagal = 1; return 0; }
    return p->data[p->posisi++];
}
static double baca_f64(Pembaca *p) {
    double v;
    unsigned char buf[8];
    int i;
    if (p->posisi + 8 > p->panjang) { p->gagal = 1; return 0; }
    for (i = 0; i < 8; i++) buf[i] = p->data[p->posisi + i];
    p->posisi += 8;
    memcpy(&v, buf, 8); /* little-endian: arm64/armv7/x86_64 sama */
    return v;
}
static char *baca_teks(Pembaca *p, unsigned int *panjang_keluar) {
    unsigned int n = baca_u32(p);
    char *s;
    if (p->gagal || p->posisi + n > p->panjang) { p->gagal = 1; return NULL; }
    s = salin_teks_c((const char *)p->data + p->posisi, n);
    p->posisi += n;
    if (panjang_keluar) *panjang_keluar = n;
    if (!s) p->gagal = 1;
    return s;
}

static int cari_fungsi(NusVM *vm, const char *nama);

int nus_vm_muat(NusVM *vm, const unsigned char *data, unsigned int panjang,
                char *errbuf, unsigned int errbuf_panjang) {
    Pembaca p;
    unsigned int i, jumlah;
    if (!vm || !data) return 0;
    vm_bersihkan_program(vm);
    vm->galat[0] = 0;
    vm->benih_acak = 123456789u;
    p.data = data; p.panjang = panjang; p.posisi = 0; p.gagal = 0;
    if (panjang < 4 || data[0] != 'N' || data[1] != 'U' ||
        data[2] != 'S' || data[3] != '1') {
        vm_galat(vm, "bytecode tidak diawali NUS1");
        goto gagal;
    }
    p.posisi = 4;

    jumlah = baca_u32(&p);
    if (p.gagal || jumlah > 1000000) { vm_galat(vm, "konstanta rusak"); goto gagal; }
    vm->jumlah_konstanta = (int)jumlah;
    vm->konstanta = (NusValue *)malloc(sizeof(NusValue) * (jumlah ? jumlah : 1));
    if (!vm->konstanta) { vm_galat(vm, "memori habis"); goto gagal; }
    for (i = 0; i < jumlah; i++) vm->konstanta[i] = nus_kosong();
    for (i = 0; i < jumlah && !p.gagal; i++) {
        unsigned char jenis = baca_u8(&p);
        if (jenis == 0) {
            vm->konstanta[i] = nus_angka(baca_f64(&p));
        } else if (jenis == 1) {
            unsigned int n;
            char *s = baca_teks(&p, &n);
            if (s) {
                vm->konstanta[i] = nus_teks_panjang(s, n);
                free(s);
            }
        } else if (jenis == 2) {
            vm->konstanta[i] = nus_benar_salah(baca_u8(&p) != 0);
        } else if (jenis == 3) {
            vm->konstanta[i] = nus_kosong();
        } else {
            p.gagal = 1;
        }
    }
    if (p.gagal) { vm_galat(vm, "konstanta rusak"); goto gagal; }

    jumlah = baca_u32(&p);
    if (p.gagal || jumlah > 100000) { vm_galat(vm, "fungsi rusak"); goto gagal; }
    vm->jumlah_fungsi = (int)jumlah;
    vm->fungsi = (Fungsi *)malloc(sizeof(Fungsi) * (jumlah ? jumlah : 1));
    if (!vm->fungsi) { vm_galat(vm, "memori habis"); goto gagal; }
    memset(vm->fungsi, 0, sizeof(Fungsi) * (jumlah ? jumlah : 1));
    for (i = 0; i < jumlah && !p.gagal; i++) {
        unsigned int j, nparam;
        vm->fungsi[i].nama = baca_teks(&p, NULL);
        nparam = baca_u32(&p);
        if (nparam > 64) { p.gagal = 1; break; }
        vm->fungsi[i].jumlah_param = (int)nparam;
        vm->fungsi[i].param = (char **)malloc(sizeof(char *) * (nparam ? nparam : 1));
        if (!vm->fungsi[i].param) { p.gagal = 1; break; }
        for (j = 0; j < nparam; j++) vm->fungsi[i].param[j] = NULL;
        for (j = 0; j < nparam && !p.gagal; j++)
            vm->fungsi[i].param[j] = baca_teks(&p, NULL);
        vm->fungsi[i].masuk = baca_u32(&p);
    }
    if (p.gagal) { vm_galat(vm, "fungsi rusak"); goto gagal; }

    jumlah = baca_u32(&p);
    if (p.gagal || jumlah > 10000000) { vm_galat(vm, "instruksi rusak"); goto gagal; }
    vm->jumlah_instruksi = (int)jumlah;
    vm->opcode = (unsigned char *)malloc(jumlah ? jumlah : 1);
    vm->operand = (int *)malloc(sizeof(int) * (jumlah ? jumlah : 1));
    if (!vm->opcode || !vm->operand) { vm_galat(vm, "memori habis"); goto gagal; }
    for (i = 0; i < jumlah && !p.gagal; i++) {
        vm->opcode[i] = baca_u8(&p);
        vm->operand[i] = (int)baca_u32(&p);
    }
    if (p.gagal) { vm_galat(vm, "instruksi rusak"); goto gagal; }
    /* Pernyataan tingkat atas: fungsi sintetis __awal dijalankan sekali
     * di lingkup global, sebelum utama(). Daftarkan host sebelum muat. */
    if (cari_fungsi(vm, "__awal") >= 0) {
        if (!nus_vm_panggil(vm, "__awal", NULL, 0, NULL)) goto gagal;
    }
    return 1;

gagal:
    if (errbuf && errbuf_panjang) {
        unsigned int k = 0;
        while (vm->galat[k] && k < errbuf_panjang - 1) {
            errbuf[k] = vm->galat[k];
            k++;
        }
        errbuf[k] = 0;
    }
    vm_bersihkan_program(vm);
    return 0;
}

static int cari_fungsi(NusVM *vm, const char *nama) {
    int i;
    for (i = 0; i < vm->jumlah_fungsi; i++)
        if (vm->fungsi[i].nama && strcmp(vm->fungsi[i].nama, nama) == 0)
            return i;
    return -1;
}
int nus_vm_ada_fungsi(NusVM *vm, const char *nama) {
    return vm && nama && cari_fungsi(vm, nama) >= 0;
}

/* --- variabel --- */
static Variabel *cari_variabel(Lingkup *lingkup, const char *nama) {
    Lingkup *l;
    for (l = lingkup; l; l = l->induk) {
        Variabel *v;
        for (v = l->var; v; v = v->berikut)
            if (strcmp(v->nama, nama) == 0) return v;
    }
    return NULL;
}
static void atur_variabel(Lingkup *lingkup, const char *nama, NusValue nilai) {
    Variabel *v;
    if (!lingkup) return;
    for (v = lingkup->var; v; v = v->berikut) {
        if (strcmp(v->nama, nama) == 0) {
            nus_nilai_lepas(v->nilai);
            v->nilai = nus_nilai_salin(nilai);
            return;
        }
    }
    v = (Variabel *)malloc(sizeof(Variabel));
    if (!v) return;
    v->nama = nama;
    v->nilai = nus_nilai_salin(nilai);
    v->berikut = lingkup->var;
    lingkup->var = v;
}

/* --- pustaka v3 tanpa internet (teks, angka, tanggal, berkas) ---
 * Operasi teks per byte UTF-8, huruf besar/kecil hanya ASCII,
 * persis seperti VM Python agar hasil kedua VM sama. */
static NusValue arg_teks(NusValue *args, int argc, int i) {
    return i < argc ? nilai_jadi_teks(args[i]) : nus_teks("");
}
static int cari_bytes(const char *hay, int hlen, const char *jarum,
                      int nlen, int mulai) {
    int i, j;
    if (nlen <= 0) return mulai <= hlen ? mulai : -1;
    for (i = mulai; i + nlen <= hlen; i++) {
        for (j = 0; j < nlen; j++)
            if (hay[i + j] != jarum[j]) break;
        if (j == nlen) return i;
    }
    return -1;
}
static long long bagi_bulat_bawah(long long a, long long b) {
    long long q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) q--;
    return q;
}
static void kamus_atur_angka(NusValue kamus, const char *kunci, long long v) {
    kamus_atur(kamus, kunci, nus_angka((double)v));
}

static int panggil_bawaan_v3(NusVM *vm, const char *nama, NusValue *args,
                             int argc, NusValue *hasil) {
    /* -- teks -- */
    if (strcmp(nama, "huruf_besar") == 0 ||
        strcmp(nama, "huruf_kecil") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        ObjTeks *o = (ObjTeks *)t.objek;
        Penyangga p;
        int i, besar = nama[6] == 'b';
        p.data = NULL; p.panjang = 0; p.kapasitas = 0;
        if (o)
            for (i = 0; i < o->panjang; i++) {
                char c = o->data[i];
                if (besar && c >= 'a' && c <= 'z') c = (char)(c - 32);
                if (!besar && c >= 'A' && c <= 'Z') c = (char)(c + 32);
                penyangga_tambah(&p, &c, 1);
            }
        *hasil = nus_teks_panjang(p.data ? p.data : "", p.panjang);
        free(p.data);
        nus_nilai_lepas(t);
        return 1;
    }
    if (strcmp(nama, "potong_teks") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        ObjTeks *o = (ObjTeks *)t.objek;
        int panjang = o ? o->panjang : 0;
        int awal = argc >= 2 ? (int)nus_ke_angka(args[1]) : 0;
        int akhir = argc >= 3 ? (int)nus_ke_angka(args[2]) : panjang;
        if (awal < 0) awal = 0;
        if (awal > panjang) awal = panjang;
        if (akhir < 0) akhir = 0;
        if (akhir > panjang) akhir = panjang;
        if (akhir < awal) akhir = awal;
        *hasil = nus_teks_panjang(o ? o->data + awal : "",
                                  (unsigned int)(akhir - awal));
        nus_nilai_lepas(t);
        return 1;
    }
    if (strcmp(nama, "ganti_teks") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        NusValue lama = arg_teks(args, argc, 1);
        NusValue baru = arg_teks(args, argc, 2);
        ObjTeks *o = (ObjTeks *)t.objek;
        ObjTeks *lo = (ObjTeks *)lama.objek;
        ObjTeks *bo = (ObjTeks *)baru.objek;
        Penyangga p;
        int pos = 0, ketemu;
        p.data = NULL; p.panjang = 0; p.kapasitas = 0;
        if (o && lo && lo->panjang > 0) {
            while ((ketemu = cari_bytes(o->data, o->panjang, lo->data,
                                        lo->panjang, pos)) >= 0) {
                penyangga_tambah(&p, o->data + pos,
                                 (unsigned int)(ketemu - pos));
                if (bo) penyangga_tambah(&p, bo->data,
                                         (unsigned int)bo->panjang);
                pos = ketemu + lo->panjang;
            }
            penyangga_tambah(&p, o->data + pos,
                             (unsigned int)(o->panjang - pos));
            *hasil = nus_teks_panjang(p.data ? p.data : "", p.panjang);
        } else {
            *hasil = nus_nilai_salin(t);
        }
        free(p.data);
        nus_nilai_lepas(t); nus_nilai_lepas(lama); nus_nilai_lepas(baru);
        return 1;
    }
    if (strcmp(nama, "pisah_teks") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        NusValue pemisah = arg_teks(args, argc, 1);
        ObjTeks *o = (ObjTeks *)t.objek;
        ObjTeks *po = (ObjTeks *)pemisah.objek;
        NusValue daftar = nus_daftar_baru();
        if (daftar.jenis == NUS_DAFTAR && o) {
            if (!po || po->panjang <= 0) {
                daftar_tambah((ObjDaftar *)daftar.objek, t);
            } else {
                int pos = 0, ketemu;
                while ((ketemu = cari_bytes(o->data, o->panjang, po->data,
                                            po->panjang, pos)) >= 0) {
                    NusValue bagian = nus_teks_panjang(
                        o->data + pos, (unsigned int)(ketemu - pos));
                    daftar_tambah((ObjDaftar *)daftar.objek, bagian);
                    nus_nilai_lepas(bagian);
                    pos = ketemu + po->panjang;
                }
                {
                    NusValue bagian = nus_teks_panjang(
                        o->data + pos, (unsigned int)(o->panjang - pos));
                    daftar_tambah((ObjDaftar *)daftar.objek, bagian);
                    nus_nilai_lepas(bagian);
                }
            }
        }
        *hasil = daftar;
        nus_nilai_lepas(t); nus_nilai_lepas(pemisah);
        return 1;
    }
    if (strcmp(nama, "gabung_teks") == 0) {
        NusValue pemisah = arg_teks(args, argc, 1);
        ObjTeks *po = (ObjTeks *)pemisah.objek;
        Penyangga p;
        int i;
        p.data = NULL; p.panjang = 0; p.kapasitas = 0;
        if (argc >= 1 && args[0].jenis == NUS_DAFTAR && args[0].objek) {
            ObjDaftar *o = (ObjDaftar *)args[0].objek;
            for (i = 0; i < o->panjang; i++) {
                NusValue bagian;
                ObjTeks *bo;
                if (i && po)
                    penyangga_tambah(&p, po->data, (unsigned int)po->panjang);
                bagian = nilai_jadi_teks(o->isi[i]);
                bo = (ObjTeks *)bagian.objek;
                if (bo) penyangga_tambah(&p, bo->data,
                                         (unsigned int)bo->panjang);
                nus_nilai_lepas(bagian);
            }
        }
        *hasil = nus_teks_panjang(p.data ? p.data : "", p.panjang);
        free(p.data);
        nus_nilai_lepas(pemisah);
        return 1;
    }
    if (strcmp(nama, "mengandung") == 0 ||
        strcmp(nama, "mulai_dengan") == 0 ||
        strcmp(nama, "akhir_dengan") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        NusValue cari = arg_teks(args, argc, 1);
        ObjTeks *o = (ObjTeks *)t.objek;
        ObjTeks *co = (ObjTeks *)cari.objek;
        int ok = 0;
        if (o && co) {
            if (nama[0] == 'm' && nama[1] == 'e')
                ok = cari_bytes(o->data, o->panjang, co->data,
                                co->panjang, 0) >= 0;
            else if (nama[0] == 'm')
                ok = co->panjang <= o->panjang &&
                     cari_bytes(o->data, co->panjang, co->data,
                                co->panjang, 0) == 0;
            else
                ok = co->panjang <= o->panjang &&
                     cari_bytes(o->data + o->panjang - co->panjang,
                                co->panjang, co->data, co->panjang, 0) == 0;
        }
        *hasil = nus_benar_salah(ok);
        nus_nilai_lepas(t); nus_nilai_lepas(cari);
        return 1;
    }
    if (strcmp(nama, "rapikan_teks") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        ObjTeks *o = (ObjTeks *)t.objek;
        int awal = 0, akhir = o ? o->panjang : 0;
        if (o) {
            while (awal < akhir && (o->data[awal] == ' ' ||
                   o->data[awal] == '\t' || o->data[awal] == '\n' ||
                   o->data[awal] == '\r')) awal++;
            while (akhir > awal && (o->data[akhir - 1] == ' ' ||
                   o->data[akhir - 1] == '\t' || o->data[akhir - 1] == '\n' ||
                   o->data[akhir - 1] == '\r')) akhir--;
        }
        *hasil = nus_teks_panjang(o ? o->data + awal : "",
                                  (unsigned int)(akhir - awal));
        nus_nilai_lepas(t);
        return 1;
    }
    if (strcmp(nama, "ulang_teks") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        ObjTeks *o = (ObjTeks *)t.objek;
        long long n = argc >= 2 ? (long long)nus_ke_angka(args[1]) : 0;
        Penyangga p;
        long long i;
        p.data = NULL; p.panjang = 0; p.kapasitas = 0;
        if (o && o->panjang > 0 && n > 0) {
            long long batas = 1000000 / o->panjang + 1;
            if (n > batas) n = batas;
            for (i = 0; i < n; i++)
                penyangga_tambah(&p, o->data, (unsigned int)o->panjang);
        }
        *hasil = nus_teks_panjang(p.data ? p.data : "", p.panjang);
        free(p.data);
        nus_nilai_lepas(t);
        return 1;
    }

    /* -- angka -- */
    if (strcmp(nama, "batas_angka") == 0) {
        double x = argc >= 1 ? nus_ke_angka(args[0]) : 0;
        double bawah = argc >= 2 ? nus_ke_angka(args[1]) : 0;
        double atas = argc >= 3 ? nus_ke_angka(args[2]) : 0;
        *hasil = nus_angka(x < bawah ? bawah : (x > atas ? atas : x));
        return 1;
    }
    if (strcmp(nama, "tanda_angka") == 0) {
        double x = argc >= 1 ? nus_ke_angka(args[0]) : 0;
        *hasil = nus_angka(x < 0 ? -1 : (x > 0 ? 1 : 0));
        return 1;
    }
    if (strcmp(nama, "logaritma") == 0) {
        double x = argc >= 1 ? nus_ke_angka(args[0]) : 0;
        *hasil = nus_angka(x > 0 ? log(x) : 0);
        return 1;
    }
    if (strcmp(nama, "eksponen") == 0) {
        double x = argc >= 1 ? nus_ke_angka(args[0]) : 0;
        *hasil = nus_angka(x > 709.782712893384 ? 0 : exp(x));
        return 1;
    }
    if (strcmp(nama, "tangen") == 0) {
        *hasil = nus_angka(tan(argc >= 1 ? nus_ke_angka(args[0]) : 0));
        return 1;
    }
    if (strcmp(nama, "benih_acak") == 0) {
        vm->benih_acak = (unsigned int)(long long)
            (argc >= 1 ? nus_ke_angka(args[0]) : 0);
        *hasil = nus_kosong();
        return 1;
    }
    if (strcmp(nama, "acak") == 0) {
        /* LCG 32-bit deterministik, sama persis dengan VM Python. */
        vm->benih_acak = vm->benih_acak * 1664525u + 1013904223u;
        *hasil = nus_angka((double)vm->benih_acak / 4294967296.0);
        return 1;
    }

    /* -- tanggal UTC -- */
    if (strcmp(nama, "tanggal_dari") == 0) {
        long long epoch = argc >= 1 ? (long long)nus_ke_angka(args[0]) : 0;
        long long hari_total = bagi_bulat_bawah(epoch, 86400);
        long long detik_hari = epoch - hari_total * 86400;
        long long z = hari_total + 719468;
        long long era = bagi_bulat_bawah(z, 146097);
        long long doe = z - era * 146097;
        long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        long long tahun = yoe + era * 400;
        long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
        long long mp = (5 * doy + 2) / 153;
        long long tanggal = doy - (153 * mp + 2) / 5 + 1;
        long long bulan = mp + (mp < 10 ? 3 : -9);
        NusValue kamus = kamus_baru();
        if (bulan <= 2) tahun += 1;
        kamus_atur_angka(kamus, "tahun", tahun);
        kamus_atur_angka(kamus, "bulan", bulan);
        kamus_atur_angka(kamus, "tanggal", tanggal);
        kamus_atur_angka(kamus, "jam", detik_hari / 3600);
        kamus_atur_angka(kamus, "menit", (detik_hari % 3600) / 60);
        kamus_atur_angka(kamus, "detik", detik_hari % 60);
        kamus_atur_angka(kamus, "hari",
                         ((hari_total + 4) % 7 + 7) % 7); /* 0=Minggu */
        *hasil = kamus;
        return 1;
    }
    if (strcmp(nama, "epoch_dari") == 0) {
        long long v[6];
        long long y, era, yoe, mp, doy, doe, hari_total;
        int i;
        for (i = 0; i < 6; i++)
            v[i] = i < argc ? (long long)nus_ke_angka(args[i]) : 0;
        y = v[0] - (v[1] <= 2 ? 1 : 0);
        era = bagi_bulat_bawah(y, 400);
        yoe = y - era * 400;
        mp = v[1] + (v[1] > 2 ? -3 : 9);
        doy = (153 * mp + 2) / 5 + v[2] - 1;
        doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        hari_total = era * 146097 + doe - 719468;
        *hasil = nus_angka((double)(hari_total * 86400 + v[3] * 3600 +
                                    v[4] * 60 + v[5]));
        return 1;
    }
    if (strcmp(nama, "waktu_sekarang") == 0) {
        *hasil = nus_angka((double)time(NULL));
        return 1;
    }

    /* -- berkas/folder -- */
    if (strcmp(nama, "baca_berkas") == 0) {
        NusValue jalur = arg_teks(args, argc, 0);
        const char *j = nus_ke_teks(jalur);
        void *f = j ? fopen(j, "rb") : NULL;
        Penyangga p;
        char buf[4096];
        nus_size_t n;
        p.data = NULL; p.panjang = 0; p.kapasitas = 0;
        if (f) {
            while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
                penyangga_tambah(&p, buf, (unsigned int)n);
            fclose(f);
        }
        *hasil = nus_teks_panjang(p.data ? p.data : "", p.panjang);
        free(p.data);
        nus_nilai_lepas(jalur);
        return 1;
    }
    if (strcmp(nama, "tulis_berkas") == 0 ||
        strcmp(nama, "tambah_berkas") == 0) {
        NusValue jalur = arg_teks(args, argc, 0);
        NusValue isi = arg_teks(args, argc, 1);
        const char *j = nus_ke_teks(jalur);
        ObjTeks *o = (ObjTeks *)isi.objek;
        void *f = j ? fopen(j, nama[0] == 't' && nama[1] == 'u'
                                 ? "wb" : "ab") : NULL;
        int ok = 0;
        if (f) {
            nus_size_t ditulis = o ? fwrite(o->data, 1,
                                            (nus_size_t)o->panjang, f) : 0;
            ok = (!o || ditulis == (nus_size_t)o->panjang) &&
                 fclose(f) == 0;
        }
        *hasil = nus_benar_salah(ok);
        nus_nilai_lepas(jalur); nus_nilai_lepas(isi);
        return 1;
    }
    if (strcmp(nama, "ada_berkas") == 0 ||
        strcmp(nama, "hapus_berkas") == 0 ||
        strcmp(nama, "buat_folder") == 0 ||
        strcmp(nama, "ukuran_berkas") == 0) {
        NusValue jalur = arg_teks(args, argc, 0);
        const char *j = nus_ke_teks(jalur);
        if (strcmp(nama, "ada_berkas") == 0)
            *hasil = nus_benar_salah(j && access(j, 0) == 0);
        else if (strcmp(nama, "hapus_berkas") == 0)
            *hasil = nus_benar_salah(j && unlink(j) == 0);
        else if (strcmp(nama, "buat_folder") == 0)
            *hasil = nus_benar_salah(j && mkdir(j, 0777) == 0);
        else {
            void *f = j ? fopen(j, "rb") : NULL;
            long long ukuran = -1;
            if (f) {
                if (fseeko(f, 0, 2) == 0) ukuran = ftello(f);
                fclose(f);
            }
            *hasil = nus_angka((double)ukuran);
        }
        nus_nilai_lepas(jalur);
        return 1;
    }
    if (strcmp(nama, "daftar_folder") == 0) {
        /* getdents64 lewat syscall: tata letak linux_dirent64 sama
         * di x86_64/arm64/arm (nama di offset 19), tidak bergantung
         * struct dirent libc yang berbeda-beda. Hasil terurut nama,
         * sama seperti VM Python. */
        NusValue jalur = arg_teks(args, argc, 0);
        const char *j = nus_ke_teks(jalur);
        NusValue daftar = nus_daftar_baru();
        char **nama_nama = NULL;
        int jumlah = 0, kapasitas = 0, i, k;
#if defined(__x86_64__) || defined(__arm__)
        const long nomor_syscall = 217;
#elif defined(__aarch64__)
        const long nomor_syscall = 61;
#elif defined(__i386__)
        const long nomor_syscall = 220;
#else
        const long nomor_syscall = -1;
#endif
        int fd = (j && nomor_syscall > 0) ? open(j, 65536 /*O_DIRECTORY*/) : -1;
        if (fd >= 0) {
            char *buf = (char *)malloc(8192);
            long n;
            while (buf && (n = syscall(nomor_syscall, fd, buf, 8192)) > 0) {
                long pos = 0;
                while (pos + 19 <= n) {
                    int reclen = (unsigned char)buf[pos + 16] |
                                 ((unsigned char)buf[pos + 17] << 8);
                    const char *entri = buf + pos + 19;
                    if (reclen < 20) break;
                    if (strcmp(entri, ".") != 0 &&
                        strcmp(entri, "..") != 0) {
                        if (jumlah >= kapasitas) {
                            int kap = kapasitas ? kapasitas * 2 : 16;
                            char **baru = (char **)realloc(
                                nama_nama, sizeof(char *) * (unsigned long)kap);
                            if (!baru) break;
                            nama_nama = baru;
                            kapasitas = kap;
                        }
                        nama_nama[jumlah++] = salin_teks_c(
                            entri, (unsigned int)strlen(entri));
                    }
                    pos += reclen;
                }
            }
            free(buf);
            close(fd);
        }
        for (i = 1; i < jumlah; i++) { /* urut sisip */
            char *kunci = nama_nama[i];
            k = i - 1;
            while (k >= 0 && nama_nama[k] && kunci &&
                   strcmp(nama_nama[k], kunci) > 0) {
                nama_nama[k + 1] = nama_nama[k];
                k--;
            }
            nama_nama[k + 1] = kunci;
        }
        if (daftar.jenis == NUS_DAFTAR)
            for (i = 0; i < jumlah; i++) {
                NusValue entri = nus_teks(nama_nama[i] ? nama_nama[i] : "");
                daftar_tambah((ObjDaftar *)daftar.objek, entri);
                nus_nilai_lepas(entri);
            }
        for (i = 0; i < jumlah; i++) free(nama_nama[i]);
        free(nama_nama);
        *hasil = daftar;
        nus_nilai_lepas(jalur);
        return 1;
    }
    return 0;
}

/* --- sidik_sha256/kode64/dekode64/json_* v3 ---
 * SHA-256 ditulis dari nol menurut FIPS 180-4; base64 dan JSON
 * tata bahasanya sama persis dengan VM Python. */
static const unsigned int SHA_K[64] = {
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,
    0x923f82a4u,0xab1c5ed5u,0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,
    0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,0xe49b69c1u,0xefbe4786u,
    0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
    0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,
    0x06ca6351u,0x14292967u,0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,
    0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,0xa2bfe8a1u,0xa81a664bu,
    0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
    0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,
    0x5b9cca4fu,0x682e6ff3u,0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,
    0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
};
#define PUTAR_KANAN(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
static void sha256_hex(const unsigned char *data, unsigned int panjang,
                       char keluar[65]) {
    unsigned int h[8] = {0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
                         0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u};
    unsigned long long bit = (unsigned long long)panjang * 8;
    unsigned int total = ((panjang + 9 + 63) / 64) * 64;
    unsigned char *buf = (unsigned char *)malloc(total ? total : 64);
    unsigned int blok, i;
    static const char hex[] = "0123456789abcdef";
    if (!buf) { keluar[0] = 0; return; }
    memset(buf, 0, total);
    memcpy(buf, data, panjang);
    buf[panjang] = 0x80;
    for (i = 0; i < 8; i++)
        buf[total - 1 - i] = (unsigned char)(bit >> (8 * i));
    for (blok = 0; blok < total; blok += 64) {
        unsigned int w[64], a, b, c, d, e, f, g, hh, s0, s1, ch, maj, t1, t2;
        for (i = 0; i < 16; i++)
            w[i] = ((unsigned int)buf[blok + i * 4] << 24) |
                   ((unsigned int)buf[blok + i * 4 + 1] << 16) |
                   ((unsigned int)buf[blok + i * 4 + 2] << 8) |
                   (unsigned int)buf[blok + i * 4 + 3];
        for (i = 16; i < 64; i++) {
            s0 = PUTAR_KANAN(w[i - 15], 7) ^ PUTAR_KANAN(w[i - 15], 18) ^
                 (w[i - 15] >> 3);
            s1 = PUTAR_KANAN(w[i - 2], 17) ^ PUTAR_KANAN(w[i - 2], 19) ^
                 (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        a = h[0]; b = h[1]; c = h[2]; d = h[3];
        e = h[4]; f = h[5]; g = h[6]; hh = h[7];
        for (i = 0; i < 64; i++) {
            s1 = PUTAR_KANAN(e, 6) ^ PUTAR_KANAN(e, 11) ^ PUTAR_KANAN(e, 25);
            ch = (e & f) ^ (~e & g);
            t1 = hh + s1 + ch + SHA_K[i] + w[i];
            s0 = PUTAR_KANAN(a, 2) ^ PUTAR_KANAN(a, 13) ^ PUTAR_KANAN(a, 22);
            maj = (a & b) ^ (a & c) ^ (b & c);
            t2 = s0 + maj;
            hh = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    free(buf);
    for (i = 0; i < 8; i++) {
        int j;
        for (j = 0; j < 8; j++)
            keluar[i * 8 + j] = hex[(h[i] >> (28 - 4 * j)) & 15];
    }
    keluar[64] = 0;
}

static const char B64[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static int b64_nilai(char c) {
    int i;
    for (i = 0; i < 64; i++) if (B64[i] == c) return i;
    return -1;
}

static void json_escape(Penyangga *p, const char *data, int panjang) {
    int i;
    penyangga_teks(p, "\"");
    for (i = 0; i < panjang; i++) {
        unsigned char c = (unsigned char)data[i];
        char buf[8];
        if (c == '"') penyangga_teks(p, "\\\"");
        else if (c == '\\') penyangga_teks(p, "\\\\");
        else if (c == 8) penyangga_teks(p, "\\b");
        else if (c == 12) penyangga_teks(p, "\\f");
        else if (c == '\n') penyangga_teks(p, "\\n");
        else if (c == '\r') penyangga_teks(p, "\\r");
        else if (c == '\t') penyangga_teks(p, "\\t");
        else if (c < 32) {
            snprintf(buf, sizeof(buf), "\\u%04x", c);
            penyangga_teks(p, buf);
        } else {
            penyangga_tambah(p, data + i, 1);
        }
    }
    penyangga_teks(p, "\"");
}
static void json_tulis(Penyangga *p, NusValue v, int kedalaman) {
    int i;
    if (kedalaman > 128) { penyangga_teks(p, "null"); return; }
    switch (v.jenis) {
    case NUS_BENAR_SALAH:
        penyangga_teks(p, v.angka ? "true" : "false");
        break;
    case NUS_ANGKA: {
        char buf[64];
        if ((v.angka - v.angka) != 0) { /* NaN/tak hingga */
            penyangga_teks(p, "null");
            break;
        }
        if (v.angka == floor(v.angka) && fabs(v.angka) < 1e15)
            snprintf(buf, sizeof(buf), "%lld", (long long)v.angka);
        else
            snprintf(buf, sizeof(buf), "%g", v.angka);
        penyangga_teks(p, buf);
        break;
    }
    case NUS_TEKS:
        if (v.objek)
            json_escape(p, ((ObjTeks *)v.objek)->data,
                        ((ObjTeks *)v.objek)->panjang);
        else
            penyangga_teks(p, "\"\"");
        break;
    case NUS_DAFTAR: {
        ObjDaftar *o = (ObjDaftar *)v.objek;
        penyangga_teks(p, "[");
        if (o)
            for (i = 0; i < o->panjang; i++) {
                if (i) penyangga_teks(p, ",");
                json_tulis(p, o->isi[i], kedalaman + 1);
            }
        penyangga_teks(p, "]");
        break;
    }
    case NUS_KAMUS: {
        ObjKamus *o = (ObjKamus *)v.objek;
        EntriKamus *e;
        int pertama = 1;
        penyangga_teks(p, "{");
        if (o)
            for (e = o->kepala; e; e = e->berikut) {
                if (!pertama) penyangga_teks(p, ",");
                pertama = 0;
                json_escape(p, e->kunci, (int)strlen(e->kunci));
                penyangga_teks(p, ":");
                json_tulis(p, e->nilai, kedalaman + 1);
            }
        penyangga_teks(p, "}");
        break;
    }
    default: /* kosong, objek, kelas, closure */
        penyangga_teks(p, "null");
        break;
    }
}

typedef struct {
    const char *data;
    int panjang;
    int pos;
    int gagal;
} JsonUrai;
static void json_lewati(JsonUrai *j) {
    while (j->pos < j->panjang &&
           (j->data[j->pos] == ' ' || j->data[j->pos] == '\t' ||
            j->data[j->pos] == '\n' || j->data[j->pos] == '\r'))
        j->pos++;
}
static NusValue json_nilai(JsonUrai *j, int kedalaman);
static int json_hex4(JsonUrai *j) {
    int nilai = 0, i;
    if (j->pos + 4 > j->panjang) { j->gagal = 1; return 0; }
    for (i = 0; i < 4; i++) {
        char c = j->data[j->pos + i];
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else { j->gagal = 1; return 0; }
        nilai = nilai * 16 + d;
    }
    j->pos += 4;
    return nilai;
}
static void json_utf8(Penyangga *p, int titik) {
    char buf[4];
    int n = 0;
    if (titik < 0x80) {
        buf[n++] = (char)titik;
    } else if (titik < 0x800) {
        buf[n++] = (char)(0xC0 | (titik >> 6));
        buf[n++] = (char)(0x80 | (titik & 63));
    } else if (titik < 0x10000) {
        buf[n++] = (char)(0xE0 | (titik >> 12));
        buf[n++] = (char)(0x80 | ((titik >> 6) & 63));
        buf[n++] = (char)(0x80 | (titik & 63));
    } else {
        buf[n++] = (char)(0xF0 | (titik >> 18));
        buf[n++] = (char)(0x80 | ((titik >> 12) & 63));
        buf[n++] = (char)(0x80 | ((titik >> 6) & 63));
        buf[n++] = (char)(0x80 | (titik & 63));
    }
    penyangga_tambah(p, buf, (unsigned int)n);
}
static NusValue json_teks_urai(JsonUrai *j) {
    Penyangga p;
    NusValue hasil;
    p.data = NULL; p.panjang = 0; p.kapasitas = 0;
    j->pos++; /* kutip pembuka */
    while (!j->gagal) {
        unsigned char c;
        if (j->pos >= j->panjang) { j->gagal = 1; break; }
        c = (unsigned char)j->data[j->pos++];
        if (c == '"') break;
        if (c < 32) { j->gagal = 1; break; }
        if (c != '\\') {
            penyangga_tambah(&p, (const char *)&c, 1);
            continue;
        }
        if (j->pos >= j->panjang) { j->gagal = 1; break; }
        {
            char esc = j->data[j->pos++];
            char pengganti = 0;
            if (esc == '"' || esc == '\\' || esc == '/') pengganti = esc;
            else if (esc == 'b') pengganti = 8;
            else if (esc == 'f') pengganti = 12;
            else if (esc == 'n') pengganti = '\n';
            else if (esc == 'r') pengganti = '\r';
            else if (esc == 't') pengganti = '\t';
            else if (esc == 'u') {
                int titik = json_hex4(j);
                if (j->gagal) break;
                if (titik >= 0xD800 && titik <= 0xDBFF) {
                    if (j->pos + 2 <= j->panjang &&
                        j->data[j->pos] == '\\' && j->data[j->pos + 1] == 'u') {
                        int simpan = j->pos;
                        int rendah;
                        j->pos += 2;
                        rendah = json_hex4(j);
                        if (!j->gagal && rendah >= 0xDC00 && rendah <= 0xDFFF)
                            titik = 0x10000 + ((titik - 0xD800) << 10) +
                                    (rendah - 0xDC00);
                        else {
                            j->gagal = 0;
                            j->pos = simpan;
                            titik = 0xFFFD;
                        }
                    } else {
                        titik = 0xFFFD;
                    }
                } else if (titik >= 0xDC00 && titik <= 0xDFFF) {
                    titik = 0xFFFD;
                }
                json_utf8(&p, titik);
                continue;
            } else {
                j->gagal = 1;
                break;
            }
            penyangga_tambah(&p, &pengganti, 1);
        }
    }
    hasil = j->gagal ? nus_kosong()
                     : nus_teks_panjang(p.data ? p.data : "", p.panjang);
    free(p.data);
    return hasil;
}
static NusValue json_angka_urai(JsonUrai *j) {
    int mulai = j->pos;
    if (j->pos < j->panjang && j->data[j->pos] == '-') j->pos++;
    if (j->pos < j->panjang && j->data[j->pos] == '0') {
        j->pos++;
    } else if (j->pos < j->panjang && j->data[j->pos] >= '1' &&
               j->data[j->pos] <= '9') {
        while (j->pos < j->panjang && j->data[j->pos] >= '0' &&
               j->data[j->pos] <= '9') j->pos++;
    } else {
        j->gagal = 1;
        return nus_kosong();
    }
    if (j->pos < j->panjang && j->data[j->pos] == '.') {
        j->pos++;
        if (!(j->pos < j->panjang && j->data[j->pos] >= '0' &&
              j->data[j->pos] <= '9')) {
            j->gagal = 1;
            return nus_kosong();
        }
        while (j->pos < j->panjang && j->data[j->pos] >= '0' &&
               j->data[j->pos] <= '9') j->pos++;
    }
    if (j->pos < j->panjang &&
        (j->data[j->pos] == 'e' || j->data[j->pos] == 'E')) {
        j->pos++;
        if (j->pos < j->panjang &&
            (j->data[j->pos] == '+' || j->data[j->pos] == '-')) j->pos++;
        if (!(j->pos < j->panjang && j->data[j->pos] >= '0' &&
              j->data[j->pos] <= '9')) {
            j->gagal = 1;
            return nus_kosong();
        }
        while (j->pos < j->panjang && j->data[j->pos] >= '0' &&
               j->data[j->pos] <= '9') j->pos++;
    }
    {
        char *salinan = salin_teks_c(j->data + mulai,
                                     (unsigned int)(j->pos - mulai));
        double nilai = salinan ? strtod(salinan, NULL) : 0;
        free(salinan);
        return nus_angka(nilai);
    }
}
static NusValue json_nilai(JsonUrai *j, int kedalaman) {
    char c;
    if (kedalaman > 128) { j->gagal = 1; return nus_kosong(); }
    json_lewati(j);
    if (j->pos >= j->panjang) { j->gagal = 1; return nus_kosong(); }
    c = j->data[j->pos];
    if (c == '{') {
        NusValue kamus = kamus_baru();
        j->pos++;
        json_lewati(j);
        if (j->pos < j->panjang && j->data[j->pos] == '}') {
            j->pos++;
            return kamus;
        }
        while (!j->gagal) {
            NusValue kunci, nilai;
            json_lewati(j);
            if (j->pos >= j->panjang || j->data[j->pos] != '"') {
                j->gagal = 1;
                break;
            }
            kunci = json_teks_urai(j);
            if (j->gagal) { nus_nilai_lepas(kunci); break; }
            json_lewati(j);
            if (j->pos >= j->panjang || j->data[j->pos] != ':') {
                j->gagal = 1;
                nus_nilai_lepas(kunci);
                break;
            }
            j->pos++;
            nilai = json_nilai(j, kedalaman + 1);
            if (!j->gagal)
                kamus_atur(kamus, nus_ke_teks(kunci)
                               ? nus_ke_teks(kunci) : "", nilai);
            nus_nilai_lepas(kunci);
            nus_nilai_lepas(nilai);
            if (j->gagal) break;
            json_lewati(j);
            if (j->pos < j->panjang && j->data[j->pos] == ',') {
                j->pos++;
                continue;
            }
            if (j->pos < j->panjang && j->data[j->pos] == '}') {
                j->pos++;
                return kamus;
            }
            j->gagal = 1;
        }
        nus_nilai_lepas(kamus);
        return nus_kosong();
    }
    if (c == '[') {
        NusValue daftar = nus_daftar_baru();
        j->pos++;
        json_lewati(j);
        if (j->pos < j->panjang && j->data[j->pos] == ']') {
            j->pos++;
            return daftar;
        }
        while (!j->gagal) {
            NusValue nilai = json_nilai(j, kedalaman + 1);
            if (j->gagal) { nus_nilai_lepas(nilai); break; }
            if (daftar.jenis == NUS_DAFTAR)
                daftar_tambah((ObjDaftar *)daftar.objek, nilai);
            nus_nilai_lepas(nilai);
            json_lewati(j);
            if (j->pos < j->panjang && j->data[j->pos] == ',') {
                j->pos++;
                continue;
            }
            if (j->pos < j->panjang && j->data[j->pos] == ']') {
                j->pos++;
                return daftar;
            }
            j->gagal = 1;
        }
        nus_nilai_lepas(daftar);
        return nus_kosong();
    }
    if (c == '"') return json_teks_urai(j);
    if (j->pos + 4 <= j->panjang &&
        j->data[j->pos] == 't' && j->data[j->pos + 1] == 'r' &&
        j->data[j->pos + 2] == 'u' && j->data[j->pos + 3] == 'e') {
        j->pos += 4;
        return nus_benar_salah(1);
    }
    if (j->pos + 5 <= j->panjang &&
        j->data[j->pos] == 'f' && j->data[j->pos + 1] == 'a' &&
        j->data[j->pos + 2] == 'l' && j->data[j->pos + 3] == 's' &&
        j->data[j->pos + 4] == 'e') {
        j->pos += 5;
        return nus_benar_salah(0);
    }
    if (j->pos + 4 <= j->panjang &&
        j->data[j->pos] == 'n' && j->data[j->pos + 1] == 'u' &&
        j->data[j->pos + 2] == 'l' && j->data[j->pos + 3] == 'l') {
        j->pos += 4;
        return nus_kosong();
    }
    return json_angka_urai(j);
}

static int panggil_bawaan_keamanan(NusVM *vm, const char *nama,
                                   NusValue *args, int argc,
                                   NusValue *hasil) {
    (void)vm;
    if (strcmp(nama, "sidik_sha256") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        ObjTeks *o = (ObjTeks *)t.objek;
        char hex[65];
        sha256_hex(o ? (const unsigned char *)o->data
                     : (const unsigned char *)"",
                   o ? (unsigned int)o->panjang : 0, hex);
        *hasil = nus_teks(hex);
        nus_nilai_lepas(t);
        return 1;
    }
    if (strcmp(nama, "kode64") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        ObjTeks *o = (ObjTeks *)t.objek;
        Penyangga p;
        int i, panjang = o ? o->panjang : 0;
        p.data = NULL; p.panjang = 0; p.kapasitas = 0;
        for (i = 0; i < panjang; i += 3) {
            int sisa = panjang - i;
            unsigned int v = (unsigned char)o->data[i] << 16;
            char keluar[4];
            if (sisa > 1) v |= (unsigned char)o->data[i + 1] << 8;
            if (sisa > 2) v |= (unsigned char)o->data[i + 2];
            keluar[0] = B64[(v >> 18) & 63];
            keluar[1] = B64[(v >> 12) & 63];
            keluar[2] = sisa > 1 ? B64[(v >> 6) & 63] : '=';
            keluar[3] = sisa > 2 ? B64[v & 63] : '=';
            penyangga_tambah(&p, keluar, 4);
        }
        *hasil = nus_teks_panjang(p.data ? p.data : "", p.panjang);
        free(p.data);
        nus_nilai_lepas(t);
        return 1;
    }
    if (strcmp(nama, "dekode64") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        ObjTeks *o = (ObjTeks *)t.objek;
        Penyangga bersih, p;
        int i, sah = 1;
        bersih.data = NULL; bersih.panjang = 0; bersih.kapasitas = 0;
        p.data = NULL; p.panjang = 0; p.kapasitas = 0;
        if (o)
            for (i = 0; i < o->panjang; i++) {
                char c = o->data[i];
                if (c != ' ' && c != '\t' && c != '\n' && c != '\r')
                    penyangga_tambah(&bersih, &c, 1);
            }
        if (bersih.panjang % 4 != 0) sah = 0;
        for (i = 0; sah && i < (int)bersih.panjang; i += 4) {
            int nilai[4], bantalan = 0, k;
            unsigned int v;
            for (k = 0; k < 4; k++) {
                char c = bersih.data[i + k];
                if (c == '=') {
                    bantalan++;
                    nilai[k] = 0;
                } else if (bantalan > 0 || b64_nilai(c) < 0) {
                    sah = 0;
                    break;
                } else {
                    nilai[k] = b64_nilai(c);
                }
            }
            if (!sah) break;
            if (bantalan > 2 ||
                (bantalan > 0 && i + 4 != (int)bersih.panjang)) {
                sah = 0;
                break;
            }
            v = ((unsigned int)nilai[0] << 18) |
                ((unsigned int)nilai[1] << 12) |
                ((unsigned int)nilai[2] << 6) | (unsigned int)nilai[3];
            {
                char b0 = (char)(v >> 16), b1 = (char)(v >> 8),
                     b2 = (char)v;
                penyangga_tambah(&p, &b0, 1);
                if (bantalan < 2) penyangga_tambah(&p, &b1, 1);
                if (bantalan < 1) penyangga_tambah(&p, &b2, 1);
            }
        }
        *hasil = sah ? nus_teks_panjang(p.data ? p.data : "", p.panjang)
                     : nus_teks("");
        free(bersih.data);
        free(p.data);
        nus_nilai_lepas(t);
        return 1;
    }
    if (strcmp(nama, "json_teks") == 0) {
        Penyangga p;
        p.data = NULL; p.panjang = 0; p.kapasitas = 0;
        json_tulis(&p, argc >= 1 ? args[0] : nus_kosong(), 0);
        *hasil = nus_teks_panjang(p.data ? p.data : "", p.panjang);
        free(p.data);
        return 1;
    }
    if (strcmp(nama, "json_urai") == 0) {
        NusValue t = arg_teks(args, argc, 0);
        ObjTeks *o = (ObjTeks *)t.objek;
        JsonUrai j;
        NusValue nilai;
        j.data = o ? o->data : "";
        j.panjang = o ? o->panjang : 0;
        j.pos = 0;
        j.gagal = 0;
        nilai = json_nilai(&j, 0);
        json_lewati(&j);
        if (j.gagal || j.pos != j.panjang) {
            nus_nilai_lepas(nilai);
            nilai = nus_kosong();
        }
        *hasil = nilai;
        nus_nilai_lepas(t);
        return 1;
    }
    return 0;
}

/* --- fungsi bawaan --- */
static NusValue panggil_bawaan(NusVM *vm, const char *nama,
                               NusValue *args, int argc) {
    NusValue hasil_v3;
    if (panggil_bawaan_v3(vm, nama, args, argc, &hasil_v3)) return hasil_v3;
    if (panggil_bawaan_keamanan(vm, nama, args, argc, &hasil_v3))
        return hasil_v3;
    if (strcmp(nama, "cetak") == 0) {
        Penyangga p;
        int i;
        p.data = NULL; p.panjang = 0; p.kapasitas = 0;
        for (i = 0; i < argc; i++) {
            if (i) penyangga_teks(&p, " ");
            nilai_ke_penyangga(&p, args[i], 0);
        }
        penyangga_teks(&p, "\n");
        if (vm->cetak) vm->cetak(vm->cetak_userdata, p.data ? p.data : "\n");
        free(p.data);
        return nus_kosong();
    }
    if (strcmp(nama, "panjang") == 0) {
        if (argc < 1) return nus_angka(0);
        if (args[0].jenis == NUS_TEKS && args[0].objek)
            return nus_angka(((ObjTeks *)args[0].objek)->panjang);
        if (args[0].jenis == NUS_DAFTAR && args[0].objek)
            return nus_angka(((ObjDaftar *)args[0].objek)->panjang);
        if (args[0].jenis == NUS_KAMUS && args[0].objek)
            return nus_angka(((ObjKamus *)args[0].objek)->panjang);
        return nus_angka(0);
    }
    if (strcmp(nama, "teks") == 0)
        return argc >= 1 ? nilai_jadi_teks(args[0]) : nus_teks("");
    if (strcmp(nama, "angka") == 0)
        return nus_angka(argc >= 1 ? nus_ke_angka(args[0]) : 0);
    if (strcmp(nama, "rentang") == 0) {
        NusValue hasil = nus_daftar_baru();
        long long a = argc >= 1 ? (long long)nus_ke_angka(args[0]) : 0;
        long long b = argc >= 2 ? (long long)nus_ke_angka(args[1]) : 0;
        long long i;
        if (b - a > 1000000) b = a + 1000000;
        if (hasil.jenis == NUS_DAFTAR)
            for (i = a; i < b; i++) {
                NusValue v = nus_angka((double)i);
                daftar_tambah((ObjDaftar *)hasil.objek, v);
            }
        return hasil;
    }
    if (strcmp(nama, "kamus") == 0) return kamus_baru();
    if (strcmp(nama, "hapus") == 0) {
        const char *kunci = argc >= 2 ? nus_ke_teks(args[1]) : NULL;
        if (argc >= 1 && kunci && args[0].jenis == NUS_KAMUS)
            return nus_benar_salah(kamus_hapus(args[0], kunci));
        if (argc >= 1 && kunci && args[0].jenis == NUS_OBJEK &&
            args[0].objek)
            return nus_benar_salah(kamus_hapus(
                ((ObjObjek *)args[0].objek)->bidang, kunci));
        return nus_benar_salah(0);
    }
    if (strcmp(nama, "kunci") == 0) {
        NusValue hasil = nus_daftar_baru();
        NusValue wadah = argc >= 1 ? args[0] : nus_kosong();
        if (wadah.jenis == NUS_OBJEK && wadah.objek)
            wadah = ((ObjObjek *)wadah.objek)->bidang;
        if (wadah.jenis == NUS_KAMUS && wadah.objek &&
            hasil.jenis == NUS_DAFTAR) {
            EntriKamus *e;
            for (e = ((ObjKamus *)wadah.objek)->kepala; e; e = e->berikut) {
                NusValue k = nus_teks(e->kunci);
                daftar_tambah((ObjDaftar *)hasil.objek, k);
                nus_nilai_lepas(k);
            }
        }
        return hasil;
    }
    if (strcmp(nama, "ada") == 0) {
        const char *kunci = argc >= 2 ? nus_ke_teks(args[1]) : NULL;
        if (argc >= 1 && kunci && args[0].jenis == NUS_KAMUS && args[0].objek)
            return nus_benar_salah(
                kamus_cari((ObjKamus *)args[0].objek, kunci) != NULL);
        if (argc >= 1 && kunci && args[0].jenis == NUS_OBJEK && args[0].objek) {
            ObjObjek *o = (ObjObjek *)args[0].objek;
            EntriKamus *e = (o->bidang.jenis == NUS_KAMUS && o->bidang.objek)
                ? kamus_cari((ObjKamus *)o->bidang.objek, kunci) : NULL;
            return nus_benar_salah(e != NULL ||
                cari_metode(o->kelas, kunci).jenis == NUS_CLOSURE);
        }
        return nus_benar_salah(0);
    }
    if (strcmp(nama, "tambah") == 0) {
        if (argc >= 2 && args[0].jenis == NUS_DAFTAR && args[0].objek) {
            daftar_tambah((ObjDaftar *)args[0].objek, args[1]);
            return nus_nilai_salin(args[0]);
        }
        return nus_kosong();
    }
    if (argc < 1) return nus_angka(0);
    {
        double x = nus_ke_angka(args[0]);
        double y = argc >= 2 ? nus_ke_angka(args[1]) : 0;
        if (strcmp(nama, "mutlak") == 0) return nus_angka(fabs(x));
        if (strcmp(nama, "akar") == 0) return nus_angka(x < 0 ? 0 : sqrt(x));
        if (strcmp(nama, "pangkat") == 0) return nus_angka(pow(x, y));
        if (strcmp(nama, "lantai") == 0) return nus_angka(floor(x));
        if (strcmp(nama, "bulat") == 0)
            return nus_angka(x >= 0 ? floor(x + 0.5) : -floor(-x + 0.5));
        if (strcmp(nama, "min") == 0) return nus_angka(x < y ? x : y);
        if (strcmp(nama, "maks") == 0) return nus_angka(x > y ? x : y);
        if (strcmp(nama, "sinus") == 0) return nus_angka(sin(x));
        if (strcmp(nama, "kosinus") == 0) return nus_angka(cos(x));
    }
    vm_galat(vm, "fungsi bawaan tidak dikenal");
    return nus_kosong();
}

/* --- pelaksana --- */
#define TUMPUKAN_MAKS 65536
#define BINGKAI_MAKS 1024
#define PENANGKAP_MAKS 1024

/* Penangkap coba aktif: bingkai pemilik, alamat handler,
 * panjang tumpukan saat TRY_BEGIN. */
typedef struct {
    int bingkai;
    int alamat;
    int dasar_tumpukan;
} Penangkap;
#define LANGKAH_MAKS 200000000L

int nus_vm_panggil(NusVM *vm, const char *nama, NusValue *args, int argc,
                   NusValue *hasil) {
    int idx, pc, sp = 0, jumlah_bingkai = 0, i;
    NusValue *tumpukan;
    Bingkai *bingkai;
    Penangkap *penangkap;
    int jumlah_penangkap = 0;
    NusValue nilai_lempar = nus_kosong();
    long langkah = 0;
    NusValue kembalian = nus_kosong();
    int selesai = 0, berhasil = 1;

    if (hasil) *hasil = nus_kosong();
    if (!vm || !nama) return 0;
    idx = cari_fungsi(vm, nama);
    if (idx < 0) {
        vm_galat(vm, "fungsi tidak ditemukan");
        return 0;
    }
    tumpukan = (NusValue *)malloc(sizeof(NusValue) * TUMPUKAN_MAKS);
    bingkai = (Bingkai *)malloc(sizeof(Bingkai) * BINGKAI_MAKS);
    penangkap = (Penangkap *)malloc(sizeof(Penangkap) * PENANGKAP_MAKS);
    if (!tumpukan || !bingkai || !penangkap) {
        free(tumpukan); free(bingkai); free(penangkap);
        vm_galat(vm, "memori habis");
        return 0;
    }

    /* Bingkai awal. Fungsi __awal/awal berjalan di lingkup global
     * agar deklarasi tingkat atas menjadi variabel global. */
    {
        Fungsi *f = &vm->fungsi[idx];
        Bingkai *b = &bingkai[jumlah_bingkai++];
        b->alamat_kembali = -1;
        b->dasar_tumpukan = 0;
        b->ada_hasil_objek = 0;
        b->hasil_objek = nus_kosong();
        if (strcmp(nama, "__awal") == 0 || strcmp(nama, "awal") == 0 ||
            strcmp(nama, "__global") == 0) {
            b->lingkup = lingkup_global(vm);
            lingkup_tambah(b->lingkup);
        } else {
            b->lingkup = lingkup_buat(vm, NULL);
        }
        for (i = 0; i < f->jumlah_param; i++) {
            NusValue v = (args && i < argc) ? args[i] : nus_kosong();
            atur_variabel(b->lingkup, f->param[i], v);
        }
        pc = (int)f->masuk;
    }

#define DORONG(v) do { \
        if (sp >= TUMPUKAN_MAKS) { vm_galat(vm, "tumpukan penuh"); \
            berhasil = 0; selesai = 1; } \
        else tumpukan[sp++] = (v); \
    } while (0)
#define AMBIL() (sp > bingkai[jumlah_bingkai - 1].dasar_tumpukan \
                     ? tumpukan[--sp] : nus_kosong())

    while (!selesai) {
        unsigned char op;
        int operand;
        Bingkai *b;
        if (++langkah > LANGKAH_MAKS) {
            vm_galat(vm, "terlalu banyak langkah (perulangan tak berujung?)");
            berhasil = 0;
            break;
        }
        if (pc < 0 || pc >= vm->jumlah_instruksi) {
            vm_galat(vm, "alamat instruksi di luar jangkauan");
            berhasil = 0;
            break;
        }
        op = vm->opcode[pc];
        operand = vm->operand[pc];
        pc++;
        b = &bingkai[jumlah_bingkai - 1];

        switch (op) {
        case 0: /* PUSH_CONST */
            if (operand < 0 || operand >= vm->jumlah_konstanta) {
                vm_galat(vm, "konstanta di luar jangkauan");
                berhasil = 0; selesai = 1;
            } else {
                DORONG(nus_nilai_salin(vm->konstanta[operand]));
            }
            break;
        case 1: /* POP */
            nus_nilai_lepas(AMBIL());
            break;
        case 2: /* DUP */
            if (sp > b->dasar_tumpukan) {
                NusValue salinan = nus_nilai_salin(tumpukan[sp - 1]);
                DORONG(salinan);
            }
            else
                DORONG(nus_kosong());
            break;
        case 3: /* LOAD_VAR */
        case 4: /* STORE_VAR */
        case 5: { /* DECLARE_VAR */
            const char *nama_var = NULL;
            if (operand >= 0 && operand < vm->jumlah_konstanta)
                nama_var = nus_ke_teks(vm->konstanta[operand]);
            if (!nama_var) {
                vm_galat(vm, "nama variabel rusak");
                berhasil = 0; selesai = 1;
                break;
            }
            if (op == 3) {
                Variabel *v = cari_variabel(b->lingkup, nama_var);
                if (!v) v = cari_variabel(vm->global, nama_var);
                DORONG(v ? nus_nilai_salin(v->nilai) : nus_kosong());
            } else if (op == 5) {
                NusValue v = AMBIL();
                atur_variabel(b->lingkup, nama_var, v);
                nus_nilai_lepas(v);
            } else {
                NusValue v = AMBIL();
                Variabel *ada = cari_variabel(b->lingkup, nama_var);
                if (!ada) ada = cari_variabel(vm->global, nama_var);
                if (ada) {
                    nus_nilai_lepas(ada->nilai);
                    ada->nilai = nus_nilai_salin(v);
                } else {
                    atur_variabel(b->lingkup, nama_var, v);
                }
                nus_nilai_lepas(v);
            }
            break;
        }
        case 6: case 7: case 8: case 9: case 10: { /* aritmetika */
            NusValue yv = AMBIL();
            NusValue xv = AMBIL();
            if (op == 6 && (xv.jenis == NUS_TEKS || yv.jenis == NUS_TEKS)) {
                NusValue xs = nilai_jadi_teks(xv);
                NusValue ys = nilai_jadi_teks(yv);
                ObjTeks *xo = (ObjTeks *)xs.objek;
                ObjTeks *yo = (ObjTeks *)ys.objek;
                Penyangga p;
                p.data = NULL; p.panjang = 0; p.kapasitas = 0;
                if (xo) penyangga_tambah(&p, xo->data, (unsigned int)xo->panjang);
                if (yo) penyangga_tambah(&p, yo->data, (unsigned int)yo->panjang);
                DORONG(nus_teks_panjang(p.data ? p.data : "", p.panjang));
                free(p.data);
                nus_nilai_lepas(xs);
                nus_nilai_lepas(ys);
            } else if (op == 6 && xv.jenis == NUS_DAFTAR &&
                       yv.jenis == NUS_DAFTAR) {
                NusValue hasil_daftar = nus_daftar_baru();
                ObjDaftar *xo = (ObjDaftar *)xv.objek;
                ObjDaftar *yo = (ObjDaftar *)yv.objek;
                if (hasil_daftar.jenis == NUS_DAFTAR) {
                    if (xo) for (i = 0; i < xo->panjang; i++)
                        daftar_tambah((ObjDaftar *)hasil_daftar.objek, xo->isi[i]);
                    if (yo) for (i = 0; i < yo->panjang; i++)
                        daftar_tambah((ObjDaftar *)hasil_daftar.objek, yo->isi[i]);
                }
                DORONG(hasil_daftar);
            } else {
                double x = nus_ke_angka(xv), y = nus_ke_angka(yv), r = 0;
                if ((op == 9 || op == 10) && y == 0) {
                    nus_nilai_lepas(xv);
                    nus_nilai_lepas(yv);
                    nilai_lempar = nus_teks(op == 9
                        ? "pembagian dengan nol" : "modulo dengan nol");
                    goto tangani_lempar;
                }
                if (op == 6) r = x + y;
                else if (op == 7) r = x - y;
                else if (op == 8) r = x * y;
                else if (op == 9) r = x / y;
                else r = fmod(x, y);
                DORONG(nus_angka(r));
            }
            nus_nilai_lepas(xv);
            nus_nilai_lepas(yv);
            break;
        }
        case 11: { /* NEG */
            NusValue v = AMBIL();
            DORONG(nus_angka(-nus_ke_angka(v)));
            nus_nilai_lepas(v);
            break;
        }
        case 12: { /* NOT */
            NusValue v = AMBIL();
            DORONG(nus_benar_salah(!nilai_benar(v)));
            nus_nilai_lepas(v);
            break;
        }
        case 13: case 14: case 15: case 16: case 17: case 18: {
            NusValue yv = AMBIL();
            NusValue xv = AMBIL();
            int r = 0;
            if (op == 13) r = nilai_sama(xv, yv);
            else if (op == 14) r = !nilai_sama(xv, yv);
            else if (xv.jenis == NUS_TEKS && yv.jenis == NUS_TEKS &&
                     xv.objek && yv.objek) {
                int c = strcmp(((ObjTeks *)xv.objek)->data,
                               ((ObjTeks *)yv.objek)->data);
                if (op == 15) r = c < 0;
                else if (op == 16) r = c <= 0;
                else if (op == 17) r = c > 0;
                else r = c >= 0;
            } else {
                double x = nus_ke_angka(xv), y = nus_ke_angka(yv);
                if (op == 15) r = x < y;
                else if (op == 16) r = x <= y;
                else if (op == 17) r = x > y;
                else r = x >= y;
            }
            DORONG(nus_benar_salah(r));
            nus_nilai_lepas(xv);
            nus_nilai_lepas(yv);
            break;
        }
        case 19: /* JUMP */
            pc = operand;
            break;
        case 20: { /* JUMP_IF_FALSE */
            NusValue v = AMBIL();
            if (!nilai_benar(v)) pc = operand;
            nus_nilai_lepas(v);
            break;
        }
        case 21: { /* JUMP_IF_TRUE */
            NusValue v = AMBIL();
            if (nilai_benar(v)) pc = operand;
            nus_nilai_lepas(v);
            break;
        }
        case 22: { /* CALL_FUNC */
            int fidx = operand >> 8;
            int argc = operand & 0xff;
            Fungsi *f;
            Bingkai *baru;
            if (fidx < 0 || fidx >= vm->jumlah_fungsi) {
                vm_galat(vm, "fungsi panggilan rusak");
                berhasil = 0; selesai = 1;
                break;
            }
            if (jumlah_bingkai >= BINGKAI_MAKS) {
                vm_galat(vm, "rekursi terlalu dalam");
                berhasil = 0; selesai = 1;
                break;
            }
            f = &vm->fungsi[fidx];
            baru = &bingkai[jumlah_bingkai];
            baru->alamat_kembali = pc;
            baru->lingkup = lingkup_buat(vm, NULL);
            baru->ada_hasil_objek = 0;
            baru->hasil_objek = nus_kosong();
            /* argumen ada di puncak tumpukan, berurutan */
            for (i = 0; i < f->jumlah_param; i++) {
                NusValue v = nus_kosong();
                int posisi = sp - argc + i;
                if (i < argc && posisi >= b->dasar_tumpukan && posisi < sp)
                    v = tumpukan[posisi];
                atur_variabel(baru->lingkup, f->param[i], v);
            }
            for (i = 0; i < argc && sp > b->dasar_tumpukan; i++)
                nus_nilai_lepas(tumpukan[--sp]);
            baru->dasar_tumpukan = sp;
            jumlah_bingkai++;
            pc = (int)f->masuk;
            break;
        }
        case 23: /* CALL_BUILTIN */
        case 28: { /* CALL_HOST */
            int kidx = operand >> 8;
            int argc = operand & 0xff;
            const char *nama_fn = NULL;
            NusValue *argv;
            NusValue hasil_panggil;
            if (kidx >= 0 && kidx < vm->jumlah_konstanta)
                nama_fn = nus_ke_teks(vm->konstanta[kidx]);
            if (!nama_fn) {
                vm_galat(vm, "nama panggilan rusak");
                berhasil = 0; selesai = 1;
                break;
            }
            argv = (NusValue *)malloc(sizeof(NusValue) * (argc ? argc : 1));
            if (!argv) { berhasil = 0; selesai = 1; break; }
            for (i = 0; i < argc; i++) {
                int posisi = sp - argc + i;
                argv[i] = (posisi >= b->dasar_tumpukan && posisi < sp)
                              ? tumpukan[posisi] : nus_kosong();
            }
            if (op == 23) {
                hasil_panggil = panggil_bawaan(vm, nama_fn, argv, argc);
            } else if (vm->host) {
                hasil_panggil = vm->host(vm, vm->host_userdata, nama_fn,
                                         argv, argc);
            } else {
                hasil_panggil = nus_angka(0); /* host tak terdaftar */
            }
            free(argv);
            for (i = 0; i < argc && sp > b->dasar_tumpukan; i++)
                nus_nilai_lepas(tumpukan[--sp]);
            DORONG(hasil_panggil);
            break;
        }
        case 24: { /* RETURN */
            NusValue v;
            /* Handler coba milik bingkai ini dibuang; kembali di
             * dalam coba tidak tertangkap handler-nya sendiri. */
            while (jumlah_penangkap > 0 &&
                   penangkap[jumlah_penangkap - 1].bingkai ==
                       jumlah_bingkai - 1)
                jumlah_penangkap--;
            v = AMBIL();
            Bingkai *keluar = &bingkai[jumlah_bingkai - 1];
            while (sp > keluar->dasar_tumpukan)
                nus_nilai_lepas(tumpukan[--sp]);
            if (keluar->ada_hasil_objek) {
                nus_nilai_lepas(v);
                v = keluar->hasil_objek;
                keluar->ada_hasil_objek = 0;
            }
            lingkup_lepas(keluar->lingkup);
            jumlah_bingkai--;
            if (jumlah_bingkai <= 0) {
                kembalian = v;
                selesai = 1;
            } else {
                pc = keluar->alamat_kembali;
                DORONG(v);
            }
            break;
        }
        case 25: { /* BUILD_LIST */
            int n = operand;
            NusValue daftar = nus_daftar_baru();
            int mulai = sp - n;
            if (mulai < b->dasar_tumpukan) mulai = b->dasar_tumpukan;
            if (daftar.jenis == NUS_DAFTAR)
                for (i = mulai; i < sp; i++)
                    daftar_tambah((ObjDaftar *)daftar.objek, tumpukan[i]);
            while (sp > mulai) nus_nilai_lepas(tumpukan[--sp]);
            DORONG(daftar);
            break;
        }
        case 26: { /* INDEX */
            NusValue indeks = AMBIL();
            NusValue wadah = AMBIL();
            int k = (int)floor(nus_ke_angka(indeks));
            NusValue v = nus_kosong();
            if (wadah.jenis == NUS_KAMUS && wadah.objek) {
                const char *kunci = nus_ke_teks(indeks);
                if (kunci) {
                    EntriKamus *e = kamus_cari((ObjKamus *)wadah.objek, kunci);
                    if (e) v = nus_nilai_salin(e->nilai);
                } else {
                    EntriKamus *e = ((ObjKamus *)wadah.objek)->kepala;
                    int j;
                    for (j = 0; e && j < k; j++) e = e->berikut;
                    if (e && k >= 0) v = nus_teks(e->kunci);
                }
            } else if (wadah.jenis == NUS_OBJEK && nus_ke_teks(indeks)) {
                v = ambil_atribut(wadah, nus_ke_teks(indeks));
            } else if (wadah.jenis == NUS_DAFTAR && wadah.objek) {
                ObjDaftar *o = (ObjDaftar *)wadah.objek;
                if (k >= 0 && k < o->panjang) v = nus_nilai_salin(o->isi[k]);
            } else if (wadah.jenis == NUS_TEKS && wadah.objek) {
                ObjTeks *o = (ObjTeks *)wadah.objek;
                if (k >= 0 && k < o->panjang)
                    v = nus_teks_panjang(o->data + k, 1);
            }
            DORONG(v);
            nus_nilai_lepas(indeks);
            nus_nilai_lepas(wadah);
            break;
        }
        case 27: { /* STORE_INDEX */
            NusValue nilai = AMBIL();
            NusValue indeks = AMBIL();
            NusValue wadah = AMBIL();
            int k = (int)floor(nus_ke_angka(indeks));
            if (wadah.jenis == NUS_DAFTAR && wadah.objek && k >= 0) {
                ObjDaftar *o = (ObjDaftar *)wadah.objek;
                if (k < o->panjang) {
                    nus_nilai_lepas(o->isi[k]);
                    o->isi[k] = nus_nilai_salin(nilai);
                } /* di luar jangkauan: diabaikan */
            } else if ((wadah.jenis == NUS_KAMUS ||
                        wadah.jenis == NUS_OBJEK) && nus_ke_teks(indeks)) {
                atur_atribut(wadah, nus_ke_teks(indeks), nilai);
            }
            DORONG(nilai);
            nus_nilai_lepas(indeks);
            nus_nilai_lepas(wadah);
            break;
        }
        case 29: { /* BUILD_DICT: pasangan kunci,nilai... */
            int n = operand;
            NusValue kamus = kamus_baru();
            int mulai = sp - 2 * n;
            if (mulai < b->dasar_tumpukan) mulai = b->dasar_tumpukan;
            for (i = mulai; i + 1 < sp; i += 2) {
                const char *kunci = nus_ke_teks(tumpukan[i]);
                if (kunci) kamus_atur(kamus, kunci, tumpukan[i + 1]);
            }
            while (sp > mulai) nus_nilai_lepas(tumpukan[--sp]);
            DORONG(kamus);
            break;
        }
        case 30: { /* GET_ATTR */
            NusValue objek = AMBIL();
            const char *nama_atribut = NULL;
            if (operand >= 0 && operand < vm->jumlah_konstanta)
                nama_atribut = nus_ke_teks(vm->konstanta[operand]);
            DORONG(nama_atribut ? ambil_atribut(objek, nama_atribut)
                                : nus_kosong());
            nus_nilai_lepas(objek);
            break;
        }
        case 31: { /* SET_ATTR */
            NusValue nilai = AMBIL();
            NusValue objek = AMBIL();
            const char *nama_atribut = NULL;
            if (operand >= 0 && operand < vm->jumlah_konstanta)
                nama_atribut = nus_ke_teks(vm->konstanta[operand]);
            if (nama_atribut) atur_atribut(objek, nama_atribut, nilai);
            DORONG(nilai);
            nus_nilai_lepas(objek);
            break;
        }
        case 32: /* MAKE_CLOSURE: operand indeks fungsi */
            DORONG(closure_baru(operand, b->lingkup, nus_kosong(), 0));
            break;
        case 33: { /* CALL_VALUE: tumpukan [yang dipanggil, arg...] */
            int argc = operand;
            int posisi_panggil = sp - argc - 1;
            NusValue dipanggil = nus_kosong();
            if (posisi_panggil >= b->dasar_tumpukan && posisi_panggil < sp)
                dipanggil = tumpukan[posisi_panggil];
            if (dipanggil.jenis == NUS_CLOSURE && dipanggil.objek) {
                ObjClosure *c = (ObjClosure *)dipanggil.objek;
                Fungsi *f;
                Bingkai *baru;
                int geser = c->ada_terikat ? 1 : 0;
                if (c->fungsi < 0 || c->fungsi >= vm->jumlah_fungsi ||
                    jumlah_bingkai >= BINGKAI_MAKS) {
                    vm_galat(vm, "panggilan closure rusak/terlalu dalam");
                    berhasil = 0; selesai = 1;
                    break;
                }
                f = &vm->fungsi[c->fungsi];
                baru = &bingkai[jumlah_bingkai];
                baru->alamat_kembali = pc;
                baru->lingkup = lingkup_buat(vm, c->lingkup);
                baru->ada_hasil_objek = 0;
                baru->hasil_objek = nus_kosong();
                for (i = 0; i < f->jumlah_param; i++) {
                    NusValue v = nus_kosong();
                    if (geser && i == 0) v = c->terikat;
                    else if (i - geser < argc) {
                        int posisi = sp - argc + (i - geser);
                        if (posisi >= b->dasar_tumpukan && posisi < sp)
                            v = tumpukan[posisi];
                    }
                    atur_variabel(baru->lingkup, f->param[i], v);
                }
                while (sp > posisi_panggil && sp > b->dasar_tumpukan)
                    nus_nilai_lepas(tumpukan[--sp]);
                baru->dasar_tumpukan = sp;
                jumlah_bingkai++;
                pc = (int)f->masuk;
            } else if (dipanggil.jenis == NUS_KELAS && dipanggil.objek) {
                /* Buat objek: bidang bawaan induk dulu, lalu buat(). */
                ObjObjek *oo = (ObjObjek *)malloc(sizeof(ObjObjek));
                NusValue objek;
                NusValue buat;
                NusValue rantai[64];
                int dalam = 0;
                NusValue k = dipanggil;
                if (!oo) { berhasil = 0; selesai = 1; break; }
                oo->rujukan = 1;
                oo->kelas = nus_nilai_salin(dipanggil);
                oo->bidang = kamus_baru();
                objek.jenis = NUS_OBJEK; objek.angka = 0; objek.objek = oo;
                while (k.jenis == NUS_KELAS && k.objek && dalam < 64) {
                    rantai[dalam++] = k;
                    k = ((ObjKelas *)k.objek)->induk;
                }
                for (i = dalam - 1; i >= 0; i--) {
                    NusValue bidang = ((ObjKelas *)rantai[i].objek)->bidang;
                    if (bidang.jenis == NUS_KAMUS && bidang.objek) {
                        EntriKamus *e;
                        for (e = ((ObjKamus *)bidang.objek)->kepala; e;
                             e = e->berikut) {
                            NusValue salinan = salin_dalam(e->nilai);
                            kamus_atur(oo->bidang, e->kunci, salinan);
                            nus_nilai_lepas(salinan);
                        }
                    }
                }
                buat = cari_metode(dipanggil, "buat");
                if (buat.jenis == NUS_CLOSURE && buat.objek &&
                    jumlah_bingkai < BINGKAI_MAKS) {
                    ObjClosure *c = (ObjClosure *)buat.objek;
                    Fungsi *f = &vm->fungsi[c->fungsi];
                    Bingkai *baru = &bingkai[jumlah_bingkai];
                    baru->alamat_kembali = pc;
                    baru->lingkup = lingkup_buat(vm, c->lingkup);
                    baru->ada_hasil_objek = 1;
                    baru->hasil_objek = nus_nilai_salin(objek);
                    for (i = 0; i < f->jumlah_param; i++) {
                        NusValue v = nus_kosong();
                        if (i == 0) v = objek;
                        else if (i - 1 < argc) {
                            int posisi = sp - argc + (i - 1);
                            if (posisi >= b->dasar_tumpukan && posisi < sp)
                                v = tumpukan[posisi];
                        }
                        atur_variabel(baru->lingkup, f->param[i], v);
                    }
                    while (sp > posisi_panggil && sp > b->dasar_tumpukan)
                        nus_nilai_lepas(tumpukan[--sp]);
                    nus_nilai_lepas(objek); /* bingkai memegang salinannya */
                    baru->dasar_tumpukan = sp;
                    jumlah_bingkai++;
                    pc = (int)f->masuk;
                } else {
                    while (sp > posisi_panggil && sp > b->dasar_tumpukan)
                        nus_nilai_lepas(tumpukan[--sp]);
                    DORONG(objek);
                }
            } else {
                while (sp > posisi_panggil && sp > b->dasar_tumpukan)
                    nus_nilai_lepas(tumpukan[--sp]);
                DORONG(nus_kosong());
            }
            break;
        }
        case 34: { /* BUILD_CLASS: nama, induk, metode, bidang */
            NusValue bidang = AMBIL();
            NusValue metode = AMBIL();
            NusValue induk = AMBIL();
            NusValue nama_kelas = AMBIL();
            ObjKelas *o = (ObjKelas *)malloc(sizeof(ObjKelas));
            NusValue hasil;
            if (!o) { berhasil = 0; selesai = 1; break; }
            o->rujukan = 1;
            {
                const char *s = nus_ke_teks(nama_kelas);
                o->nama = salin_teks_c(s ? s : "",
                                       (unsigned int)strlen(s ? s : ""));
            }
            o->induk = (induk.jenis == NUS_KELAS)
                ? nus_nilai_salin(induk) : nus_kosong();
            o->metode = metode;
            o->bidang = bidang;
            hasil.jenis = NUS_KELAS; hasil.angka = 0; hasil.objek = o;
            DORONG(hasil);
            nus_nilai_lepas(induk);
            nus_nilai_lepas(nama_kelas);
            break;
        }
        case 35: /* TRY_BEGIN: operand alamat handler */
            if (jumlah_penangkap >= PENANGKAP_MAKS) {
                vm_galat(vm, "coba bersarang terlalu dalam");
                berhasil = 0; selesai = 1;
            } else {
                penangkap[jumlah_penangkap].bingkai = jumlah_bingkai - 1;
                penangkap[jumlah_penangkap].alamat = operand;
                penangkap[jumlah_penangkap].dasar_tumpukan = sp;
                jumlah_penangkap++;
            }
            break;
        case 36: /* TRY_END */
            if (jumlah_penangkap > 0 &&
                penangkap[jumlah_penangkap - 1].bingkai ==
                    jumlah_bingkai - 1)
                jumlah_penangkap--;
            break;
        case 37: /* THROW */
            nilai_lempar = AMBIL();
            goto tangani_lempar;
        default:
            vm_galat(vm, "opcode tidak dikenal");
            berhasil = 0;
            selesai = 1;
            break;
        }
        continue;

    tangani_lempar:
        if (jumlah_penangkap > 0) {
            Penangkap ph = penangkap[--jumlah_penangkap];
            /* Buang bingkai di atas pemilik handler (lintas fungsi/
             * closure), bersihkan tumpukan, dorong nilai lemparan. */
            while (jumlah_bingkai > ph.bingkai + 1) {
                Bingkai *keluar = &bingkai[jumlah_bingkai - 1];
                if (keluar->ada_hasil_objek)
                    nus_nilai_lepas(keluar->hasil_objek);
                lingkup_lepas(keluar->lingkup);
                jumlah_bingkai--;
            }
            while (sp > ph.dasar_tumpukan)
                nus_nilai_lepas(tumpukan[--sp]);
            pc = ph.alamat;
            DORONG(nilai_lempar);
        } else {
            NusValue teks_lempar = nilai_jadi_teks(nilai_lempar);
            const char *pesan = nus_ke_teks(teks_lempar);
            vm_galat(vm, pesan ? pesan : "kesalahan tanpa pesan");
            nus_nilai_lepas(teks_lempar);
            nus_nilai_lepas(nilai_lempar);
            berhasil = 0;
            selesai = 1;
        }
    }

#undef DORONG
#undef AMBIL

    /* bersihkan sisa tumpukan dan bingkai bila berhenti karena galat */
    while (sp > 0) nus_nilai_lepas(tumpukan[--sp]);
    while (jumlah_bingkai > 0) {
        Bingkai *b = &bingkai[--jumlah_bingkai];
        if (b->ada_hasil_objek) nus_nilai_lepas(b->hasil_objek);
        lingkup_lepas(b->lingkup);
    }
    free(tumpukan);
    free(bingkai);
    free(penangkap);
    if (hasil) *hasil = kembalian;
    else nus_nilai_lepas(kembalian);
    return berhasil;
}
