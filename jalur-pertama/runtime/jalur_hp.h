/* Jalur HP + mesin media + internet + basis data Nusantara v3.
 *
 * Di-include SATU KALI dari android_main.c tepat sebelum
 * host_nusantara(), sesudah semua pembantu JNI lama
 * (jni_kelas/jni_metode/jni_teks/jni_ada_eksepsi/metode_dari/
 * layanan_sistem/sdk_versi/izin_diberikan/kirim_minta_izin/
 * builder dan baca_teks_java) dan keadaan global `app`
 * (app.aktivitas_java = rujukan global MainActivity,
 * app.java_vm). Berkas ini TIDAK berdiri sendiri.
 *
 * Kejujuran asal-usul: rancangan host, alur, dan format
 * kembaliannya buatan kita; mesin di bawahnya resmi Android
 * (BitmapFactory/Canvas/ColorMatrix, MediaExtractor/
 * MediaMuxer/MediaCodec, MediaMetadataRetriever,
 * SensorManager, LocationManager, BluetoothAdapter,
 * NotificationManager, HttpURLConnection, SQLiteDatabase).
 * Bukan mesin media buatan sendiri.
 *
 * Format kembalian terstruktur: vm.h TIDAK menyediakan
 * pembuat kamus untuk host (hanya nus_teks/nus_daftar_*),
 * jadi hasil terstruktur dikembalikan sebagai TEKS
 * "kunci=nilai;kunci=nilai" (status=ok/gagal selalu kunci
 * pertama). Nilai teks dibersihkan dari ';', '=', dan
 * baris baru agar format tidak rusak.
 *
 * Semua host gagal aman: env/aktivitas/izin/berkas tidak
 * ada -> 0, teks kosong, atau teks status=gagal;...;
 * eksepsi JNI selalu dibersihkan lewat jni_ada_eksepsi().
 * Setiap entri tabel JNI diperiksa tidak NULL sebelum
 * dipanggil, agar harness JNIEnv tiruan (entri baru = NULL)
 * tidak crash.
 *
 * Utas: operasi berkas/media/basis data SINKRON di utas
 * pemanggil. Pemanggil Nusantara sebaiknya memanggilnya
 * dari alur kerja latar dan memakai kerja_latar() untuk
 * kemajuan; memanggil dari gambar()/sentuh() akan menahan
 * utas itu selama operasi. Khusus internet_*: pekerjaan
 * jaringan dijalankan di utas native sendiri lalu pemanggil
 * menunggu dengan batas waktu, supaya tidak kena
 * NetworkOnMainThreadException bila dipanggil dari utas UI;
 * tetapi pemanggil tetap menunggu (UI bisa terasa membeku
 * selama menunggu), jadi aplikasi sungguhan tetap sebaiknya
 * memanggilnya bukan dari gambar()/sentuh().
 *
 * Indeks tabel JNI BARU di berkas ini (diverifikasi terhadap
 * jni.h resmi JDK setempat 2026-12-21 dengan offsetof;
 * runtime/uji_indeks_jni.c belum memuatnya, dijaga daftar
 * di uji/test_jni.py):
 *   52 CallLongMethod, 58 CallDoubleMethod,
 *   94 GetFieldID, 95 GetObjectField, 100 GetIntField,
 *   101 GetLongField, 105 SetBooleanField, 109 SetIntField,
 *   110 SetLongField, 145 GetStaticObjectField,
 *   181 NewFloatArray, 205 GetFloatArrayRegion,
 *   208 SetByteArrayRegion, 213 SetFloatArrayRegion.
 * Indeks lama yang juga dipakai: 6,15,17,23,28,33,34,37,49,
 * 55,61,113,114,167,169,170,172,174,176,184,192,230 dan
 * tabel VM 4 (AttachCurrentThread), 5 (DetachCurrentThread).
 */
#ifndef NUSANTARA_JALUR_HP_H
#define NUSANTARA_JALUR_HP_H

/* libc tambahan yang belum dideklarasikan android_main.c. */
void *realloc(void *p, nus_size_t ukuran);
char *strcat(char *tujuan, const char *sumber);

typedef long long (*FnCallLongMethod)(JNIEnv *, jobject, jmethodID, ...);
typedef double (*FnCallDoubleMethod)(JNIEnv *, jobject, jmethodID, ...);
typedef void *(*FnGetFieldID)(JNIEnv *, jclass, const char *,
                              const char *);
typedef jobject (*FnGetObjectField)(JNIEnv *, jobject, void *);
typedef int (*FnGetIntField)(JNIEnv *, jobject, void *);
typedef long long (*FnGetLongField)(JNIEnv *, jobject, void *);
typedef void (*FnSetBooleanField)(JNIEnv *, jobject, void *,
                                  unsigned char);
typedef void (*FnSetIntField)(JNIEnv *, jobject, void *, int);
typedef void (*FnSetLongField)(JNIEnv *, jobject, void *, long long);
typedef jobject (*FnGetStaticObjectField)(JNIEnv *, jclass, void *);
typedef jarray (*FnNewFloatArray)(JNIEnv *, int);
typedef void (*FnSetFloatArrayRegion)(JNIEnv *, jarray, int, int,
                                      const float *);
typedef jarray (*FnNewByteArrayHp)(JNIEnv *, int);
typedef void (*FnGetFloatArrayRegionHp)(JNIEnv *, jarray, int,
                                        int, float *);
typedef void (*FnSetByteArrayRegionHp)(JNIEnv *, jarray, int,
                                       int, const signed char *);
typedef signed char *(*FnGetByteArrayElementsHp)(JNIEnv *, jarray,
                                                 unsigned char *);
typedef void (*FnReleaseByteArrayElementsHp)(JNIEnv *, jarray,
                                             signed char *, int);

/* Entri tabel JNI atau NULL (harness tiruan). */
static void *hp_fn(JNIEnv *env, int indeks) {
    if (!env) return NULL;
    return tabel_jni(env)[indeks];
}

static const char *hp_arg_teks(NusValue *args, int argc, int i) {
    const char *teks;
    if (!args || i < 0 || i >= argc) return NULL;
    teks = nus_ke_teks(args[i]);
    return (teks && teks[0]) ? teks : NULL;
}
static double hp_arg_angka(NusValue *args, int argc, int i,
                           double bawaan) {
    if (!args || i < 0 || i >= argc) return bawaan;
    return nus_ke_angka(args[i]);
}

/* Salin teks sambil membuang pemisah format kunci=nilai;. */
static void hp_bersih(char *tujuan, int ukuran, const char *sumber) {
    int i = 0;
    if (!tujuan || ukuran <= 0) return;
    tujuan[0] = '\0';
    if (!sumber) return;
    for (; sumber[i] && i < ukuran - 1; i++) {
        char c = sumber[i];
        if (c == ';' || c == '=' || c == '\n' || c == '\r' ||
            c == '\t')
            c = ' ';
        tujuan[i] = c;
    }
    tujuan[i] = '\0';
}

static NusValue hp_status_gagal(const char *sebab) {
    char bersih[240];
    char buf[320];
    hp_bersih(bersih, sizeof(bersih), sebab);
    snprintf(buf, sizeof(buf), "status=gagal;sebab=%s",
             bersih[0] ? bersih : "tidak diketahui");
    return nus_teks(buf);
}

/* Angka bulat dari teks metadata ("12345" -> 12345, gagal 0). */
static long long hp_teks_ke_long(const char *teks) {
    long long hasil = 0;
    int i = 0, negatif = 0, ada = 0;
    if (!teks) return 0;
    if (teks[i] == '-') { negatif = 1; i++; }
    for (; teks[i] >= '0' && teks[i] <= '9'; i++) {
        hasil = hasil * 10 + (teks[i] - '0');
        ada = 1;
        if (hasil > 900000000000LL) break;
    }
    if (!ada) return 0;
    return negatif ? -hasil : hasil;
}

static int hp_sama_jalur(const char *a, const char *b) {
    return a && b && strcmp(a, b) == 0;
}

/* ---------- pembantu panggilan JNI berpola tetap ---------- */
/* Semua mengembalikan 0/NULL + eksepsi dibersihkan bila gagal.
 * Pola nama: hp_<hasil>_<argumen>. */

static jobject hp_obj_teks(JNIEnv *env, jobject objek,
                           const char *kelas_nama, const char *nama,
                           const char *tanda, const char *teks) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    jobject hasil;
    FnCallObjectMethod panggil;
    if (!id || !objek || (teks && !arg)) {
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    panggil = (FnCallObjectMethod)hp_fn(env, 34);
    if (!panggil) { jni_hapus_lokal(env, arg); return NULL; }
    hasil = panggil(env, objek, id, arg);
    jni_hapus_lokal(env, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_obj_obj(JNIEnv *env, jobject objek,
                          const char *kelas_nama, const char *nama,
                          const char *tanda, jobject arg) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject hasil;
    FnCallObjectMethod panggil;
    if (!id || !objek) return NULL;
    panggil = (FnCallObjectMethod)hp_fn(env, 34);
    if (!panggil) return NULL;
    hasil = panggil(env, objek, id, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_obj_int(JNIEnv *env, jobject objek,
                          const char *kelas_nama, const char *nama,
                          const char *tanda, int arg) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject hasil;
    FnCallObjectMethod panggil;
    if (!id || !objek) return NULL;
    panggil = (FnCallObjectMethod)hp_fn(env, 34);
    if (!panggil) return NULL;
    hasil = panggil(env, objek, id, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_obj_long_int(JNIEnv *env, jobject objek,
                               const char *kelas_nama,
                               const char *nama, const char *tanda,
                               long long a, int b) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject hasil;
    FnCallObjectMethod panggil;
    if (!id || !objek) return NULL;
    panggil = (FnCallObjectMethod)hp_fn(env, 34);
    if (!panggil) return NULL;
    hasil = panggil(env, objek, id, a, b);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_obj_teks_obj(JNIEnv *env, jobject objek,
                               const char *kelas_nama,
                               const char *nama, const char *tanda,
                               const char *teks, jobject arg) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject arg_teks = teks ? jni_teks(env, teks) : NULL;
    jobject hasil;
    FnCallObjectMethod panggil;
    if (!id || !objek || (teks && !arg_teks)) {
        jni_hapus_lokal(env, arg_teks);
        return NULL;
    }
    panggil = (FnCallObjectMethod)hp_fn(env, 34);
    if (!panggil) { jni_hapus_lokal(env, arg_teks); return NULL; }
    hasil = panggil(env, objek, id, arg_teks, arg);
    jni_hapus_lokal(env, arg_teks);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}

static int hp_int0(JNIEnv *env, jobject objek, const char *kelas_nama,
                   const char *nama, int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, "()I");
    FnCallIntMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallIntMethod)hp_fn(env, 49);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id);
    return !jni_ada_eksepsi(env);
}
static int hp_int_obj(JNIEnv *env, jobject objek,
                      const char *kelas_nama, const char *nama,
                      const char *tanda, jobject arg, int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallIntMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallIntMethod)hp_fn(env, 49);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id, arg);
    return !jni_ada_eksepsi(env);
}
static int hp_int_obj_int(JNIEnv *env, jobject objek,
                          const char *kelas_nama, const char *nama,
                          const char *tanda, jobject arg, int b,
                          int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallIntMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallIntMethod)hp_fn(env, 49);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id, arg, b);
    return !jni_ada_eksepsi(env);
}
static int hp_int_obj_long(JNIEnv *env, jobject objek,
                           const char *kelas_nama, const char *nama,
                           const char *tanda, jobject arg,
                           long long b, int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallIntMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallIntMethod)hp_fn(env, 49);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id, arg, b);
    return !jni_ada_eksepsi(env);
}
static int hp_int_long(JNIEnv *env, jobject objek,
                       const char *kelas_nama, const char *nama,
                       const char *tanda, long long arg, int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallIntMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallIntMethod)hp_fn(env, 49);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id, arg);
    return !jni_ada_eksepsi(env);
}
static int hp_bool0(JNIEnv *env, jobject objek,
                    const char *kelas_nama, const char *nama,
                    int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, "()Z");
    FnCallBooleanMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallBooleanMethod)hp_fn(env, 37);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id) ? 1 : 0;
    return !jni_ada_eksepsi(env);
}
static int hp_bool_int(JNIEnv *env, jobject objek,
                       const char *kelas_nama, const char *nama,
                       const char *tanda, int arg, int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallBooleanMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallBooleanMethod)hp_fn(env, 37);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id, arg) ? 1 : 0;
    return !jni_ada_eksepsi(env);
}
static int hp_bool_teks(JNIEnv *env, jobject objek,
                        const char *kelas_nama, const char *nama,
                        const char *tanda, const char *teks,
                        int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    FnCallBooleanMethod panggil;
    if (!id || !objek || !hasil || (teks && !arg)) {
        jni_hapus_lokal(env, arg);
        return 0;
    }
    panggil = (FnCallBooleanMethod)hp_fn(env, 37);
    if (!panggil) { jni_hapus_lokal(env, arg); return 0; }
    *hasil = panggil(env, objek, id, arg) ? 1 : 0;
    jni_hapus_lokal(env, arg);
    return !jni_ada_eksepsi(env);
}
static int hp_bool_obj_int_obj(JNIEnv *env, jobject objek,
                               const char *kelas_nama,
                               const char *nama, const char *tanda,
                               jobject a, int b, jobject c,
                               int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallBooleanMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallBooleanMethod)hp_fn(env, 37);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id, a, b, c) ? 1 : 0;
    return !jni_ada_eksepsi(env);
}
static int hp_bool_obj_obj_int(JNIEnv *env, jobject objek,
                               const char *kelas_nama,
                               const char *nama, const char *tanda,
                               jobject a, jobject b, int c,
                               int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallBooleanMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallBooleanMethod)hp_fn(env, 37);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id, a, b, c) ? 1 : 0;
    return !jni_ada_eksepsi(env);
}
static int hp_long0(JNIEnv *env, jobject objek,
                    const char *kelas_nama, const char *nama,
                    long long *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, "()J");
    FnCallLongMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallLongMethod)hp_fn(env, 52);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id);
    return !jni_ada_eksepsi(env);
}
static int hp_double0(JNIEnv *env, jobject objek,
                      const char *kelas_nama, const char *nama,
                      double *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, "()D");
    FnCallDoubleMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallDoubleMethod)hp_fn(env, 58);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id);
    return !jni_ada_eksepsi(env);
}
static int hp_float0(JNIEnv *env, jobject objek,
                     const char *kelas_nama, const char *nama,
                     float *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, "()F");
    FnCallFloatMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallFloatMethod)hp_fn(env, 55);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id);
    return !jni_ada_eksepsi(env);
}

static int hp_void0(JNIEnv *env, jobject objek,
                    const char *kelas_nama, const char *nama) {
    jmethodID id = metode_dari(env, kelas_nama, nama, "()V");
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id);
    return !jni_ada_eksepsi(env);
}
static int hp_void_teks(JNIEnv *env, jobject objek,
                        const char *kelas_nama, const char *nama,
                        const char *tanda, const char *teks) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    FnCallVoidMethod panggil;
    int ok;
    if (!id || !objek || (teks && !arg)) {
        jni_hapus_lokal(env, arg);
        return 0;
    }
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) { jni_hapus_lokal(env, arg); return 0; }
    panggil(env, objek, id, arg);
    jni_hapus_lokal(env, arg);
    ok = !jni_ada_eksepsi(env);
    return ok;
}
static int hp_void_teks_teks(JNIEnv *env, jobject objek,
                             const char *kelas_nama,
                             const char *nama, const char *tanda,
                             const char *a, const char *b) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject arg_a = a ? jni_teks(env, a) : NULL;
    jobject arg_b = b ? jni_teks(env, b) : NULL;
    FnCallVoidMethod panggil;
    int ok;
    if (!id || !objek || (a && !arg_a) || (b && !arg_b)) {
        jni_hapus_lokal(env, arg_a);
        jni_hapus_lokal(env, arg_b);
        return 0;
    }
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) {
        jni_hapus_lokal(env, arg_a);
        jni_hapus_lokal(env, arg_b);
        return 0;
    }
    panggil(env, objek, id, arg_a, arg_b);
    jni_hapus_lokal(env, arg_a);
    jni_hapus_lokal(env, arg_b);
    ok = !jni_ada_eksepsi(env);
    return ok;
}
static int hp_void_obj(JNIEnv *env, jobject objek,
                       const char *kelas_nama, const char *nama,
                       const char *tanda, jobject arg) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, arg);
    return !jni_ada_eksepsi(env);
}
static int hp_void_int(JNIEnv *env, jobject objek,
                       const char *kelas_nama, const char *nama,
                       const char *tanda, int arg) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, arg);
    return !jni_ada_eksepsi(env);
}
static int hp_void_obj_int(JNIEnv *env, jobject objek,
                           const char *kelas_nama, const char *nama,
                           const char *tanda, jobject a, int b) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, a, b);
    return !jni_ada_eksepsi(env);
}
static int hp_void_int_obj_obj(JNIEnv *env, jobject objek,
                               const char *kelas_nama,
                               const char *nama, const char *tanda,
                               int a, jobject b, jobject c) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, a, b, c);
    return !jni_ada_eksepsi(env);
}
static int hp_void_int_bool(JNIEnv *env, jobject objek,
                            const char *kelas_nama,
                            const char *nama, const char *tanda,
                            int a, int b) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, a, b);
    return !jni_ada_eksepsi(env);
}
static int hp_void_long_int(JNIEnv *env, jobject objek,
                            const char *kelas_nama,
                            const char *nama, const char *tanda,
                            long long a, int b) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, a, b);
    return !jni_ada_eksepsi(env);
}
static int hp_void_teks_int(JNIEnv *env, jobject objek,
                            const char *kelas_nama,
                            const char *nama, const char *tanda,
                            const char *teks, int b) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    FnCallVoidMethod panggil;
    int ok;
    if (!id || !objek || (teks && !arg)) {
        jni_hapus_lokal(env, arg);
        return 0;
    }
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) { jni_hapus_lokal(env, arg); return 0; }
    panggil(env, objek, id, arg, b);
    jni_hapus_lokal(env, arg);
    ok = !jni_ada_eksepsi(env);
    return ok;
}
static int hp_void_obj_obj_obj_int(JNIEnv *env, jobject objek,
                                   const char *kelas_nama,
                                   const char *nama,
                                   const char *tanda, jobject a,
                                   jobject b, jobject c, int d) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, a, b, c, d);
    return !jni_ada_eksepsi(env);
}
static int hp_void_int_int_int_long_int(JNIEnv *env, jobject objek,
                                        const char *kelas_nama,
                                        const char *nama,
                                        const char *tanda, int a,
                                        int b, int c, long long d,
                                        int e) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, a, b, c, d, e);
    return !jni_ada_eksepsi(env);
}
static int hp_void_obj_float_float_obj(JNIEnv *env, jobject objek,
                                       const char *kelas_nama,
                                       const char *nama,
                                       const char *tanda, jobject a,
                                       float b, float c, jobject d) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, a, b, c, d);
    return !jni_ada_eksepsi(env);
}
static int hp_void_obj_int_int(JNIEnv *env, jobject objek,
                               const char *kelas_nama,
                               const char *nama, const char *tanda,
                               jobject a, int b, int c) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, a, b, c);
    return !jni_ada_eksepsi(env);
}

/* Konstruktor berpola. */
static jobject hp_baru_teks(JNIEnv *env, const char *kelas_nama,
                            const char *tanda, const char *teks) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID ctor;
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    jobject hasil;
    FnNewObject buat;
    if (!kelas || (teks && !arg)) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    ctor = jni_metode(env, kelas, "<init>", tanda);
    buat = (FnNewObject)hp_fn(env, 28);
    if (!ctor || !buat) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    hasil = buat(env, kelas, ctor, arg);
    jni_hapus_lokal(env, kelas);
    jni_hapus_lokal(env, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_baru_obj(JNIEnv *env, const char *kelas_nama,
                           const char *tanda, jobject arg) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID ctor;
    jobject hasil;
    FnNewObject buat;
    if (!kelas) return NULL;
    ctor = jni_metode(env, kelas, "<init>", tanda);
    buat = (FnNewObject)hp_fn(env, 28);
    if (!ctor || !buat) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    hasil = buat(env, kelas, ctor, arg);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_baru0(JNIEnv *env, const char *kelas_nama) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID ctor;
    jobject hasil;
    FnNewObject buat;
    if (!kelas) return NULL;
    ctor = jni_metode(env, kelas, "<init>", "()V");
    buat = (FnNewObject)hp_fn(env, 28);
    if (!ctor || !buat) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    hasil = buat(env, kelas, ctor);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_baru_teks_int(JNIEnv *env, const char *kelas_nama,
                                const char *tanda, const char *teks,
                                int b) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID ctor;
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    jobject hasil;
    FnNewObject buat;
    if (!kelas || (teks && !arg)) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    ctor = jni_metode(env, kelas, "<init>", tanda);
    buat = (FnNewObject)hp_fn(env, 28);
    if (!ctor || !buat) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    hasil = buat(env, kelas, ctor, arg, b);
    jni_hapus_lokal(env, kelas);
    jni_hapus_lokal(env, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_baru_obj_teks(JNIEnv *env, const char *kelas_nama,
                                const char *tanda, jobject a,
                                const char *teks) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID ctor;
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    jobject hasil;
    FnNewObject buat;
    if (!kelas || (teks && !arg)) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    ctor = jni_metode(env, kelas, "<init>", tanda);
    buat = (FnNewObject)hp_fn(env, 28);
    if (!ctor || !buat) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    hasil = buat(env, kelas, ctor, a, arg);
    jni_hapus_lokal(env, kelas);
    jni_hapus_lokal(env, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_baru_teks_teks_int(JNIEnv *env,
                                     const char *kelas_nama,
                                     const char *tanda,
                                     const char *a, const char *b,
                                     int c) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID ctor;
    jobject arg_a = a ? jni_teks(env, a) : NULL;
    jobject arg_b = b ? jni_teks(env, b) : NULL;
    jobject hasil;
    FnNewObject buat;
    if (!kelas || (a && !arg_a) || (b && !arg_b)) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg_a);
        jni_hapus_lokal(env, arg_b);
        return NULL;
    }
    ctor = jni_metode(env, kelas, "<init>", tanda);
    buat = (FnNewObject)hp_fn(env, 28);
    if (!ctor || !buat) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg_a);
        jni_hapus_lokal(env, arg_b);
        return NULL;
    }
    hasil = buat(env, kelas, ctor, arg_a, arg_b, c);
    jni_hapus_lokal(env, kelas);
    jni_hapus_lokal(env, arg_a);
    jni_hapus_lokal(env, arg_b);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}

/* Metode statis berpola. */
static jobject hp_statis_obj0(JNIEnv *env, const char *kelas_nama,
                              const char *nama, const char *tanda) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetStaticMethodID get;
    FnCallStaticObjectMethod panggil;
    jmethodID id;
    jobject hasil;
    if (!kelas) return NULL;
    get = (FnGetStaticMethodID)hp_fn(env, 113);
    panggil = (FnCallStaticObjectMethod)hp_fn(env, 114);
    if (!get || !panggil) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    id = get(env, kelas, nama, tanda);
    if (jni_ada_eksepsi(env) || !id) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    hasil = panggil(env, kelas, id);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_statis_obj_teks(JNIEnv *env, const char *kelas_nama,
                                  const char *nama,
                                  const char *tanda,
                                  const char *teks) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetStaticMethodID get;
    FnCallStaticObjectMethod panggil;
    jmethodID id;
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    jobject hasil;
    if (!kelas || (teks && !arg)) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    get = (FnGetStaticMethodID)hp_fn(env, 113);
    panggil = (FnCallStaticObjectMethod)hp_fn(env, 114);
    if (!get || !panggil) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    id = get(env, kelas, nama, tanda);
    if (jni_ada_eksepsi(env) || !id) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    hasil = panggil(env, kelas, id, arg);
    jni_hapus_lokal(env, kelas);
    jni_hapus_lokal(env, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_statis_obj_teks_obj(JNIEnv *env,
                                      const char *kelas_nama,
                                      const char *nama,
                                      const char *tanda,
                                      const char *teks, jobject b) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetStaticMethodID get;
    FnCallStaticObjectMethod panggil;
    jmethodID id;
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    jobject hasil;
    if (!kelas || (teks && !arg)) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    get = (FnGetStaticMethodID)hp_fn(env, 113);
    panggil = (FnCallStaticObjectMethod)hp_fn(env, 114);
    if (!get || !panggil) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    id = get(env, kelas, nama, tanda);
    if (jni_ada_eksepsi(env) || !id) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    hasil = panggil(env, kelas, id, arg, b);
    jni_hapus_lokal(env, kelas);
    jni_hapus_lokal(env, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_statis_obj_int(JNIEnv *env, const char *kelas_nama,
                                 const char *nama,
                                 const char *tanda, int arg) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetStaticMethodID get;
    FnCallStaticObjectMethod panggil;
    jmethodID id;
    jobject hasil;
    if (!kelas) return NULL;
    get = (FnGetStaticMethodID)hp_fn(env, 113);
    panggil = (FnCallStaticObjectMethod)hp_fn(env, 114);
    if (!get || !panggil) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    id = get(env, kelas, nama, tanda);
    if (jni_ada_eksepsi(env) || !id) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    hasil = panggil(env, kelas, id, arg);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_statis_obj_teks_int_int(JNIEnv *env,
                                          const char *kelas_nama,
                                          const char *nama,
                                          const char *tanda,
                                          const char *teks, int b,
                                          int c) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetStaticMethodID get;
    FnCallStaticObjectMethod panggil;
    jmethodID id;
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    jobject hasil;
    if (!kelas || (teks && !arg)) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    get = (FnGetStaticMethodID)hp_fn(env, 113);
    panggil = (FnCallStaticObjectMethod)hp_fn(env, 114);
    if (!get || !panggil) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    id = get(env, kelas, nama, tanda);
    if (jni_ada_eksepsi(env) || !id) {
        jni_hapus_lokal(env, kelas);
        jni_hapus_lokal(env, arg);
        return NULL;
    }
    hasil = panggil(env, kelas, id, arg, b, c);
    jni_hapus_lokal(env, kelas);
    jni_hapus_lokal(env, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_statis_obj_obj_int_int_bool(JNIEnv *env,
                                              const char *kelas_nama,
                                              const char *nama,
                                              const char *tanda,
                                              jobject a, int b,
                                              int c, int d) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetStaticMethodID get;
    FnCallStaticObjectMethod panggil;
    jmethodID id;
    jobject hasil;
    if (!kelas) return NULL;
    get = (FnGetStaticMethodID)hp_fn(env, 113);
    panggil = (FnCallStaticObjectMethod)hp_fn(env, 114);
    if (!get || !panggil) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    id = get(env, kelas, nama, tanda);
    if (jni_ada_eksepsi(env) || !id) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    hasil = panggil(env, kelas, id, a, b, c, d);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_statis_obj_obj_int_int_int_int(
    JNIEnv *env, const char *kelas_nama, const char *nama,
    const char *tanda, jobject a, int b, int c, int d, int e) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetStaticMethodID get;
    FnCallStaticObjectMethod panggil;
    jmethodID id;
    jobject hasil;
    if (!kelas) return NULL;
    get = (FnGetStaticMethodID)hp_fn(env, 113);
    panggil = (FnCallStaticObjectMethod)hp_fn(env, 114);
    if (!get || !panggil) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    id = get(env, kelas, nama, tanda);
    if (jni_ada_eksepsi(env) || !id) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    hasil = panggil(env, kelas, id, a, b, c, d, e);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_statis_obj_int_int_obj(JNIEnv *env,
                                         const char *kelas_nama,
                                         const char *nama,
                                         const char *tanda, int a,
                                         int b, jobject c) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetStaticMethodID get;
    FnCallStaticObjectMethod panggil;
    jmethodID id;
    jobject hasil;
    if (!kelas) return NULL;
    get = (FnGetStaticMethodID)hp_fn(env, 113);
    panggil = (FnCallStaticObjectMethod)hp_fn(env, 114);
    if (!get || !panggil) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    id = get(env, kelas, nama, tanda);
    if (jni_ada_eksepsi(env) || !id) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    hasil = panggil(env, kelas, id, a, b, c);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}

/* Field publik (Options, BufferInfo). */
static void *hp_field(JNIEnv *env, const char *kelas_nama,
                      const char *nama, const char *tanda) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetFieldID get;
    void *field;
    if (!kelas) return NULL;
    get = (FnGetFieldID)hp_fn(env, 94);
    if (!get) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    field = get(env, kelas, nama, tanda);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) return NULL;
    return field;
}
static int hp_get_int_field(JNIEnv *env, jobject objek,
                            const char *kelas_nama, const char *nama,
                            int *hasil) {
    void *field = hp_field(env, kelas_nama, nama, "I");
    FnGetIntField get;
    if (!field || !objek || !hasil) return 0;
    get = (FnGetIntField)hp_fn(env, 100);
    if (!get) return 0;
    *hasil = get(env, objek, field);
    return !jni_ada_eksepsi(env);
}
static int hp_set_int_field(JNIEnv *env, jobject objek,
                            const char *kelas_nama, const char *nama,
                            int nilai) {
    void *field = hp_field(env, kelas_nama, nama, "I");
    FnSetIntField set;
    if (!field || !objek) return 0;
    set = (FnSetIntField)hp_fn(env, 109);
    if (!set) return 0;
    set(env, objek, field, nilai);
    return !jni_ada_eksepsi(env);
}
static int hp_set_long_field(JNIEnv *env, jobject objek,
                             const char *kelas_nama,
                             const char *nama, long long nilai) {
    void *field = hp_field(env, kelas_nama, nama, "J");
    FnSetLongField set;
    if (!field || !objek) return 0;
    set = (FnSetLongField)hp_fn(env, 110);
    if (!set) return 0;
    set(env, objek, field, nilai);
    return !jni_ada_eksepsi(env);
}
static int hp_set_bool_field(JNIEnv *env, jobject objek,
                             const char *kelas_nama,
                             const char *nama, int nilai) {
    void *field = hp_field(env, kelas_nama, nama, "Z");
    FnSetBooleanField set;
    if (!field || !objek) return 0;
    set = (FnSetBooleanField)hp_fn(env, 105);
    if (!set) return 0;
    set(env, objek, field, nilai ? 1 : 0);
    return !jni_ada_eksepsi(env);
}
static jobject hp_get_objek_field(JNIEnv *env, jobject objek,
                                  const char *kelas_nama,
                                  const char *nama,
                                  const char *tanda) {
    void *field = hp_field(env, kelas_nama, nama, tanda);
    FnGetObjectField get;
    jobject hasil;
    if (!field || !objek) return NULL;
    get = (FnGetObjectField)hp_fn(env, 95);
    if (!get) return NULL;
    hasil = get(env, objek, field);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
/* Field statis objek, mis. Bitmap$Config.ARGB_8888. */
static jobject hp_field_statis_objek(JNIEnv *env,
                                     const char *kelas_nama,
                                     const char *nama,
                                     const char *tanda) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetStaticFieldID get_field;
    FnGetStaticObjectField get;
    void *field;
    jobject hasil;
    if (!kelas) return NULL;
    get_field = (FnGetStaticFieldID)hp_fn(env, 144);
    get = (FnGetStaticObjectField)hp_fn(env, 145);
    if (!get_field || !get) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    field = get_field(env, kelas, nama, tanda);
    if (jni_ada_eksepsi(env) || !field) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    hasil = get(env, kelas, field);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}

