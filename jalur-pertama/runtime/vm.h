/* Mesin virtual bahasa Nusantara.
 * Ditulis dari nol. Tanpa header libc/NDK: hanya tipe dasar C.
 * Bytecode mengikuti SPESIFIKASI.md persis (magic "NUS1").
 */
#ifndef NUSANTARA_VM_H
#define NUSANTARA_VM_H

#ifndef NULL
#define NULL ((void *)0)
#endif

/* Jenis nilai */
#define NUS_KOSONG 0
#define NUS_ANGKA 1
#define NUS_BENAR_SALAH 2
#define NUS_TEKS 3
#define NUS_DAFTAR 4
#define NUS_KAMUS 5
#define NUS_KELAS 6
#define NUS_OBJEK 7
#define NUS_CLOSURE 8

typedef struct NusValue {
    int jenis;
    double angka;   /* untuk NUS_ANGKA dan NUS_BENAR_SALAH (0/1) */
    void *objek;    /* teks/daftar/kamus/kelas/objek/closure (berhitung rujukan) */
} NusValue;

typedef struct NusVM NusVM;

/* Callback fungsi tuan rumah (CALL_HOST). args dipinjamkan selama
 * panggilan; nilai kembalian menjadi milik VM. */
typedef NusValue (*NusHostFn)(NusVM *vm, void *userdata,
                              const char *nama, NusValue *args, int argc);
/* Callback cetak(): menerima teks lengkap termasuk "\n". */
typedef void (*NusCetakFn)(void *userdata, const char *teks);

NusVM *nus_vm_buat(void);
void nus_vm_hancurkan(NusVM *vm);
void nus_vm_host(NusVM *vm, NusHostFn fn, void *userdata);
void nus_vm_cetak_callback(NusVM *vm, NusCetakFn fn, void *userdata);

/* Muat bytecode .nbc. Kembali 1 bila berhasil, 0 bila gagal
 * (pesan di errbuf bila disediakan). */
int nus_vm_muat(NusVM *vm, const unsigned char *data, unsigned int panjang,
                char *errbuf, unsigned int errbuf_panjang);

/* Apakah fungsi bernama ini ada? */
int nus_vm_ada_fungsi(NusVM *vm, const char *nama);

/* Panggil fungsi Nusantara. hasil boleh NULL. Kembali 1 berhasil. */
int nus_vm_panggil(NusVM *vm, const char *nama, NusValue *args, int argc,
                   NusValue *hasil);

/* Atur variabel global angka yang sudah ada (mis. status async dari
 * runtime: menyala/ditolak). Kembali 1 bila variabel ditemukan. */
int nus_vm_atur_global_angka(NusVM *vm, const char *nama, double nilai);

/* Atur variabel global teks yang sudah ada (mis. tahap_status:
 * keterangan tahap DSP yang ditampilkan di layar tiap langkah,
 * v16). Kembali 1 bila variabel ditemukan. */
int nus_vm_atur_global_teks(NusVM *vm, const char *nama,
                            const char *nilai);

/* Pesan galat terakhir (atau ""). */
const char *nus_vm_galat(NusVM *vm);

/* Pembuat nilai (kepemilikan berpindah ke pemanggil/VM). */
NusValue nus_kosong(void);
NusValue nus_angka(double x);
NusValue nus_benar_salah(int benar);
NusValue nus_teks(const char *s);
NusValue nus_teks_panjang(const char *s, unsigned int panjang);
NusValue nus_daftar_baru(void);
int nus_daftar_tambah(NusValue daftar, NusValue nilai);

/* Salin (tambah rujukan) dan lepas (kurangi rujukan) nilai. */
NusValue nus_nilai_salin(NusValue v);
void nus_nilai_lepas(NusValue v);

/* Pembaca nilai untuk callback host. */
double nus_ke_angka(NusValue v);
const char *nus_ke_teks(NusValue v); /* NULL bila bukan teks */
int nus_daftar_panjang(NusValue v);
NusValue nus_daftar_ambil(NusValue v, int indeks); /* dipinjamkan */

#endif
