/* Mesin toko Bahasa Nusantara jalur pertama.
 *
 * Di-include SATU KALI dari android_main.c sesudah jalur_hp.h,
 * sebelum host_nusantara(). Memakai pembantu JNI yang sama
 * (jni_kelas, metode_dari, pembantu hp, layanan_sistem) dan
 * keadaan global `app`. Berkas ini TIDAK berdiri sendiri.
 *
 * Kemampuan host toko (semua mesin resmi Android lewat JNI):
 *   toko_versi_terpasang(paket)   -> versionCode / -1
 *   toko_nama_versi(paket)        -> versionName / ""
 *   toko_abi()                    -> ABI utama HP
 *   toko_buka(paket)              -> 1/0
 *   toko_lepas(paket, nama)       -> teks status
 *   toko_pasang(jalur, paket, nama, versionCode_min)
 *                                 -> teks status; verifikasi
 *      sidik jari kunci PLA resmi + nama paket + anti-turun
 *      versi SEBELUM pasang, lalu PackageInstaller Session
 *      satu pencet (USER_ACTION_NOT_REQUIRED Android 12+,
 *      konfirmasi sistem langsung bila Android mewajibkan).
 *   toko_status()                 -> teks status pasang/lepas
 *      terakhir (untuk ditampilkan aplikasi).
 *   toko_unduh(url, jalur)        -> mulai unduhan latar
 *      (lanjut sesudah putus dengan Range bila server mau),
 *   toko_unduh_status()           -> persen/byte/kecepatan,
 *   toko_unduh_batal()            -> batal sungguhan.
 *   toko_notifikasi(judul, isi)   -> notifikasi pembaruan,
 *      hilang sendiri 10 menit, ketuk membuka aplikasi.
 *   toko_notifikasi_hapus()       -> hapus notifikasi itu.
 *   toko_jadwal_periksa()         -> alarm pemeriksaan latar
 *      tiap 12 jam; penerima memeriksa katalog, hanya
 *      memberitahu pembaruan sungguhan yang belum pernah
 *      diberitahukan (tanda berkas), sekali saja.
 *
 * Keamanan sama seperti PLA Store sekarang, tidak lebih
 * lemah: sidik jari penandatangan dipaku sebagai konstanta
 * di sini (bukan dibaca dari katalog), semua penandatangan
 * harus kunci PLA resmi, nama paket APK harus cocok, dan
 * versionCode APK tidak boleh lebih rendah dari katalog
 * maupun dari yang terpasang.
 */
#ifndef NUSANTARA_JALUR_TOKO_H
#define NUSANTARA_JALUR_TOKO_H

char *strchr(const char *s, int c);

#define TOKO_ID_NOTIFIKASI 7701
#define TOKO_BATAS_NOTIFIKASI_MS 600000LL /* 10 menit */
#define TOKO_JEDA_PERIKSA_MS (12LL * 60 * 60 * 1000)
#define TOKO_URL_KATALOG \
    "https://raw.githubusercontent.com/anwarlutfi58-cmd/" \
    "pla-store/main/katalog.json"
static const char *const TOKO_SIDIK_RESMI =
    "3C:F4:FF:F1:73:AF:5E:17:D9:F3:18:F3:B8:71:E0:56:"
    "22:7B:A1:CA:BA:54:3F:EF:25:E7:A3:51:E1:13:C2:8F";

/* Status pasang/lepas terakhir untuk aplikasi. */
static char toko_status_teks[512] = "";
static volatile int toko_status_berubah = 0;
/* Pengumuman TalkBack tertunda (diumumkan utas UI). */
static char toko_umum_teks[512] = "";
static volatile int toko_umum_tertunda = 0;

static void toko_atur_status(const char *teks) {
    snprintf(toko_status_teks, sizeof(toko_status_teks),
             "%s", teks ? teks : "");
    toko_status_berubah = 1;
    app.perlu_gambar = 1;
}
static void toko_umumkan_nanti(const char *teks) {
    snprintf(toko_umum_teks, sizeof(toko_umum_teks),
             "%s", teks ? teks : "");
    toko_umum_tertunda = 1;
}

/* ---------- pembantu panggilan berpola tambahan ---------- */