/* Teks Java hasil metode tanpa argumen -> penyangga C. */
static int hp_teks_metode0(JNIEnv *env, jobject objek,
                           const char *kelas_nama, const char *nama,
                           char *buf, int ukuran) {
    jobject teks = jni_panggil_objek(env, objek, kelas_nama, nama,
                                     "()Ljava/lang/String;");
    if (!teks) {
        if (buf && ukuran > 0) buf[0] = '\0';
        return 0;
    }
    baca_teks_java(env, teks, buf, ukuran);
    jni_hapus_lokal(env, teks);
    return 1;
}

/* ---------- berkas (java.io.File) ---------- */
static int hp_berkas_hapus(JNIEnv *env, const char *jalur) {
    jobject berkas = hp_baru_teks(env, "java/io/File",
                                  "(Ljava/lang/String;)V", jalur);
    int hasil = 0;
    if (!berkas) return 0;
    hp_bool0(env, berkas, "java/io/File", "delete", &hasil);
    jni_hapus_lokal(env, berkas);
    return hasil;
}
/* Buat folder induk jalur keluaran bila ada (mkdirs). */
static void hp_pastikan_folder_induk(JNIEnv *env, const char *jalur) {
    char folder[1024];
    int i, terakhir = -1;
    jobject berkas;
    int hasil = 0;
    if (!jalur) return;
    for (i = 0; jalur[i] && i < (int)sizeof(folder) - 1; i++) {
        folder[i] = jalur[i];
        if (jalur[i] == '/') terakhir = i;
    }
    folder[i] = '\0';
    if (terakhir <= 0) return; /* tanpa folder / akar */
    folder[terakhir] = '\0';
    berkas = hp_baru_teks(env, "java/io/File",
                          "(Ljava/lang/String;)V", folder);
    if (!berkas) return;
    hp_bool0(env, berkas, "java/io/File", "mkdirs", &hasil);
    jni_hapus_lokal(env, berkas);
    (void)hasil;
}

/* ================= kemampuan HP ================= */

/* folder_aplikasi() -> jalur files dir, atau "" bila gagal. */
static NusValue hp_host_folder_aplikasi(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    jobject folder;
    char buf[1024];
    (void)args; (void)argc;
    if (!env || !app.aktivitas_java) return nus_teks("");
    folder = jni_panggil_objek(env, app.aktivitas_java,
                               "android/content/Context",
                               "getFilesDir", "()Ljava/io/File;");
    if (!folder) return nus_teks("");
    buf[0] = '\0';
    hp_teks_metode0(env, folder, "java/io/File", "getAbsolutePath",
                    buf, sizeof(buf));
    jni_hapus_lokal(env, folder);
    return nus_teks(buf);
}

/* folder_luar() -> getExternalFilesDir(null), atau "". */
static NusValue hp_host_folder_luar(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    jobject folder;
    char buf[1024];
    (void)args; (void)argc;
    if (!env || !app.aktivitas_java) return nus_teks("");
    folder = hp_obj_obj(env, app.aktivitas_java,
                        "android/content/Context",
                        "getExternalFilesDir",
                        "(Ljava/lang/String;)Ljava/io/File;", NULL);
    if (!folder) return nus_teks("");
    buf[0] = '\0';
    hp_teks_metode0(env, folder, "java/io/File", "getAbsolutePath",
                    buf, sizeof(buf));
    jni_hapus_lokal(env, folder);
    return nus_teks(buf);
}

/* requestPermissions untuk beberapa izin sekaligus. */
static int hp_minta_izin_daftar(JNIEnv *env, const char **daftar,
                                int jumlah, int kode) {
    jclass kelas_teks = jni_kelas(env, "java/lang/String");
    jarray array;
    jmethodID id;
    FnNewObjectArray buat_array;
    FnSetObjectArrayElement atur;
    FnCallVoidMethod panggil;
    int i;
    if (!kelas_teks || !app.aktivitas_java || jumlah <= 0) {
        jni_hapus_lokal(env, kelas_teks);
        return 0;
    }
    buat_array = (FnNewObjectArray)hp_fn(env, 172);
    atur = (FnSetObjectArrayElement)hp_fn(env, 174);
    if (!buat_array || !atur) {
        jni_hapus_lokal(env, kelas_teks);
        return 0;
    }
    array = buat_array(env, jumlah, kelas_teks, NULL);
    jni_hapus_lokal(env, kelas_teks);
    if (jni_ada_eksepsi(env) || !array) return 0;
    for (i = 0; i < jumlah; i++) {
        jobject izin = jni_teks(env, daftar[i]);
        if (!izin) {
            jni_hapus_lokal(env, array);
            return 0;
        }
        atur(env, array, i, izin);
        jni_hapus_lokal(env, izin);
        if (jni_ada_eksepsi(env)) {
            jni_hapus_lokal(env, array);
            return 0;
        }
    }
    id = metode_dari(env, "android/app/Activity",
                     "requestPermissions",
                     "([Ljava/lang/String;I)V");
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!id || !panggil) {
        jni_hapus_lokal(env, array);
        return 0;
    }
    panggil(env, app.aktivitas_java, id, array, kode);
    jni_hapus_lokal(env, array);
    return !jni_ada_eksepsi(env);
}

#define HP_KODE_IZIN 4201
#define HP_KODE_KAMERA 4202
#define HP_KODE_PILIH 4203
#define HP_KODE_IZIN_KAMERA 4204

/* Keadaan aksi asinkron (kamera/pilih berkas/izin): hasil
 * datang lewat onActivityResult/onRequestPermissionsResult,
 * lalu diteruskan ke fungsi Nusantara hasil_kamera/
 * hasil_pilih/hasil_izin bila aplikasi menyediakannya. */
static char hp_izin_terakhir[32];
static char hp_kamera_nama[160];
static char hp_kamera_uri_teks[512];
static jobject hp_kamera_uri = NULL; /* global ref */
static int hp_kamera_menunggu_izin = 0;
static char hp_kamera_jalur[1024];
static char hp_pilih_jenis[32];
static char hp_pilih_tujuan[1024];
#define HP_ID_NOTIF_KERJA 4210

/* minta_izin(nama) -> 1 bila sudah diizinkan ATAU permintaan
 * terkirim ke sistem (hasil akhir ditentukan pengguna di
 * dialog; periksa lagi dengan memanggil host terkait),
 * 0 bila nama tidak dikenal / tidak ada aktivitas.
 * nama: kamera, lokasi, bluetooth, mikrofon, notifikasi. */
static NusValue hp_host_minta_izin(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *nama = hp_arg_teks(args, argc, 0);
    const char *daftar[2];
    int jumlah = 1, i, sdk;
    if (!env || !app.aktivitas_java || !nama) return nus_angka(0);
    snprintf(hp_izin_terakhir, sizeof(hp_izin_terakhir),
             "%s", nama);
    sdk = sdk_versi(env);
    if (strcmp(nama, "kamera") == 0) {
        daftar[0] = "android.permission.CAMERA";
    } else if (strcmp(nama, "lokasi") == 0) {
        /* Resmi Android: minta halus + kasar bersama agar
         * pengguna bisa memilih lokasi perkiraan (Android 12+). */
        daftar[0] = "android.permission.ACCESS_FINE_LOCATION";
        daftar[1] = "android.permission.ACCESS_COARSE_LOCATION";
        jumlah = 2;
    } else if (strcmp(nama, "bluetooth") == 0) {
        daftar[0] = sdk >= 31
            ? "android.permission.BLUETOOTH_CONNECT"
            : "android.permission.BLUETOOTH";
    } else if (strcmp(nama, "mikrofon") == 0) {
        daftar[0] = "android.permission.RECORD_AUDIO";
    } else if (strcmp(nama, "notifikasi") == 0) {
        if (sdk > 0 && sdk < 33) return nus_angka(1);
        daftar[0] = "android.permission.POST_NOTIFICATIONS";
    } else {
        return nus_angka(0);
    }
    for (i = 0; i < jumlah; i++)
        if (!izin_diberikan(env, daftar[i]))
            return nus_angka(hp_minta_izin_daftar(
                env, daftar, jumlah, HP_KODE_IZIN) ? 1 : 0);
    return nus_angka(1);
}

/* kamera_foto(jalur) -> teks status.
 * Foto hasil kamera sistem disimpan lewat MediaStore
 * (Pictures/Pla) dengan EXTRA_OUTPUT berupa Uri konten —
 * cara resmi Android 10+ tanpa FileProvider dan tanpa
 * FileUriExposedException. Nama berkas diambil dari
 * basename `jalur`; folder `jalur` tidak dipakai karena
 * MediaStore yang menentukan tempatnya. Kembalian:
 * status=ok;uri=content://...;nama=... bila intent
 * terkirim (uri adalah tempat foto akan muncul sesudah
 * bos memotret), atau status=gagal;sebab=...
 * Bila MediaStore menolak, intent tetap dikirim tanpa
 * EXTRA_OUTPUT dan status=ok_tanpa_uri. */
static NusValue hp_host_kamera_foto(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *jalur = hp_arg_teks(args, argc, 0);
    const char *nama = "pla-foto.jpg";
    jobject intent, uri = NULL, resolver = NULL, nilai = NULL;
    jobject koleksi = NULL, hasil_put = NULL;
    char uri_teks[512], nama_bersih[160], buf[900];
    int i, ok;
    if (!env || !app.aktivitas_java)
        return hp_status_gagal("aktivitas tidak ada");
    /* Manifest menyatakan CAMERA, jadi Android mewajibkan
     * izin itu diberikan sebelum intent kamera dikirim.
     * Bila belum, minta izin dulu; kamera dibuka dari
     * hasil izin (hp_hasil_izin), bukan bersamaan dengan
     * dialog izin yang membuat ketukan terasa hanya
     * keterangan. */
    if (!izin_diberikan(env, "android.permission.CAMERA")) {
        const char *daftar[1] = {"android.permission.CAMERA"};
        snprintf(hp_kamera_jalur, sizeof(hp_kamera_jalur),
                 "%s", jalur ? jalur : "foto-kamera.jpg");
        hp_kamera_menunggu_izin = 1;
        snprintf(hp_izin_terakhir, sizeof(hp_izin_terakhir),
                 "kamera");
        if (!hp_minta_izin_daftar(env, daftar, 1,
                                  HP_KODE_IZIN_KAMERA)) {
            hp_kamera_menunggu_izin = 0;
            return hp_status_gagal("izin kamera gagal diminta");
        }
        return nus_teks("status=menunggu_izin;sebab=izinkan "
                        "kamera, kamera langsung terbuka");
    }
    if (jalur) {
        nama = jalur;
        for (i = 0; jalur[i]; i++)
            if (jalur[i] == '/' && jalur[i + 1]) nama = jalur + i + 1;
    }
    intent = hp_baru_teks(env, "android/content/Intent",
                          "(Ljava/lang/String;)V",
                          "android.media.action.IMAGE_CAPTURE");
    if (!intent) return hp_status_gagal("intent kamera gagal dibuat");
    /* Siapkan baris MediaStore untuk hasil foto. */
    resolver = jni_panggil_objek(
        env, app.aktivitas_java, "android/content/Context",
        "getContentResolver",
        "()Landroid/content/ContentResolver;");
    koleksi = hp_field_statis_objek(
        env, "android/provider/MediaStore$Images$Media",
        "EXTERNAL_CONTENT_URI", "Landroid/net/Uri;");
    nilai = hp_baru0(env, "android/content/ContentValues");
    if (resolver && koleksi && nilai) {
        hp_void_teks_teks(env, nilai,
                          "android/content/ContentValues", "put",
                          "(Ljava/lang/String;Ljava/lang/String;)V",
                          "_display_name", nama);
        hp_void_teks_teks(env, nilai,
                          "android/content/ContentValues", "put",
                          "(Ljava/lang/String;Ljava/lang/String;)V",
                          "mime_type", "image/jpeg");
        if (sdk_versi(env) >= 29)
            hp_void_teks_teks(env, nilai,
                              "android/content/ContentValues",
                              "put",
                              "(Ljava/lang/String;"
                              "Ljava/lang/String;)V",
                              "relative_path", "Pictures/Pla");
        if (sdk_versi(env) >= 29) {
            /* is_pending=1: baris disembunyikan sampai foto
             * selesai; dibersihkan di hasil kamera. */
            jmethodID id_put = metode_dari(
                env, "android/content/ContentValues", "put",
                "(Ljava/lang/String;Ljava/lang/Integer;)V");
            FnCallVoidMethod panggil_put =
                (FnCallVoidMethod)hp_fn(env, 61);
            jobject satu = NULL;
            jclass kelas_int = jni_kelas(env, "java/lang/Integer");
            if (kelas_int) {
                jmethodID ctor = jni_metode(
                    env, kelas_int, "<init>", "(I)V");
                FnNewObject buat = (FnNewObject)hp_fn(env, 28);
                if (ctor && buat)
                    satu = buat(env, kelas_int, ctor, 1);
                jni_hapus_lokal(env, kelas_int);
                jni_ada_eksepsi(env);
            }
            if (id_put && panggil_put && satu) {
                jobject kunci = jni_teks(env, "is_pending");
                panggil_put(env, nilai, id_put, kunci, satu);
                jni_hapus_lokal(env, kunci);
                jni_ada_eksepsi(env);
            }
            jni_hapus_lokal(env, satu);
        }
        {
            jmethodID id = metode_dari(
                env, "android/content/ContentResolver", "insert",
                "(Landroid/net/Uri;"
                "Landroid/content/ContentValues;)"
                "Landroid/net/Uri;");
            FnCallObjectMethod panggil =
                (FnCallObjectMethod)hp_fn(env, 34);
            if (id && panggil) {
                uri = panggil(env, resolver, id, koleksi, nilai);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, uri);
                    uri = NULL;
                }
            }
        }
    }
    uri_teks[0] = '\0';
    if (uri) {
        hp_teks_metode0(env, uri, "android/net/Uri", "toString",
                        uri_teks, sizeof(uri_teks));
        hasil_put = hp_obj_teks_obj(
            env, intent, "android/content/Intent", "putExtra",
            "(Ljava/lang/String;Landroid/os/Parcelable;)"
            "Landroid/content/Intent;", "output", uri);
        jni_hapus_lokal(env, hasil_put);
        /* Aplikasi kamera lain harus diberi hak menulis Uri
         * MediaStore ini: FLAG_GRANT_* hanya berlaku untuk
         * data/ClipData intent, bukan extra "output", jadi
         * Uri juga dimasukkan sebagai ClipData. Tanpa ini
         * kamera Samsung gagal menulis dan langsung kembali. */
        {
            jobject klip = NULL;
            jclass kelas_klip = jni_kelas(
                env, "android/content/ClipData");
            if (kelas_klip) {
                FnGetStaticMethodID get_statis =
                    (FnGetStaticMethodID)tabel_jni(env)[113];
                jmethodID id_klip = get_statis
                    ? get_statis(
                          env, kelas_klip, "newRawUri",
                          "(Ljava/lang/CharSequence;"
                          "Landroid/net/Uri;)"
                          "Landroid/content/ClipData;")
                    : NULL;
                jni_ada_eksepsi(env);
                FnCallStaticObjectMethod panggil_klip =
                    (FnCallStaticObjectMethod)tabel_jni(env)[114];
                jobject label = jni_teks(env, "");
                if (id_klip && panggil_klip && label)
                    klip = panggil_klip(env, kelas_klip, id_klip,
                                        label, uri);
                jni_hapus_lokal(env, label);
                jni_hapus_lokal(env, kelas_klip);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, klip);
                    klip = NULL;
                }
            }
            if (klip) {
                hp_void_obj(env, intent, "android/content/Intent",
                            "setClipData",
                            "(Landroid/content/ClipData;)V", klip);
                jni_hapus_lokal(env, klip);
            }
            /* GRANT_READ=1 | GRANT_WRITE=2 */
            hp_void_int(env, intent, "android/content/Intent",
                        "addFlags", "(I)V", 3);
        }
        jni_hapus_global(env, &hp_kamera_uri);
        hp_kamera_uri = jni_jadikan_global(env, uri);
        snprintf(hp_kamera_uri_teks,
                 sizeof(hp_kamera_uri_teks), "%s", uri_teks);
        snprintf(hp_kamera_nama, sizeof(hp_kamera_nama),
                 "%s", nama);
    }
    ok = hp_void_obj_int(env, app.aktivitas_java,
                         "android/app/Activity",
                         "startActivityForResult",
                         "(Landroid/content/Intent;I)V",
                         intent, HP_KODE_KAMERA);
    jni_hapus_lokal(env, intent);
    jni_hapus_lokal(env, uri);
    jni_hapus_lokal(env, nilai);
    jni_hapus_lokal(env, koleksi);
    jni_hapus_lokal(env, resolver);
    if (!ok) return hp_status_gagal("kamera sistem tidak bisa dibuka");
    hp_bersih(nama_bersih, sizeof(nama_bersih), nama);
    if (uri_teks[0]) {
        /* Uri mengandung ':' dan '/' — aman untuk format
         * kunci=nilai; karena tidak ada ';' atau '='. */
        snprintf(buf, sizeof(buf),
                 "status=ok;uri=%s;nama=%s;folder=Pictures/Pla",
                 uri_teks, nama_bersih);
    } else {
        snprintf(buf, sizeof(buf),
                 "status=ok_tanpa_uri;nama=%s;"
                 "sebab=MediaStore menolak, foto disimpan "
                 "aplikasi kamera", nama_bersih);
    }
    return nus_teks(buf);
}

/* ================= kamera di dalam aplikasi (v4) =================
 * Layar kamera BUATAN KITA di dalam PlaMedia: pratinjau
 * Camera2 pada TextureView kita di akar aplikasi, tombol
 * Jepret kita (di Nusantara), JPEG ukuran terbesar yang
 * didukung sensor disimpan runtime kita ke MediaStore
 * Pictures/Pla. BUKAN intent kamera bawaan Samsung/HP —
 * bos menolak itu (v3) karena mengira alat kamera buatan
 * kita sendiri. Kejujuran asal-usul: sensor, driver, dan
 * mesin Camera2/ImageReader milik HP/Android; layar,
 * pratinjau, alur jepret, dan penyimpanannya rancangan kita.
 *
 * Host Nusantara:
 *   kamera_buka(x, y, lebar, tinggi) -> status teks
 *   kamera_jepret()                  -> status teks
 *   kamera_tutup()                   -> 1
 * Peristiwa asinkron diteruskan ke hasil_kamera(status)
 * Nusantara (pratinjau menyala / foto tersimpan nama ... /
 * gagal sebab ...), yang mengumumkan lewat TalkBack.
 * Callback Camera2 berjalan di utas utama (Handler looper
 * utama) sama seperti klik tombol, jadi tidak ada balapan
 * dengan gambar()/sentuh() selain mutex rekursif biasa. */
static void hp_panggil_hasil(JNIEnv *env, const char *fungsi,
                             const char *a, const char *b);
typedef jobject (*FnGetObjectArrayElementHp)(JNIEnv *, jarray, int);

static jobject hp_kam_tampilan = NULL;   /* TextureView global */
static jobject hp_kam_pendengar_pratinjau = NULL;
static jobject hp_kam_tekstur = NULL;    /* SurfaceTexture global */
static jobject hp_kam_permukaan = NULL;  /* Surface pratinjau */
static jobject hp_kam_manajer = NULL;
static jobject hp_kam_perangkat = NULL;
static jobject hp_kam_sesi = NULL;
static jobject hp_kam_pembaca = NULL;    /* ImageReader */
static jobject hp_kam_permukaan_pembaca = NULL;
static jobject hp_kam_pendengar = NULL;
static jobject hp_kam_pendengar_sesi = NULL;
static jobject hp_kam_pendengar_gambar = NULL;
static jobject hp_kam_pendengar_tangkap = NULL;
static jobject hp_kam_penangan = NULL;   /* Handler utama */
/* 0 mati, 1 menunggu permukaan, 2 membuka, 3 pratinjau,
 * 4 menjepret. */
static int hp_kam_keadaan = 0;
static int hp_kam_x = 0, hp_kam_y = 0;
static int hp_kam_lebar = 0, hp_kam_tinggi = 0;
static int hp_kam_dalam_menunggu_izin = 0;
static char hp_kam_id[64];
static int hp_kam_orientasi_sensor = 90;
static int hp_kam_lebar_foto = 1920, hp_kam_tinggi_foto = 1080;
static int hp_kam_lebar_pratinjau = 1280;
static int hp_kam_tinggi_pratinjau = 720;

static int hp_kam_void_obj_obj(JNIEnv *env, jobject objek,
                               const char *kelas_nama,
                               const char *nama, const char *tanda,
                               jobject a, jobject b) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, a, b);
    return !jni_ada_eksepsi(env);
}
static int hp_kam_void_teks_obj_obj(JNIEnv *env, jobject objek,
                                    const char *kelas_nama,
                                    const char *nama,
                                    const char *tanda,
                                    const char *teks, jobject a,
                                    jobject b) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject arg = teks ? jni_teks(env, teks) : NULL;
    FnCallVoidMethod panggil;
    int ok;
    if (!id || !objek || (teks && !arg)) {
        jni_hapus_lokal(env, arg);
        return 0;
    }
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) { jni_hapus_lokal(env, arg); return 0; }
    panggil(env, objek, id, arg, a, b);
    jni_hapus_lokal(env, arg);
    ok = !jni_ada_eksepsi(env);
    return ok;
}
static int hp_kam_void_obj_obj_obj(JNIEnv *env, jobject objek,
                                   const char *kelas_nama,
                                   const char *nama,
                                   const char *tanda, jobject a,
                                   jobject b, jobject c) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) return 0;
    panggil(env, objek, id, a, b, c);
    return !jni_ada_eksepsi(env);
}
static int hp_kam_int_obj_obj_obj(JNIEnv *env, jobject objek,
                                  const char *kelas_nama,
                                  const char *nama,
                                  const char *tanda, jobject a,
                                  jobject b, jobject c,
                                  int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallIntMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallIntMethod)hp_fn(env, 49);
    if (!panggil) return 0;
    *hasil = panggil(env, objek, id, a, b, c);
    return !jni_ada_eksepsi(env);
}

static jobject hp_kam_handler(JNIEnv *env) {
    jobject looper, handler;
    if (hp_kam_penangan) return hp_kam_penangan;
    looper = hp_statis_obj0(env, "android/os/Looper",
                            "getMainLooper",
                            "()Landroid/os/Looper;");
    if (!looper) return NULL;
    handler = hp_baru_obj(env, "android/os/Handler",
                          "(Landroid/os/Looper;)V", looper);
    jni_hapus_lokal(env, looper);
    if (handler) {
        hp_kam_penangan = jni_jadikan_global(env, handler);
        jni_hapus_lokal(env, handler);
    }
    return hp_kam_penangan;
}

static jobject hp_kam_pendengar_baru(JNIEnv *env, const char *nama,
                                     jobject *slot) {
    jobject objek;
    if (*slot) return *slot;
    objek = buat_objek_paket(env, nama);
    if (objek) {
        *slot = jni_jadikan_global(env, objek);
        jni_hapus_lokal(env, objek);
    }
    return *slot;
}

/* Integer Java dari nilai int (untuk kunci CaptureRequest). */
static jobject hp_kam_integer(JNIEnv *env, int nilai) {
    jclass kelas = jni_kelas(env, "java/lang/Integer");
    jobject hasil = NULL;
    if (kelas) {
        jmethodID ctor = jni_metode(env, kelas, "<init>", "(I)V");
        FnNewObject buat = (FnNewObject)hp_fn(env, 28);
        if (ctor && buat) hasil = buat(env, kelas, ctor, nilai);
        jni_hapus_lokal(env, kelas);
        if (jni_ada_eksepsi(env)) {
            jni_hapus_lokal(env, hasil);
            hasil = NULL;
        }
    }
    return hasil;
}
static int hp_kam_nilai_integer(JNIEnv *env, jobject objek,
                                int bawaan) {
    int nilai = bawaan;
    if (objek)
        hp_int0(env, objek, "java/lang/Integer", "intValue",
                &nilai);
    return nilai;
}

/* Nilai CameraCharacteristics.get(kunci) sebagai objek lokal. */
static jobject hp_kam_karakteristik(JNIEnv *env, jobject ciri,
                                    const char *nama_kunci) {
    jobject kunci = hp_field_statis_objek(
        env, "android/hardware/camera2/CameraCharacteristics",
        nama_kunci,
        "Landroid/hardware/camera2/CameraCharacteristics$Key;");
    jobject nilai = NULL;
    if (kunci) {
        nilai = hp_obj_obj(
            env, ciri,
            "android/hardware/camera2/CameraCharacteristics",
            "get",
            "(Landroid/hardware/camera2/"
            "CameraCharacteristics$Key;)Ljava/lang/Object;",
            kunci);
        jni_hapus_lokal(env, kunci);
    }
    return nilai;
}

