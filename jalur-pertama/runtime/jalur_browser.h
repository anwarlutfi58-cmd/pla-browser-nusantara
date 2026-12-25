/* Mesin browser Bahasa Nusantara jalur pertama, dari nol.
 * Pengurai HTML sendiri + penafsir JavaScript subset aman
 * sendiri. Tanpa WebView, tanpa pustaka HTML/JS orang lain.
 * Hasil urai: baris "jenis\tlabel\ttarget" (tab/baris baru
 * di dalam label di-escape). Jenis: judul, judul2..judul6,
 * paragraf, tautan, tombol, kolom, butir, sel, pilihan,
 * gambar, js, info. Aplikasi Nusantara menampilkannya
 * sebagai daftar tombol asli TalkBack, satu label sekali.
 */
#ifndef NUSANTARA_JALUR_BROWSER_H
#define NUSANTARA_JALUR_BROWSER_H

typedef struct {
    char *data;
    unsigned long panjang;
    unsigned long kapasitas;
} BrTeks;

static void br_tambah_n(BrTeks *t, const char *s, unsigned long n) {
    unsigned long perlu = t->panjang + n + 1;
    if (perlu > t->kapasitas) {
        unsigned long baru = t->kapasitas ? t->kapasitas : 1024;
        char *p;
        while (baru < perlu) baru *= 2;
        p = (char *)malloc(baru);
        if (!p) return;
        if (t->data) {
            memcpy(p, t->data, t->panjang);
            free(t->data);
        }
        t->data = p;
        t->kapasitas = baru;
    }
    memcpy(t->data + t->panjang, s, n);
    t->panjang += n;
    t->data[t->panjang] = 0;
}
static void br_tambah(BrTeks *t, const char *s) {
    if (s) br_tambah_n(t, s, strlen(s));
}
static void br_tambah_c(BrTeks *t, char c) { br_tambah_n(t, &c, 1); }