static jobject hp_obj_teks_int(JNIEnv *env, jobject objek,
                               const char *kelas_nama,
                               const char *nama, const char *tanda,
                               const char *teks, int b) {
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
    hasil = panggil(env, objek, id, arg, b);
    jni_hapus_lokal(env, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject hp_obj_teks_teks(JNIEnv *env, jobject objek,
                                const char *kelas_nama,
                                const char *nama, const char *tanda,
                                const char *a, const char *b) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject arg_a = a ? jni_teks(env, a) : NULL;
    jobject arg_b = b ? jni_teks(env, b) : NULL;
    jobject hasil;
    FnCallObjectMethod panggil;
    if (!id || !objek || (a && !arg_a) || (b && !arg_b)) {
        jni_hapus_lokal(env, arg_a);
        jni_hapus_lokal(env, arg_b);
        return NULL;
    }
    panggil = (FnCallObjectMethod)hp_fn(env, 34);
    if (!panggil) {
        jni_hapus_lokal(env, arg_a);
        jni_hapus_lokal(env, arg_b);
        return NULL;
    }
    hasil = panggil(env, objek, id, arg_a, arg_b);
    jni_hapus_lokal(env, arg_a);
    jni_hapus_lokal(env, arg_b);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static int hp_int_int(JNIEnv *env, jobject objek,
                      const char *kelas_nama, const char *nama,
                      const char *tanda, int arg, int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallIntMethod panggil;
    if (!id || !objek) return 0;
    panggil = (FnCallIntMethod)hp_fn(env, 49);
    if (!panggil) return 0;
    if (hasil) *hasil = panggil(env, objek, id, arg);
    else (void)panggil(env, objek, id, arg);
    return !jni_ada_eksepsi(env);
}
static int hp_void_teks_obj(JNIEnv *env, jobject objek,
                            const char *kelas_nama,
                            const char *nama, const char *tanda,
                            const char *teks, jobject arg) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    jobject arg_teks = teks ? jni_teks(env, teks) : NULL;
    FnCallVoidMethod panggil;
    if (!id || !objek || (teks && !arg_teks)) {
        jni_hapus_lokal(env, arg_teks);
        return 0;
    }
    panggil = (FnCallVoidMethod)hp_fn(env, 61);
    if (!panggil) { jni_hapus_lokal(env, arg_teks); return 0; }
    panggil(env, objek, id, arg_teks, arg);
    jni_hapus_lokal(env, arg_teks);
    return !jni_ada_eksepsi(env);
}
static jobject hp_statis_obj_obj_int_obj_int(
    JNIEnv *env, const char *kelas_nama, const char *nama,
    const char *tanda, jobject a, int b, jobject c, int d) {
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

static jobject hp_baru_int(JNIEnv *env, const char *kelas_nama,
                           const char *tanda, int arg) {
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
static jobject hp_obj_teks_long_int(JNIEnv *env, jobject objek,
                                    const char *kelas_nama,
                                    const char *nama,
                                    const char *tanda,
                                    const char *teks,
                                    long long a, long long b) {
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
    hasil = panggil(env, objek, id, arg, a, b);
    jni_hapus_lokal(env, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}

static jobject hp_baru_teks_bool(JNIEnv *env,
                                 const char *kelas_nama,
                                 const char *tanda,
                                 const char *teks, int b) {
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
    hasil = buat(env, kelas, ctor, arg, b ? 1 : 0);
    jni_hapus_lokal(env, kelas);
    jni_hapus_lokal(env, arg);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}

/* ---------- pembantu kecil ---------- */

static jobject toko_pm(JNIEnv *env, jobject konteks) {
    if (!konteks) return NULL;
    return jni_panggil_objek(
        env, konteks, "android/content/Context",
        "getPackageManager",
        "()Landroid/content/pm/PackageManager;");
}

static int toko_paket_sendiri(JNIEnv *env, jobject konteks,
                              char *buf, int ukuran) {
    buf[0] = '\0';
    if (!konteks) return 0;
    return hp_teks_metode0(env, konteks,
                           "android/content/Context",
                           "getPackageName", buf, ukuran);
}

/* versionCode terpasang, -1 bila tidak terpasang/gagal. */
static long long toko_versi_paket(JNIEnv *env, jobject konteks,
                                  const char *paket) {
    jobject pm, info;
    long long hasil = -1;
    if (!konteks || !paket || !paket[0]) return -1;
    pm = toko_pm(env, konteks);
    if (!pm) return -1;
    info = hp_obj_teks_int(
        env, pm, "android/content/pm/PackageManager",
        "getPackageInfo",
        "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;",
        paket, 0);
    if (info) {
        if (sdk_versi(env) >= 28) {
            long long v = -1;
            if (hp_long0(env, info, "android/content/pm/PackageInfo",
                         "getLongVersionCode", &v))
                hasil = v;
        }
        if (hasil < 0) {
            int v = -1;
            if (hp_get_int_field(env, info,
                                 "android/content/pm/PackageInfo",
                                 "versionCode", &v))
                hasil = v;
        }
        jni_hapus_lokal(env, info);
    }
    jni_hapus_lokal(env, pm);
    return hasil;
}

static NusValue toko_host_versi(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *paket = hp_arg_teks(args, argc, 0);
    if (!env || !app.aktivitas_java || !paket)
        return nus_angka(-1);
    return nus_angka((double)toko_versi_paket(
        env, app.aktivitas_java, paket));
}

static NusValue toko_host_nama_versi(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *paket = hp_arg_teks(args, argc, 0);
    jobject pm, info, nama;
    char buf[128];
    buf[0] = '\0';
    if (!env || !app.aktivitas_java || !paket)
        return nus_teks("");
    pm = toko_pm(env, app.aktivitas_java);
    if (!pm) return nus_teks("");
    info = hp_obj_teks_int(
        env, pm, "android/content/pm/PackageManager",
        "getPackageInfo",
        "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;",
        paket, 0);
    if (info) {
        nama = hp_get_objek_field(
            env, info, "android/content/pm/PackageInfo",
            "versionName", "Ljava/lang/String;");
        if (nama) {
            baca_teks_java(env, nama, buf, sizeof(buf));
            jni_hapus_lokal(env, nama);
        }
        jni_hapus_lokal(env, info);
    }
    jni_hapus_lokal(env, pm);
    return nus_teks(buf);
}

/* ABI utama HP (Build.SUPPORTED_ABIS[0]). */
static NusValue toko_host_abi(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    jobject larik, pertama;
    char buf[64];
    typedef jobject (*FnAmbilElemen)(JNIEnv *, jarray, int);
    FnAmbilElemen ambil;
    (void)args; (void)argc;
    buf[0] = '\0';
    if (!env) return nus_teks("");
    larik = hp_field_statis_objek(env, "android/os/Build",
                                  "SUPPORTED_ABIS",
                                  "[Ljava/lang/String;");
    if (!larik) return nus_teks("");
    ambil = (FnAmbilElemen)hp_fn(env, 173);
    pertama = ambil ? ambil(env, larik, 0) : NULL;
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, pertama);
        pertama = NULL;
    }
    if (pertama) {
        baca_teks_java(env, pertama, buf, sizeof(buf));
        jni_hapus_lokal(env, pertama);
    }
    jni_hapus_lokal(env, larik);
    return nus_teks(buf);
}

static NusValue toko_host_buka(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *paket = hp_arg_teks(args, argc, 0);
    jobject pm, intent;
    int ok = 0;
    if (!env || !app.aktivitas_java || !paket)
        return nus_angka(0);
    pm = toko_pm(env, app.aktivitas_java);
    if (!pm) return nus_angka(0);
    intent = hp_obj_teks(
        env, pm, "android/content/pm/PackageManager",
        "getLaunchIntentForPackage",
        "(Ljava/lang/String;)Landroid/content/Intent;", paket);
    if (intent) {
        hp_int_int(env, intent, "android/content/Intent",
                   "addFlags", "(I)Landroid/content/Intent;",
                   0x10000000 /* FLAG_ACTIVITY_NEW_TASK */, NULL);
        ok = hp_void_obj(env, app.aktivitas_java,
                         "android/content/Context", "startActivity",
                         "(Landroid/content/Intent;)V", intent);
        jni_hapus_lokal(env, intent);
    }
    jni_hapus_lokal(env, pm);
    return nus_angka(ok ? 1 : 0);
}

/* PendingIntent status pasang/lepas ke PenerimaAksi kita. */
static jobject toko_pending_status(JNIEnv *env, jobject konteks,
                                   int kode, const char *aksi,
                                   const char *paket,
                                   const char *nama) {
    char sendiri[128], aksi_penuh[192], kelas_penerima[192];
    jobject intent, pi;
    int bendera;
    if (!toko_paket_sendiri(env, konteks, sendiri,
                            sizeof(sendiri)))
        return NULL;
    snprintf(aksi_penuh, sizeof(aksi_penuh), "%s.STATUS_TOKO",
             sendiri);
    snprintf(kelas_penerima, sizeof(kelas_penerima),
             "%s.PenerimaAksi", sendiri);
    intent = hp_baru_teks(env, "android/content/Intent",
                          "(Ljava/lang/String;)V", aksi_penuh);
    if (!intent) return NULL;
    {
        jobject hasil = hp_obj_teks_teks(
            env, intent, "android/content/Intent", "setClassName",
            "(Ljava/lang/String;Ljava/lang/String;)"
            "Landroid/content/Intent;",
            sendiri, kelas_penerima);
        jni_hapus_lokal(env, hasil);
    }
    {
        jobject hasil = hp_obj_teks_teks(
            env, intent, "android/content/Intent", "putExtra",
            "(Ljava/lang/String;Ljava/lang/String;)"
            "Landroid/content/Intent;",
            "aksi_toko", aksi);
        jni_hapus_lokal(env, hasil);
        hasil = hp_obj_teks_teks(
            env, intent, "android/content/Intent", "putExtra",
            "(Ljava/lang/String;Ljava/lang/String;)"
            "Landroid/content/Intent;",
            "paket_toko", paket ? paket : "");
        jni_hapus_lokal(env, hasil);
        hasil = hp_obj_teks_teks(
            env, intent, "android/content/Intent", "putExtra",
            "(Ljava/lang/String;Ljava/lang/String;)"
            "Landroid/content/Intent;",
            "nama_toko", nama ? nama : "");
        jni_hapus_lokal(env, hasil);
    }
    /* FLAG_UPDATE_CURRENT | FLAG_MUTABLE (Android 12+ wajib
     * menyebut mutabilitas; status pasang mengisi extra). */
    bendera = 0x08000000;
    if (sdk_versi(env) >= 31) bendera |= 0x02000000;
    pi = hp_statis_obj_obj_int_obj_int(
        env, "android/app/PendingIntent", "getBroadcast",
        "(Landroid/content/Context;ILandroid/content/Intent;I)"
        "Landroid/app/PendingIntent;",
        konteks, kode, intent, bendera);
    jni_hapus_lokal(env, intent);
    return pi;
}

static NusValue toko_host_lepas(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *paket = hp_arg_teks(args, argc, 0);
    const char *nama = hp_arg_teks(args, argc, 1);
    jobject pm, pemasang, pi, pengirim;
    char pesan[256];
    if (!env || !app.aktivitas_java || !paket)
        return hp_status_gagal("paket kosong");
    pm = toko_pm(env, app.aktivitas_java);
    if (!pm) return hp_status_gagal("PackageManager tidak ada");
    pemasang = jni_panggil_objek(
        env, pm, "android/content/pm/PackageManager",
        "getPackageInstaller",
        "()Landroid/content/pm/PackageInstaller;");
    jni_hapus_lokal(env, pm);
    if (!pemasang)
        return hp_status_gagal("PackageInstaller tidak ada");
    pi = toko_pending_status(env, app.aktivitas_java, 7702,
                             "lepas", paket, nama);
    if (!pi) {
        jni_hapus_lokal(env, pemasang);
        return hp_status_gagal("PendingIntent gagal dibuat");
    }
    pengirim = jni_panggil_objek(
        env, pi, "android/app/PendingIntent", "getIntentSender",
        "()Landroid/content/IntentSender;");
    if (pengirim) {
        hp_void_teks_obj(
            env, pemasang, "android/content/pm/PackageInstaller",
            "uninstall",
            "(Ljava/lang/String;Landroid/content/IntentSender;)V",
            paket, pengirim);
        jni_hapus_lokal(env, pengirim);
    }
    jni_hapus_lokal(env, pi);
    jni_hapus_lokal(env, pemasang);
    snprintf(pesan, sizeof(pesan),
             "Menghapus %s: menunggu persetujuan di layar sistem",
             nama ? nama : paket);
    toko_atur_status(pesan);
    return nus_teks("status=ok;keadaan=menunggu_sistem");
}

/* ---------- verifikasi APK sebelum pasang ---------- */

/* Sidik jari SHA-256 satu Signature, format berkolon besar.
 * 1 bila berhasil. Mesin MessageDigest resmi Android. */
static int toko_sidik_signature(JNIEnv *env, jobject signature,
                                char *buf, int ukuran) {
    jobject byte_sertifikat, pencerna, hasil_byte;
    typedef int (*FnPanjangArray)(JNIEnv *, jarray);
    typedef signed char *(*FnAmbilByte)(JNIEnv *, jarray,
                                        unsigned char *);
    typedef void (*FnLepasByte)(JNIEnv *, jarray, signed char *,
                                int);
    FnPanjangArray panjang_array;
    FnAmbilByte ambil;
    FnLepasByte lepas;
    signed char *byte;
    int panjang, i, pos;
    buf[0] = '\0';
    byte_sertifikat = jni_panggil_objek(
        env, signature, "android/content/pm/Signature",
        "toByteArray", "()[B");
    if (!byte_sertifikat) return 0;
    pencerna = hp_statis_obj_teks(
        env, "java/security/MessageDigest", "getInstance",
        "(Ljava/lang/String;)Ljava/security/MessageDigest;",
        "SHA-256");
    if (!pencerna) {
        jni_hapus_lokal(env, byte_sertifikat);
        return 0;
    }
    hasil_byte = hp_obj_obj(
        env, pencerna, "java/security/MessageDigest", "digest",
        "([B)[B", byte_sertifikat);
    jni_hapus_lokal(env, byte_sertifikat);
    jni_hapus_lokal(env, pencerna);
    if (!hasil_byte) return 0;
    panjang_array = (FnPanjangArray)hp_fn(env, 171);
    ambil = (FnAmbilByte)hp_fn(env, 184);
    lepas = (FnLepasByte)hp_fn(env, 192);
    if (!panjang_array || !ambil || !lepas) {
        jni_hapus_lokal(env, hasil_byte);
        return 0;
    }
    panjang = panjang_array(env, hasil_byte);
    byte = ambil(env, hasil_byte, NULL);
    if (jni_ada_eksepsi(env) || !byte || panjang != 32 ||
        ukuran < 96) {
        if (byte) lepas(env, hasil_byte, byte, 2);
        jni_hapus_lokal(env, hasil_byte);
        return 0;
    }
    pos = 0;
    for (i = 0; i < panjang; i++) {
        pos += snprintf(buf + pos, (nus_size_t)(ukuran - pos),
                        i ? ":%02X" : "%02X",
                        (unsigned char)byte[i]);
    }
    lepas(env, hasil_byte, byte, 2 /* JNI_ABORT */);
    jni_ada_eksepsi(env);
    jni_hapus_lokal(env, hasil_byte);
    return 1;
}

/* Periksa APK: paket cocok, versionCode tidak turun, semua
 * penandatangan kunci PLA resmi. Mengisi sebab bila ditolak.
 * Mengembalikan versionCode APK, atau -1 bila ditolak. */
static long long toko_periksa_apk(JNIEnv *env, jobject konteks,
                                  const char *jalur,
                                  const char *paket,
                                  long long versi_min,
                                  char *sebab, int ukuran_sebab) {
    jobject pm, info, info_tanda, larik_tanda;
    char paket_apk[160];
    long long versi_apk = -1, versi_terpasang;
    int bendera, i, jumlah;
    typedef int (*FnPanjangArray)(JNIEnv *, jarray);
    typedef jobject (*FnAmbilElemen)(JNIEnv *, jarray, int);
    FnPanjangArray panjang_array;
    FnAmbilElemen ambil_elemen;
    sebab[0] = '\0';
    pm = toko_pm(env, konteks);
    if (!pm) {
        snprintf(sebab, (nus_size_t)ukuran_sebab,
                 "PackageManager tidak ada");
        return -1;
    }
    bendera = sdk_versi(env) >= 28 ? 0x08000000 /* GET_SIGNING_CERTIFICATES */
                                   : 64;       /* GET_SIGNATURES */
    info = hp_obj_teks_int(
        env, pm, "android/content/pm/PackageManager",
        "getPackageArchiveInfo",
        "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;",
        jalur, bendera);
    jni_hapus_lokal(env, pm);
    if (!info) {
        snprintf(sebab, (nus_size_t)ukuran_sebab,
                 "berkas APK tidak terbaca atau rusak");
        return -1;
    }
    paket_apk[0] = '\0';
    {
        jobject nama = hp_get_objek_field(
            env, info, "android/content/pm/PackageInfo",
            "packageName", "Ljava/lang/String;");
        if (nama) {
            baca_teks_java(env, nama, paket_apk,
                           sizeof(paket_apk));
            jni_hapus_lokal(env, nama);
        }
    }
    if (strcmp(paket_apk, paket) != 0) {
        snprintf(sebab, (nus_size_t)ukuran_sebab,
                 "nama paket APK tidak cocok dengan katalog");
        jni_hapus_lokal(env, info);
        return -1;
    }
    if (sdk_versi(env) >= 28) {
        long long v = -1;
        if (hp_long0(env, info, "android/content/pm/PackageInfo",
                     "getLongVersionCode", &v))
            versi_apk = v;
    }
    if (versi_apk < 0) {
        int v = -1;
        if (hp_get_int_field(env, info,
                             "android/content/pm/PackageInfo",
                             "versionCode", &v))
            versi_apk = v;
    }
    if (versi_apk < versi_min) {
        snprintf(sebab, (nus_size_t)ukuran_sebab,
                 "versi APK lebih rendah dari katalog, ditolak");
        jni_hapus_lokal(env, info);
        return -1;
    }
    versi_terpasang = toko_versi_paket(env, konteks, paket);
    if (versi_terpasang >= 0 && versi_apk < versi_terpasang) {
        snprintf(sebab, (nus_size_t)ukuran_sebab,
                 "versi APK lebih rendah dari yang terpasang, "
                 "ditolak");
        jni_hapus_lokal(env, info);
        return -1;
    }
    /* Semua penandatangan harus kunci PLA resmi. */
    larik_tanda = NULL;
    if (sdk_versi(env) >= 28) {
        info_tanda = hp_get_objek_field(
            env, info, "android/content/pm/PackageInfo",
            "signingInfo",
            "Landroid/content/pm/SigningInfo;");
        if (info_tanda) {
            larik_tanda = jni_panggil_objek(
                env, info_tanda,
                "android/content/pm/SigningInfo",
                "getApkContentsSigners",
                "()[Landroid/content/pm/Signature;");
            jni_hapus_lokal(env, info_tanda);
        }
    } else {
        larik_tanda = hp_get_objek_field(
            env, info, "android/content/pm/PackageInfo",
            "signatures", "[Landroid/content/pm/Signature;");
    }
    jni_hapus_lokal(env, info);
    if (!larik_tanda) {
        snprintf(sebab, (nus_size_t)ukuran_sebab,
                 "penandatangan APK tidak terbaca, ditolak");
        return -1;
    }
    panjang_array = (FnPanjangArray)hp_fn(env, 171);
    ambil_elemen = (FnAmbilElemen)hp_fn(env, 173);
    jumlah = panjang_array ? panjang_array(env, larik_tanda) : 0;
    if (jumlah <= 0 || !ambil_elemen) {
        snprintf(sebab, (nus_size_t)ukuran_sebab,
                 "APK tanpa penandatangan, ditolak");
        jni_hapus_lokal(env, larik_tanda);
        return -1;
    }
    for (i = 0; i < jumlah; i++) {
        jobject signature = ambil_elemen(env, larik_tanda, i);
        char sidik[128];
        int cocok = 0;
        if (signature && !jni_ada_eksepsi(env) &&
            toko_sidik_signature(env, signature, sidik,
                                 sizeof(sidik)))
            cocok = strcmp(sidik, TOKO_SIDIK_RESMI) == 0;
        jni_hapus_lokal(env, signature);
        if (!cocok) {
            snprintf(sebab, (nus_size_t)ukuran_sebab,
                     "sidik jari penandatangan bukan kunci PLA "
                     "resmi, ditolak sebelum dipasang");
            jni_hapus_lokal(env, larik_tanda);
            return -1;
        }
    }
    jni_hapus_lokal(env, larik_tanda);
    return versi_apk;
}

/* toko_pasang(jalur, paket, nama, versionCode_min).
 * Satu pencet: verifikasi, lalu sesi PackageInstaller.
 * Android 12+ meminta USER_ACTION_NOT_REQUIRED; bila syarat
 * senyap tidak terpenuhi, Android mengirim
 * STATUS_PENDING_USER_ACTION dan penerima langsung membuka
 * satu konfirmasi sistem itu. Hasil akhir lewat toko_status. */
static NusValue toko_host_pasang(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *jalur = hp_arg_teks(args, argc, 0);
    const char *paket = hp_arg_teks(args, argc, 1);
    const char *nama = hp_arg_teks(args, argc, 2);
    long long versi_min =
        (long long)hp_arg_angka(args, argc, 3, 0);
    char sebab[256], pesan[384];
    jobject pm, pemasang, params, sesi, aliran_tulis;
    jobject berkas, aliran_baca, pi, pengirim;
    long long ukuran_berkas = 0;
    int sesi_id = -1, ok = 0;
    if (!env || !app.aktivitas_java || !jalur || !paket)
        return hp_status_gagal("jalur atau paket kosong");
    if (toko_periksa_apk(env, app.aktivitas_java, jalur, paket,
                         versi_min, sebab, sizeof(sebab)) < 0) {
        snprintf(pesan, sizeof(pesan), "Pemasangan ditolak: %s",
                 sebab);
        toko_atur_status(pesan);
        toko_umumkan_nanti(pesan);
        return hp_status_gagal(sebab);
    }
    berkas = hp_baru_teks(env, "java/io/File",
                          "(Ljava/lang/String;)V", jalur);
    if (berkas) {
        hp_long0(env, berkas, "java/io/File", "length",
                 &ukuran_berkas);
        jni_hapus_lokal(env, berkas);
    }
    pm = toko_pm(env, app.aktivitas_java);
    pemasang = pm ? jni_panggil_objek(
                        env, pm,
                        "android/content/pm/PackageManager",
                        "getPackageInstaller",
                        "()Landroid/content/pm/PackageInstaller;")
                  : NULL;
    jni_hapus_lokal(env, pm);
    if (!pemasang)
        return hp_status_gagal("PackageInstaller tidak ada");
    params = hp_baru_int(
        env, "android/content/pm/PackageInstaller$SessionParams",
        "(I)V", 1 /* MODE_FULL_INSTALL */);
    if (!params) {
        jni_hapus_lokal(env, pemasang);
        return hp_status_gagal("SessionParams gagal dibuat");
    }
    if (sdk_versi(env) >= 31)
        hp_void_int(env, params,
                    "android/content/pm/PackageInstaller"
                    "$SessionParams",
                    "setRequireUserAction", "(I)V",
                    2 /* USER_ACTION_NOT_REQUIRED */);
    if (sdk_versi(env) >= 33)
        hp_void_int(env, params,
                    "android/content/pm/PackageInstaller"
                    "$SessionParams",
                    "setPackageSource", "(I)V",
                    2 /* PACKAGE_SOURCE_STORE */);
    hp_void_teks(env, params,
                 "android/content/pm/PackageInstaller"
                 "$SessionParams",
                 "setAppPackageName",
                 "(Ljava/lang/String;)V", paket);
    if (!hp_int_obj(env, pemasang,
                    "android/content/pm/PackageInstaller",
                    "createSession",
                    "(Landroid/content/pm/PackageInstaller"
                    "$SessionParams;)I",
                    params, &sesi_id) || sesi_id < 0) {
        jni_hapus_lokal(env, params);
        jni_hapus_lokal(env, pemasang);
        return hp_status_gagal("sesi pemasangan gagal dibuat");
    }
    jni_hapus_lokal(env, params);
    sesi = hp_obj_int(env, pemasang,
                      "android/content/pm/PackageInstaller",
                      "openSession",
                      "(I)Landroid/content/pm/PackageInstaller"
                      "$Session;",
                      sesi_id);
    if (!sesi) {
        jni_hapus_lokal(env, pemasang);
        return hp_status_gagal("sesi pemasangan gagal dibuka");
    }
    aliran_tulis = hp_obj_teks_long_int(
        env, sesi,
        "android/content/pm/PackageInstaller$Session",
        "openWrite", "(Ljava/lang/String;JJ)Ljava/io/OutputStream;",
        "package", 0, ukuran_berkas);
    aliran_baca = hp_baru_teks(env, "java/io/FileInputStream",
                               "(Ljava/lang/String;)V", jalur);
    if (aliran_tulis && aliran_baca) {
        /* Salin berkas ke sesi, potongan 64 KiB. */
        typedef jarray (*FnArrayByte)(JNIEnv *, int);
        typedef signed char *(*FnAmbilByte)(JNIEnv *, jarray,
                                            unsigned char *);
        typedef void (*FnLepasByte)(JNIEnv *, jarray,
                                    signed char *, int);
        FnArrayByte buat_array = (FnArrayByte)hp_fn(env, 176);
        FnAmbilByte ambil = (FnAmbilByte)hp_fn(env, 184);
        FnLepasByte lepas = (FnLepasByte)hp_fn(env, 192);
        jarray penyangga = buat_array ? buat_array(env, 65536)
                                      : NULL;
        ok = penyangga != NULL && ambil && lepas;
        while (ok) {
            int n = -2;
            if (!hp_int_obj(env, aliran_baca, "java/io/InputStream",
                            "read", "([B)I", penyangga, &n))
                break;
            if (n < 0) break;
            if (n == 0) continue;
            {
                jmethodID id_tulis = metode_dari(
                    env, "java/io/OutputStream", "write",
                    "([BII)V");
                FnCallVoidMethod panggil =
                    (FnCallVoidMethod)hp_fn(env, 61);
                if (!id_tulis || !panggil) { ok = 0; break; }
                panggil(env, aliran_tulis, id_tulis, penyangga,
                        0, n);
                if (jni_ada_eksepsi(env)) { ok = 0; break; }
            }
        }
        if (ok)
            hp_void_obj(env, sesi,
                        "android/content/pm/PackageInstaller"
                        "$Session",
                        "fsync", "(Ljava/io/OutputStream;)V",
                        aliran_tulis);
        jni_hapus_lokal(env, penyangga);
    }
    if (aliran_baca) {
        hp_void0(env, aliran_baca, "java/io/InputStream",
                 "close");
        jni_hapus_lokal(env, aliran_baca);
    }
    if (aliran_tulis) {
        hp_void0(env, aliran_tulis, "java/io/OutputStream",
                 "close");
        jni_hapus_lokal(env, aliran_tulis);
    }
    if (!ok) {
        hp_void0(env, sesi,
                 "android/content/pm/PackageInstaller$Session",
                 "abandon");
        jni_hapus_lokal(env, sesi);
        jni_hapus_lokal(env, pemasang);
        snprintf(pesan, sizeof(pesan),
                 "Pemasangan %s gagal: berkas tidak tersalin "
                 "ke sesi sistem", nama ? nama : paket);
        toko_atur_status(pesan);
        return hp_status_gagal("berkas tidak tersalin ke sesi");
    }
    pi = toko_pending_status(env, app.aktivitas_java, sesi_id,
                             "pasang", paket, nama);
    pengirim = pi ? jni_panggil_objek(
                        env, pi, "android/app/PendingIntent",
                        "getIntentSender",
                        "()Landroid/content/IntentSender;")
                  : NULL;
    if (pengirim) {
        hp_void_obj(env, sesi,
                    "android/content/pm/PackageInstaller$Session",
                    "commit", "(Landroid/content/IntentSender;)V",
                    pengirim);
        jni_hapus_lokal(env, pengirim);
    }
    jni_hapus_lokal(env, pi);
    hp_void0(env, sesi,
             "android/content/pm/PackageInstaller$Session",
             "close");
    jni_hapus_lokal(env, sesi);
    jni_hapus_lokal(env, pemasang);
    snprintf(pesan, sizeof(pesan),
             "Memasang %s, tunggu sampai selesai",
             nama ? nama : paket);
    toko_atur_status(pesan);
    return nus_teks("status=ok;keadaan=memasang");
}

static NusValue toko_host_status(NusValue *args, int argc) {
    (void)args; (void)argc;
    return nus_teks(toko_status_teks);
}

/* ---------- unduhan persen + Batal + lanjut sesudah putus ---------- */

typedef struct {
    volatile int berjalan;
    volatile int batal;
    volatile int selesai;   /* 0 belum, 1 berhasil, 2 gagal,
                             * 3 dibatalkan */
    volatile long long byte_selesai;
    volatile long long byte_total; /* -1 belum tahu */
    volatile long long mulai_ms;
    char url[2048];
    char jalur[1024];
    char sebab[256];
} TokoUnduh;
static TokoUnduh toko_unduh_keadaan;

static long long toko_sekarang_ms(void) {
    struct timespec w;
    if (clock_gettime(1, &w) != 0) return 0;
    return (long long)w.tv_sec * 1000 + w.tv_nsec / 1000000;
}

/* Ukuran berkas lokal, -1 bila tidak ada. Tanpa JNI. */
static long long toko_ukuran_berkas(const char *jalur) {
    /* fopen/fseek/ftell dideklarasikan di bawah bila perlu. */
    extern void *fopen(const char *, const char *);
    extern int fseek(void *, long, int);
    extern long ftell(void *);
    extern int fclose(void *);
    void *berkas = fopen(jalur, "rb");
    long ukuran;
    if (!berkas) return -1;
    if (fseek(berkas, 0, 2 /* SEEK_END */) != 0) {
        fclose(berkas);
        return -1;
    }
    ukuran = ftell(berkas);
    fclose(berkas);
    return ukuran;
}

static void *toko_unduh_utas(void *arg) {
    JNIEnv *env = NULL;
    jobject url_obj, sambungan = NULL, aliran = NULL;
    jobject berkas_aliran = NULL;
    long long sudah_ada;
    int kode = 0, lanjut = 0;
    (void)arg;
    if (app.java_vm) {
        typedef int (*FnAttach)(JavaVM *, JNIEnv **, void *);
        FnAttach attach = (FnAttach)tabel_vm(app.java_vm)[4];
        if (attach && attach(app.java_vm, &env, NULL) != 0)
            env = NULL;
    }
    toko_unduh_keadaan.mulai_ms = toko_sekarang_ms();
    if (!env) {
        snprintf(toko_unduh_keadaan.sebab,
                 sizeof(toko_unduh_keadaan.sebab),
                 "utas unduhan gagal dipasang ke JVM");
        toko_unduh_keadaan.selesai = 2;
        toko_unduh_keadaan.berjalan = 0;
        return NULL;
    }
    sudah_ada = toko_ukuran_berkas(toko_unduh_keadaan.jalur);
    if (sudah_ada < 0) sudah_ada = 0;
    url_obj = hp_baru_teks(env, "java/net/URL",
                           "(Ljava/lang/String;)V",
                           toko_unduh_keadaan.url);
    if (url_obj) {
        sambungan = jni_panggil_objek(
            env, url_obj, "java/net/URL", "openConnection",
            "()Ljava/net/URLConnection;");
        jni_hapus_lokal(env, url_obj);
    }
    if (!sambungan) {
        snprintf(toko_unduh_keadaan.sebab,
                 sizeof(toko_unduh_keadaan.sebab),
                 "sambungan unduhan gagal dibuat");
        toko_unduh_keadaan.selesai = 2;
        toko_unduh_keadaan.berjalan = 0;
        goto lepas_utas;
    }
    hp_void_int(env, sambungan, "java/net/URLConnection",
                "setConnectTimeout", "(I)V", 15000);
    hp_void_int(env, sambungan, "java/net/URLConnection",
                "setReadTimeout", "(I)V", 30000);
    hp_void_int(env, sambungan, "java/net/HttpURLConnection",
                "setInstanceFollowRedirects", "(Z)V", 1);
    if (sudah_ada > 0) {
        /* Lanjut sesudah putus: minta sisa berkas saja. */
        char rentang[64];
        snprintf(rentang, sizeof(rentang), "bytes=%lld-",
                 sudah_ada);
        hp_void_teks_teks(env, sambungan,
                          "java/net/URLConnection",
                          "setRequestProperty",
                          "(Ljava/lang/String;Ljava/lang/String;)V",
                          "Range", rentang);
    }
    hp_int0(env, sambungan, "java/net/HttpURLConnection",
            "getResponseCode", &kode);
    if (kode == 206 && sudah_ada > 0) {
        lanjut = 1; /* server menerima lanjut */
    } else if (kode >= 200 && kode < 300) {
        sudah_ada = 0; /* mulai dari awal */
    } else {
        snprintf(toko_unduh_keadaan.sebab,
                 sizeof(toko_unduh_keadaan.sebab),
                 "server menjawab kode %d", kode);
        toko_unduh_keadaan.selesai = 2;
        toko_unduh_keadaan.berjalan = 0;
        goto bersih;
    }
    {
        long long sisa_total = -1;
        hp_long0(env, sambungan, "java/net/URLConnection",
                 "getContentLengthLong", &sisa_total);
        toko_unduh_keadaan.byte_total =
            sisa_total > 0 ? sudah_ada + sisa_total : -1;
    }
    toko_unduh_keadaan.byte_selesai = sudah_ada;
    aliran = jni_panggil_objek(env, sambungan,
                               "java/net/URLConnection",
                               "getInputStream",
                               "()Ljava/io/InputStream;");
    berkas_aliran = hp_baru_teks_bool(
        env, "java/io/FileOutputStream",
        "(Ljava/lang/String;Z)V", toko_unduh_keadaan.jalur,
        lanjut ? 1 : 0);
    if (!aliran || !berkas_aliran) {
        snprintf(toko_unduh_keadaan.sebab,
                 sizeof(toko_unduh_keadaan.sebab),
                 "aliran unduhan atau berkas tujuan gagal dibuka");
        toko_unduh_keadaan.selesai = 2;
        toko_unduh_keadaan.berjalan = 0;
        goto bersih;
    }
    {
        typedef jarray (*FnArrayByte)(JNIEnv *, int);
        typedef void (*FnSetByteRegion)(JNIEnv *, jarray, int,
                                        int, const signed char *);
        FnArrayByte buat_array = (FnArrayByte)hp_fn(env, 176);
        jarray penyangga = buat_array ? buat_array(env, 65536)
                                      : NULL;
        int persen_terakhir_umum = -1;
        long long gambar_terakhir = 0;
        if (!penyangga) {
            toko_unduh_keadaan.selesai = 2;
            snprintf(toko_unduh_keadaan.sebab,
                     sizeof(toko_unduh_keadaan.sebab),
                     "penyangga unduhan gagal dibuat");
        }
        while (penyangga && toko_unduh_keadaan.selesai == 0) {
            int n = -2, persen;
            long long sekarang;
            if (toko_unduh_keadaan.batal) {
                toko_unduh_keadaan.selesai = 3;
                break;
            }
            if (!hp_int_obj(env, aliran, "java/io/InputStream",
                            "read", "([B)I", penyangga, &n)) {
                toko_unduh_keadaan.selesai = 2;
                snprintf(toko_unduh_keadaan.sebab,
                         sizeof(toko_unduh_keadaan.sebab),
                         "sambungan putus di tengah unduhan; "
                         "tekan lagi untuk melanjutkan");
                break;
            }
            if (n < 0) {
                toko_unduh_keadaan.selesai = 1;
                break;
            }
            if (n == 0) continue;
            {
                jmethodID id_tulis = metode_dari(
                    env, "java/io/OutputStream", "write",
                    "([BII)V");
                FnCallVoidMethod panggil =
                    (FnCallVoidMethod)hp_fn(env, 61);
                if (!id_tulis || !panggil) {
                    toko_unduh_keadaan.selesai = 2;
                    break;
                }
                panggil(env, berkas_aliran, id_tulis, penyangga,
                        0, n);
                if (jni_ada_eksepsi(env)) {
                    toko_unduh_keadaan.selesai = 2;
                    snprintf(toko_unduh_keadaan.sebab,
                             sizeof(toko_unduh_keadaan.sebab),
                             "penyimpanan gagal ditulis");
                    break;
                }
            }
            toko_unduh_keadaan.byte_selesai += n;
            /* Gambar ulang paling sering tiap 500 ms; umumkan
             * TalkBack hanya tiap kelipatan 25 persen. */
            sekarang = toko_sekarang_ms();
            if (sekarang - gambar_terakhir >= 500) {
                gambar_terakhir = sekarang;
                app.perlu_gambar = 1;
                if (app.jendela && app.mode_dex) {
                    kunci();
                    gambar_ulang();
                    lepas_kunci();
                }
            }
            if (toko_unduh_keadaan.byte_total > 0) {
                persen = (int)(toko_unduh_keadaan.byte_selesai *
                               100 /
                               toko_unduh_keadaan.byte_total);
                if (persen >= persen_terakhir_umum + 25 &&
                    persen < 100) {
                    char umum[96];
                    persen_terakhir_umum = persen;
                    snprintf(umum, sizeof(umum),
                             "Mengunduh %d persen", persen);
                    toko_umumkan_nanti(umum);
                }
            }
        }
        jni_hapus_lokal(env, penyangga);
    }
bersih:
    if (berkas_aliran) {
        hp_void0(env, berkas_aliran, "java/io/OutputStream",
                 "close");
        jni_hapus_lokal(env, berkas_aliran);
    }
    if (aliran) {
        hp_void0(env, aliran, "java/io/InputStream", "close");
        jni_hapus_lokal(env, aliran);
    }
    if (sambungan) {
        hp_void0(env, sambungan, "java/net/HttpURLConnection",
                 "disconnect");
        jni_hapus_lokal(env, sambungan);
    }
    toko_unduh_keadaan.berjalan = 0;
    app.perlu_gambar = 1;
    if (app.jendela && app.mode_dex) {
        kunci();
        gambar_ulang();
        lepas_kunci();
    }
lepas_utas:
    if (app.java_vm && env) {
        typedef int (*FnDetach)(JavaVM *);
        FnDetach detach = (FnDetach)tabel_vm(app.java_vm)[5];
        if (detach) detach(app.java_vm);
    }
    return NULL;
}

static NusValue toko_host_unduh(NusValue *args, int argc) {
    const char *url = hp_arg_teks(args, argc, 0);
    const char *jalur = hp_arg_teks(args, argc, 1);
    pthread_t utas;
    if (!url || !jalur)
        return hp_status_gagal("url atau jalur kosong");
    if (toko_unduh_keadaan.berjalan)
        return hp_status_gagal("unduhan lain sedang berjalan");
    /* Hanya HTTPS resmi katalog: github.com dan raw-nya. */
    if (strncmp(url, "https://github.com/anwarlutfi58-cmd/",
                36) != 0 &&
        strncmp(url,
                "https://raw.githubusercontent.com/"
                "anwarlutfi58-cmd/", 50) != 0)
        return hp_status_gagal(
            "alamat unduhan bukan GitHub resmi PLA");
    memset(&toko_unduh_keadaan, 0, sizeof(toko_unduh_keadaan));
    snprintf(toko_unduh_keadaan.url,
             sizeof(toko_unduh_keadaan.url), "%s", url);
    snprintf(toko_unduh_keadaan.jalur,
             sizeof(toko_unduh_keadaan.jalur), "%s", jalur);
    toko_unduh_keadaan.byte_total = -1;
    toko_unduh_keadaan.berjalan = 1;
    if (pthread_create(&utas, NULL, toko_unduh_utas, NULL) != 0) {
        toko_unduh_keadaan.berjalan = 0;
        return hp_status_gagal("utas unduhan gagal dibuat");
    }
    return nus_teks("status=ok;keadaan=mengunduh");
}

static NusValue toko_host_unduh_status(NusValue *args, int argc) {
    char buf[640], sebab_bersih[256];
    long long selesai_byte = toko_unduh_keadaan.byte_selesai;
    long long total = toko_unduh_keadaan.byte_total;
    long long lewat_ms = toko_unduh_keadaan.mulai_ms
        ? toko_sekarang_ms() - toko_unduh_keadaan.mulai_ms : 0;
    long long kecepatan = lewat_ms > 0
        ? selesai_byte * 1000 / lewat_ms : 0;
    long long sisa_detik = -1;
    int persen = total > 0
        ? (int)(selesai_byte * 100 / total) : -1;
    const char *keadaan =
        toko_unduh_keadaan.berjalan ? "mengunduh" :
        toko_unduh_keadaan.selesai == 1 ? "selesai" :
        toko_unduh_keadaan.selesai == 3 ? "dibatalkan" :
        toko_unduh_keadaan.selesai == 2 ? "gagal" : "diam";
    (void)args; (void)argc;
    if (total > selesai_byte && kecepatan > 0)
        sisa_detik = (total - selesai_byte) / kecepatan;
    hp_bersih(sebab_bersih, sizeof(sebab_bersih),
              toko_unduh_keadaan.sebab);
    snprintf(buf, sizeof(buf),
             "status=ok;keadaan=%s;persen=%d;byte=%lld;"
             "total=%lld;kecepatan=%lld;sisa_detik=%lld;"
             "sebab=%s",
             keadaan, persen, selesai_byte, total, kecepatan,
             sisa_detik, sebab_bersih);
    return nus_teks(buf);
}

static NusValue toko_host_unduh_batal(NusValue *args, int argc) {
    (void)args; (void)argc;
    if (toko_unduh_keadaan.berjalan) {
        toko_unduh_keadaan.batal = 1;
        return nus_teks("status=ok;keadaan=membatalkan");
    }
    return nus_teks("status=ok;keadaan=diam");
}

/* ---------- notifikasi pembaruan cerdas ---------- */

/* Notifikasi pembaruan: hilang sendiri 10 menit, ketuk
 * membuka aplikasi, tidak menumpuk (satu id tetap). */
static int toko_pasang_notifikasi(JNIEnv *env, jobject konteks,
                                  const char *judul,
                                  const char *isi) {
    jobject manajer, kanal, builder, notifikasi, intent, pi;
    char sendiri[128], kelas_utama[192];
    int ok = 0, bendera;
    if (!konteks) return 0;
    manajer = layanan_sistem(env, konteks, "notification");
    if (!manajer) return 0;
    kanal = hp_baru_teks_teks_int(
        env, "android/app/NotificationChannel",
        "(Ljava/lang/String;Ljava/lang/CharSequence;I)V",
        "pla_pembaruan", "Pembaruan aplikasi",
        3 /* IMPORTANCE_DEFAULT */);
    if (kanal) {
        hp_void_obj(env, manajer,
                    "android/app/NotificationManager",
                    "createNotificationChannel",
                    "(Landroid/app/NotificationChannel;)V", kanal);
        jni_hapus_lokal(env, kanal);
    }
    builder = hp_baru_obj_teks(
        env, "android/app/Notification$Builder",
        "(Landroid/content/Context;Ljava/lang/String;)V",
        konteks, "pla_pembaruan");
    if (!builder) {
        jni_hapus_lokal(env, manajer);
        return 0;
    }
    builder_teks(env, builder, "android/app/Notification$Builder",
                 "setContentTitle",
                 "(Ljava/lang/CharSequence;)"
                 "Landroid/app/Notification$Builder;", judul);
    builder_teks(env, builder, "android/app/Notification$Builder",
                 "setContentText",
                 "(Ljava/lang/CharSequence;)"
                 "Landroid/app/Notification$Builder;", isi);
    builder_int(env, builder, "android/app/Notification$Builder",
                "setSmallIcon",
                "(I)Landroid/app/Notification$Builder;",
                0x01080024 /* ic_media_play */);
    builder_int(env, builder, "android/app/Notification$Builder",
                "setAutoCancel",
                "(Z)Landroid/app/Notification$Builder;", 1);
    builder_int(env, builder, "android/app/Notification$Builder",
                "setOnlyAlertOnce",
                "(Z)Landroid/app/Notification$Builder;", 1);
    /* Hilang sendiri sesudah 10 menit. */
    {
        jmethodID id = metode_dari(
            env, "android/app/Notification$Builder",
            "setTimeoutAfter",
            "(J)Landroid/app/Notification$Builder;");
        FnCallObjectMethod panggil =
            (FnCallObjectMethod)hp_fn(env, 34);
        if (id && panggil) {
            jobject hasil = panggil(
                env, builder, id, TOKO_BATAS_NOTIFIKASI_MS);
            jni_hapus_lokal(env, hasil);
            jni_ada_eksepsi(env);
        }
    }
    /* Ketuk membuka aplikasi. */
    if (toko_paket_sendiri(env, konteks, sendiri,
                           sizeof(sendiri))) {
        snprintf(kelas_utama, sizeof(kelas_utama),
                 "%s.MainActivity", sendiri);
        intent = hp_baru0(env, "android/content/Intent");
        if (intent) {
            jobject hasil = hp_obj_teks_teks(
                env, intent, "android/content/Intent",
                "setClassName",
                "(Ljava/lang/String;Ljava/lang/String;)"
                "Landroid/content/Intent;",
                sendiri, kelas_utama);
            jni_hapus_lokal(env, hasil);
            hp_int_int(env, intent, "android/content/Intent",
                       "addFlags",
                       "(I)Landroid/content/Intent;",
                       0x10000000 | 0x04000000
                       /* NEW_TASK | CLEAR_TOP */, NULL);
            bendera = 0x08000000; /* FLAG_UPDATE_CURRENT */
            if (sdk_versi(env) >= 31)
                bendera |= 0x04000000; /* FLAG_IMMUTABLE */
            pi = hp_statis_obj_obj_int_obj_int(
                env, "android/app/PendingIntent", "getActivity",
                "(Landroid/content/Context;I"
                "Landroid/content/Intent;I)"
                "Landroid/app/PendingIntent;",
                konteks, TOKO_ID_NOTIFIKASI, intent, bendera);
            if (pi) {
                hp_void_obj(env, builder,
                            "android/app/Notification$Builder",
                            "setContentIntent",
                            "(Landroid/app/PendingIntent;)"
                            "Landroid/app/Notification$Builder;",
                            pi);
                jni_hapus_lokal(env, pi);
            }
            jni_hapus_lokal(env, intent);
        }
    }
    notifikasi = builder_bangun(
        env, builder, "android/app/Notification$Builder",
        "()Landroid/app/Notification;");
    if (notifikasi) {
        jmethodID id = metode_dari(
            env, "android/app/NotificationManager", "notify",
            "(ILandroid/app/Notification;)V");
        FnCallVoidMethod panggil =
            (FnCallVoidMethod)hp_fn(env, 61);
        if (id && panggil) {
            panggil(env, manajer, id, TOKO_ID_NOTIFIKASI,
                    notifikasi);
            ok = !jni_ada_eksepsi(env);
        }
        jni_hapus_lokal(env, notifikasi);
    }
    jni_hapus_lokal(env, builder);
    jni_hapus_lokal(env, manajer);
    return ok;
}

static NusValue toko_host_notifikasi(NusValue *args, int argc) {
    JNIEnv *env = jni_env_utas();
    const char *judul = hp_arg_teks(args, argc, 0);
    const char *isi = hp_arg_teks(args, argc, 1);
    if (!env || !app.aktivitas_java)
        return nus_angka(0);
    return nus_angka(toko_pasang_notifikasi(
        env, app.aktivitas_java,
        judul ? judul : "Pembaruan tersedia",
        isi ? isi : "") ? 1 : 0);
}

static NusValue toko_host_notifikasi_hapus(NusValue *args,
                                           int argc) {
    JNIEnv *env = jni_env_utas();
    jobject manajer;
    int ok = 0;
    (void)args; (void)argc;
    if (!env || !app.aktivitas_java) return nus_angka(0);
    manajer = layanan_sistem(env, app.aktivitas_java,
                             "notification");
    if (manajer) {
        ok = hp_void_int(env, manajer,
                         "android/app/NotificationManager",
                         "cancel", "(I)V", TOKO_ID_NOTIFIKASI);
        jni_hapus_lokal(env, manajer);
    }
    return nus_angka(ok ? 1 : 0);
}

/* ---------- pemeriksaan latar berkala ---------- */

/* Alarm tiap 12 jam ke PenerimaAksi (aksi periksa_toko).
 * Alarm tidak persis (inexact) agar hemat baterai; Android
 * boleh menggesernya, itu diterima. */
static int toko_jadwalkan_periksa(JNIEnv *env, jobject konteks) {
    jobject alarm, intent, pi;
    char sendiri[128], aksi_penuh[192], kelas_penerima[192];
    int bendera, ok = 0;
    if (!konteks) return 0;
    alarm = layanan_sistem(env, konteks, "alarm");
    if (!alarm) return 0;
    if (!toko_paket_sendiri(env, konteks, sendiri,
                            sizeof(sendiri))) {
        jni_hapus_lokal(env, alarm);
        return 0;
    }
    snprintf(aksi_penuh, sizeof(aksi_penuh), "%s.STATUS_TOKO",
             sendiri);
    snprintf(kelas_penerima, sizeof(kelas_penerima),
             "%s.PenerimaAksi", sendiri);
    intent = hp_baru_teks(env, "android/content/Intent",
                          "(Ljava/lang/String;)V", aksi_penuh);
    if (!intent) {
        jni_hapus_lokal(env, alarm);
        return 0;
    }
    {
        jobject hasil = hp_obj_teks_teks(
            env, intent, "android/content/Intent", "setClassName",
            "(Ljava/lang/String;Ljava/lang/String;)"
            "Landroid/content/Intent;",
            sendiri, kelas_penerima);
        jni_hapus_lokal(env, hasil);
        hasil = hp_obj_teks_teks(
            env, intent, "android/content/Intent", "putExtra",
            "(Ljava/lang/String;Ljava/lang/String;)"
            "Landroid/content/Intent;",
            "aksi_toko", "periksa_toko");
        jni_hapus_lokal(env, hasil);
    }
    bendera = 0x08000000;
    if (sdk_versi(env) >= 31) bendera |= 0x04000000;
    pi = hp_statis_obj_obj_int_obj_int(
        env, "android/app/PendingIntent", "getBroadcast",
        "(Landroid/content/Context;ILandroid/content/Intent;I)"
        "Landroid/app/PendingIntent;",
        konteks, 7703, intent, bendera);
    jni_hapus_lokal(env, intent);
    if (pi) {
        /* setInexactRepeating(RTC_WAKEUP=0, mulai, jeda, pi).
         * Mulai 12 jam dari sekarang agar tidak langsung
         * memberitahu saat aplikasi baru dibuka. */
        jmethodID id = metode_dari(
            env, "android/app/AlarmManager",
            "setInexactRepeating",
            "(IJJLandroid/app/PendingIntent;)V");
        FnCallVoidMethod panggil =
            (FnCallVoidMethod)hp_fn(env, 61);
        if (id && panggil) {
            long long mulai = toko_sekarang_ms() +
                              TOKO_JEDA_PERIKSA_MS;
            panggil(env, alarm, id, 0, mulai,
                    TOKO_JEDA_PERIKSA_MS, pi);
            ok = !jni_ada_eksepsi(env);
        }
        jni_hapus_lokal(env, pi);
    }
    jni_hapus_lokal(env, alarm);
    return ok;
}

static NusValue toko_host_jadwal_periksa(NusValue *args,
                                         int argc) {
    JNIEnv *env = jni_env_utas();
    (void)args; (void)argc;
    if (!env || !app.aktivitas_java) return nus_angka(0);
    return nus_angka(
        toko_jadwalkan_periksa(env, app.aktivitas_java) ? 1 : 0);
}

/* Baca berkas tanda notifikasi; 1 bila ada isinya. */
static int toko_baca_tanda(const char *jalur, char *buf,
                           int ukuran) {
    extern void *fopen(const char *, const char *);
    extern unsigned long fread(void *, unsigned long,
                               unsigned long, void *);
    extern int fclose(void *);
    void *berkas;
    unsigned long n;
    buf[0] = '\0';
    berkas = fopen(jalur, "rb");
    if (!berkas) return 0;
    n = fread(buf, 1, (unsigned long)(ukuran - 1), berkas);
    fclose(berkas);
    buf[n] = '\0';
    return n > 0;
}
static void toko_tulis_tanda(const char *jalur,
                             const char *isi) {
    extern void *fopen(const char *, const char *);
    extern unsigned long fwrite(const void *, unsigned long,
                                unsigned long, void *);
    extern int fclose(void *);
    void *berkas = fopen(jalur, "wb");
    if (!berkas) return;
    fwrite(isi, 1, strlen(isi), berkas);
    fclose(berkas);
}

/* Pemeriksaan katalog di utas latar penerima alarm:
 * ambil katalog, cari aplikasi terpasang yang katalognya
 * lebih baru, beritahu SEKALI per tanda gabungan. */
typedef struct {
    jobject konteks; /* rujukan global */
} TokoPeriksaTugas;

static void *toko_periksa_utas(void *arg) {
    TokoPeriksaTugas *tugas = (TokoPeriksaTugas *)arg;
    JNIEnv *env = NULL;
    HpInternetTugas ambil;
    char tanda_baru[2048], tanda_lama[2048], jalur_tanda[1200];
    char nama_pertama[128];
    int jumlah_pembaruan = 0;
    const char *p;
    if (app.java_vm) {
        typedef int (*FnAttach)(JavaVM *, JNIEnv **, void *);
        FnAttach attach = (FnAttach)tabel_vm(app.java_vm)[4];
        if (attach && attach(app.java_vm, &env, NULL) != 0)
            env = NULL;
    }
    if (!env || !tugas->konteks) goto selesai;
    memset(&ambil, 0, sizeof(ambil));
    ambil.jenis = 0;
    snprintf(ambil.url, sizeof(ambil.url), "%s",
             TOKO_URL_KATALOG);
    if (!hp_internet_jalankan(&ambil) || !ambil.hasil_teks)
        goto selesai;
    tanda_baru[0] = '\0';
    nama_pertama[0] = '\0';
    /* Urai katalog seperlunya: tiap "package" diikuti
     * varian-varian "versionCode" sampai package berikutnya.
     * Ambil versionCode terbesar per paket. */
    p = ambil.hasil_teks;
    while ((p = strstr(p, "\"package\"")) != NULL) {
        char paket[160], nama[128];
        const char *batas, *q;
        long long versi_katalog = -1, versi_terpasang;
        p += 9;
        /* nilai paket */
        q = strchr(p, '"');
        if (!q) break;
        q++;
        {
            const char *akhir = strchr(q, '"');
            int panjang;
            if (!akhir) break;
            panjang = (int)(akhir - q);
            if (panjang >= (int)sizeof(paket))
                panjang = (int)sizeof(paket) - 1;
            memcpy(paket, q, (nus_size_t)panjang);
            paket[panjang] = '\0';
            p = akhir + 1;
        }
        batas = strstr(p, "\"package\"");
        q = p;
        while ((q = strstr(q, "\"versionCode\"")) != NULL &&
               (!batas || q < batas)) {
            long long v = 0;
            q += 13;
            while (*q && (*q < '0' || *q > '9') && *q != '-')
                q++;
            while (*q >= '0' && *q <= '9') {
                v = v * 10 + (*q - '0');
                q++;
            }
            if (v > versi_katalog) versi_katalog = v;
        }
        if (versi_katalog < 0) continue;
        versi_terpasang =
            toko_versi_paket(env, tugas->konteks, paket);
        if (versi_terpasang >= 0 &&
            versi_katalog > versi_terpasang) {
            char potong[220];
            jumlah_pembaruan++;
            snprintf(potong, sizeof(potong), "%s=%lld;",
                     paket, versi_katalog);
            if (strlen(tanda_baru) + strlen(potong) <
                sizeof(tanda_baru) - 1)
                strcat(tanda_baru, potong);
            if (!nama_pertama[0]) {
                /* Nama aplikasi: "nama" terakhir sebelum
                 * package ini tidak mudah; pakai paket. */
                snprintf(nama, sizeof(nama), "%s", paket);
                snprintf(nama_pertama, sizeof(nama_pertama),
                         "%s", nama);
            }
        }
    }
    free(ambil.hasil_teks);
    if (jumlah_pembaruan == 0) goto selesai;
    {
        jobject folder = jni_panggil_objek(
            env, tugas->konteks, "android/content/Context",
            "getFilesDir", "()Ljava/io/File;");
        char folder_buf[1024];
        folder_buf[0] = '\0';
        if (folder) {
            hp_teks_metode0(env, folder, "java/io/File",
                            "getAbsolutePath", folder_buf,
                            sizeof(folder_buf));
            jni_hapus_lokal(env, folder);
        }
        if (!folder_buf[0]) goto selesai;
        snprintf(jalur_tanda, sizeof(jalur_tanda),
                 "%s/tanda-notifikasi.txt", folder_buf);
    }
    toko_baca_tanda(jalur_tanda, tanda_lama, sizeof(tanda_lama));
    if (strcmp(tanda_lama, tanda_baru) == 0)
        goto selesai; /* sudah diberitahukan, jangan ulangi */
    {
        char judul[160], isi[256];
        snprintf(judul, sizeof(judul), "Pembaruan tersedia");
        if (jumlah_pembaruan == 1)
            snprintf(isi, sizeof(isi),
                     "Satu aplikasi PLA bisa diperbarui. "
                     "Ketuk untuk membuka toko.");
        else
            snprintf(isi, sizeof(isi),
                     "%d aplikasi PLA bisa diperbarui. "
                     "Ketuk untuk membuka toko.",
                     jumlah_pembaruan);
        if (toko_pasang_notifikasi(env, tugas->konteks, judul,
                                   isi))
            toko_tulis_tanda(jalur_tanda, tanda_baru);
    }
selesai:
    if (env && tugas->konteks)
        jni_hapus_global(env, &tugas->konteks);
    free(tugas);
    if (app.java_vm && env) {
        typedef int (*FnDetach)(JavaVM *);
        FnDetach detach = (FnDetach)tabel_vm(app.java_vm)[5];
        if (detach) detach(app.java_vm);
    }
    return NULL;
}

/* Penerima aksi toko: status pasang/lepas, alarm periksa,
 * hidup ulang HP. Dipanggil dari native_aksi_notifikasi.
 * Mengembalikan 1 bila intent ini urusan toko. */
static int toko_tangani_intent(JNIEnv *env, jobject konteks,
                               jobject intent) {
    char aksi[64], paket[160], nama[160], aksi_intent[192];
    int status;
    aksi[0] = paket[0] = nama[0] = aksi_intent[0] = '\0';
    if (!intent) return 0;
    {
        jobject nilai = jni_panggil_objek(
            env, intent, "android/content/Intent", "getAction",
            "()Ljava/lang/String;");
        if (nilai) {
            baca_teks_java(env, nilai, aksi_intent,
                           sizeof(aksi_intent));
            jni_hapus_lokal(env, nilai);
        }
    }
    if (strstr(aksi_intent, "BOOT_COMPLETED")) {
        toko_jadwalkan_periksa(env, konteks);
        return 1;
    }
    if (!strstr(aksi_intent, ".STATUS_TOKO")) return 0;
    {
        struct { const char *kunci; char *buf; int ukuran; }
        daftar[3] = {
            {"aksi_toko", aksi, sizeof(aksi)},
            {"paket_toko", paket, sizeof(paket)},
            {"nama_toko", nama, sizeof(nama)},
        };
        int i;
        for (i = 0; i < 3; i++) {
            jobject nilai = hp_obj_teks(
                env, intent, "android/content/Intent",
                "getStringExtra",
                "(Ljava/lang/String;)Ljava/lang/String;",
                daftar[i].kunci);
            if (nilai) {
                baca_teks_java(env, nilai, daftar[i].buf,
                               daftar[i].ukuran);
                jni_hapus_lokal(env, nilai);
            }
        }
    }
    if (strcmp(aksi, "periksa_toko") == 0) {
        TokoPeriksaTugas *tugas =
            (TokoPeriksaTugas *)malloc(sizeof(TokoPeriksaTugas));
        pthread_t utas;
        if (tugas) {
            tugas->konteks = jni_jadikan_global(env, konteks);
            if (pthread_create(&utas, NULL, toko_periksa_utas,
                               tugas) != 0) {
                jni_hapus_global(env, &tugas->konteks);
                free(tugas);
            }
        }
        /* Jadwalkan lagi agar tetap berkala sesudah alarm
         * sekali jalan di sebagian HP. */
        toko_jadwalkan_periksa(env, konteks);
        return 1;
    }
    /* Status pasang/lepas dari PackageInstaller. */
    status = -999;
    {
        jmethodID id = metode_dari(
            env, "android/content/Intent", "getIntExtra",
            "(Ljava/lang/String;I)I");
        jobject kunci = jni_teks(
            env, "android.content.pm.extra.STATUS");
        if (id && kunci) {
            FnCallIntMethod panggil =
                (FnCallIntMethod)hp_fn(env, 49);
            if (panggil)
                status = panggil(env, intent, id, kunci, -999);
            jni_ada_eksepsi(env);
        }
        jni_hapus_lokal(env, kunci);
    }
    if (status == -999) return 1;
    if (status == -1 /* STATUS_PENDING_USER_ACTION */) {
        jobject konfirmasi = hp_obj_teks(
            env, intent, "android/content/Intent",
            "getParcelableExtra",
            "(Ljava/lang/String;)Landroid/os/Parcelable;",
            "android.intent.extra.INTENT");
        char pesan[384];
        snprintf(pesan, sizeof(pesan),
                 "%s %s: menunggu persetujuan di layar sistem",
                 strcmp(aksi, "lepas") == 0 ? "Menghapus"
                                            : "Memasang",
                 nama[0] ? nama : paket);
        toko_atur_status(pesan);
        toko_umumkan_nanti(pesan);
        jadwalkan_sinkron(env);
        if (konfirmasi) {
            hp_int_int(env, konfirmasi,
                       "android/content/Intent", "addFlags",
                       "(I)Landroid/content/Intent;",
                       0x10000000, NULL);
            hp_void_obj(env, konteks,
                        "android/content/Context",
                        "startActivity",
                        "(Landroid/content/Intent;)V",
                        konfirmasi);
            jni_hapus_lokal(env, konfirmasi);
        }
        return 1;
    }
    {
        char pesan[512], pesan_sistem[256];
        jobject nilai = hp_obj_teks(
            env, intent, "android/content/Intent",
            "getStringExtra",
            "(Ljava/lang/String;)Ljava/lang/String;",
            "android.content.pm.extra.STATUS_MESSAGE");
        pesan_sistem[0] = '\0';
        if (nilai) {
            baca_teks_java(env, nilai, pesan_sistem,
                           sizeof(pesan_sistem));
            jni_hapus_lokal(env, nilai);
        }
        if (status == 0 /* STATUS_SUCCESS */) {
            if (strcmp(aksi, "lepas") == 0)
                snprintf(pesan, sizeof(pesan),
                         "%s selesai dihapus",
                         nama[0] ? nama : paket);
            else
                snprintf(pesan, sizeof(pesan),
                         "%s berhasil terpasang",
                         nama[0] ? nama : paket);
        } else {
            const char *sebab =
                status == 3 ? "dibatalkan pengguna" :
                status == 2 ? "diblokir sistem" :
                status == 5 ? "konflik tanda tangan berbeda" :
                status == 7 ? "tidak kompatibel dengan HP ini" :
                status == 4 ? "berkas APK tidak valid" :
                status == 6 ? "penyimpanan tidak cukup" :
                status == 8 ? "waktu pemasangan habis" :
                              "gagal";
            snprintf(pesan, sizeof(pesan), "%s %s %s. %s",
                     nama[0] ? nama : paket,
                     strcmp(aksi, "lepas") == 0
                         ? "gagal dihapus" : "gagal dipasang",
                     sebab, pesan_sistem);
        }
        toko_atur_status(pesan);
        toko_umumkan_nanti(pesan);
        jadwalkan_sinkron(env);
        app.perlu_gambar = 1;
        if (app.jendela && app.mode_dex) {
            kunci();
            gambar_ulang();
            lepas_kunci();
        }
    }
    return 1;
}

/* Pengiriman host toko dari host_nusantara(). */
static int toko_host_coba(const char *nama, NusValue *args,
                          int argc, NusValue *keluar) {
    if (strcmp(nama, "toko_versi_terpasang") == 0)
        *keluar = toko_host_versi(args, argc);
    else if (strcmp(nama, "toko_nama_versi") == 0)
        *keluar = toko_host_nama_versi(args, argc);
    else if (strcmp(nama, "toko_abi") == 0)
        *keluar = toko_host_abi(args, argc);
    else if (strcmp(nama, "toko_buka") == 0)
        *keluar = toko_host_buka(args, argc);
    else if (strcmp(nama, "toko_lepas") == 0)
        *keluar = toko_host_lepas(args, argc);
    else if (strcmp(nama, "toko_pasang") == 0)
        *keluar = toko_host_pasang(args, argc);
    else if (strcmp(nama, "toko_status") == 0)
        *keluar = toko_host_status(args, argc);
    else if (strcmp(nama, "toko_unduh") == 0)
        *keluar = toko_host_unduh(args, argc);
    else if (strcmp(nama, "toko_unduh_status") == 0)
        *keluar = toko_host_unduh_status(args, argc);
    else if (strcmp(nama, "toko_unduh_batal") == 0)
        *keluar = toko_host_unduh_batal(args, argc);
    else if (strcmp(nama, "toko_notifikasi") == 0)
        *keluar = toko_host_notifikasi(args, argc);
    else if (strcmp(nama, "toko_notifikasi_hapus") == 0)
        *keluar = toko_host_notifikasi_hapus(args, argc);
    else if (strcmp(nama, "toko_jadwal_periksa") == 0)
        *keluar = toko_host_jadwal_periksa(args, argc);
    else
        return 0;
    return 1;
}
#endif