/* Pilih ukuran dari larik Size: foto = area terbesar (mutu
 * sensor penuh, tidak diturunkan); pratinjau = area terbesar
 * yang tidak melebihi 1920x1080 agar pratinjau ringan. */
static void hp_kam_pilih_ukuran(JNIEnv *env, jobject larik,
                                int batas_area, int *lebar,
                                int *tinggi) {
    FnGetArrayLength panjang;
    FnGetObjectArrayElementHp ambil;
    int jumlah, i, terbaik = 0;
    if (!larik) return;
    panjang = (FnGetArrayLength)hp_fn(env, 171);
    ambil = (FnGetObjectArrayElementHp)hp_fn(env, 173);
    if (!panjang || !ambil) return;
    jumlah = panjang(env, larik);
    if (jni_ada_eksepsi(env)) return;
    if (jumlah > 256) jumlah = 256;
    for (i = 0; i < jumlah; i++) {
        jobject ukuran = ambil(env, larik, i);
        int w = 0, h = 0, area;
        if (jni_ada_eksepsi(env) || !ukuran) {
            jni_hapus_lokal(env, ukuran);
            continue;
        }
        hp_int0(env, ukuran, "android/util/Size", "getWidth", &w);
        hp_int0(env, ukuran, "android/util/Size", "getHeight", &h);
        jni_hapus_lokal(env, ukuran);
        area = w * h;
        if (w > 0 && h > 0 && area > terbaik &&
            (batas_area <= 0 || area <= batas_area)) {
            terbaik = area;
            *lebar = w;
            *tinggi = h;
        }
    }
}

/* Kenali kamera belakang + ukuran foto/pratinjau terbesar.
 * 1 bila ada kamera yang bisa dipakai. */
static int hp_kam_kenali(JNIEnv *env) {
    jobject daftar_id, ciri = NULL, peta = NULL, larik = NULL;
    FnGetArrayLength panjang;
    FnGetObjectArrayElementHp ambil;
    int jumlah, i, ketemu = 0;
    char id_terbaik[64];
    if (!hp_kam_manajer)
        hp_kam_manajer = layanan_sistem(env, app.aktivitas_java,
                                        "camera");
    if (!hp_kam_manajer) return 0;
    /* layanan_sistem mengembalikan rujukan lokal; jadikan
     * global sekali agar tidak bocor/terhapus ganda. */
    {
        static int manajer_global = 0;
        if (!manajer_global) {
            jobject global =
                jni_jadikan_global(env, hp_kam_manajer);
            jni_hapus_lokal(env, hp_kam_manajer);
            hp_kam_manajer = global;
            manajer_global = 1;
        }
    }
    if (!hp_kam_manajer) return 0;
    daftar_id = jni_panggil_objek(
        env, hp_kam_manajer,
        "android/hardware/camera2/CameraManager",
        "getCameraIdList", "()[Ljava/lang/String;");
    if (!daftar_id) return 0;
    panjang = (FnGetArrayLength)hp_fn(env, 171);
    ambil = (FnGetObjectArrayElementHp)hp_fn(env, 173);
    jumlah = (panjang && ambil) ? panjang(env, daftar_id) : 0;
    if (jni_ada_eksepsi(env)) jumlah = 0;
    id_terbaik[0] = '\0';
    for (i = 0; i < jumlah && !ketemu; i++) {
        jobject id_obj = ambil(env, daftar_id, i);
        char id[64];
        jobject nilai;
        int hadap = -1;
        if (jni_ada_eksepsi(env) || !id_obj) {
            jni_hapus_lokal(env, id_obj);
            continue;
        }
        id[0] = '\0';
        baca_teks_java(env, id_obj, id, sizeof(id));
        if (!id_terbaik[0])
            snprintf(id_terbaik, sizeof(id_terbaik), "%s", id);
        ciri = hp_obj_teks(
            env, hp_kam_manajer,
            "android/hardware/camera2/CameraManager",
            "getCameraCharacteristics",
            "(Ljava/lang/String;)Landroid/hardware/camera2/"
            "CameraCharacteristics;", id);
        if (ciri) {
            nilai = hp_kam_karakteristik(env, ciri, "LENS_FACING");
            hadap = hp_kam_nilai_integer(env, nilai, -1);
            jni_hapus_lokal(env, nilai);
        }
        if (hadap == 1 /* LENS_FACING_BACK */) {
            snprintf(id_terbaik, sizeof(id_terbaik), "%s", id);
            ketemu = 1;
        } else {
            jni_hapus_lokal(env, ciri);
            ciri = NULL;
        }
        jni_hapus_lokal(env, id_obj);
    }
    jni_hapus_lokal(env, daftar_id);
    if (!id_terbaik[0]) return 0;
    snprintf(hp_kam_id, sizeof(hp_kam_id), "%s", id_terbaik);
    if (!ciri)
        ciri = hp_obj_teks(
            env, hp_kam_manajer,
            "android/hardware/camera2/CameraManager",
            "getCameraCharacteristics",
            "(Ljava/lang/String;)Landroid/hardware/camera2/"
            "CameraCharacteristics;", hp_kam_id);
    if (!ciri) return 1; /* id ada; ukuran bawaan dipakai */
    {
        jobject nilai = hp_kam_karakteristik(
            env, ciri, "SENSOR_ORIENTATION");
        hp_kam_orientasi_sensor =
            hp_kam_nilai_integer(env, nilai, 90);
        jni_hapus_lokal(env, nilai);
    }
    peta = hp_kam_karakteristik(
        env, ciri, "SCALER_STREAM_CONFIGURATION_MAP");
    if (peta) {
        /* Foto JPEG (ImageFormat.JPEG = 256): terbesar. */
        larik = hp_obj_int(
            env, peta,
            "android/hardware/camera2/params/"
            "StreamConfigurationMap",
            "getOutputSizes", "(I)[Landroid/util/Size;", 256);
        hp_kam_pilih_ukuran(env, larik, 0, &hp_kam_lebar_foto,
                            &hp_kam_tinggi_foto);
        jni_hapus_lokal(env, larik);
        /* Pratinjau SurfaceTexture: terbesar <= 1920x1080. */
        {
            jclass kelas_tekstur =
                jni_kelas(env, "android/graphics/SurfaceTexture");
            if (kelas_tekstur) {
                larik = hp_obj_obj(
                    env, peta,
                    "android/hardware/camera2/params/"
                    "StreamConfigurationMap",
                    "getOutputSizes",
                    "(Ljava/lang/Class;)[Landroid/util/Size;",
                    kelas_tekstur);
                hp_kam_pilih_ukuran(env, larik, 1920 * 1080,
                                    &hp_kam_lebar_pratinjau,
                                    &hp_kam_tinggi_pratinjau);
                jni_hapus_lokal(env, larik);
                jni_hapus_lokal(env, kelas_tekstur);
            }
        }
        jni_hapus_lokal(env, peta);
    }
    jni_hapus_lokal(env, ciri);
    return 1;
}

/* Batas TextureView pratinjau: pas aspek pratinjau di dalam
 * kotak yang diminta Nusantara (HP tegak: aspek dibalik),
 * agar gambar tidak melar. */
static void hp_kam_atur_batas(JNIEnv *env) {
    jobject params;
    int w = hp_kam_lebar, h = hp_kam_tinggi, x = hp_kam_x;
    int y = hp_kam_y;
    double aspek = hp_kam_tinggi_pratinjau > 0
        ? (double)hp_kam_lebar_pratinjau / hp_kam_tinggi_pratinjau
        : 1.0;
    if (!hp_kam_tampilan || w <= 0 || h <= 0) return;
    if (h > w && aspek > 1.0) aspek = 1.0 / aspek;
    if ((double)w / h > aspek) {
        int w_baru = (int)(h * aspek);
        x += (w - w_baru) / 2;
        w = w_baru;
    } else {
        int h_baru = (int)(w / aspek);
        y += (h - h_baru) / 2;
        h = h_baru;
    }
    params = NULL;
    {
        jclass kelas = jni_kelas(
            env, "android/widget/FrameLayout$LayoutParams");
        if (kelas) {
            jmethodID ctor = jni_metode(env, kelas, "<init>",
                                        "(II)V");
            FnNewObject buat = (FnNewObject)hp_fn(env, 28);
            if (ctor && buat)
                params = buat(env, kelas, ctor, w, h);
            jni_hapus_lokal(env, kelas);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, params);
                params = NULL;
            }
        }
    }
    if (!params) return;
    {
        jmethodID id = metode_dari(
            env, "android/view/ViewGroup$MarginLayoutParams",
            "setMargins", "(IIII)V");
        if (id) {
            FnCallVoidMethod panggil =
                (FnCallVoidMethod)hp_fn(env, 61);
            if (panggil) {
                panggil(env, params, id, x, y, 0, 0);
                jni_ada_eksepsi(env);
            }
        }
    }
    hp_void_obj(env, hp_kam_tampilan, "android/view/View",
                "setLayoutParams",
                "(Landroid/view/ViewGroup$LayoutParams;)V",
                params);
    jni_hapus_lokal(env, params);
}

/* Buat/tampilkan TextureView pratinjau kita di akar, tepat di
 * atas SurfaceView gambar (indeks 1) dan di bawah lapisan
 * Button/EditText asli, agar TalkBack tetap menjelajahi
 * tombol Jepret/Tutup Kamera. */
static int hp_kam_buat_tampilan(JNIEnv *env) {
    if (!app.akar_java || !app.aktivitas_java) return 0;
    if (!hp_kam_tampilan) {
        jobject tampilan = hp_baru_obj(
            env, "android/view/TextureView",
            "(Landroid/content/Context;)V", app.aktivitas_java);
        jobject params;
        if (!tampilan) return 0;
        hp_void_int(env, tampilan, "android/view/View",
                    "setImportantForAccessibility", "(I)V",
                    2 /* NO: bukan perhentian TalkBack */);
        hp_void_int(env, tampilan, "android/view/View",
                    "setFocusable", "(Z)V", 0);
        if (hp_kam_pendengar_baru(env, "PendengarPratinjauKamera",
                                  &hp_kam_pendengar_pratinjau))
            hp_void_obj(
                env, tampilan, "android/view/TextureView",
                "setSurfaceTextureListener",
                "(Landroid/view/TextureView$"
                "SurfaceTextureListener;)V",
                hp_kam_pendengar_pratinjau);
        params = NULL;
        {
            jclass kelas = jni_kelas(
                env, "android/widget/FrameLayout$LayoutParams");
            if (kelas) {
                jmethodID ctor = jni_metode(env, kelas, "<init>",
                                            "(II)V");
                FnNewObject buat = (FnNewObject)hp_fn(env, 28);
                if (ctor && buat)
                    params = buat(env, kelas, ctor, hp_kam_lebar,
                                  hp_kam_tinggi);
                jni_hapus_lokal(env, kelas);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, params);
                    params = NULL;
                }
            }
        }
        /* addView(view, indeks 1, params): di atas gambar
         * Nusantara, di bawah tombol asli. */
        {
            jmethodID id = metode_dari(
                env, "android/view/ViewGroup", "addView",
                "(Landroid/view/View;I"
                "Landroid/view/ViewGroup$LayoutParams;)V");
            FnCallVoidMethod panggil =
                (FnCallVoidMethod)hp_fn(env, 61);
            if (id && panggil && params) {
                panggil(env, app.akar_java, id, tampilan, 1,
                        params);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, params);
                    jni_hapus_lokal(env, tampilan);
                    return 0;
                }
            } else {
                jni_hapus_lokal(env, params);
                jni_hapus_lokal(env, tampilan);
                return 0;
            }
        }
        jni_hapus_lokal(env, params);
        hp_kam_tampilan = jni_jadikan_global(env, tampilan);
        jni_hapus_lokal(env, tampilan);
        if (!hp_kam_tampilan) return 0;
    }
    hp_void_int(env, hp_kam_tampilan, "android/view/View",
                "setVisibility", "(I)V", 0 /* VISIBLE */);
    hp_kam_atur_batas(env);
    return 1;
}

static void hp_kam_tutup_internal(JNIEnv *env) {
    if (hp_kam_sesi) {
        hp_void0(env, hp_kam_sesi,
                 "android/hardware/camera2/CameraCaptureSession",
                 "close");
        jni_hapus_global(env, &hp_kam_sesi);
    }
    if (hp_kam_perangkat) {
        hp_void0(env, hp_kam_perangkat,
                 "android/hardware/camera2/CameraDevice",
                 "close");
        jni_hapus_global(env, &hp_kam_perangkat);
    }
    if (hp_kam_pembaca) {
        hp_void0(env, hp_kam_pembaca, "android/media/ImageReader",
                 "close");
        jni_hapus_global(env, &hp_kam_pembaca);
    }
    if (hp_kam_permukaan_pembaca) {
        hp_void0(env, hp_kam_permukaan_pembaca,
                 "android/view/Surface", "release");
        jni_hapus_global(env, &hp_kam_permukaan_pembaca);
    }
    if (hp_kam_permukaan) {
        hp_void0(env, hp_kam_permukaan, "android/view/Surface",
                 "release");
        jni_hapus_global(env, &hp_kam_permukaan);
    }
    jni_hapus_global(env, &hp_kam_tekstur);
    hp_kam_keadaan = 0;
}

static void hp_kam_mulai_pratinjau(JNIEnv *env) {
    jobject pembuat, permintaan, kunci, nilai;
    int hasil = 0;
    if (!hp_kam_perangkat || !hp_kam_sesi || !hp_kam_permukaan)
        return;
    /* TEMPLATE_PREVIEW = 1 */
    pembuat = hp_obj_int(
        env, hp_kam_perangkat,
        "android/hardware/camera2/CameraDevice",
        "createCaptureRequest",
        "(I)Landroid/hardware/camera2/CaptureRequest$Builder;", 1);
    if (!pembuat) {
        hp_panggil_hasil(env, "hasil_kamera",
                         "gagal, permintaan pratinjau ditolak HP",
                         NULL);
        return;
    }
    hp_void_obj(env, pembuat,
                "android/hardware/camera2/CaptureRequest$Builder",
                "addTarget", "(Landroid/view/Surface;)V",
                hp_kam_permukaan);
    kunci = hp_field_statis_objek(
        env, "android/hardware/camera2/CaptureRequest",
        "CONTROL_AF_MODE",
        "Landroid/hardware/camera2/CaptureRequest$Key;");
    nilai = hp_kam_integer(env, 4 /* CONTINUOUS_PICTURE */);
    if (kunci && nilai)
        hp_kam_void_obj_obj(
            env, pembuat,
            "android/hardware/camera2/CaptureRequest$Builder",
            "set",
            "(Landroid/hardware/camera2/CaptureRequest$Key;"
            "Ljava/lang/Object;)V", kunci, nilai);
    jni_hapus_lokal(env, kunci);
    jni_hapus_lokal(env, nilai);
    permintaan = jni_panggil_objek(
        env, pembuat,
        "android/hardware/camera2/CaptureRequest$Builder",
        "build", "()Landroid/hardware/camera2/CaptureRequest;");
    jni_hapus_lokal(env, pembuat);
    if (!permintaan ||
        !hp_kam_int_obj_obj_obj(
            env, hp_kam_sesi,
            "android/hardware/camera2/CameraCaptureSession",
            "setRepeatingRequest",
            "(Landroid/hardware/camera2/CaptureRequest;"
            "Landroid/hardware/camera2/CameraCaptureSession$"
            "CaptureCallback;Landroid/os/Handler;)I",
            permintaan, NULL, hp_kam_handler(env), &hasil)) {
        jni_hapus_lokal(env, permintaan);
        hp_panggil_hasil(env, "hasil_kamera",
                         "gagal, pratinjau kamera ditolak HP",
                         NULL);
        return;
    }
    jni_hapus_lokal(env, permintaan);
    hp_kam_keadaan = 3;
    hp_panggil_hasil(
        env, "hasil_kamera",
        "pratinjau menyala, ketuk Jepret untuk memotret", NULL);
}

static void hp_kam_mulai_sesi(JNIEnv *env) {
    jobject daftar;
    if (!hp_kam_perangkat || !hp_kam_permukaan) return;
    if (!hp_kam_pembaca) {
        /* ImageReader.newInstance(lebar, tinggi, JPEG=256, 2) */
        jclass kelas = jni_kelas(env, "android/media/ImageReader");
        jobject pembaca = NULL;
        if (kelas) {
            FnGetStaticMethodID get =
                (FnGetStaticMethodID)hp_fn(env, 113);
            FnCallStaticObjectMethod panggil =
                (FnCallStaticObjectMethod)hp_fn(env, 114);
            jmethodID id = get ? get(env, kelas, "newInstance",
                                     "(IIII)Landroid/media/"
                                     "ImageReader;")
                               : NULL;
            if (id && panggil)
                pembaca = panggil(env, kelas, id,
                                  hp_kam_lebar_foto,
                                  hp_kam_tinggi_foto, 256, 2);
            jni_hapus_lokal(env, kelas);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, pembaca);
                pembaca = NULL;
            }
        }
        if (!pembaca) {
            hp_panggil_hasil(env, "hasil_kamera",
                             "gagal, pembaca foto ditolak HP",
                             NULL);
            return;
        }
        hp_kam_pembaca = jni_jadikan_global(env, pembaca);
        jni_hapus_lokal(env, pembaca);
        if (hp_kam_pendengar_baru(env, "PendengarGambarKamera",
                                  &hp_kam_pendengar_gambar))
            hp_kam_void_obj_obj(
                env, hp_kam_pembaca, "android/media/ImageReader",
                "setOnImageAvailableListener",
                "(Landroid/media/ImageReader$"
                "OnImageAvailableListener;Landroid/os/Handler;)V",
                hp_kam_pendengar_gambar, hp_kam_handler(env));
        {
            jobject permukaan = jni_panggil_objek(
                env, hp_kam_pembaca, "android/media/ImageReader",
                "getSurface", "()Landroid/view/Surface;");
            hp_kam_permukaan_pembaca =
                jni_jadikan_global(env, permukaan);
            jni_hapus_lokal(env, permukaan);
        }
    }
    if (!hp_kam_permukaan_pembaca) {
        hp_panggil_hasil(env, "hasil_kamera",
                         "gagal, permukaan foto ditolak HP", NULL);
        return;
    }
    daftar = hp_baru0(env, "java/util/ArrayList");
    if (!daftar) return;
    /* add() yang benar lewat metode List.add(Object). */
    {
        jmethodID id = metode_dari(env, "java/util/List", "add",
                                   "(Ljava/lang/Object;)Z");
        FnCallBooleanMethod panggil =
            (FnCallBooleanMethod)hp_fn(env, 37);
        if (id && panggil) {
            panggil(env, daftar, id, hp_kam_permukaan);
            jni_ada_eksepsi(env);
            panggil(env, daftar, id, hp_kam_permukaan_pembaca);
            jni_ada_eksepsi(env);
        }
    }
    if (hp_kam_pendengar_baru(env, "PendengarSesiKamera",
                              &hp_kam_pendengar_sesi) &&
        !hp_kam_void_obj_obj_obj(
            env, hp_kam_perangkat,
            "android/hardware/camera2/CameraDevice",
            "createCaptureSession",
            "(Ljava/util/List;Landroid/hardware/camera2/"
            "CameraCaptureSession$StateCallback;"
            "Landroid/os/Handler;)V",
            daftar, hp_kam_pendengar_sesi,
            hp_kam_handler(env)))
        hp_panggil_hasil(env, "hasil_kamera",
                         "gagal, sesi kamera ditolak HP", NULL);
    jni_hapus_lokal(env, daftar);
}

static void hp_kam_buka_perangkat(JNIEnv *env) {
    if (hp_kam_perangkat || hp_kam_keadaan >= 2) return;
    if (!hp_kam_id[0] && !hp_kam_kenali(env)) {
        hp_panggil_hasil(env, "hasil_kamera",
                         "gagal, kamera HP tidak ditemukan", NULL);
        return;
    }
    if (!hp_kam_pendengar_baru(env, "PendengarKamera",
                               &hp_kam_pendengar))
        return;
    hp_kam_keadaan = 2;
    if (!hp_kam_void_teks_obj_obj(
            env, hp_kam_manajer,
            "android/hardware/camera2/CameraManager",
            "openCamera",
            "(Ljava/lang/String;Landroid/hardware/camera2/"
            "CameraDevice$StateCallback;Landroid/os/Handler;)V",
            hp_kam_id, hp_kam_pendengar, hp_kam_handler(env))) {
        hp_kam_keadaan = 0;
        hp_panggil_hasil(env, "hasil_kamera",
                         "gagal, kamera HP menolak dibuka", NULL);
    }
}

/* Callback DEX kita (RegisterNatives di android_main.c). */
static void hp_native_kamera_peristiwa(JNIEnv *env, jobject pendengar,
                                       int kode, jobject perangkat,
                                       int galat) {
    (void)pendengar;
    app.jni = env;
    if (kode == 1 /* onOpened */) {
        jni_hapus_global(env, &hp_kam_perangkat);
        hp_kam_perangkat = jni_jadikan_global(env, perangkat);
        hp_kam_mulai_sesi(env);
    } else {
        char pesan[160];
        hp_kam_tutup_internal(env);
        if (kode == 3)
            snprintf(pesan, sizeof(pesan),
                     "gagal, kamera HP galat %d", galat);
        else
            snprintf(pesan, sizeof(pesan),
                     "kamera terputus dari HP");
        hp_panggil_hasil(env, "hasil_kamera", pesan, NULL);
    }
}
static void hp_native_sesi_kamera(JNIEnv *env, jobject pendengar,
                                  int kode, jobject sesi) {
    (void)pendengar;
    app.jni = env;
    if (kode == 1 /* onConfigured */) {
        jni_hapus_global(env, &hp_kam_sesi);
        hp_kam_sesi = jni_jadikan_global(env, sesi);
        hp_kam_mulai_pratinjau(env);
    } else {
        hp_panggil_hasil(env, "hasil_kamera",
                         "gagal, sesi kamera ditolak HP", NULL);
    }
}
static void hp_native_pratinjau_siap(JNIEnv *env, jobject pendengar,
                                     jobject tekstur, int lebar,
                                     int tinggi) {
    jobject permukaan;
    (void)pendengar; (void)lebar; (void)tinggi;
    app.jni = env;
    if (hp_kam_keadaan == 0) return; /* kamera sudah ditutup */
    jni_hapus_global(env, &hp_kam_tekstur);
    hp_kam_tekstur = jni_jadikan_global(env, tekstur);
    {
        jmethodID id = metode_dari(
            env, "android/graphics/SurfaceTexture",
            "setDefaultBufferSize", "(II)V");
        FnCallVoidMethod panggil =
            (FnCallVoidMethod)hp_fn(env, 61);
        if (id && panggil) {
            panggil(env, tekstur, id, hp_kam_lebar_pratinjau,
                    hp_kam_tinggi_pratinjau);
            jni_ada_eksepsi(env);
        }
    }
    if (hp_kam_permukaan) {
        hp_void0(env, hp_kam_permukaan, "android/view/Surface",
                 "release");
        jni_hapus_global(env, &hp_kam_permukaan);
    }
    permukaan = hp_baru_obj(env, "android/view/Surface",
                            "(Landroid/graphics/SurfaceTexture;)V",
                            tekstur);
    hp_kam_permukaan = jni_jadikan_global(env, permukaan);
    jni_hapus_lokal(env, permukaan);
    hp_kam_atur_batas(env);
    if (hp_kam_perangkat) hp_kam_mulai_sesi(env);
    else hp_kam_buka_perangkat(env);
}
static void hp_native_pratinjau_ukuran(JNIEnv *env, jobject pendengar,
                                       jobject tekstur, int lebar,
                                       int tinggi) {
    (void)pendengar; (void)tekstur; (void)lebar; (void)tinggi;
    app.jni = env;
    hp_kam_atur_batas(env);
}
static unsigned char hp_native_pratinjau_hancur(JNIEnv *env,
                                                jobject pendengar,
                                                jobject tekstur) {
    (void)pendengar; (void)tekstur;
    app.jni = env;
    hp_kam_tutup_internal(env);
    return 1; /* TextureView boleh melepas SurfaceTexture */
}
static void hp_native_tangkap_gagal(JNIEnv *env, jobject pendengar) {
    (void)pendengar;
    app.jni = env;
    if (hp_kam_keadaan == 4) hp_kam_keadaan = 3;
    hp_panggil_hasil(env, "hasil_kamera",
                     "gagal, jepretan ditolak HP, coba lagi",
                     NULL);
}

/* Simpan byte JPEG ke MediaStore Pictures/Pla. 1 bila ok. */
static int hp_kam_simpan_mediastore(JNIEnv *env,
                                    const signed char *byte,
                                    int jumlah, const char *nama) {
    jobject resolver, koleksi, nilai, uri = NULL, aliran = NULL;
    jarray larik = NULL;
    int ok = 0;
    resolver = jni_panggil_objek(
        env, app.aktivitas_java, "android/content/Context",
        "getContentResolver",
        "()Landroid/content/ContentResolver;");
    koleksi = hp_field_statis_objek(
        env, "android/provider/MediaStore$Images$Media",
        "EXTERNAL_CONTENT_URI", "Landroid/net/Uri;");
    nilai = hp_baru0(env, "android/content/ContentValues");
    if (resolver && koleksi && nilai) {
        hp_void_teks_teks(env, nilai,
                          "android/content/ContentValues", "put",
                          "(Ljava/lang/String;Ljava/lang/String;)V",
                          "_display_name", nama);
        hp_void_teks_teks(env, nilai,
                          "android/content/ContentValues", "put",
                          "(Ljava/lang/String;Ljava/lang/String;)V",
                          "mime_type", "image/jpeg");
        if (sdk_versi(env) >= 29) {
            jobject satu = hp_kam_integer(env, 1);
            hp_void_teks_teks(env, nilai,
                              "android/content/ContentValues",
                              "put",
                              "(Ljava/lang/String;"
                              "Ljava/lang/String;)V",
                              "relative_path", "Pictures/Pla");
            if (satu) {
                jmethodID id = metode_dari(
                    env, "android/content/ContentValues", "put",
                    "(Ljava/lang/String;Ljava/lang/Integer;)V");
                FnCallVoidMethod panggil =
                    (FnCallVoidMethod)hp_fn(env, 61);
                jobject kunci = jni_teks(env, "is_pending");
                if (id && panggil && kunci) {
                    panggil(env, nilai, id, kunci, satu);
                    jni_ada_eksepsi(env);
                }
                jni_hapus_lokal(env, kunci);
                jni_hapus_lokal(env, satu);
            }
        }
        {
            jmethodID id = metode_dari(
                env, "android/content/ContentResolver", "insert",
                "(Landroid/net/Uri;"
                "Landroid/content/ContentValues;)"
                "Landroid/net/Uri;");
            FnCallObjectMethod panggil =
                (FnCallObjectMethod)hp_fn(env, 34);
            if (id && panggil) {
                uri = panggil(env, resolver, id, koleksi, nilai);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, uri);
                    uri = NULL;
                }
            }
        }
    }
    if (uri && resolver) {
        aliran = hp_obj_obj(
            env, resolver, "android/content/ContentResolver",
            "openOutputStream",
            "(Landroid/net/Uri;)Ljava/io/OutputStream;", uri);
    }
    if (aliran) {
        FnNewByteArrayHp buat =
            (FnNewByteArrayHp)hp_fn(env, 176);
        FnSetByteArrayRegionHp atur =
            (FnSetByteArrayRegionHp)hp_fn(env, 208);
        if (buat && atur) {
            larik = buat(env, jumlah);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, larik);
                larik = NULL;
            }
        }
        if (larik) {
            atur(env, larik, 0, jumlah, byte);
            ok = !jni_ada_eksepsi(env) &&
                 hp_void_obj(env, aliran, "java/io/OutputStream",
                             "write", "([B)V", larik);
        }
        hp_void0(env, aliran, "java/io/OutputStream", "close");
        jni_hapus_lokal(env, aliran);
    }
    if (uri && resolver && sdk_versi(env) >= 29) {
        /* Bersihkan is_pending (atau hapus baris bila gagal). */
        if (ok) {
            jobject nilai2 = hp_baru0(
                env, "android/content/ContentValues");
            jobject nol = hp_kam_integer(env, 0);
            if (nilai2 && nol) {
                jmethodID id_put = metode_dari(
                    env, "android/content/ContentValues", "put",
                    "(Ljava/lang/String;Ljava/lang/Integer;)V");
                FnCallVoidMethod panggil_put =
                    (FnCallVoidMethod)hp_fn(env, 61);
                jobject kunci = jni_teks(env, "is_pending");
                if (id_put && panggil_put && kunci) {
                    panggil_put(env, nilai2, id_put, kunci, nol);
                    jni_ada_eksepsi(env);
                }
                jni_hapus_lokal(env, kunci);
                {
                    jmethodID id = metode_dari(
                        env, "android/content/ContentResolver",
                        "update",
                        "(Landroid/net/Uri;"
                        "Landroid/content/ContentValues;"
                        "Ljava/lang/String;[Ljava/lang/String;)I");
                    FnCallIntMethod panggil =
                        (FnCallIntMethod)hp_fn(env, 49);
                    if (id && panggil) {
                        panggil(env, resolver, id, uri, nilai2,
                                NULL, NULL);
                        jni_ada_eksepsi(env);
                    }
                }
            }
            jni_hapus_lokal(env, nol);
            jni_hapus_lokal(env, nilai2);
        } else {
            jmethodID id = metode_dari(
                env, "android/content/ContentResolver", "delete",
                "(Landroid/net/Uri;Ljava/lang/String;"
                "[Ljava/lang/String;)I");
            FnCallIntMethod panggil =
                (FnCallIntMethod)hp_fn(env, 49);
            if (id && panggil) {
                panggil(env, resolver, id, uri, NULL, NULL);
                jni_ada_eksepsi(env);
            }
        }
    }
    jni_hapus_lokal(env, larik);
    jni_hapus_lokal(env, uri);
    jni_hapus_lokal(env, nilai);
    jni_hapus_lokal(env, koleksi);
    jni_hapus_lokal(env, resolver);
    return ok;
}