static int br_huruf_kecil_c(int c) {
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}
static int br_spasi(int c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' ||
           c == '\f';
}
static int br_sama_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (br_huruf_kecil_c((unsigned char)*a) !=
            br_huruf_kecil_c((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == *b;
}
static int br_mengandung_ci(const char *s, const char *cari) {
    unsigned long n = strlen(cari), i;
    if (!s || n == 0) return 0;
    for (; *s; s++) {
        for (i = 0; i < n; i++) {
            if (!s[i] || br_huruf_kecil_c((unsigned char)s[i]) !=
                br_huruf_kecil_c((unsigned char)cari[i])) break;
        }
        if (i == n) return 1;
    }
    return 0;
}

/* ---------- penyelesaian URL relatif ---------- */
static void br_url_selesaikan(const char *dasar, const char *href,
                              char *keluar, unsigned long ukuran) {
    const char *p;
    unsigned long i;
    if (!href) href = "";
    while (br_spasi((unsigned char)*href)) href++;
    {
        /* Tautan hasil DuckDuckGo Lite membungkus alamat
         * asli di parameter uddg; buka bungkusnya. */
        const char *uddg = strstr(href, "uddg=");
        if (uddg && br_mengandung_ci(href, "duckduckgo.com")) {
            char asli[1024];
            unsigned long n = 0;
            const char *q = uddg + 5;
            while (*q && *q != '&' && n < sizeof(asli) - 1) {
                if (*q == '%' && q[1] && q[2]) {
                    int hi = q[1] >= '0' && q[1] <= '9' ? q[1]-'0' :
                        q[1] >= 'a' && q[1] <= 'f' ? q[1]-'a'+10 :
                        q[1] >= 'A' && q[1] <= 'F' ? q[1]-'A'+10 : -1;
                    int lo = q[2] >= '0' && q[2] <= '9' ? q[2]-'0' :
                        q[2] >= 'a' && q[2] <= 'f' ? q[2]-'a'+10 :
                        q[2] >= 'A' && q[2] <= 'F' ? q[2]-'A'+10 : -1;
                    if (hi >= 0 && lo >= 0) {
                        asli[n++] = (char)(hi * 16 + lo);
                        q += 3;
                        continue;
                    }
                }
                asli[n++] = *q++;
            }
            asli[n] = 0;
            if (n > 0) {
                snprintf(keluar, ukuran, "%s", asli);
                return;
            }
        }
    }
    if (br_mengandung_ci(href, "://") &&
        (strncmp(href, "http", 4) == 0 ||
         strncmp(href, "HTTP", 4) == 0)) {
        snprintf(keluar, ukuran, "%s", href);
        return;
    }
    if (href[0] == '/' && href[1] == '/') {
        /* Skema mengikuti dasar, bawaan https. */
        const char *skema = "https:";
        if (dasar && strncmp(dasar, "http:", 5) == 0) skema = "http:";
        snprintf(keluar, ukuran, "%s%s", skema, href);
        return;
    }
    if (!dasar || !strstr(dasar, "://")) {
        snprintf(keluar, ukuran, "%s", href);
        return;
    }
    if (href[0] == '#') {
        snprintf(keluar, ukuran, "%s%s", dasar, href);
        return;
    }
    if (href[0] == '/') {
        p = strstr(dasar, "://") + 3;
        while (*p && *p != '/') p++;
        i = (unsigned long)(p - dasar);
        if (i >= ukuran) i = ukuran - 1;
        memcpy(keluar, dasar, i);
        keluar[i] = 0;
        snprintf(keluar + i, ukuran - i, "%s", href);
        return;
    }
    if (href[0] == '?') {
        p = dasar;
        while (*p && *p != '?' && *p != '#') p++;
        i = (unsigned long)(p - dasar);
        if (i >= ukuran) i = ukuran - 1;
        memcpy(keluar, dasar, i);
        keluar[i] = 0;
        snprintf(keluar + i, ukuran - i, "%s", href);
        return;
    }
    /* Relatif terhadap folder dasar; ../ dan ./ dirapikan. */
    {
        char folder[1024];
        const char *akhir = NULL;
        const char *q;
        for (q = dasar; *q; q++) if (*q == '/') akhir = q;
        if (!akhir) akhir = dasar + strlen(dasar);
        i = (unsigned long)(akhir - dasar) + 1;
        if (i >= sizeof(folder)) i = sizeof(folder) - 1;
        memcpy(folder, dasar, i);
        folder[i] = 0;
        while (strncmp(href, "../", 3) == 0) {
            unsigned long n = strlen(folder);
            href += 3;
            if (n > 1) {
                folder[n - 1] = 0;
                q = folder + strlen(folder);
                while (q > folder && q[-1] != '/') q--;
                folder[q - folder] = 0;
            }
        }
        while (strncmp(href, "./", 2) == 0) href += 2;
        snprintf(keluar, ukuran, "%s%s", folder, href);
    }
}

/* ---------- pemblokir iklan/pelacak dasar ---------- */
static int br_domain_iklan(const char *url) {
    static const char *const domain[] = {
        "doubleclick.net", "googlesyndication.com",
        "googleadservices.com", "adservice.google.",
        "amazon-adsystem.com", "ads.yahoo.com",
        "connect.facebook.net", "analytics.twitter.com",
        "scorecardresearch.com", "taboola.com",
        "outbrain.com", "criteo.com", "adsrvr.org",
        "adnxs.com", "moatads.com", "quantserve.com",
        "hotjar.com", "mixpanel.com", "segment.io",
        "googletagmanager.com", "google-analytics.com",
        NULL
    };
    int i;
    if (!url) return 0;
    for (i = 0; domain[i]; i++)
        if (br_mengandung_ci(url, domain[i])) return 1;
    return 0;
}
static int br_kelas_iklan(const char *kelas_id) {
    static const char *const kata[] = {
        "advert", "adsbygoogle", "ad-banner", "banner-ad",
        "sponsored", "promo-box", "iklan", "tracker",
        "cookie-banner", "popup-ad", NULL
    };
    int i;
    if (!kelas_id) return 0;
    for (i = 0; kata[i]; i++)
        if (br_mengandung_ci(kelas_id, kata[i])) return 1;
    return 0;
}

/* ---------- JavaScript subset aman, mesin sendiri ----------
 * Mendukung: var/let/const, penugasan, angka/teks/benar/
 * salah, + - * / % == != < <= > >= && || !, kurung,
 * document.write(...), alert(...), console.log(...),
 * document.title baca/tulis, if/else sederhana.
 * Tanpa akses jaringan/berkas; batas langkah ketat.
 * Hasil document.write/alert menjadi baris jenis "js".
 */
typedef struct {
    const char *p;
    int langkah;
    char judul[256];
    BrTeks *keluar;
    struct { char nama[48]; double angka; char teks[512];
             int jenis; } var[64];
    int jumlah_var;
} BrJs;

typedef struct { double angka; char teks[512]; int jenis; } BrNilai;
/* jenis: 0 angka, 1 teks, 2 benar-salah */

static BrNilai br_js_ungkap(BrJs *js);

static void br_js_lewati(BrJs *js) {
    for (;;) {
        while (br_spasi((unsigned char)*js->p)) js->p++;
        if (js->p[0] == '/' && js->p[1] == '/') {
            while (*js->p && *js->p != '\n') js->p++;
            continue;
        }
        if (js->p[0] == '/' && js->p[1] == '*') {
            js->p += 2;
            while (*js->p && !(js->p[0] == '*' && js->p[1] == '/'))
                js->p++;
            if (*js->p) js->p += 2;
            continue;
        }
        break;
    }
}
static int br_js_makan(BrJs *js, const char *kata) {
    unsigned long n = strlen(kata);
    br_js_lewati(js);
    if (strncmp(js->p, kata, n) == 0) {
        char sesudah = js->p[n];
        if ((kata[0] >= 'a' && kata[0] <= 'z') &&
            ((sesudah >= 'a' && sesudah <= 'z') ||
             (sesudah >= 'A' && sesudah <= 'Z') ||
             (sesudah >= '0' && sesudah <= '9') ||
             sesudah == '_' || sesudah == '$'))
            return 0;
        js->p += n;
        return 1;
    }
    return 0;
}
static BrNilai br_nilai_angka(double x) {
    BrNilai v; v.angka = x; v.teks[0] = 0; v.jenis = 0; return v;
}
static BrNilai br_nilai_teks(const char *s) {
    BrNilai v; v.angka = 0; v.jenis = 1;
    snprintf(v.teks, sizeof(v.teks), "%s", s ? s : "");
    return v;
}
static double br_nilai_ke_angka(BrNilai v) {
    if (v.jenis == 1) {
        double x = 0, pecahan = 0.1;
        const char *p = v.teks;
        int negatif = 0, ada = 0;
        while (br_spasi((unsigned char)*p)) p++;
        if (*p == '-') { negatif = 1; p++; }
        while (*p >= '0' && *p <= '9') {
            x = x * 10 + (*p - '0'); p++; ada = 1;
        }
        if (*p == '.') {
            p++;
            while (*p >= '0' && *p <= '9') {
                x += (*p - '0') * pecahan;
                pecahan /= 10; p++; ada = 1;
            }
        }
        return ada ? (negatif ? -x : x) : 0;
    }
    return v.angka;
}
static void br_nilai_ke_teks(BrNilai v, char *buf,
                             unsigned long ukuran) {
    if (v.jenis == 1) snprintf(buf, ukuran, "%s", v.teks);
    else if (v.jenis == 2)
        snprintf(buf, ukuran, "%s", v.angka ? "true" : "false");
    else if (v.angka == (double)(long long)v.angka)
        snprintf(buf, ukuran, "%lld", (long long)v.angka);
    else snprintf(buf, ukuran, "%g", v.angka);
}
static int br_nilai_benar(BrNilai v) {
    if (v.jenis == 1) return v.teks[0] != 0;
    return v.angka != 0;
}
static int br_js_cari_var(BrJs *js, const char *nama) {
    int i;
    for (i = 0; i < js->jumlah_var; i++)
        if (strcmp(js->var[i].nama, nama) == 0) return i;
    return -1;
}
static void br_js_simpan_var(BrJs *js, const char *nama,
                             BrNilai v) {
    int i = br_js_cari_var(js, nama);
    if (i < 0) {
        if (js->jumlah_var >= 64) return;
        i = js->jumlah_var++;
        snprintf(js->var[i].nama, sizeof(js->var[i].nama),
                 "%s", nama);
    }
    js->var[i].angka = v.angka;
    js->var[i].jenis = v.jenis;
    snprintf(js->var[i].teks, sizeof(js->var[i].teks),
             "%s", v.teks);
}
static void br_keluarkan(BrTeks *keluar, const char *jenis,
                         const char *label, const char *target);

static BrNilai br_js_atom(BrJs *js) {
    char nama[64];
    int n = 0;
    br_js_lewati(js);
    if (++js->langkah > 20000) return br_nilai_angka(0);
    if (*js->p == '(') {
        BrNilai v;
        js->p++;
        v = br_js_ungkap(js);
        br_js_makan(js, ")");
        return v;
    }
    if (*js->p == '"' || *js->p == '\'' || *js->p == '`') {
        char kutip = *js->p++;
        char buf[512];
        int i = 0;
        while (*js->p && *js->p != kutip && i < 500) {
            if (*js->p == '\\' && js->p[1]) {
                js->p++;
                buf[i++] = *js->p == 'n' ? '\n' :
                           *js->p == 't' ? '\t' : *js->p;
                js->p++;
            } else buf[i++] = *js->p++;
        }
        buf[i] = 0;
        if (*js->p == kutip) js->p++;
        return br_nilai_teks(buf);
    }
    if ((*js->p >= '0' && *js->p <= '9') ||
        (*js->p == '.' && js->p[1] >= '0' && js->p[1] <= '9')) {
        double x = 0, pecahan = 0.1;
        while (*js->p >= '0' && *js->p <= '9')
            x = x * 10 + (*js->p++ - '0');
        if (*js->p == '.') {
            js->p++;
            while (*js->p >= '0' && *js->p <= '9') {
                x += (*js->p++ - '0') * pecahan;
                pecahan /= 10;
            }
        }
        return br_nilai_angka(x);
    }
    while ((*js->p >= 'a' && *js->p <= 'z') ||
           (*js->p >= 'A' && *js->p <= 'Z') ||
           (*js->p >= '0' && *js->p <= '9') ||
           *js->p == '_' || *js->p == '$' || *js->p == '.') {
        if (n < 62) nama[n++] = *js->p;
        js->p++;
    }
    nama[n] = 0;
    if (strcmp(nama, "true") == 0) {
        BrNilai v = br_nilai_angka(1); v.jenis = 2; return v;
    }
    if (strcmp(nama, "false") == 0) {
        BrNilai v = br_nilai_angka(0); v.jenis = 2; return v;
    }
    if (strcmp(nama, "document.title") == 0)
        return br_nilai_teks(js->judul);
    if (strcmp(nama, "document.write") == 0 ||
        strcmp(nama, "alert") == 0 ||
        strcmp(nama, "console.log") == 0) {
        char gabung[1024] = "";
        if (br_js_makan(js, "(")) {
            for (;;) {
                BrNilai v = br_js_ungkap(js);
                char buf[512];
                br_nilai_ke_teks(v, buf, sizeof(buf));
                snprintf(gabung + strlen(gabung),
                         sizeof(gabung) - strlen(gabung),
                         "%s", buf);
                if (!br_js_makan(js, ",")) break;
            }
            br_js_makan(js, ")");
        }
        if (gabung[0] && js->keluar)
            br_keluarkan(js->keluar, "js", gabung, "");
        return br_nilai_angka(0);
    }
    {
        int i = br_js_cari_var(js, nama);
        if (i >= 0) {
            BrNilai v;
            v.angka = js->var[i].angka;
            v.jenis = js->var[i].jenis;
            snprintf(v.teks, sizeof(v.teks), "%s",
                     js->var[i].teks);
            return v;
        }
    }
    /* Nama tak dikenal: lewati panggilan kurungnya. */
    if (br_js_makan(js, "(")) {
        int dalam = 1;
        while (*js->p && dalam > 0) {
            if (*js->p == '(') dalam++;
            else if (*js->p == ')') dalam--;
            js->p++;
        }
    }
    return br_nilai_angka(0);
}
static BrNilai br_js_uner(BrJs *js) {
    if (br_js_makan(js, "!")) {
        BrNilai v = br_js_uner(js);
        BrNilai r = br_nilai_angka(br_nilai_benar(v) ? 0 : 1);
        r.jenis = 2;
        return r;
    }
    if (br_js_makan(js, "-"))
        return br_nilai_angka(
            -br_nilai_ke_angka(br_js_uner(js)));
    return br_js_atom(js);
}
static BrNilai br_js_kali(BrJs *js) {
    BrNilai kiri = br_js_uner(js);
    for (;;) {
        if (br_js_makan(js, "*"))
            kiri = br_nilai_angka(br_nilai_ke_angka(kiri) *
                br_nilai_ke_angka(br_js_uner(js)));
        else if (br_js_makan(js, "/")) {
            double b = br_nilai_ke_angka(br_js_uner(js));
            kiri = br_nilai_angka(b != 0 ?
                br_nilai_ke_angka(kiri) / b : 0);
        } else if (br_js_makan(js, "%")) {
            long long a = (long long)br_nilai_ke_angka(kiri);
            long long b = (long long)
                br_nilai_ke_angka(br_js_uner(js));
            kiri = br_nilai_angka(b != 0 ? (double)(a % b) : 0);
        } else break;
    }
    return kiri;
}
static BrNilai br_js_tambah(BrJs *js) {
    BrNilai kiri = br_js_kali(js);
    for (;;) {
        if (br_js_makan(js, "+")) {
            BrNilai kanan = br_js_kali(js);
            if (kiri.jenis == 1 || kanan.jenis == 1) {
                char a[512], b[512], gabung[1024];
                br_nilai_ke_teks(kiri, a, sizeof(a));
                br_nilai_ke_teks(kanan, b, sizeof(b));
                snprintf(gabung, sizeof(gabung), "%s%s", a, b);
                kiri = br_nilai_teks(gabung);
            } else kiri = br_nilai_angka(kiri.angka +
                                         kanan.angka);
        } else if (br_js_makan(js, "-"))
            kiri = br_nilai_angka(br_nilai_ke_angka(kiri) -
                br_nilai_ke_angka(br_js_kali(js)));
        else break;
    }
    return kiri;
}
static BrNilai br_js_banding(BrJs *js) {
    BrNilai kiri = br_js_tambah(js);
    const char *op = NULL;
    if (br_js_makan(js, "===")) op = "==";
    else if (br_js_makan(js, "!==")) op = "!=";
    else if (br_js_makan(js, "==")) op = "==";
    else if (br_js_makan(js, "!=")) op = "!=";
    else if (br_js_makan(js, "<=")) op = "<=";
    else if (br_js_makan(js, ">=")) op = ">=";
    else if (br_js_makan(js, "<")) op = "<";
    else if (br_js_makan(js, ">")) op = ">";
    if (!op) return kiri;
    {
        BrNilai kanan = br_js_tambah(js);
        int hasil;
        if (kiri.jenis == 1 && kanan.jenis == 1) {
            int c = strcmp(kiri.teks, kanan.teks);
            hasil = strcmp(op, "==") == 0 ? c == 0 :
                    strcmp(op, "!=") == 0 ? c != 0 :
                    strcmp(op, "<") == 0 ? c < 0 :
                    strcmp(op, ">") == 0 ? c > 0 :
                    strcmp(op, "<=") == 0 ? c <= 0 : c >= 0;
        } else {
            double a = br_nilai_ke_angka(kiri);
            double b = br_nilai_ke_angka(kanan);
            hasil = strcmp(op, "==") == 0 ? a == b :
                    strcmp(op, "!=") == 0 ? a != b :
                    strcmp(op, "<") == 0 ? a < b :
                    strcmp(op, ">") == 0 ? a > b :
                    strcmp(op, "<=") == 0 ? a <= b : a >= b;
        }
        {
            BrNilai r = br_nilai_angka(hasil);
            r.jenis = 2;
            return r;
        }
    }
}
static BrNilai br_js_ungkap(BrJs *js) {
    BrNilai kiri = br_js_banding(js);
    for (;;) {
        if (br_js_makan(js, "&&")) {
            BrNilai kanan = br_js_banding(js);
            kiri = br_nilai_benar(kiri) ? kanan : kiri;
        } else if (br_js_makan(js, "||")) {
            BrNilai kanan = br_js_banding(js);
            kiri = br_nilai_benar(kiri) ? kiri : kanan;
        } else break;
    }
    return kiri;
}
static void br_js_lewati_blok(BrJs *js) {
    int dalam = 0;
    br_js_lewati(js);
    if (*js->p != '{') {
        while (*js->p && *js->p != ';' && *js->p != '}') js->p++;
        if (*js->p == ';') js->p++;
        return;
    }
    while (*js->p) {
        if (*js->p == '{') dalam++;
        else if (*js->p == '}') {
            dalam--;
            js->p++;
            if (dalam == 0) return;
            continue;
        }
        js->p++;
    }
}
static void br_js_jalankan_blok(BrJs *js);

static void br_js_pernyataan(BrJs *js) {
    char nama[64];
    int n = 0;
    const char *simpan;
    if (++js->langkah > 20000) { js->p += strlen(js->p); return; }
    br_js_lewati(js);
    if (!*js->p) return;
    if (*js->p == ';') { js->p++; return; }
    if (*js->p == '{') {
        js->p++;
        br_js_jalankan_blok(js);
        br_js_makan(js, "}");
        return;
    }
    if (br_js_makan(js, "var") || br_js_makan(js, "let") ||
        br_js_makan(js, "const")) {
        for (;;) {
            br_js_lewati(js);
            n = 0;
            while ((*js->p >= 'a' && *js->p <= 'z') ||
                   (*js->p >= 'A' && *js->p <= 'Z') ||
                   (*js->p >= '0' && *js->p <= '9') ||
                   *js->p == '_' || *js->p == '$') {
                if (n < 62) nama[n++] = *js->p;
                js->p++;
            }
            nama[n] = 0;
            if (br_js_makan(js, "="))
                br_js_simpan_var(js, nama, br_js_ungkap(js));
            else br_js_simpan_var(js, nama, br_nilai_angka(0));
            if (!br_js_makan(js, ",")) break;
        }
        br_js_makan(js, ";");
        return;
    }
    if (br_js_makan(js, "if")) {
        BrNilai syarat = br_nilai_angka(0);
        if (br_js_makan(js, "(")) {
            syarat = br_js_ungkap(js);
            br_js_makan(js, ")");
        }
        if (br_nilai_benar(syarat)) {
            br_js_pernyataan(js);
            if (br_js_makan(js, "else")) br_js_lewati_blok(js);
        } else {
            br_js_lewati_blok(js);
            if (br_js_makan(js, "else")) br_js_pernyataan(js);
        }
        return;
    }
    /* Penugasan nama = ungkapan / document.title = ... */
    simpan = js->p;
    n = 0;
    while ((*js->p >= 'a' && *js->p <= 'z') ||
           (*js->p >= 'A' && *js->p <= 'Z') ||
           (*js->p >= '0' && *js->p <= '9') ||
           *js->p == '_' || *js->p == '$' || *js->p == '.') {
        if (n < 62) nama[n++] = *js->p;
        js->p++;
    }
    nama[n] = 0;
    br_js_lewati(js);
    if (*js->p == '=' && js->p[1] != '=' && n > 0) {
        BrNilai v;
        js->p++;
        v = br_js_ungkap(js);
        if (strcmp(nama, "document.title") == 0)
            br_nilai_ke_teks(v, js->judul, sizeof(js->judul));
        else br_js_simpan_var(js, nama, v);
        br_js_makan(js, ";");
        return;
    }
    js->p = simpan;
    (void)br_js_ungkap(js);
    br_js_makan(js, ";");
}
static void br_js_jalankan_blok(BrJs *js) {
    for (;;) {
        br_js_lewati(js);
        if (!*js->p || *js->p == '}') return;
        br_js_pernyataan(js);
        if (js->langkah > 20000) return;
    }
}

/* ---------- pengurai HTML ---------- */
static char br_baris_terakhir[2600];
static int br_jumlah_bagian;
static void br_keluarkan(BrTeks *keluar, const char *jenis,
                         const char *label, const char *target) {
    const char *p;
    /* Rapikan spasi label; kosong tidak dikeluarkan. */
    char bersih[2048];
    unsigned long i = 0;
    int spasi_terakhir = 1;
    if (!label) label = "";
    for (p = label; *p && i < sizeof(bersih) - 2; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '\t' || c == '\n' || c == '\r' || c == ' ') {
            if (!spasi_terakhir) bersih[i++] = ' ';
            spasi_terakhir = 1;
        } else {
            bersih[i++] = (char)c;
            spasi_terakhir = 0;
        }
    }
    while (i > 0 && bersih[i - 1] == ' ') i--;
    bersih[i] = 0;
    if (i == 0) return;
    if (br_jumlah_bagian >= 2000) return;
    {
        char kunci[2600];
        snprintf(kunci, sizeof(kunci), "%s\t%s\t%s", jenis,
                 bersih, target ? target : "");
        if (strcmp(kunci, br_baris_terakhir) == 0) return;
        snprintf(br_baris_terakhir, sizeof(br_baris_terakhir),
                 "%s", kunci);
    }
    br_jumlah_bagian++;
    br_tambah(keluar, jenis);
    br_tambah_c(keluar, '\t');
    for (p = bersih; *p; p++) {
        if (*p == '\\') br_tambah(keluar, "\\\\");
        else br_tambah_c(keluar, *p);
    }
    br_tambah_c(keluar, '\t');
    if (target) {
        for (p = target; *p; p++) {
            if (*p == '\t' || *p == '\n' || *p == '\r')
                br_tambah_c(keluar, ' ');
            else if (*p == '\\') br_tambah(keluar, "\\\\");
            else br_tambah_c(keluar, *p);
        }
    }
    br_tambah_c(keluar, '\n');
}

/* Dekode entitas HTML ke teks biasa (UTF-8). */
static void br_entitas(BrTeks *t, const char *s, unsigned long n) {
    unsigned long i = 0;
    while (i < n) {
        if (s[i] == '&') {
            unsigned long j = i + 1;
            char nama[16];
            unsigned long m = 0;
            while (j < n && s[j] != ';' && j - i < 12) j++;
            if (j < n && s[j] == ';' && j > i + 1) {
                unsigned long k;
                for (k = i + 1; k < j && m < 14; k++)
                    nama[m++] = s[k];
                nama[m] = 0;
                if (strcmp(nama, "amp") == 0) br_tambah_c(t, '&');
                else if (strcmp(nama, "lt") == 0) br_tambah_c(t, '<');
                else if (strcmp(nama, "gt") == 0) br_tambah_c(t, '>');
                else if (strcmp(nama, "quot") == 0) br_tambah_c(t, '"');
                else if (strcmp(nama, "apos") == 0) br_tambah_c(t, '\'');
                else if (strcmp(nama, "nbsp") == 0) br_tambah_c(t, ' ');
                else if (strcmp(nama, "copy") == 0)
                    br_tambah(t, "\xc2\xa9");
                else if (nama[0] == '#') {
                    long kode = 0;
                    const char *q = nama + 1;
                    int hex = (*q == 'x' || *q == 'X');
                    if (hex) q++;
                    for (; *q; q++) {
                        int d = (*q >= '0' && *q <= '9') ? *q - '0' :
                            (*q >= 'a' && *q <= 'f') ? *q - 'a' + 10 :
                            (*q >= 'A' && *q <= 'F') ? *q - 'A' + 10 : -1;
                        if (d < 0) break;
                        kode = kode * (hex ? 16 : 10) + d;
                    }
                    if (kode > 0 && kode < 128)
                        br_tambah_c(t, (char)kode);
                    else if (kode >= 128 && kode < 2048) {
                        br_tambah_c(t, (char)(0xC0 | (kode >> 6)));
                        br_tambah_c(t, (char)(0x80 | (kode & 63)));
                    } else if (kode >= 2048 && kode < 65536) {
                        br_tambah_c(t, (char)(0xE0 | (kode >> 12)));
                        br_tambah_c(t, (char)(0x80 | ((kode >> 6) & 63)));
                        br_tambah_c(t, (char)(0x80 | (kode & 63)));
                    } else br_tambah_c(t, ' ');
                } else {
                    br_tambah_n(t, s + i, j - i + 1);
                }
                i = j + 1;
                continue;
            }
        }
        br_tambah_c(t, s[i]);
        i++;
    }
}

typedef struct {
    char tag[24];
    char href[1024];
    char aksi_form[1024];
    BrTeks isi;
    int lewati; /* di dalam script/style/iklan */
} BrBingkai;

static const char *br_jenis_tag(const char *tag) {
    if (strcmp(tag, "title") == 0) return "judul";
    if (strcmp(tag, "h1") == 0) return "judul1";
    if (strcmp(tag, "h2") == 0) return "judul2";
    if (strcmp(tag, "h3") == 0) return "judul3";
    if (strcmp(tag, "h4") == 0) return "judul4";
    if (strcmp(tag, "h5") == 0) return "judul5";
    if (strcmp(tag, "h6") == 0) return "judul6";
    if (strcmp(tag, "p") == 0) return "paragraf";
    if (strcmp(tag, "li") == 0) return "butir";
    if (strcmp(tag, "a") == 0) return "tautan";
    if (strcmp(tag, "button") == 0) return "tombol";
    if (strcmp(tag, "td") == 0 || strcmp(tag, "th") == 0)
        return "sel";
    if (strcmp(tag, "option") == 0) return "pilihan";
    if (strcmp(tag, "label") == 0) return "paragraf";
    if (strcmp(tag, "blockquote") == 0) return "paragraf";
    if (strcmp(tag, "figcaption") == 0) return "paragraf";
    if (strcmp(tag, "summary") == 0) return "tombol";
    return NULL;
}
static int br_tag_blok(const char *tag) {
    static const char *const blok[] = {
        "div", "section", "article", "main", "header",
        "footer", "nav", "ul", "ol", "table", "tr",
        "form", "fieldset", "figure", "aside", "body",
        "html", "head", NULL
    };
    int i;
    for (i = 0; blok[i]; i++)
        if (strcmp(tag, blok[i]) == 0) return 1;
    return 0;
}

/* Ambil atribut dari teks di dalam < ... >. */
static void br_atribut(const char *dalam, const char *nama,
                       char *keluar, unsigned long ukuran) {
    unsigned long n = strlen(nama);
    const char *p = dalam;
    keluar[0] = 0;
    while (*p) {
        while (br_spasi((unsigned char)*p)) p++;
        if (!*p || *p == '/') break;
        {
            const char *awal = p;
            unsigned long panjang_nama;
            while (*p && !br_spasi((unsigned char)*p) &&
                   *p != '=' && *p != '/') p++;
            panjang_nama = (unsigned long)(p - awal);
            while (br_spasi((unsigned char)*p)) p++;
            if (*p == '=') {
                p++;
                while (br_spasi((unsigned char)*p)) p++;
                if (*p == '"' || *p == '\'') {
                    char kutip = *p++;
                    const char *nilai = p;
                    while (*p && *p != kutip) p++;
                    if (panjang_nama == n) {
                        unsigned long k;
                        int sama = 1;
                        for (k = 0; k < n; k++)
                            if (br_huruf_kecil_c(
                                    (unsigned char)awal[k]) !=
                                nama[k]) sama = 0;
                        if (sama) {
                            BrTeks t;
                            t.data = NULL; t.panjang = 0;
                            t.kapasitas = 0;
                            br_entitas(&t, nilai,
                                       (unsigned long)(p - nilai));
                            snprintf(keluar, ukuran, "%s",
                                     t.data ? t.data : "");
                            free(t.data);
                            return;
                        }
                    }
                    if (*p == kutip) p++;
                } else {
                    const char *nilai = p;
                    while (*p && !br_spasi((unsigned char)*p) &&
                           *p != '>') p++;
                    if (panjang_nama == n) {
                        unsigned long k;
                        int sama = 1;
                        for (k = 0; k < n; k++)
                            if (br_huruf_kecil_c(
                                    (unsigned char)awal[k]) !=
                                nama[k]) sama = 0;
                        if (sama) {
                            unsigned long m =
                                (unsigned long)(p - nilai);
                            if (m >= ukuran) m = ukuran - 1;
                            memcpy(keluar, nilai, m);
                            keluar[m] = 0;
                            return;
                        }
                    }
                }
            }
        }
    }
}

static char *br_urai_html(const char *html, const char *url_dasar,
                          int *diblokir_keluar) {
    BrTeks keluar;
    BrBingkai tumpuk[64];
    int dalam = 0;
    int diblokir = 0;
    const char *p = html ? html : "";
    char judul_halaman[256] = "";
    char aksi_form_aktif[1024] = "";
    keluar.data = NULL; keluar.panjang = 0; keluar.kapasitas = 0;
    br_baris_terakhir[0] = 0;
    br_jumlah_bagian = 0;
    memset(tumpuk, 0, sizeof(tumpuk));

    while (*p) {
        if (*p != '<') {
            const char *awal = p;
            while (*p && *p != '<') p++;
            if (dalam > 0) {
                BrBingkai *atas = &tumpuk[dalam - 1];
                if (!atas->lewati)
                    br_entitas(&atas->isi, awal,
                               (unsigned long)(p - awal));
                else if (strcmp(atas->tag, "script") == 0) {
                    /* Kumpulkan untuk mesin JS sendiri. */
                    br_tambah_n(&atas->isi, awal,
                                (unsigned long)(p - awal));
                }
            } else {
                BrTeks t;
                t.data = NULL; t.panjang = 0; t.kapasitas = 0;
                br_entitas(&t, awal, (unsigned long)(p - awal));
                if (t.data) br_keluarkan(&keluar, "paragraf",
                                          t.data, "");
                free(t.data);
            }
            continue;
        }
        /* Komentar / doctype. */
        if (strncmp(p, "<!--", 4) == 0) {
            const char *akhir = strstr(p + 4, "-->");
            p = akhir ? akhir + 3 : p + strlen(p);
            continue;
        }
        if (p[1] == '!' || p[1] == '?') {
            while (*p && *p != '>') p++;
            if (*p) p++;
            continue;
        }
        {
            int tutup = (p[1] == '/');
            const char *q = p + (tutup ? 2 : 1);
            char tag[24];
            int tn = 0;
            const char *dalam_tag;
            char isi_tag[4096];
            unsigned long m = 0;
            int kutip = 0;
            while ((*q >= 'a' && *q <= 'z') ||
                   (*q >= 'A' && *q <= 'Z') ||
                   (*q >= '0' && *q <= '9')) {
                if (tn < 22)
                    tag[tn++] = (char)br_huruf_kecil_c(
                        (unsigned char)*q);
                q++;
            }
            tag[tn] = 0;
            dalam_tag = q;
            while (*q && (kutip || *q != '>')) {
                if (kutip) {
                    if (*q == kutip) kutip = 0;
                } else if (*q == '"' || *q == '\'') kutip = *q;
                q++;
            }
            {
                unsigned long panjang =
                    (unsigned long)(q - dalam_tag);
                if (panjang >= sizeof(isi_tag))
                    panjang = sizeof(isi_tag) - 1;
                memcpy(isi_tag, dalam_tag, panjang);
                isi_tag[panjang] = 0;
                (void)m;
            }
            p = *q == '>' ? q + 1 : q;
            if (tn == 0) continue;

            if (tutup) {
                int i;
                for (i = dalam - 1; i >= 0; i--) {
                    if (strcmp(tumpuk[i].tag, tag) == 0) break;
                }
                if (i < 0) continue;
                while (dalam > i) {
                    BrBingkai *b = &tumpuk[dalam - 1];
                    const char *jenis = br_jenis_tag(b->tag);
                    if (strcmp(b->tag, "script") == 0 &&
                        b->isi.data && b->isi.panjang > 0 &&
                        b->isi.panjang < 200000) {
                        BrJs js;
                        memset(&js, 0, sizeof(js));
                        js.p = b->isi.data;
                        js.keluar = &keluar;
                        snprintf(js.judul, sizeof(js.judul),
                                 "%s", judul_halaman);
                        br_js_jalankan_blok(&js);
                        snprintf(judul_halaman,
                                 sizeof(judul_halaman), "%s",
                                 js.judul);
                    } else if (jenis && !b->lewati && b->isi.data) {
                        if (strcmp(b->tag, "title") == 0)
                            snprintf(judul_halaman,
                                     sizeof(judul_halaman),
                                     "%s", b->isi.data);
                        br_keluarkan(&keluar, jenis, b->isi.data,
                                     b->href);
                    } else if (!b->lewati && b->isi.data &&
                               dalam >= 2 &&
                               !br_tag_blok(b->tag)) {
                        /* Inline: teruskan teks ke induk. */
                        br_tambah(&tumpuk[dalam - 2].isi,
                                  b->isi.data);
                    } else if (!b->lewati && b->isi.data &&
                               br_tag_blok(b->tag)) {
                        br_keluarkan(&keluar, "paragraf",
                                     b->isi.data, "");
                    }
                    if (strcmp(b->tag, "form") == 0)
                        aksi_form_aktif[0] = 0;
                    free(b->isi.data);
                    b->isi.data = NULL;
                    b->isi.panjang = 0;
                    b->isi.kapasitas = 0;
                    dalam--;
                }
                continue;
            }

            /* Tag buka. */
            {
                char href[1024], kelas[512], id[256], src[1024];
                char alt[512], nama_input[256], tipe[64];
                char placeholder[512], nilai[512];
                int lewati = dalam > 0 &&
                             tumpuk[dalam - 1].lewati &&
                             strcmp(tumpuk[dalam - 1].tag,
                                    "script") != 0;
                br_atribut(isi_tag, "href", href, sizeof(href));
                br_atribut(isi_tag, "class", kelas, sizeof(kelas));
                br_atribut(isi_tag, "id", id, sizeof(id));
                br_atribut(isi_tag, "src", src, sizeof(src));
                if (br_kelas_iklan(kelas) || br_kelas_iklan(id) ||
                    br_domain_iklan(href) || br_domain_iklan(src)) {
                    lewati = 1;
                    diblokir++;
                }
                if (strcmp(tag, "style") == 0 ||
                    strcmp(tag, "noscript") == 0 ||
                    strcmp(tag, "svg") == 0 ||
                    strcmp(tag, "iframe") == 0)
                    lewati = 1;
                if (strcmp(tag, "br") == 0) {
                    if (dalam > 0 && !tumpuk[dalam - 1].lewati)
                        br_tambah_c(&tumpuk[dalam - 1].isi, ' ');
                    continue;
                }
                if (strcmp(tag, "img") == 0) {
                    br_atribut(isi_tag, "alt", alt, sizeof(alt));
                    if (!lewati && alt[0]) {
                        char target[1024];
                        br_url_selesaikan(url_dasar, src, target,
                                          sizeof(target));
                        br_keluarkan(&keluar, "gambar", alt,
                                     target);
                    }
                    continue;
                }
                if (strcmp(tag, "input") == 0 ||
                    strcmp(tag, "textarea") == 0 ||
                    strcmp(tag, "select") == 0) {
                    if (!lewati) {
                        char label[1024], target[2048];
                        br_atribut(isi_tag, "name", nama_input,
                                   sizeof(nama_input));
                        br_atribut(isi_tag, "type", tipe,
                                   sizeof(tipe));
                        br_atribut(isi_tag, "placeholder",
                                   placeholder,
                                   sizeof(placeholder));
                        br_atribut(isi_tag, "value", nilai,
                                   sizeof(nilai));
                        br_atribut(isi_tag, "aria-label", alt,
                                   sizeof(alt));
                        if (strcmp(tipe, "hidden") == 0 ||
                            (strcmp(tipe, "checkbox") == 0 &&
                            !alt[0] && !placeholder[0]))
                            continue;
                        snprintf(label, sizeof(label), "%s",
                                 alt[0] ? alt :
                                 (strcmp(tipe, "submit") == 0 ||
                                  strcmp(tipe, "button") == 0) &&
                                 nilai[0] ? nilai :
                                 placeholder[0] ? placeholder :
                                 nama_input[0] ? nama_input :
                                 "Kolom isian");
                        snprintf(target, sizeof(target),
                                 "%s|%s|%s", aksi_form_aktif,
                                 nama_input,
                                 tipe[0] ? tipe : "text");
                        br_keluarkan(&keluar,
                            strcmp(tipe, "submit") == 0 ||
                            strcmp(tipe, "button") == 0 ?
                            "tombol" : "kolom",
                            label, target);
                    }
                    if (strcmp(tag, "input") == 0) continue;
                }
                if (strcmp(tag, "form") == 0) {
                    char aksi[1024];
                    br_atribut(isi_tag, "action", aksi,
                               sizeof(aksi));
                    br_url_selesaikan(url_dasar,
                                      aksi[0] ? aksi : url_dasar,
                                      aksi_form_aktif,
                                      sizeof(aksi_form_aktif));
                }
                if (strcmp(tag, "meta") == 0 ||
                    strcmp(tag, "link") == 0 ||
                    strcmp(tag, "hr") == 0 ||
                    strcmp(tag, "source") == 0 ||
                    strcmp(tag, "track") == 0 ||
                    strcmp(tag, "wbr") == 0 ||
                    strcmp(tag, "col") == 0 ||
                    strcmp(tag, "base") == 0)
                    continue;
                if (dalam >= 64) continue;
                {
                    BrBingkai *b = &tumpuk[dalam++];
                    memset(b, 0, sizeof(*b));
                    snprintf(b->tag, sizeof(b->tag), "%s", tag);
                    b->lewati = lewati ||
                        strcmp(tag, "script") == 0;
                    if (strcmp(tag, "a") == 0 && href[0])
                        br_url_selesaikan(url_dasar, href,
                                          b->href,
                                          sizeof(b->href));
                    snprintf(b->aksi_form, sizeof(b->aksi_form),
                             "%s", aksi_form_aktif);
                }
            }
        }
    }
    while (dalam > 0) {
        BrBingkai *b = &tumpuk[dalam - 1];
        const char *jenis = br_jenis_tag(b->tag);
        if (jenis && !b->lewati && b->isi.data)
            br_keluarkan(&keluar, jenis, b->isi.data, b->href);
        free(b->isi.data);
        dalam--;
    }
    if (diblokir > 0) {
        char info[128];
        snprintf(info, sizeof(info),
                 "%d iklan atau pelacak diblokir", diblokir);
        br_keluarkan(&keluar, "info", info, "");
    }
    if (diblokir_keluar) *diblokir_keluar = diblokir;
    if (!keluar.data) {
        keluar.data = (char *)malloc(1);
        if (keluar.data) keluar.data[0] = 0;
    }
    return keluar.data;
}

/* ---------- jembatan host Nusantara ---------- */
static int browser_host_coba(const char *nama, NusValue *args,
                             int argc, NusValue *keluar) {
    if (strcmp(nama, "browser_urai") == 0) {
        const char *html = argc > 0 ? nus_ke_teks(args[0]) : "";
        const char *url = argc > 1 ? nus_ke_teks(args[1]) : "";
        int diblokir = 0;
        char *hasil = br_urai_html(html ? html : "",
                                   url ? url : "", &diblokir);
        *keluar = nus_teks(hasil ? hasil : "");
        free(hasil);
        return 1;
    }
    if (strcmp(nama, "browser_url") == 0) {
        char buf[2048];
        br_url_selesaikan(argc > 0 ? nus_ke_teks(args[0]) : "",
                          argc > 1 ? nus_ke_teks(args[1]) : "",
                          buf, sizeof(buf));
        *keluar = nus_teks(buf);
        return 1;
    }
    if (strcmp(nama, "browser_iklan") == 0) {
        const char *url = argc > 0 ? nus_ke_teks(args[0]) : "";
        *keluar = nus_angka(br_domain_iklan(url ? url : "") ?
                            1 : 0);
        return 1;
    }
    return 0;
}

#endif