static void hp_native_gambar_kamera(JNIEnv *env, jobject pendengar,
                                    jobject pembaca) {
    jobject gambar, larik_bidang, bidang, penyangga;
    const signed char *byte = NULL;
    int jumlah = 0, posisi = 0, ok = 0;
    char nama[96], pesan[220];
    struct timespec waktu;
    (void)pendengar;
    app.jni = env;
    gambar = jni_panggil_objek(env, pembaca,
                               "android/media/ImageReader",
                               "acquireNextImage",
                               "()Landroid/media/Image;");
    if (!gambar) return;
    larik_bidang = jni_panggil_objek(env, gambar,
                                     "android/media/Image",
                                     "getPlanes",
                                     "()[Landroid/media/"
                                     "Image$Plane;");
    bidang = NULL;
    if (larik_bidang) {
        FnGetObjectArrayElementHp ambil =
            (FnGetObjectArrayElementHp)hp_fn(env, 173);
        if (ambil) bidang = ambil(env, larik_bidang, 0);
        if (jni_ada_eksepsi(env)) {
            jni_hapus_lokal(env, bidang);
            bidang = NULL;
        }
    }
    penyangga = bidang ? jni_panggil_objek(
                             env, bidang, "android/media/Image$Plane",
                             "getBuffer",
                             "()Ljava/nio/ByteBuffer;")
                       : NULL;
    if (penyangga) {
        FnGetDirectBufferAddress alamat =
            (FnGetDirectBufferAddress)hp_fn(env, 230);
        hp_int0(env, penyangga, "java/nio/Buffer", "remaining",
                &jumlah);
        hp_int0(env, penyangga, "java/nio/Buffer", "position",
                &posisi);
        if (alamat && jumlah > 0) {
            const signed char *dasar =
                (const signed char *)alamat(env, penyangga);
            if (dasar) byte = dasar + posisi;
        }
    }
    waktu.tv_sec = 0;
    waktu.tv_nsec = 0;
    clock_gettime(0 /* CLOCK_REALTIME */, &waktu);
    snprintf(nama, sizeof(nama), "pla-foto-%lld.jpg",
             (long long)waktu.tv_sec);
    if (byte && jumlah > 0)
        ok = hp_kam_simpan_mediastore(env, byte, jumlah, nama);
    jni_hapus_lokal(env, penyangga);
    jni_hapus_lokal(env, bidang);
    jni_hapus_lokal(env, larik_bidang);
    hp_void0(env, gambar, "android/media/Image", "close");
    jni_hapus_lokal(env, gambar);
    if (hp_kam_keadaan == 4) hp_kam_keadaan = 3;
    if (ok)
        snprintf(pesan, sizeof(pesan),
                 "berhasil, foto tersimpan di Pictures/Pla "
                 "nama %s", nama);
    else
        snprintf(pesan, sizeof(pesan),
                 "gagal, foto tidak tersimpan");
    hp_panggil_hasil(env, "hasil_kamera", pesan, NULL);
}

/* kamera_buka(x,y,lebar,tinggi): tampilkan pratinjau kamera
 * kita pada kotak itu dan buka kamera belakang HP. */
static NusValue hp_host_kamera_buka(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    if (!env || !app.aktivitas_java)
        return hp_status_gagal("aktivitas tidak ada");
    hp_kam_x = (int)hp_arg_angka(args, argc, 0, 0);
    hp_kam_y = (int)hp_arg_angka(args, argc, 1, 0);
    hp_kam_lebar = (int)hp_arg_angka(args, argc, 2, 0);
    hp_kam_tinggi = (int)hp_arg_angka(args, argc, 3, 0);
    if (hp_kam_lebar < 1 || hp_kam_tinggi < 1)
        return hp_status_gagal("kotak pratinjau kosong");
    if (!izin_diberikan(env, "android.permission.CAMERA")) {
        const char *daftar[1] = {"android.permission.CAMERA"};
        hp_kam_dalam_menunggu_izin = 1;
        snprintf(hp_izin_terakhir, sizeof(hp_izin_terakhir),
                 "kamera");
        if (!hp_minta_izin_daftar(env, daftar, 1,
                                  HP_KODE_IZIN_KAMERA)) {
            hp_kam_dalam_menunggu_izin = 0;
            return hp_status_gagal("izin kamera gagal diminta");
        }
        return nus_teks("status=menunggu_izin;sebab=izinkan "
                        "kamera, pratinjau langsung menyala");
    }
    if (!hp_kam_kenali(env))
        return hp_status_gagal("kamera HP tidak ditemukan");
    if (!hp_kam_buat_tampilan(env))
        return hp_status_gagal("layar pratinjau gagal dibuat");
    if (hp_kam_keadaan == 0) hp_kam_keadaan = 1;
    /* Permukaan mungkin sudah tersedia (tampilan dipakai
     * lagi): lanjutkan tanpa menunggu callback. */
    {
        int tersedia = 0;
        if (hp_bool0(env, hp_kam_tampilan,
                     "android/view/TextureView", "isAvailable",
                     &tersedia) && tersedia && !hp_kam_permukaan) {
            jobject tekstur = jni_panggil_objek(
                env, hp_kam_tampilan, "android/view/TextureView",
                "getSurfaceTexture",
                "()Landroid/graphics/SurfaceTexture;");
            if (tekstur) {
                hp_native_pratinjau_siap(env, NULL, tekstur,
                                         hp_kam_lebar,
                                         hp_kam_tinggi);
                jni_hapus_lokal(env, tekstur);
            }
        }
    }
    return nus_teks("status=ok;sebab=pratinjau kamera kita "
                    "disiapkan");
}

/* kamera_jepret(): foto JPEG ukuran sensor terbesar. */
static NusValue hp_host_kamera_jepret(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    jobject pembuat, permintaan;
    int hasil = 0, ok;
    (void)args; (void)argc;
    if (!env || hp_kam_keadaan != 3 || !hp_kam_perangkat ||
        !hp_kam_sesi || !hp_kam_permukaan_pembaca)
        return hp_status_gagal("pratinjau belum menyala, tunggu "
                               "pengumuman pratinjau menyala");
    /* TEMPLATE_STILL_CAPTURE = 2 */
    pembuat = hp_obj_int(
        env, hp_kam_perangkat,
        "android/hardware/camera2/CameraDevice",
        "createCaptureRequest",
        "(I)Landroid/hardware/camera2/CaptureRequest$Builder;", 2);
    if (!pembuat)
        return hp_status_gagal("permintaan jepret ditolak HP");
    hp_void_obj(env, pembuat,
                "android/hardware/camera2/CaptureRequest$Builder",
                "addTarget", "(Landroid/view/Surface;)V",
                hp_kam_permukaan_pembaca);
    {
        static const struct {
            const char *kunci;
            int nilai;
        } atur[3] = {
            {"CONTROL_AF_MODE", 4},       /* CONTINUOUS_PICTURE */
            {"FLASH_MODE", 0},            /* FLASH_MODE_OFF */
            {"JPEG_ORIENTATION", -1},     /* diisi orientasi */
        };
        int i;
        for (i = 0; i < 3; i++) {
            jobject kunci = hp_field_statis_objek(
                env, "android/hardware/camera2/CaptureRequest",
                atur[i].kunci,
                "Landroid/hardware/camera2/CaptureRequest$Key;");
            jobject nilai = hp_kam_integer(
                env, atur[i].nilai >= 0
                         ? atur[i].nilai
                         : hp_kam_orientasi_sensor);
            if (kunci && nilai)
                hp_kam_void_obj_obj(
                    env, pembuat,
                    "android/hardware/camera2/"
                    "CaptureRequest$Builder",
                    "set",
                    "(Landroid/hardware/camera2/"
                    "CaptureRequest$Key;Ljava/lang/Object;)V",
                    kunci, nilai);
            jni_hapus_lokal(env, kunci);
            jni_hapus_lokal(env, nilai);
        }
    }
    permintaan = jni_panggil_objek(
        env, pembuat,
        "android/hardware/camera2/CaptureRequest$Builder",
        "build", "()Landroid/hardware/camera2/CaptureRequest;");
    jni_hapus_lokal(env, pembuat);
    if (hp_kam_pendengar_baru(env, "PendengarTangkapKamera",
                              &hp_kam_pendengar_tangkap)) {
        /* kosong */
    }
    ok = permintaan &&
         hp_kam_int_obj_obj_obj(
             env, hp_kam_sesi,
             "android/hardware/camera2/CameraCaptureSession",
             "capture",
             "(Landroid/hardware/camera2/CaptureRequest;"
             "Landroid/hardware/camera2/CameraCaptureSession$"
             "CaptureCallback;Landroid/os/Handler;)I",
             permintaan, hp_kam_pendengar_tangkap,
             hp_kam_handler(env), &hasil);
    jni_hapus_lokal(env, permintaan);
    if (!ok)
        return hp_status_gagal("jepretan ditolak HP");
    hp_kam_keadaan = 4;
    return nus_teks("status=ok;sebab=menjepret, tunggu "
                    "pengumuman foto tersimpan");
}

/* kamera_tutup(): tutup kamera dan sembunyikan pratinjau. */
static NusValue hp_host_kamera_tutup(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    (void)args; (void)argc;
    if (!env) return nus_angka(0);
    hp_kam_tutup_internal(env);
    if (hp_kam_tampilan)
        hp_void_int(env, hp_kam_tampilan, "android/view/View",
                    "setVisibility", "(I)V", 8 /* GONE */);
    return nus_angka(1);
}

/* Nilai sensor hidup (v3.1): pendengar DEX kita
 * PendengarSensor (SensorEventListener) meneruskan tiap
 * SensorEvent ke hp_native_sensor di bawah, yang menyimpan
 * nilai terakhir per tipe sensor. sensor_baca mendaftarkan
 * pendengar sekali per tipe lalu mengembalikan nilai
 * terakhir yang sudah datang. Panggilan pertama biasanya
 * nilai_hidup=0 (menunggu peristiwa pertama, karena
 * peristiwa dikirim lewat looper utama dan pemanggil tidak
 * boleh menahannya); panggilan berikutnya membawa nilai
 * hidup. Ini cara resmi Android — tidak ada API polling. */
#define HP_SENSOR_TIPE_MAKS 32
static float hp_sensor_nilai[HP_SENSOR_TIPE_MAKS][3];
static int hp_sensor_jumlah[HP_SENSOR_TIPE_MAKS];
static int hp_sensor_ada_nilai[HP_SENSOR_TIPE_MAKS];
static int hp_sensor_terdaftar[HP_SENSOR_TIPE_MAKS];
static jobject hp_sensor_pendengar = NULL; /* global ref */

static void hp_native_sensor(JNIEnv *env, jobject pendengar,
                             jobject peristiwa) {
    jobject sensor, larik;
    int tipe = -1, i, jumlah = 0;
    float nilai[3] = {0.0f, 0.0f, 0.0f};
    FnGetArrayLength panjang;
    FnGetFloatArrayRegionHp ambil;
    (void)pendengar;
    if (!env || !peristiwa) return;
    sensor = hp_get_objek_field(env, peristiwa,
                                "android/hardware/SensorEvent",
                                "sensor",
                                "Landroid/hardware/Sensor;");
    if (sensor) {
        hp_int0(env, sensor, "android/hardware/Sensor",
                "getType", &tipe);
        jni_hapus_lokal(env, sensor);
    }
    if (tipe < 0 || tipe >= HP_SENSOR_TIPE_MAKS) return;
    larik = hp_get_objek_field(env, peristiwa,
                               "android/hardware/SensorEvent",
                               "values", "[F");
    if (!larik) return;
    panjang = (FnGetArrayLength)hp_fn(env, 171);
    ambil = (FnGetFloatArrayRegionHp)hp_fn(env, 205);
    if (panjang && ambil) {
        jumlah = panjang(env, larik);
        if (jni_ada_eksepsi(env)) jumlah = 0;
        if (jumlah > 3) jumlah = 3;
        if (jumlah > 0) {
            ambil(env, larik, 0, jumlah, nilai);
            if (jni_ada_eksepsi(env)) jumlah = 0;
        }
    }
    jni_hapus_lokal(env, larik);
    if (jumlah <= 0) return;
    for (i = 0; i < 3; i++)
        hp_sensor_nilai[tipe][i] = i < jumlah ? nilai[i] : 0.0f;
    hp_sensor_jumlah[tipe] = jumlah;
    hp_sensor_ada_nilai[tipe] = 1;
}

/* sensor_baca(jenis) -> teks status + nilai hidup.
 * jenis: cahaya (TYPE_LIGHT=5, lux), akselerometer (1,
 * m/s2 x/y/z), kompas (TYPE_MAGNETIC_FIELD=2, uT x/y/z),
 * giroskop (4, rad/s x/y/z), jarak (TYPE_PROXIMITY=8, cm),
 * tekanan (TYPE_PRESSURE=6, hPa). */
static NusValue hp_host_sensor_baca(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *jenis = hp_arg_teks(args, argc, 0);
    jobject manajer, sensor;
    int tipe, terdaftar = 0;
    char nama[160], pemasok[120], bersih_nama[160];
    char bersih_pemasok[120], buf[900];
    float rentang = 0.0f, resolusi = 0.0f;
    int jeda = 0;
    if (!jenis)
        return hp_status_gagal("jenis sensor kosong, pakai cahaya "
                               "akselerometer kompas giroskop "
                               "jarak atau tekanan");
    if (strcmp(jenis, "cahaya") == 0) tipe = 5;
    else if (strcmp(jenis, "akselerometer") == 0) tipe = 1;
    else if (strcmp(jenis, "kompas") == 0) tipe = 2;
    else if (strcmp(jenis, "giroskop") == 0) tipe = 4;
    else if (strcmp(jenis, "jarak") == 0) tipe = 8;
    else if (strcmp(jenis, "tekanan") == 0) tipe = 6;
    else return hp_status_gagal("jenis sensor tidak dikenal");
    if (!env || !app.aktivitas_java)
        return hp_status_gagal("aktivitas tidak ada");
    manajer = layanan_sistem(env, app.aktivitas_java, "sensor");
    if (!manajer) return hp_status_gagal("layanan sensor tidak ada");
    sensor = hp_obj_int(env, manajer, "android/hardware/SensorManager",
                        "getDefaultSensor",
                        "(I)Landroid/hardware/Sensor;", tipe);
    if (!sensor) {
        jni_hapus_lokal(env, manajer);
        snprintf(buf, sizeof(buf),
                 "status=tidak_ada;jenis=%s;ada=0;nilai_hidup=0",
                 jenis);
        return nus_teks(buf);
    }
    /* Daftarkan pendengar sekali per tipe sensor. */
    if (!hp_sensor_terdaftar[tipe]) {
        if (!hp_sensor_pendengar) {
            jobject pendengar =
                buat_objek_paket(env, "PendengarSensor");
            if (pendengar) {
                hp_sensor_pendengar =
                    jni_jadikan_global(env, pendengar);
                jni_hapus_lokal(env, pendengar);
            }
        }
        if (hp_sensor_pendengar) {
            int ok = 0;
            /* SENSOR_DELAY_NORMAL = 3 */
            if (hp_bool_obj_obj_int(
                    env, manajer,
                    "android/hardware/SensorManager",
                    "registerListener",
                    "(Landroid/hardware/SensorEventListener;"
                    "Landroid/hardware/Sensor;I)Z",
                    hp_sensor_pendengar, sensor, 3, &ok) && ok)
                hp_sensor_terdaftar[tipe] = 1;
        }
    }
    terdaftar = hp_sensor_terdaftar[tipe];
    nama[0] = pemasok[0] = '\0';
    hp_teks_metode0(env, sensor, "android/hardware/Sensor",
                    "getName", nama, sizeof(nama));
    hp_teks_metode0(env, sensor, "android/hardware/Sensor",
                    "getVendor", pemasok, sizeof(pemasok));
    hp_float0(env, sensor, "android/hardware/Sensor",
              "getMaximumRange", &rentang);
    hp_float0(env, sensor, "android/hardware/Sensor",
              "getResolution", &resolusi);
    hp_int0(env, sensor, "android/hardware/Sensor", "getMinDelay",
            &jeda);
    jni_hapus_lokal(env, sensor);
    jni_hapus_lokal(env, manajer);
    hp_bersih(bersih_nama, sizeof(bersih_nama), nama);
    hp_bersih(bersih_pemasok, sizeof(bersih_pemasok), pemasok);
    if (hp_sensor_ada_nilai[tipe]) {
        snprintf(buf, sizeof(buf),
                 "status=ok;jenis=%s;ada=1;nama=%s;pemasok=%s;"
                 "rentang_maks=%.4f;resolusi=%.6f;jeda_min_us=%d;"
                 "terdaftar=%d;nilai_hidup=1;jumlah_nilai=%d;"
                 "nilai0=%.5f;nilai1=%.5f;nilai2=%.5f",
                 jenis, bersih_nama, bersih_pemasok,
                 (double)rentang, (double)resolusi, jeda,
                 terdaftar, hp_sensor_jumlah[tipe],
                 (double)hp_sensor_nilai[tipe][0],
                 (double)hp_sensor_nilai[tipe][1],
                 (double)hp_sensor_nilai[tipe][2]);
    } else {
        snprintf(buf, sizeof(buf),
                 "status=tersedia;jenis=%s;ada=1;nama=%s;"
                 "pemasok=%s;rentang_maks=%.4f;resolusi=%.6f;"
                 "jeda_min_us=%d;terdaftar=%d;nilai_hidup=0;"
                 "sebab=pendengar terdaftar, nilai pertama "
                 "belum datang, panggil lagi sebentar lagi",
                 jenis, bersih_nama, bersih_pemasok,
                 (double)rentang, (double)resolusi, jeda,
                 terdaftar);
    }
    return nus_teks(buf);
}

/* lokasi_terakhir() -> status=ok;lintang=;bujur=;akurasi_m=;
 * penyedia=;waktu_ms=  atau status=gagal;sebab=...
 * Hanya lokasi terakhir yang diketahui sistem (gps, lalu
 * network, lalu passive); tidak memulai pencarian baru. */
static NusValue hp_host_lokasi_terakhir(NusValue *args, int argc) {
    static const char *penyedia_coba[3] = {"gps", "network",
                                           "passive"};
    JNIEnv *env = jni_env_utas();
    jobject manajer, lokasi = NULL;
    double lintang = 0.0, bujur = 0.0;
    float akurasi = 0.0f;
    long long waktu = 0;
    char penyedia[64], bersih[64], buf[512];
    int i;
    (void)args; (void)argc;
    if (!env || !app.aktivitas_java)
        return hp_status_gagal("aktivitas tidak ada");
    if (!izin_diberikan(env,
                        "android.permission.ACCESS_FINE_LOCATION") &&
        !izin_diberikan(env,
                        "android.permission.ACCESS_COARSE_LOCATION"))
        return hp_status_gagal("izin lokasi belum diberikan, "
                               "panggil minta_izin lokasi dulu");
    manajer = layanan_sistem(env, app.aktivitas_java, "location");
    if (!manajer) return hp_status_gagal("layanan lokasi tidak ada");
    for (i = 0; i < 3 && !lokasi; i++)
        lokasi = hp_obj_teks(env, manajer,
                             "android/location/LocationManager",
                             "getLastKnownLocation",
                             "(Ljava/lang/String;)"
                             "Landroid/location/Location;",
                             penyedia_coba[i]);
    jni_hapus_lokal(env, manajer);
    if (!lokasi)
        return hp_status_gagal("belum ada lokasi terakhir "
                               "diketahui sistem");
    hp_double0(env, lokasi, "android/location/Location",
               "getLatitude", &lintang);
    hp_double0(env, lokasi, "android/location/Location",
               "getLongitude", &bujur);
    hp_float0(env, lokasi, "android/location/Location",
              "getAccuracy", &akurasi);
    hp_long0(env, lokasi, "android/location/Location", "getTime",
             &waktu);
    penyedia[0] = '\0';
    hp_teks_metode0(env, lokasi, "android/location/Location",
                    "getProvider", penyedia, sizeof(penyedia));
    jni_hapus_lokal(env, lokasi);
    hp_bersih(bersih, sizeof(bersih), penyedia);
    snprintf(buf, sizeof(buf),
             "status=ok;lintang=%.7f;bujur=%.7f;akurasi_m=%.1f;"
             "penyedia=%s;waktu_ms=%lld",
             lintang, bujur, (double)akurasi, bersih, waktu);
    return nus_teks(buf);
}

/* bluetooth_status() -> status=ok;ada=1;nyala=0/1;nama=...
 * atau status=tidak_ada;ada=0;nyala=0. Nama adaptor di
 * Android 12+ butuh izin BLUETOOTH_CONNECT; tanpa izin
 * nama dikosongkan (izin_nama=0), bukan crash. */
static NusValue hp_host_bluetooth_status(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    jobject adaptor;
    int nyala = 0, izin_nama = 1;
    char nama[160], bersih[160], buf[512];
    (void)args; (void)argc;
    if (!env) return hp_status_gagal("env tidak ada");
    adaptor = hp_statis_obj0(env, "android/bluetooth/BluetoothAdapter",
                             "getDefaultAdapter",
                             "()Landroid/bluetooth/BluetoothAdapter;");
    if (!adaptor)
        return nus_teks("status=tidak_ada;ada=0;nyala=0;nama=");
    hp_bool0(env, adaptor, "android/bluetooth/BluetoothAdapter",
             "isEnabled", &nyala);
    nama[0] = '\0';
    if (sdk_versi(env) >= 31 && app.aktivitas_java &&
        !izin_diberikan(env,
                        "android.permission.BLUETOOTH_CONNECT"))
        izin_nama = 0;
    if (izin_nama)
        hp_teks_metode0(env, adaptor,
                        "android/bluetooth/BluetoothAdapter",
                        "getName", nama, sizeof(nama));
    jni_hapus_lokal(env, adaptor);
    hp_bersih(bersih, sizeof(bersih), nama);
    snprintf(buf, sizeof(buf),
             "status=ok;ada=1;nyala=%d;nama=%s;izin_nama=%d",
             nyala, bersih, izin_nama);
    return nus_teks(buf);
}

/* bluetooth_daftar() -> status=ok;jumlah=N;perangkat=
 * nama|alamat,nama|alamat (perangkat terpasang/bonded).
 * Nama butuh izin BLUETOOTH_CONNECT di Android 12+;
 * tanpa izin nama dikosongkan, alamat tetap tampil. */
static NusValue hp_host_bluetooth_daftar(NusValue *args,
                                         int argc) {
    JNIEnv *env = jni_env_utas();
    jobject adaptor, himpunan, iterator;
    char daftar[1200], buf[1400];
    int jumlah = 0, izin_nama = 1;
    (void)args; (void)argc;
    if (!env) return hp_status_gagal("env tidak ada");
    adaptor = hp_statis_obj0(env, "android/bluetooth/BluetoothAdapter",
                             "getDefaultAdapter",
                             "()Landroid/bluetooth/BluetoothAdapter;");
    if (!adaptor)
        return nus_teks("status=tidak_ada;jumlah=0;perangkat=");
    if (sdk_versi(env) >= 31 && app.aktivitas_java &&
        !izin_diberikan(env,
                        "android.permission.BLUETOOTH_CONNECT"))
        izin_nama = 0;
    himpunan = jni_panggil_objek(
        env, adaptor, "android/bluetooth/BluetoothAdapter",
        "getBondedDevices", "()Ljava/util/Set;");
    jni_hapus_lokal(env, adaptor);
    if (!himpunan)
        return hp_status_gagal("daftar perangkat terpasang "
                               "tidak bisa dibaca, periksa izin "
                               "bluetooth");
    iterator = jni_panggil_objek(env, himpunan, "java/util/Set",
                                 "iterator",
                                 "()Ljava/util/Iterator;");
    jni_hapus_lokal(env, himpunan);
    if (!iterator)
        return hp_status_gagal("iterator perangkat gagal");
    daftar[0] = '\0';
    for (;;) {
        int ada = 0;
        jobject perangkat;
        char nama[120], alamat[40], bersih[120], entri[200];
        if (!hp_bool0(env, iterator, "java/util/Iterator",
                      "hasNext", &ada) || !ada)
            break;
        perangkat = jni_panggil_objek(env, iterator,
                                      "java/util/Iterator",
                                      "next",
                                      "()Ljava/lang/Object;");
        if (!perangkat) break;
        nama[0] = alamat[0] = '\0';
        if (izin_nama)
            hp_teks_metode0(env, perangkat,
                            "android/bluetooth/BluetoothDevice",
                            "getName", nama, sizeof(nama));
        hp_teks_metode0(env, perangkat,
                        "android/bluetooth/BluetoothDevice",
                        "getAddress", alamat, sizeof(alamat));
        jni_hapus_lokal(env, perangkat);
        hp_bersih(bersih, sizeof(bersih), nama);
        {
            int i;
            for (i = 0; bersih[i]; i++)
                if (bersih[i] == '|' || bersih[i] == ',')
                    bersih[i] = ' ';
        }
        snprintf(entri, sizeof(entri), "%s%s|%s",
                 jumlah ? "," : "", bersih, alamat);
        if ((int)strlen(daftar) + (int)strlen(entri) <
            (int)sizeof(daftar) - 1)
            strcat(daftar, entri);
        jumlah++;
        if (jumlah >= 64) break;
    }
    jni_hapus_lokal(env, iterator);
    snprintf(buf, sizeof(buf),
             "status=ok;jumlah=%d;izin_nama=%d;perangkat=%s",
             jumlah, izin_nama, daftar);
    return nus_teks(buf);
}

/* bluetooth_kirim(alamat, teks) -> teks status.
 * Menyambung profil serial SPP (UUID standar
 * 00001101-0000-1000-8000-00805F9B34FB) ke perangkat
 * terpasang, menulis teks UTF-8, lalu menutup. SINKRON
 * dan bisa menunggu beberapa detik bila perangkat jauh:
 * panggil dari alur kerja, bukan gambar()/sentuh().
 * Butuh izin BLUETOOTH_CONNECT di Android 12+. */
static NusValue hp_host_bluetooth_kirim(NusValue *args,
                                        int argc) {
    JNIEnv *env = jni_env_utas();
    const char *alamat = hp_arg_teks(args, argc, 0);
    const char *teks = hp_arg_teks(args, argc, 1);
    jobject adaptor, perangkat, uuid, soket, aliran, larik;
    FnNewByteArrayHp buat_larik;
    FnSetByteArrayRegionHp isi_larik;
    int panjang, ok;
    if (!env || !alamat || !teks)
        return hp_status_gagal("alamat atau teks kosong");
    if (sdk_versi(env) >= 31 && app.aktivitas_java &&
        !izin_diberikan(env,
                        "android.permission.BLUETOOTH_CONNECT"))
        return hp_status_gagal("izin bluetooth belum diberikan, "
                               "panggil minta_izin bluetooth dulu");
    adaptor = hp_statis_obj0(env, "android/bluetooth/BluetoothAdapter",
                             "getDefaultAdapter",
                             "()Landroid/bluetooth/BluetoothAdapter;");
    if (!adaptor) return hp_status_gagal("bluetooth tidak ada");
    perangkat = hp_obj_teks(
        env, adaptor, "android/bluetooth/BluetoothAdapter",
        "getRemoteDevice",
        "(Ljava/lang/String;)"
        "Landroid/bluetooth/BluetoothDevice;", alamat);
    jni_hapus_lokal(env, adaptor);
    if (!perangkat)
        return hp_status_gagal("alamat bluetooth tidak sah");
    uuid = hp_statis_obj_teks(
        env, "java/util/UUID", "fromString",
        "(Ljava/lang/String;)Ljava/util/UUID;",
        "00001101-0000-1000-8000-00805F9B34FB");
    soket = uuid ? hp_obj_obj(
        env, perangkat, "android/bluetooth/BluetoothDevice",
        "createRfcommSocketToServiceRecord",
        "(Ljava/util/UUID;)"
        "Landroid/bluetooth/BluetoothSocket;", uuid) : NULL;
    jni_hapus_lokal(env, uuid);
    jni_hapus_lokal(env, perangkat);
    if (!soket)
        return hp_status_gagal("soket bluetooth gagal dibuat");
    ok = hp_void0(env, soket,
                  "android/bluetooth/BluetoothSocket", "connect");
    if (!ok) {
        hp_void0(env, soket, "android/bluetooth/BluetoothSocket",
                 "close");
        jni_hapus_lokal(env, soket);
        return hp_status_gagal("sambungan bluetooth gagal, "
                               "perangkat tidak terjangkau atau "
                               "tidak melayani serial SPP");
    }
    aliran = jni_panggil_objek(
        env, soket, "android/bluetooth/BluetoothSocket",
        "getOutputStream", "()Ljava/io/OutputStream;");
    panjang = (int)strlen(teks);
    buat_larik = (FnNewByteArrayHp)hp_fn(env, 176);
    isi_larik = (FnSetByteArrayRegionHp)hp_fn(env, 208);
    larik = (aliran && buat_larik) ? buat_larik(env, panjang)
                                   : NULL;
    if (larik && isi_larik) {
        isi_larik(env, larik, 0, panjang,
                  (const signed char *)teks);
        if (jni_ada_eksepsi(env)) ok = 0;
    } else {
        ok = 0;
    }
    if (ok && aliran && larik)
        ok = hp_void_obj(env, aliran, "java/io/OutputStream",
                         "write", "([B)V", larik);
    if (aliran) {
        hp_void0(env, aliran, "java/io/OutputStream", "flush");
        hp_void0(env, aliran, "java/io/OutputStream", "close");
        jni_hapus_lokal(env, aliran);
    }
    jni_hapus_lokal(env, larik);
    hp_void0(env, soket, "android/bluetooth/BluetoothSocket",
             "close");
    jni_hapus_lokal(env, soket);
    if (!ok) return hp_status_gagal("menulis ke bluetooth gagal");
    {
        char buf[160];
        snprintf(buf, sizeof(buf),
                 "status=ok;terkirim_byte=%d", panjang);
        return nus_teks(buf);
    }
}

/* kerja_latar(judul,persen) -> 1/0. Notifikasi kemajuan di
 * kanal sendiri "pla_kerja_v2"; persen dijepit 0..100, 100 =
 * selesai (kemajuan dihapus, bisa digeser hilang).
 * Ini notifikasi biasa, BUKAN foreground service: proses
 * tetap bisa dibunuh sistem; izin
 * FOREGROUND_SERVICE_DATA_SYNC tidak diperlukan. */
static NusValue hp_host_kerja_latar(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *judul = hp_arg_teks(args, argc, 0);
    double persen_d = hp_arg_angka(args, argc, 1, 0.0);
    int persen = (int)(persen_d + (persen_d >= 0 ? 0.5 : -0.5));
    jobject manajer, kanal, builder, notifikasi;
    char teks[64];
    int ok = 0;
    if (!env || !app.aktivitas_java) return nus_angka(0);
    if (!judul) judul = "Kerja latar";
    if (persen < 0) persen = 0;
    if (persen > 100) persen = 100;
    manajer = layanan_sistem(env, app.aktivitas_java, "notification");
    if (!manajer) return nus_angka(0);
    /* Kanal pla_kerja_v2, IMPORTANCE_DEFAULT=3 agar
     * notifikasi benar-benar muncul terlihat bos. */
    kanal = hp_baru_teks_teks_int(
        env, "android/app/NotificationChannel",
        "(Ljava/lang/String;Ljava/lang/CharSequence;I)V",
        "pla_kerja_v2", "Kerja latar", 3);
    if (kanal) {
        hp_void_obj(env, manajer, "android/app/NotificationManager",
                    "createNotificationChannel",
                    "(Landroid/app/NotificationChannel;)V", kanal);
        jni_hapus_lokal(env, kanal);
    }
    builder = hp_baru_obj_teks(
        env, "android/app/Notification$Builder",
        "(Landroid/content/Context;Ljava/lang/String;)V",
        app.aktivitas_java, "pla_kerja_v2");
    if (builder) {
        snprintf(teks, sizeof(teks), "%s",
                 persen >= 100 ? "Selesai" : "Sedang bekerja");
        if (persen < 100)
            snprintf(teks, sizeof(teks), "%d%%", persen);
        builder_teks(env, builder, "android/app/Notification$Builder",
                     "setContentTitle",
                     "(Ljava/lang/CharSequence;)"
                     "Landroid/app/Notification$Builder;", judul);
        builder_teks(env, builder, "android/app/Notification$Builder",
                     "setContentText",
                     "(Ljava/lang/CharSequence;)"
                     "Landroid/app/Notification$Builder;", teks);
        builder_int(env, builder, "android/app/Notification$Builder",
                    "setSmallIcon",
                    "(I)Landroid/app/Notification$Builder;",
                    0x01080024 /* ic_media_play, seperti notif EQ */);
        builder_int(env, builder, "android/app/Notification$Builder",
                    "setOnlyAlertOnce",
                    "(Z)Landroid/app/Notification$Builder;", 1);
        builder_int(env, builder, "android/app/Notification$Builder",
                    "setOngoing",
                    "(Z)Landroid/app/Notification$Builder;",
                    persen < 100 ? 1 : 0);
        builder_int(env, builder, "android/app/Notification$Builder",
                    "setAutoCancel",
                    "(Z)Landroid/app/Notification$Builder;",
                    persen >= 100 ? 1 : 0);
        {
            /* setProgress(maks, persen, tak_tentu) */
            jmethodID id = metode_dari(
                env, "android/app/Notification$Builder", "setProgress",
                "(IIZ)Landroid/app/Notification$Builder;");
            FnCallObjectMethod panggil =
                (FnCallObjectMethod)hp_fn(env, 34);
            if (id && panggil) {
                jobject hasil = panggil(
                    env, builder, id, persen >= 100 ? 0 : 100,
                    persen >= 100 ? 0 : persen, 0);
                jni_hapus_lokal(env, hasil);
                jni_ada_eksepsi(env);
            }
        }
        notifikasi = builder_bangun(
            env, builder, "android/app/Notification$Builder",
            "()Landroid/app/Notification;");
        if (notifikasi) {
            {
                jmethodID id = metode_dari(
                    env, "android/app/NotificationManager", "notify",
                    "(ILandroid/app/Notification;)V");
                FnCallVoidMethod panggil =
                    (FnCallVoidMethod)hp_fn(env, 61);
                if (id && panggil) {
                    panggil(env, manajer, id, HP_ID_NOTIF_KERJA,
                            notifikasi);
                    ok = !jni_ada_eksepsi(env);
                }
            }
            jni_hapus_lokal(env, notifikasi);
        }
        jni_hapus_lokal(env, builder);
    }
    jni_hapus_lokal(env, manajer);
    return nus_angka(ok ? 1 : 0);
}

/* kerja_latar_selesai() -> 1/0, hapus notifikasi kerja. */
static NusValue hp_host_kerja_latar_selesai(NusValue *args,
                                            int argc) {
    JNIEnv *env = jni_env_utas();
    jobject manajer;
    int ok;
    (void)args; (void)argc;
    if (!env || !app.aktivitas_java) return nus_angka(0);
    manajer = layanan_sistem(env, app.aktivitas_java, "notification");
    if (!manajer) return nus_angka(0);
    ok = hp_void_int(env, manajer, "android/app/NotificationManager",
                     "cancel", "(I)V", HP_ID_NOTIF_KERJA);
    jni_hapus_lokal(env, manajer);
    return nus_angka(ok ? 1 : 0);
}

/* ================= foto ================= */

/* Simpan Bitmap sebagai JPEG mutu 92 ke jalur. 1/0.
 * Tidak me-recycle bitmap (milik pemanggil). */
static int hp_bitmap_simpan_jpeg(JNIEnv *env, jobject bitmap,
                                 const char *jalur) {
    jobject format, aliran;
    int hasil = 0, ok;
    if (!bitmap || !jalur) return 0;
    hp_pastikan_folder_induk(env, jalur);
    format = hp_field_statis_objek(
        env, "android/graphics/Bitmap$CompressFormat", "JPEG",
        "Landroid/graphics/Bitmap$CompressFormat;");
    aliran = hp_baru_teks(env, "java/io/FileOutputStream",
                          "(Ljava/lang/String;)V", jalur);
    if (!format || !aliran) {
        jni_hapus_lokal(env, format);
        jni_hapus_lokal(env, aliran);
        return 0;
    }
    ok = hp_bool_obj_int_obj(
        env, bitmap, "android/graphics/Bitmap", "compress",
        "(Landroid/graphics/Bitmap$CompressFormat;I"
        "Ljava/io/OutputStream;)Z",
        format, 92, aliran, &hasil);
    hp_void0(env, aliran, "java/io/OutputStream", "close");
    jni_hapus_lokal(env, format);
    jni_hapus_lokal(env, aliran);
    return ok && hasil;
}

/* foto_info(jalur) -> status=ok;lebar=;tinggi=;mime=
 * (BitmapFactory.Options inJustDecodeBounds, tanpa decode
 * piksel). */
static NusValue hp_host_foto_info(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *jalur = hp_arg_teks(args, argc, 0);
    jobject opsi, hasil_decode;
    int lebar = 0, tinggi = 0;
    char mime[96], bersih[96], buf[384];
    jobject mime_java;
    if (!env || !jalur) return hp_status_gagal("env atau jalur foto kosong");
    opsi = buat_objek(env, "android/graphics/BitmapFactory$Options",
                      "()V");
    if (!opsi) return hp_status_gagal("Options tidak bisa dibuat");
    hp_set_bool_field(env, opsi,
                      "android/graphics/BitmapFactory$Options",
                      "inJustDecodeBounds", 1);
    /* Dalam mode bounds decodeFile mengembalikan null; itu
     * normal, ukuran dibaca dari field outWidth/outHeight. */
    hasil_decode = hp_statis_obj_teks_obj(
        env, "android/graphics/BitmapFactory", "decodeFile",
        "(Ljava/lang/String;Landroid/graphics/"
        "BitmapFactory$Options;)Landroid/graphics/Bitmap;",
        jalur, opsi);
    jni_hapus_lokal(env, hasil_decode);
    hp_get_int_field(env, opsi,
                     "android/graphics/BitmapFactory$Options",
                     "outWidth", &lebar);
    hp_get_int_field(env, opsi,
                     "android/graphics/BitmapFactory$Options",
                     "outHeight", &tinggi);
    mime[0] = '\0';
    mime_java = hp_get_objek_field(
        env, opsi, "android/graphics/BitmapFactory$Options",
        "outMimeType", "Ljava/lang/String;");
    if (mime_java) {
        baca_teks_java(env, mime_java, mime, sizeof(mime));
        jni_hapus_lokal(env, mime_java);
    }
    jni_hapus_lokal(env, opsi);
    if (lebar <= 0 || tinggi <= 0)
        return hp_status_gagal("berkas bukan foto yang dikenal "
                               "atau tidak ada");
    hp_bersih(bersih, sizeof(bersih), mime);
    snprintf(buf, sizeof(buf),
             "status=ok;lebar=%d;tinggi=%d;mime=%s",
             lebar, tinggi, bersih);
    return nus_teks(buf);
}

/* Matriks warna 4x5 untuk efek foto. 1 bila efek dikenal. */
static int hp_matriks_efek(const char *efek, float m[20]) {
    static const float hitam_putih[20] = {
        0.213f, 0.715f, 0.072f, 0, 0,
        0.213f, 0.715f, 0.072f, 0, 0,
        0.213f, 0.715f, 0.072f, 0, 0,
        0, 0, 0, 1, 0};
    static const float sepia[20] = {
        0.393f, 0.769f, 0.189f, 0, 0,
        0.349f, 0.686f, 0.168f, 0, 0,
        0.272f, 0.534f, 0.131f, 0, 0,
        0, 0, 0, 1, 0};
    static const float terang[20] = {
        1.2f, 0, 0, 0, 10,
        0, 1.2f, 0, 0, 10,
        0, 0, 1.2f, 0, 10,
        0, 0, 0, 1, 0};
    static const float gelap[20] = {
        0.75f, 0, 0, 0, 0,
        0, 0.75f, 0, 0, 0,
        0, 0, 0.75f, 0, 0,
        0, 0, 0, 1, 0};
    const float *sumber = NULL;
    int i;
    if (!efek || strcmp(efek, "normal") == 0) return 0;
    if (strcmp(efek, "hitam_putih") == 0) sumber = hitam_putih;
    else if (strcmp(efek, "sepia") == 0) sumber = sepia;
    else if (strcmp(efek, "terang") == 0) sumber = terang;
    else if (strcmp(efek, "gelap") == 0) sumber = gelap;
    else return -1;
    for (i = 0; i < 20; i++) m[i] = sumber[i];
    return 1;
}

/* foto_olah(masuk,keluar,lebar,tinggi,efek) -> 1/0.
 * Skala menutupi ukuran tujuan lalu potong tengah
 * (center-crop) persis lebar x tinggi, efek ColorMatrix
 * (normal/hitam_putih/sepia/terang/gelap), simpan JPEG 92.
 * lebar/tinggi 1..8192 dan hasil <= 32 megapiksel. */
static NusValue hp_host_foto_olah(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *masuk = hp_arg_teks(args, argc, 0);
    const char *keluar = hp_arg_teks(args, argc, 1);
    int lebar = (int)hp_arg_angka(args, argc, 2, 0);
    int tinggi = (int)hp_arg_angka(args, argc, 3, 0);
    const char *efek = hp_arg_teks(args, argc, 4);
    float matriks[20];
    int pakai_efek;
    jobject sumber = NULL, skala = NULL, potong = NULL;
    jobject hasil = NULL;
    int sumber_lebar = 0, sumber_tinggi = 0, ok = 0;
    if (!env || !masuk || !keluar) return nus_angka(0);
    if (hp_sama_jalur(masuk, keluar)) return nus_angka(0);
    if (lebar < 1 || tinggi < 1 || lebar > 8192 || tinggi > 8192)
        return nus_angka(0);
    if ((long long)lebar * tinggi > 32000000LL) return nus_angka(0);
    pakai_efek = hp_matriks_efek(efek, matriks);
    if (pakai_efek < 0) return nus_angka(0);
    sumber = hp_statis_obj_teks(
        env, "android/graphics/BitmapFactory", "decodeFile",
        "(Ljava/lang/String;)Landroid/graphics/Bitmap;", masuk);
    if (!sumber) return nus_angka(0);
    hp_int0(env, sumber, "android/graphics/Bitmap", "getWidth",
            &sumber_lebar);
    hp_int0(env, sumber, "android/graphics/Bitmap", "getHeight",
            &sumber_tinggi);
    if (sumber_lebar > 0 && sumber_tinggi > 0) {
        double skala_x = (double)lebar / sumber_lebar;
        double skala_y = (double)tinggi / sumber_tinggi;
        double faktor = skala_x > skala_y ? skala_x : skala_y;
        int skala_lebar = (int)(sumber_lebar * faktor + 0.999);
        int skala_tinggi = (int)(sumber_tinggi * faktor + 0.999);
        if (skala_lebar < lebar) skala_lebar = lebar;
        if (skala_tinggi < tinggi) skala_tinggi = tinggi;
        if (skala_lebar == sumber_lebar &&
            skala_tinggi == sumber_tinggi) {
            skala = sumber;
        } else {
            skala = hp_statis_obj_obj_int_int_bool(
                env, "android/graphics/Bitmap", "createScaledBitmap",
                "(Landroid/graphics/Bitmap;IIZ)"
                "Landroid/graphics/Bitmap;",
                sumber, skala_lebar, skala_tinggi, 1);
        }
        if (skala) {
            int x = (skala_lebar - lebar) / 2;
            int y = (skala_tinggi - tinggi) / 2;
            if (x == 0 && y == 0 && skala_lebar == lebar &&
                skala_tinggi == tinggi) {
                potong = skala;
            } else {
                potong = hp_statis_obj_obj_int_int_int_int(
                    env, "android/graphics/Bitmap", "createBitmap",
                    "(Landroid/graphics/Bitmap;IIII)"
                    "Landroid/graphics/Bitmap;",
                    skala, x, y, lebar, tinggi);
            }
        }
    }
    if (potong && !pakai_efek) {
        hasil = potong;
    } else if (potong && pakai_efek) {
        jobject config = hp_field_statis_objek(
            env, "android/graphics/Bitmap$Config", "ARGB_8888",
            "Landroid/graphics/Bitmap$Config;");
        jobject kanvas = NULL, cat = NULL, saring = NULL;
        jobject matriks_java = NULL;
        jarray array = NULL;
        FnNewFloatArray buat_array =
            (FnNewFloatArray)hp_fn(env, 181);
        FnSetFloatArrayRegion atur =
            (FnSetFloatArrayRegion)hp_fn(env, 213);
        if (config)
            hasil = hp_statis_obj_int_int_obj(
                env, "android/graphics/Bitmap", "createBitmap",
                "(IILandroid/graphics/Bitmap$Config;)"
                "Landroid/graphics/Bitmap;",
                lebar, tinggi, config);
        if (hasil && buat_array && atur) {
            array = buat_array(env, 20);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, array);
                array = NULL;
            }
        }
        if (array) {
            atur(env, array, 0, 20, matriks);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, array);
                array = NULL;
            }
        }
        if (array)
            matriks_java = hp_baru_obj(
                env, "android/graphics/ColorMatrix", "([F)V", array);
        if (matriks_java)
            saring = hp_baru_obj(
                env, "android/graphics/ColorMatrixColorFilter",
                "(Landroid/graphics/ColorMatrix;)V", matriks_java);
        if (hasil)
            kanvas = hp_baru_obj(env, "android/graphics/Canvas",
                                 "(Landroid/graphics/Bitmap;)V",
                                 hasil);
        cat = buat_objek(env, "android/graphics/Paint", "()V");
        if (cat && saring) {
            jobject lama = hp_obj_obj(
                env, cat, "android/graphics/Paint", "setColorFilter",
                "(Landroid/graphics/ColorFilter;)"
                "Landroid/graphics/ColorFilter;", saring);
            jni_hapus_lokal(env, lama);
        }
        if (kanvas && cat && saring) {
            if (!hp_void_obj_float_float_obj(
                    env, kanvas, "android/graphics/Canvas",
                    "drawBitmap",
                    "(Landroid/graphics/Bitmap;FF"
                    "Landroid/graphics/Paint;)V",
                    potong, 0.0f, 0.0f, cat)) {
                jni_hapus_lokal(env, hasil);
                hasil = NULL;
            }
        } else {
            jni_hapus_lokal(env, hasil);
            hasil = NULL;
        }
        jni_hapus_lokal(env, config);
        jni_hapus_lokal(env, kanvas);
        jni_hapus_lokal(env, cat);
        jni_hapus_lokal(env, saring);
        jni_hapus_lokal(env, matriks_java);
        jni_hapus_lokal(env, array);
    }
    if (hasil) ok = hp_bitmap_simpan_jpeg(env, hasil, keluar);
    /* recycle hanya bitmap yang berbeda-beda. */
    if (hasil && hasil != potong) {
        hp_void0(env, hasil, "android/graphics/Bitmap", "recycle");
        jni_hapus_lokal(env, hasil);
    }
    if (potong && potong != skala) {
        hp_void0(env, potong, "android/graphics/Bitmap", "recycle");
        jni_hapus_lokal(env, potong);
    }
    if (skala && skala != sumber) {
        hp_void0(env, skala, "android/graphics/Bitmap", "recycle");
        jni_hapus_lokal(env, skala);
    }
    if (sumber) {
        hp_void0(env, sumber, "android/graphics/Bitmap", "recycle");
        jni_hapus_lokal(env, sumber);
    }
    if (!ok) hp_berkas_hapus(env, keluar);
    return nus_angka(ok ? 1 : 0);
}

/* ================= pembantu media ================= */

/* MediaMetadataRetriever untuk jalur, atau NULL.
 * Pemanggil wajib hp_retriever_lepas(). */
static jobject hp_retriever_buka(JNIEnv *env, const char *jalur) {
    jobject retriever = buat_objek(
        env, "android/media/MediaMetadataRetriever", "()V");
    if (!retriever) return NULL;
    if (!hp_void_teks(env, retriever,
                      "android/media/MediaMetadataRetriever",
                      "setDataSource", "(Ljava/lang/String;)V",
                      jalur)) {
        hp_void0(env, retriever,
                 "android/media/MediaMetadataRetriever", "release");
        jni_hapus_lokal(env, retriever);
        return NULL;
    }
    return retriever;
}
static void hp_retriever_lepas(JNIEnv *env, jobject retriever) {
    if (!retriever) return;
    hp_void0(env, retriever, "android/media/MediaMetadataRetriever",
             "release");
    jni_hapus_lokal(env, retriever);
}
/* extractMetadata(kunci) -> long (0 bila tidak ada). Kunci
 * resmi android-34: DURATION=9, MIMETYPE=12, VIDEO_WIDTH=18,
 * VIDEO_HEIGHT=19, BITRATE=20, VIDEO_ROTATION=24. */
static long long hp_metadata_long(JNIEnv *env, jobject retriever,
                                  int kunci) {
    jobject teks = hp_obj_int(
        env, retriever, "android/media/MediaMetadataRetriever",
        "extractMetadata", "(I)Ljava/lang/String;", kunci);
    char buf[64];
    if (!teks) return 0;
    buf[0] = '\0';
    baca_teks_java(env, teks, buf, sizeof(buf));
    jni_hapus_lokal(env, teks);
    return hp_teks_ke_long(buf);
}
static void hp_metadata_teks(JNIEnv *env, jobject retriever,
                             int kunci, char *buf, int ukuran) {
    jobject teks = hp_obj_int(
        env, retriever, "android/media/MediaMetadataRetriever",
        "extractMetadata", "(I)Ljava/lang/String;", kunci);
    if (buf && ukuran > 0) buf[0] = '\0';
    if (!teks) return;
    baca_teks_java(env, teks, buf, ukuran);
    jni_hapus_lokal(env, teks);
}

/* MediaExtractor untuk jalur, atau NULL. */
static jobject hp_extractor_buka(JNIEnv *env, const char *jalur) {
    jobject extractor = buat_objek(env, "android/media/MediaExtractor",
                                   "()V");
    if (!extractor) return NULL;
    if (!hp_void_teks(env, extractor, "android/media/MediaExtractor",
                      "setDataSource", "(Ljava/lang/String;)V",
                      jalur)) {
        hp_void0(env, extractor, "android/media/MediaExtractor",
                 "release");
        jni_hapus_lokal(env, extractor);
        return NULL;
    }
    return extractor;
}
static void hp_extractor_lepas(JNIEnv *env, jobject extractor) {
    if (!extractor) return;
    hp_void0(env, extractor, "android/media/MediaExtractor",
             "release");
    jni_hapus_lokal(env, extractor);
}

/* MediaFormat.getString(kunci) -> buf ("" bila tidak ada). */
static void hp_format_teks(JNIEnv *env, jobject format,
                           const char *kunci, char *buf,
                           int ukuran) {
    jobject teks;
    if (buf && ukuran > 0) buf[0] = '\0';
    if (!format) return;
    teks = hp_obj_teks(env, format, "android/media/MediaFormat",
                       "getString",
                       "(Ljava/lang/String;)Ljava/lang/String;",
                       kunci);
    if (!teks) return;
    baca_teks_java(env, teks, buf, ukuran);
    jni_hapus_lokal(env, teks);
}
/* MediaFormat.getInteger(kunci) dengan bawaan; containsKey
 * diperiksa dulu agar kunci yang tidak ada tidak melempar. */
static int hp_format_int(JNIEnv *env, jobject format,
                         const char *kunci, int bawaan) {
    int ada = 1, hasil = bawaan;
    jobject kunci_java;
    jmethodID id;
    FnCallIntMethod panggil;
    if (!format) return bawaan;
    if (hp_bool_teks(env, format, "android/media/MediaFormat",
                     "containsKey", "(Ljava/lang/String;)Z", kunci,
                     &ada) && !ada)
        return bawaan;
    id = metode_dari(env, "android/media/MediaFormat", "getInteger",
                     "(Ljava/lang/String;)I");
    kunci_java = jni_teks(env, kunci);
    panggil = (FnCallIntMethod)hp_fn(env, 49);
    if (!id || !kunci_java || !panggil) {
        jni_hapus_lokal(env, kunci_java);
        return bawaan;
    }
    hasil = panggil(env, format, id, kunci_java);
    jni_hapus_lokal(env, kunci_java);
    if (jni_ada_eksepsi(env)) return bawaan;
    return hasil;
}

static int hp_mime_jenis(const char *mime, const char *awalan) {
    int i;
    if (!mime || !awalan) return 0;
    for (i = 0; awalan[i]; i++)
        if (mime[i] != awalan[i]) return 0;
    return 1;
}

/* audio_info(jalur) -> status=ok;durasi_ms=;laju=;kanal=;
 * mime=;bitrate= (trek audio pertama). */
static NusValue hp_host_audio_info(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *jalur = hp_arg_teks(args, argc, 0);
    jobject extractor, retriever;
    int jumlah_trek = 0, i, laju = 0, kanal = 0, bitrate = 0;
    long long durasi = 0;
    char mime[96], bersih[96], buf[512];
    int ketemu = 0;
    if (!env || !jalur) return hp_status_gagal("env atau jalur audio kosong");
    extractor = hp_extractor_buka(env, jalur);
    if (!extractor)
        return hp_status_gagal("berkas audio tidak bisa dibuka");
    hp_int0(env, extractor, "android/media/MediaExtractor",
            "getTrackCount", &jumlah_trek);
    if (jumlah_trek > 64) jumlah_trek = 64;
    mime[0] = '\0';
    for (i = 0; i < jumlah_trek && !ketemu; i++) {
        jobject format = hp_obj_int(
            env, extractor, "android/media/MediaExtractor",
            "getTrackFormat", "(I)Landroid/media/MediaFormat;", i);
        if (!format) continue;
        hp_format_teks(env, format, "mime", mime, sizeof(mime));
        if (hp_mime_jenis(mime, "audio/")) {
            laju = hp_format_int(env, format, "sample-rate", 0);
            kanal = hp_format_int(env, format, "channel-count", 0);
            bitrate = hp_format_int(env, format, "bitrate", 0);
            ketemu = 1;
        }
        jni_hapus_lokal(env, format);
    }
    hp_extractor_lepas(env, extractor);
    if (!ketemu)
        return hp_status_gagal("tidak ada trek audio di berkas");
    retriever = hp_retriever_buka(env, jalur);
    if (retriever) {
        durasi = hp_metadata_long(env, retriever, 9);
        hp_retriever_lepas(env, retriever);
    }
    hp_bersih(bersih, sizeof(bersih), mime);
    snprintf(buf, sizeof(buf),
             "status=ok;durasi_ms=%lld;laju=%d;kanal=%d;mime=%s;"
             "bitrate=%d",
             durasi, laju, kanal, bersih, bitrate);
    return nus_teks(buf);
}

/* video_info(jalur) -> status=ok;lebar=;tinggi=;durasi_ms=;
 * rotasi=;mime=;bitrate= */
static NusValue hp_host_video_info(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *jalur = hp_arg_teks(args, argc, 0);
    jobject retriever;
    long long lebar, tinggi, durasi, rotasi, bitrate;
    char mime[96], bersih[96], buf[512];
    if (!env || !jalur) return hp_status_gagal("env atau jalur video kosong");
    retriever = hp_retriever_buka(env, jalur);
    if (!retriever)
        return hp_status_gagal("berkas video tidak bisa dibuka");
    lebar = hp_metadata_long(env, retriever, 18);
    tinggi = hp_metadata_long(env, retriever, 19);
    durasi = hp_metadata_long(env, retriever, 9);
    rotasi = hp_metadata_long(env, retriever, 24);
    bitrate = hp_metadata_long(env, retriever, 20);
    mime[0] = '\0';
    hp_metadata_teks(env, retriever, 12, mime, sizeof(mime));
    hp_retriever_lepas(env, retriever);
    if (lebar <= 0 || tinggi <= 0)
        return hp_status_gagal("tidak ada trek video di berkas");
    hp_bersih(bersih, sizeof(bersih), mime);
    snprintf(buf, sizeof(buf),
             "status=ok;lebar=%lld;tinggi=%lld;durasi_ms=%lld;"
             "rotasi=%lld;mime=%s;bitrate=%lld",
             lebar, tinggi, durasi, rotasi, bersih, bitrate);
    return nus_teks(buf);
}

/* video_ekspor_bingkai(masuk,keluar_jpg,waktu_ms) -> 1/0.
 * MediaMetadataRetriever.getFrameAtTime (OPTION_CLOSEST_SYNC)
 * lalu JPEG 92. Fondasi jujur untuk efek video kelak. */
static NusValue hp_host_video_ekspor_bingkai(NusValue *args,
                                             int argc) {
    JNIEnv *env = jni_env_utas();
    const char *masuk = hp_arg_teks(args, argc, 0);
    const char *keluar = hp_arg_teks(args, argc, 1);
    double waktu_ms = hp_arg_angka(args, argc, 2, 0);
    jobject retriever, bingkai;
    int ok = 0;
    if (!env || !masuk || !keluar) return nus_angka(0);
    if (!(waktu_ms >= 0)) waktu_ms = 0;
    retriever = hp_retriever_buka(env, masuk);
    if (!retriever) return nus_angka(0);
    bingkai = hp_obj_long_int(
        env, retriever, "android/media/MediaMetadataRetriever",
        "getFrameAtTime", "(JI)Landroid/graphics/Bitmap;",
        (long long)(waktu_ms * 1000.0), 2 /* OPTION_CLOSEST_SYNC */);
    hp_retriever_lepas(env, retriever);
    if (bingkai) {
        ok = hp_bitmap_simpan_jpeg(env, bingkai, keluar);
        hp_void0(env, bingkai, "android/graphics/Bitmap", "recycle");
        jni_hapus_lokal(env, bingkai);
    }
    if (!ok) hp_berkas_hapus(env, keluar);
    return nus_angka(ok ? 1 : 0);
}

/* ===== salin sampel extractor -> muxer (tanpa decode) =====
 * Wadah keluaran selalu MP4 (MediaMuxer MPEG_4=0); jalur
 * keluar sebaiknya .mp4 (video) / .m4a (audio). Sampel
 * disalin apa adanya: format trek tidak berubah, tidak ada
 * penurunan mutu, tetapi trek yang tidak didukung wadah MP4
 * akan gagal aman (0) dan berkas keluar dihapus. */

#define HP_TREK_MAKS 16
#define HP_PENYANGGA_AWAL (1024 * 1024)
#define HP_PENYANGGA_MAKS (32 * 1024 * 1024)

typedef struct {
    jobject muxer;
    jobject penyangga; /* ByteBuffer langsung */
    jobject info;      /* MediaCodec$BufferInfo */
    int kapasitas;
    int jumlah_trek;
    char mime[HP_TREK_MAKS][96];
    int lebar[HP_TREK_MAKS];
    int tinggi[HP_TREK_MAKS];
    int laju[HP_TREK_MAKS];
    int kanal[HP_TREK_MAKS];
    int mulai;
} HpMuxer;

static int hp_muxer_buka(JNIEnv *env, const char *keluar,
                         HpMuxer *mux) {
    memset(mux, 0, sizeof(*mux));
    hp_pastikan_folder_induk(env, keluar);
    hp_berkas_hapus(env, keluar); /* muxer menolak berkas lama */
    mux->muxer = hp_baru_teks_int(
        env, "android/media/MediaMuxer", "(Ljava/lang/String;I)V",
        keluar, 0 /* MUXER_OUTPUT_MPEG_4 */);
    if (!mux->muxer) return 0;
    mux->kapasitas = HP_PENYANGGA_AWAL;
    mux->penyangga = hp_statis_obj_int(
        env, "java/nio/ByteBuffer", "allocateDirect",
        "(I)Ljava/nio/ByteBuffer;", mux->kapasitas);
    mux->info = buat_objek(env, "android/media/MediaCodec$BufferInfo",
                           "()V");
    if (!mux->penyangga || !mux->info) return 0;
    return 1;
}

/* Tutup muxer; berkas keluar dihapus bila tidak berhasil. */
static void hp_muxer_tutup(JNIEnv *env, HpMuxer *mux,
                           const char *keluar, int berhasil) {
    if (mux->muxer) {
        if (mux->mulai)
            hp_void0(env, mux->muxer, "android/media/MediaMuxer",
                     "stop");
        hp_void0(env, mux->muxer, "android/media/MediaMuxer",
                 "release");
        jni_hapus_lokal(env, mux->muxer);
    }
    jni_hapus_lokal(env, mux->penyangga);
    jni_hapus_lokal(env, mux->info);
    memset(mux, 0, sizeof(*mux));
    if (!berhasil && keluar) hp_berkas_hapus(env, keluar);
}

/* Pilih trek extractor yang cocok dan daftarkan ke muxer.
 * hanya_audio/hanya_video membatasi jenis; bila keduanya 0
 * trek audio+video diambil (trek lain dilewati).
 * peta[indeks_sumber] = indeks muxer atau -1.
 * Mengembalikan jumlah trek terdaftar (0 = gagal). */
static int hp_muxer_daftar_trek(JNIEnv *env, HpMuxer *mux,
                                jobject extractor, int hanya_audio,
                                int hanya_video, int *peta,
                                int peta_ukuran) {
    int jumlah = 0, i, terdaftar = 0;
    hp_int0(env, extractor, "android/media/MediaExtractor",
            "getTrackCount", &jumlah);
    if (jumlah > peta_ukuran) jumlah = peta_ukuran;
    if (jumlah < 0) jumlah = 0;
    for (i = 0; i < peta_ukuran; i++) peta[i] = -1;
    for (i = 0; i < jumlah; i++) {
        jobject format = hp_obj_int(
            env, extractor, "android/media/MediaExtractor",
            "getTrackFormat", "(I)Landroid/media/MediaFormat;", i);
        char mime[96];
        int cocok;
        if (!format) continue;
        mime[0] = '\0';
        hp_format_teks(env, format, "mime", mime, sizeof(mime));
        cocok = (!hanya_video && hp_mime_jenis(mime, "audio/")) ||
                (!hanya_audio && hp_mime_jenis(mime, "video/"));
        if (cocok && mux->jumlah_trek < HP_TREK_MAKS) {
            int indeks_muxer = -1;
            if (hp_int_obj(env, mux->muxer,
                           "android/media/MediaMuxer", "addTrack",
                           "(Landroid/media/MediaFormat;)I", format,
                           &indeks_muxer) &&
                indeks_muxer >= 0) {
                int slot = mux->jumlah_trek++;
                int j;
                for (j = 0; mime[j] && j < 95; j++)
                    mux->mime[slot][j] = mime[j];
                mux->mime[slot][j] = '\0';
                mux->lebar[slot] =
                    hp_format_int(env, format, "width", 0);
                mux->tinggi[slot] =
                    hp_format_int(env, format, "height", 0);
                mux->laju[slot] =
                    hp_format_int(env, format, "sample-rate", 0);
                mux->kanal[slot] =
                    hp_format_int(env, format, "channel-count", 0);
                peta[i] = indeks_muxer;
                hp_void_int(env, extractor,
                            "android/media/MediaExtractor",
                            "selectTrack", "(I)V", i);
                terdaftar++;
            }
        }
        jni_hapus_lokal(env, format);
    }
    return terdaftar;
}

/* Petakan trek extractor kedua ke trek muxer yang sudah ada
 * (untuk video_gabung): mime sama dan, bila diketahui,
 * ukuran/laju/kanal sama. 0 bila ada trek cocok-jenis yang
 * tidak menemukan pasangan (format beda -> gagal aman).
 * Catatan jujur: data konfigurasi codec (csd) tidak
 * dibandingkan; dua berkas seformat dari sumber berbeda
 * bisa tetap ditolak pemutar. */
static int hp_muxer_peta_trek_kedua(JNIEnv *env, HpMuxer *mux,
                                    jobject extractor, int *peta,
                                    int peta_ukuran) {
    int jumlah = 0, i, terpetakan = 0;
    int terpakai[HP_TREK_MAKS];
    for (i = 0; i < HP_TREK_MAKS; i++) terpakai[i] = 0;
    for (i = 0; i < peta_ukuran; i++) peta[i] = -1;
    hp_int0(env, extractor, "android/media/MediaExtractor",
            "getTrackCount", &jumlah);
    if (jumlah > peta_ukuran) jumlah = peta_ukuran;
    if (jumlah < 0) jumlah = 0;
    for (i = 0; i < jumlah; i++) {
        jobject format = hp_obj_int(
            env, extractor, "android/media/MediaExtractor",
            "getTrackFormat", "(I)Landroid/media/MediaFormat;", i);
        char mime[96];
        int s;
        if (!format) continue;
        mime[0] = '\0';
        hp_format_teks(env, format, "mime", mime, sizeof(mime));
        if (!hp_mime_jenis(mime, "audio/") &&
            !hp_mime_jenis(mime, "video/")) {
            jni_hapus_lokal(env, format);
            continue;
        }
        for (s = 0; s < mux->jumlah_trek; s++) {
            int lebar, tinggi, laju, kanal;
            if (terpakai[s]) continue;
            if (strcmp(mux->mime[s], mime) != 0) continue;
            lebar = hp_format_int(env, format, "width", 0);
            tinggi = hp_format_int(env, format, "height", 0);
            laju = hp_format_int(env, format, "sample-rate", 0);
            kanal = hp_format_int(env, format, "channel-count", 0);
            if ((mux->lebar[s] && lebar &&
                 mux->lebar[s] != lebar) ||
                (mux->tinggi[s] && tinggi &&
                 mux->tinggi[s] != tinggi) ||
                (mux->laju[s] && laju && mux->laju[s] != laju) ||
                (mux->kanal[s] && kanal &&
                 mux->kanal[s] != kanal))
                continue;
            terpakai[s] = 1;
            peta[i] = s; /* indeks addTrack berurutan dari 0 */
            hp_void_int(env, extractor,
                        "android/media/MediaExtractor",
                        "selectTrack", "(I)V", i);
            terpetakan++;
            break;
        }
        jni_hapus_lokal(env, format);
    }
    /* Semua trek muxer harus punya pasangan di berkas kedua. */
    if (terpetakan != mux->jumlah_trek) return 0;
    return terpetakan;
}

/* Perbesar penyangga sampel bila perlu. */
static int hp_muxer_pastikan_kapasitas(JNIEnv *env, HpMuxer *mux,
                                       int ukuran) {
    jobject baru;
    int kapasitas_baru;
    if (ukuran <= mux->kapasitas) return 1;
    if (ukuran > HP_PENYANGGA_MAKS) return 0;
    kapasitas_baru = mux->kapasitas;
    while (kapasitas_baru < ukuran) kapasitas_baru *= 2;
    baru = hp_statis_obj_int(env, "java/nio/ByteBuffer",
                             "allocateDirect",
                             "(I)Ljava/nio/ByteBuffer;",
                             kapasitas_baru);
    if (!baru) return 0;
    jni_hapus_lokal(env, mux->penyangga);
    mux->penyangga = baru;
    mux->kapasitas = kapasitas_baru;
    return 1;
}

/* Salin sampel rentang [awal_us, akhir_us] (akhir_us<0 =
 * sampai habis) dari extractor ke muxer yang SUDAH mulai.
 * offset_us ditambahkan ke cap waktu hasil.
 * lompat_sebelum_awal: 1 untuk audio (sampel sebelum awal
 * dibuang); 0 untuk video (mulai dari keyframe hasil
 * seekTo PREVIOUS_SYNC, bisa sedikit sebelum awal agar
 * bisa di-decode — batas jujur pemotongan tanpa decode).
 * Mengembalikan jumlah sampel tersalin, -1 bila gagal;
 * *terakhir_us (bila ada) = cap waktu hasil terbesar. */
static long long hp_muxer_salin(JNIEnv *env, HpMuxer *mux,
                                jobject extractor, const int *peta,
                                int peta_ukuran, long long awal_us,
                                long long akhir_us,
                                long long offset_us,
                                int lompat_sebelum_awal,
                                long long *terakhir_us) {
    long long tersalin = 0, basis = -1, putaran;
    if (awal_us > 0)
        hp_void_long_int(env, extractor,
                         "android/media/MediaExtractor", "seekTo",
                         "(JI)V", awal_us,
                         0 /* SEEK_TO_PREVIOUS_SYNC */);
    for (putaran = 0; putaran < 4000000LL; putaran++) {
        int indeks = -1, ukuran = 0, bendera = 0, maju = 0;
        long long waktu = 0, pts;
        if (!hp_int0(env, extractor, "android/media/MediaExtractor",
                     "getSampleTrackIndex", &indeks))
            return -1;
        if (indeks < 0) break; /* habis */
        if (!hp_long0(env, extractor, "android/media/MediaExtractor",
                      "getSampleTime", &waktu))
            return -1;
        if (indeks >= peta_ukuran || peta[indeks] < 0 ||
            (akhir_us >= 0 && waktu > akhir_us) ||
            (lompat_sebelum_awal && waktu < awal_us)) {
            if (!hp_bool0(env, extractor,
                          "android/media/MediaExtractor", "advance",
                          &maju))
                return -1;
            if (!maju) break;
            continue;
        }
        if (basis < 0)
            basis = lompat_sebelum_awal ? awal_us : waktu;
        pts = waktu - basis + offset_us;
        if (pts < 0) pts = 0;
        {
            long long ukuran_ll = 0;
            hp_long0(env, extractor, "android/media/MediaExtractor",
                     "getSampleSize", &ukuran_ll);
            if (ukuran_ll > HP_PENYANGGA_MAKS) return -1;
            if (ukuran_ll > 0 &&
                !hp_muxer_pastikan_kapasitas(env, mux,
                                             (int)ukuran_ll))
                return -1;
        }
        if (!hp_int_obj_int(env, extractor,
                            "android/media/MediaExtractor",
                            "readSampleData",
                            "(Ljava/nio/ByteBuffer;I)I",
                            mux->penyangga, 0, &ukuran))
            return -1;
        if (ukuran < 0) {
            if (!hp_bool0(env, extractor,
                          "android/media/MediaExtractor", "advance",
                          &maju))
                return -1;
            if (!maju) break;
            continue;
        }
        hp_int0(env, extractor, "android/media/MediaExtractor",
                "getSampleFlags", &bendera);
        if (!hp_set_int_field(env, mux->info,
                              "android/media/MediaCodec$BufferInfo",
                              "offset", 0) ||
            !hp_set_int_field(env, mux->info,
                              "android/media/MediaCodec$BufferInfo",
                              "size", ukuran) ||
            !hp_set_long_field(env, mux->info,
                               "android/media/MediaCodec$BufferInfo",
                               "presentationTimeUs", pts) ||
            !hp_set_int_field(env, mux->info,
                              "android/media/MediaCodec$BufferInfo",
                              "flags", bendera))
            return -1;
        /* position(0)/limit(ukuran): tanda tangan Buffer. */
        {
            jobject hasil_pos = hp_obj_int(
                env, mux->penyangga, "java/nio/Buffer", "position",
                "(I)Ljava/nio/Buffer;", 0);
            jobject hasil_lim = hp_obj_int(
                env, mux->penyangga, "java/nio/Buffer", "limit",
                "(I)Ljava/nio/Buffer;", ukuran);
            jni_hapus_lokal(env, hasil_pos);
            jni_hapus_lokal(env, hasil_lim);
        }
        if (!hp_void_int_obj_obj(env, mux->muxer,
                                 "android/media/MediaMuxer",
                                 "writeSampleData",
                                 "(ILjava/nio/ByteBuffer;"
                                 "Landroid/media/"
                                 "MediaCodec$BufferInfo;)V",
                                 peta[indeks], mux->penyangga,
                                 mux->info))
            return -1;
        tersalin++;
        if (terakhir_us && pts > *terakhir_us) *terakhir_us = pts;
        if (!hp_bool0(env, extractor, "android/media/MediaExtractor",
                      "advance", &maju))
            return -1;
        if (!maju) break;
    }
    return tersalin;
}

/* Inti potong bersama audio/video. */
static int hp_potong(JNIEnv *env, const char *masuk,
                     const char *keluar, double awal_ms,
                     double akhir_ms, int hanya_audio,
                     int hanya_video) {
    jobject extractor;
    HpMuxer mux;
    int peta[64];
    long long tersalin;
    int ok = 0;
    if (!(awal_ms >= 0) || !(akhir_ms > awal_ms)) return 0;
    extractor = hp_extractor_buka(env, masuk);
    if (!extractor) return 0;
    if (!hp_muxer_buka(env, keluar, &mux)) {
        hp_muxer_tutup(env, &mux, keluar, 0);
        hp_extractor_lepas(env, extractor);
        return 0;
    }
    if (hp_muxer_daftar_trek(env, &mux, extractor, hanya_audio,
                             hanya_video, peta, 64) > 0) {
        /* Rotasi video dipertahankan sebagai petunjuk wadah. */
        if (!hanya_audio) {
            jobject retriever = hp_retriever_buka(env, masuk);
            if (retriever) {
                long long rotasi =
                    hp_metadata_long(env, retriever, 24);
                if (rotasi == 90 || rotasi == 180 || rotasi == 270)
                    hp_void_int(env, mux.muxer,
                                "android/media/MediaMuxer",
                                "setOrientationHint", "(I)V",
                                (int)rotasi);
                hp_retriever_lepas(env, retriever);
            }
        }
        if (hp_void0(env, mux.muxer, "android/media/MediaMuxer",
                     "start")) {
            mux.mulai = 1;
            tersalin = hp_muxer_salin(
                env, &mux, extractor, peta, 64,
                (long long)(awal_ms * 1000.0),
                (long long)(akhir_ms * 1000.0), 0, hanya_audio,
                NULL);
            ok = tersalin > 0;
        }
    }
    hp_muxer_tutup(env, &mux, keluar, ok);
    hp_extractor_lepas(env, extractor);
    return ok;
}

/* audio_potong(masuk,keluar,awal_ms,akhir_ms) -> 1/0.
 * Salin sampel tanpa decode ulang; wadah keluar MP4
 * (pakai akhiran .m4a). */
static NusValue hp_host_audio_potong(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *masuk = hp_arg_teks(args, argc, 0);
    const char *keluar = hp_arg_teks(args, argc, 1);
    if (!env || !masuk || !keluar || hp_sama_jalur(masuk, keluar))
        return nus_angka(0);
    return nus_angka(hp_potong(env, masuk, keluar,
                               hp_arg_angka(args, argc, 2, 0),
                               hp_arg_angka(args, argc, 3, 0),
                               1, 0) ? 1 : 0);
}

/* video_potong(masuk,keluar,awal_ms,akhir_ms) -> 1/0.
 * Trek video+audio disalin tanpa decode ulang; awal hasil
 * bisa sedikit sebelum awal_ms (keyframe terdekat). */
static NusValue hp_host_video_potong(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *masuk = hp_arg_teks(args, argc, 0);
    const char *keluar = hp_arg_teks(args, argc, 1);
    if (!env || !masuk || !keluar || hp_sama_jalur(masuk, keluar))
        return nus_angka(0);
    return nus_angka(hp_potong(env, masuk, keluar,
                               hp_arg_angka(args, argc, 2, 0),
                               hp_arg_angka(args, argc, 3, 0),
                               0, 0) ? 1 : 0);
}

/* video_gabung(keluar,masuk1,masuk2) -> 1/0. Dua berkas
 * seformat (mime + ukuran/laju/kanal sama) digabung dengan
 * offset waktu durasi berkas pertama; format beda -> 0. */
static NusValue hp_host_video_gabung(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *keluar = hp_arg_teks(args, argc, 0);
    const char *masuk1 = hp_arg_teks(args, argc, 1);
    const char *masuk2 = hp_arg_teks(args, argc, 2);
    jobject extractor1 = NULL, extractor2 = NULL, retriever;
    HpMuxer mux;
    int peta1[64], peta2[64];
    long long terakhir = 0, offset = 0, salin1 = 0, salin2 = 0;
    int ok = 0, mux_terbuka = 0;
    if (!env || !keluar || !masuk1 || !masuk2) return nus_angka(0);
    if (hp_sama_jalur(keluar, masuk1) ||
        hp_sama_jalur(keluar, masuk2))
        return nus_angka(0);
    extractor1 = hp_extractor_buka(env, masuk1);
    if (!extractor1) return nus_angka(0);
    if (!hp_muxer_buka(env, keluar, &mux)) {
        hp_muxer_tutup(env, &mux, keluar, 0);
        hp_extractor_lepas(env, extractor1);
        return nus_angka(0);
    }
    mux_terbuka = 1;
    if (hp_muxer_daftar_trek(env, &mux, extractor1, 0, 0, peta1,
                             64) > 0 &&
        hp_void0(env, mux.muxer, "android/media/MediaMuxer",
                 "start")) {
        mux.mulai = 1;
        salin1 = hp_muxer_salin(env, &mux, extractor1, peta1, 64,
                                0, -1, 0, 0, &terakhir);
        if (salin1 > 0) {
            offset = terakhir + 33000; /* cadangan ~1 bingkai */
            retriever = hp_retriever_buka(env, masuk1);
            if (retriever) {
                long long durasi =
                    hp_metadata_long(env, retriever, 9);
                if (durasi > 0) offset = durasi * 1000LL;
                hp_retriever_lepas(env, retriever);
            }
            extractor2 = hp_extractor_buka(env, masuk2);
            if (extractor2 &&
                hp_muxer_peta_trek_kedua(env, &mux, extractor2,
                                         peta2, 64) > 0) {
                salin2 = hp_muxer_salin(env, &mux, extractor2, peta2,
                                        64, 0, -1, offset, 0, NULL);
                ok = salin2 > 0;
            }
        }
    }
    if (mux_terbuka) hp_muxer_tutup(env, &mux, keluar, ok);
    hp_extractor_lepas(env, extractor1);
    hp_extractor_lepas(env, extractor2);
    return nus_angka(ok ? 1 : 0);
}

/* video_tulisan(masuk,keluar,teks) dan
 * video_efek(masuk,keluar,efek): BELUM TERSEDIA.
 * Menulis teks/efek ke bingkai video butuh decode
 * MediaCodec ke Surface + gambar OpenGL/Canvas + encode
 * ulang; jalur itu belum realistis aman dalam sesi ini dan
 * tidak dipalsukan. Fondasi yang sudah ada:
 * video_ekspor_bingkai(). Kembalian teks status jujur. */
static NusValue hp_host_video_tulisan(NusValue *args, int argc) {
    (void)args; (void)argc;
    return nus_teks("status=belum_tersedia;sebab=video tulisan "
                    "butuh decode encode dan OpenGL, belum "
                    "dibangun, pakai video_ekspor_bingkai untuk "
                    "bingkai diam");
}
static NusValue hp_host_video_efek(NusValue *args, int argc) {
    (void)args; (void)argc;
    return nus_teks("status=belum_tersedia;sebab=efek video "
                    "butuh decode encode dan OpenGL, belum "
                    "dibangun, efek foto tersedia di foto_olah");
}

/* ===== audio_volume: decode PCM16 -> skala -> encode AAC =====
 * Satu-satunya operasi media di sini yang decode/encode
 * ulang (volume tidak bisa diubah tanpa decode). Mesinnya
 * MediaCodec resmi Android; alur pompa sampel buatan kita.
 * Keluaran AAC dalam wadah MP4 (.m4a), bitrate 128 kbps.
 * persen 0..400 (100 = sama, tetap encode ulang).
 * Gagal di tahap mana pun -> 0 dan berkas keluar dihapus;
 * tidak pernah mengaku berhasil. */

void *memmove(void *tujuan, const void *sumber, nus_size_t n);

typedef struct {
    unsigned char *data;
    int isi;      /* byte sah mulai dari pos */
    int pos;
    int kapasitas;
} HpTampung;

static int hp_tampung_tambah(HpTampung *t, const unsigned char *data,
                             int ukuran) {
    if (ukuran <= 0) return 1;
    if (t->pos > 0) {
        memmove(t->data, t->data + t->pos, (nus_size_t)t->isi);
        t->pos = 0;
    }
    if (t->isi + ukuran > t->kapasitas) {
        int kapasitas_baru = t->kapasitas > 0 ? t->kapasitas : 65536;
        unsigned char *baru;
        while (kapasitas_baru < t->isi + ukuran) {
            kapasitas_baru *= 2;
            if (kapasitas_baru > 16 * 1024 * 1024) return 0;
        }
        baru = (unsigned char *)realloc(t->data,
                                        (nus_size_t)kapasitas_baru);
        if (!baru) return 0;
        t->data = baru;
        t->kapasitas = kapasitas_baru;
    }
    memcpy(t->data + t->isi, data, (nus_size_t)ukuran);
    t->isi += ukuran;
    return 1;
}

/* Berhenti + lepas MediaCodec dengan aman. */
static void hp_codec_lepas(JNIEnv *env, jobject codec, int jalan) {
    if (!codec) return;
    if (jalan) hp_void0(env, codec, "android/media/MediaCodec",
                        "stop");
    hp_void0(env, codec, "android/media/MediaCodec", "release");
    jni_hapus_lokal(env, codec);
}

static NusValue hp_host_audio_volume(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *masuk = hp_arg_teks(args, argc, 0);
    const char *keluar = hp_arg_teks(args, argc, 1);
    double persen = hp_arg_angka(args, argc, 2, 100);
    double faktor;
    jobject extractor = NULL, format_sumber = NULL;
    jobject decoder = NULL, encoder = NULL, format_encoder = NULL;
    jobject info_decoder = NULL, info_encoder = NULL;
    HpMuxer mux;
    HpTampung tampung;
    int mux_terbuka = 0, decoder_jalan = 0, encoder_jalan = 0;
    int trek_audio = -1, jumlah_trek = 0, i;
    int laju = 0, kanal = 0, trek_muxer = -1;
    char mime[96];
    int sumber_habis = 0, decoder_habis = 0, encoder_habis = 0;
    int eos_encoder_terkirim = 0, ok = 0, gagal = 0;
    long long pts_berikut_us = 0, tanpa_kemajuan = 0, putaran;
    memset(&mux, 0, sizeof(mux));
    memset(&tampung, 0, sizeof(tampung));
    if (!env || !masuk || !keluar || hp_sama_jalur(masuk, keluar))
        return nus_angka(0);
    if (!(persen >= 0) || persen > 400) return nus_angka(0);
    faktor = persen / 100.0;
    extractor = hp_extractor_buka(env, masuk);
    if (!extractor) return nus_angka(0);
    hp_int0(env, extractor, "android/media/MediaExtractor",
            "getTrackCount", &jumlah_trek);
    if (jumlah_trek > 64) jumlah_trek = 64;
    mime[0] = '\0';
    for (i = 0; i < jumlah_trek && trek_audio < 0; i++) {
        jobject format = hp_obj_int(
            env, extractor, "android/media/MediaExtractor",
            "getTrackFormat", "(I)Landroid/media/MediaFormat;", i);
        if (!format) continue;
        hp_format_teks(env, format, "mime", mime, sizeof(mime));
        if (hp_mime_jenis(mime, "audio/")) {
            trek_audio = i;
            format_sumber = format;
            laju = hp_format_int(env, format, "sample-rate", 0);
            kanal = hp_format_int(env, format, "channel-count", 0);
        } else {
            jni_hapus_lokal(env, format);
        }
    }
    if (trek_audio < 0 || laju <= 0 || kanal <= 0 || kanal > 8)
        goto selesai;
    hp_void_int(env, extractor, "android/media/MediaExtractor",
                "selectTrack", "(I)V", trek_audio);
    decoder = hp_statis_obj_teks(
        env, "android/media/MediaCodec", "createDecoderByType",
        "(Ljava/lang/String;)Landroid/media/MediaCodec;", mime);
    if (!decoder) goto selesai;
    if (!hp_void_obj_obj_obj_int(
            env, decoder, "android/media/MediaCodec", "configure",
            "(Landroid/media/MediaFormat;Landroid/view/Surface;"
            "Landroid/media/MediaCrypto;I)V",
            format_sumber, NULL, NULL, 0))
        goto selesai;
    if (!hp_void0(env, decoder, "android/media/MediaCodec", "start"))
        goto selesai;
    decoder_jalan = 1;
    /* Pastikan keluaran decoder PCM16; format lain ditolak
     * jujur daripada diskala salah. */
    {
        jobject format_keluar = jni_panggil_objek(
            env, decoder, "android/media/MediaCodec",
            "getOutputFormat", "()Landroid/media/MediaFormat;");
        if (format_keluar) {
            int encoding = hp_format_int(env, format_keluar,
                                         "pcm-encoding", 2);
            jni_hapus_lokal(env, format_keluar);
            if (encoding != 2 /* ENCODING_PCM_16BIT */) goto selesai;
        }
    }
    format_encoder = hp_statis_obj_teks_int_int(
        env, "android/media/MediaFormat", "createAudioFormat",
        "(Ljava/lang/String;II)Landroid/media/MediaFormat;",
        "audio/mp4a-latm", laju, kanal);
    if (!format_encoder) goto selesai;
    hp_void_teks_int(env, format_encoder, "android/media/MediaFormat",
                     "setInteger", "(Ljava/lang/String;I)V",
                     "bitrate", 128000);
    hp_void_teks_int(env, format_encoder, "android/media/MediaFormat",
                     "setInteger", "(Ljava/lang/String;I)V",
                     "aac-profile", 2 /* AACObjectLC */);
    encoder = hp_statis_obj_teks(
        env, "android/media/MediaCodec", "createEncoderByType",
        "(Ljava/lang/String;)Landroid/media/MediaCodec;",
        "audio/mp4a-latm");
    if (!encoder) goto selesai;
    if (!hp_void_obj_obj_obj_int(
            env, encoder, "android/media/MediaCodec", "configure",
            "(Landroid/media/MediaFormat;Landroid/view/Surface;"
            "Landroid/media/MediaCrypto;I)V",
            format_encoder, NULL, NULL,
            1 /* CONFIGURE_FLAG_ENCODE */))
        goto selesai;
    if (!hp_void0(env, encoder, "android/media/MediaCodec", "start"))
        goto selesai;
    encoder_jalan = 1;
    info_decoder = buat_objek(env, "android/media/MediaCodec$BufferInfo",
                              "()V");
    info_encoder = buat_objek(env, "android/media/MediaCodec$BufferInfo",
                              "()V");
    if (!info_decoder || !info_encoder) goto selesai;
    if (!hp_muxer_buka(env, keluar, &mux)) {
        hp_muxer_tutup(env, &mux, keluar, 0);
        goto selesai;
    }
    mux_terbuka = 1;

    for (putaran = 0; putaran < 8000000LL && !encoder_habis;
         putaran++) {
        int maju = 0;
        /* 1) Umpan decoder dari extractor. */
        if (!sumber_habis) {
            int indeks = -2;
            if (hp_int_long(env, decoder, "android/media/MediaCodec",
                            "dequeueInputBuffer", "(J)I", 10000,
                            &indeks) && indeks >= 0) {
                jobject penyangga = hp_obj_int(
                    env, decoder, "android/media/MediaCodec",
                    "getInputBuffer", "(I)Ljava/nio/ByteBuffer;",
                    indeks);
                int ukuran = -1;
                long long waktu = 0;
                if (penyangga) {
                    hp_int_obj_int(
                        env, extractor,
                        "android/media/MediaExtractor",
                        "readSampleData",
                        "(Ljava/nio/ByteBuffer;I)I", penyangga, 0,
                        &ukuran);
                    hp_long0(env, extractor,
                             "android/media/MediaExtractor",
                             "getSampleTime", &waktu);
                    jni_hapus_lokal(env, penyangga);
                }
                if (ukuran < 0) {
                    hp_void_int_int_int_long_int(
                        env, decoder, "android/media/MediaCodec",
                        "queueInputBuffer", "(IIIJI)V", indeks, 0, 0,
                        0, 4 /* BUFFER_FLAG_END_OF_STREAM */);
                    sumber_habis = 1;
                    maju = 1;
                } else {
                    int bendera = 0, pindah = 0;
                    hp_int0(env, extractor,
                            "android/media/MediaExtractor",
                            "getSampleFlags", &bendera);
                    hp_void_int_int_int_long_int(
                        env, decoder, "android/media/MediaCodec",
                        "queueInputBuffer", "(IIIJI)V", indeks, 0,
                        ukuran, waktu, bendera & 1);
                    hp_bool0(env, extractor,
                             "android/media/MediaExtractor",
                             "advance", &pindah);
                    if (!pindah) {
                        /* Sampel berikutnya tidak ada; EOS
                         * dikirim pada putaran berikutnya lewat
                         * readSampleData yang mengembalikan -1,
                         * atau langsung bila extractor habis. */
                    }
                    if (ukuran > 0) maju = 1;
                }
            }
        }
        /* 2) Ambil PCM decoder, skala, tampung. */
        if (!decoder_habis && tampung.isi < 1024 * 1024) {
            int indeks = -2;
            if (hp_int_obj_long(
                    env, decoder, "android/media/MediaCodec",
                    "dequeueOutputBuffer",
                    "(Landroid/media/MediaCodec$BufferInfo;J)I",
                    info_decoder, 10000, &indeks)) {
                if (indeks >= 0) {
                    int offset = 0, ukuran = 0, bendera = 0;
                    jobject penyangga;
                    hp_get_int_field(
                        env, info_decoder,
                        "android/media/MediaCodec$BufferInfo",
                        "offset", &offset);
                    hp_get_int_field(
                        env, info_decoder,
                        "android/media/MediaCodec$BufferInfo", "size",
                        &ukuran);
                    hp_get_int_field(
                        env, info_decoder,
                        "android/media/MediaCodec$BufferInfo",
                        "flags", &bendera);
                    penyangga = hp_obj_int(
                        env, decoder, "android/media/MediaCodec",
                        "getOutputBuffer", "(I)Ljava/nio/ByteBuffer;",
                        indeks);
                    if (penyangga && ukuran > 0) {
                        FnGetDirectBufferAddress alamat_fn =
                            (FnGetDirectBufferAddress)hp_fn(env, 230);
                        unsigned char *pcm = alamat_fn
                            ? (unsigned char *)alamat_fn(env, penyangga)
                            : NULL;
                        if (pcm && offset >= 0) {
                            int j, jumlah_sampel = ukuran / 2;
                            short *sampel =
                                (short *)(pcm + offset);
                            for (j = 0; j < jumlah_sampel; j++) {
                                double nilai = sampel[j] * faktor;
                                if (nilai > 32767.0) nilai = 32767.0;
                                if (nilai < -32768.0)
                                    nilai = -32768.0;
                                sampel[j] = (short)nilai;
                            }
                            if (!hp_tampung_tambah(
                                    &tampung, pcm + offset,
                                    jumlah_sampel * 2))
                                gagal = 1;
                        } else {
                            gagal = 1;
                        }
                    }
                    jni_hapus_lokal(env, penyangga);
                    hp_void_int_bool(
                        env, decoder, "android/media/MediaCodec",
                        "releaseOutputBuffer", "(IZ)V", indeks, 0);
                    if (bendera & 4) decoder_habis = 1;
                    if (ukuran > 0 || (bendera & 4)) maju = 1;
                }
                /* INFO_OUTPUT_FORMAT_CHANGED decoder (-2): PCM
                 * tetap diasumsikan 16-bit (dicek di awal);
                 * bukan kemajuan berulang. */
            }
        }
        /* 3) Umpan encoder dari tampungan / EOS. */
        if (!eos_encoder_terkirim &&
            (tampung.isi > 0 || decoder_habis)) {
            int indeks = -2;
            if (hp_int_long(env, encoder, "android/media/MediaCodec",
                            "dequeueInputBuffer", "(J)I", 10000,
                            &indeks) && indeks >= 0) {
                if (tampung.isi > 0) {
                    jobject penyangga = hp_obj_int(
                        env, encoder, "android/media/MediaCodec",
                        "getInputBuffer", "(I)Ljava/nio/ByteBuffer;",
                        indeks);
                    int kapasitas = 0, kirim;
                    if (penyangga) {
                        hp_int0(env, penyangga, "java/nio/Buffer",
                                "capacity", &kapasitas);
                    }
                    kirim = tampung.isi;
                    if (kapasitas > 0 && kirim > kapasitas)
                        kirim = kapasitas;
                    kirim &= ~1; /* genap: PCM16 utuh */
                    if (penyangga && kirim > 0) {
                        FnGetDirectBufferAddress alamat_fn =
                            (FnGetDirectBufferAddress)hp_fn(env, 230);
                        unsigned char *tujuan = alamat_fn
                            ? (unsigned char *)alamat_fn(env, penyangga)
                            : NULL;
                        if (tujuan) {
                            jobject hasil_pos, hasil_lim;
                            memcpy(tujuan,
                                   tampung.data + tampung.pos,
                                   (nus_size_t)kirim);
                            hasil_pos = hp_obj_int(
                                env, penyangga, "java/nio/Buffer",
                                "position", "(I)Ljava/nio/Buffer;", 0);
                            hasil_lim = hp_obj_int(
                                env, penyangga, "java/nio/Buffer",
                                "limit", "(I)Ljava/nio/Buffer;",
                                kirim);
                            jni_hapus_lokal(env, hasil_pos);
                            jni_hapus_lokal(env, hasil_lim);
                            hp_void_int_int_int_long_int(
                                env, encoder,
                                "android/media/MediaCodec",
                                "queueInputBuffer", "(IIIJI)V",
                                indeks, 0, kirim, pts_berikut_us, 0);
                            pts_berikut_us +=
                                (long long)kirim * 1000000LL /
                                (2LL * kanal * laju);
                            tampung.pos += kirim;
                            tampung.isi -= kirim;
                            if (tampung.isi == 0) tampung.pos = 0;
                        } else {
                            gagal = 1;
                        }
                    } else {
                        gagal = 1;
                    }
                    jni_hapus_lokal(env, penyangga);
                } else {
                    hp_void_int_int_int_long_int(
                        env, encoder, "android/media/MediaCodec",
                        "queueInputBuffer", "(IIIJI)V", indeks, 0, 0,
                        pts_berikut_us,
                        4 /* BUFFER_FLAG_END_OF_STREAM */);
                    eos_encoder_terkirim = 1;
                }
                maju = 1;
            }
        }
        /* 4) Ambil AAC encoder -> muxer. */
        {
            int indeks = -2;
            if (hp_int_obj_long(
                    env, encoder, "android/media/MediaCodec",
                    "dequeueOutputBuffer",
                    "(Landroid/media/MediaCodec$BufferInfo;J)I",
                    info_encoder, 10000, &indeks)) {
                if (indeks == -2) {
                    /* INFO_OUTPUT_FORMAT_CHANGED: daftarkan trek
                     * lalu mulai muxer (wajib sebelum sampel). */
                    jobject format = jni_panggil_objek(
                        env, encoder, "android/media/MediaCodec",
                        "getOutputFormat",
                        "()Landroid/media/MediaFormat;");
                    if (format && trek_muxer < 0) {
                        if (hp_int_obj(
                                env, mux.muxer,
                                "android/media/MediaMuxer", "addTrack",
                                "(Landroid/media/MediaFormat;)I",
                                format, &trek_muxer) &&
                            trek_muxer >= 0 &&
                            hp_void0(env, mux.muxer,
                                     "android/media/MediaMuxer",
                                     "start"))
                            mux.mulai = 1;
                        else
                            gagal = 1;
                    }
                    jni_hapus_lokal(env, format);
                    if (mux.mulai) maju = 1;
                } else if (indeks >= 0) {
                    int ukuran = 0, bendera = 0;
                    jobject penyangga;
                    hp_get_int_field(
                        env, info_encoder,
                        "android/media/MediaCodec$BufferInfo", "size",
                        &ukuran);
                    hp_get_int_field(
                        env, info_encoder,
                        "android/media/MediaCodec$BufferInfo",
                        "flags", &bendera);
                    penyangga = hp_obj_int(
                        env, encoder, "android/media/MediaCodec",
                        "getOutputBuffer", "(I)Ljava/nio/ByteBuffer;",
                        indeks);
                    if (ukuran > 0) {
                        if (!mux.mulai || trek_muxer < 0 ||
                            !penyangga ||
                            !hp_void_int_obj_obj(
                                env, mux.muxer,
                                "android/media/MediaMuxer",
                                "writeSampleData",
                                "(ILjava/nio/ByteBuffer;"
                                "Landroid/media/"
                                "MediaCodec$BufferInfo;)V",
                                trek_muxer, penyangga, info_encoder))
                            gagal = 1;
                    }
                    jni_hapus_lokal(env, penyangga);
                    hp_void_int_bool(
                        env, encoder, "android/media/MediaCodec",
                        "releaseOutputBuffer", "(IZ)V", indeks, 0);
                    if (bendera & 4) encoder_habis = 1;
                    if (ukuran > 0 || (bendera & 4)) maju = 1;
                }
            }
        }
        if (gagal) break;
        if (maju) {
            tanpa_kemajuan = 0;
        } else if (++tanpa_kemajuan > 3000) {
            /* ~30 detik tanpa kemajuan sama sekali: menyerah
             * aman daripada menggantung selamanya. */
            gagal = 1;
            break;
        }
    }
    ok = encoder_habis && !gagal && mux.mulai;
selesai:
    if (mux_terbuka) hp_muxer_tutup(env, &mux, keluar, ok);
    else if (!ok) hp_berkas_hapus(env, keluar);
    jni_hapus_lokal(env, info_decoder);
    jni_hapus_lokal(env, info_encoder);
    hp_codec_lepas(env, encoder, encoder_jalan);
    hp_codec_lepas(env, decoder, decoder_jalan);
    jni_hapus_lokal(env, format_encoder);
    jni_hapus_lokal(env, format_sumber);
    hp_extractor_lepas(env, extractor);
    free(tampung.data);
    return nus_angka(ok ? 1 : 0);
}

/* ================= internet =================
 * internet_ambil(url) -> teks badan respons ("" bila gagal)
 * internet_kirim(url,teks) -> teks badan respons POST
 *   text/plain; charset=utf-8 ("" bila gagal)
 * internet_unduh(url,jalur) -> 1/0, simpan badan ke berkas
 *   (hanya status HTTP 2xx; gagal -> berkas dihapus)
 * internet_unggah(url,jalur) -> teks badan respons POST
 *   isi berkas mentah application/octet-stream (BUKAN
 *   multipart/form-data)
 * Mesin java.net.URL/HttpURLConnection resmi Android.
 * Batas: teks hasil maks 4 MiB (halaman browser besar), timeout sambung 10 detik,
 * timeout baca 20 detik per bacaan, tunggu total 45 detik.
 * Badan dianggap teks UTF-8; byte NUL memotong hasil.
 * Pekerjaan jaringan di utas native sendiri (lihat catatan
 * utas di kepala berkas). */

#define HP_INTERNET_TEKS_MAKS (4 * 1024 * 1024)
#define HP_INTERNET_TUNGGU_MS 45000

typedef struct {
    int jenis; /* 0 ambil, 1 kirim, 2 unduh, 3 unggah */
    char url[2048];
    char *isi;        /* teks kirim (malloc) atau NULL */
    char jalur[1024]; /* unduh/unggah */
    char *hasil_teks; /* malloc, milik pemanggil sesudah selesai */
    int hasil_angka;
    volatile int selesai;
} HpInternetTugas;

/* Baca InputStream ke teks malloc (maks 1 MiB). NULL gagal. */
static char *hp_baca_aliran_teks(JNIEnv *env, jobject aliran) {
    jarray penyangga;
    FnNewByteArrayHp buat_array = (FnNewByteArrayHp)hp_fn(env, 176);
    FnGetByteArrayElementsHp ambil =
        (FnGetByteArrayElementsHp)hp_fn(env, 184);
    FnReleaseByteArrayElementsHp lepas =
        (FnReleaseByteArrayElementsHp)hp_fn(env, 192);
    char *hasil;
    int isi = 0, kapasitas = 8192;
    if (!aliran || !buat_array || !ambil || !lepas) return NULL;
    penyangga = buat_array(env, 8192);
    if (jni_ada_eksepsi(env) || !penyangga) {
        jni_hapus_lokal(env, penyangga);
        return NULL;
    }
    hasil = (char *)malloc((nus_size_t)kapasitas);
    if (!hasil) {
        jni_hapus_lokal(env, penyangga);
        return NULL;
    }
    {
        int kosong_berturut = 0;
        for (;;) {
        int n = -2;
        signed char *byte;
        if (!hp_int_obj(env, aliran, "java/io/InputStream", "read",
                        "([B)I", penyangga, &n) || n < 0)
            break;
        if (n == 0) {
            if (++kosong_berturut > 100) break;
            continue;
        }
        kosong_berturut = 0;
        if (n > 8192) n = 8192; /* read([B) tak melebihi array */
        if (isi + n > HP_INTERNET_TEKS_MAKS) break;
        if (isi + n + 1 > kapasitas) {
            char *baru;
            while (kapasitas < isi + n + 1) kapasitas *= 2;
            baru = (char *)realloc(hasil, (nus_size_t)kapasitas);
            if (!baru) break;
            hasil = baru;
        }
        byte = ambil(env, penyangga, NULL);
        if (jni_ada_eksepsi(env) || !byte) break;
        memcpy(hasil + isi, byte, (nus_size_t)n);
        lepas(env, penyangga, byte, 2 /* JNI_ABORT */);
        jni_ada_eksepsi(env);
        isi += n;
        }
    }
    jni_hapus_lokal(env, penyangga);
    hasil[isi] = '\0';
    return hasil;
}

/* Inti internet; berjalan di utas jaringan (env utas itu). */
static void hp_internet_kerja(JNIEnv *env, HpInternetTugas *tugas) {
    jobject url_obj, sambungan = NULL, aliran_masuk = NULL;
    jobject aliran_keluar = NULL, berkas_aliran = NULL;
    int kode = 0;
    tugas->hasil_teks = NULL;
    tugas->hasil_angka = 0;
    url_obj = hp_baru_teks(env, "java/net/URL",
                           "(Ljava/lang/String;)V", tugas->url);
    if (!url_obj) return;
    sambungan = jni_panggil_objek(env, url_obj, "java/net/URL",
                                  "openConnection",
                                  "()Ljava/net/URLConnection;");
    jni_hapus_lokal(env, url_obj);
    if (!sambungan) return;
    hp_void_int(env, sambungan, "java/net/URLConnection",
                "setConnectTimeout", "(I)V", 10000);
    hp_void_int(env, sambungan, "java/net/URLConnection",
                "setReadTimeout", "(I)V", 20000);
    hp_void_int(env, sambungan, "java/net/HttpURLConnection",
                "setInstanceFollowRedirects", "(Z)V", 1);
    if (tugas->jenis == 1 || tugas->jenis == 3) {
        hp_void_teks(env, sambungan, "java/net/HttpURLConnection",
                     "setRequestMethod", "(Ljava/lang/String;)V",
                     "POST");
        hp_void_int(env, sambungan, "java/net/URLConnection",
                    "setDoOutput", "(Z)V", 1);
        hp_void_teks_teks(
            env, sambungan, "java/net/URLConnection",
            "setRequestProperty",
            "(Ljava/lang/String;Ljava/lang/String;)V",
            "Content-Type",
            tugas->jenis == 1 ? "text/plain; charset=utf-8"
                              : "application/octet-stream");
        aliran_keluar = jni_panggil_objek(
            env, sambungan, "java/net/URLConnection",
            "getOutputStream", "()Ljava/io/OutputStream;");
        if (!aliran_keluar) goto bersih;
        if (tugas->jenis == 1) {
            jobject teks_java = jni_teks(
                env, tugas->isi ? tugas->isi : "");
            jobject byte = NULL;
            if (teks_java)
                byte = hp_obj_teks(env, teks_java, "java/lang/String",
                                   "getBytes",
                                   "(Ljava/lang/String;)[B", "UTF-8");
            if (byte)
                hp_void_obj(env, aliran_keluar, "java/io/OutputStream",
                            "write", "([B)V", byte);
            jni_hapus_lokal(env, teks_java);
            jni_hapus_lokal(env, byte);
        } else {
            /* unggah: salin berkas -> aliran keluar per blok */
            jarray penyangga;
            FnNewByteArrayHp buat_array =
                (FnNewByteArrayHp)hp_fn(env, 176);
            berkas_aliran = hp_baru_teks(
                env, "java/io/FileInputStream",
                "(Ljava/lang/String;)V", tugas->jalur);
            penyangga = buat_array ? buat_array(env, 8192) : NULL;
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, penyangga);
                penyangga = NULL;
            }
            if (!berkas_aliran || !penyangga) {
                jni_hapus_lokal(env, penyangga);
                goto bersih;
            }
            for (;;) {
                int n = -2;
                if (!hp_int_obj(env, berkas_aliran,
                                "java/io/InputStream", "read",
                                "([B)I", penyangga, &n) || n < 0)
                    break;
                if (n > 8192) n = 8192;
                if (n > 0 &&
                    !hp_void_obj_int_int(
                        env, aliran_keluar, "java/io/OutputStream",
                        "write", "([BII)V", penyangga, 0, n))
                    break;
            }
            jni_hapus_lokal(env, penyangga);
            hp_void0(env, berkas_aliran, "java/io/InputStream",
                     "close");
            jni_hapus_lokal(env, berkas_aliran);
            berkas_aliran = NULL;
        }
        hp_void0(env, aliran_keluar, "java/io/OutputStream", "flush");
        hp_void0(env, aliran_keluar, "java/io/OutputStream", "close");
        jni_hapus_lokal(env, aliran_keluar);
        aliran_keluar = NULL;
    }
    if (!hp_int0(env, sambungan, "java/net/HttpURLConnection",
                 "getResponseCode", &kode))
        goto bersih;
    if (tugas->jenis == 2) {
        /* unduh: hanya 2xx yang disimpan */
        jarray penyangga;
        FnNewByteArrayHp buat_array =
            (FnNewByteArrayHp)hp_fn(env, 176);
        int ok = 1;
        if (kode < 200 || kode >= 300) goto bersih;
        aliran_masuk = jni_panggil_objek(
            env, sambungan, "java/net/URLConnection",
            "getInputStream", "()Ljava/io/InputStream;");
        if (!aliran_masuk) goto bersih;
        hp_pastikan_folder_induk(env, tugas->jalur);
        berkas_aliran = hp_baru_teks(env, "java/io/FileOutputStream",
                                     "(Ljava/lang/String;)V",
                                     tugas->jalur);
        penyangga = buat_array ? buat_array(env, 8192) : NULL;
        if (jni_ada_eksepsi(env)) {
            jni_hapus_lokal(env, penyangga);
            penyangga = NULL;
        }
        if (!berkas_aliran || !penyangga) {
            jni_hapus_lokal(env, penyangga);
            goto bersih;
        }
        for (;;) {
            int n = -2;
            if (!hp_int_obj(env, aliran_masuk, "java/io/InputStream",
                            "read", "([B)I", penyangga, &n)) {
                ok = 0;
                break;
            }
            if (n < 0) break;
            if (n > 8192) n = 8192;
            if (n > 0 &&
                !hp_void_obj_int_int(env, berkas_aliran,
                                     "java/io/OutputStream", "write",
                                     "([BII)V", penyangga, 0, n)) {
                ok = 0;
                break;
            }
        }
        jni_hapus_lokal(env, penyangga);
        hp_void0(env, berkas_aliran, "java/io/OutputStream", "close");
        jni_hapus_lokal(env, berkas_aliran);
        berkas_aliran = NULL;
        tugas->hasil_angka = ok;
        if (!ok) hp_berkas_hapus(env, tugas->jalur);
        goto bersih;
    }
    /* ambil/kirim/unggah: badan respons sebagai teks; status
     * galat memakai aliran galat bila ada. */
    if (kode >= 400)
        aliran_masuk = jni_panggil_objek(
            env, sambungan, "java/net/HttpURLConnection",
            "getErrorStream", "()Ljava/io/InputStream;");
    if (!aliran_masuk)
        aliran_masuk = jni_panggil_objek(
            env, sambungan, "java/net/URLConnection",
            "getInputStream", "()Ljava/io/InputStream;");
    if (aliran_masuk)
        tugas->hasil_teks = hp_baca_aliran_teks(env, aliran_masuk);
bersih:
    if (aliran_masuk) {
        hp_void0(env, aliran_masuk, "java/io/InputStream", "close");
        jni_hapus_lokal(env, aliran_masuk);
    }
    if (aliran_keluar) {
        hp_void0(env, aliran_keluar, "java/io/OutputStream", "close");
        jni_hapus_lokal(env, aliran_keluar);
    }
    if (berkas_aliran) {
        hp_void0(env, berkas_aliran, "java/io/InputStream", "close");
        jni_hapus_lokal(env, berkas_aliran);
    }
    if (sambungan) {
        hp_void0(env, sambungan, "java/net/HttpURLConnection",
                 "disconnect");
        jni_hapus_lokal(env, sambungan);
    }
    jni_ada_eksepsi(env);
}

static void *hp_internet_utas(void *arg) {
    HpInternetTugas *tugas = (HpInternetTugas *)arg;
    typedef int (*FnAttach)(JavaVM *, JNIEnv **, void *);
    typedef int (*FnDetach)(JavaVM *);
    JNIEnv *env = NULL;
    if (app.java_vm) {
        FnAttach attach = (FnAttach)tabel_vm(app.java_vm)[4];
        if (attach && attach(app.java_vm, &env, NULL) != 0)
            env = NULL;
    }
    if (env) {
        hp_internet_kerja(env, tugas);
        if (app.java_vm) {
            FnDetach detach = (FnDetach)tabel_vm(app.java_vm)[5];
            if (detach) detach(app.java_vm);
        }
    }
    tugas->selesai = 1;
    return NULL;
}

/* Jalankan tugas internet di utas sendiri, tunggu terbatas.
 * Mengembalikan 1 bila selesai dalam batas; bila lewat
 * batas, tugas SENGAJA dibiarkan (utasnya masih menulis)
 * dan pemanggil menerima kegagalan aman. */
static int hp_internet_jalankan(HpInternetTugas *tugas) {
    pthread_t utas;
    struct timespec jeda;
    long long ditunggu = 0;
    if (!app.java_vm) return 0;
    if (pthread_create(&utas, NULL, hp_internet_utas, tugas) != 0) {
        /* Cadangan: jalan di utas pemanggil. Bila ini utas UI,
         * Android melempar NetworkOnMainThreadException yang
         * dibersihkan -> hasil kosong/0, bukan crash. */
        JNIEnv *env = jni_env_utas();
        if (!env) return 0;
        hp_internet_kerja(env, tugas);
        tugas->selesai = 1;
        return 1;
    }
    jeda.tv_sec = 0;
    jeda.tv_nsec = 10000000L; /* 10 ms */
    while (!tugas->selesai && ditunggu < HP_INTERNET_TUNGGU_MS) {
        nanosleep(&jeda, NULL);
        ditunggu += 10;
    }
    if (!tugas->selesai) {
        LOGE("internet: lewat batas tunggu %d ms",
             HP_INTERNET_TUNGGU_MS);
        return 0; /* tugas bocor disengaja, jangan disentuh */
    }
    pthread_join(utas, NULL);
    return 1;
}

static int hp_url_sah(const char *url) {
    if (!url) return 0;
    return strncmp(url, "http://", 7) == 0 ||
           strncmp(url, "https://", 8) == 0;
}

/* Siapkan tugas; NULL bila argumen tidak sah. */
static HpInternetTugas *hp_internet_tugas_baru(int jenis,
                                               const char *url,
                                               const char *isi,
                                               const char *jalur) {
    HpInternetTugas *tugas;
    int i;
    if (!hp_url_sah(url)) return NULL;
    if ((jenis == 2 || jenis == 3) && !jalur) return NULL;
    tugas = (HpInternetTugas *)malloc(sizeof(HpInternetTugas));
    if (!tugas) return NULL;
    memset(tugas, 0, sizeof(*tugas));
    tugas->jenis = jenis;
    for (i = 0; url[i] && i < (int)sizeof(tugas->url) - 1; i++)
        tugas->url[i] = url[i];
    tugas->url[i] = '\0';
    if (url[i]) { /* URL kepanjangan: tolak, jangan potong */
        free(tugas);
        return NULL;
    }
    if (jalur) {
        for (i = 0; jalur[i] && i < (int)sizeof(tugas->jalur) - 1;
             i++)
            tugas->jalur[i] = jalur[i];
        tugas->jalur[i] = '\0';
        if (jalur[i]) {
            free(tugas);
            return NULL;
        }
    }
    if (isi) {
        nus_size_t panjang = strlen(isi);
        tugas->isi = (char *)malloc(panjang + 1);
        if (!tugas->isi) {
            free(tugas);
            return NULL;
        }
        memcpy(tugas->isi, isi, panjang + 1);
    }
    return tugas;
}

static NusValue hp_internet_host_teks(int jenis, NusValue *args,
                                      int argc) {
    const char *url = hp_arg_teks(args, argc, 0);
    const char *kedua = hp_arg_teks(args, argc, 1);
    HpInternetTugas *tugas = hp_internet_tugas_baru(
        jenis, url, jenis == 1 ? (kedua ? kedua : "") : NULL,
        jenis == 3 ? kedua : NULL);
    NusValue hasil;
    if (!tugas) return nus_teks("");
    if (!hp_internet_jalankan(tugas)) return nus_teks("");
    hasil = nus_teks(tugas->hasil_teks ? tugas->hasil_teks : "");
    free(tugas->hasil_teks);
    free(tugas->isi);
    free(tugas);
    return hasil;
}

static NusValue hp_host_internet_ambil(NusValue *args, int argc) {
    return hp_internet_host_teks(0, args, argc);
}
static NusValue hp_host_internet_kirim(NusValue *args, int argc) {
    return hp_internet_host_teks(1, args, argc);
}
static NusValue hp_host_internet_unggah(NusValue *args, int argc) {
    return hp_internet_host_teks(3, args, argc);
}
static NusValue hp_host_internet_unduh(NusValue *args, int argc) {
    const char *url = hp_arg_teks(args, argc, 0);
    const char *jalur = hp_arg_teks(args, argc, 1);
    HpInternetTugas *tugas =
        hp_internet_tugas_baru(2, url, NULL, jalur);
    int hasil;
    if (!tugas) return nus_angka(0);
    if (!hp_internet_jalankan(tugas)) return nus_angka(0);
    hasil = tugas->hasil_angka;
    free(tugas->hasil_teks);
    free(tugas->isi);
    free(tugas);
    return nus_angka(hasil ? 1 : 0);
}

/* ================= basis data SQLite =================
 * basis_data_jalankan(jalur,sql) -> 1/0 (execSQL: CREATE/
 * INSERT/UPDATE/DELETE; satu pernyataan per panggilan)
 * basis_data_tanya(jalur,sql) -> teks: baris dipisah '\n',
 * kolom dipisah '\t', NULL menjadi teks kosong; tab/baris
 * baru di dalam nilai diganti spasi. Maks 10000 baris dan
 * 1 MiB hasil. Mesin SQLite resmi Android
 * (SQLiteDatabase.openOrCreateDatabase). SQL dibangun
 * pemanggil: host ini tidak menyaring SQL, jadi jangan
 * menyusun SQL dari masukan tak tepercaya tanpa escape. */

static jobject hp_basis_buka(JNIEnv *env, const char *jalur) {
    jobject basis;
    hp_pastikan_folder_induk(env, jalur);
    basis = hp_statis_obj_teks_obj(
        env, "android/database/sqlite/SQLiteDatabase",
        "openOrCreateDatabase",
        "(Ljava/lang/String;Landroid/database/sqlite/"
        "SQLiteDatabase$CursorFactory;)"
        "Landroid/database/sqlite/SQLiteDatabase;",
        jalur, NULL);
    return basis;
}
static void hp_basis_tutup(JNIEnv *env, jobject basis) {
    if (!basis) return;
    hp_void0(env, basis, "android/database/sqlite/SQLiteDatabase",
             "close");
    jni_hapus_lokal(env, basis);
}

static NusValue hp_host_basis_data_jalankan(NusValue *args,
                                            int argc) {
    JNIEnv *env = jni_env_utas();
    const char *jalur = hp_arg_teks(args, argc, 0);
    const char *sql = hp_arg_teks(args, argc, 1);
    jobject basis;
    int ok;
    if (!env || !jalur || !sql) return nus_angka(0);
    basis = hp_basis_buka(env, jalur);
    if (!basis) return nus_angka(0);
    ok = hp_void_teks(env, basis,
                      "android/database/sqlite/SQLiteDatabase",
                      "execSQL", "(Ljava/lang/String;)V", sql);
    hp_basis_tutup(env, basis);
    return nus_angka(ok ? 1 : 0);
}

static NusValue hp_host_basis_data_tanya(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *jalur = hp_arg_teks(args, argc, 0);
    const char *sql = hp_arg_teks(args, argc, 1);
    jobject basis, kursor = NULL;
    char *hasil;
    int isi = 0, kapasitas = 8192, baris = 0, kolom_jumlah = 0;
    if (!env || !jalur || !sql) return nus_teks("");
    basis = hp_basis_buka(env, jalur);
    if (!basis) return nus_teks("");
    kursor = hp_obj_teks_obj(
        env, basis, "android/database/sqlite/SQLiteDatabase",
        "rawQuery",
        "(Ljava/lang/String;[Ljava/lang/String;)"
        "Landroid/database/Cursor;",
        sql, NULL);
    if (!kursor) {
        hp_basis_tutup(env, basis);
        return nus_teks("");
    }
    hasil = (char *)malloc((nus_size_t)kapasitas);
    if (!hasil) {
        hp_void0(env, kursor, "android/database/Cursor", "close");
        jni_hapus_lokal(env, kursor);
        hp_basis_tutup(env, basis);
        return nus_teks("");
    }
    hasil[0] = '\0';
    hp_int0(env, kursor, "android/database/Cursor",
            "getColumnCount", &kolom_jumlah);
    if (kolom_jumlah < 0) kolom_jumlah = 0;
    if (kolom_jumlah > 256) kolom_jumlah = 256;
    for (;;) {
        int maju = 0, kolom;
        if (baris >= 10000) break;
        if (!hp_bool0(env, kursor, "android/database/Cursor",
                      "moveToNext", &maju) || !maju)
            break;
        for (kolom = 0; kolom < kolom_jumlah; kolom++) {
            int kosong = 0;
            char nilai[1024];
            int panjang, perlu, i;
            nilai[0] = '\0';
            hp_bool_int(env, kursor, "android/database/Cursor",
                        "isNull", "(I)Z", kolom, &kosong);
            if (!kosong) {
                jobject teks = hp_obj_int(
                    env, kursor, "android/database/Cursor",
                    "getString", "(I)Ljava/lang/String;", kolom);
                if (teks) {
                    baca_teks_java(env, teks, nilai, sizeof(nilai));
                    jni_hapus_lokal(env, teks);
                }
            }
            for (i = 0; nilai[i]; i++)
                if (nilai[i] == '\t' || nilai[i] == '\n' ||
                    nilai[i] == '\r')
                    nilai[i] = ' ';
            panjang = (int)strlen(nilai);
            perlu = isi + panjang + 2;
            if (perlu > 1024 * 1024) break;
            if (perlu > kapasitas) {
                char *baru;
                while (kapasitas < perlu) kapasitas *= 2;
                baru = (char *)realloc(hasil,
                                       (nus_size_t)kapasitas);
                if (!baru) break;
                hasil = baru;
            }
            if (kolom > 0) hasil[isi++] = '\t';
            memcpy(hasil + isi, nilai, (nus_size_t)panjang);
            isi += panjang;
            hasil[isi] = '\0';
        }
        if (isi + 2 <= 1024 * 1024 && isi + 2 < kapasitas) {
            hasil[isi++] = '\n';
            hasil[isi] = '\0';
        }
        baris++;
        if (isi + 2 > 1024 * 1024) break;
    }
    hp_void0(env, kursor, "android/database/Cursor", "close");
    jni_hapus_lokal(env, kursor);
    hp_basis_tutup(env, basis);
    {
        NusValue nilai = nus_teks(hasil);
        free(hasil);
        return nilai;
    }
}


/* pilih_berkas(jenis, tujuan) -> status teks. Membuka
 * pemilih berkas sistem (ACTION_OPEN_DOCUMENT) untuk
 * foto/audio/video pilihan bos; berkas terpilih disalin ke
 * `tujuan` di hasil aktivitas lalu hasil_pilih(jenis,
 * status) dipanggil di Nusantara. */
static NusValue hp_host_pilih_berkas(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *jenis = hp_arg_teks(args, argc, 0);
    const char *tujuan = hp_arg_teks(args, argc, 1);
    const char *mime = "*/*";
    jobject intent;
    int ok;
    if (!env || !app.aktivitas_java)
        return hp_status_gagal("aktivitas tidak ada");
    if (!jenis || !tujuan)
        return hp_status_gagal("jenis atau tujuan kosong");
    if (strcmp(jenis, "foto") == 0) mime = "image/*";
    else if (strcmp(jenis, "audio") == 0) mime = "audio/*";
    else if (strcmp(jenis, "video") == 0) mime = "video/*";
    snprintf(hp_pilih_jenis, sizeof(hp_pilih_jenis), "%s", jenis);
    snprintf(hp_pilih_tujuan, sizeof(hp_pilih_tujuan),
             "%s", tujuan);
    intent = hp_baru_teks(env, "android/content/Intent",
                          "(Ljava/lang/String;)V",
                          "android.intent.action.OPEN_DOCUMENT");
    if (!intent) return hp_status_gagal("intent pilih gagal");
    {
        jobject r = hp_obj_teks(
            env, intent, "android/content/Intent", "addCategory",
            "(Ljava/lang/String;)Landroid/content/Intent;",
            "android.intent.category.OPENABLE");
        jni_hapus_lokal(env, r);
        r = hp_obj_teks(
            env, intent, "android/content/Intent", "setType",
            "(Ljava/lang/String;)Landroid/content/Intent;", mime);
        jni_hapus_lokal(env, r);
    }
    ok = hp_void_obj_int(env, app.aktivitas_java,
                         "android/app/Activity",
                         "startActivityForResult",
                         "(Landroid/content/Intent;I)V",
                         intent, HP_KODE_PILIH);
    jni_hapus_lokal(env, intent);
    if (!ok) return hp_status_gagal("pemilih berkas tidak bisa dibuka");
    return nus_teks("status=ok;sebab=pemilih berkas terbuka");
}

/* Panggil fungsi Nusantara hasil_*(teks...) bila ada, lalu
 * gambar ulang + umumkan status agar TalkBack mendengarnya. */
static void hp_panggil_hasil(JNIEnv *env, const char *fungsi,
                             const char *a, const char *b) {
    char status[640];
    if (app.vm_siap && app.vm && app.utama_sudah &&
        nus_vm_ada_fungsi(app.vm, fungsi)) {
        NusValue args[2];
        int jumlah = b ? 2 : 1;
        args[0] = nus_teks(a ? a : "");
        if (b) args[1] = nus_teks(b);
        kunci();
        if (!nus_vm_panggil(app.vm, fungsi, args, jumlah, NULL))
            LOGE("%s() gagal: %s", fungsi, nus_vm_galat(app.vm));
        gambar_ulang();
        snprintf(status, sizeof(status), "%s", app.status_akses);
        lepas_kunci();
        nus_nilai_lepas(args[0]);
        if (b) nus_nilai_lepas(args[1]);
        if (status[0]) umumkan(env, status);
    }
}

/* Salin aliran Uri terpilih ke berkas tujuan. 1/0. */
static int hp_salin_uri_ke_berkas(JNIEnv *env, jobject uri,
                                  const char *tujuan) {
    jobject resolver, aliran, keluar;
    int ok = 0;
    resolver = jni_panggil_objek(
        env, app.aktivitas_java, "android/content/Context",
        "getContentResolver",
        "()Landroid/content/ContentResolver;");
    if (!resolver) return 0;
    aliran = hp_obj_obj(env, resolver,
                        "android/content/ContentResolver",
                        "openInputStream",
                        "(Landroid/net/Uri;)Ljava/io/InputStream;",
                        uri);
    jni_hapus_lokal(env, resolver);
    if (!aliran) return 0;
    keluar = hp_baru_teks(env, "java/io/FileOutputStream",
                          "(Ljava/lang/String;)V", tujuan);
    if (keluar) {
        /* InputStream.transferTo(OutputStream) Android 10+ */
        jmethodID id = metode_dari(env, "java/io/InputStream",
                                   "transferTo",
                                   "(Ljava/io/OutputStream;)J");
        FnCallLongMethod panggil =
            (FnCallLongMethod)hp_fn(env, 52);
        if (id && panggil) {
            long long n = panggil(env, aliran, id, keluar);
            ok = !jni_ada_eksepsi(env) && n > 0;
        }
        hp_void0(env, keluar, "java/io/OutputStream", "close");
        jni_hapus_lokal(env, keluar);
    }
    hp_void0(env, aliran, "java/io/InputStream", "close");
    jni_hapus_lokal(env, aliran);
    return ok;
}

/* Hasil onActivityResult untuk kamera + pilih berkas. */
static void hp_hasil_aktivitas(JNIEnv *env, int kode,
                               int hasil_kode, jobject data) {
    if (kode == HP_KODE_KAMERA) {
        char pesan[700];
        if (hasil_kode == -1 /* RESULT_OK */) {
            /* Bersihkan is_pending agar foto tampil di galeri. */
            if (hp_kamera_uri && sdk_versi(env) >= 29) {
                jobject resolver = jni_panggil_objek(
                    env, app.aktivitas_java,
                    "android/content/Context",
                    "getContentResolver",
                    "()Landroid/content/ContentResolver;");
                jobject nilai = hp_baru0(
                    env, "android/content/ContentValues");
                if (resolver && nilai) {
                    jclass kelas_int = jni_kelas(
                        env, "java/lang/Integer");
                    jobject nol = NULL;
                    if (kelas_int) {
                        jmethodID ctor = jni_metode(
                            env, kelas_int, "<init>", "(I)V");
                        FnNewObject buat =
                            (FnNewObject)hp_fn(env, 28);
                        if (ctor && buat)
                            nol = buat(env, kelas_int, ctor, 0);
                        jni_hapus_lokal(env, kelas_int);
                        jni_ada_eksepsi(env);
                    }
                    if (nol) {
                        jmethodID id_put = metode_dari(
                            env, "android/content/ContentValues",
                            "put",
                            "(Ljava/lang/String;"
                            "Ljava/lang/Integer;)V");
                        FnCallVoidMethod panggil_put =
                            (FnCallVoidMethod)hp_fn(env, 61);
                        jobject kunci = jni_teks(env, "is_pending");
                        if (id_put && panggil_put && kunci)
                            panggil_put(env, nilai, id_put,
                                        kunci, nol);
                        jni_hapus_lokal(env, kunci);
                        jni_ada_eksepsi(env);
                        jni_hapus_lokal(env, nol);
                    }
                    {
                        jmethodID id = metode_dari(
                            env,
                            "android/content/ContentResolver",
                            "update",
                            "(Landroid/net/Uri;"
                            "Landroid/content/ContentValues;"
                            "Ljava/lang/String;"
                            "[Ljava/lang/String;)I");
                        FnCallIntMethod panggil =
                            (FnCallIntMethod)tabel_jni(env)[49];
                        if (id && panggil) {
                            panggil(env, resolver, id,
                                    hp_kamera_uri, nilai,
                                    NULL, NULL);
                            jni_ada_eksepsi(env);
                        }
                    }
                }
                jni_hapus_lokal(env, nilai);
                jni_hapus_lokal(env, resolver);
            }
            snprintf(pesan, sizeof(pesan),
                     "berhasil, foto tersimpan di Pictures/Pla "
                     "nama %s", hp_kamera_nama);
        } else {
            /* Batal: hapus baris MediaStore yang masih kosong. */
            if (hp_kamera_uri) {
                jobject resolver = jni_panggil_objek(
                    env, app.aktivitas_java,
                    "android/content/Context",
                    "getContentResolver",
                    "()Landroid/content/ContentResolver;");
                if (resolver) {
                    jmethodID id = metode_dari(
                        env, "android/content/ContentResolver",
                        "delete",
                        "(Landroid/net/Uri;Ljava/lang/String;"
                        "[Ljava/lang/String;)I");
                    FnCallIntMethod panggil =
                        (FnCallIntMethod)tabel_jni(env)[49];
                    if (id && panggil) {
                        panggil(env, resolver, id, hp_kamera_uri,
                                NULL, NULL);
                        jni_ada_eksepsi(env);
                    }
                    jni_hapus_lokal(env, resolver);
                }
            }
            snprintf(pesan, sizeof(pesan), "dibatalkan");
        }
        jni_hapus_global(env, &hp_kamera_uri);
        hp_panggil_hasil(env, "hasil_kamera", pesan, NULL);
        return;
    }
    if (kode == HP_KODE_PILIH) {
        jobject uri = NULL;
        int ok = 0;
        if (hasil_kode == -1 && data)
            uri = jni_panggil_objek(
                env, data, "android/content/Intent", "getData",
                "()Landroid/net/Uri;");
        if (uri) {
            ok = hp_salin_uri_ke_berkas(env, uri,
                                        hp_pilih_tujuan);
            jni_hapus_lokal(env, uri);
        }
        hp_panggil_hasil(env, "hasil_pilih", hp_pilih_jenis,
                         hasil_kode != -1 ? "dibatalkan"
                         : ok ? "berhasil" : "gagal disalin");
    }
}

/* Hasil dialog izin: lanjutkan kamera yang menunggu dan
 * beri tahu Nusantara lewat hasil_izin(nama, diberikan). */
static void hp_hasil_izin(JNIEnv *env, int kode) {
    if (kode == HP_KODE_IZIN_KAMERA) {
        hp_kamera_menunggu_izin = 0;
        if (hp_kam_dalam_menunggu_izin) {
            /* Kamera di dalam aplikasi (v4): izin baru
             * diberikan, pratinjau kita langsung menyala. */
            hp_kam_dalam_menunggu_izin = 0;
            if (izin_diberikan(env,
                               "android.permission.CAMERA")) {
                NusValue args[4];
                NusValue hasil;
                args[0] = nus_angka(hp_kam_x);
                args[1] = nus_angka(hp_kam_y);
                args[2] = nus_angka(hp_kam_lebar);
                args[3] = nus_angka(hp_kam_tinggi);
                hasil = hp_host_kamera_buka(args, 4);
                nus_nilai_lepas(hasil);
            } else {
                hp_panggil_hasil(env, "hasil_kamera",
                                 "gagal, izin kamera ditolak",
                                 NULL);
            }
            return;
        }
        if (izin_diberikan(env, "android.permission.CAMERA")) {
            NusValue args[1];
            NusValue hasil;
            args[0] = nus_teks(hp_kamera_jalur);
            hasil = hp_host_kamera_foto(args, 1);
            nus_nilai_lepas(args[0]);
            nus_nilai_lepas(hasil);
        } else {
            hp_panggil_hasil(env, "hasil_kamera",
                             "gagal, izin kamera ditolak", NULL);
        }
        return;
    }
    if (kode == HP_KODE_IZIN && hp_izin_terakhir[0]) {
        char nama[32];
        int diberikan = 1;
        snprintf(nama, sizeof(nama), "%s", hp_izin_terakhir);
        if (strcmp(nama, "lokasi") == 0)
            diberikan =
                izin_diberikan(
                    env, "android.permission.ACCESS_FINE_LOCATION") ||
                izin_diberikan(
                    env, "android.permission.ACCESS_COARSE_LOCATION");
        else if (strcmp(nama, "bluetooth") == 0 &&
                 sdk_versi(env) >= 31)
            diberikan = izin_diberikan(
                env, "android.permission.BLUETOOTH_CONNECT");
        else if (strcmp(nama, "notifikasi") == 0 &&
                 sdk_versi(env) >= 33)
            diberikan = izin_diberikan(
                env, "android.permission.POST_NOTIFICATIONS");
        else if (strcmp(nama, "kamera") == 0)
            diberikan = izin_diberikan(
                env, "android.permission.CAMERA");
        if (app.vm_siap && app.vm && app.utama_sudah &&
            nus_vm_ada_fungsi(app.vm, "hasil_izin")) {
            NusValue args[2];
            char status[640];
            args[0] = nus_teks(nama);
            args[1] = nus_angka(diberikan ? 1 : 0);
            kunci();
            if (!nus_vm_panggil(app.vm, "hasil_izin", args, 2,
                                NULL))
                LOGE("hasil_izin() gagal: %s",
                     nus_vm_galat(app.vm));
            gambar_ulang();
            snprintf(status, sizeof(status), "%s",
                     app.status_akses);
            lepas_kunci();
            nus_nilai_lepas(args[0]);
            if (status[0]) umumkan(env, status);
        }
    }
}

/* ================= pengiriman host v3 =================
 * Dipanggil host_nusantara() sebelum kembalian bawaan.
 * Mengembalikan 1 bila nama dikenal (hasil di *keluar). */
static int hp_host_coba(const char *nama, NusValue *args, int argc,
                        NusValue *keluar) {
    if (!nama || !keluar) return 0;
    if (strcmp(nama, "folder_aplikasi") == 0)
        *keluar = hp_host_folder_aplikasi(args, argc);
    else if (strcmp(nama, "folder_luar") == 0)
        *keluar = hp_host_folder_luar(args, argc);
    else if (strcmp(nama, "minta_izin") == 0)
        *keluar = hp_host_minta_izin(args, argc);
    else if (strcmp(nama, "kamera_foto") == 0)
        *keluar = hp_host_kamera_foto(args, argc);
    else if (strcmp(nama, "kamera_buka") == 0)
        *keluar = hp_host_kamera_buka(args, argc);
    else if (strcmp(nama, "kamera_jepret") == 0)
        *keluar = hp_host_kamera_jepret(args, argc);
    else if (strcmp(nama, "kamera_tutup") == 0)
        *keluar = hp_host_kamera_tutup(args, argc);
    else if (strcmp(nama, "pilih_berkas") == 0)
        *keluar = hp_host_pilih_berkas(args, argc);
    else if (strcmp(nama, "sensor_baca") == 0)
        *keluar = hp_host_sensor_baca(args, argc);
    else if (strcmp(nama, "lokasi_terakhir") == 0)
        *keluar = hp_host_lokasi_terakhir(args, argc);
    else if (strcmp(nama, "bluetooth_status") == 0)
        *keluar = hp_host_bluetooth_status(args, argc);
    else if (strcmp(nama, "bluetooth_daftar") == 0)
        *keluar = hp_host_bluetooth_daftar(args, argc);
    else if (strcmp(nama, "bluetooth_kirim") == 0)
        *keluar = hp_host_bluetooth_kirim(args, argc);
    else if (strcmp(nama, "kerja_latar") == 0)
        *keluar = hp_host_kerja_latar(args, argc);
    else if (strcmp(nama, "kerja_latar_selesai") == 0)
        *keluar = hp_host_kerja_latar_selesai(args, argc);
    else if (strcmp(nama, "foto_info") == 0)
        *keluar = hp_host_foto_info(args, argc);
    else if (strcmp(nama, "foto_olah") == 0)
        *keluar = hp_host_foto_olah(args, argc);
    else if (strcmp(nama, "audio_info") == 0)
        *keluar = hp_host_audio_info(args, argc);
    else if (strcmp(nama, "audio_potong") == 0)
        *keluar = hp_host_audio_potong(args, argc);
    else if (strcmp(nama, "audio_volume") == 0)
        *keluar = hp_host_audio_volume(args, argc);
    else if (strcmp(nama, "video_info") == 0)
        *keluar = hp_host_video_info(args, argc);
    else if (strcmp(nama, "video_potong") == 0)
        *keluar = hp_host_video_potong(args, argc);
    else if (strcmp(nama, "video_gabung") == 0)
        *keluar = hp_host_video_gabung(args, argc);
    else if (strcmp(nama, "video_tulisan") == 0)
        *keluar = hp_host_video_tulisan(args, argc);
    else if (strcmp(nama, "video_efek") == 0)
        *keluar = hp_host_video_efek(args, argc);
    else if (strcmp(nama, "video_ekspor_bingkai") == 0)
        *keluar = hp_host_video_ekspor_bingkai(args, argc);
    else if (strcmp(nama, "internet_ambil") == 0)
        *keluar = hp_host_internet_ambil(args, argc);
    else if (strcmp(nama, "internet_kirim") == 0)
        *keluar = hp_host_internet_kirim(args, argc);
    else if (strcmp(nama, "internet_unduh") == 0)
        *keluar = hp_host_internet_unduh(args, argc);
    else if (strcmp(nama, "internet_unggah") == 0)
        *keluar = hp_host_internet_unggah(args, argc);
    else if (strcmp(nama, "basis_data_jalankan") == 0)
        *keluar = hp_host_basis_data_jalankan(args, argc);
    else if (strcmp(nama, "basis_data_tanya") == 0)
        *keluar = hp_host_basis_data_tanya(args, argc);
    else
        return 0;
    return 1;
}

#endif /* NUSANTARA_JALUR_HP_H */
