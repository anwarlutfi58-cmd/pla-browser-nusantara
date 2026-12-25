/* Runtime Android bahasa Nusantara — dari nol, tanpa Java, tanpa XML,
 * tanpa header NDK. Semua struktur/fungsi Android, JNI, pthread, dan
 * libc yang dibutuhkan dideklarasikan sendiri di berkas ini.
 *
 * Activity adalah android.app.NativeActivity (dideklarasikan oleh
 * manifest biner buatan alat pengemas; tidak ada kode Java kita).
 * Aplikasi equalizer ditulis dalam Nusantara (assets/equalizer.nbc)
 * dan dijalankan VM di vm.c. EQ bersifat GLOBAL: efek
 * android.media.audiofx.DynamicsProcessing pada sesi global (0)
 * dibuat dari kode native lewat JNI, sehingga mengatur pemutar
 * musik apa pun. Mesinnya DynamicsProcessing Pre-EQ yang jumlah
 * bandnya kita tentukan sendiri (12-32, mengikuti kolom), bukan
 * equalizer bawaan 5 band. Sebagian HP menolak efek sesi global;
 * kegagalan itu dikembalikan sebagai 0 ke Nusantara agar
 * ditampilkan.
 *
 * Mode bawaan sekarang DSP MURNI (prioritas pengguna): kelas
 * MainActivity/LayananTangkap hasil generator DEX sendiri
 * (alat/buat_dex.py) membuka jalur tangkap suara pemutar lain
 * (MediaProjection + AudioPlaybackCapture), suara diproses mesin
 * biquad buatan kita (dsp.c, real-time), lalu dimainkan lagi lewat
 * AudioTrack aliran aksesibilitas sambil volume musik asli
 * diredam. Mode Seketika (DynamicsProcessing) adalah bawaan dan
 * sejak v12 dijaga foreground service mediaPlayback (LayananEq)
 * agar tidak mati saat aplikasi ditutup dari recents.
 * Jalur NativeActivity lama tetap utuh untuk APK v1.
 */

#include "vm.h"
#include "dsp.h"
#include "font5x7.h"
#include "parameter_seketika.h"

/* ---------- deklarasi libc/libm/liblog ---------- */
typedef __SIZE_TYPE__ nus_size_t;
void *malloc(nus_size_t ukuran);
void free(void *p);
void *memcpy(void *tujuan, const void *sumber, nus_size_t n);
void *memset(void *tujuan, int nilai, nus_size_t n);
nus_size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, nus_size_t n);
char *strstr(const char *a, const char *b);
int snprintf(char *buf, nus_size_t ukuran, const char *format, ...);
double floor(double x);
double sqrt(double x);
double log(double x);
double pow(double x, double y);
double exp(double x);
int __android_log_print(int prioritas, const char *tag,
                        const char *format, ...);
#define LOG_INFO 4
#define LOG_ERROR 6
#define TAG "Nusantara"
#define LOGI(...) __android_log_print(LOG_INFO, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(LOG_ERROR, TAG, __VA_ARGS__)

/* ---------- deklarasi pthread (penyimpanan buram 128 byte) ---------- */
typedef unsigned long pthread_t;
int pthread_create(pthread_t *utas, const void *atribut,
                   void *(*mulai)(void *), void *arg);
int pthread_join(pthread_t utas, void **hasil);
pthread_t pthread_self(void);
int pthread_equal(pthread_t a, pthread_t b);
int pthread_mutex_init(void *mutex, const void *atribut);
int pthread_mutex_lock(void *mutex);
int pthread_mutex_unlock(void *mutex);
int pthread_mutex_destroy(void *mutex);
int pthread_mutexattr_init(void *atribut);
int pthread_mutexattr_settype(void *atribut, int jenis);
int pthread_mutexattr_destroy(void *atribut);
struct timespec;
int nanosleep(const struct timespec *minta, struct timespec *sisa);

struct timespec { long tv_sec; long tv_nsec; };
int clock_gettime(int jam, struct timespec *waktu);

/* ---------- deklarasi Android native ---------- */
typedef struct ANativeWindow ANativeWindow;
typedef struct AInputQueue AInputQueue;
typedef struct ALooper ALooper;
typedef struct AInputEvent AInputEvent;
typedef struct AAssetManager AAssetManager;
typedef struct AAsset AAsset;
typedef struct ANativeActivity ANativeActivity;

typedef struct {
    int width;
    int height;
    int stride;
    int format;
    void *bits;
    unsigned int reserved[6];
} ANativeWindow_Buffer;

void ANativeWindow_acquire(ANativeWindow *jendela);
void ANativeWindow_release(ANativeWindow *jendela);
int ANativeWindow_setBuffersGeometry(ANativeWindow *jendela,
                                     int lebar, int tinggi, int format);
int ANativeWindow_lock(ANativeWindow *jendela,
                       ANativeWindow_Buffer *penyangga, void *batas);
int ANativeWindow_unlockAndPost(ANativeWindow *jendela);
int ANativeWindow_getWidth(ANativeWindow *jendela);
int ANativeWindow_getHeight(ANativeWindow *jendela);

AAsset *AAssetManager_open(AAssetManager *manajer, const char *nama,
                           int mode);
int AAsset_read(AAsset *aset, void *penyangga, nus_size_t jumlah);
long AAsset_getLength(AAsset *aset);
void AAsset_close(AAsset *aset);

/* Jembatan Surface/AssetManager Java -> native (libandroid). */
typedef struct JNIEnv JNIEnv;
ANativeWindow *ANativeWindow_fromSurface(JNIEnv *env, void *surface);
AAssetManager *AAssetManager_fromJava(JNIEnv *env, void *asset_manager);

ALooper *ALooper_prepare(int pilihan);
int ALooper_pollOnce(int batas_ms, int *fd, int *peristiwa, void **data);
void ALooper_wake(ALooper *looper);
void AInputQueue_attachLooper(AInputQueue *antrean, ALooper *looper,
                              int ident, void *callback, void *data);
void AInputQueue_detachLooper(AInputQueue *antrean);
int AInputQueue_getEvent(AInputQueue *antrean, AInputEvent **peristiwa);
int AInputQueue_preDispatchEvent(AInputQueue *antrean,
                                 AInputEvent *peristiwa);
void AInputQueue_finishEvent(AInputQueue *antrean,
                             AInputEvent *peristiwa, int ditangani);
int AInputEvent_getType(const AInputEvent *peristiwa);
int AMotionEvent_getAction(const AInputEvent *peristiwa);
float AMotionEvent_getX(const AInputEvent *peristiwa, unsigned long indeks);
float AMotionEvent_getY(const AInputEvent *peristiwa, unsigned long indeks);

/* JNI: JavaVM dan JNIEnv adalah penunjuk ke tabel fungsi.
 * Indeks tabel mengikuti spesifikasi JNI. */
typedef struct JavaVM JavaVM;
typedef void *jobject;
typedef void *jclass;
typedef void *jmethodID;
typedef void *jarray;

struct ANativeActivityCallbacks {
    void (*onStart)(ANativeActivity *aktivitas);
    void (*onResume)(ANativeActivity *aktivitas);
    void *(*onSaveInstanceState)(ANativeActivity *aktivitas,
                                 nus_size_t *ukuran);
    void (*onPause)(ANativeActivity *aktivitas);
    void (*onStop)(ANativeActivity *aktivitas);
    void (*onDestroy)(ANativeActivity *aktivitas);
    void (*onWindowFocusChanged)(ANativeActivity *aktivitas, int fokus);
    void (*onNativeWindowCreated)(ANativeActivity *aktivitas,
                                  ANativeWindow *jendela);
    void (*onNativeWindowResized)(ANativeActivity *aktivitas,
                                  ANativeWindow *jendela);
    void (*onNativeWindowRedrawNeeded)(ANativeActivity *aktivitas,
                                       ANativeWindow *jendela);
    void (*onNativeWindowDestroyed)(ANativeActivity *aktivitas,
                                    ANativeWindow *jendela);
    void (*onInputQueueCreated)(ANativeActivity *aktivitas,
                                AInputQueue *antrean);
    void (*onInputQueueDestroyed)(ANativeActivity *aktivitas,
                                  AInputQueue *antrean);
    void (*onContentRectChanged)(ANativeActivity *aktivitas,
                                 const void *persegi);
    void (*onConfigurationChanged)(ANativeActivity *aktivitas);
    void (*onLowMemory)(ANativeActivity *aktivitas);
};

struct ANativeActivity {
    struct ANativeActivityCallbacks *callbacks;
    JavaVM *vm;
    JNIEnv *env;
    jobject clazz;
    const char *internalDataPath;
    const char *externalDataPath;
    int sdkVersion;
    void *instance;
    AAssetManager *assetManager;
    const char *obbPath;
};

/* ---------- keadaan aplikasi ---------- */
#define BAND_MAKS 64

/* Elemen UI untuk lapisan Button/EditText asli (TalkBack).
 * Nusantara mendaftarkannya tiap gambar() lewat
 * catat_tombol/catat_kolom; native menyinkronkannya ke 10 Button
 * dan 32 EditText Android asli yang transparan di atas gambar.
 * Pohon aksesibilitas virtual v6 tidak dijelajahi TalkBack di HP
 * pengguna (geser kanan/kiri mentok seperti dinding), jadi v7
 * tidak memakainya lagi. */
#define ELEMEN_MAKS 64
#define TOMBOL_MAKS 64 /* slot elemen berurutan Button/EditText */
#define ELEMEN_TOMBOL 0
#define ELEMEN_KOLOM 1
typedef struct {
    int jenis;                   /* ELEMEN_TOMBOL / ELEMEN_KOLOM */
    int indeks;                  /* indeks band untuk kolom */
    int x, y, lebar, tinggi;     /* batas dalam piksel tampilan */
    int nilai;
    char label[512];
    char isi[1024]; /* isi kolom teks (Nama Preset) */
} ElemenAkses;

typedef struct {
    ANativeActivity *aktivitas;
    JavaVM *java_vm;
    JNIEnv *jni;                 /* hanya utas peristiwa */
    NusVM *vm;
    int vm_siap;
    char pesan_galat[200];
    int utama_sudah;

    union { double sejajar; char data[128]; } mutex_simpan;
    ANativeWindow *jendela;
    AInputQueue *antrean;
    int antrean_terpasang;
    ALooper *looper;
    pthread_t utas;
    int utas_jalan;
    int berhenti;
    int perlu_gambar;
    volatile int frame_terposting; /* frame pertama berhasil diposting */
    int utas_gambar_awal_jalan;

    /* penyangga gambar aktif selama gambar() */
    unsigned int *piksel;
    int lebar;
    int tinggi;
    int langkah;                 /* stride dalam piksel */
    int sedang_menggambar;

    /* nilai kolom Nusantara terakhir */
    int eq_jumlah;
    double eq_frekuensi[BAND_MAKS];
    double eq_nilai[BAND_MAKS];

    /* objek DynamicsProcessing global lewat JNI */
    jobject eq_objek;            /* rujukan global */
    jobject bassboost_objek;     /* BassBoost sesi global */
    jobject loudness_objek;      /* LoudnessEnhancer sesi global */
    jobject virtualizer_objek;   /* Virtualizer sesi global */
    jobject gema_objek;          /* PresetReverb global */
    jobject gema_objek_sesi;     /* PresetReverb sesi pemutar */
    int gema_sesi_pemutar;       /* sesi audio pemutar terakhir */
    double bass_kekuatan_ui;     /* 0..100 dari Nusantara */
    int bass_ekor_ui;
    /* Crossover Channel A=kiri, B=kanan (v43), sendiri-sendiri */
    double crossover_ui[2][4];
    double crossover_titik_ui[2][4];
    double crossover_kemiringan_ui[2];
    double potong_bawah_ui;      /* high-pass Hz, 0=mati */
    double potong_atas_ui;       /* low-pass Hz, 0=mati */
    int komp_nyala_ui;
    double komp_ambang_ui, komp_rasio_ui, komp_serang_ui;
    double komp_lepas_ui, komp_penguat_ui;
    int komp_lutut_lembut_ui;
    double mixer_kiri_ui, mixer_kanan_ui, mixer_seimbang_ui;
    int gema_nyala_ui;
    double gema_waktu_ui, gema_campuran_ui;
    int gema_status; /* 0 mati, 1 aktif terpasang, 2 ditolak HP */
    double mixer_lmh_ui[2][3];   /* Low/Mid/High normal 50 */
    int mixer_lmh_siap;
    int mixer_kanal_status; /* 0 belum, 1 per kanal aktif, 2 ditolak HP */
    /* Equalizer per channel Mixer (v28). */
    int channel_eq_aktif[2];
    int channel_eq_jumlah[2];
    double channel_eq_frekuensi[2][BAND_MAKS];
    double channel_eq_nilai[2][BAND_MAKS];
    int eq_menyala;
    int eq_band_dibuat;          /* jumlah band Pre-EQ efek saat ini */
    int eq_kanal;                /* jumlah kanal efek saat ini */
    jclass eq_kelas;             /* rujukan global DynamicsProcessing */
    jclass eqband_kelas;         /* rujukan global EqBand */
    jmethodID mid_eqband_ctor;
    jmethodID mid_set_all;
    jmethodID mid_set_band;
    jmethodID mid_set_enabled;
    jmethodID mid_release;

    /* --- mode DSP murni (jalur tangkap, MainActivity DEX) --- */
    int mode_dex;                /* 1 = MainActivity, 0 = NativeActivity */
    int paket_media;             /* 0 = id.pla.equalizer (PlaEqualizer),
                                  * 1 = id.pla.media (PlaMedia, v3) */
    char paket_jalur[80];        /* jalur kelas paket aktif,
                                  * mis. id/pla/ujitoko; ditentukan
                                  * dari kelas MainActivity */
    jobject aktivitas_java;      /* rujukan global MainActivity */
    jobject layanan_java;        /* rujukan global LayananTangkap */
    jobject layanan_eq_java;     /* rujukan global LayananEq */
    int eq_layanan_diminta;      /* startForegroundService terkirim */
    int eq_layanan_aktif;        /* startForeground mediaPlayback ok */
    jobject tampilan_java;       /* SurfaceView gambar kita */
    jobject akar_java;           /* FrameLayout akar */
    jobject tombol_java[TOMBOL_MAKS];   /* Button asli transparan */
    jobject keterangan_java[TOMBOL_MAKS]; /* TextView keterangan
                                           * kolom, perhentian
                                           * TalkBack tersendiri */
    jobject kolom_java[TOMBOL_MAKS];    /* EditText asli per slot */
    jobject pendengar_sentuh;
    jobject pendengar_permukaan;
    jobject pendengar_klik;
    jobject pendengar_isi;
    jobject pendengar_fokus;     /* OnFocusChangeListener kolom */
    jobject pendengar_sinkron;   /* Runnable sinkronisasi UI */
    int tunda_aksi;              /* aksi izin yang dijadwalkan */
    ElemenAkses elemen[ELEMEN_MAKS];
    int jumlah_elemen;
    ElemenAkses elemen_baru[ELEMEN_MAKS];
    int jumlah_elemen_baru;
    char status_akses[640];
    /* salinan terakhir yang sudah disinkronkan ke view asli */
    ElemenAkses sinkron_tombol[TOMBOL_MAKS];
    int sinkron_tombol_valid[TOMBOL_MAKS];
    ElemenAkses sinkron_kolom[TOMBOL_MAKS];
    int sinkron_kolom_valid[TOMBOL_MAKS];
    int sedang_sinkron;          /* penjaga callback balik */
    int mengisi_programatik;     /* setText dari native, bukan
                                  * ketikan bos: TextWatcher
                                  * tidak boleh menerapkannya */
    int sinkron_tertunda;        /* Runnable sudah di-post */
    pthread_t utas_ui;
    int utas_ui_ada;
    int sdk;                     /* Build.VERSION.SDK_INT, 0 = belum tahu */
    NusDspEq dsp;
    int dsp_siap;
    /* keadaan: 0 mati, 1 tunggu izin rekam, 2 tunggu persetujuan
     * proyeksi, 3 tunggu layanan, 4 menyala */
    volatile int dsp_keadaan;
    int dsp_kode_hasil;
    jobject dsp_data_izin;       /* Intent hasil persetujuan */
    jobject dsp_proyeksi;        /* MediaProjection */
    jobject dsp_pendengar_proyeksi;
    jobject dsp_rekam;           /* AudioRecord tangkap */
    jobject dsp_putar;           /* AudioTrack keluaran */
    jobject dsp_penyangga;       /* ByteBuffer tangkap PCM16 */
    jobject dsp_penyangga_putar; /* ByteBuffer hasil PCM16 */
    short *dsp_putar_pcm;       /* PCM16 langsung dari ByteBuffer */
    float *dsp_sampel;           /* float hasil konversi PCM16 */
    short *dsp_pcm;              /* PCM16 langsung dari ByteBuffer */
    volatile int dsp_suara_tertangkap;
    char eksepsi_terakhir[180];  /* sebab JNI terakhir, untuk status */
    char sebab_gagal[240];       /* sebab persis kegagalan DSP */
    int dsp_laju;                /* laju aliran DSP yang berhasil */
    int dsp_penyangga_byte;
    pthread_t utas_audio;
    int utas_audio_jalan;
    volatile int berhenti_audio;
    int volume_asli;             /* STREAM_MUSIC sebelum diredam */
    int volume_diredam;
    int volume_musik_maks;
    int volume_target;           /* keinginan bos, skala musik */
    int volume_jaga_indeks;      /* selalu 0: musik diredam penuh */
    int volume_musik_jaga_terakhir; /* musik terakhir dilihat
                                     * penjaga latar (v34) */
    int volume_akses_asli;       /* STREAM_ACCESSIBILITY semula */
    int volume_akses_maks;
    int volume_akses_indeks;     /* indeks keluaran DSP kini */
    double volume_gain_db;       /* gain kompensasi DSP kini */
    double volume_gain_dasar;    /* gain kompensasi tanpa Volume DSP */
    int volume_dsp_persen;       /* kolom Volume DSP 0-200, normal 100 (v35) */
    int volume_redam_terverifikasi; /* musik terbukti di indeks jaga */
    volatile int volume_status_tertunda;
    char volume_status[200];     /* status kuning dari utas audio */
    int mode_terakhir;           /* 0 Seketika, 1 DSP Murni */
    char preset_nama[96];        /* preset aktif untuk notifikasi */
    char preset_kelompok[64];    /* kelompok preset aktif */
    char cerdas_keterangan[128]; /* genre Mesin Cerdas */
    jobject visualizer_cerdas;   /* Visualizer global Mesin Cerdas */
    double cerdas_ciri[11];       /* ciri terakhir */
    double cerdas_waktu_analisis;/* ms monotonic terakhir */
    double cerdas_energi_rata;
    double cerdas_rendah_sebelum;
    double cerdas_pukulan_terakhir;
    double cerdas_jarak_pukulan[8];
    int cerdas_jarak_jumlah;
    int cerdas_jarak_posisi;
    int cerdas_status;          /* 0 ok, 1 butuh izin, 2 Visualizer gagal */
    int cerdas_izin_diminta;    /* requestPermissions sekali per nyala */
    int cerdas_visualizer_gagal;/* jangan coba ulang sampai dimatikan */
    int notifikasi_mati_ada;     /* notifikasi mati sedang tampil */
    int panel_sesi;              /* EXTRA_AUDIO_SESSION pemutar */
    char panel_paket[128];       /* EXTRA_PACKAGE_NAME pemutar */
    volatile int panel_status_tertunda;
} Aplikasi;

static Aplikasi app;
static int app_sudah_diinisialisasi;

static void kunci(void) { pthread_mutex_lock(app.mutex_simpan.data); }
static void lepas_kunci(void) { pthread_mutex_unlock(app.mutex_simpan.data); }

/* ---------- JNI pembantu ---------- */
/* Indeks JNINativeInterface yang dipakai (spesifikasi JNI):
 * 6 FindClass, 15 ExceptionOccurred, 17 ExceptionClear,
 * 21 NewGlobalRef, 22 DeleteGlobalRef, 23 DeleteLocalRef,
 * 28 NewObject, 31 GetObjectClass, 33 GetMethodID,
 * 34 CallObjectMethod, 37 CallBooleanMethod, 46 CallShortMethod,
 * 49 CallIntMethod, 55 CallFloatMethod, 58 CallDoubleMethod,
 * 61 CallVoidMethod,
 * 113 GetStaticMethodID, 114 CallStaticObjectMethod,
 * 129 CallStaticIntMethod,
 * 144 GetStaticFieldID, 150 GetStaticIntField, 167 NewStringUTF,
 * 171 GetArrayLength, 172 NewObjectArray, 174 SetObjectArrayElement,
 * 215 RegisterNatives, 219 GetJavaVM, 230 GetDirectBufferAddress.
 * Indeks JNIInvokeInterface: 4 AttachCurrentThread,
 * 5 DetachCurrentThread, 6 GetEnv. */
static void **tabel_jni(JNIEnv *env) { return *(void ***)env; }
static void **tabel_vm(JavaVM *vm) { return *(void ***)vm; }

typedef jclass (*FnFindClass)(JNIEnv *, const char *);
typedef jobject (*FnExceptionOccurred)(JNIEnv *);
typedef void (*FnExceptionClear)(JNIEnv *);
typedef jobject (*FnNewGlobalRef)(JNIEnv *, jobject);
typedef void (*FnDeleteRef)(JNIEnv *, jobject);
typedef jobject (*FnNewObject)(JNIEnv *, jclass, jmethodID, ...);
typedef jmethodID (*FnGetMethodID)(JNIEnv *, jclass, const char *,
                                   const char *);
typedef jobject (*FnCallObjectMethod)(JNIEnv *, jobject, jmethodID, ...);
typedef short (*FnCallShortMethod)(JNIEnv *, jobject, jmethodID, ...);
typedef int (*FnCallIntMethod)(JNIEnv *, jobject, jmethodID, ...);
typedef void (*FnCallVoidMethod)(JNIEnv *, jobject, jmethodID, ...);
typedef int (*FnGetArrayLength)(JNIEnv *, jarray);
typedef void (*FnGetShortArrayRegion)(JNIEnv *, jarray, int, int, short *);
typedef unsigned char (*FnCallBooleanMethod)(JNIEnv *, jobject,
                                             jmethodID, ...);
typedef float (*FnCallFloatMethod)(JNIEnv *, jobject, jmethodID, ...);
typedef jclass (*FnGetObjectClass)(JNIEnv *, jobject);
typedef jmethodID (*FnGetStaticMethodID)(JNIEnv *, jclass, const char *,
                                         const char *);
typedef jobject (*FnCallStaticObjectMethod)(JNIEnv *, jclass,
                                            jmethodID, ...);
typedef void *(*FnGetStaticFieldID)(JNIEnv *, jclass, const char *,
                                    const char *);
typedef int (*FnGetStaticIntField)(JNIEnv *, jclass, void *);
typedef jobject (*FnNewStringUTF)(JNIEnv *, const char *);
typedef jarray (*FnNewObjectArray)(JNIEnv *, int, jclass, jobject);
typedef void (*FnSetObjectArrayElement)(JNIEnv *, jarray, int, jobject);
typedef int (*FnRegisterNatives)(JNIEnv *, jclass, const void *, int);
typedef void *(*FnGetDirectBufferAddress)(JNIEnv *, jobject);

typedef struct {
    const char *nama;
    const char *tanda;
    void *fungsi;
} MetodeNative;

/* JNIEnv milik utas yang sedang berjalan. app.jni TIDAK boleh dipakai
 * lintas utas (JNIEnv bersifat per-utas; memakainya dari utas lain
 * bisa crash). Utas yang belum terpasang ke JVM mendapat NULL dan
 * jalur JNI dilewati dengan aman. */
static JNIEnv *jni_env_utas(void) {
    typedef int (*FnGetEnv)(JavaVM *, JNIEnv **, int);
    FnGetEnv get_env;
    JNIEnv *env = NULL;
    if (!app.java_vm) return NULL;
    get_env = (FnGetEnv)tabel_vm(app.java_vm)[6];
    if (get_env(app.java_vm, &env, 0x00010006) != 0) return NULL;
    return env;
}

static int jni_ada_eksepsi(JNIEnv *env) {
    static int sedang_mencatat;
    if (!env) return 0;
    FnExceptionOccurred occurred =
        (FnExceptionOccurred)tabel_jni(env)[15];
    FnExceptionClear clear = (FnExceptionClear)tabel_jni(env)[17];
    FnDeleteRef delete_local = (FnDeleteRef)tabel_jni(env)[23];
    jobject eksepsi = occurred(env);
    if (eksepsi) {
        /* v27: sebab eksepsi TIDAK lagi dibuang diam-diam.
         * Nama kelas + pesan disimpan untuk baris status kuning
         * dan log, supaya kegagalan DSP menyebut sebabnya,
         * bukan hanya tahapnya. Eksepsi dibersihkan DULU agar
         * panggilan pencatatan sah. */
        clear(env);
        if (!sedang_mencatat) {
            typedef jclass (*FnGetObjectClass)(JNIEnv *, jobject);
            typedef const char *(*FnGetStringUTFChars)(JNIEnv *,
                                                       jobject,
                                                       unsigned char *);
            typedef void (*FnReleaseStringUTFChars)(JNIEnv *,
                                                    jobject,
                                                    const char *);
            FnGetObjectClass get_kelas =
                (FnGetObjectClass)tabel_jni(env)[31];
            FnGetStringUTFChars ambil =
                (FnGetStringUTFChars)tabel_jni(env)[169];
            FnReleaseStringUTFChars lepas =
                (FnReleaseStringUTFChars)tabel_jni(env)[170];
            FnGetMethodID get_metode =
                (FnGetMethodID)tabel_jni(env)[33];
            FnCallObjectMethod panggil =
                (FnCallObjectMethod)tabel_jni(env)[34];
            jclass kelas = get_kelas ? get_kelas(env, eksepsi) : NULL;
            jobject nama = NULL, pesan = NULL;
            const char *nama_c = NULL, *pesan_c = NULL;
            sedang_mencatat = 1;
            if (kelas && get_metode && panggil) {
                jmethodID id_nama = get_metode(
                    env, kelas, "getName", "()Ljava/lang/String;");
                if (id_nama && !occurred(env))
                    nama = panggil(env, kelas, id_nama);
                if (occurred(env)) clear(env);
            }
            if (get_metode && panggil) {
                jclass kelas_throw =
                    ((FnFindClass)tabel_jni(env)[6])(
                        env, "java/lang/Throwable");
                if (kelas_throw && !occurred(env)) {
                    jmethodID id_pesan = get_metode(
                        env, kelas_throw, "getMessage",
                        "()Ljava/lang/String;");
                    if (id_pesan && !occurred(env))
                        pesan = panggil(env, eksepsi, id_pesan);
                    delete_local(env, kelas_throw);
                }
                if (occurred(env)) clear(env);
            }
            if (nama && ambil) nama_c = ambil(env, nama, NULL);
            if (pesan && ambil) pesan_c = ambil(env, pesan, NULL);
            snprintf(app.eksepsi_terakhir,
                     sizeof(app.eksepsi_terakhir), "%s%s%s",
                     nama_c ? nama_c : "eksepsi Android",
                     pesan_c && pesan_c[0] ? ": " : "",
                     pesan_c ? pesan_c : "");
            LOGE("eksepsi JNI: %s", app.eksepsi_terakhir);
            if (nama_c && lepas) lepas(env, nama, nama_c);
            if (pesan_c && lepas) lepas(env, pesan, pesan_c);
            delete_local(env, nama);
            delete_local(env, pesan);
            delete_local(env, kelas);
            sedang_mencatat = 0;
        }
        delete_local(env, eksepsi);
        return 1;
    }
    return 0;
}

static jmethodID jni_metode(JNIEnv *env, jclass kelas, const char *nama,
                            const char *tanda) {
    FnGetMethodID get;
    jmethodID id;
    if (!env || !kelas) return NULL;
    get = (FnGetMethodID)tabel_jni(env)[33];
    id = get(env, kelas, nama, tanda);
    if (jni_ada_eksepsi(env)) return NULL;
    return id;
}

/* Kelas lokal (pemanggil menghapus rujukan lokalnya) atau NULL. */
static jclass jni_kelas(JNIEnv *env, const char *nama) {
    FnFindClass find;
    if (!env || !nama) return NULL;
    find = (FnFindClass)tabel_jni(env)[6];
    jclass kelas = find(env, nama);
    if (jni_ada_eksepsi(env) || !kelas) return NULL;
    return kelas;
}
static jobject jni_teks(JNIEnv *env, const char *teks) {
    FnNewStringUTF buat;
    if (!env || !teks) return NULL;
    buat = (FnNewStringUTF)tabel_jni(env)[167];
    jobject hasil = buat(env, teks);
    if (jni_ada_eksepsi(env) || !hasil) return NULL;
    return hasil;
}
static void jni_hapus_lokal(JNIEnv *env, jobject objek) {
    if (env && objek) {
        FnDeleteRef hapus = (FnDeleteRef)tabel_jni(env)[23];
        hapus(env, objek);
    }
}
static jobject jni_jadikan_global(JNIEnv *env, jobject objek) {
    FnNewGlobalRef buat;
    if (!env || !objek) return NULL;
    buat = (FnNewGlobalRef)tabel_jni(env)[21];
    jobject hasil = objek ? buat(env, objek) : NULL;
    if (jni_ada_eksepsi(env)) return NULL;
    return hasil;
}
static void jni_hapus_global(JNIEnv *env, jobject *objek) {
    if (env && *objek) {
        FnDeleteRef hapus = (FnDeleteRef)tabel_jni(env)[22];
        hapus(env, *objek);
    }
    *objek = NULL;
}
/* Panggil metode objek tanpa argumen / argumen sederhana. */
static jobject jni_panggil_objek(JNIEnv *env, jobject objek,
                                 const char *kelas_nama,
                                 const char *nama, const char *tanda) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID id;
    jobject hasil;
    FnCallObjectMethod panggil;
    if (!env || !objek || !kelas) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    id = jni_metode(env, kelas, nama, tanda);
    jni_hapus_lokal(env, kelas);
    if (!id) return NULL;
    panggil = (FnCallObjectMethod)tabel_jni(env)[34];
    hasil = panggil(env, objek, id);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}

/* ---------- EQ global: DynamicsProcessing Pre-EQ ---------- */
/* Kelas/metode JNI yang dipakai (semua dari kode native):
 *   android/media/audiofx/DynamicsProcessing
 *     <init>(II)V
 *     <init>(IILandroid/media/audiofx/DynamicsProcessing$Config;)V
 *     getChannelCount()I
 *     setPreEqBandAllChannelsTo(ILandroid/media/audiofx/DynamicsProcessing$EqBand;)V
 *     setPreEqBandByChannelIndex(IILandroid/media/audiofx/DynamicsProcessing$EqBand;)V
 *     (nama resmi; "setPreEqBand" TIDAK ada di DynamicsProcessing,
 *      memakainya membuat metode null lalu jatuh ke semua kanal)
 *     setEnabled(Z)I, release()V   (warisan AudioEffect)
 *   android/media/audiofx/DynamicsProcessing$Config$Builder
 *     <init>(IIZIZIZIZ)V, build()Landroid/media/audiofx/DynamicsProcessing$Config;
 *   android/media/audiofx/DynamicsProcessing$EqBand
 *     <init>(ZFF)V  (enabled, cutoffFrequency Hz, gain dB)
 * Varian 0 = VARIANT_FAVOR_FREQUENCY_RESOLUTION.
 * Sesi audio 0 = keluaran global, mengatur pemutar musik apa pun. */

static int eq_nyalakan(void);
static void eq_terapkan(void);
static jmethodID metode_dari(JNIEnv *env, const char *kelas_nama,
                             const char *nama, const char *tanda);
static void lepas_efek_opsional(JNIEnv *env, jobject *objek);
static jobject visualizer_buat(JNIEnv *env);
static void visualizer_lepas(JNIEnv *env, jobject *objek);
static int cerdas_aktif_keterangan(const char *teks);
static void panggil_void(JNIEnv *env, jobject objek,
                         const char *kelas, const char *nama,
                         const char *tanda);

static int eq_siapkan_kelas(void) {
    JNIEnv *env = jni_env_utas();
    FnFindClass find;
    FnNewGlobalRef new_global;
    FnDeleteRef delete_local;
    jclass kelas;
    if (!env) return 0;
    if (app.eq_kelas && app.eqband_kelas) return 1;
    find = (FnFindClass)tabel_jni(env)[6];
    new_global = (FnNewGlobalRef)tabel_jni(env)[21];
    delete_local = (FnDeleteRef)tabel_jni(env)[23];

    kelas = find(env, "android/media/audiofx/DynamicsProcessing");
    if (jni_ada_eksepsi(env) || !kelas) {
        LOGE("kelas DynamicsProcessing tidak ditemukan");
        return 0;
    }
    app.eq_kelas = (jclass)new_global(env, kelas);
    delete_local(env, kelas);
    kelas = find(env, "android/media/audiofx/DynamicsProcessing$EqBand");
    if (jni_ada_eksepsi(env) || !kelas) {
        LOGE("kelas EqBand tidak ditemukan");
        return 0;
    }
    app.eqband_kelas = (jclass)new_global(env, kelas);
    delete_local(env, kelas);
    if (!app.eq_kelas || !app.eqband_kelas) return 0;

    app.mid_eqband_ctor = jni_metode(env, app.eqband_kelas,
                                     "<init>", "(ZFF)V");
    app.mid_set_all = jni_metode(
        env, app.eq_kelas, "setPreEqBandAllChannelsTo",
        "(ILandroid/media/audiofx/DynamicsProcessing$EqBand;)V");
    app.mid_set_band = jni_metode(
        env, app.eq_kelas, "setPreEqBandByChannelIndex",
        "(IILandroid/media/audiofx/DynamicsProcessing$EqBand;)V");
    app.mid_set_enabled = jni_metode(env, app.eq_kelas,
                                     "setEnabled", "(Z)I");
    app.mid_release = jni_metode(env, app.eq_kelas, "release", "()V");
    if (!app.mid_eqband_ctor || !app.mid_set_enabled || !app.mid_release)
        return 0;
    if (!app.mid_set_all && !app.mid_set_band) return 0;
    return 1;
}

static void eq_lepas_objek(void) {
    JNIEnv *env = jni_env_utas();
    if (env && app.eq_objek && eq_siapkan_kelas()) {
        FnCallIntMethod call_int = (FnCallIntMethod)tabel_jni(env)[49];
        FnCallVoidMethod call_void = (FnCallVoidMethod)tabel_jni(env)[61];
        FnDeleteRef delete_global = (FnDeleteRef)tabel_jni(env)[22];
        call_int(env, app.eq_objek, app.mid_set_enabled, 0);
        jni_ada_eksepsi(env);
        call_void(env, app.eq_objek, app.mid_release);
        jni_ada_eksepsi(env);
        delete_global(env, app.eq_objek);
    }
    app.eq_objek = NULL;
    app.eq_menyala = 0;
    app.eq_band_dibuat = 0;
    if (env) {
        lepas_efek_opsional(env, &app.bassboost_objek);
        lepas_efek_opsional(env, &app.loudness_objek);
        lepas_efek_opsional(env, &app.virtualizer_objek);
        lepas_efek_opsional(env, &app.gema_objek);
        lepas_efek_opsional(env, &app.gema_objek_sesi);
        visualizer_lepas(env, &app.visualizer_cerdas);
    }
}

/* Buat DynamicsProcessing Pre-EQ sejumlah band pada sesi global 0.
 * Mengembalikan rujukan lokal atau NULL bila ditolak. */
static jobject eq_buat(int jumlah_band, int kanal) {
    JNIEnv *env = jni_env_utas();
    FnFindClass find = (FnFindClass)tabel_jni(env)[6];
    FnNewObject new_object = (FnNewObject)tabel_jni(env)[28];
    FnDeleteRef delete_local = (FnDeleteRef)tabel_jni(env)[23];
    FnCallObjectMethod call_object =
        (FnCallObjectMethod)tabel_jni(env)[34];
    jclass kelas_builder;
    jmethodID ctor_builder, build, ctor_dp;
    jobject builder, config, objek;

    kelas_builder = find(
        env, "android/media/audiofx/DynamicsProcessing$Config$Builder");
    if (jni_ada_eksepsi(env) || !kelas_builder) return NULL;
    ctor_builder = jni_metode(env, kelas_builder, "<init>",
                              "(IIZIZIZIZ)V");
    build = jni_metode(env, kelas_builder, "build",
                       "()Landroid/media/audiofx/"
                       "DynamicsProcessing$Config;");
    ctor_dp = jni_metode(env, app.eq_kelas, "<init>",
                         "(IILandroid/media/audiofx/"
                         "DynamicsProcessing$Config;)V");
    if (!ctor_builder || !build || !ctor_dp) {
        delete_local(env, kelas_builder);
        return NULL;
    }
    /* varian 0, kanal, Pre-EQ ya + jumlah band, MBC ya 5 band
     * (crossover Sub/Low/Mid/peralihan/High Seketika),
     * Post-EQ tidak, limiter ya */
    builder = new_object(env, kelas_builder, ctor_builder,
                         0, kanal, 1, jumlah_band, 1, 5, 0, 0, 1);
    delete_local(env, kelas_builder);
    if (jni_ada_eksepsi(env) || !builder) {
        if (builder) delete_local(env, builder);
        return NULL;
    }
    config = call_object(env, builder, build);
    delete_local(env, builder);
    if (jni_ada_eksepsi(env) || !config) {
        if (config) delete_local(env, config);
        return NULL;
    }
    objek = new_object(env, app.eq_kelas, ctor_dp, 0, 0, config);
    delete_local(env, config);
    if (jni_ada_eksepsi(env) || !objek) {
        if (objek) delete_local(env, objek);
        return NULL;
    }
    return objek;
}

/* Tanyakan jumlah kanal bawaan perangkat lewat efek tanpa config. */
static int eq_kanal_bawaan(void) {
    JNIEnv *env = jni_env_utas();
    FnNewObject new_object = (FnNewObject)tabel_jni(env)[28];
    FnDeleteRef delete_local = (FnDeleteRef)tabel_jni(env)[23];
    FnCallIntMethod call_int = (FnCallIntMethod)tabel_jni(env)[49];
    FnCallVoidMethod call_void = (FnCallVoidMethod)tabel_jni(env)[61];
    jmethodID ctor = jni_metode(env, app.eq_kelas, "<init>", "(II)V");
    jmethodID get_kanal =
        jni_metode(env, app.eq_kelas, "getChannelCount", "()I");
    jobject sementara;
    int kanal = 0;
    if (!ctor || !get_kanal) return 0;
    sementara = new_object(env, app.eq_kelas, ctor, 0, 0);
    if (jni_ada_eksepsi(env) || !sementara) {
        if (sementara) delete_local(env, sementara);
        return 0;
    }
    kanal = call_int(env, sementara, get_kanal);
    if (jni_ada_eksepsi(env)) kanal = 0;
    call_void(env, sementara, app.mid_release);
    jni_ada_eksepsi(env);
    delete_local(env, sementara);
    return kanal;
}

/* Rantai efek Seketika (v15): DynamicsProcessing MBC 4 band
 * sebagai crossover + limiter, BassBoost untuk karakter bass
 * panjang, LoudnessEnhancer dan Virtualizer pendukung. Semua
 * sesi global 0, langsung menyala tanpa dialog. Tiap efek
 * opsional: penolakan HP dibersihkan dan dilewati, tidak crash.
 * Tanda tangan diperiksa javap android.jar 34:
 * MbcBand(ZFFFFFF FFFF), Limiter(ZZ IFFFFF),
 * setMbcBandAllChannelsTo(IL...MbcBand;)V,
 * setLimiterAllChannelsTo(IL...Limiter;)V,
 * BassBoost(II) setStrength(S)V getStrengthSupported()Z,
 * LoudnessEnhancer(I) setTargetGain(I)V,
 * Virtualizer(II) setStrength(S)V, AudioEffect.setEnabled(Z)I. */
static jobject buat_efek_opsional(JNIEnv *env, const char *kelas_nama,
                                  const char *tanda_ctor, int a, int b,
                                  int dua_argumen) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID ctor;
    jobject objek = NULL;
    FnNewObject buat;
    if (!kelas) return NULL;
    ctor = jni_metode(env, kelas, "<init>", tanda_ctor);
    if (ctor) {
        buat = (FnNewObject)tabel_jni(env)[28];
        if (dua_argumen)
            objek = buat(env, kelas, ctor, a, b);
        else
            objek = buat(env, kelas, ctor, a);
        if (jni_ada_eksepsi(env)) {
            jni_hapus_lokal(env, objek);
            objek = NULL;
        }
    }
    jni_hapus_lokal(env, kelas);
    if (!objek) return NULL;
    {
        jmethodID id = metode_dari(env, "android/media/audiofx/AudioEffect",
                                   "setEnabled", "(Z)I");
        if (id) {
            FnCallIntMethod panggil =
                (FnCallIntMethod)tabel_jni(env)[49];
            panggil(env, objek, id, 1);
            jni_ada_eksepsi(env);
        }
    }
    return jni_jadikan_global(env, objek);
}
static void lepas_efek_opsional(JNIEnv *env, jobject *objek) {
    if (!env || !*objek) { *objek = NULL; return; }
    panggil_void(env, *objek, "android/media/audiofx/AudioEffect",
                 "release", "()V");
    jni_hapus_global(env, objek);
}
/* Visualizer BUKAN turunan AudioEffect (javap android.jar 34:
 * Visualizer extends Object, punya setEnabled/release sendiri).
 * v38 membuatnya lewat buat_efek_opsional yang memanggil
 * AudioEffect.setEnabled/release pada objek Visualizer: methodID
 * kelas lain pada objek itu tidak sah dan ART bisa menghentikan
 * aplikasi begitu Mesin Cerdas dinyalakan di HP bos. Di sini
 * semua panggilan memakai kelas Visualizer sendiri, urutan
 * resmi: buat -> setEnabled(false) -> setCaptureSize(512) ->
 * setEnabled(true), tiap hasil/eksepsi diperiksa, gagal aman. */
static int visualizer_panggil_int(JNIEnv *env, jobject objek,
                                  const char *nama,
                                  const char *tanda, int argumen,
                                  int ada_argumen) {
    jmethodID id = metode_dari(
        env, "android/media/audiofx/Visualizer", nama, tanda);
    FnCallIntMethod panggil;
    int hasil;
    if (!id || !objek) return -1;
    panggil = (FnCallIntMethod)tabel_jni(env)[49];
    hasil = ada_argumen ? panggil(env, objek, id, argumen)
                        : panggil(env, objek, id);
    if (jni_ada_eksepsi(env)) return -1;
    return hasil;
}
static jobject visualizer_buat(JNIEnv *env) {
    jclass kelas = jni_kelas(env, "android/media/audiofx/Visualizer");
    jmethodID ctor;
    jobject objek = NULL, global;
    FnNewObject buat;
    if (!env || !kelas) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    ctor = jni_metode(env, kelas, "<init>", "(I)V");
    if (ctor) {
        buat = (FnNewObject)tabel_jni(env)[28];
        objek = buat(env, kelas, ctor, 0);
        if (jni_ada_eksepsi(env)) {
            jni_hapus_lokal(env, objek);
            objek = NULL;
        }
    }
    jni_hapus_lokal(env, kelas);
    if (!objek) return NULL;
    /* setCaptureSize hanya sah saat Visualizer mati; ukuran
     * array getFft wajib sama dengan capture size (512). */
    if (visualizer_panggil_int(env, objek, "setEnabled", "(Z)I",
                               0, 1) != 0 ||
        visualizer_panggil_int(env, objek, "setCaptureSize",
                               "(I)I", 512, 1) != 0 ||
        visualizer_panggil_int(env, objek, "setEnabled", "(Z)I",
                               1, 1) != 0) {
        (void)visualizer_panggil_int(env, objek, "setEnabled",
                                     "(Z)I", 0, 1);
        {
            jmethodID id_lepas = metode_dari(
                env, "android/media/audiofx/Visualizer",
                "release", "()V");
            if (id_lepas) {
                FnCallVoidMethod panggil_lepas =
                    (FnCallVoidMethod)tabel_jni(env)[61];
                panggil_lepas(env, objek, id_lepas);
                jni_ada_eksepsi(env);
            }
        }
        jni_hapus_lokal(env, objek);
        return NULL;
    }
    global = jni_jadikan_global(env, objek);
    jni_hapus_lokal(env, objek);
    if (!global) return NULL;
    return global;
}
static void visualizer_lepas(JNIEnv *env, jobject *objek) {
    jmethodID id;
    FnCallVoidMethod panggil;
    if (!env || !objek || !*objek) {
        if (objek) *objek = NULL;
        return;
    }
    (void)visualizer_panggil_int(env, *objek, "setEnabled",
                                 "(Z)I", 0, 1);
    id = metode_dari(env, "android/media/audiofx/Visualizer",
                     "release", "()V");
    if (id) {
        panggil = (FnCallVoidMethod)tabel_jni(env)[61];
        panggil(env, *objek, id);
        jni_ada_eksepsi(env);
    }
    jni_hapus_global(env, objek);
}
static int cerdas_aktif_keterangan(const char *teks) {
    return teks &&
        (strncmp(teks, "Mesin Cerdas menyala", 20) == 0 ||
         strncmp(teks, "Mesin Cerdas: ", 14) == 0);
}
/* Gema langsung tanpa DSP (v38): EnvironmentalReverb
 * Android sesi global 0, setelan rancangan kita karakter
 * mixer digital (ruang kecil, pantulan pendek, campuran
 * sedang, HF pantulan diredam). Mesinnya Android, bukan
 * buatan kita; dinyatakan jujur di menu/README. */
static int gema_set_short(JNIEnv *env, const char *nama, int nilai) {
    jmethodID id = metode_dari(
        env, "android/media/audiofx/EnvironmentalReverb",
        nama, "(S)V");
    FnCallVoidMethod panggil;
    if (!id || !app.gema_objek) return 0;
    panggil = (FnCallVoidMethod)tabel_jni(env)[61];
    panggil(env, app.gema_objek, id, nilai);
    return !jni_ada_eksepsi(env);
}
static int gema_set_int(JNIEnv *env, const char *nama, int nilai) {
    jmethodID id = metode_dari(
        env, "android/media/audiofx/EnvironmentalReverb",
        nama, "(I)V");
    FnCallVoidMethod panggil;
    if (!id || !app.gema_objek) return 0;
    panggil = (FnCallVoidMethod)tabel_jni(env)[61];
    panggil(env, app.gema_objek, id, nilai);
    return !jni_ada_eksepsi(env);
}
/* Preset gema dari waktu/campuran bos: ruang kecil rapi
 * mixer digital untuk waktu pendek, ruang sedang untuk
 * waktu lebih panjang. PRESET_SMALLROOM=1,
 * PRESET_MEDIUMROOM=2, PRESET_LARGEROOM=3 (resmi Android). */
static int gema_preset_pilihan(double waktu, double campuran) {
    if (campuran <= 0) return 0;
    if (waktu <= 220.0) return 1;
    if (waktu <= 500.0) return 2;
    return 3;
}
static int gema_pasang_preset(JNIEnv *env, jobject *objek,
                              int sesi, int preset) {
    jmethodID id;
    FnCallVoidMethod panggil_void;
    FnCallIntMethod panggil_int;
    FnCallBooleanMethod panggil_bool;
    typedef short (*FnCallShortMethod)(JNIEnv *, jobject,
                                       jmethodID, ...);
    FnCallShortMethod panggil_short;
    if (!*objek)
        *objek = buat_efek_opsional(
            env, "android/media/audiofx/PresetReverb",
            "(II)V", 1000, sesi, 1);
    if (!*objek) return 0;
    panggil_void = (FnCallVoidMethod)tabel_jni(env)[61];
    panggil_int = (FnCallIntMethod)tabel_jni(env)[49];
    panggil_bool = (FnCallBooleanMethod)tabel_jni(env)[37];
    panggil_short = (FnCallShortMethod)tabel_jni(env)[46];
    id = metode_dari(env, "android/media/audiofx/PresetReverb",
                     "setPreset", "(S)V");
    if (!id) return 0;
    panggil_void(env, *objek, id, preset);
    if (jni_ada_eksepsi(env)) return 0;
    id = metode_dari(env, "android/media/audiofx/AudioEffect",
                     "setEnabled", "(Z)I");
    if (!id || panggil_int(env, *objek, id, 1) != 0 ||
        jni_ada_eksepsi(env))
        return 0;
    id = metode_dari(env, "android/media/audiofx/AudioEffect",
                     "hasControl", "()Z");
    if (!id || !panggil_bool(env, *objek, id) ||
        jni_ada_eksepsi(env))
        return 0;
    id = metode_dari(env, "android/media/audiofx/PresetReverb",
                     "getPreset", "()S");
    if (!id || panggil_short(env, *objek, id) != preset ||
        jni_ada_eksepsi(env))
        return 0;
    return 1;
}
static void gema_terapkan(void) {
    JNIEnv *env = jni_env_utas();
    double waktu, campuran;
    int preset, ok_global, ok_sesi = 0;
    if (!env) return;
    if (!app.gema_nyala_ui) {
        lepas_efek_opsional(env, &app.gema_objek);
        lepas_efek_opsional(env, &app.gema_objek_sesi);
        app.gema_status = 0;
        return;
    }
    waktu = app.gema_waktu_ui > 0 ? app.gema_waktu_ui : 150.0;
    campuran = app.gema_campuran_ui;
    preset = gema_preset_pilihan(waktu, campuran);
    /* v40: EnvironmentalReverb dan PresetReverb sama-sama
     * efek auxiliary resmi Android: pemutar harus
     * mengarahkan kiriman auxiliary-nya ke efek ini.
     * Sesi global 0 saja tidak terdengar di pemutar bos.
     * Karena itu PresetReverb dipasang di sesi global DAN
     * di sesi audio pemutar yang diumumkan lewat
     * ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION / panel
     * efek; status jujur membedakan keduanya. */
    ok_global = gema_pasang_preset(env, &app.gema_objek, 0,
                                   preset);
    if (!ok_global) lepas_efek_opsional(env, &app.gema_objek);
    if (app.gema_sesi_pemutar > 0) {
        ok_sesi = gema_pasang_preset(env, &app.gema_objek_sesi,
                                     app.gema_sesi_pemutar,
                                     preset);
        if (!ok_sesi)
            lepas_efek_opsional(env, &app.gema_objek_sesi);
    }
    /* 1 = terpasang di sesi pemutar, 3 = terpasang global
     * menunggu pemutar mengarahkan gema, 2 = ditolak HP. */
    app.gema_status = ok_sesi ? 1 : ok_global ? 3 : 2;
    LOGI("gema preset %d global %d sesi %d status %d", preset,
         ok_global, app.gema_sesi_pemutar, app.gema_status);
}

static void eq_terapkan_rantai(void) {
    JNIEnv *env = jni_env_utas();
    int i;
    if (!env || !app.eq_objek || !app.eq_menyala) return;
    /* MBC: postGain tiap jalur = crossover + dorongan bass
     * panjang pada Sub/Low mengikuti kekuatan & ekor. */
    {
        jclass kelas = jni_kelas(
            env, "android/media/audiofx/DynamicsProcessing$MbcBand");
        jmethodID ctor = kelas ? jni_metode(
            env, kelas, "<init>", "(ZFFFFFFFFFF)V") : NULL;
        /* Per kanal resmi: Channel A hanya kiri, B hanya
         * kanan. Tanpa fallback AllChannels/rata-rata. */
        jmethodID set = metode_dari(
            env, "android/media/audiofx/DynamicsProcessing",
            "setMbcBandByChannelIndex",
            "(IILandroid/media/audiofx/DynamicsProcessing$MbcBand;)V");
        if (kelas && ctor && set) {
            FnNewObject buat = (FnNewObject)tabel_jni(env)[28];
            FnCallVoidMethod panggil =
                (FnCallVoidMethod)tabel_jni(env)[61];
            int kanal_xo;
            int jumlah_kanal_xo = app.eq_kanal >= 2 ? 2 : 1;
            for (kanal_xo = 0; kanal_xo < jumlah_kanal_xo;
                 kanal_xo++)
            for (i = 0; i < 5; i++) {
                /* Rantai bersih v18: MBC hanya menjadi crossover
                 * gain. Bila crossover datar dan Bass Panjang
                 * mati, band MBC dimatikan (bypass) sehingga
                 * tidak ada kompresi sama sekali. Bila aktif,
                 * rasio 1,0 (tanpa kompresi) untuk crossover;
                 * Sub/Low rasio 1,2 sangat lembut hanya saat
                 * Bass Panjang dinyalakan pengguna. */
                double titik_ui[4];
                double db;
                double dorong = 0.0;
                {
                    int j;
                    for (j = 0; j < 4; j++)
                        titik_ui[j] = app.crossover_titik_ui[kanal_xo][j] > 0
                            ? app.crossover_titik_ui[kanal_xo][j]
                            : pla_crossover_titik_bawaan(j);
                }
                db = pla_crossover_gain_band_db(
                    app.crossover_ui[kanal_xo], titik_ui,
                    app.crossover_kemiringan_ui[kanal_xo] > 0
                        ? app.crossover_kemiringan_ui[kanal_xo]
                        : 12.0, i);
                /* Keempat band MBC enabled bersama atau mati
                 * bersama: band mati = daerahnya dibisukan
                 * (dokumentasi Android), bukan bypass. */
                int aktif = pla_mbc_tahap_aktif(app.crossover_ui[kanal_xo],
                                                app.bass_kekuatan_ui);
                jobject band;
                dorong = pla_dorong_bass_db(i, app.bass_kekuatan_ui);
                {
                    double serang = PLA_MBC_ATTACK_MS;
                    double lepas = i < 2
                        ? pla_mbc_release_bass_ms(app.bass_ekor_ui)
                        : PLA_MBC_RELEASE_MID_HIGH_MS;
                    double rasio = pla_mbc_rasio(
                        i, app.bass_kekuatan_ui);
                    double ambang = PLA_MBC_AMBANG_DB;
                    double lutut = PLA_MBC_KNEE_DB;
                    double penguat = 0.0;
                    if (app.komp_nyala_ui) {
                        aktif = 1;
                        serang = app.komp_serang_ui;
                        lepas = app.komp_lepas_ui;
                        if (i < 2 && pla_mbc_release_bass_ms(
                                app.bass_ekor_ui) > lepas &&
                            app.bass_kekuatan_ui > 0.0)
                            lepas = pla_mbc_release_bass_ms(
                                app.bass_ekor_ui);
                        rasio = app.komp_rasio_ui;
                        ambang = app.komp_ambang_ui;
                        lutut = pla_kompresor_lutut_db(
                            app.komp_lutut_lembut_ui);
                        penguat = app.komp_penguat_ui;
                    }
                    band = buat(env, kelas, ctor, aktif,
                                pla_crossover_batas_hz(titik_ui, i),
                                serang, lepas, rasio, ambang,
                                lutut, PLA_MBC_NOISE_GATE_DB,
                                1.0, 0.0, db + dorong + penguat);
                }
                if (jni_ada_eksepsi(env) || !band) {
                    jni_hapus_lokal(env, band);
                    break;
                }
                panggil(env, app.eq_objek, set, kanal_xo, i, band);
                jni_hapus_lokal(env, band);
                if (jni_ada_eksepsi(env)) break;
            }
        }
        jni_hapus_lokal(env, kelas);
    }
    /* Limiter bersih di ujung rantai. */
    {
        jclass kelas = jni_kelas(
            env, "android/media/audiofx/DynamicsProcessing$Limiter");
        jmethodID ctor = kelas ? jni_metode(
            env, kelas, "<init>", "(ZZIFFFFF)V") : NULL;
        jmethodID set = metode_dari(
            env, "android/media/audiofx/DynamicsProcessing",
            "setLimiterAllChannelsTo",
            "(Landroid/media/audiofx/DynamicsProcessing$Limiter;)V");
        if (kelas && ctor && set) {
            FnNewObject buat = (FnNewObject)tabel_jni(env)[28];
            FnCallVoidMethod panggil =
                (FnCallVoidMethod)tabel_jni(env)[61];
            /* Limiter hanya pengaman puncak (v18): ambang
             * -1,0 dB, rasio 20, attack 1 ms, release 80 ms,
             * tanpa postGain. Di bawah ambang tidak bekerja. */
            jobject limiter = buat(env, kelas, ctor, 1, 1, 0,
                                   PLA_LIMITER_ATTACK_MS,
                                   PLA_LIMITER_RELEASE_MS,
                                   PLA_LIMITER_RASIO,
                                   PLA_LIMITER_AMBANG_DB,
                                   PLA_LIMITER_POST_GAIN_DB);
            if (!jni_ada_eksepsi(env) && limiter) {
                panggil(env, app.eq_objek, set, limiter);
                jni_ada_eksepsi(env);
            }
            jni_hapus_lokal(env, limiter);
        }
        jni_hapus_lokal(env, kelas);
    }
    /* BassBoost hanya dibuat/dinyalakan bila pengguna
     * menyalakan Bass Panjang; bawaan 0 berarti tidak ada
     * efek bass tambahan sama sekali (v18). */
    if (app.bass_kekuatan_ui <= 0.0)
        lepas_efek_opsional(env, &app.bassboost_objek);
    if (app.bass_kekuatan_ui > 0.0 && !app.bassboost_objek)
        app.bassboost_objek = buat_efek_opsional(
            env, "android/media/audiofx/BassBoost", "(II)V", 0, 0, 1);
    if (app.bassboost_objek) {
        jmethodID id = metode_dari(
            env, "android/media/audiofx/BassBoost", "setStrength",
            "(S)V");
        if (id) {
            FnCallVoidMethod panggil =
                (FnCallVoidMethod)tabel_jni(env)[61];
            /* Kekuatan BassBoost sangat lembut: maks 90 dari 1000. */
            panggil(env, app.bassboost_objek, id,
                    pla_bassboost_strength(app.bass_kekuatan_ui));
            if (jni_ada_eksepsi(env))
                lepas_efek_opsional(env, &app.bassboost_objek);
        }
    }
    /* Virtualizer dan LoudnessEnhancer DIMATIKAN secara
     * bawaan (v16): keduanya mengaburkan citra stereo dan
     * menaikkan gain tanpa kendali, merusak kejernihan.
     * Equalizer profesional membiarkannya mati. */
    lepas_efek_opsional(env, &app.loudness_objek);
    lepas_efek_opsional(env, &app.virtualizer_objek);
    gema_terapkan();
}

static int eq_nyalakan(void) {
    JNIEnv *env = jni_env_utas();
    FnNewGlobalRef new_global;
    FnDeleteRef delete_local;
    FnCallIntMethod call_int;
    jobject objek;
    int jumlah = app.eq_jumlah > 0 ? app.eq_jumlah : 16;
    int kanal = 2;

    if (!env || !eq_siapkan_kelas()) return 0;
    if (app.eq_objek && app.eq_band_dibuat == jumlah) {
        call_int = (FnCallIntMethod)tabel_jni(env)[49];
        if (call_int(env, app.eq_objek, app.mid_set_enabled, 1) != 0 ||
            jni_ada_eksepsi(env))
            return 0;
        app.eq_menyala = 1;
        eq_terapkan();
        return 1;
    }
    if (app.eq_objek) eq_lepas_objek(); /* jumlah band berubah */

    objek = eq_buat(jumlah, kanal);
    if (!objek) {
        int kanal_bawaan = eq_kanal_bawaan();
        if (kanal_bawaan > 0 && kanal_bawaan != kanal) {
            kanal = kanal_bawaan;
            objek = eq_buat(jumlah, kanal);
        }
    }
    if (!objek) {
        LOGE("DynamicsProcessing sesi global ditolak perangkat");
        return 0;
    }
    call_int = (FnCallIntMethod)tabel_jni(env)[49];
    delete_local = (FnDeleteRef)tabel_jni(env)[23];
    new_global = (FnNewGlobalRef)tabel_jni(env)[21];
    if (call_int(env, objek, app.mid_set_enabled, 1) != 0 ||
        jni_ada_eksepsi(env)) {
        FnCallVoidMethod call_void =
            (FnCallVoidMethod)tabel_jni(env)[61];
        call_void(env, objek, app.mid_release);
        jni_ada_eksepsi(env);
        delete_local(env, objek);
        LOGE("setEnabled DynamicsProcessing ditolak");
        return 0;
    }
    /* Jumlah kanal sebenarnya dari mesin efek (v41):
     * konstruktor DynamicsProcessing menimpa channelCount
     * config dengan mChannelCount mesin, jadi jangan percaya
     * angka config yang diminta. Baca getChannelCount(). */
    {
        jmethodID id_kanal = jni_metode(env, app.eq_kelas,
                                        "getChannelCount", "()I");
        if (id_kanal) {
            int nyata = call_int(env, objek, id_kanal);
            if (!jni_ada_eksepsi(env) && nyata >= 1)
                kanal = nyata;
        }
    }
    app.eq_objek = new_global(env, objek);
    delete_local(env, objek);
    if (!app.eq_objek) return 0;
    app.eq_band_dibuat = jumlah;
    app.eq_kanal = kanal;
    app.eq_menyala = 1;
    LOGI("EQ global DynamicsProcessing menyala: %d band Pre-EQ, "
         "%d kanal", jumlah, kanal);
    eq_terapkan();
    return 1;
}

/* Terapkan tiap kolom Nusantara sebagai satu band Pre-EQ sungguhan:
 * EqBand(enabled, cutoffFrequency=frekuensi kolom, gain dB).
 * Nilai kolom adalah dB -20..+20, 0 dB datar (v38,
 * keterangan tetap "20 Hz : 0 dB" persis gambar bos). */
static void eq_terapkan(void) {
    JNIEnv *env = jni_env_utas();
    FnNewObject new_object;
    FnDeleteRef delete_local;
    FnCallVoidMethod call_void;
    int i, kanal;

    if (!env || !app.eq_objek || !app.eq_menyala) return;
    if (app.eq_jumlah != app.eq_band_dibuat) {
        /* jumlah band berubah: buat ulang efeknya */
        eq_nyalakan();
        return;
    }
    if (!eq_siapkan_kelas()) return;
    new_object = (FnNewObject)tabel_jni(env)[28];
    delete_local = (FnDeleteRef)tabel_jni(env)[23];
    call_void = (FnCallVoidMethod)tabel_jni(env)[61];

    /* TANPA penurunan preamp/headroom (keluhan bos: volume
     * dinaikkan malah pelan). Frekuensi sudah diatur bos;
     * menaikkan Volume 100->150->200 harus benar-benar lebih
     * besar dan daerah lain tetap. inputGain = gain Mixer
     * murni per kanal; limiter hanya pengaman puncak. */
    {
        jmethodID id_gain = metode_dari(
            env, "android/media/audiofx/DynamicsProcessing",
            "setInputGainAllChannelsTo", "(F)V");
        jmethodID id_gain_kanal = metode_dari(
            env, "android/media/audiofx/DynamicsProcessing",
            "setInputGainbyChannel", "(IF)V");
        if (id_gain_kanal && app.eq_kanal >= 1) {
            double vol[2] = {app.mixer_kiri_ui,
                             app.mixer_kanan_ui};
            int kanal;
            for (kanal = 0; kanal < app.eq_kanal &&
                            kanal < 2; kanal++) {
                call_void(env, app.eq_objek, id_gain_kanal,
                          kanal,
                          pla_mixer_gain_db(
                              vol[kanal],
                              app.mixer_seimbang_ui, kanal));
                jni_ada_eksepsi(env);
            }
        } else if (id_gain) {
            call_void(env, app.eq_objek, id_gain, 0.0);
            jni_ada_eksepsi(env);
        }
    }
    /* Gain dasar tiap band (EQ utama + potong frekuensi),
     * sama untuk kedua channel. Low/Mid/High dan EQ channel
     * ditambahkan HANYA ke channelnya lewat metode resmi
     * setPreEqBandByChannelIndex (v41). Akar v40: nama metode
     * salah "setPreEqBand" tidak ada di DynamicsProcessing,
     * metode null, lalu jatuh ke setPreEqBandAllChannelsTo
     * dengan Low/Mid/High dirata-rata sehingga kedua channel
     * ikut berubah. Fallback rata-rata itu dihapus: bila
     * per kanal ditolak/mono, hanya EQ utama yang diterapkan
     * ke semua kanal dan status jujur dicatat, channel lain
     * tidak diubah oleh Low/Mid/High channel ini. */
    {
        double db_dasar[64];
        int per_kanal = app.mid_set_band && app.eq_kanal >= 2;
        app.mixer_kanal_status = per_kanal ? 1 : 2;
        for (i = 0; i < app.eq_jumlah && i < 64; i++) {
            double db = pla_gain_kolom_db(app.eq_nilai[i]);
            double db_kiri = i > 0
                ? pla_gain_kolom_db(app.eq_nilai[i - 1]) : db;
            double db_kanan = i + 1 < app.eq_jumlah
                ? pla_gain_kolom_db(app.eq_nilai[i + 1]) : db;
            db = db * 0.6 + db_kiri * 0.2 + db_kanan * 0.2;
            db += pla_potong_frekuensi_db(
                app.eq_frekuensi[i], app.potong_bawah_ui,
                app.potong_atas_ui,
                app.crossover_kemiringan_ui[0] > 0
                    ? app.crossover_kemiringan_ui[0] : 12.0);
            db_dasar[i] = db;
        }
        if (per_kanal) {
            for (i = 0; i < app.eq_jumlah; i++) {
                for (kanal = 0; kanal < app.eq_kanal; kanal++) {
                    double db_kanal = db_dasar[i];
                    jobject band;
                    if (kanal < 2) {
                        db_kanal += pla_low_mid_high_db(
                            app.eq_frekuensi[i],
                            app.mixer_lmh_siap
                                ? app.mixer_lmh_ui[kanal][0] : 50.0,
                            app.mixer_lmh_siap
                                ? app.mixer_lmh_ui[kanal][1] : 50.0,
                            app.mixer_lmh_siap
                                ? app.mixer_lmh_ui[kanal][2] : 50.0);
                        if (app.channel_eq_aktif[kanal] &&
                            app.channel_eq_jumlah[kanal] > 0) {
                            int cj = app.channel_eq_jumlah[kanal];
                            if (cj == 1 || app.eq_jumlah <= 1) {
                                db_kanal += pla_gain_kolom_db(
                                    app.channel_eq_nilai[kanal][0]);
                            } else {
                                double posisi = (double)i *
                                    (cj - 1) / (app.eq_jumlah - 1);
                                int bawah = (int)posisi;
                                int atas = bawah + 1;
                                double sisa = posisi - bawah;
                                if (atas > cj - 1) atas = cj - 1;
                                db_kanal += pla_gain_kolom_db(
                                    app.channel_eq_nilai[kanal][bawah] *
                                        (1.0 - sisa) +
                                    app.channel_eq_nilai[kanal][atas] *
                                        sisa);
                            }
                        }
                    }
                    if (db_kanal < -24.0) db_kanal = -24.0;
                    if (db_kanal > 24.0) db_kanal = 24.0;
                    band = new_object(env, app.eqband_kelas,
                                      app.mid_eqband_ctor, 1,
                                      app.eq_frekuensi[i], db_kanal);
                    if (jni_ada_eksepsi(env) || !band) {
                        if (band) delete_local(env, band);
                        app.mixer_kanal_status = 2;
                        goto semua_kanal;
                    }
                    call_void(env, app.eq_objek, app.mid_set_band,
                              kanal, i, band);
                    delete_local(env, band);
                    if (jni_ada_eksepsi(env)) {
                        /* Per kanal ditolak HP: timpa lagi hanya
                         * EQ utama ke semua kanal, jangan biarkan
                         * Low/Mid/High mengubah channel lain. */
                        app.mixer_kanal_status = 2;
                        goto semua_kanal;
                    }
                }
            }
            goto rantai;
        }
    semua_kanal:
        if (app.mid_set_all) {
            for (i = 0; i < app.eq_jumlah; i++) {
                jobject band = new_object(
                    env, app.eqband_kelas, app.mid_eqband_ctor, 1,
                    app.eq_frekuensi[i], db_dasar[i]);
                if (jni_ada_eksepsi(env) || !band) {
                    if (band) delete_local(env, band);
                    return;
                }
                call_void(env, app.eq_objek, app.mid_set_all,
                          i, band);
                delete_local(env, band);
                if (jni_ada_eksepsi(env)) return;
            }
        }
    }
rantai:
    eq_terapkan_rantai();
}


/* ---------- mode DSP murni: tangkap -> DSP kita -> putar lagi ---------- */
/* Alur (Android 10+, tanpa Java/XML; kelas DEX hasil generator
 * sendiri hanya jembatan):
 *   dsp_murni_nyalakan() dari Nusantara (utas UI MainActivity)
 *   -> izin RECORD_AUDIO -> dialog MediaProjection
 *   -> LayananTangkap foreground service (tipe mediaProjection)
 *   -> getMediaProjection -> AudioPlaybackCaptureConfiguration
 *      (usage MEDIA/GAME/UNKNOWN) -> AudioRecord 48 kHz stereo float
 *   -> utas audio: baca blok kecil, nus_dsp_proses() (biquad kita,
 *      real-time), tulis AudioTrack aksesibilitas PCM16
 *      (jalur v30 terbukti bunyi; v32 media float sunyi)
 *   -> musik diredam penuh, gain digital mengompensasi
 *      kurva dB, tombol volume ke aliran aksesibilitas.
 *      Volume target + aksesibilitas dipulihkan saat mati.
 * Semua kegagalan membersihkan keadaan dan mengembalikan 0 /
 * memperbarui status Nusantara (menyala=0, ditolak=1). */

typedef int (*FnCallStaticIntMethod)(JNIEnv *, jclass, jmethodID, ...);
typedef void (*FnGetIntArrayRegion)(JNIEnv *, jarray, int, int, int *);

#define DSP_MATI 0
#define DSP_TUNGGU_IZIN_REKAM 1
#define DSP_TUNGGU_PROYEKSI 2
#define DSP_TUNGGU_LAYANAN 3
#define DSP_MENYALA 4
#define DSP_TUNGGU_IZIN_NOTIF 5
#define KODE_IZIN_REKAM 4101
#define KODE_IZIN_PROYEKSI 4102
#define KODE_IZIN_NOTIF 4104
/* Aksi yang ditunda sesaat sesudah pengumuman tahap, agar
 * TalkBack sempat membacakan tahapnya sebelum dialog sistem
 * mengambil alih layar. */
#define TUNDA_TIDAK_ADA 0
#define TUNDA_IZIN_REKAM 1
#define TUNDA_IZIN_NOTIF 2
#define TUNDA_PROYEKSI 3
#define TUNDA_LAYANAN_EQ 4
#define TUNDA_CERDAS 5
#define ID_NOTIFIKASI 4103
#define ID_NOTIFIKASI_EQ 4105
#define ALIRAN_MUSIK 3 /* AudioManager.STREAM_MUSIC */
#define ALIRAN_AKSES 10 /* AudioManager.STREAM_ACCESSIBILITY */
#define SESUAIKAN_BISU (-100) /* AudioManager.ADJUST_MUTE */
#define SESUAIKAN_BUNYI 100 /* AudioManager.ADJUST_UNMUTE */
#define SESUAIKAN_TETAP 0 /* AudioManager.ADJUST_SAME */
#define BENDERA_TAMPIL_PANEL 1 /* AudioManager.FLAG_SHOW_UI */
#define KODE_TOMBOL_VOLUME_NAIK 24 /* KeyEvent.KEYCODE_VOLUME_UP */
#define KODE_TOMBOL_VOLUME_TURUN 25 /* KeyEvent.KEYCODE_VOLUME_DOWN */

static int gambar_ulang(void);
static void dsp_bersihkan(JNIEnv *env, int hentikan_layanan);
static int izin_diberikan(JNIEnv *env, const char *izin_nama);
static int eq_layanan_mulai(JNIEnv *env);
static void eq_layanan_hentikan(JNIEnv *env);
static void eq_matikan_total(void);
static void eq_perbarui_notifikasi(JNIEnv *env);
static void umumkan(JNIEnv *env, const char *teks);
static void umumkan_tahap(JNIEnv *env, const char *teks);
static int dsp_minta_proyeksi(JNIEnv *env);
static void jadwalkan_sinkron(JNIEnv *env);
static int seketika_nyalakan(void);
static int jadwalkan_tunda(JNIEnv *env, int aksi);
static int dsp_minta_izin_satu(JNIEnv *env, const char *izin,
                               int kode, int keadaan, int aksi_tunda,
                               const char *tahap);

/* Pengumuman tahap alur Nyalakan (v9): singkat, satu per langkah,
 * diumumkan SEBELUM dialog sistem langkah itu dibuka (dengan jeda
 * singkat lewat Handler) agar pengguna TalkBack bisa melaporkan
 * tahap terakhir yang terdengar bila aplikasi terhenti. Penjelasan
 * panjang soal "bagikan layar" tetap ada di keterangan status
 * aksesibilitas (equalizer.nus), tidak diumumkan menimpa dialog. */
static const char *TAHAP_IZIN_SUARA = "Meminta izin suara";
static const char *TAHAP_IZIN_NOTIF = "Meminta izin notifikasi";
static const char *TAHAP_DIALOG_LAYAR =
    "Membuka dialog bagikan layar";
static const char *TAHAP_IZIN_DITERIMA =
    "Izin diterima, menyalakan DSP";
/* Tahap kecil sesudah izin diterima (v10): crash v9 terjadi
 * sesudah "Izin diterima" dan sebelum "DSP Murni menyala",
 * jadi tiap langkah layanan/penangkapan diumumkan sebelum
 * dijalankan. Tahap terakhir yang terdengar menunjuk langkah
 * persisnya. Pengumuman lewat view akar aktivitas (proses dan
 * utas utama yang sama dengan layanan), jadi sampai ke
 * TalkBack walau dipanggil dari LayananTangkap. */
static const char *TAHAP_MULAI_LAYANAN = "Memulai layanan";
static const char *TAHAP_AMBIL_PROYEKSI = "Mengambil izin proyeksi";
static const char *TAHAP_DAFTAR_PENANGKAP = "Mendaftarkan penangkap";
static const char *TAHAP_SIAP_PENANGKAP = "Menyiapkan penangkap suara";
static const char *TAHAP_SIAP_PEMUTAR = "Menyiapkan pemutar hasil";
static const char *TAHAP_MULAI_ALIRAN = "Memulai aliran suara";
static const char *PESAN_GAGAL_DSP =
    "Gagal menyalakan DSP Murni, coba mode Seketika";
static const char *PESAN_GAGAL_SEKETIKA =
    "Gagal menyalakan Seketika";
/* Tahap menyalakan Seketika (v13): v12 crash di HP pengguna
 * begitu Nyalakan ditekan, sesudah layanan latar LayananEq
 * ditambahkan. Tiap langkah diumumkan SEBELUM dijalankan agar
 * tahap terakhir yang terdengar menunjuk langkah persisnya.
 * "Memulai layanan latar" diberi jeda ~1 detik (PendengarTunda)
 * agar TalkBack sempat membacakannya sebelum
 * startForegroundService benar-benar dipanggil. */
static const char *TAHAP_SEKETIKA_MULAI = "Menyalakan Seketika";
static const char *TAHAP_SEKETIKA_EFEK = "Membuat efek suara";
static const char *TAHAP_SEKETIKA_LAYANAN = "Memulai layanan latar";
static const char *TAHAP_SEKETIKA_LAYANAN_JALAN = "Layanan latar jalan";
static const char *TAHAP_SEKETIKA_MENYALA = "Seketika menyala";
static const char *PESAN_SEKETIKA_TANPA_LATAR =
    "Seketika menyala, latar belakang tidak aktif";

static jmethodID metode_dari(JNIEnv *env, const char *kelas_nama,
                             const char *nama, const char *tanda) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID id;
    if (!kelas) return NULL;
    id = jni_metode(env, kelas, nama, tanda);
    jni_hapus_lokal(env, kelas);
    return id;
}

static int sdk_versi(JNIEnv *env) {
    jclass kelas;
    FnGetStaticFieldID get_field;
    FnGetStaticIntField get_int;
    void *field;
    if (app.sdk > 0) return app.sdk;
    kelas = jni_kelas(env, "android/os/Build$VERSION");
    if (!kelas) return 0;
    get_field = (FnGetStaticFieldID)tabel_jni(env)[144];
    get_int = (FnGetStaticIntField)tabel_jni(env)[150];
    field = get_field(env, kelas, "SDK_INT", "I");
    if (jni_ada_eksepsi(env) || !field) {
        jni_hapus_lokal(env, kelas);
        return 0;
    }
    app.sdk = get_int(env, kelas, field);
    if (jni_ada_eksepsi(env)) app.sdk = 0;
    jni_hapus_lokal(env, kelas);
    return app.sdk;
}

static jobject layanan_sistem(JNIEnv *env, jobject konteks,
                              const char *nama) {
    jmethodID id = metode_dari(env, "android/content/Context",
                               "getSystemService",
                               "(Ljava/lang/String;)Ljava/lang/Object;");
    jobject nama_java, hasil;
    FnCallObjectMethod panggil;
    if (!id || !konteks) return NULL;
    nama_java = jni_teks(env, nama);
    if (!nama_java) return NULL;
    panggil = (FnCallObjectMethod)tabel_jni(env)[34];
    hasil = panggil(env, konteks, id, nama_java);
    jni_hapus_lokal(env, nama_java);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}

/* Perbarui variabel status Nusantara dan gambar ulang bila bisa.
 * Hanya dipanggil dari utas UI/layanan (utas utama Android). */
static void dsp_perbarui_status(int menyala, int ditolak) {
    if (app.vm_siap && app.vm) {
        nus_vm_atur_global_angka(app.vm, "menyala", menyala);
        nus_vm_atur_global_angka(app.vm, "ditolak", ditolak);
    }
    if (app.jendela && app.mode_dex) {
        kunci();
        gambar_ulang();
        lepas_kunci();
    }
}

/* --- Volume hasil DSP Murni (v33) ---
 * Regresi v32: keluaran USAGE_MEDIA PCM float + excludeUid +
 * indeks jaga membuat DSP sunyi total di HP bos dan gema
 * tidak keluar. V33 kembali ke jalur v30 yang terbukti
 * bunyi satu suara: keluaran USAGE_ASSISTANCE_ACCESSIBILITY
 * PCM16, musik diredam penuh terverifikasi. Pelan v30 dan
 * volume jatuh ke nol v31 diperbaiki tanpa MediaSession:
 * indeks aksesibilitas proporsional + gain digital
 * kompensasi kurva dB, tombol volume ke aliran
 * aksesibilitas langsung. */
static int am_int(JNIEnv *env, jobject manajer, const char *nama,
                  int aliran, int *hasil) {
    jmethodID id = metode_dari(env, "android/media/AudioManager",
                               nama, "(I)I");
    FnCallIntMethod panggil;
    if (!id || !manajer || !hasil) return 0;
    panggil = (FnCallIntMethod)tabel_jni(env)[49];
    *hasil = panggil(env, manajer, id, aliran);
    return !jni_ada_eksepsi(env);
}
static int am_bool(JNIEnv *env, jobject manajer, const char *nama,
                   int aliran, int *hasil) {
    jmethodID id = metode_dari(env, "android/media/AudioManager",
                               nama, "(I)Z");
    FnCallBooleanMethod panggil;
    if (!id || !manajer || !hasil) return 0;
    panggil = (FnCallBooleanMethod)tabel_jni(env)[37];
    *hasil = panggil(env, manajer, id, aliran) ? 1 : 0;
    return !jni_ada_eksepsi(env);
}
static void am_void3(JNIEnv *env, jobject manajer, const char *nama,
                     int a, int b, int c) {
    jmethodID id = metode_dari(env, "android/media/AudioManager",
                               nama, "(III)V");
    FnCallVoidMethod panggil;
    if (!id || !manajer) return;
    panggil = (FnCallVoidMethod)tabel_jni(env)[61];
    panggil(env, manajer, id, a, b, c);
    jni_ada_eksepsi(env);
}
/* 1 bila musik terbukti diredam penuh (indeks 0). */
static int musik_di_jaga(JNIEnv *env, jobject manajer) {
    int volume = -1;
    return am_int(env, manajer, "getStreamVolume", ALIRAN_MUSIK,
                  &volume) && volume == app.volume_jaga_indeks;
}
static int jepit_volume(int nilai, int bawah, int atas) {
    if (nilai < bawah) return bawah;
    if (nilai > atas) return atas;
    return nilai;
}
static void atur_aliran_tombol_volume(JNIEnv *env, int aliran) {
    jmethodID id;
    FnCallVoidMethod panggil;
    if (!env || !app.aktivitas_java) return;
    id = metode_dari(env, "android/app/Activity",
                     "setVolumeControlStream", "(I)V");
    if (!id) return;
    panggil = (FnCallVoidMethod)tabel_jni(env)[61];
    panggil(env, app.aktivitas_java, id, aliran);
    jni_ada_eksepsi(env);
}
static void volume_status_gagal(JNIEnv *env, int volume_musik) {
    snprintf(app.volume_status, sizeof(app.volume_status),
             "DSP menyala, suara asli belum teredam penuh: "
             "volume musik %d", volume_musik);
    app.volume_status_tertunda = 1;
    app.perlu_gambar = 1;
    LOGE("%s", app.volume_status);
    /* Umumkan dari utas UI lewat Runnable sinkron. */
    jadwalkan_sinkron(env);
}

static void panggil_void(JNIEnv *env, jobject objek,
                         const char *kelas_nama, const char *nama,
                         const char *tanda);
static int panggil_int_status(JNIEnv *env, jobject objek,
                              const char *kelas_nama,
                              const char *nama, int *hasil);
/* dB resmi Android untuk indeks aliran pada jenis perangkat. */
static int am_db(JNIEnv *env, jobject manajer, int aliran,
                 int indeks, int perangkat, float *hasil) {
    jmethodID id = metode_dari(env, "android/media/AudioManager",
                               "getStreamVolumeDb", "(III)F");
    FnCallFloatMethod panggil;
    float db;
    if (!id || !manajer || !hasil) return 0;
    panggil = (FnCallFloatMethod)tabel_jni(env)[55];
    db = panggil(env, manajer, id, aliran, indeks, perangkat);
    if (jni_ada_eksepsi(env)) return 0;
    /* -inf = bisu, NaN = tidak diketahui: keduanya tidak sah
     * sebagai dasar kompensasi. */
    if (!(db > -120.0f && db < 30.0f)) return 0;
    *hasil = db;
    return 1;
}
/* Jenis perangkat keluaran AudioTrack hasil DSP (speaker,
 * headset, Bluetooth, USB...), agar kurva dB yang dibaca
 * sesuai perangkat yang benar-benar berbunyi. */
static int tipe_perangkat_keluaran(JNIEnv *env) {
    jobject perangkat;
    int tipe = 2; /* TYPE_BUILTIN_SPEAKER */
    if (!app.dsp_putar) return tipe;
    perangkat = jni_panggil_objek(
        env, app.dsp_putar, "android/media/AudioTrack",
        "getRoutedDevice", "()Landroid/media/AudioDeviceInfo;");
    if (perangkat) {
        int hasil = 0;
        if (panggil_int_status(env, perangkat,
                               "android/media/AudioDeviceInfo",
                               "getType", &hasil) && hasil > 0)
            tipe = hasil;
        jni_hapus_lokal(env, perangkat);
    }
    return tipe;
}
/* dB perkiraan bila getStreamVolumeDb tidak terbaca:
 * kurva umum indeks maksimum 0 dB, indeks 1 sekitar -45 dB. */
static double db_perkiraan(int indeks) {
    if (indeks <= 0 || app.volume_musik_maks <= 0) return -60.0;
    return -48.0 + 48.0 * (double)indeks /
           (double)app.volume_musik_maks;
}
static double db_indeks(JNIEnv *env, jobject manajer, int aliran,
                        int indeks, int perangkat) {
    float db = 0.0f;
    if (indeks > 0 && am_db(env, manajer, aliran, indeks,
                            perangkat, &db))
        return (double)db;
    return db_perkiraan(indeks);
}

/* Terapkan volume_target v33 (kembali ke jalur v30 yang
 * terbukti bunyi di HP bos): keluaran aksesibilitas PCM16,
 * musik diredam PENUH ke 0 terverifikasi (satu suara, tidak
 * dobel). Pelan v30 diperbaiki: indeks aksesibilitas
 * proporsional target (dibulatkan ke atas) + gain digital
 * kompensasi selisih kurva dB musik vs aksesibilitas
 * (getStreamVolumeDb resmi, maks +18 dB, dihaluskan di DSP,
 * pembatas lunak sebelum gain + jepit lunak PCM16 sesudahnya
 * agar tidak kasar). Tombol volume diarahkan ke aliran
 * aksesibilitas: naik/turun langsung mengubah keluaran DSP,
 * panel tidak menunjukkan nol, tanpa MediaSession/
 * VolumeProvider v31 yang membuat volume jatuh ke nol. */
static void redam_musik_penuh(JNIEnv *env, jobject manajer) {
    jmethodID id;
    FnCallVoidMethod panggil;
    am_void3(env, manajer, "setStreamVolume", ALIRAN_MUSIK, 0, 0);
    am_void3(env, manajer, "adjustStreamVolume", ALIRAN_MUSIK,
             SESUAIKAN_BISU, 0);
    id = metode_dari(env, "android/media/AudioManager",
                     "setStreamMute", "(IZ)V");
    if (id) {
        panggil = (FnCallVoidMethod)tabel_jni(env)[61];
        panggil(env, manajer, id, ALIRAN_MUSIK, 1);
        jni_ada_eksepsi(env);
    }
}
/* Kolom Volume DSP mengangkat VOLUME HP (v36, koreksi bos:
 * volume dalam aplikasi terbatas dan pecah, yang perlu
 * dinaikkan volume HP-nya; dan jangan langsung 100 --
 * kolom menunjukkan posisi volume HP bos saat itu dari
 * skala penuh 200%, DSP dinyalakan tidak melonjak, bos
 * angkat sendiri sampai 200 bila mau).
 * Pemetaan lurus persen skala penuh ke indeks volume HP
 * aliran keluaran DSP (aksesibilitas):
 *   persen = indeks HP / indeks maksimum x 200,
 *   200% = indeks MAKSIMUM volume HP aliran itu, 0 = bisu.
 * Saat DSP dinyalakan kolom diisi posisi bos saat itu
 * (volume_redam), jadi tidak ada lonjakan. Gain digital
 * hanya kompensasi kecil selisih kurva dB pada posisi
 * awal (maks +6 dB, tetap saat kolom berubah), bukan
 * penguat utama, sehingga tidak pecah. */
static int volume_dsp_indeks_hp(void) {
    int maks = app.volume_akses_maks > 0
                   ? app.volume_akses_maks : 10;
    int persen = jepit_volume(app.volume_dsp_persen, 0, 200);
    return jepit_volume((persen * maks + 100) / 200, 0, maks);
}
/* Isi kolom dari posisi volume HP bos saat ini (indeks
 * setara target musik), sinkronkan ke tampilan Nusantara. */
static void volume_dsp_sinkron_posisi_bos(void) {
    int maks = app.volume_akses_maks > 0
                   ? app.volume_akses_maks : 10;
    int dasar = app.volume_musik_maks > 0
        ? (app.volume_target * maks +
           app.volume_musik_maks - 1) / app.volume_musik_maks
        : maks / 2;
    if (dasar < 1 && app.volume_target > 0) dasar = 1;
    app.volume_dsp_persen =
        jepit_volume((dasar * 200 + maks / 2) / maks, 0, 200);
    if (app.vm_siap && app.vm)
        nus_vm_atur_global_angka(app.vm, "volume_dsp",
                                 (double)app.volume_dsp_persen);
    app.perlu_gambar = 1;
}
static void volume_terapkan(JNIEnv *env, jobject manajer);
static void volume_dsp_terapkan_hp(JNIEnv *env) {
    jobject manajer, konteks;
    if (!env || !app.volume_diredam) return;
    konteks = app.layanan_java ? app.layanan_java
                               : app.aktivitas_java;
    if (!konteks) return;
    manajer = layanan_sistem(env, konteks, "audio");
    if (!manajer) return;
    volume_terapkan(env, manajer);
    jni_hapus_lokal(env, manajer);
}
static void volume_terapkan(JNIEnv *env, jobject manajer) {
    int perangkat;
    double db_target, db_akses, gain_db = 0.0, gain = 1.0;
    if (!manajer) return;
    if (app.volume_musik_maks <= 0) app.volume_musik_maks = 15;
    if (app.volume_akses_maks <= 0) app.volume_akses_maks = 10;
    app.volume_target = jepit_volume(app.volume_target, 0,
                                  app.volume_musik_maks);
    app.volume_asli = app.volume_target;
    app.volume_jaga_indeks = 0;
    perangkat = tipe_perangkat_keluaran(env);
    if (app.volume_target == 0) {
        app.volume_akses_indeks = 0;
        gain = 0.0;
    } else {
        int indeks_dasar =
            (app.volume_target * app.volume_akses_maks +
             app.volume_musik_maks - 1) / app.volume_musik_maks;
        if (indeks_dasar < 1) indeks_dasar = 1;
        /* Kolom Volume DSP mengangkat indeks volume HP:
         * 100% = indeks_dasar (setara), 200% = maksimum. */
        app.volume_akses_indeks =
            volume_dsp_indeks_hp();
        if (app.volume_dsp_persen == 0) {
            gain = 0.0;
        } else {
            db_target = db_indeks(env, manajer, ALIRAN_MUSIK,
                                  app.volume_target, perangkat);
            /* Kompensasi dihitung pada indeks dasar posisi
             * awal bos dan tetap, agar menaikkan kolom
             * benar-benar mengangkat volume HP-nya. */
            db_akses = db_indeks(env, manajer, ALIRAN_AKSES,
                                 indeks_dasar, perangkat);
            /* Kompensasi digital kecil saja, maks +6 dB:
             * pengangkat utama adalah indeks volume HP. */
            gain_db = db_target - db_akses;
            if (gain_db > 6.0) gain_db = 6.0;
            if (gain_db < 0.0) gain_db = 0.0;
            gain = pow(10.0, gain_db / 20.0);
        }
    }
    app.volume_gain_db = gain_db;
    app.volume_gain_dasar = gain;
    am_void3(env, manajer, "setStreamVolume", ALIRAN_AKSES,
             app.volume_akses_indeks, 0);
    redam_musik_penuh(env, manajer);
    app.volume_redam_terverifikasi =
        musik_di_jaga(env, manajer);
    nus_dsp_atur_gain_keluaran(&app.dsp, gain);
    LOGI("volume HP DSP target %d/%d indeks HP %d/%d "
         "kompensasi %.1f dB Volume DSP %d%%",
         app.volume_target, app.volume_musik_maks,
         app.volume_akses_indeks, app.volume_akses_maks,
         gain_db, app.volume_dsp_persen);
}

/* Panel volume sistem menunjukkan nilai keluaran DSP
 * (indeks aksesibilitas yang sedang berbunyi), bukan volume
 * musik asli yang diredam ke nol. ADJUST_SAME tidak mengubah
 * nilai, hanya menampilkan panelnya. */
static void volume_tampilkan_panel(JNIEnv *env, jobject manajer) {
    am_void3(env, manajer, "adjustStreamVolume", ALIRAN_AKSES,
             SESUAIKAN_TETAP, BENDERA_TAMPIL_PANEL);
}

/* Langkah volume dari tombol HP / panel, dalam skala
 * target musik bos. Bukan soal root: tombol volume ditangkap
 * onKeyDown MainActivity (v34) dan langsung mengubah
 * target+gain DSP kita, dikonsumsi agar volume asli tidak
 * naik lalu diredam penjaga ke nol seperti laporan bos v33.
 * MediaSession v31 tidak lagi dimulai (panel jatuh ke nol). */
static void volume_sesuaikan(JNIEnv *env, int arah) {
    jobject manajer, konteks;
    if (arah == 0) return;
    konteks = app.layanan_java ? app.layanan_java
                               : app.aktivitas_java;
    manajer = konteks ? layanan_sistem(env, konteks, "audio")
                      : NULL;
    if (!manajer) return;
    if (!app.volume_diredam) {
        /* DSP menyala tapi tangkapan belum terbukti bunyi:
         * tombol tetap mengendalikan volume musik biasa, dan
         * nilai itu menjadi target saat peredaman dimulai. */
        int kini = 0, maks = 15;
        am_int(env, manajer, "getStreamVolume", ALIRAN_MUSIK,
               &kini);
        am_int(env, manajer, "getStreamMaxVolume", ALIRAN_MUSIK,
               &maks);
        app.volume_musik_maks = maks > 0 ? maks : 15;
        app.volume_target = jepit_volume(
            kini + (arah > 0 ? 1 : -1), 0,
            app.volume_musik_maks);
        app.volume_asli = app.volume_target;
        am_void3(env, manajer, "setStreamVolume", ALIRAN_MUSIK,
                 app.volume_target, BENDERA_TAMPIL_PANEL);
        jni_hapus_lokal(env, manajer);
        return;
    }
    app.volume_target = jepit_volume(
        app.volume_target + (arah > 0 ? 1 : -1), 0,
        app.volume_musik_maks);
    volume_dsp_sinkron_posisi_bos();
    volume_terapkan(env, manajer);
    volume_tampilkan_panel(env, manajer);
    jni_hapus_lokal(env, manajer);
}
static void volume_atur_mutlak(JNIEnv *env, int nilai) {
    jobject manajer, konteks;
    if (!app.volume_diredam) return;
    app.volume_target = jepit_volume(nilai, 0,
                                  app.volume_musik_maks);
    volume_dsp_sinkron_posisi_bos();
    konteks = app.layanan_java ? app.layanan_java
                               : app.aktivitas_java;
    manajer = konteks ? layanan_sistem(env, konteks, "audio")
                      : NULL;
    if (!manajer) return;
    volume_terapkan(env, manajer);
    volume_tampilkan_panel(env, manajer);
    jni_hapus_lokal(env, manajer);
}
static void native_sesuaikan_volume(JNIEnv *env, jobject penyedia,
                                    int arah) {
    (void)penyedia;
    volume_sesuaikan(env, arah);
}
static void native_atur_volume(JNIEnv *env, jobject penyedia,
                               int nilai) {
    (void)penyedia;
    volume_atur_mutlak(env, nilai);
}

static void volume_pulihkan(JNIEnv *env) {
    jobject manajer, konteks;
    if (!app.volume_diredam) return;
    app.volume_diredam = 0;
    app.volume_redam_terverifikasi = 0;
    app.volume_status_tertunda = 0;
    app.volume_gain_dasar = 1.0;
    nus_dsp_atur_gain_keluaran(&app.dsp, 1.0);
    konteks = app.layanan_java ? app.layanan_java
                               : app.aktivitas_java;
    if (!env || !konteks) return;
    atur_aliran_tombol_volume(env, ALIRAN_MUSIK);
    manajer = layanan_sistem(env, konteks, "audio");
    if (!manajer) return;
    /* Lepas mute lama v30/v31 bila masih menempel, lalu
     * kembalikan volume keinginan terakhir bos persis,
     * aksesibilitas kembali ke nilai semula bos. */
    am_void3(env, manajer, "adjustStreamVolume", ALIRAN_MUSIK,
             SESUAIKAN_BUNYI, 0);
    {
        jmethodID id = metode_dari(env,
            "android/media/AudioManager", "setStreamMute",
            "(IZ)V");
        if (id) {
            FnCallVoidMethod panggil =
                (FnCallVoidMethod)tabel_jni(env)[61];
            panggil(env, manajer, id, ALIRAN_MUSIK, 0);
            jni_ada_eksepsi(env);
        }
    }
    am_void3(env, manajer, "setStreamVolume", ALIRAN_MUSIK,
             app.volume_asli, 0);
    am_void3(env, manajer, "setStreamVolume", ALIRAN_AKSES,
             app.volume_akses_asli, 0);
    LOGI("volume dipulihkan: musik %d akses %d",
         app.volume_asli, app.volume_akses_asli);
    jni_hapus_lokal(env, manajer);
}

/* Redam suara asli penuh sesudah tangkapan
 * terbukti tidak sunyi. Mengembalikan 1 bila terverifikasi. */
static int volume_redam(JNIEnv *env, jobject konteks) {
    jobject manajer;
    int volume = -1;
    if (app.volume_diredam)
        return app.volume_redam_terverifikasi;
    manajer = layanan_sistem(env, konteks, "audio");
    if (!manajer) {
        volume_status_gagal(env, -1);
        return 0;
    }
    if (!am_int(env, manajer, "getStreamVolume", ALIRAN_MUSIK,
                &app.volume_asli) ||
        !am_int(env, manajer, "getStreamMaxVolume", ALIRAN_MUSIK,
                &app.volume_musik_maks) ||
        !am_int(env, manajer, "getStreamVolume", ALIRAN_AKSES,
                &app.volume_akses_asli) ||
        !am_int(env, manajer, "getStreamMaxVolume", ALIRAN_AKSES,
                &app.volume_akses_maks)) {
        volume_status_gagal(env, -1);
        jni_hapus_lokal(env, manajer);
        return 0;
    }
    app.volume_diredam = 1;
    /* Target mulai dari volume bos sebelum dinyalakan;
     * bila 0 tetapi suara tertangkap, mulai dari 1 agar
     * hasil DSP terdengar dan bisa dinaikkan. */
    app.volume_target = app.volume_asli > 0
                            ? app.volume_asli : 1;
    /* Kolom Volume DSP menunjukkan posisi bos saat itu
     * dari skala penuh 200%, bukan langsung 100: DSP
     * dinyalakan volume tidak melonjak, bos angkat
     * sendiri sampai 200 bila mau. */
    volume_dsp_sinkron_posisi_bos();
    atur_aliran_tombol_volume(env, ALIRAN_AKSES);
    volume_terapkan(env, manajer);
    if (app.volume_redam_terverifikasi) {
        LOGI("suara asli diredam penuh (target %d akses %d)",
             app.volume_target, app.volume_akses_indeks);
    } else {
        am_int(env, manajer, "getStreamVolume", ALIRAN_MUSIK,
               &volume);
        volume_status_gagal(env, volume);
    }
    jni_hapus_lokal(env, manajer);
    return app.volume_redam_terverifikasi;
}

/* Penjaga berkala dari utas audio. Di depan, tombol volume
 * ditangkap onKeyDown (v34). Di latar, sistem menaikkan
 * aliran musik dari 0: kenaikan kecil itu ditafsirkan
 * langkah naik target DSP (bukan diredam ke nol begitu saja
 * seperti v33, yang membuat bos tidak bisa menaikkan
 * volume), lompatan besar ditafsirkan panel nilai mutlak,
 * lalu musik diredam lagi dan panel menunjukkan nilai DSP.
 * Perubahan indeks aksesibilitas (panel/keluaran DSP)
 * diselaraskan ke target simpanan untuk pemulihan. */
static void volume_jaga(JNIEnv *env, jobject konteks) {
    jobject manajer;
    int volume = -1, akses = -1;
    if (!app.volume_diredam) return;
    manajer = layanan_sistem(env, konteks, "audio");
    if (!manajer) return;
    if (am_int(env, manajer, "getStreamVolume", ALIRAN_MUSIK,
               &volume) && volume > 0) {
        int terakhir = app.volume_musik_jaga_terakhir;
        if (volume == terakhir) {
            /* Peredaman ditolak HP: jangan menerapkan +
             * menampilkan panel berulang-ulang. */
            jni_hapus_lokal(env, manajer);
            return;
        }
        if (terakhir == 0 && volume <= 3)
            app.volume_target = jepit_volume(
                app.volume_target + volume, 0,
                app.volume_musik_maks);
        else if (volume > terakhir && volume - terakhir <= 3)
            app.volume_target = jepit_volume(
                app.volume_target + (volume - terakhir), 0,
                app.volume_musik_maks);
        else
            app.volume_target = jepit_volume(
                volume, 0, app.volume_musik_maks);
        LOGI("volume latar: musik %d -> target DSP %d",
             volume, app.volume_target);
        volume_dsp_sinkron_posisi_bos();
        volume_terapkan(env, manajer);
        volume_tampilkan_panel(env, manajer);
        if (!am_int(env, manajer, "getStreamVolume",
                    ALIRAN_MUSIK,
                    &app.volume_musik_jaga_terakhir))
            app.volume_musik_jaga_terakhir = volume;
        if (!app.volume_redam_terverifikasi &&
            !app.volume_status_tertunda)
            volume_status_gagal(env, volume);
        jni_hapus_lokal(env, manajer);
        return;
    }
    app.volume_musik_jaga_terakhir = 0;
    if (am_int(env, manajer, "getStreamVolume", ALIRAN_AKSES,
               &akses) && akses != app.volume_akses_indeks) {
        app.volume_akses_indeks = akses;
        if (app.volume_akses_maks > 0)
            app.volume_target = jepit_volume(
                (akses * app.volume_musik_maks +
                 app.volume_akses_maks / 2) /
                    app.volume_akses_maks,
                0, app.volume_musik_maks);
        app.volume_asli = app.volume_target;
        /* Kolom mengikuti posisi volume HP yang baru. */
        if (app.volume_akses_maks > 0) {
            app.volume_dsp_persen = jepit_volume(
                (akses * 200 + app.volume_akses_maks / 2) /
                    app.volume_akses_maks, 0, 200);
            if (app.vm_siap && app.vm)
                nus_vm_atur_global_angka(
                    app.vm, "volume_dsp",
                    (double)app.volume_dsp_persen);
            app.perlu_gambar = 1;
        }
        LOGI("volume DSP akses %d target %d kolom %d%%",
             akses, app.volume_target,
             app.volume_dsp_persen);
    }
    jni_hapus_lokal(env, manajer);
}

/* Builder Android: metode mengembalikan builder itu sendiri. */
static int builder_int(JNIEnv *env, jobject builder,
                       const char *kelas_nama, const char *nama,
                       const char *tanda, int nilai) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallObjectMethod panggil;
    jobject hasil;
    if (!id) return 0;
    panggil = (FnCallObjectMethod)tabel_jni(env)[34];
    hasil = panggil(env, builder, id, nilai);
    jni_hapus_lokal(env, hasil);
    return !jni_ada_eksepsi(env);
}
static int builder_objek(JNIEnv *env, jobject builder,
                         const char *kelas_nama, const char *nama,
                         const char *tanda, jobject nilai) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallObjectMethod panggil;
    jobject hasil;
    if (!id) return 0;
    panggil = (FnCallObjectMethod)tabel_jni(env)[34];
    hasil = panggil(env, builder, id, nilai);
    jni_hapus_lokal(env, hasil);
    return !jni_ada_eksepsi(env);
}
static int builder_teks(JNIEnv *env, jobject builder,
                        const char *kelas_nama, const char *nama,
                        const char *tanda, const char *teks) {
    jobject teks_java = jni_teks(env, teks);
    int ok;
    if (!teks_java) return 0;
    ok = builder_objek(env, builder, kelas_nama, nama, tanda, teks_java);
    jni_hapus_lokal(env, teks_java);
    return ok;
}
static jobject builder_bangun(JNIEnv *env, jobject builder,
                              const char *kelas_nama,
                              const char *tanda_hasil) {
    jmethodID id = metode_dari(env, kelas_nama, "build", tanda_hasil);
    FnCallObjectMethod panggil;
    jobject hasil;
    if (!id) return NULL;
    panggil = (FnCallObjectMethod)tabel_jni(env)[34];
    hasil = panggil(env, builder, id);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject buat_objek(JNIEnv *env, const char *kelas_nama,
                          const char *tanda_ctor, ...) {
    /* Hanya untuk konstruktor tanpa argumen; yang berargumen dibuat
     * eksplisit di tempatnya agar varargs jelas. */
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID ctor;
    jobject hasil;
    FnNewObject buat;
    (void)tanda_ctor;
    if (!kelas) return NULL;
    ctor = jni_metode(env, kelas, "<init>", "()V");
    if (!ctor) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    buat = (FnNewObject)tabel_jni(env)[28];
    hasil = buat(env, kelas, ctor);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static void panggil_void(JNIEnv *env, jobject objek,
                         const char *kelas_nama, const char *nama,
                         const char *tanda) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !objek) return;
    panggil = (FnCallVoidMethod)tabel_jni(env)[61];
    panggil(env, objek, id);
    jni_ada_eksepsi(env);
}
static int panggil_int(JNIEnv *env, jobject objek,
                       const char *kelas_nama, const char *nama,
                       const char *tanda, int bawaan) {
    jmethodID id = metode_dari(env, kelas_nama, nama, tanda);
    FnCallIntMethod panggil;
    int hasil;
    if (!id || !objek) return bawaan;
    panggil = (FnCallIntMethod)tabel_jni(env)[49];
    hasil = panggil(env, objek, id);
    if (jni_ada_eksepsi(env)) return bawaan;
    return hasil;
}

/* Seperti panggil_int, tetapi membedakan nilai sah dari eksepsi
 * Android. Pemeriksaan state aliran tidak boleh menelan sebabnya:
 * NoSuchMethodError getPlaybackState (nama API yang salah, yang
 * benar getPlayState) dulu terbaca hanya sebagai state != 3. */
static int panggil_int_status(JNIEnv *env, jobject objek,
                              const char *kelas_nama, const char *nama,
                              int *hasil) {
    jmethodID id = metode_dari(env, kelas_nama, nama, "()I");
    FnCallIntMethod panggil;
    if (!id || !objek || !hasil) return 0;
    panggil = (FnCallIntMethod)tabel_jni(env)[49];
    *hasil = panggil(env, objek, id);
    return !jni_ada_eksepsi(env);
}

/* ---------- paket aplikasi: PlaEqualizer / PlaMedia ----------
 * Runtime yang sama dipakai dua APK terpisah: PlaEqualizer
 * (id.pla.equalizer) dan PlaMedia (id.pla.media). Kelas DEX
 * keduanya bernama sama, hanya paketnya beda. Paket aktif
 * ditentukan dari nama kelas MainActivity saat nativeMulai;
 * pencarian kelas mencoba paket aktif dulu lalu paket lain
 * (yang ada), agar layanan/penerima yang jalan sebelum
 * aktivitas pun menemukan kelasnya. Perilaku PlaEqualizer
 * tidak berubah: paket bawaannya equalizer. */
/* Paket aplikasi Nusantara yang dikenal runtime. Paket aktif
 * (app.paket_jalur) selalu dicoba lebih dulu; daftar ini
 * cadangan untuk layanan/penerima yang jalan sebelum
 * aktivitas menentukan paketnya. */
static const char *const PAKET_DIKENAL[] = {
    "id/pla/equalizer", "id/pla/media",
    "id/pla/ujitoko", "id/pla/store", "id/pla/browser",
};
static void nama_kelas_paket(char *buf, int ukuran, int media,
                             const char *nama_kelas) {
    if (app.paket_jalur[0])
        snprintf(buf, ukuran, "%s/%s", app.paket_jalur,
                 nama_kelas);
    else
        snprintf(buf, ukuran, "id/pla/%s/%s",
                 media ? "media" : "equalizer", nama_kelas);
}
static jclass kelas_paket(JNIEnv *env, const char *nama_kelas) {
    char buf[128];
    jclass kelas;
    int i;
    nama_kelas_paket(buf, sizeof(buf), app.paket_media, nama_kelas);
    kelas = jni_kelas(env, buf);
    if (kelas) return kelas;
    for (i = 0; i < 4; i++) {
        snprintf(buf, sizeof(buf), "%s/%s", PAKET_DIKENAL[i],
                 nama_kelas);
        kelas = jni_kelas(env, buf);
        if (kelas) {
            snprintf(app.paket_jalur, sizeof(app.paket_jalur),
                     "%s", PAKET_DIKENAL[i]);
            app.paket_media = (i == 1);
            return kelas;
        }
    }
    return NULL;
}
static jobject buat_objek_paket(JNIEnv *env, const char *nama_kelas) {
    char buf[128];
    jobject hasil;
    int i;
    nama_kelas_paket(buf, sizeof(buf), app.paket_media, nama_kelas);
    hasil = buat_objek(env, buf, "()V");
    if (hasil) return hasil;
    for (i = 0; i < 4; i++) {
        snprintf(buf, sizeof(buf), "%s/%s", PAKET_DIKENAL[i],
                 nama_kelas);
        hasil = buat_objek(env, buf, "()V");
        if (hasil) {
            snprintf(app.paket_jalur, sizeof(app.paket_jalur),
                     "%s", PAKET_DIKENAL[i]);
            app.paket_media = (i == 1);
            return hasil;
        }
    }
    return NULL;
}
/* Tentukan paket dari nama kelas aktivitas yang berjalan. */
static void tentukan_paket(JNIEnv *env, jobject aktivitas) {
    FnGetObjectClass get_kelas;
    jclass kelas;
    jobject nama;
    char buf[128];
    if (!env || !aktivitas) return;
    get_kelas = (FnGetObjectClass)tabel_jni(env)[31];
    if (!get_kelas) return;
    kelas = get_kelas(env, aktivitas);
    if (jni_ada_eksepsi(env) || !kelas) {
        jni_hapus_lokal(env, kelas);
        return;
    }
    nama = jni_panggil_objek(env, kelas, "java/lang/Class",
                             "getName", "()Ljava/lang/String;");
    jni_hapus_lokal(env, kelas);
    if (!nama) return;
    buf[0] = '\0';
    {
        typedef const char *(*FnAmbil)(JNIEnv *, jobject,
                                       unsigned char *);
        typedef void (*FnLepas)(JNIEnv *, jobject, const char *);
        FnAmbil ambil = (FnAmbil)tabel_jni(env)[169];
        FnLepas lepas = (FnLepas)tabel_jni(env)[170];
        const char *chars = ambil ? ambil(env, nama, NULL) : NULL;
        if (chars) {
            snprintf(buf, sizeof(buf), "%s", chars);
            if (lepas) lepas(env, nama, chars);
        }
        jni_ada_eksepsi(env);
    }
    jni_hapus_lokal(env, nama);
    if (strncmp(buf, "id.pla.media.", 13) == 0)
        app.paket_media = 1;
    else if (strncmp(buf, "id.pla.equalizer.", 17) == 0)
        app.paket_media = 0;
    /* Jalur paket dari nama kelas: buang nama kelas terakhir,
     * titik menjadi garis miring (id.pla.ujitoko.MainActivity
     * -> id/pla/ujitoko). */
    {
        char *titik = NULL;
        int i;
        for (i = 0; buf[i]; i++)
            if (buf[i] == '.') titik = buf + i;
        if (titik && titik != buf) {
            *titik = '\0';
            for (i = 0; buf[i]; i++)
                if (buf[i] == '.') buf[i] = '/';
            snprintf(app.paket_jalur, sizeof(app.paket_jalur),
                     "%s", buf);
        }
    }
    LOGI("paket aktif: %s", app.paket_jalur);
}

static void catat_sebab_eksepsi(const char *konteks) {
    snprintf(app.sebab_gagal, sizeof(app.sebab_gagal), "%s: %s",
             konteks,
             app.eksepsi_terakhir[0] ? app.eksepsi_terakhir
                                     : "eksepsi Android tanpa pesan");
}

/* Utas audio: baca blok -> DSP kita -> tulis. Tanpa malloc/lock/IO
 * selain baca/tulis audio itu sendiri. */
static void *utas_audio_main(void *arg) {
    typedef int (*FnAttach)(JavaVM *, JNIEnv **, void *);
    typedef int (*FnDetach)(JavaVM *);
    JNIEnv *env = NULL;
    jmethodID id_baca, id_tulis;
    FnCallIntMethod panggil_int;
    (void)arg;
    if (app.java_vm) {
        FnAttach attach = (FnAttach)tabel_vm(app.java_vm)[4];
        if (attach(app.java_vm, &env, NULL) != 0) env = NULL;
    }
    if (!env) {
        LOGE("utas audio gagal dipasang ke JVM");
        return NULL;
    }
    id_baca = metode_dari(env, "android/media/AudioRecord", "read",
                          "(Ljava/nio/ByteBuffer;I)I");
    id_tulis = metode_dari(env, "android/media/AudioTrack", "write",
                           "(Ljava/nio/ByteBuffer;II)I");
    panggil_int = (FnCallIntMethod)tabel_jni(env)[49];
    /* Posisi ByteBuffer digeser read/write; tanpa clear/rewind
     * putaran kedua menulis dari posisi akhir (kosong/galat). */
    {
        jmethodID id_clear = metode_dari(env, "java/nio/Buffer",
                                         "clear", "()Ljava/nio/Buffer;");
        jmethodID id_rewind = metode_dari(env, "java/nio/Buffer",
                                          "rewind",
                                          "()Ljava/nio/Buffer;");
        FnCallObjectMethod panggil_objek =
            (FnCallObjectMethod)tabel_jni(env)[34];
        int blok_sejak_jaga = 0;
        while (!app.berhenti_audio && id_baca && id_tulis) {
            int byte;
            jobject hasil;
            if (id_clear) {
                hasil = panggil_objek(env, app.dsp_penyangga, id_clear);
                jni_hapus_lokal(env, hasil);
                if (jni_ada_eksepsi(env)) break;
            }
            byte = panggil_int(env, app.dsp_rekam, id_baca,
                               app.dsp_penyangga,
                               app.dsp_penyangga_byte);
            if (jni_ada_eksepsi(env) || byte < 0) {
                if (!app.berhenti_audio)
                    LOGE("AudioRecord.read gagal: %d", byte);
                break;
            }
            if (byte == 0) continue;
            {
                int frame = byte / 4, i;
                float puncak = 0.0f;
                if (frame > 1024) frame = 1024;
                for (i = 0; i < frame * 2; i++) {
                    float v = app.dsp_pcm[i] / 32768.0f;
                    app.dsp_sampel[i] = v;
                    if (v < 0) v = -v;
                    if (v > puncak) puncak = v;
                }
                nus_dsp_proses(&app.dsp, app.dsp_sampel, frame);
                /* Keluaran PCM16 aliran aksesibilitas: jalur
                 * v30 yang terbukti bunyi di HP bos. v36:
                 * pembatas analog akhir di dsp.c sudah
                 * menahan puncak <= 0,98 sesudah gain, jadi
                 * di sini hanya jepit pengaman terakhir,
                 * bukan lutut keras yang membuat pecah. */
                for (i = 0; i < frame * 2; i++) {
                    double x = app.dsp_sampel[i];
                    if (!(x == x)) x = 0.0;
                    if (x > 0.98) x = 0.98;
                    if (x < -0.98) x = -0.98;
                    app.dsp_putar_pcm[i] =
                        (short)(x * 32767.0);
                }
                byte = frame * 4;
                /* Volume asli hanya diredam SESUDAH bukti suara
                 * benar-benar tertangkap. Meredam lebih dulu
                 * membuat kegagalan tangkap terasa sunyi dan
                 * menyembunyikan sebabnya. */
                if (puncak > 0.001f && !app.dsp_suara_tertangkap) {
                    app.dsp_suara_tertangkap = 1;
                    LOGI("DSP: suara tertangkap, puncak %.3f", puncak);
                    volume_redam(env, app.layanan_java);
                }
                /* Jaga peredaman ~8x per detik (blok 1024 frame):
                 * langkah volume diselaraskan ke target DSP. */
                if (app.dsp_suara_tertangkap &&
                    ++blok_sejak_jaga >= 6) {
                    blok_sejak_jaga = 0;
                    volume_jaga(env, app.layanan_java);
                }
            }
            if (id_rewind) {
                hasil = panggil_objek(env,
                                      app.dsp_penyangga_putar,
                                      id_rewind);
                jni_hapus_lokal(env, hasil);
                if (jni_ada_eksepsi(env)) break;
            }
            if (panggil_int(env, app.dsp_putar, id_tulis,
                            app.dsp_penyangga_putar, byte,
                            1 /* WRITE_BLOCKING */) < 0 ||
                jni_ada_eksepsi(env)) {
                if (!app.berhenti_audio)
                    LOGE("AudioTrack.write gagal");
                break;
            }
        }
        if (app.java_vm) {
            FnDetach detach = (FnDetach)tabel_vm(app.java_vm)[5];
            detach(app.java_vm);
        }
        return NULL;
    }
    if (app.java_vm) {
        FnDetach detach = (FnDetach)tabel_vm(app.java_vm)[5];
        detach(app.java_vm);
    }
    return NULL;
}

/* Hentikan semua yang berhubungan DSP murni dan pulihkan volume.
 * Dipanggil dari utas UI/layanan. hentikan_layanan=0 bila dipanggil
 * dari onDestroy layanan itu sendiri. */
static void dsp_bersihkan(JNIEnv *env, int hentikan_layanan) {
    int keadaan_sebelum = app.dsp_keadaan;
    app.dsp_keadaan = DSP_MATI;
    app.tunda_aksi = TUNDA_TIDAK_ADA;
    app.berhenti_audio = 1;
    if (env && app.dsp_rekam)
        panggil_void(env, app.dsp_rekam, "android/media/AudioRecord",
                     "stop", "()V");
    if (env && app.dsp_putar) {
        panggil_void(env, app.dsp_putar, "android/media/AudioTrack",
                     "pause", "()V");
        panggil_void(env, app.dsp_putar, "android/media/AudioTrack",
                     "flush", "()V");
        panggil_void(env, app.dsp_putar, "android/media/AudioTrack",
                     "stop", "()V");
    }
    if (app.utas_audio_jalan) {
        pthread_join(app.utas_audio, NULL);
        app.utas_audio_jalan = 0;
    }
    if (env && app.dsp_rekam)
        panggil_void(env, app.dsp_rekam, "android/media/AudioRecord",
                     "release", "()V");
    if (env && app.dsp_putar)
        panggil_void(env, app.dsp_putar, "android/media/AudioTrack",
                     "release", "()V");
    jni_hapus_global(env, &app.dsp_rekam);
    jni_hapus_global(env, &app.dsp_putar);
    jni_hapus_global(env, &app.dsp_penyangga);
    jni_hapus_global(env, &app.dsp_penyangga_putar);
    free(app.dsp_sampel);
    app.dsp_sampel = NULL;
    app.dsp_pcm = NULL;
    app.dsp_putar_pcm = NULL;
    app.dsp_suara_tertangkap = 0;
    if (env && app.dsp_proyeksi)
        panggil_void(env, app.dsp_proyeksi,
                     "android/media/projection/MediaProjection",
                     "stop", "()V");
    jni_hapus_global(env, &app.dsp_proyeksi);
    jni_hapus_global(env, &app.dsp_pendengar_proyeksi);
    jni_hapus_global(env, &app.dsp_data_izin);
    volume_pulihkan(env);
    if (env && app.layanan_java && hentikan_layanan &&
        keadaan_sebelum != DSP_MATI) {
        jmethodID id = metode_dari(env, "android/app/Service",
                                   "stopForeground", "(I)V");
        FnCallVoidMethod panggil = (FnCallVoidMethod)tabel_jni(env)[61];
        if (id) {
            panggil(env, app.layanan_java, id, 1 /* REMOVE */);
            jni_ada_eksepsi(env);
        }
        panggil_void(env, app.layanan_java, "android/app/Service",
                     "stopSelf", "()V");
    }
    if (keadaan_sebelum != DSP_MATI)
        LOGI("DSP murni mati, keadaan dibersihkan");
}

static void dsp_gagal(JNIEnv *env, const char *tahap) {
    char pesan[560], singkat[340];
    const char *sebab = app.sebab_gagal[0] ? app.sebab_gagal
                        : app.eksepsi_terakhir[0]
                            ? app.eksepsi_terakhir
                            : "tidak ada keterangan Android";
    LOGE("DSP murni gagal di tahap: %s (%s)", tahap, sebab);
    dsp_bersihkan(env, 1);
    dsp_perbarui_status(0, 1);
    /* Kotak kuning WAJIB memuat sebab persisnya, bukan hanya
     * nama tahap (screenshot bos v27/v28 hanya menunjukkan
     * "Gagal DSP: memulai aliran suara"). Dua baris: tahap,
     * lalu sebab Android/state/kode. Pengumuman TalkBack sama
     * lengkapnya. */
    snprintf(singkat, sizeof(singkat), "Gagal DSP: %s\nSebab: %s",
             tahap, sebab);
    if (env) umumkan(env, singkat);
    snprintf(pesan, sizeof(pesan),
             "Gagal menyalakan DSP Murni di tahap %s. Sebab: %s",
             tahap, sebab);
    if (env) umumkan(env, pesan);
}

/* Buat AudioFormat stereo (mask kanal 12) pada laju yang
 * diminta. Tangkapan PCM16 adalah format contoh resmi
 * AudioPlaybackCapture dan paling umum diterima penangkap
 * suara antar-HP. Keluaran PCM16 aksesibilitas v30/v33.
 * Laju dicoba 48000 lalu 44100 (v29). */
static jobject buat_format_audio(JNIEnv *env, int laju,
                                 int encoding) {
    jobject builder = buat_objek(env, "android/media/AudioFormat$Builder",
                                 "()V");
    jobject format;
    if (!builder) return NULL;
    if (!builder_int(env, builder, "android/media/AudioFormat$Builder",
                     "setSampleRate",
                     "(I)Landroid/media/AudioFormat$Builder;", laju) ||
        !builder_int(env, builder, "android/media/AudioFormat$Builder",
                     "setChannelMask",
                     "(I)Landroid/media/AudioFormat$Builder;", 12) ||
        !builder_int(env, builder, "android/media/AudioFormat$Builder",
                     "setEncoding",
                     "(I)Landroid/media/AudioFormat$Builder;",
                     encoding)) {
        jni_hapus_lokal(env, builder);
        return NULL;
    }
    format = builder_bangun(env, builder,
                            "android/media/AudioFormat$Builder",
                            "()Landroid/media/AudioFormat;");
    jni_hapus_lokal(env, builder);
    return format;
}


/* getMinBufferSize resmi untuk AudioRecord/AudioTrack.
 * Nilai <= 0 adalah kode galat Android (ERROR=-1,
 * ERROR_BAD_VALUE=-2), bukan ukuran yang boleh dipakai. */
static int min_buffer_audio(JNIEnv *env, const char *kelas_nama,
                            int laju, int mask_kanal,
                            int encoding) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnGetStaticMethodID get_statis;
    FnCallStaticIntMethod panggil_statis;
    jmethodID id;
    int hasil;
    if (!kelas) return 0;
    get_statis = (FnGetStaticMethodID)tabel_jni(env)[113];
    panggil_statis = (FnCallStaticIntMethod)tabel_jni(env)[129];
    id = get_statis(env, kelas, "getMinBufferSize", "(III)I");
    if (!id || jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, kelas);
        return 0;
    }
    hasil = panggil_statis(env, kelas, id, laju, mask_kanal,
                           encoding);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) return 0;
    return hasil;
}

static int ukuran_buffer_audio(int min_buffer, int laju,
                               int byte_per_frame) {
    /* Contoh resmi memakai 2 x minimum. Kita pakai yang lebih
     * besar antara itu dan 200 ms stereo agar utas DSP tidak
     * kelaparan, dibatasi 1 detik dan selaras frame. */
    int ukuran = min_buffer * 2;
    int dua_ratus_ms = laju * byte_per_frame / 5;
    if (ukuran < dua_ratus_ms) ukuran = dua_ratus_ms;
    if (ukuran > laju * byte_per_frame)
        ukuran = laju * byte_per_frame;
    ukuran = (ukuran + byte_per_frame - 1) &
             ~(byte_per_frame - 1);
    return ukuran;
}

static void lepas_aliran_coba(JNIEnv *env, jobject rekam,
                              jobject putar) {
    if (rekam) {
        panggil_void(env, rekam, "android/media/AudioRecord",
                     "stop", "()V");
        panggil_void(env, rekam, "android/media/AudioRecord",
                     "release", "()V");
    }
    if (putar) {
        panggil_void(env, putar, "android/media/AudioTrack",
                     "pause", "()V");
        panggil_void(env, putar, "android/media/AudioTrack",
                     "flush", "()V");
        panggil_void(env, putar, "android/media/AudioTrack",
                     "stop", "()V");
        panggil_void(env, putar, "android/media/AudioTrack",
                     "release", "()V");
    }
}

/* Satu percobaan aliran pada satu laju: bangun AudioRecord
 * tangkap + AudioTrack hasil, periksa state sebelum start,
 * start sekali, periksa state sesudah start. Nama API yang
 * benar adalah AudioTrack.getPlayState() — v27/v28 memanggil
 * getPlaybackState() yang tidak ada, sehingga NoSuchMethodError
 * selalu menggagalkan tahap memulai aliran suara di HP bos.
 * Kegagalan mencatat sebab persis (eksepsi/state/kode buffer)
 * ke app.sebab_gagal dan membersihkan objek percobaan ini,
 * agar pemanggil bisa mencoba laju berikutnya. */
static int dsp_coba_aliran(JNIEnv *env, jobject config,
                           jobject atribut, int laju,
                           jobject *rekam_keluar,
                           jobject *putar_keluar,
                           jobject *format_keluar,
                           const char **tahap_keluar) {
    jobject format = NULL, format_putar = NULL;
    jobject rekam = NULL, putar = NULL;
    jobject builder = NULL;
    int min_rekam, min_putar, buffer_rekam, buffer_putar;
    int state, rekam_state, putar_state;
    jmethodID id;
    FnCallVoidMethod panggil_void;
    char konteks[96];

    *rekam_keluar = NULL;
    *putar_keluar = NULL;
    *format_keluar = NULL;
    app.eksepsi_terakhir[0] = '\0';

    *tahap_keluar = "menyiapkan penangkap suara";
    min_rekam = min_buffer_audio(env, "android/media/AudioRecord",
                                 laju, 12,
                                 2 /* ENCODING_PCM_16BIT */);
    if (min_rekam <= 0) {
        if (app.eksepsi_terakhir[0])
            snprintf(app.sebab_gagal, sizeof(app.sebab_gagal),
                     "AudioRecord.getMinBufferSize %d Hz: %s",
                     laju, app.eksepsi_terakhir);
        else
            snprintf(app.sebab_gagal, sizeof(app.sebab_gagal),
                     "AudioRecord.getMinBufferSize=%d %s, %d Hz",
                     min_rekam,
                     min_rekam == -2 ? "ERROR_BAD_VALUE" : "ERROR",
                     laju);
        return 0;
    }
    min_putar = min_buffer_audio(env, "android/media/AudioTrack",
                                 laju, 12,
                                 2 /* ENCODING_PCM_16BIT */);
    if (min_putar <= 0) {
        *tahap_keluar = "menyiapkan pemutar hasil";
        if (app.eksepsi_terakhir[0])
            snprintf(app.sebab_gagal, sizeof(app.sebab_gagal),
                     "AudioTrack.getMinBufferSize %d Hz: %s",
                     laju, app.eksepsi_terakhir);
        else
            snprintf(app.sebab_gagal, sizeof(app.sebab_gagal),
                     "AudioTrack.getMinBufferSize=%d %s, %d Hz",
                     min_putar,
                     min_putar == -2 ? "ERROR_BAD_VALUE" : "ERROR",
                     laju);
        return 0;
    }
    buffer_rekam = ukuran_buffer_audio(min_rekam, laju, 4);
    buffer_putar = ukuran_buffer_audio(min_putar, laju, 4);

    format = buat_format_audio(env, laju,
                               2 /* ENCODING_PCM_16BIT */);
    format_putar = buat_format_audio(env, laju,
                                     2 /* ENCODING_PCM_16BIT */);
    if (!format || !format_putar) {
        snprintf(konteks, sizeof(konteks),
                 "AudioFormat %d Hz PCM16 stereo", laju);
        catat_sebab_eksepsi(konteks);
        jni_hapus_lokal(env, format);
        jni_hapus_lokal(env, format_putar);
        return 0;
    }

    builder = buat_objek(env, "android/media/AudioRecord$Builder",
                         "()V");
    if (!builder ||
        !builder_objek(env, builder,
                       "android/media/AudioRecord$Builder",
                       "setAudioPlaybackCaptureConfig",
                       "(Landroid/media/"
                       "AudioPlaybackCaptureConfiguration;)"
                       "Landroid/media/AudioRecord$Builder;",
                       config) ||
        !builder_objek(env, builder,
                       "android/media/AudioRecord$Builder",
                       "setAudioFormat",
                       "(Landroid/media/AudioFormat;)"
                       "Landroid/media/AudioRecord$Builder;",
                       format) ||
        !builder_int(env, builder,
                     "android/media/AudioRecord$Builder",
                     "setBufferSizeInBytes",
                     "(I)Landroid/media/AudioRecord$Builder;",
                     buffer_rekam)) {
        snprintf(konteks, sizeof(konteks),
                 "AudioRecord.Builder %d Hz buffer %d",
                 laju, buffer_rekam);
        catat_sebab_eksepsi(konteks);
        jni_hapus_lokal(env, builder);
        jni_hapus_lokal(env, format);
        jni_hapus_lokal(env, format_putar);
        return 0;
    }
    rekam = builder_bangun(env, builder,
                           "android/media/AudioRecord$Builder",
                           "()Landroid/media/AudioRecord;");
    jni_hapus_lokal(env, builder);
    builder = NULL;
    if (!rekam) {
        snprintf(konteks, sizeof(konteks),
                 "AudioRecord.build %d Hz buffer %d",
                 laju, buffer_rekam);
        catat_sebab_eksepsi(konteks);
        jni_hapus_lokal(env, format);
        jni_hapus_lokal(env, format_putar);
        return 0;
    }
    if (!panggil_int_status(env, rekam, "android/media/AudioRecord",
                            "getState", &state)) {
        snprintf(konteks, sizeof(konteks),
                 "AudioRecord.getState %d Hz", laju);
        catat_sebab_eksepsi(konteks);
        goto gagal_coba;
    }
    if (state != 1 /* STATE_INITIALIZED */) {
        snprintf(app.sebab_gagal, sizeof(app.sebab_gagal),
                 "AudioRecord.getState=%d STATE_UNINITIALIZED, "
                 "%d Hz, buffer %d", state, laju, buffer_rekam);
        goto gagal_coba;
    }

    *tahap_keluar = "menyiapkan pemutar hasil";
    builder = buat_objek(env, "android/media/AudioTrack$Builder",
                         "()V");
    if (!builder ||
        !builder_objek(env, builder,
                       "android/media/AudioTrack$Builder",
                       "setAudioAttributes",
                       "(Landroid/media/AudioAttributes;)"
                       "Landroid/media/AudioTrack$Builder;",
                       atribut) ||
        !builder_objek(env, builder,
                       "android/media/AudioTrack$Builder",
                       "setAudioFormat",
                       "(Landroid/media/AudioFormat;)"
                       "Landroid/media/AudioTrack$Builder;",
                       format_putar) ||
        !builder_int(env, builder,
                     "android/media/AudioTrack$Builder",
                     "setBufferSizeInBytes",
                     "(I)Landroid/media/AudioTrack$Builder;",
                     buffer_putar) ||
        !builder_int(env, builder,
                     "android/media/AudioTrack$Builder",
                     "setTransferMode",
                     "(I)Landroid/media/AudioTrack$Builder;",
                     1 /* MODE_STREAM */)) {
        snprintf(konteks, sizeof(konteks),
                 "AudioTrack.Builder %d Hz buffer %d",
                 laju, buffer_putar);
        catat_sebab_eksepsi(konteks);
        jni_hapus_lokal(env, builder);
        goto gagal_coba;
    }
    putar = builder_bangun(env, builder,
                           "android/media/AudioTrack$Builder",
                           "()Landroid/media/AudioTrack;");
    jni_hapus_lokal(env, builder);
    builder = NULL;
    if (!putar) {
        snprintf(konteks, sizeof(konteks),
                 "AudioTrack.build %d Hz buffer %d",
                 laju, buffer_putar);
        catat_sebab_eksepsi(konteks);
        goto gagal_coba;
    }
    if (!panggil_int_status(env, putar, "android/media/AudioTrack",
                            "getState", &state)) {
        snprintf(konteks, sizeof(konteks),
                 "AudioTrack.getState %d Hz", laju);
        catat_sebab_eksepsi(konteks);
        goto gagal_coba;
    }
    if (state != 1 /* STATE_INITIALIZED */) {
        snprintf(app.sebab_gagal, sizeof(app.sebab_gagal),
                 "AudioTrack.getState=%d STATE_UNINITIALIZED, "
                 "%d Hz, buffer %d", state, laju, buffer_putar);
        goto gagal_coba;
    }

    *tahap_keluar = "memulai aliran suara";
    if (!panggil_int_status(env, rekam, "android/media/AudioRecord",
                            "getRecordingState", &rekam_state)) {
        snprintf(konteks, sizeof(konteks),
                 "AudioRecord.getRecordingState %d Hz", laju);
        catat_sebab_eksepsi(konteks);
        goto gagal_coba;
    }
    if (rekam_state != 3 /* RECORDSTATE_RECORDING */) {
        id = metode_dari(env, "android/media/AudioRecord",
                         "startRecording", "()V");
        if (!id) {
            snprintf(konteks, sizeof(konteks),
                     "AudioRecord.startRecording %d Hz", laju);
            catat_sebab_eksepsi(konteks);
            goto gagal_coba;
        }
        panggil_void = (FnCallVoidMethod)tabel_jni(env)[61];
        panggil_void(env, rekam, id);
        if (jni_ada_eksepsi(env)) {
            snprintf(konteks, sizeof(konteks),
                     "AudioRecord.startRecording %d Hz", laju);
            catat_sebab_eksepsi(konteks);
            goto gagal_coba;
        }
    }
    if (!panggil_int_status(env, rekam, "android/media/AudioRecord",
                            "getRecordingState", &rekam_state)) {
        snprintf(konteks, sizeof(konteks),
                 "AudioRecord.getRecordingState %d Hz", laju);
        catat_sebab_eksepsi(konteks);
        goto gagal_coba;
    }
    if (rekam_state != 3) {
        snprintf(app.sebab_gagal, sizeof(app.sebab_gagal),
                 "AudioRecord.getRecordingState=%d "
                 "RECORDSTATE_STOPPED, %d Hz, buffer %d",
                 rekam_state, laju, buffer_rekam);
        goto gagal_coba;
    }

    if (!panggil_int_status(env, putar, "android/media/AudioTrack",
                            "getPlayState", &putar_state)) {
        snprintf(konteks, sizeof(konteks),
                 "AudioTrack.getPlayState %d Hz", laju);
        catat_sebab_eksepsi(konteks);
        goto gagal_coba;
    }
    if (putar_state != 3 /* PLAYSTATE_PLAYING */) {
        id = metode_dari(env, "android/media/AudioTrack",
                         "play", "()V");
        if (!id) {
            snprintf(konteks, sizeof(konteks),
                     "AudioTrack.play %d Hz", laju);
            catat_sebab_eksepsi(konteks);
            goto gagal_coba;
        }
        panggil_void = (FnCallVoidMethod)tabel_jni(env)[61];
        panggil_void(env, putar, id);
        if (jni_ada_eksepsi(env)) {
            snprintf(konteks, sizeof(konteks),
                     "AudioTrack.play %d Hz", laju);
            catat_sebab_eksepsi(konteks);
            goto gagal_coba;
        }
    }
    if (!panggil_int_status(env, putar, "android/media/AudioTrack",
                            "getPlayState", &putar_state)) {
        snprintf(konteks, sizeof(konteks),
                 "AudioTrack.getPlayState %d Hz", laju);
        catat_sebab_eksepsi(konteks);
        goto gagal_coba;
    }
    if (putar_state != 3) {
        snprintf(app.sebab_gagal, sizeof(app.sebab_gagal),
                 "AudioTrack.getPlayState=%d PLAYSTATE_STOPPED, "
                 "%d Hz, buffer %d",
                 putar_state, laju, buffer_putar);
        goto gagal_coba;
    }

    app.sebab_gagal[0] = '\0';
    app.eksepsi_terakhir[0] = '\0';
    *rekam_keluar = rekam;
    *putar_keluar = putar;
    *format_keluar = format;
    jni_hapus_lokal(env, format_putar);
    return 1;

gagal_coba:
    lepas_aliran_coba(env, rekam, putar);
    /* Pembersihan tidak boleh menimpa sebab kegagalan asli. */
    jni_ada_eksepsi(env);
    app.eksepsi_terakhir[0] = '\0';
    jni_hapus_lokal(env, rekam);
    jni_hapus_lokal(env, putar);
    jni_hapus_lokal(env, format);
    jni_hapus_lokal(env, format_putar);
    return 0;
}

/* Siapkan DSP pada laju aliran yang berhasil, menerapkan lagi
 * semua nilai UI yang tersimpan (nus_dsp_siapkan mereset
 * target, jadi tanpa ini fallback 44100 kehilangan setelan). */
static void dsp_siapkan_laju(int laju) {
    int kanal;
    nus_dsp_siapkan(&app.dsp, (double)laju, 2);
    app.dsp_siap = 1;
    app.dsp_laju = laju;
    nus_dsp_reset(&app.dsp);
    if (app.eq_jumlah > 0)
        nus_dsp_atur_band(&app.dsp, app.eq_jumlah,
                          app.eq_frekuensi, app.eq_nilai);
    nus_dsp_atur_crossover(&app.dsp, app.crossover_ui[0][0],
                           app.crossover_ui[0][1],
                           app.crossover_ui[0][2],
                           app.crossover_ui[0][3]);
    nus_dsp_atur_titik_crossover(&app.dsp,
                                 app.crossover_titik_ui[0],
                                 app.crossover_kemiringan_ui[0]);
    nus_dsp_atur_potong_frekuensi(&app.dsp, app.potong_bawah_ui,
                                  app.potong_atas_ui);
    nus_dsp_atur_mixer(&app.dsp, app.mixer_kiri_ui,
                       app.mixer_kanan_ui, app.mixer_seimbang_ui);
    nus_dsp_atur_kompresor(&app.dsp, app.komp_nyala_ui,
                           app.komp_ambang_ui, app.komp_rasio_ui,
                           app.komp_serang_ui, app.komp_lepas_ui,
                           app.komp_lutut_lembut_ui,
                           app.komp_penguat_ui);
    nus_dsp_atur_bass_panjang(&app.dsp, app.bass_kekuatan_ui,
                              app.bass_ekor_ui);
    nus_dsp_atur_gema(&app.dsp, app.gema_nyala_ui,
                      app.gema_waktu_ui > 0 ? app.gema_waktu_ui
                                            : 150.0,
                      app.gema_campuran_ui > 0
                          ? app.gema_campuran_ui : 35.0);
    /* Volume HP diterapkan volume_terapkan saat DSP
     * menyala; di sini tidak ada gain digital tambahan. */
    for (kanal = 0; kanal < 2; kanal++)
        nus_dsp_atur_eq_channel(&app.dsp, kanal,
                                app.channel_eq_aktif[kanal],
                                app.channel_eq_jumlah[kanal],
                                app.channel_eq_frekuensi[kanal],
                                app.channel_eq_nilai[kanal]);
}

/* Dipanggil di LayananTangkap setelah foreground service jalan. */
static int dsp_mulai_aliran(JNIEnv *env) {
    jobject manajer = NULL, proyeksi = NULL, pendengar = NULL;
    jobject handler = NULL, looper = NULL, builder = NULL;
    jobject config = NULL, format = NULL, rekam = NULL;
    jobject atribut_builder = NULL, atribut = NULL, putar = NULL;
    jobject penyangga = NULL, penyangga_putar = NULL;
    jclass kelas;
    jmethodID id;
    FnCallObjectMethod panggil_objek;
    FnNewObject buat;
    int laju_berhasil = 0, percobaan;
    static const int laju_coba[2] = {48000, 44100};
    const char *kelas_builder_tangkap =
        "android/media/AudioPlaybackCaptureConfiguration$Builder";

    const char *tahap = "mengambil izin proyeksi";
    app.sebab_gagal[0] = '\0';
    app.eksepsi_terakhir[0] = '\0';
    panggil_objek = (FnCallObjectMethod)tabel_jni(env)[34];
    buat = (FnNewObject)tabel_jni(env)[28];

    /* Izin suara harus benar-benar diberikan sebelum tangkap;
     * tanpa itu AudioRecord gagal diam-diam di sebagian HP. */
    if (!izin_diberikan(env, "android.permission.RECORD_AUDIO")) {
        tahap = "izin suara belum diberikan";
        snprintf(app.sebab_gagal, sizeof(app.sebab_gagal),
                 "RECORD_AUDIO belum diberikan");
        goto gagal;
    }
    umumkan_tahap(env, TAHAP_AMBIL_PROYEKSI);
    manajer = layanan_sistem(env, app.layanan_java, "media_projection");
    if (!manajer) goto gagal;
    id = metode_dari(env, "android/media/projection/MediaProjectionManager",
                     "getMediaProjection",
                     "(ILandroid/content/Intent;)"
                     "Landroid/media/projection/MediaProjection;");
    if (!id) goto gagal;
    proyeksi = panggil_objek(env, manajer, id, app.dsp_kode_hasil,
                             app.dsp_data_izin);
    /* Token persetujuan sekali pakai (Android 14): jangan
     * pernah dipakai ulang pada mulai layanan berikutnya. */
    jni_hapus_global(env, &app.dsp_data_izin);
    app.dsp_kode_hasil = 0;
    if (jni_ada_eksepsi(env) || !proyeksi) goto gagal;

    /* Daftarkan callback berhenti (wajib Android 14+). */
    pendengar = buat_objek_paket(env, "PendengarProyeksi");
    kelas = jni_kelas(env, "android/os/Looper");
    if (kelas) {
        FnGetStaticMethodID get_statis =
            (FnGetStaticMethodID)tabel_jni(env)[113];
        FnCallStaticObjectMethod panggil_statis =
            (FnCallStaticObjectMethod)tabel_jni(env)[114];
        jmethodID id_looper = get_statis(env, kelas, "getMainLooper",
                                         "()Landroid/os/Looper;");
        if (id_looper && !jni_ada_eksepsi(env)) {
            looper = panggil_statis(env, kelas, id_looper);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, looper);
                looper = NULL;
            }
        }
        jni_hapus_lokal(env, kelas);
    }
    if (looper) {
        kelas = jni_kelas(env, "android/os/Handler");
        if (kelas) {
            jmethodID ctor = jni_metode(env, kelas, "<init>",
                                        "(Landroid/os/Looper;)V");
            if (ctor) {
                handler = buat(env, kelas, ctor, looper);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, handler);
                    handler = NULL;
                }
            }
            jni_hapus_lokal(env, kelas);
        }
    }
    if (!pendengar || !handler) goto gagal;
    tahap = "mendaftarkan penangkap";
    umumkan_tahap(env, TAHAP_DAFTAR_PENANGKAP);
    id = metode_dari(env, "android/media/projection/MediaProjection",
                     "registerCallback",
                     "(Landroid/media/projection/"
                     "MediaProjection$Callback;Landroid/os/Handler;)V");
    if (!id) goto gagal;
    {
        FnCallVoidMethod panggil_void =
            (FnCallVoidMethod)tabel_jni(env)[61];
        panggil_void(env, proyeksi, id, pendengar, handler);
        /* Wajib terdaftar sebelum tangkap suara (Android 14+);
         * kegagalan di sini fatal, jangan lanjut setengah jalan. */
        if (jni_ada_eksepsi(env)) goto gagal;
    }

    tahap = "menyiapkan penangkap suara";
    umumkan_tahap(env, TAHAP_SIAP_PENANGKAP);
    /* Konfigurasi tangkap: usage MEDIA(1), GAME(14), UNKNOWN(0),
     * Keluaran aksesibilitas tidak ikut tertangkap, jadi
     * tidak dobel/umpan tanpa excludeUid v32. */
    kelas = jni_kelas(env, kelas_builder_tangkap);
    if (!kelas) goto gagal;
    id = jni_metode(env, kelas, "<init>",
                    "(Landroid/media/projection/MediaProjection;)V");
    if (id) builder = buat(env, kelas, id, proyeksi);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env) || !builder) goto gagal;
    if (!builder_int(env, builder, kelas_builder_tangkap,
                     "addMatchingUsage",
                     "(I)Landroid/media/"
                     "AudioPlaybackCaptureConfiguration$Builder;", 1) ||
        !builder_int(env, builder, kelas_builder_tangkap,
                     "addMatchingUsage",
                     "(I)Landroid/media/"
                     "AudioPlaybackCaptureConfiguration$Builder;", 14) ||
        !builder_int(env, builder, kelas_builder_tangkap,
                     "addMatchingUsage",
                     "(I)Landroid/media/"
                     "AudioPlaybackCaptureConfiguration$Builder;", 0))
        goto gagal;
    config = builder_bangun(env, builder, kelas_builder_tangkap,
                            "()Landroid/media/"
                            "AudioPlaybackCaptureConfiguration;");
    jni_hapus_lokal(env, builder);
    builder = NULL;
    if (!config) goto gagal;

    tahap = "menyiapkan pemutar hasil";
    umumkan_tahap(env, TAHAP_SIAP_PEMUTAR);
    /* Keluaran v33: USAGE_ASSISTANCE_ACCESSIBILITY, jalur
     * v30 yang terbukti bunyi satu suara di HP bos. */
    atribut_builder = buat_objek(env, "android/media/AudioAttributes$Builder",
                                 "()V");
    if (!atribut_builder) goto gagal;
    if (!builder_int(env, atribut_builder,
                     "android/media/AudioAttributes$Builder", "setUsage",
                     "(I)Landroid/media/AudioAttributes$Builder;",
                     11 /* USAGE_ASSISTANCE_ACCESSIBILITY */) ||
        !builder_int(env, atribut_builder,
                     "android/media/AudioAttributes$Builder",
                     "setContentType",
                     "(I)Landroid/media/AudioAttributes$Builder;",
                     2 /* CONTENT_TYPE_MUSIC */) ||
        !builder_int(env, atribut_builder,
                     "android/media/AudioAttributes$Builder",
                     "setAllowedCapturePolicy",
                     "(I)Landroid/media/AudioAttributes$Builder;",
                     3 /* ALLOW_CAPTURE_BY_NONE */))
        goto gagal;
    atribut = builder_bangun(env, atribut_builder,
                             "android/media/AudioAttributes$Builder",
                             "()Landroid/media/AudioAttributes;");
    jni_hapus_lokal(env, atribut_builder);
    atribut_builder = NULL;
    if (!atribut) goto gagal;

    /* Penyangga langsung tangkap + hasil 1024 frame
     * PCM16 stereo. */
    kelas = jni_kelas(env, "java/nio/ByteBuffer");
    if (!kelas) goto gagal;
    {
        FnGetStaticMethodID get_statis =
            (FnGetStaticMethodID)tabel_jni(env)[113];
        FnCallStaticObjectMethod panggil_statis =
            (FnCallStaticObjectMethod)tabel_jni(env)[114];
        jmethodID id_alokasi = get_statis(env, kelas, "allocateDirect",
                                          "(I)Ljava/nio/ByteBuffer;");
        if (id_alokasi && !jni_ada_eksepsi(env)) {
            penyangga = panggil_statis(env, kelas, id_alokasi, 4096);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, penyangga);
                penyangga = NULL;
            }
            if (penyangga) {
                penyangga_putar = panggil_statis(
                    env, kelas, id_alokasi, 4096);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, penyangga_putar);
                    penyangga_putar = NULL;
                }
            }
        }
    }
    jni_hapus_lokal(env, kelas);
    if (!penyangga || !penyangga_putar) goto gagal;
    {
        FnGetDirectBufferAddress alamat =
            (FnGetDirectBufferAddress)tabel_jni(env)[230];
        app.dsp_pcm = (short *)alamat(env, penyangga);
        app.dsp_putar_pcm =
            (short *)alamat(env, penyangga_putar);
    }
    if (!app.dsp_pcm || !app.dsp_putar_pcm) goto gagal;
    free(app.dsp_sampel);
    app.dsp_sampel = (float *)malloc(1024 * 2 * sizeof(float));
    if (!app.dsp_sampel) goto gagal;
    app.dsp_penyangga_byte = 4096;
    /* Sampel float dibaca langsung dari memori penyangga: urutan
     * byte harus urutan native, bukan bawaan big-endian ByteBuffer. */
    {
        jclass kelas_order = jni_kelas(env, "java/nio/ByteOrder");
        jobject urutan = NULL;
        if (kelas_order) {
            FnGetStaticMethodID get_statis =
                (FnGetStaticMethodID)tabel_jni(env)[113];
            FnCallStaticObjectMethod panggil_statis =
                (FnCallStaticObjectMethod)tabel_jni(env)[114];
            jmethodID id_native = get_statis(
                env, kelas_order, "nativeOrder",
                "()Ljava/nio/ByteOrder;");
            if (id_native && !jni_ada_eksepsi(env)) {
                urutan = panggil_statis(env, kelas_order, id_native);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, urutan);
                    urutan = NULL;
                }
            }
            jni_hapus_lokal(env, kelas_order);
        }
        if (urutan) {
            jmethodID id_order = metode_dari(
                env, "java/nio/ByteBuffer", "order",
                "(Ljava/nio/ByteOrder;)Ljava/nio/ByteBuffer;");
            if (id_order) {
                jobject hasil = panggil_objek(env, penyangga, id_order,
                                              urutan);
                jni_hapus_lokal(env, hasil);
                jni_ada_eksepsi(env);
                hasil = panggil_objek(env, penyangga_putar,
                                      id_order, urutan);
                jni_hapus_lokal(env, hasil);
                jni_ada_eksepsi(env);
            }
            jni_hapus_lokal(env, urutan);
        }
    }

    /* Coba 48000 Hz dulu, lalu 44100 Hz bila build/state/start
     * gagal. Tiap percobaan memeriksa getMinBufferSize,
     * getState, getRecordingState, dan getPlayState (nama API
     * yang benar) dan mencatat sebab persisnya. */
    tahap = "memulai aliran suara";
    umumkan_tahap(env, TAHAP_MULAI_ALIRAN);
    for (percobaan = 0; percobaan < 2; percobaan++) {
        if (dsp_coba_aliran(env, config, atribut,
                            laju_coba[percobaan], &rekam, &putar,
                            &format, &tahap)) {
            laju_berhasil = laju_coba[percobaan];
            break;
        }
        LOGE("percobaan aliran %d Hz gagal: %s",
             laju_coba[percobaan], app.sebab_gagal);
    }
    if (!laju_berhasil) goto gagal;

    /* Simpan sebagai rujukan global sebelum utas audio jalan. */
    app.dsp_proyeksi = jni_jadikan_global(env, proyeksi);
    app.dsp_pendengar_proyeksi = jni_jadikan_global(env, pendengar);
    app.dsp_rekam = jni_jadikan_global(env, rekam);
    app.dsp_putar = jni_jadikan_global(env, putar);
    app.dsp_penyangga = jni_jadikan_global(env, penyangga);
    app.dsp_penyangga_putar =
        jni_jadikan_global(env, penyangga_putar);
    if (!app.dsp_proyeksi || !app.dsp_rekam || !app.dsp_putar ||
        !app.dsp_penyangga || !app.dsp_penyangga_putar) {
        catat_sebab_eksepsi("rujukan global aliran DSP");
        goto gagal;
    }

    dsp_siapkan_laju(laju_berhasil);

    app.berhenti_audio = 0;
    {
        int kode_utas = pthread_create(&app.utas_audio, NULL,
                                       utas_audio_main, NULL);
        if (kode_utas != 0) {
            snprintf(app.sebab_gagal, sizeof(app.sebab_gagal),
                     "pthread_create kode %d", kode_utas);
            goto gagal;
        }
    }
    app.utas_audio_jalan = 1;

    app.dsp_suara_tertangkap = 0;
    app.dsp_keadaan = DSP_MENYALA;
    LOGI("DSP murni menyala: tangkap %d Hz stereo, %d band biquad",
         laju_berhasil, app.eq_jumlah);
    dsp_perbarui_status(1, 0);
    umumkan_tahap(env, "DSP Murni menyala");

    jni_hapus_lokal(env, manajer);
    jni_hapus_lokal(env, proyeksi);
    jni_hapus_lokal(env, pendengar);
    jni_hapus_lokal(env, handler);
    jni_hapus_lokal(env, looper);
    jni_hapus_lokal(env, config);
    jni_hapus_lokal(env, format);
    jni_hapus_lokal(env, rekam);
    jni_hapus_lokal(env, atribut);
    jni_hapus_lokal(env, putar);
    jni_hapus_lokal(env, penyangga);
    jni_hapus_lokal(env, penyangga_putar);
    return 1;

gagal:
    if (!app.sebab_gagal[0] && app.eksepsi_terakhir[0])
        snprintf(app.sebab_gagal, sizeof(app.sebab_gagal), "%s",
                 app.eksepsi_terakhir);
    /* Objek yang belum sempat jadi rujukan global tetap harus
     * dihentikan/dilepas; yang sudah global dibersihkan
     * dsp_bersihkan() lewat dsp_gagal(). */
    if (rekam && !app.dsp_rekam) {
        panggil_void(env, rekam, "android/media/AudioRecord",
                     "stop", "()V");
        panggil_void(env, rekam, "android/media/AudioRecord",
                     "release", "()V");
    }
    if (putar && !app.dsp_putar) {
        panggil_void(env, putar, "android/media/AudioTrack",
                     "stop", "()V");
        panggil_void(env, putar, "android/media/AudioTrack",
                     "release", "()V");
    }
    if (proyeksi && !app.dsp_proyeksi)
        panggil_void(env, proyeksi,
                     "android/media/projection/MediaProjection",
                     "stop", "()V");
    jni_hapus_lokal(env, manajer);
    jni_hapus_lokal(env, proyeksi);
    jni_hapus_lokal(env, pendengar);
    jni_hapus_lokal(env, handler);
    jni_hapus_lokal(env, looper);
    jni_hapus_lokal(env, builder);
    jni_hapus_lokal(env, config);
    jni_hapus_lokal(env, format);
    jni_hapus_lokal(env, rekam);
    jni_hapus_lokal(env, atribut_builder);
    jni_hapus_lokal(env, atribut);
    jni_hapus_lokal(env, putar);
    jni_hapus_lokal(env, penyangga);
    jni_hapus_lokal(env, penyangga_putar);
    dsp_gagal(env, tahap);
    return 0;
}

/* PendingIntent siaran aksi notifikasi ke PenerimaAksi
 * hasil generator DEX, extra "aksi" membedakan tombolnya. */
static jobject buat_pending_aksi(JNIEnv *env, jobject layanan,
                                 const char *aksi, int kode) {
    jobject intent = NULL, pending = NULL;
    jclass kelas_penerima = kelas_paket(env, "PenerimaAksi");
    jclass kelas_intent = jni_kelas(env, "android/content/Intent");
    jmethodID id;
    FnNewObject buat = (FnNewObject)tabel_jni(env)[28];
    FnCallObjectMethod panggil_objek =
        (FnCallObjectMethod)tabel_jni(env)[34];
    if (kelas_penerima && kelas_intent) {
        id = jni_metode(
            env, kelas_intent, "<init>",
            "(Landroid/content/Context;Ljava/lang/Class;)V");
        if (id) {
            intent = buat(env, kelas_intent, id, layanan,
                          kelas_penerima);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, intent);
                intent = NULL;
            }
        }
    }
    jni_hapus_lokal(env, kelas_penerima);
    jni_hapus_lokal(env, kelas_intent);
    if (intent) {
        jmethodID id_set = metode_dari(
            env, "android/content/Intent", "setAction",
            "(Ljava/lang/String;)Landroid/content/Intent;");
        jmethodID id_extra = metode_dari(
            env, "android/content/Intent", "putExtra",
            "(Ljava/lang/String;Ljava/lang/String;)"
            "Landroid/content/Intent;");
        jobject kunci = jni_teks(env, "aksi");
        jobject nilai = jni_teks(env, aksi);
        char nama_aksi_teks[64];
        jobject nama_aksi;
        snprintf(nama_aksi_teks, sizeof(nama_aksi_teks),
                 "id.pla.%s.AKSI_NOTIFIKASI",
                 app.paket_media ? "media" : "equalizer");
        nama_aksi = jni_teks(env, nama_aksi_teks);
        jobject hasil;
        if (id_set && nama_aksi) {
            hasil = panggil_objek(env, intent, id_set, nama_aksi);
            jni_hapus_lokal(env, hasil);
            jni_ada_eksepsi(env);
        }
        if (id_extra && kunci && nilai) {
            hasil = panggil_objek(env, intent, id_extra, kunci,
                                  nilai);
            jni_hapus_lokal(env, hasil);
            jni_ada_eksepsi(env);
        }
        jni_hapus_lokal(env, kunci);
        jni_hapus_lokal(env, nilai);
        jni_hapus_lokal(env, nama_aksi);
        {
            jclass kelas = jni_kelas(env,
                                     "android/app/PendingIntent");
            if (kelas) {
                FnGetStaticMethodID get_statis =
                    (FnGetStaticMethodID)tabel_jni(env)[113];
                FnCallStaticObjectMethod panggil_statis =
                    (FnCallStaticObjectMethod)tabel_jni(env)[114];
                jmethodID id_pending = get_statis(
                    env, kelas, "getBroadcast",
                    "(Landroid/content/Context;ILandroid/content/"
                    "Intent;I)Landroid/app/PendingIntent;");
                if (id_pending && !jni_ada_eksepsi(env)) {
                    pending = panggil_statis(
                        env, kelas, id_pending, layanan, kode,
                        intent,
                        0x08000000 /* UPDATE_CURRENT */ |
                        0x04000000 /* IMMUTABLE */);
                    if (jni_ada_eksepsi(env)) {
                        jni_hapus_lokal(env, pending);
                        pending = NULL;
                    }
                }
                jni_hapus_lokal(env, kelas);
            }
        }
        jni_hapus_lokal(env, intent);
    }
    return pending;
}
static void tambah_aksi_notifikasi(JNIEnv *env, jobject builder,
                                    int ikon, const char *label,
                                    jobject pending) {
    jobject label_java;
    jmethodID id_aksi;
    if (!builder || !pending) return;
    label_java = jni_teks(env, label);
    id_aksi = metode_dari(
        env, "android/app/Notification$Builder", "addAction",
        "(ILjava/lang/CharSequence;Landroid/app/PendingIntent;)"
        "Landroid/app/Notification$Builder;");
    if (id_aksi && label_java) {
        FnCallObjectMethod panggil_objek =
            (FnCallObjectMethod)tabel_jni(env)[34];
        jobject hasil = panggil_objek(env, builder, id_aksi, ikon,
                                      label_java, pending);
        jni_hapus_lokal(env, hasil);
        jni_ada_eksepsi(env);
    }
    jni_hapus_lokal(env, label_java);
}

/* Notifikasi tetap layanan latar: kanal dibuat dulu, ikon sah,
 * ketuk notifikasi membuka MainActivity (PendingIntent immutable,
 * wajib Android 12+). Mengembalikan rujukan lokal atau NULL. */
static jobject buat_notifikasi_latar(JNIEnv *env, jobject layanan,
                                     const char *judul,
                                     const char *teks, int menyala) {
    jobject manajer_notif = NULL, kanal = NULL, builder = NULL;
    jobject notifikasi = NULL, nama_kanal = NULL, id_kanal = NULL;
    jobject intent = NULL, pending = NULL;
    jobject pending_aksi = NULL;
    jobject label_aksi = NULL;
    jclass kelas;
    jmethodID id;
    FnNewObject buat = (FnNewObject)tabel_jni(env)[28];
    FnCallVoidMethod panggil_void = (FnCallVoidMethod)tabel_jni(env)[61];

    /* Kanal baru (v45): kanal lama "nusantara_dsp" dibuat
     * IMPORTANCE_LOW dan kepentingan kanal yang sudah ada
     * tidak bisa dinaikkan dari kode, jadi notifikasi
     * teredam di laci. Kanal baru IMPORTANCE_DEFAULT. */
    id_kanal = jni_teks(env, "pla_equalizer");
    nama_kanal = jni_teks(env, "PlaEqualizer");
    manajer_notif = layanan_sistem(env, layanan, "notification");
    kelas = jni_kelas(env, "android/app/NotificationChannel");
    if (kelas && id_kanal && nama_kanal) {
        id = jni_metode(env, kelas, "<init>",
                        "(Ljava/lang/String;Ljava/lang/CharSequence;I)V");
        if (id) {
            kanal = buat(env, kelas, id, id_kanal, nama_kanal,
                         3 /* IMPORTANCE_DEFAULT */);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, kanal);
                kanal = NULL;
            }
        }
        jni_hapus_lokal(env, kelas);
    }
    if (manajer_notif && kanal) {
        id = metode_dari(env, "android/app/NotificationManager",
                         "createNotificationChannel",
                         "(Landroid/app/NotificationChannel;)V");
        if (id) {
            panggil_void(env, manajer_notif, id, kanal);
            jni_ada_eksepsi(env);
        }
    }
    /* PendingIntent buka MainActivity: FLAG_ACTIVITY_NEW_TASK |
     * FLAG_ACTIVITY_CLEAR_TOP pada Intent, FLAG_UPDATE_CURRENT |
     * FLAG_IMMUTABLE pada PendingIntent. */
    {
        jclass kelas_utama = kelas_paket(env, "MainActivity");
        jclass kelas_intent = jni_kelas(env, "android/content/Intent");
        if (kelas_utama && kelas_intent) {
            id = jni_metode(
                env, kelas_intent, "<init>",
                "(Landroid/content/Context;Ljava/lang/Class;)V");
            if (id) {
                intent = buat(env, kelas_intent, id, layanan,
                              kelas_utama);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, intent);
                    intent = NULL;
                }
            }
        }
        jni_hapus_lokal(env, kelas_utama);
        jni_hapus_lokal(env, kelas_intent);
    }
    if (intent) {
        jmethodID id_flags = metode_dari(
            env, "android/content/Intent", "addFlags",
            "(I)Landroid/content/Intent;");
        if (id_flags) {
            FnCallObjectMethod panggil_objek =
                (FnCallObjectMethod)tabel_jni(env)[34];
            jobject hasil = panggil_objek(
                env, intent, id_flags,
                0x10000000 /* NEW_TASK */ | 0x04000000 /* CLEAR_TOP */);
            jni_hapus_lokal(env, hasil);
            jni_ada_eksepsi(env);
        }
        kelas = jni_kelas(env, "android/app/PendingIntent");
        if (kelas) {
            FnGetStaticMethodID get_statis =
                (FnGetStaticMethodID)tabel_jni(env)[113];
            FnCallStaticObjectMethod panggil_statis =
                (FnCallStaticObjectMethod)tabel_jni(env)[114];
            jmethodID id_pending = get_statis(
                env, kelas, "getActivity",
                "(Landroid/content/Context;ILandroid/content/Intent;I)"
                "Landroid/app/PendingIntent;");
            if (id_pending && !jni_ada_eksepsi(env)) {
                pending = panggil_statis(
                    env, kelas, id_pending, layanan, 0, intent,
                    0x08000000 /* UPDATE_CURRENT */ |
                    0x04000000 /* IMMUTABLE */);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, pending);
                    pending = NULL;
                }
            }
            jni_hapus_lokal(env, kelas);
        }
    }
    /* Aksi notifikasi (v30 Matikan/Nyalakan, v35 tambah
     * Volume Naik/Turun): jalan pasti bos mengubah Volume
     * DSP dari notifikasi tanpa tombol volume HP. Label
     * persis terbaca TalkBack sebagai tombol notifikasi. */
    pending_aksi = buat_pending_aksi(
        env, layanan, menyala ? "matikan" : "nyalakan",
        menyala ? 4107 : 4108);
    label_aksi = jni_teks(env, menyala ? "Matikan" : "Nyalakan");
    kelas = jni_kelas(env, "android/app/Notification$Builder");
    if (kelas && id_kanal) {
        id = jni_metode(env, kelas, "<init>",
                        "(Landroid/content/Context;Ljava/lang/String;)V");
        if (id) {
            builder = buat(env, kelas, id, layanan, id_kanal);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, builder);
                builder = NULL;
            }
        }
        jni_hapus_lokal(env, kelas);
    }
    if (builder) {
        builder_teks(env, builder, "android/app/Notification$Builder",
                     "setContentTitle",
                     "(Ljava/lang/CharSequence;)"
                     "Landroid/app/Notification$Builder;",
                     judul);
        builder_teks(env, builder, "android/app/Notification$Builder",
                     "setContentText",
                     "(Ljava/lang/CharSequence;)"
                     "Landroid/app/Notification$Builder;",
                     teks);
        builder_int(env, builder, "android/app/Notification$Builder",
                    "setSmallIcon",
                    "(I)Landroid/app/Notification$Builder;",
                    0x01080024 /* android.R.drawable.ic_media_play */);
        builder_int(env, builder, "android/app/Notification$Builder",
                    "setOngoing",
                    "(Z)Landroid/app/Notification$Builder;",
                    menyala ? 1 : 0);
        builder_teks(env, builder, "android/app/Notification$Builder",
                     "setCategory",
                     "(Ljava/lang/String;)"
                     "Landroid/app/Notification$Builder;",
                     "service");
        builder_int(env, builder, "android/app/Notification$Builder",
                    "setVisibility",
                    "(I)Landroid/app/Notification$Builder;",
                    1 /* VISIBILITY_PUBLIC */);
        tambah_aksi_notifikasi(
            env, builder,
            menyala ? 0x01080025 /* ic_media_pause */
                    : 0x01080024 /* ic_media_play */,
            menyala ? "Matikan" : "Nyalakan", pending_aksi);
        if (pending)
            builder_objek(env, builder,
                          "android/app/Notification$Builder",
                          "setContentIntent",
                          "(Landroid/app/PendingIntent;)"
                          "Landroid/app/Notification$Builder;",
                          pending);
        notifikasi = builder_bangun(env, builder,
                                    "android/app/Notification$Builder",
                                    "()Landroid/app/Notification;");
    }
    jni_hapus_lokal(env, manajer_notif);
    jni_hapus_lokal(env, kanal);
    jni_hapus_lokal(env, builder);
    jni_hapus_lokal(env, nama_kanal);
    jni_hapus_lokal(env, id_kanal);
    jni_hapus_lokal(env, intent);
    jni_hapus_lokal(env, pending);
    jni_hapus_lokal(env, pending_aksi);
    jni_hapus_lokal(env, label_aksi);
    return notifikasi;
}

/* startForeground bertipe (mediaProjection 0x20 / mediaPlayback
 * 0x2) dengan notifikasi tetap di atas. */
static int mulai_foreground_dengan(JNIEnv *env, jobject layanan,
                                   int id_notifikasi, int tipe,
                                   const char *judul,
                                   const char *teks) {
    jobject notifikasi = buat_notifikasi_latar(env, layanan, judul,
                                               teks, 1);
    jmethodID id;
    FnCallVoidMethod panggil_void = (FnCallVoidMethod)tabel_jni(env)[61];
    int ok = 0;
    if (notifikasi) {
        id = metode_dari(env, "android/app/Service", "startForeground",
                         "(ILandroid/app/Notification;I)V");
        if (id) {
            panggil_void(env, layanan, id, id_notifikasi,
                         notifikasi, tipe);
            ok = !jni_ada_eksepsi(env);
        }
    }
    jni_hapus_lokal(env, notifikasi);
    return ok;
}

/* Teks notifikasi wajib menyebut preset aktif + kelompok,
 * jumlah band, dan mode (laporan bos: hanya "16 Band",
 * preset tidak muncul). Judulnya "PlaEqualizer menyala",
 * jadi terbaca mis. "PlaEqualizer menyala, Preset Dangdut
 * Bulat 1, Preset Dangdut Koplo, 16 Band, DSP Murni,
 * Volume DSP 100%". */
static void teks_notifikasi_isi(char *teks, int ukuran,
                                int mode_dsp) {
    (void)mode_dsp;
    if (app.cerdas_keterangan[0] &&
        strcmp(app.cerdas_keterangan, "Mesin Cerdas mati") != 0)
        snprintf(teks, ukuran,
                 "Preset %s, %s, %d Band, Seketika, %s",
                 app.preset_nama[0] ? app.preset_nama : "Datar",
                 app.preset_kelompok[0] ? app.preset_kelompok
                                        : "Preset Umum",
                 app.eq_jumlah > 0 ? app.eq_jumlah : 16,
                 app.cerdas_keterangan);
    else
        snprintf(teks, ukuran,
                 "Preset %s, %s, %d Band, Seketika",
                 app.preset_nama[0] ? app.preset_nama : "Datar",
                 app.preset_kelompok[0] ? app.preset_kelompok
                                        : "Preset Umum",
                 app.eq_jumlah > 0 ? app.eq_jumlah : 16);
}
static jobject buat_notifikasi_latar(JNIEnv *env, jobject layanan,
                                     const char *judul,
                                     const char *teks, int menyala);
/* Perbarui notifikasi DSP yang sedang menyala (preset/band/
 * mode/volume berubah) tanpa memulai ulang layanan. */
static void dsp_perbarui_notifikasi(JNIEnv *env) {
    jobject manajer, notifikasi;
    char teks[192];
    if (!env || app.dsp_keadaan != DSP_MENYALA ||
        !app.layanan_java)
        return;
    teks_notifikasi_isi(teks, sizeof(teks), 1);
    notifikasi = buat_notifikasi_latar(
        env, app.layanan_java, "PlaEqualizer menyala", teks, 1);
    if (!notifikasi) return;
    manajer = layanan_sistem(env, app.layanan_java,
                             "notification");
    if (manajer) {
        jmethodID id = metode_dari(
            env, "android/app/NotificationManager", "notify",
            "(ILandroid/app/Notification;)V");
        if (id) {
            FnCallVoidMethod panggil =
                (FnCallVoidMethod)tabel_jni(env)[61];
            panggil(env, manajer, id, ID_NOTIFIKASI, notifikasi);
            jni_ada_eksepsi(env);
        }
        jni_hapus_lokal(env, manajer);
    }
    jni_hapus_lokal(env, notifikasi);
}

/* Notifikasi + startForeground tipe mediaProjection (DSP Murni). */
static int dsp_mulai_foreground(JNIEnv *env) {
    char teks[192];
    teks_notifikasi_isi(teks, sizeof(teks), 1);
    return mulai_foreground_dengan(env, app.layanan_java,
                                   ID_NOTIFIKASI, 0x20,
                                   "PlaEqualizer menyala", teks);
}

/* ---------- layanan latar mode Seketika (v12) ---------- */
/* Pengguna: latar belakang belum aktif — aplikasi ditutup dari
 * daftar terakhir, equalizer langsung mati, karena proses mati
 * dan efek global DynamicsProcessing ikut lepas. Seketika kini
 * memulai foreground service tipe mediaPlayback dengan notifikasi
 * tetap; proses dijaga hidup saat recents ditutup / layar dikunci.
 * Batas jujur: "paksa berhenti" di pengaturan dan sebagian
 * penghemat baterai OEM tetap bisa mematikannya; bila itu terjadi
 * status kembali jujur mati (lihat native_eq_layanan_hancur). */

static void eq_teks_notifikasi(char *teks, int ukuran) {
    teks_notifikasi_isi(teks, ukuran, 0);
}

/* Minta Android memulai LayananEq. Mengembalikan 1 bila permintaan
 * terkirim (atau sudah aktif/diminta); kegagalan eksepsi -> 0 dan
 * pemanggil melepas efek agar status tidak mengaku menyala. */
static int eq_layanan_mulai(JNIEnv *env) {
    jclass kelas_layanan, kelas_intent;
    jobject intent = NULL, hasil = NULL;
    jmethodID ctor, id_mulai;
    FnNewObject buat;
    FnCallObjectMethod panggil_objek;
    if (!env) return 0;
    if (app.eq_layanan_aktif || app.eq_layanan_diminta) return 1;
    if (!app.aktivitas_java) {
        /* Jalur NativeActivity lama tanpa MainActivity DEX:
         * efek saja, tanpa layanan latar. */
        LOGE("Seketika tanpa MainActivity: tanpa layanan latar");
        return 1;
    }
    buat = (FnNewObject)tabel_jni(env)[28];
    panggil_objek = (FnCallObjectMethod)tabel_jni(env)[34];
    kelas_layanan = kelas_paket(env, "LayananEq");
    kelas_intent = jni_kelas(env, "android/content/Intent");
    if (kelas_layanan && kelas_intent) {
        ctor = jni_metode(env, kelas_intent, "<init>",
                          "(Landroid/content/Context;Ljava/lang/Class;)V");
        if (ctor) {
            intent = buat(env, kelas_intent, ctor,
                          app.aktivitas_java, kelas_layanan);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, intent);
                intent = NULL;
            }
        }
    }
    jni_hapus_lokal(env, kelas_layanan);
    jni_hapus_lokal(env, kelas_intent);
    if (!intent) return 0;
    id_mulai = metode_dari(env, "android/content/Context",
                           "startForegroundService",
                           "(Landroid/content/Intent;)"
                           "Landroid/content/ComponentName;");
    if (id_mulai)
        hasil = panggil_objek(env, app.aktivitas_java, id_mulai,
                              intent);
    jni_hapus_lokal(env, intent);
    jni_hapus_lokal(env, hasil);
    if (jni_ada_eksepsi(env) || !id_mulai) {
        LOGE("startForegroundService LayananEq ditolak");
        return 0;
    }
    app.eq_layanan_diminta = 1;
    LOGI("LayananEq diminta (foreground mediaPlayback)");
    return 1;
}

/* Hentikan layanan latar Seketika dan notifikasinya. */
static void eq_layanan_hentikan(JNIEnv *env) {
    if (app.tunda_aksi == TUNDA_LAYANAN_EQ)
        app.tunda_aksi = TUNDA_TIDAK_ADA;
    app.eq_layanan_diminta = 0;
    app.eq_layanan_aktif = 0;
    if (env && app.layanan_eq_java) {
        jmethodID id = metode_dari(env, "android/app/Service",
                                   "stopForeground", "(I)V");
        FnCallVoidMethod panggil = (FnCallVoidMethod)tabel_jni(env)[61];
        if (id) {
            panggil(env, app.layanan_eq_java, id, 1 /* REMOVE */);
            jni_ada_eksepsi(env);
        }
        panggil_void(env, app.layanan_eq_java, "android/app/Service",
                     "stopSelf", "()V");
    }
    jni_hapus_global(env, &app.layanan_eq_java);
}

/* Matikan Seketika sepenuhnya: efek global + layanan latar. */
static void eq_matikan_total(void) {
    JNIEnv *env = jni_env_utas();
    eq_lepas_objek();
    if (env) eq_layanan_hentikan(env);
    else {
        app.eq_layanan_diminta = 0;
        app.eq_layanan_aktif = 0;
    }
}

/* Perbarui teks notifikasi tetap (mis. jumlah band berubah)
 * tanpa memulai ulang layanan. */
static void eq_perbarui_notifikasi(JNIEnv *env) {
    jobject manajer, notifikasi;
    jmethodID id;
    char teks[192];
    jobject konteks = app.layanan_eq_java
        ? app.layanan_eq_java : app.aktivitas_java;
    if (!env || !konteks) return;
    eq_teks_notifikasi(teks, sizeof(teks));
    notifikasi = buat_notifikasi_latar(env, konteks,
                                       "PlaEqualizer menyala", teks,
                                       1);
    if (!notifikasi) return;
    manajer = layanan_sistem(env, konteks, "notification");
    if (manajer) {
        id = metode_dari(env, "android/app/NotificationManager",
                         "notify", "(ILandroid/app/Notification;)V");
        if (id) {
            FnCallVoidMethod panggil =
                (FnCallVoidMethod)tabel_jni(env)[61];
            panggil(env, manajer, id, ID_NOTIFIKASI_EQ, notifikasi);
            jni_ada_eksepsi(env);
        }
        jni_hapus_lokal(env, manajer);
    }
    jni_hapus_lokal(env, notifikasi);
}

/* Notifikasi mati tetap dipasang sesudah dimatikan dari
 * notifikasi, dengan aksi "Nyalakan", agar bos bisa menyalakan
 * lagi tanpa membuka aplikasi. */
static void pasang_notifikasi_mati(JNIEnv *env, jobject konteks) {
    jobject manajer, notifikasi;
    jmethodID id;
    char teks[192];
    if (!env || !konteks) return;
    app.notifikasi_mati_ada = 1;
    teks_notifikasi_isi(teks, sizeof(teks),
                        0);
    notifikasi = buat_notifikasi_latar(env, konteks,
                                       "PlaEqualizer mati", teks,
                                       0);
    if (!notifikasi) return;
    manajer = layanan_sistem(env, konteks, "notification");
    if (manajer) {
        id = metode_dari(env, "android/app/NotificationManager",
                         "notify", "(ILandroid/app/Notification;)V");
        if (id) {
            FnCallVoidMethod panggil =
                (FnCallVoidMethod)tabel_jni(env)[61];
            panggil(env, manajer, id,
                    ID_NOTIFIKASI_EQ,
                    notifikasi);
            jni_ada_eksepsi(env);
        }
        jni_hapus_lokal(env, manajer);
    }
    jni_hapus_lokal(env, notifikasi);
}

/* Jadwalkan aksi izin berikutnya ~1 detik lagi lewat
 * Handler(Looper.getMainLooper()).postDelayed(Runnable, long),
 * agar pengumuman tahap sempat dibacakan TalkBack sebelum dialog
 * sistem muncul dan tidak bentrok dengan startActivityForResult /
 * requestPermissions. Mengembalikan 0 bila penjadwalan gagal;
 * pemanggil lalu menjalankan aksinya segera (cadangan klasik). */
static int jadwalkan_tunda(JNIEnv *env, int aksi) {
    jobject pendengar = NULL, looper = NULL, handler = NULL;
    jclass kelas;
    jmethodID id;
    int ok = 0;
    pendengar = buat_objek_paket(env, "PendengarTunda");
    kelas = jni_kelas(env, "android/os/Looper");
    if (kelas) {
        FnGetStaticMethodID get_statis =
            (FnGetStaticMethodID)tabel_jni(env)[113];
        FnCallStaticObjectMethod panggil_statis =
            (FnCallStaticObjectMethod)tabel_jni(env)[114];
        jmethodID id_looper = get_statis(env, kelas, "getMainLooper",
                                         "()Landroid/os/Looper;");
        if (id_looper && !jni_ada_eksepsi(env)) {
            looper = panggil_statis(env, kelas, id_looper);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, looper);
                looper = NULL;
            }
        }
        jni_hapus_lokal(env, kelas);
    }
    if (looper) {
        kelas = jni_kelas(env, "android/os/Handler");
        if (kelas) {
            FnNewObject buat = (FnNewObject)tabel_jni(env)[28];
            jmethodID ctor = jni_metode(env, kelas, "<init>",
                                        "(Landroid/os/Looper;)V");
            if (ctor) {
                handler = buat(env, kelas, ctor, looper);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, handler);
                    handler = NULL;
                }
            }
            jni_hapus_lokal(env, kelas);
        }
    }
    if (pendengar && handler) {
        id = metode_dari(env, "android/os/Handler", "postDelayed",
                         "(Ljava/lang/Runnable;J)Z");
        if (id) {
            FnCallBooleanMethod panggil =
                (FnCallBooleanMethod)tabel_jni(env)[37];
            app.tunda_aksi = aksi;
            /* jlong di varargs harus long long, bukan int. */
            /* Mesin Cerdas dianalisis tiap 200 ms agar
             * pukulan kick DJ (128 BPM = 469 ms) tidak
             * terlewat selang satu dan tempo terbaca separuh;
             * aksi izin lain tetap 1 detik. */
            ok = panggil(env, handler, id, pendengar,
                         (long long)(aksi == TUNDA_CERDAS
                                         ? 200 : 1000)) != 0;
            if (jni_ada_eksepsi(env)) ok = 0;
            if (!ok) app.tunda_aksi = TUNDA_TIDAK_ADA;
        }
    }
    jni_hapus_lokal(env, pendengar);
    jni_hapus_lokal(env, looper);
    jni_hapus_lokal(env, handler);
    return ok;
}

/* Buka dialog MediaProjection bentuk paling klasik:
 * MediaProjectionManager.createScreenCaptureIntent() tanpa
 * argumen, lalu Activity.startActivityForResult(intent, kode).
 * v8 memakai konfigurasi proyeksi API 34 dan crash di HP
 * pengguna justru saat dialog mulai muncul; v9 membuangnya
 * sepenuhnya dan kembali ke bentuk klasik ini. */
static int dsp_buka_dialog_proyeksi(JNIEnv *env) {
    jobject manajer = layanan_sistem(env, app.aktivitas_java,
                                     "media_projection");
    jobject intent = NULL;
    jmethodID id;
    FnCallObjectMethod panggil_objek;
    FnCallVoidMethod panggil_void;
    if (!manajer) return 0;
    panggil_objek = (FnCallObjectMethod)tabel_jni(env)[34];
    /* Android 14+: kunci ke seluruh layar resmi
     * (MediaProjectionConfig.createConfigForDefaultDisplay)
     * agar tangkapan suara mencakup semua aplikasi, bukan
     * satu aplikasi pilihan yang bisa sunyi. Di bawah 34
     * bentuk klasik tanpa argumen. */
    if (sdk_versi(env) >= 34) {
        jclass kelas_config = jni_kelas(
            env, "android/media/projection/MediaProjectionConfig");
        jobject config = NULL;
        if (kelas_config) {
            FnGetStaticMethodID get_statis =
                (FnGetStaticMethodID)tabel_jni(env)[113];
            FnCallStaticObjectMethod panggil_statis =
                (FnCallStaticObjectMethod)tabel_jni(env)[114];
            jmethodID id_config = get_statis(
                env, kelas_config, "createConfigForDefaultDisplay",
                "()Landroid/media/projection/MediaProjectionConfig;");
            if (id_config && !jni_ada_eksepsi(env)) {
                config = panggil_statis(env, kelas_config, id_config);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, config);
                    config = NULL;
                }
            }
            jni_hapus_lokal(env, kelas_config);
        }
        if (config) {
            id = metode_dari(
                env, "android/media/projection/MediaProjectionManager",
                "createScreenCaptureIntent",
                "(Landroid/media/projection/MediaProjectionConfig;)"
                "Landroid/content/Intent;");
            if (id) {
                intent = panggil_objek(env, manajer, id, config);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, intent);
                    intent = NULL;
                }
            }
            jni_hapus_lokal(env, config);
        }
    }
    if (!intent) {
        id = metode_dari(env,
                         "android/media/projection/"
                         "MediaProjectionManager",
                         "createScreenCaptureIntent",
                         "()Landroid/content/Intent;");
        if (id) {
            intent = panggil_objek(env, manajer, id);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, intent);
                intent = NULL;
            }
        }
    }
    jni_hapus_lokal(env, manajer);
    if (!intent) return 0;
    id = metode_dari(env, "android/app/Activity",
                     "startActivityForResult",
                     "(Landroid/content/Intent;I)V");
    if (!id) {
        jni_hapus_lokal(env, intent);
        return 0;
    }
    panggil_void = (FnCallVoidMethod)tabel_jni(env)[61];
    panggil_void(env, app.aktivitas_java, id, intent,
                 KODE_IZIN_PROYEKSI);
    jni_hapus_lokal(env, intent);
    if (jni_ada_eksepsi(env)) return 0;
    LOGI("tahap izin: dialog bagikan layar dibuka");
    return 1;
}

static int dsp_minta_proyeksi(JNIEnv *env) {
    umumkan_tahap(env, TAHAP_DIALOG_LAYAR);
    app.dsp_keadaan = DSP_TUNGGU_PROYEKSI;
    if (jadwalkan_tunda(env, TUNDA_PROYEKSI)) return 1;
    if (dsp_buka_dialog_proyeksi(env)) return 1;
    app.dsp_keadaan = DSP_MATI;
    return 0;
}

static int izin_diberikan(JNIEnv *env, const char *izin_nama) {
    jmethodID id = metode_dari(env, "android/content/Context",
                               "checkSelfPermission",
                               "(Ljava/lang/String;)I");
    jobject izin;
    FnCallIntMethod panggil;
    int hasil;
    if (!id || !app.aktivitas_java) return 0;
    izin = jni_teks(env, izin_nama);
    if (!izin) return 0;
    panggil = (FnCallIntMethod)tabel_jni(env)[49];
    hasil = panggil(env, app.aktivitas_java, id, izin);
    jni_hapus_lokal(env, izin);
    if (jni_ada_eksepsi(env)) return 0;
    return hasil == 0; /* PERMISSION_GRANTED */
}

/* Kirim requestPermissions untuk SATU izin saja. v8 meminta
 * RECORD_AUDIO + POST_NOTIFICATIONS sekaligus dalam satu array;
 * v9 memintanya berurutan satu per satu (bentuk paling klasik),
 * jadi dialog izin tidak bertumpuk dengan dialog proyeksi. */
static int kirim_minta_izin(JNIEnv *env, const char *izin_nama,
                                int kode) {
    jclass kelas_teks = jni_kelas(env, "java/lang/String");
    jarray daftar;
    jobject izin;
    jmethodID id;
    FnNewObjectArray buat_array;
    FnSetObjectArrayElement atur_elemen;
    FnCallVoidMethod panggil_void;
    if (!kelas_teks) return 0;
    buat_array = (FnNewObjectArray)tabel_jni(env)[172];
    atur_elemen = (FnSetObjectArrayElement)tabel_jni(env)[174];
    daftar = buat_array(env, 1, kelas_teks, NULL);
    jni_hapus_lokal(env, kelas_teks);
    if (jni_ada_eksepsi(env) || !daftar) return 0;
    izin = jni_teks(env, izin_nama);
    if (!izin) {
        jni_hapus_lokal(env, daftar);
        return 0;
    }
    atur_elemen(env, daftar, 0, izin);
    jni_hapus_lokal(env, izin);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, daftar);
        return 0;
    }
    id = metode_dari(env, "android/app/Activity", "requestPermissions",
                     "([Ljava/lang/String;I)V");
    if (!id) {
        jni_hapus_lokal(env, daftar);
        return 0;
    }
    panggil_void = (FnCallVoidMethod)tabel_jni(env)[61];
    panggil_void(env, app.aktivitas_java, id, daftar, kode);
    jni_hapus_lokal(env, daftar);
    if (jni_ada_eksepsi(env)) return 0;
    LOGI("tahap izin: requestPermissions %s kode %d", izin_nama, kode);
    return 1;
}

static int dsp_minta_izin_satu(JNIEnv *env, const char *izin_nama,
                               int kode, int keadaan, int aksi_tunda,
                               const char *tahap) {
    (void)izin_nama; (void)kode;
    umumkan_tahap(env, tahap);
    app.dsp_keadaan = keadaan;
    if (jadwalkan_tunda(env, aksi_tunda)) return 1;
    /* Penjadwalan gagal: jalankan segera seperti aplikasi klasik. */
    {
        int ok = 0;
        if (aksi_tunda == TUNDA_IZIN_REKAM)
            ok = kirim_minta_izin(
                env, "android.permission.RECORD_AUDIO",
                KODE_IZIN_REKAM);
        else if (aksi_tunda == TUNDA_IZIN_NOTIF)
            ok = kirim_minta_izin(
                env, "android.permission.POST_NOTIFICATIONS",
                KODE_IZIN_NOTIF);
        if (!ok) app.dsp_keadaan = DSP_MATI;
        return ok;
    }
}

/* Lanjut sesudah RECORD_AUDIO diberikan: POST_NOTIFICATIONS
 * (Android 13+) diminta terpisah, baru dialog proyeksi. Izin
 * notifikasi yang ditolak tidak menggagalkan DSP. */
static int dsp_lanjut_setelah_rekam(JNIEnv *env) {
    if (sdk_versi(env) >= 33 &&
        !izin_diberikan(env,
                            "android.permission.POST_NOTIFICATIONS"))
        return dsp_minta_izin_satu(
            env, "android.permission.POST_NOTIFICATIONS",
            KODE_IZIN_NOTIF, DSP_TUNGGU_IZIN_NOTIF, TUNDA_IZIN_NOTIF,
            TAHAP_IZIN_NOTIF);
    return dsp_minta_proyeksi(env);
}

/* Host dsp_murni_nyalakan(): mulai alur izin berurutan
 * RECORD_AUDIO -> POST_NOTIFICATIONS -> dialog MediaProjection.
 * Mengembalikan 1 bila alur dimulai atau sudah menyala; status
 * akhir diperbarui ke Nusantara saat hasil izin/aliran diketahui. */
static int dsp_nyalakan(void) {
    JNIEnv *env = jni_env_utas();
    if (!env || !app.mode_dex || !app.aktivitas_java) {
        LOGE("DSP murni butuh MainActivity jalur tangkap");
        return 0;
    }
    if (app.dsp_keadaan == DSP_MENYALA) {
        umumkan(env, "DSP Murni sudah menyala");
        return 1;
    }
    if (app.dsp_keadaan != DSP_MATI) {
        /* Keadaan menunggu yang macet (mis. dialog ditutup tanpa
         * hasil sampai ke kita) dulu membuat Nyalakan tidak
         * bereaksi sama sekali. Sekarang diumumkan dan alur
         * dimulai ulang dari awal seperti aplikasi acuan. */
        umumkan(env, "DSP belum jalan, memulai lagi dari awal");
        dsp_bersihkan(env, 1);
    }
    if (sdk_versi(env) < 29) {
        LOGE("DSP murni butuh Android 10+ (SDK %d)", app.sdk);
        return 0;
    }
    app.eksepsi_terakhir[0] = '\0';
    app.sebab_gagal[0] = '\0';
    app.mode_terakhir = 1;
    eq_matikan_total(); /* jangan dobel dengan mode Seketika */
    if (!izin_diberikan(env, "android.permission.RECORD_AUDIO"))
        return dsp_minta_izin_satu(
            env, "android.permission.RECORD_AUDIO", KODE_IZIN_REKAM,
            DSP_TUNGGU_IZIN_REKAM, TUNDA_IZIN_REKAM, TAHAP_IZIN_SUARA);
    return dsp_lanjut_setelah_rekam(env);
}

static void dsp_matikan(void) {
    if (app.dsp_keadaan == DSP_MATI && !app.volume_diredam) return;
    dsp_bersihkan(jni_env_utas(), 1);
    dsp_perbarui_status(0, 0);
}

/* ---------- gambar perangkat lunak ---------- */
static int jepit_int(int x, int bawah, int atas) {
    if (x < bawah) return bawah;
    if (x > atas) return atas;
    return x;
}
static int bulat_int(double x) {
    if (!(x > -1000000.0)) return -1000000; /* NaN / sangat kecil */
    if (x > 1000000.0) return 1000000;
    return (int)floor(x + 0.5);
}

static void isi_kotak(double x, double y, double lebar, double tinggi,
                      int r, int g, int b) {
    int x0, y0, x1, y1, xx, yy;
    unsigned int warna;
    if (!app.sedang_menggambar || !app.piksel) return;
    x0 = jepit_int(bulat_int(x), 0, app.lebar);
    y0 = jepit_int(bulat_int(y), 0, app.tinggi);
    x1 = jepit_int(bulat_int(x + lebar), 0, app.lebar);
    y1 = jepit_int(bulat_int(y + tinggi), 0, app.tinggi);
    warna = 0xff000000u | ((unsigned int)jepit_int(b, 0, 255) << 16) |
            ((unsigned int)jepit_int(g, 0, 255) << 8) |
            (unsigned int)jepit_int(r, 0, 255);
    for (yy = y0; yy < y1; yy++) {
        unsigned int *baris = app.piksel + yy * app.langkah;
        for (xx = x0; xx < x1; xx++) baris[xx] = warna;
    }
}

/* Kotak sudut membulat + campuran alpha untuk tampilan lebih
   profesional dan huruf lebih halus (v14). */
static void isi_piksel_alpha(int x, int y, int r, int g, int b,
                             double alpha) {
    unsigned int lama, baru;
    int lr, lg, lb;
    if (!app.sedang_menggambar || !app.piksel) return;
    if (x < 0 || y < 0 || x >= app.lebar || y >= app.tinggi) return;
    if (alpha <= 0.0) return;
    if (alpha > 1.0) alpha = 1.0;
    lama = app.piksel[y * app.langkah + x];
    lr = (int)(lama & 0xffu);
    lg = (int)((lama >> 8) & 0xffu);
    lb = (int)((lama >> 16) & 0xffu);
    baru = 0xff000000u |
        ((unsigned int)(lb + (jepit_int(b,0,255) - lb) * alpha) << 16) |
        ((unsigned int)(lg + (jepit_int(g,0,255) - lg) * alpha) << 8) |
        (unsigned int)(lr + (jepit_int(r,0,255) - lr) * alpha);
    app.piksel[y * app.langkah + x] = baru;
}

static void isi_kotak_bulat(double x, double y, double lebar,
                            double tinggi, double radius,
                            int r, int g, int b) {
    int x0, y0, x1, y1, xx, yy;
    if (!app.sedang_menggambar || !app.piksel) return;
    if (radius > lebar / 2) radius = lebar / 2;
    if (radius > tinggi / 2) radius = tinggi / 2;
    if (radius < 0) radius = 0;
    x0 = jepit_int(bulat_int(x), 0, app.lebar);
    y0 = jepit_int(bulat_int(y), 0, app.tinggi);
    x1 = jepit_int(bulat_int(x + lebar), 0, app.lebar);
    y1 = jepit_int(bulat_int(y + tinggi), 0, app.tinggi);
    for (yy = y0; yy < y1; yy++) {
        for (xx = x0; xx < x1; xx++) {
            double cx = xx + 0.5, cy = yy + 0.5;
            double dx = 0.0, dy = 0.0, jarak;
            if (cx < x + radius) dx = x + radius - cx;
            else if (cx > x + lebar - radius)
                dx = cx - (x + lebar - radius);
            if (cy < y + radius) dy = y + radius - cy;
            else if (cy > y + tinggi - radius)
                dy = cy - (y + tinggi - radius);
            jarak = sqrt(dx * dx + dy * dy);
            if (jarak <= radius)
                isi_piksel_alpha(xx, yy, r, g, b,
                                 radius - jarak + 0.5);
        }
    }
}

static const unsigned char *pola_huruf(char c) {
    int i;
    for (i = 0; FONT_URUTAN[i]; i++)
        if (FONT_URUTAN[i] == c) return FONT_POLAR[i];
    for (i = 0; FONT_URUTAN[i]; i++)
        if (FONT_URUTAN[i] == '?') return FONT_POLAR[i];
    return FONT_POLAR[0];
}

static void gambar_teks(double x, double y, double ukuran,
                        const char *teks, int r, int g, int b) {
    /* Lebar maju tiap huruf = 6*skala = 0,6*ukuran, tinggi huruf
     * 7*skala = 0,7*ukuran. Tata letak Nusantara menghitung lebar
     * teks sebagai panjang * ukuran * 0,6; keduanya harus sama
     * agar teks tidak meluber keluar tombol/layar. */
    double skala = ukuran / 10.0;
    double kursor = x;
    int i, baris, kolom;
    if (!(skala >= 1.0)) skala = 1.0; /* NaN / terlalu kecil */
    if (skala > 64.0) skala = 64.0;
    if (!teks) return;
    for (i = 0; teks[i]; i++) {
        const unsigned char *pola;
        if (teks[i] == '\n') {
            kursor = x;
            y += ukuran * 0.85;
            continue;
        }
        pola = pola_huruf(teks[i]);
        int x0 = bulat_int(kursor), y0 = bulat_int(y);
        int x1 = bulat_int(kursor + 5.0 * skala) + 1;
        int y1 = bulat_int(y + 7.0 * skala) + 1;
        int xx, yy, sx, sy;
        /* Anti-alias: cakupan pola huruf dicuplik 3x3 per piksel
           dan dicampur alpha, huruf tampak lebih halus. */
        for (yy = y0; yy < y1; yy++) {
            for (xx = x0; xx < x1; xx++) {
                int kena = 0;
                for (sy = 0; sy < 3; sy++) {
                    for (sx = 0; sx < 3; sx++) {
                        double px = (xx + (sx + 0.5) / 3.0 - kursor) /
                                    skala;
                        double py = (yy + (sy + 0.5) / 3.0 - y) /
                                    skala;
                        kolom = (int)floor(px);
                        baris = (int)floor(py);
                        if (kolom >= 0 && kolom < 5 &&
                            baris >= 0 && baris < 7 &&
                            (pola[baris] & (1 << (4 - kolom))))
                            kena++;
                    }
                }
                if (kena > 0)
                    isi_piksel_alpha(xx, yy, r, g, b, kena / 9.0);
            }
        }
        kursor += 6.0 * skala;
    }
}

/* Catat satu elemen aksesibilitas dari gambar() Nusantara.
 * Ditampung dulu di elemen_baru, baru disahkan gambar_ulang()
 * setelah gambar() selesai, agar provider tidak membaca daftar
 * setengah jadi. */
static void catat_elemen(int jenis, int indeks, double x, double y,
                         double lebar, double tinggi, int nilai,
                         const char *label) {
    ElemenAkses *e;
    int i;
    if (app.jumlah_elemen_baru >= ELEMEN_MAKS) return;
    if (!(lebar > 0) || !(tinggi > 0)) return; /* NaN / nol */
    e = &app.elemen_baru[app.jumlah_elemen_baru++];
    e->jenis = jenis;
    e->indeks = indeks;
    /* Bulatkan berbasis tepi kanan/bawah agar sel yang bersebelahan
     * tidak menyisakan celah 1 px untuk jelajah sentuh TalkBack
     * (tumpang tindih 1 px tidak apa-apa, celah mati yang buruk). */
    e->x = (int)x;
    e->y = (int)y;
    e->lebar = (int)(x + lebar + 0.5) - e->x;
    e->tinggi = (int)(y + tinggi + 0.5) - e->y;
    e->nilai = nilai;
    e->isi[0] = '\0';
    e->label[0] = '\0';
    if (label) {
        for (i = 0; label[i] && i < (int)sizeof(e->label) - 1; i++)
            e->label[i] = label[i];
        e->label[i] = '\0';
    }
}

/* ---------- fungsi host untuk Nusantara ---------- */
static void baca_teks_java(JNIEnv *env, jobject teks_java,
                           char *buf, int ukuran);
static void cetak_log(void *userdata, const char *teks) {
    (void)userdata;
    LOGI("%s", teks);
}

/* Nyalakan Seketika (dipakai tombol aplikasi dan aksi
 * notifikasi). Mengembalikan 1 bila efek menyala. */
static int seketika_nyalakan(void) {
    JNIEnv *env = jni_env_utas();
    if (env) umumkan_tahap(env, TAHAP_SEKETIKA_MULAI);
    if (env) umumkan_tahap(env, TAHAP_SEKETIKA_EFEK);
    if (!eq_nyalakan()) {
        if (env) umumkan(env, PESAN_GAGAL_SEKETIKA);
        return 0;
    }
    app.notifikasi_mati_ada = 0;
    /* Izin notifikasi (v45): sejak Android 13 notifikasi
     * layanan latar tidak muncul di laci tanpa
     * POST_NOTIFICATIONS, dan izin itu dulu hanya diminta
     * di alur DSP yang sudah dilepas, jadi notifikasi
     * Seketika tidak pernah muncul di HP bos. Minta di
     * sini, sekali per penyalaan bila belum diberikan;
     * ditolak pun efek tetap menyala. */
    if (env && app.aktivitas_java && sdk_versi(env) >= 33 &&
        !izin_diberikan(env,
                        "android.permission.POST_NOTIFICATIONS")) {
        umumkan_tahap(env, TAHAP_IZIN_NOTIF);
        kirim_minta_izin(env,
                         "android.permission.POST_NOTIFICATIONS",
                         KODE_IZIN_NOTIF);
    }
    /* Layanan latar menjaga proses + efek tetap hidup saat
     * aplikasi ditutup dari recents. Pengumumannya diberi
     * jeda ~1 detik sebelum startForegroundService dipanggil
     * agar tahapnya sempat terdengar. Bila layanan latar
     * gagal, efek TETAP menyala dan diumumkan jujur bahwa
     * latar belakang tidak aktif (v13): mematikan efek yang
     * sudah jalan hanya karena layanan latar ditolak adalah
     * perilaku v12 yang membuat pengguna kehilangan
     * equalizernya; yang paling aman adalah suara tetap
     * terequalizer selama aplikasi terbuka, dengan
     * keterangan yang jelas. */
    if (env) umumkan_tahap(env, TAHAP_SEKETIKA_LAYANAN);
    if (env && jadwalkan_tunda(env, TUNDA_LAYANAN_EQ))
        return 1;
    if (!env || !eq_layanan_mulai(env)) {
        if (env) umumkan(env, PESAN_SEKETIKA_TANPA_LATAR);
        return 1;
    }
    return 1;
}

/* Jalur HP + media + internet + basis data v3 (berkas
 * sendiri agar perbaikan di sana tidak menyentuh jalur EQ). */
#include "jalur_hp.h"

/* Mesin toko (pasang/lepas/unduh/notifikasi/periksa latar)
 * untuk PlaUjiToko dan PLA Store Nusantara. */
#include "jalur_toko.h"

/* Mesin browser sendiri: pengurai HTML + JavaScript subset. */
#include "jalur_browser.h"

static NusValue host_nusantara(NusVM *vm, void *userdata, const char *nama,
                               NusValue *args, int argc) {
    (void)vm; (void)userdata;
    if (strcmp(nama, "layar_lebar") == 0)
        return nus_angka(app.lebar > 0 ? app.lebar : 1080);
    if (strcmp(nama, "layar_tinggi") == 0)
        return nus_angka(app.tinggi > 0 ? app.tinggi : 2400);
    if (strcmp(nama, "gambar_latar") == 0) {
        if (argc >= 3)
            isi_kotak(0, 0, app.lebar, app.tinggi,
                      (int)nus_ke_angka(args[0]),
                      (int)nus_ke_angka(args[1]),
                      (int)nus_ke_angka(args[2]));
        return nus_kosong();
    }
    if (strcmp(nama, "gambar_kotak") == 0) {
        if (argc >= 7)
            isi_kotak(nus_ke_angka(args[0]), nus_ke_angka(args[1]),
                      nus_ke_angka(args[2]), nus_ke_angka(args[3]),
                      (int)nus_ke_angka(args[4]),
                      (int)nus_ke_angka(args[5]),
                      (int)nus_ke_angka(args[6]));
        return nus_kosong();
    }
    if (strcmp(nama, "gambar_teks") == 0) {
        if (argc >= 7)
            gambar_teks(nus_ke_angka(args[0]), nus_ke_angka(args[1]),
                        nus_ke_angka(args[2]), nus_ke_teks(args[3]),
                        (int)nus_ke_angka(args[4]),
                        (int)nus_ke_angka(args[5]),
                        (int)nus_ke_angka(args[6]));
        return nus_kosong();
    }
    if (strcmp(nama, "gambar_kotak_bulat") == 0) {
        if (argc >= 8)
            isi_kotak_bulat(nus_ke_angka(args[0]),
                            nus_ke_angka(args[1]),
                            nus_ke_angka(args[2]),
                            nus_ke_angka(args[3]),
                            nus_ke_angka(args[4]),
                            (int)nus_ke_angka(args[5]),
                            (int)nus_ke_angka(args[6]),
                            (int)nus_ke_angka(args[7]));
        return nus_kosong();
    }
    if (strcmp(nama, "atur_crossover_channel") == 0) {
        if (argc >= 10) {
            int kanal = (int)nus_ke_angka(args[0]);
            int j;
            if (kanal < 0) kanal = 0;
            if (kanal > 1) kanal = 1;
            for (j = 0; j < 4; j++) {
                app.crossover_ui[kanal][j] =
                    nus_ke_angka(args[1 + j]);
                app.crossover_titik_ui[kanal][j] =
                    nus_ke_angka(args[5 + j]);
            }
            app.crossover_kemiringan_ui[kanal] =
                nus_ke_angka(args[9]);
            if (app.eq_menyala) eq_terapkan_rantai();
        }
        return nus_angka(0);
    }
    if (strcmp(nama, "atur_potong_frekuensi") == 0) {
        if (argc >= 2) {
            app.potong_bawah_ui = nus_ke_angka(args[0]);
            app.potong_atas_ui = nus_ke_angka(args[1]);
            if (app.eq_menyala) eq_terapkan();
        }
        return nus_kosong();
    }
    if (strcmp(nama, "atur_eq_channel") == 0) {
        /* kanal, aktif, jumlah, frekuensi[], nilai[] dB */
        if (argc >= 5) {
            int kanal = (int)nus_ke_angka(args[0]);
            int jumlah = (int)nus_ke_angka(args[2]);
            int i;
            if (kanal < 0) kanal = 0;
            if (kanal > 1) kanal = 1;
            if (jumlah > BAND_MAKS) jumlah = BAND_MAKS;
            if (jumlah < 0) jumlah = 0;
            app.channel_eq_aktif[kanal] =
                nus_ke_angka(args[1]) != 0.0;
            app.channel_eq_jumlah[kanal] = jumlah;
            for (i = 0; i < jumlah; i++) {
                app.channel_eq_frekuensi[kanal][i] =
                    nus_ke_angka(nus_daftar_ambil(args[3], i));
                app.channel_eq_nilai[kanal][i] =
                    nus_ke_angka(nus_daftar_ambil(args[4], i));
                if (app.channel_eq_frekuensi[kanal][i] <= 0)
                    app.channel_eq_frekuensi[kanal][i] = 20;
                if (app.channel_eq_nilai[kanal][i] < -20)
                    app.channel_eq_nilai[kanal][i] = -20;
                if (app.channel_eq_nilai[kanal][i] > 20)
                    app.channel_eq_nilai[kanal][i] = 20;
            }
            if (app.eq_menyala) eq_terapkan();
        }
        return nus_kosong();
    }
    if (strcmp(nama, "atur_mixer") == 0) {
        if (argc >= 3) {
            app.mixer_kiri_ui = nus_ke_angka(args[0]);
            app.mixer_kanan_ui = nus_ke_angka(args[1]);
            app.mixer_seimbang_ui = nus_ke_angka(args[2]);
            if (app.eq_menyala) eq_terapkan();
        }
        return nus_kosong();
    }
    if (strcmp(nama, "atur_low_mid_high") == 0) {
        if (argc >= 4) {
            int kanal = (int)nus_ke_angka(args[0]);
            int j;
            if (kanal < 0) kanal = 0;
            if (kanal > 1) kanal = 1;
            for (j = 0; j < 3; j++) {
                double v = nus_ke_angka(args[1 + j]);
                if (v < 0) v = 0;
                if (v > 100) v = 100;
                app.mixer_lmh_ui[kanal][j] = v;
            }
            app.mixer_lmh_siap = 1;
            if (app.eq_menyala) eq_terapkan();
        }
        return nus_angka(app.eq_menyala
                             ? app.mixer_kanal_status : 0);
    }
    if (strcmp(nama, "atur_gema") == 0) {
        if (argc >= 3) {
            app.gema_nyala_ui = nus_ke_angka(args[0]) != 0.0;
            app.gema_waktu_ui = nus_ke_angka(args[1]);
            app.gema_campuran_ui = nus_ke_angka(args[2]);
            if (app.gema_waktu_ui < 20) app.gema_waktu_ui = 20;
            if (app.gema_waktu_ui > 1000)
                app.gema_waktu_ui = 1000;
            if (app.gema_campuran_ui < 0)
                app.gema_campuran_ui = 0;
            if (app.gema_campuran_ui > 100)
                app.gema_campuran_ui = 100;
            /* Langsung menyala tanpa DSP, juga sebelum
             * Nyalakan utama; Matikan utama melepasnya. */
            gema_terapkan();
        }
        return nus_angka(app.gema_status);
    }
    if (strcmp(nama, "atur_kompresor") == 0) {
        if (argc >= 7) {
            app.komp_nyala_ui = nus_ke_angka(args[0]) != 0.0;
            app.komp_ambang_ui = nus_ke_angka(args[1]);
            app.komp_rasio_ui = nus_ke_angka(args[2]);
            app.komp_serang_ui = nus_ke_angka(args[3]);
            app.komp_lepas_ui = nus_ke_angka(args[4]);
            app.komp_lutut_lembut_ui =
                nus_ke_angka(args[5]) != 0.0;
            app.komp_penguat_ui = nus_ke_angka(args[6]);
            if (app.eq_menyala) eq_terapkan_rantai();
        }
        return nus_kosong();
    }
    if (strcmp(nama, "atur_bass_panjang") == 0) {
        if (argc >= 2) {
            app.bass_kekuatan_ui = nus_ke_angka(args[0]);
            app.bass_ekor_ui = (int)nus_ke_angka(args[1]);
            if (app.eq_menyala) eq_terapkan_rantai();
        }
        return nus_kosong();
    }
    if (strcmp(nama, "atur_info_preset") == 0) {
        if (argc >= 2) {
            const char *nama_preset = nus_ke_teks(args[0]);
            const char *kelompok = nus_ke_teks(args[1]);
            const char *cerdas = argc >= 3
                ? nus_ke_teks(args[2]) : "";
            int cerdas_sebelum_aktif =
                cerdas_aktif_keterangan(app.cerdas_keterangan);
            int berubah =
                strcmp(app.preset_nama,
                       nama_preset ? nama_preset : "") != 0 ||
                strcmp(app.preset_kelompok,
                       kelompok ? kelompok : "") != 0 ||
                strcmp(app.cerdas_keterangan,
                       cerdas ? cerdas : "") != 0;
            snprintf(app.preset_nama, sizeof(app.preset_nama),
                     "%s", nama_preset ? nama_preset : "Datar");
            snprintf(app.preset_kelompok,
                     sizeof(app.preset_kelompok), "%s",
                     kelompok ? kelompok : "Preset Umum");
            snprintf(app.cerdas_keterangan,
                     sizeof(app.cerdas_keterangan), "%s",
                     cerdas ? cerdas : "");
            if (!cerdas_sebelum_aktif &&
                cerdas_aktif_keterangan(app.cerdas_keterangan)) {
                /* Penyalaan baru (termasuk sesudah gagal):
                 * percobaan bersih, jangan warisi bendera
                 * gagal/izin dari penyalaan sebelumnya. */
                JNIEnv *env = jni_env_utas();
                if (env)
                    visualizer_lepas(env, &app.visualizer_cerdas);
                app.cerdas_status = 0;
                app.cerdas_izin_diminta = 0;
                app.cerdas_visualizer_gagal = 0;
            }
            if (strcmp(app.cerdas_keterangan,
                       "Mesin Cerdas mati") == 0) {
                /* Mati: lepas Visualizer dan izinkan percobaan
                 * berikutnya meminta izin/membuat ulang. */
                JNIEnv *env = jni_env_utas();
                if (env)
                    visualizer_lepas(env, &app.visualizer_cerdas);
                app.cerdas_status = 0;
                app.cerdas_izin_diminta = 0;
                app.cerdas_visualizer_gagal = 0;
            }
            {
                /* Mesin Cerdas harus tetap menganalisis saat
                 * bos pindah ke pemutar musik: timer 1 detik
                 * di looper utama, bukan hanya saat gambar.
                 * Status gagal tidak dijadwalkan ulang. */
                JNIEnv *env = jni_env_utas();
                if (env && app.tunda_aksi == TUNDA_TIDAK_ADA &&
                    cerdas_aktif_keterangan(app.cerdas_keterangan))
                    jadwalkan_tunda(env, TUNDA_CERDAS);
            }
            if (berubah) {
                JNIEnv *env = jni_env_utas();
                if (env && app.eq_menyala)
                    eq_perbarui_notifikasi(env);
                if (env && !app.eq_menyala &&
                    app.notifikasi_mati_ada && app.aktivitas_java)
                    pasang_notifikasi_mati(env,
                                           app.aktivitas_java);
            }
        }
        return nus_kosong();
    }

    if (strcmp(nama, "ciri_suara") == 0) {
        /* Mesin Cerdas (v38): ciri spektrum lagu yang sedang
         * diputar dari Visualizer global Android sesi 0.
         * Klasifikasi genre-nya rancangan kita di
         * aplikasi/mesin-cerdas.nus; di sini hanya pengukuran
         * ciri: porsi sub/kick/bass/kendang 300Hz-1kHz/
         * vokal 1-4kHz/treble, energi, tempo dari jarak
         * pukulan rendah, kekuatan pukulan. Dibatasi 4x/detik
         * agar hemat baterai; di antara itu ciri terakhir. */
        JNIEnv *env = jni_env_utas();
        struct timespec w;
        double sekarang = 0;
        NusValue hasil = nus_daftar_baru();
        int i;
        if (clock_gettime(1, &w) == 0)
            sekarang = w.tv_sec * 1000.0 + w.tv_nsec / 1000000.0;
        if (sekarang - app.cerdas_waktu_analisis >= 250.0 &&
            env) {
            jarray fft = NULL;
            signed char *data = NULL;
            double pita[6] = {0};
            int jumlah_bin[6] = {0};
            double total = 0, energi = 0;
            app.cerdas_waktu_analisis = sekarang;
            if (!izin_diberikan(
                    env, "android.permission.RECORD_AUDIO")) {
                /* Minta izin SEKALI per penyalaan dengan
                 * keterangan tertulis di menu; jangan meminta
                 * berulang tiap gambar/timer (dialog bertumpuk
                 * bisa menjatuhkan aplikasi). Gagal aman. */
                app.cerdas_status = 1;
                if (app.aktivitas_java &&
                    !app.cerdas_izin_diminta) {
                    app.cerdas_izin_diminta = 1;
                    kirim_minta_izin(
                        env, "android.permission.RECORD_AUDIO",
                        4106);
                }
                for (i = 0; i < 9; i++) app.cerdas_ciri[i] = 0;
                app.cerdas_ciri[10] = 0.5;
            } else if (app.cerdas_visualizer_gagal) {
                app.cerdas_status = 2;
                for (i = 0; i < 9; i++) app.cerdas_ciri[i] = 0;
                app.cerdas_ciri[10] = 0.5;
            } else {
                app.cerdas_izin_diminta = 0;
                app.cerdas_status = 0;
                if (!app.visualizer_cerdas) {
                    app.visualizer_cerdas = visualizer_buat(env);
                    if (!app.visualizer_cerdas) {
                        app.cerdas_status = 2;
                        app.cerdas_visualizer_gagal = 1;
                    }
                }
                if (app.visualizer_cerdas) {
                    typedef jarray (*FnNewByteArray)(JNIEnv *, int);
                    FnNewByteArray buat_array =
                        (FnNewByteArray)tabel_jni(env)[176];
                    fft = buat_array ? buat_array(env, 512) : NULL;
                    if (!fft || jni_ada_eksepsi(env)) {
                        app.cerdas_status = 2;
                        app.cerdas_visualizer_gagal = 1;
                        visualizer_lepas(env,
                                         &app.visualizer_cerdas);
                    }
                }
                if (fft && !app.cerdas_visualizer_gagal) {
                    jmethodID id = metode_dari(
                        env, "android/media/audiofx/Visualizer",
                        "getFft", "([B)I");
                    FnCallIntMethod panggil =
                        (FnCallIntMethod)tabel_jni(env)[49];
                    FnGetArrayLength panjang_array =
                        (FnGetArrayLength)tabel_jni(env)[171];
                    if (!panjang_array ||
                        panjang_array(env, fft) < 512 ||
                        jni_ada_eksepsi(env)) {
                        app.cerdas_status = 2;
                        app.cerdas_visualizer_gagal = 1;
                    } else if (id && panggil(env,
                                      app.visualizer_cerdas,
                                      id, fft) == 0 &&
                        !jni_ada_eksepsi(env)) {
                        typedef signed char *(*FnGetByte)(
                            JNIEnv *, jarray, unsigned char *);
                        FnGetByte ambil =
                            (FnGetByte)tabel_jni(env)[184];
                        data = ambil ? ambil(env, fft, NULL) : NULL;
                        if (!data) {
                            jni_ada_eksepsi(env);
                            app.cerdas_status = 2;
                            app.cerdas_visualizer_gagal = 1;
                        }
                    } else {
                        jni_ada_eksepsi(env);
                        app.cerdas_status = 2;
                        app.cerdas_visualizer_gagal = 1;
                    }
                    if (app.cerdas_visualizer_gagal)
                        visualizer_lepas(env,
                                         &app.visualizer_cerdas);
                }
                if (data) {
                    for (i = 1; i < 256; i++) {
                        double re = data[i * 2 > 511 ? 511 : i * 2];
                        double im = data[i * 2 + 1 > 511 ? 511
                                                         : i * 2 + 1];
                        double mag = sqrt(re * re + im * im);
                        double f = i * 86.0;
                        int b = f < 60 ? 0 : f < 150 ? 1 :
                                f < 300 ? 2 : f < 1000 ? 3 :
                                f < 4000 ? 4 : 5;
                        pita[b] += mag * mag;
                        jumlah_bin[b]++;
                        if (mag > energi) energi = mag;
                    }
                    {
                        typedef void (*FnReleaseByte)(
                            JNIEnv *, jarray, signed char *, int);
                        FnReleaseByte lepas =
                            (FnReleaseByte)tabel_jni(env)[192];
                        lepas(env, fft, data, 2);
                    }
                }
                jni_hapus_lokal(env, fft);
                /* RMS tiap pita (bukan jumlah): pita lebar
                 * tidak menang hanya karena binnya banyak. */
                for (i = 0; i < 6; i++) {
                    pita[i] = jumlah_bin[i]
                        ? sqrt(pita[i] / jumlah_bin[i]) : 0;
                    total += pita[i];
                }
                if (total > 1.0) {
                    double rendah = (pita[0] + pita[1]) / total;
                    double lonjakan = rendah -
                        app.cerdas_rendah_sebelum;
                    double tempo = 0, pukulan;
                    app.cerdas_energi_rata =
                        app.cerdas_energi_rata * 0.85 +
                        (energi / 128.0) * 0.15;
                    /* Pukulan: lonjakan energi rendah yang
                     * jelas, jarak antar pukulan -> tempo. */
                    if (lonjakan > 0.06 &&
                        sekarang - app.cerdas_pukulan_terakhir >
                            280.0) {
                        if (app.cerdas_pukulan_terakhir > 0) {
                            double jarak = sekarang -
                                app.cerdas_pukulan_terakhir;
                            if (jarak < 1500.0) {
                                app.cerdas_jarak_pukulan
                                    [app.cerdas_jarak_posisi] =
                                    jarak;
                                app.cerdas_jarak_posisi =
                                    (app.cerdas_jarak_posisi + 1) % 8;
                                if (app.cerdas_jarak_jumlah < 8)
                                    app.cerdas_jarak_jumlah++;
                            }
                        }
                        app.cerdas_pukulan_terakhir = sekarang;
                    }
                    if (app.cerdas_jarak_jumlah >= 2) {
                        double jumlah_jarak = 0;
                        int j;
                        for (j = 0; j < app.cerdas_jarak_jumlah;
                             j++)
                            jumlah_jarak +=
                                app.cerdas_jarak_pukulan[j];
                        tempo = 60000.0 /
                            (jumlah_jarak /
                             app.cerdas_jarak_jumlah);
                        while (tempo > 170.0) tempo /= 2.0;
                        while (tempo > 0 && tempo < 55.0)
                            tempo *= 2.0;
                    }
                    pukulan = lonjakan * 6.0;
                    if (pukulan < 0) pukulan = 0;
                    if (pukulan > 1) pukulan = 1;
                    /* Ratakan ciri agar tidak melonjak. */
                    for (i = 0; i < 6; i++)
                        app.cerdas_ciri[i] =
                            app.cerdas_ciri[i] * 0.6 +
                            (pita[i] / total) * 0.4;
                    app.cerdas_ciri[6] =
                        app.cerdas_energi_rata;
                    if (app.cerdas_ciri[6] > 1)
                        app.cerdas_ciri[6] = 1;
                    app.cerdas_ciri[7] = tempo;
                    app.cerdas_ciri[8] =
                        app.cerdas_ciri[8] * 0.7 + pukulan * 0.3;
                    /* Keteraturan pukulan (ciri ke-11): jarak
                     * pukulan yang sama = kick DJ empat
                     * ketukan; jarak acak = kendang/band. */
                    {
                        double rata = 0, ragam = 0, teratur = 0.5;
                        int j;
                        if (app.cerdas_jarak_jumlah >= 3) {
                            for (j = 0;
                                 j < app.cerdas_jarak_jumlah; j++)
                                rata += app.cerdas_jarak_pukulan[j];
                            rata /= app.cerdas_jarak_jumlah;
                            for (j = 0;
                                 j < app.cerdas_jarak_jumlah; j++) {
                                double d =
                                    app.cerdas_jarak_pukulan[j] -
                                    rata;
                                ragam += d * d;
                            }
                            ragam = sqrt(ragam /
                                         app.cerdas_jarak_jumlah);
                            teratur = rata > 0
                                          ? 1.0 - ragam / rata
                                          : 0.5;
                            if (teratur < 0) teratur = 0;
                            if (teratur > 1) teratur = 1;
                        }
                        app.cerdas_ciri[10] = teratur;
                    }
                    app.cerdas_rendah_sebelum = rendah;
                } else {
                    for (i = 0; i < 9; i++)
                        app.cerdas_ciri[i] *= 0.7;
                }
            }
        }
        LOGI("ciri cerdas: %.2f %.2f %.2f %.2f %.2f %.2f "
             "energi %.2f tempo %.0f pukulan %.2f",
             app.cerdas_ciri[0], app.cerdas_ciri[1],
             app.cerdas_ciri[2], app.cerdas_ciri[3],
             app.cerdas_ciri[4], app.cerdas_ciri[5],
             app.cerdas_ciri[6], app.cerdas_ciri[7],
             app.cerdas_ciri[8]);
        for (i = 0; i < 9; i++)
            nus_daftar_tambah(hasil,
                              nus_angka(app.cerdas_ciri[i]));
        /* Unsur ke-10: status 0 ok, 1 butuh izin suara,
         * 2 Visualizer ditolak/gagal (gagal aman tertulis).
         * Unsur ke-11: keteraturan pukulan 0..1. */
        nus_daftar_tambah(hasil, nus_angka(app.cerdas_status));
        nus_daftar_tambah(hasil, nus_angka(app.cerdas_ciri[10]));
        return hasil;
    }
    if (strcmp(nama, "spektrum_teks") == 0) {
        static const char *nama_pita[10] = {
            "31 Hz", "62 Hz", "125 Hz", "250 Hz", "500 Hz",
            "1 kHz", "2 kHz", "4 kHz", "8 kHz", "16 kHz"
        };
        char buf[256];
        {
            /* Seketika: Visualizer sesi global Android. Butuh
             * izin suara; bila belum, minta izinnya dan jelaskan
             * spesifik, bukan menolak fitur. */
            JNIEnv *env = jni_env_utas();
            jobject visualizer;
            jarray fft;
            signed char *data;
            double pita[10] = {0};
            int i, terkuat_v = 0;
            if (!env)
                return nus_teks("Spektrum belum bisa dibaca");
            if (!izin_diberikan(
                    env, "android.permission.RECORD_AUDIO")) {
                if (app.aktivitas_java)
                    kirim_minta_izin(
                        env, "android.permission.RECORD_AUDIO", 4106);
                return nus_teks(
                    "Spektrum butuh izin suara dari Android. "
                    "Setujui izinnya, lalu tekan Spektrum lagi");
            }
            /* Visualizer bukan AudioEffect: buat/lepas lewat
             * kelasnya sendiri (lihat visualizer_buat). */
            visualizer = visualizer_buat(env);
            if (!visualizer)
                return nus_teks(
                    "Spektrum ditolak HP ini di sesi global");
            {
                typedef jarray (*FnNewByteArray)(JNIEnv *, int);
                FnNewByteArray buat_array =
                    (FnNewByteArray)tabel_jni(env)[176];
                fft = buat_array(env, 512);
            }
            if (!fft || jni_ada_eksepsi(env)) {
                visualizer_lepas(env, &visualizer);
                return nus_teks("Spektrum belum bisa dibaca");
            }
            {
                jmethodID id = metode_dari(
                    env, "android/media/audiofx/Visualizer",
                    "getFft", "([B)I");
                FnCallIntMethod panggil =
                    (FnCallIntMethod)tabel_jni(env)[49];
                if (!id || panggil(env, visualizer, id, fft) != 0 ||
                    jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, fft);
                    visualizer_lepas(env, &visualizer);
                    return nus_teks(
                        "Spektrum belum ada suara yang terbaca");
                }
            }
            {
                typedef signed char *(*FnGetByte)(JNIEnv *, jarray,
                                                  unsigned char *);
                FnGetByte ambil = (FnGetByte)tabel_jni(env)[184];
                data = ambil(env, fft, NULL);
            }
            if (data) {
                /* FFT Visualizer: pasangan real/imajiner per bin,
                 * 512 byte = 256 bin, bin ~86 Hz pada 44,1 kHz. */
                for (i = 1; i < 256; i++) {
                    double re = data[i * 2 > 511 ? 511 : i * 2];
                    double im = data[i * 2 + 1 > 511 ? 511 : i * 2 + 1];
                    double mag = re * re + im * im;
                    double f = i * 86.0;
                    int b = f < 44 ? 0 : f < 88 ? 1 : f < 177 ? 2 :
                            f < 354 ? 3 : f < 707 ? 4 : f < 1414 ? 5 :
                            f < 2828 ? 6 : f < 5657 ? 7 :
                            f < 11314 ? 8 : 9;
                    if (mag > pita[b]) pita[b] = mag;
                }
                for (i = 1; i < 10; i++)
                    if (pita[i] > pita[terkuat_v]) terkuat_v = i;
                {
                    typedef void (*FnReleaseByte)(JNIEnv *, jarray,
                                                  signed char *, int);
                    FnReleaseByte lepas =
                        (FnReleaseByte)tabel_jni(env)[192];
                    lepas(env, fft, data, 2 /* JNI_ABORT */);
                }
            }
            jni_hapus_lokal(env, fft);
            visualizer_lepas(env, &visualizer);
            snprintf(buf, sizeof(buf),
                     "Spektrum Seketika: band terkuat %s",
                     nama_pita[terkuat_v]);
            return nus_teks(buf);
        }
    }
    if (strcmp(nama, "catat_tombol") == 0) {
        if (argc >= 5)
            catat_elemen(ELEMEN_TOMBOL, -1, nus_ke_angka(args[0]),
                         nus_ke_angka(args[1]),
                         nus_ke_angka(args[2]),
                         nus_ke_angka(args[3]), 0,
                         nus_ke_teks(args[4]));
        return nus_kosong();
    }
    if (strcmp(nama, "catat_kolom") == 0) {
        if (argc >= 7)
            catat_elemen(ELEMEN_KOLOM, (int)nus_ke_angka(args[0]),
                         nus_ke_angka(args[1]),
                         nus_ke_angka(args[2]),
                         nus_ke_angka(args[3]),
                         nus_ke_angka(args[4]),
                         (int)nus_ke_angka(args[5]),
                         nus_ke_teks(args[6]));
        return nus_kosong();
    }
    if (strcmp(nama, "catat_kolom_teks") == 0) {
        if (argc >= 7) {
            const char *isi = nus_ke_teks(args[5]);
            int i;
            catat_elemen(ELEMEN_KOLOM, (int)nus_ke_angka(args[0]),
                         nus_ke_angka(args[1]),
                         nus_ke_angka(args[2]),
                         nus_ke_angka(args[3]),
                         nus_ke_angka(args[4]), 0,
                         nus_ke_teks(args[6]));
            if (app.jumlah_elemen_baru > 0 && isi) {
                ElemenAkses *e =
                    &app.elemen_baru[app.jumlah_elemen_baru - 1];
                for (i = 0; isi[i] &&
                            i < (int)sizeof(e->isi) - 1; i++)
                    e->isi[i] = isi[i];
                e->isi[i] = '\0';
            }
        }
        return nus_kosong();
    }
    if (strcmp(nama, "simpan_teks") == 0 ||
        strcmp(nama, "baca_teks") == 0) {
        /* Preset Saya tetap sesudah aplikasi ditutup:
         * SharedPreferences Android. */
        JNIEnv *env = jni_env_utas();
        jobject prefs = NULL, editor = NULL;
        jmethodID id;
        if (!env || !app.aktivitas_java)
            return nus_teks("");
        id = metode_dari(env, "android/content/Context",
                         "getSharedPreferences",
                         "(Ljava/lang/String;I)"
                         "Landroid/content/SharedPreferences;");
        if (id) {
            FnCallObjectMethod panggil =
                (FnCallObjectMethod)tabel_jni(env)[34];
            jobject nama_pref = jni_teks(env, "pla_preset");
            prefs = panggil(env, app.aktivitas_java, id,
                            nama_pref, 0);
            jni_hapus_lokal(env, nama_pref);
            jni_ada_eksepsi(env);
        }
        if (!prefs) return nus_teks("");
        if (strcmp(nama, "baca_teks") == 0) {
            /* v44: jangan taruh 64 KB di stack utas frame/UI;
             * stack utas Android kecil dan jalur ini dulu
             * dipanggil dari utama() saat frame pertama. */
            char *buf = (char *)malloc(65536);
            NusValue hasil_teks;
            jobject hasil = NULL;
            id = metode_dari(
                env, "android/content/SharedPreferences",
                "getString",
                "(Ljava/lang/String;Ljava/lang/String;)"
                "Ljava/lang/String;");
            if (id) {
                FnCallObjectMethod panggil =
                    (FnCallObjectMethod)tabel_jni(env)[34];
                jobject kunci = jni_teks(
                    env, argc >= 1 ? nus_ke_teks(args[0]) : "");
                jobject kosong = jni_teks(env, "");
                hasil = panggil(env, prefs, id, kunci, kosong);
                jni_hapus_lokal(env, kunci);
                jni_hapus_lokal(env, kosong);
                jni_ada_eksepsi(env);
            }
            if (!buf) {
                jni_hapus_lokal(env, hasil);
                jni_hapus_lokal(env, prefs);
                return nus_teks("");
            }
            baca_teks_java(env, hasil, buf, 65536);
            jni_hapus_lokal(env, hasil);
            jni_hapus_lokal(env, prefs);
            hasil_teks = nus_teks(buf);
            free(buf);
            return hasil_teks;
        }
        id = metode_dari(env,
                         "android/content/SharedPreferences",
                         "edit",
                         "()Landroid/content/"
                         "SharedPreferences$Editor;");
        if (id) {
            FnCallObjectMethod panggil =
                (FnCallObjectMethod)tabel_jni(env)[34];
            editor = panggil(env, prefs, id);
            jni_ada_eksepsi(env);
        }
        if (editor) {
            id = metode_dari(
                env,
                "android/content/SharedPreferences$Editor",
                "putString",
                "(Ljava/lang/String;Ljava/lang/String;)"
                "Landroid/content/SharedPreferences$Editor;");
            if (id) {
                FnCallObjectMethod panggil =
                    (FnCallObjectMethod)tabel_jni(env)[34];
                jobject kunci = jni_teks(
                    env, argc >= 1 ? nus_ke_teks(args[0]) : "");
                jobject isi = jni_teks(
                    env, argc >= 2 ? nus_ke_teks(args[1]) : "");
                jobject hasil = panggil(env, editor, id,
                                        kunci, isi);
                jni_hapus_lokal(env, hasil);
                jni_hapus_lokal(env, kunci);
                jni_hapus_lokal(env, isi);
                jni_ada_eksepsi(env);
            }
            id = metode_dari(
                env,
                "android/content/SharedPreferences$Editor",
                "apply", "()V");
            if (id) {
                FnCallVoidMethod panggil =
                    (FnCallVoidMethod)tabel_jni(env)[61];
                panggil(env, editor, id);
                jni_ada_eksepsi(env);
            }
            jni_hapus_lokal(env, editor);
        }
        jni_hapus_lokal(env, prefs);
        return nus_angka(1);
    }
    if (strcmp(nama, "catat_status") == 0) {
        const char *teks = argc >= 1 ? nus_ke_teks(args[0]) : NULL;
        int i;
        app.status_akses[0] = '\0';
        if (teks) {
            for (i = 0; teks[i] &&
                        i < (int)sizeof(app.status_akses) - 1; i++)
                app.status_akses[i] = teks[i];
            app.status_akses[i] = '\0';
        }
        return nus_kosong();
    }
    if (strcmp(nama, "atur_eq") == 0) {
        int jumlah = argc >= 1 ? (int)nus_ke_angka(args[0]) : 0;
        int i;
        if (jumlah > BAND_MAKS) jumlah = BAND_MAKS;
        if (jumlah < 0) jumlah = 0;
        app.eq_jumlah = jumlah;
        for (i = 0; i < jumlah; i++) {
            app.eq_frekuensi[i] =
                argc >= 2 ? nus_ke_angka(nus_daftar_ambil(args[1], i)) : 0;
            /* Nilai kolom band dB -20..+20, 0 datar (v38). */
            app.eq_nilai[i] =
                argc >= 3 ? nus_ke_angka(nus_daftar_ambil(args[2], i)) : 0;
            if (app.eq_frekuensi[i] <= 0) app.eq_frekuensi[i] = 20;
            if (app.eq_nilai[i] < -20) app.eq_nilai[i] = -20;
            if (app.eq_nilai[i] > 20) app.eq_nilai[i] = 20;
        }
        eq_terapkan();
        /* Notifikasi tetap mengikuti preset/band/mode terbaru. */
        if (app.eq_menyala) eq_perbarui_notifikasi(jni_env_utas());
        return nus_kosong();
    }
    if (strcmp(nama, "eq_global_nyalakan") == 0)
        return nus_angka(seketika_nyalakan() ? 1 : 0);
    if (strcmp(nama, "eq_global_matikan") == 0) {
        JNIEnv *env = jni_env_utas();
        eq_matikan_total();
        /* Notifikasi mati + aksi Nyalakan juga saat
         * dimatikan dari aplikasi (v45), bukan hanya dari
         * notifikasi. */
        if (env && app.aktivitas_java)
            pasang_notifikasi_mati(env, app.aktivitas_java);
        return nus_kosong();
    }
    if (strcmp(nama, "eq_global_status") == 0)
        return nus_angka(app.eq_menyala ? 1 : 0);
    if (strcmp(nama, "waktu_ms") == 0) {
        struct timespec w;
        if (clock_gettime(1, &w) == 0)
            return nus_angka(w.tv_sec * 1000.0 + w.tv_nsec / 1000000.0);
        return nus_angka(0);
    }
    {
        NusValue hasil_hp;
        if (hp_host_coba(nama, args, argc, &hasil_hp))
            return hasil_hp;
        if (toko_host_coba(nama, args, argc, &hasil_hp))
            return hasil_hp;
        if (browser_host_coba(nama, args, argc, &hasil_hp))
            return hasil_hp;
    }
    return nus_angka(0); /* host tak terdaftar -> 0.0 */
}

static void jadwalkan_sinkron(JNIEnv *env);

/* ---------- gambar ulang (pemanggil memegang mutex) ---------- */
/* Mengembalikan 1 bila frame berhasil diposting. Kegagalan kunci
 * jendela TIDAK menghapus perlu_gambar, agar dicoba lagi — ini
 * perbaikan layar hitam: sebelumnya frame pertama bisa hilang
 * selamanya bila jendela dibuat sebelum looper utas peristiwa siap
 * (bangunkan() tidak berefek) atau kunci jendela gagal sekali. */
static int gambar_ulang(void) {
    ANativeWindow_Buffer penyangga;
    int vm_gagal = 0;
    if (!app.jendela) {
        app.perlu_gambar = 1;
        return 0;
    }
    app.lebar = ANativeWindow_getWidth(app.jendela);
    app.tinggi = ANativeWindow_getHeight(app.jendela);
    /* v44: utama() dijalankan SEBELUM jendela dikunci.
     * Di v43 utama() (termasuk baca SharedPreferences Preset
     * Saya) berjalan sambil memegang kunci jendela frame
     * pertama; di HP bos frame tidak pernah terposting:
     * layar hitam penuh dan TalkBack mentok karena kontrol
     * asli belum pernah disinkronkan. */
    if (app.vm_siap && app.vm && !app.utama_sudah) {
        app.utama_sudah = 1;
        if (!nus_vm_panggil(app.vm, "utama", NULL, 0, NULL)) {
            LOGE("utama() gagal: %s", nus_vm_galat(app.vm));
            vm_gagal = 1;
        }
    }
    if (ANativeWindow_lock(app.jendela, &penyangga, NULL) != 0) {
        app.perlu_gambar = 1;
        return 0;
    }
    if (!penyangga.bits || penyangga.width <= 0 ||
        penyangga.height <= 0 || penyangga.stride < penyangga.width ||
        (penyangga.format != 1 && penyangga.format != 2)) {
        /* Buffer aneh (format bukan RGBA/RGBX 8888): jangan menulis
         * piksel, coba lagi frame berikutnya. */
        LOGE("buffer jendela tidak valid: %dx%d stride %d format %d",
             penyangga.width, penyangga.height, penyangga.stride,
             penyangga.format);
        ANativeWindow_unlockAndPost(app.jendela);
        app.perlu_gambar = 1;
        return 0;
    }
    app.piksel = (unsigned int *)penyangga.bits;
    app.lebar = penyangga.width;
    app.tinggi = penyangga.height;
    app.langkah = penyangga.stride;
    app.sedang_menggambar = 1;
    app.jumlah_elemen_baru = 0;
    if (app.vm_siap && app.vm && !vm_gagal) {
        if (!nus_vm_panggil(app.vm, "gambar", NULL, 0, NULL)) {
            LOGE("gambar() gagal: %s", nus_vm_galat(app.vm));
            vm_gagal = 1;
        }
        if (!vm_gagal && app.jumlah_elemen_baru == 0) {
            /* gambar() tidak mendaftarkan kontrol apa pun:
             * jangan sahkan layar kosong (TalkBack mentok). */
            LOGE("gambar() tanpa elemen aksesibilitas");
            vm_gagal = 1;
        }
        if (!vm_gagal && app.jumlah_elemen_baru > 0) {
            /* Sahkan daftar elemen aksesibilitas frame ini. */
            memcpy(app.elemen, app.elemen_baru,
                   sizeof(ElemenAkses) * app.jumlah_elemen_baru);
            app.jumlah_elemen = app.jumlah_elemen_baru;
            /* Sinkronkan Button/EditText asli (di utas UI; bila
             * gambar dari utas lain, di-post sebagai Runnable). */
            {
                JNIEnv *env_sinkron = jni_env_utas();
                if (env_sinkron) jadwalkan_sinkron(env_sinkron);
            }
        }
    } else {
        vm_gagal = 1;
    }
    if (vm_gagal) {
        /* Latar terang + teks besar: kegagalan tidak boleh tampil
         * sebagai layar hitam polos. */
        isi_kotak(0, 0, app.lebar, app.tinggi, 44, 54, 86);
        gambar_teks(40, 80, 56,
                    app.paket_media ? "PlaMedia" : "PlaEqualizer",
                    255, 255, 255);
        gambar_teks(40, 170, 40, "Ada yang gagal dimuat",
                    255, 210, 160);
        gambar_teks(40, 240, 32,
                    app.pesan_galat[0] ? app.pesan_galat
                                       : nus_vm_galat(app.vm),
                    235, 240, 255);
        gambar_teks(40, 310, 30, "Sentuh layar untuk mencoba lagi",
                    200, 215, 240);
    }
    app.sedang_menggambar = 0;
    app.piksel = NULL;
    if (ANativeWindow_unlockAndPost(app.jendela) != 0) {
        app.perlu_gambar = 1;
        return 0;
    }
    if (!app.frame_terposting)
        LOGI("frame pertama terposting: %dx%d", app.lebar, app.tinggi);
    app.frame_terposting = 1;
    app.perlu_gambar = 0;
    return 1;
}

/* ---------- utas peristiwa ---------- */
static void tangani_sentuhan(AInputEvent *peristiwa) {
    int aksi = AMotionEvent_getAction(peristiwa) & 0xff;
    int jenis;
    NusValue args[3];
    if (aksi == 0 || aksi == 5) jenis = 0;       /* tekan */
    else if (aksi == 2) jenis = 1;               /* geser */
    else if (aksi == 1 || aksi == 6 || aksi == 3) jenis = 2; /* lepas */
    else return;
    if (!app.vm_siap || !app.vm || !app.utama_sudah) return;
    args[0] = nus_angka(AMotionEvent_getX(peristiwa, 0));
    args[1] = nus_angka(AMotionEvent_getY(peristiwa, 0));
    args[2] = nus_angka(jenis);
    if (!nus_vm_panggil(app.vm, "sentuh", args, 3, NULL))
        LOGE("sentuh() gagal: %s", nus_vm_galat(app.vm));
    app.perlu_gambar = 1;
}

static void *utas_peristiwa(void *arg) {
    typedef int (*FnAttach)(JavaVM *, JNIEnv **, void *);
    typedef int (*FnDetach)(JavaVM *);
    FnAttach attach;
    FnDetach detach;
    (void)arg;

    /* Pasang utas ini ke JVM agar JNI EQ bisa dipakai. */
    if (app.java_vm) {
        attach = (FnAttach)tabel_vm(app.java_vm)[4];
        if (attach(app.java_vm, &app.jni, NULL) != 0) app.jni = NULL;
    }

    kunci();
    app.looper = ALooper_prepare(0);
    if (app.antrean && !app.antrean_terpasang) {
        AInputQueue_attachLooper(app.antrean, app.looper, 1, NULL, NULL);
        app.antrean_terpasang = 1;
    }
    lepas_kunci();

    for (;;) {
        int ident;
        /* Periksa dulu sebelum tidur: jendela bisa dibuat sebelum
         * looper siap, saat bangunkan() belum berefek. Poll juga
         * memakai timeout pendek agar perlu_gambar tidak pernah
         * menunggu selamanya (penyebab layar hitam di HP fisik). */
        kunci();
        if (app.berhenti) {
            lepas_kunci();
            break;
        }
        if ((app.perlu_gambar || !app.frame_terposting) && app.jendela)
            gambar_ulang();
        lepas_kunci();
        ident = ALooper_pollOnce(100, NULL, NULL, NULL);
        kunci();
        if (app.berhenti) {
            lepas_kunci();
            break;
        }
        if (ident == 1 && app.antrean) {
            AInputEvent *peristiwa = NULL;
            while (AInputQueue_getEvent(app.antrean, &peristiwa) >= 0) {
                if (AInputQueue_preDispatchEvent(app.antrean, peristiwa))
                    continue;
                if (AInputEvent_getType(peristiwa) == 2)
                    tangani_sentuhan(peristiwa);
                AInputQueue_finishEvent(app.antrean, peristiwa, 1);
            }
        }
        if ((app.perlu_gambar || !app.frame_terposting) && app.jendela)
            gambar_ulang();
        lepas_kunci();
    }

    /* Bersihkan EQ dan VM di utas yang memakainya. */
    eq_lepas_objek();
    if (app.vm) {
        nus_vm_hancurkan(app.vm);
        app.vm = NULL;
        app.vm_siap = 0;
    }
    if (app.java_vm && app.jni) {
        detach = (FnDetach)tabel_vm(app.java_vm)[5];
        detach(app.java_vm);
        app.jni = NULL;
    }
    return NULL;
}

static void bangunkan(void) {
    if (app.looper) ALooper_wake(app.looper);
}

/* ---------- callback NativeActivity ---------- */
static void cb_jendela_dibuat(ANativeActivity *aktivitas,
                              ANativeWindow *jendela) {
    (void)aktivitas;
    kunci();
    if (app.jendela) ANativeWindow_release(app.jendela);
    app.jendela = jendela;
    ANativeWindow_acquire(jendela);
    ANativeWindow_setBuffersGeometry(jendela, 0, 0, 1 /* RGBA_8888 */);
    app.perlu_gambar = 1;
    app.frame_terposting = 0;
    lepas_kunci();
    bangunkan();
}
static void cb_jendela_berubah(ANativeActivity *aktivitas,
                               ANativeWindow *jendela) {
    (void)aktivitas; (void)jendela;
    kunci();
    app.perlu_gambar = 1;
    lepas_kunci();
    bangunkan();
}
static void cb_jendela_hancur(ANativeActivity *aktivitas,
                              ANativeWindow *jendela) {
    (void)aktivitas;
    kunci();
    if (app.jendela == jendela) {
        app.jendela = NULL;
        ANativeWindow_release(jendela);
    }
    lepas_kunci();
}
static void cb_antrean_dibuat(ANativeActivity *aktivitas,
                              AInputQueue *antrean) {
    (void)aktivitas;
    kunci();
    app.antrean = antrean;
    if (app.looper && !app.antrean_terpasang) {
        AInputQueue_attachLooper(antrean, app.looper, 1, NULL, NULL);
        app.antrean_terpasang = 1;
    }
    lepas_kunci();
    bangunkan();
}
static void cb_antrean_hancur(ANativeActivity *aktivitas,
                              AInputQueue *antrean) {
    (void)aktivitas;
    kunci();
    if (app.antrean == antrean) {
        if (app.antrean_terpasang) AInputQueue_detachLooper(antrean);
        app.antrean = NULL;
        app.antrean_terpasang = 0;
    }
    lepas_kunci();
}
static void cb_fokus(ANativeActivity *aktivitas, int fokus) {
    (void)aktivitas;
    if (fokus) {
        kunci();
        app.perlu_gambar = 1;
        lepas_kunci();
        bangunkan();
    }
}
static void cb_hancur(ANativeActivity *aktivitas) {
    (void)aktivitas;
    kunci();
    app.berhenti = 1;
    lepas_kunci();
    bangunkan();
    if (app.utas_jalan) {
        pthread_join(app.utas, NULL);
        app.utas_jalan = 0;
    }
    kunci();
    if (app.jendela) {
        ANativeWindow_release(app.jendela);
        app.jendela = NULL;
    }
    app.antrean = NULL;
    app.antrean_terpasang = 0;
    lepas_kunci();
    pthread_mutex_destroy(app.mutex_simpan.data);
    app_sudah_diinisialisasi = 0;
}
static void cb_kosong(ANativeActivity *aktivitas) { (void)aktivitas; }
static void *cb_simpan(ANativeActivity *aktivitas, nus_size_t *ukuran) {
    (void)aktivitas;
    if (ukuran) *ukuran = 0;
    return NULL;
}
static void cb_persegi(ANativeActivity *aktivitas, const void *persegi) {
    (void)aktivitas; (void)persegi;
    kunci();
    app.perlu_gambar = 1;
    lepas_kunci();
    bangunkan();
}

static struct ANativeActivityCallbacks callbacks = {
    cb_kosong,          /* onStart */
    cb_kosong,          /* onResume */
    cb_simpan,          /* onSaveInstanceState */
    cb_kosong,          /* onPause */
    cb_kosong,          /* onStop */
    cb_hancur,          /* onDestroy */
    cb_fokus,           /* onWindowFocusChanged */
    cb_jendela_dibuat,  /* onNativeWindowCreated */
    cb_jendela_berubah, /* onNativeWindowResized */
    cb_jendela_berubah, /* onNativeWindowRedrawNeeded */
    cb_jendela_hancur,  /* onNativeWindowDestroyed */
    cb_antrean_dibuat,  /* onInputQueueCreated */
    cb_antrean_hancur,  /* onInputQueueDestroyed */
    cb_persegi,         /* onContentRectChanged */
    cb_kosong,          /* onConfigurationChanged */
    cb_kosong           /* onLowMemory */
};


/* ---------- MainActivity DEX (jalur DSP murni) ---------- */
/* Kelas-kelas ini hasil generator DEX sendiri (alat/buat_dex.py).
 * Metode native didaftarkan lewat RegisterNatives di JNI_OnLoad dan
 * lagi di nativeMulai (di sana FindClass memakai classloader
 * aplikasi); simbol mangling JNI di bawah jadi cadangan agar
 * resolusi metode tidak bergantung pada urutan pendaftaran. */

static void daftar_metode_native(JNIEnv *env);
static jobject buat_lapisan_asli(JNIEnv *env, jobject aktivitas,
                                 jobject tampilan,
                                 jobject pendengar_sentuh);
static void *utas_frame_awal(void *arg);

static void app_inisialisasi(void) {
    if (app_sudah_diinisialisasi) return;
    app_sudah_diinisialisasi = 1;
    {
        JavaVM *vm_tersimpan = app.java_vm; /* dari JNI_OnLoad */
        memset(&app, 0, sizeof(app));
        app.java_vm = vm_tersimpan;
    }
    {
        /* Rekursif: jalur gambar/status bisa bersarang (sentuh ->
         * matikan -> perbarui status -> gambar) tanpa macet. */
        union { double sejajar; char data[128]; } atribut;
        pthread_mutexattr_init(atribut.data);
        pthread_mutexattr_settype(atribut.data,
                                  1 /* PTHREAD_MUTEX_RECURSIVE */);
        pthread_mutex_init(app.mutex_simpan.data, atribut.data);
        pthread_mutexattr_destroy(atribut.data);
    }
}

/* Muat bytecode aplikasi dari assets: assets/pla-media.nbc
 * (PlaMedia) bila ada, selain itu assets/equalizer.nbc
 * (PlaEqualizer). Bila keduanya ada, pla-media.nbc yang
 * dipakai. Host didaftarkan sebelum muat karena __awal
 * berjalan saat muat. Dipakai kedua jalur activity. */
static void muat_program(AAssetManager *manajer_aset) {
    AAsset *aset;
    const char *nama_aset = "equalizer.nbc";
    long panjang, terbaca = 0;
    unsigned char *data;
    if (app.vm_siap) return;
    if (!app.vm) {
        app.vm = nus_vm_buat();
        if (app.vm) {
            nus_vm_host(app.vm, host_nusantara, NULL);
            nus_vm_cetak_callback(app.vm, cetak_log, NULL);
        }
    }
    /* program.nbc: nama umum aplikasi Nusantara apa pun
     * (PlaUjiToko dan seterusnya); pla-media/equalizer nama
     * lama kedua aplikasi pertama. */
    aset = manajer_aset
               ? AAssetManager_open(manajer_aset, "program.nbc",
                                    3 /* BUFFER */)
               : NULL;
    if (aset) {
        nama_aset = "program.nbc";
    } else if (manajer_aset) {
        aset = AAssetManager_open(manajer_aset, "pla-media.nbc",
                                  3 /* BUFFER */);
        if (aset) {
            /* Paket aktif tetap ditentukan kelas aktivitas,
             * bukan nama aset. */
            nama_aset = "pla-media.nbc";
        } else {
            aset = AAssetManager_open(manajer_aset,
                                      "equalizer.nbc",
                                      3 /* BUFFER */);
        }
    }
    if (!aset || !app.vm) {
        snprintf(app.pesan_galat, sizeof(app.pesan_galat),
                 "assets/pla-media.nbc atau equalizer.nbc "
                 "tidak ditemukan");
        LOGE("%s", app.pesan_galat);
        if (aset) AAsset_close(aset);
        return;
    }
    panjang = AAsset_getLength(aset);
    data = (unsigned char *)malloc(panjang > 0 ? (nus_size_t)panjang : 1);
    if (data) {
        while (terbaca < panjang) {
            int n = AAsset_read(aset, data + terbaca,
                                (nus_size_t)(panjang - terbaca));
            if (n <= 0) break;
            terbaca += n;
        }
        if (terbaca == panjang &&
            nus_vm_muat(app.vm, data, (unsigned int)panjang,
                        app.pesan_galat, sizeof(app.pesan_galat))) {
            app.vm_siap = 1;
            LOGI("%s dimuat: %ld byte", nama_aset, panjang);
        } else {
            if (!app.pesan_galat[0])
                snprintf(app.pesan_galat, sizeof(app.pesan_galat),
                         "bytecode aplikasi rusak");
            LOGE("muat %s gagal: %s", nama_aset, app.pesan_galat);
        }
        free(data);
    }
    AAsset_close(aset);
}


/* Panel efek suara resmi Android (v30): bila dibuka pemutar
 * musik lewat ACTION_DISPLAY_AUDIO_EFFECT_CONTROL_PANEL,
 * baca extra sesi audio + nama paket pemutar. Efek Seketika
 * kita global (sesi 0) sehingga tetap mengatur pemutar itu;
 * sesi/paket dicatat dan diumumkan jujur ke pengguna. */
static void baca_intent_panel(JNIEnv *env, jobject aktivitas) {
    jobject intent = NULL, nilai = NULL, kunci = NULL;
    char aksi[96];
    app.panel_sesi = 0;
    app.panel_paket[0] = '\0';
    aksi[0] = '\0';
    intent = jni_panggil_objek(
        env, aktivitas, "android/app/Activity", "getIntent",
        "()Landroid/content/Intent;");
    if (!intent) return;
    {
        jmethodID id = metode_dari(
            env, "android/content/Intent", "getAction",
            "()Ljava/lang/String;");
        if (id) {
            FnCallObjectMethod panggil =
                (FnCallObjectMethod)tabel_jni(env)[34];
            nilai = panggil(env, intent, id);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, nilai);
                nilai = NULL;
            }
        }
    }
    if (nilai) {
        typedef const char *(*FnAmbil)(JNIEnv *, jobject,
                                       unsigned char *);
        typedef void (*FnLepas)(JNIEnv *, jobject, const char *);
        FnAmbil ambil = (FnAmbil)tabel_jni(env)[169];
        FnLepas lepas = (FnLepas)tabel_jni(env)[170];
        const char *chars = ambil(env, nilai, NULL);
        if (chars) {
            snprintf(aksi, sizeof(aksi), "%s", chars);
            lepas(env, nilai, chars);
        }
        jni_ada_eksepsi(env);
        jni_hapus_lokal(env, nilai);
        nilai = NULL;
    }
    if (strcmp(aksi,
               "android.media.action."
               "DISPLAY_AUDIO_EFFECT_CONTROL_PANEL") != 0) {
        jni_hapus_lokal(env, intent);
        return;
    }
    {
        jmethodID id_int = metode_dari(
            env, "android/content/Intent", "getIntExtra",
            "(Ljava/lang/String;I)I");
        kunci = jni_teks(env, "android.media.extra.AUDIO_SESSION");
        if (id_int && kunci) {
            FnCallIntMethod panggil =
                (FnCallIntMethod)tabel_jni(env)[49];
            app.panel_sesi = panggil(env, intent, id_int, kunci, 0);
            if (jni_ada_eksepsi(env)) app.panel_sesi = 0;
            if (app.panel_sesi > 0)
                app.gema_sesi_pemutar = app.panel_sesi;
        }
        jni_hapus_lokal(env, kunci);
        kunci = NULL;
    }
    {
        jmethodID id_str = metode_dari(
            env, "android/content/Intent", "getStringExtra",
            "(Ljava/lang/String;)Ljava/lang/String;");
        kunci = jni_teks(env, "android.media.extra.PACKAGE_NAME");
        if (id_str && kunci) {
            FnCallObjectMethod panggil =
                (FnCallObjectMethod)tabel_jni(env)[34];
            nilai = panggil(env, intent, id_str, kunci);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, nilai);
                nilai = NULL;
            }
        }
        jni_hapus_lokal(env, kunci);
    }
    if (nilai) {
        typedef const char *(*FnAmbil)(JNIEnv *, jobject,
                                       unsigned char *);
        typedef void (*FnLepas)(JNIEnv *, jobject, const char *);
        FnAmbil ambil = (FnAmbil)tabel_jni(env)[169];
        FnLepas lepas = (FnLepas)tabel_jni(env)[170];
        const char *chars = ambil(env, nilai, NULL);
        if (chars) {
            snprintf(app.panel_paket, sizeof(app.panel_paket),
                     "%s", chars);
            lepas(env, nilai, chars);
        }
        jni_ada_eksepsi(env);
        jni_hapus_lokal(env, nilai);
    }
    jni_hapus_lokal(env, intent);
    app.panel_status_tertunda = 1;
    LOGI("panel efek pemutar: sesi=%d paket=%s",
         app.panel_sesi, app.panel_paket);
}

static void native_mulai(JNIEnv *env, jobject aktivitas) {
    jobject aset_java = NULL, tampilan = NULL, pemegang = NULL;
    jobject pendengar_sentuh = NULL, pendengar_permukaan = NULL;
    jobject akar = NULL;
    jclass kelas;
    jmethodID id;
    FnNewObject buat;
    FnCallObjectMethod panggil_objek;
    FnCallVoidMethod panggil_void;

    LOGI("checkpoint: nativeMulai masuk");
    app_inisialisasi();
    app.mode_dex = 1;
    app.jni = env;
    app.utas_ui = pthread_self(); /* nativeMulai berjalan di utas UI */
    app.utas_ui_ada = 1;
    if (!app.java_vm) {
        typedef int (*FnGetJavaVM)(JNIEnv *, JavaVM **);
        FnGetJavaVM get_vm = (FnGetJavaVM)tabel_jni(env)[219];
        get_vm(env, &app.java_vm);
        jni_ada_eksepsi(env);
    }
    jni_hapus_global(env, &app.aktivitas_java);
    app.aktivitas_java = jni_jadikan_global(env, aktivitas);
    tentukan_paket(env, aktivitas);
    sdk_versi(env);
    daftar_metode_native(env); /* definisi di bawah */

    aset_java = jni_panggil_objek(env, aktivitas, "android/app/Activity",
                                  "getAssets",
                                  "()Landroid/content/res/AssetManager;");
    muat_program(aset_java
                       ? AAssetManager_fromJava(env, aset_java)
                       : NULL);
    jni_hapus_lokal(env, aset_java);
    LOGI("checkpoint: bytecode dimuat vm_siap=%d galat=%s",
         app.vm_siap, app.pesan_galat);
    baca_intent_panel(env, aktivitas);

    buat = (FnNewObject)tabel_jni(env)[28];
    panggil_objek = (FnCallObjectMethod)tabel_jni(env)[34];
    panggil_void = (FnCallVoidMethod)tabel_jni(env)[61];

    /* SurfaceView polos untuk gambar kita; tombol/kolom yang
     * dijelajahi TalkBack adalah Button/EditText asli transparan
     * di lapisan FrameLayout (buat_lapisan_asli di bawah). */
    {
        kelas = jni_kelas(env, "android/view/SurfaceView");
        if (kelas) {
            id = jni_metode(env, kelas, "<init>",
                            "(Landroid/content/Context;)V");
            if (id) {
                tampilan = buat(env, kelas, id, aktivitas);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, tampilan);
                    tampilan = NULL;
                }
            }
            jni_hapus_lokal(env, kelas);
        }
    }
    if (!tampilan) {
        /* Cadangan layar status terang: kegagalan tidak boleh tampil
         * sebagai layar hitam / crash. */
        jobject teks_tampilan = NULL;
        jclass kelas_teks = jni_kelas(env, "android/widget/TextView");
        LOGE("gagal membuat SurfaceView, memakai TextView status");
        if (kelas_teks) {
            jmethodID ctor_teks = jni_metode(
                env, kelas_teks, "<init>",
                "(Landroid/content/Context;)V");
            if (ctor_teks) {
                teks_tampilan = buat(env, kelas_teks, ctor_teks,
                                     aktivitas);
                if (jni_ada_eksepsi(env)) {
                    jni_hapus_lokal(env, teks_tampilan);
                    teks_tampilan = NULL;
                }
            }
            jni_hapus_lokal(env, kelas_teks);
        }
        if (teks_tampilan) {
            jobject isi = jni_teks(
                env, app.paket_media
                         ? "PlaMedia\nAda yang gagal dimuat.\n"
                           "Tutup lalu buka lagi aplikasinya."
                         : "PlaEqualizer\nAda yang gagal dimuat.\n"
                           "Tutup lalu buka lagi aplikasinya.");
            jmethodID id_teks = metode_dari(
                env, "android/widget/TextView", "setText",
                "(Ljava/lang/CharSequence;)V");
            jmethodID id_isi = metode_dari(
                env, "android/app/Activity", "setContentView",
                "(Landroid/view/View;)V");
            if (isi && id_teks) {
                panggil_void(env, teks_tampilan, id_teks, isi);
                jni_ada_eksepsi(env);
            }
            if (id_isi) {
                panggil_void(env, aktivitas, id_isi, teks_tampilan);
                jni_ada_eksepsi(env);
            }
            jni_hapus_lokal(env, isi);
            jni_hapus_lokal(env, teks_tampilan);
        }
        return;
    }
    LOGI("checkpoint: SurfaceView dibuat");
    pendengar_sentuh = buat_objek_paket(env, "PendengarSentuh");
    pendengar_permukaan =
        buat_objek_paket(env, "PendengarPermukaan");

    pemegang = jni_panggil_objek(env, tampilan, "android/view/SurfaceView",
                                 "getHolder",
                                 "()Landroid/view/SurfaceHolder;");
    if (pemegang && pendengar_permukaan) {
        id = metode_dari(env, "android/view/SurfaceHolder", "addCallback",
                         "(Landroid/view/SurfaceHolder$Callback;)V");
        if (id) {
            panggil_void(env, pemegang, id, pendengar_permukaan);
            jni_ada_eksepsi(env);
        }
        id = metode_dari(env, "android/view/SurfaceHolder", "setFormat",
                         "(I)V");
        if (id) {
            panggil_void(env, pemegang, id, 1 /* RGBA_8888 */);
            jni_ada_eksepsi(env);
        }
    }
    if (pendengar_sentuh) {
        id = metode_dari(env, "android/view/View", "setOnTouchListener",
                         "(Landroid/view/View$OnTouchListener;)V");
        if (id) {
            panggil_void(env, tampilan, id, pendengar_sentuh);
            jni_ada_eksepsi(env);
        }
    }
    /* Lapisan Button/EditText asli di atas gambar. Bila gagal,
     * aplikasi tetap terbuka dengan SurfaceView saja. */
    akar = buat_lapisan_asli(env, aktivitas, tampilan,
                             pendengar_sentuh);
    id = metode_dari(env, "android/app/Activity", "setContentView",
                     "(Landroid/view/View;)V");
    if (id) {
        panggil_void(env, aktivitas, id, akar ? akar : tampilan);
        jni_ada_eksepsi(env);
    }
    jni_hapus_lokal(env, akar); /* rujukan global di app.akar_java */
    LOGI("checkpoint: setContentView selesai");
    (void)panggil_objek;
    jni_hapus_global(env, &app.tampilan_java);
    jni_hapus_global(env, &app.pendengar_sentuh);
    jni_hapus_global(env, &app.pendengar_permukaan);
    app.tampilan_java = jni_jadikan_global(env, tampilan);
    app.pendengar_sentuh = jni_jadikan_global(env, pendengar_sentuh);
    app.pendengar_permukaan = jni_jadikan_global(env, pendengar_permukaan);
    jni_hapus_lokal(env, tampilan);
    jni_hapus_lokal(env, pemegang);
    jni_hapus_lokal(env, pendengar_sentuh);
    jni_hapus_lokal(env, pendengar_permukaan);
    if (!app.utas_gambar_awal_jalan) {
        pthread_t utas;
        if (pthread_create(&utas, NULL, utas_frame_awal, NULL) == 0)
            app.utas_gambar_awal_jalan = 1;
    }
    LOGI("MainActivity Nusantara siap (SDK %d)", app.sdk);
}

static void native_hasil_izin_rekam(JNIEnv *env, jobject aktivitas,
                                    int kode_minta, jarray izin,
                                    jarray hasil) {
    (void)aktivitas; (void)izin; (void)hasil;
    app.jni = env;
    /* Izin notifikasi baru diberikan (v45): pasang ulang
     * notifikasi yang tadi tersembunyi tanpa izin. */
    if (kode_minta == KODE_IZIN_NOTIF) {
        if (app.eq_menyala) eq_perbarui_notifikasi(env);
        else if (app.notifikasi_mati_ada && app.aktivitas_java)
            pasang_notifikasi_mati(env, app.aktivitas_java);
    }
    /* Lanjutkan aksi yang menunggu izin (kamera, lokasi,
     * Bluetooth, notifikasi PlaMedia). */
    hp_hasil_izin(env, kode_minta);
    if (kode_minta != 4201 && kode_minta != 4204)
        umumkan(env, "Hasil izin diterima");
}

static void native_hasil_aktivitas(JNIEnv *env, jobject aktivitas,
                                   int kode, int hasil_kode,
                                   jobject data) {
    (void)aktivitas;
    app.jni = env;
    hp_hasil_aktivitas(env, kode, hasil_kode, data);
}

/* Runnable PendengarTunda: jalankan aksi izin yang dijadwalkan
 * sesudah pengumuman tahap. Keadaan diperiksa ulang agar aksi
 * basi (aktivitas hancur / sudah dibatalkan) tidak berjalan. */
static void native_tunda(JNIEnv *env, jobject pendengar) {
    int aksi = app.tunda_aksi;
    (void)pendengar;
    app.jni = env;
    app.tunda_aksi = TUNDA_TIDAK_ADA;
    if (aksi == TUNDA_CERDAS) {
        if (app.vm_siap && app.vm && app.utama_sudah) {
            kunci();
            if (!nus_vm_panggil(app.vm, "cerdas_analisis",
                                NULL, 0, NULL))
                LOGE("cerdas_analisis() gagal: %s",
                     nus_vm_galat(app.vm));
            lepas_kunci();
        }
        if (cerdas_aktif_keterangan(app.cerdas_keterangan) &&
            app.tunda_aksi == TUNDA_TIDAK_ADA)
            jadwalkan_tunda(env, TUNDA_CERDAS);
        return;
    }
    if (!app.aktivitas_java) return;
    if (aksi == TUNDA_LAYANAN_EQ && app.eq_menyala) {
        /* Jeda sesudah "Memulai layanan latar" selesai:
         * startForegroundService LayananEq sekarang. Gagal pun
         * efek tetap menyala, diumumkan latar tidak aktif. */
        if (!eq_layanan_mulai(env))
            umumkan(env, PESAN_SEKETIKA_TANPA_LATAR);
    }
}

static void native_aktivitas_hancur(JNIEnv *env, jobject aktivitas) {
    (void)aktivitas;
    app.jni = env;
    /* DSP/EQ yang menyala dibiarkan hidup di layanan/efek global;
     * hanya permukaan dan rujukan activity yang dilepas. Mutex
     * dipegang agar utas frame-awal tidak menggambar ke jendela
     * yang sedang dilepas. */
    hp_kam_tutup_internal(env);
    kunci();
    if (app.jendela) {
        ANativeWindow_release(app.jendela);
        app.jendela = NULL;
    }
    lepas_kunci();
    jni_hapus_global(env, &app.aktivitas_java);
    jni_hapus_global(env, &app.tampilan_java);
    jni_hapus_global(env, &app.akar_java);
    {
        int i;
        for (i = 0; i < TOMBOL_MAKS; i++) {
            jni_hapus_global(env, &app.tombol_java[i]);
            app.sinkron_tombol_valid[i] = 0;
        }
        for (i = 0; i < TOMBOL_MAKS; i++) {
            jni_hapus_global(env, &app.keterangan_java[i]);
            jni_hapus_global(env, &app.kolom_java[i]);
            app.sinkron_kolom_valid[i] = 0;
        }
    }
    jni_hapus_global(env, &app.pendengar_sentuh);
    jni_hapus_global(env, &app.pendengar_permukaan);
    jni_hapus_global(env, &app.pendengar_klik);
    jni_hapus_global(env, &app.pendengar_isi);
    jni_hapus_global(env, &app.pendengar_fokus);
    jni_hapus_global(env, &app.pendengar_sinkron);
    app.sinkron_tertunda = 0;
    app.tunda_aksi = TUNDA_TIDAK_ADA;
    LOGI("MainActivity hancur");
}

/* LayananEq.onStartCommand: pasang foreground mediaPlayback
 * dengan notifikasi tetap. Dimulai tanpa efek menyala (mis.
 * sisa permintaan lama): tetap startForeground dulu sebelum
 * berhenti, agar Android tidak menghentikan aplikasi. */
static void native_eq_layanan_mulai(JNIEnv *env, jobject layanan) {
    char teks[192];
    app.jni = env;
    jni_hapus_global(env, &app.layanan_eq_java);
    app.layanan_eq_java = jni_jadikan_global(env, layanan);
    eq_teks_notifikasi(teks, sizeof(teks));
    if (!mulai_foreground_dengan(env, layanan, ID_NOTIFIKASI_EQ,
                                 0x2 /* mediaPlayback */,
                                 "PlaEqualizer menyala", teks)) {
        /* startForeground ditolak: hentikan layanan segera
         * (kewajiban sesudah startForegroundService), tetapi
         * efek yang sudah jalan TETAP menyala dan diumumkan
         * jujur latar belakang tidak aktif. Melepas efek di
         * sini (v12) membuat Nyalakan terasa crash/mati. */
        LOGE("startForeground mediaPlayback ditolak");
        app.eq_layanan_diminta = 0;
        app.eq_layanan_aktif = 0;
        panggil_void(env, layanan, "android/app/Service", "stopSelf",
                     "()V");
        if (app.eq_menyala)
            umumkan(env, PESAN_SEKETIKA_TANPA_LATAR);
        return;
    }
    if (!app.eq_menyala && !app.eq_layanan_diminta) {
        LOGI("LayananEq tanpa permintaan aktif, berhenti");
        {
            jmethodID id = metode_dari(env, "android/app/Service",
                                       "stopForeground", "(I)V");
            if (id) {
                FnCallVoidMethod panggil =
                    (FnCallVoidMethod)tabel_jni(env)[61];
                panggil(env, layanan, id, 1 /* REMOVE */);
                jni_ada_eksepsi(env);
            }
        }
        panggil_void(env, layanan, "android/app/Service", "stopSelf",
                     "()V");
        app.eq_layanan_aktif = 0;
        return;
    }
    app.eq_layanan_diminta = 0;
    app.eq_layanan_aktif = 1;
    LOGI("LayananEq foreground mediaPlayback aktif");
    umumkan_tahap(env, TAHAP_SEKETIKA_LAYANAN_JALAN);
    if (app.eq_menyala)
        umumkan_tahap(env, TAHAP_SEKETIKA_MENYALA);
}

/* LayananEq.onDestroy. Bila pengguna mematikan dari aplikasi,
 * efek sudah lepas dan ini hanya bersih-bersih. Bila sistem/OEM
 * menghentikan layanan saat efek menyala, status dikembalikan
 * jujur mati agar aplikasi tidak mengaku menyala saat dibuka. */
static void native_eq_layanan_hancur(JNIEnv *env, jobject layanan) {
    (void)layanan;
    app.jni = env;
    app.eq_layanan_diminta = 0;
    app.eq_layanan_aktif = 0;
    jni_hapus_global(env, &app.layanan_eq_java);
    if (app.eq_menyala) {
        /* Layanan dihentikan sistem/OEM tetapi proses dan efek
         * masih hidup: efek tetap menyala selama aplikasi
         * terbuka, diumumkan jujur latar belakang tidak aktif.
         * Bila prosesnya ikut mati, efek memang lepas dan
         * status saat dibuka lagi mati dari awal. */
        LOGI("LayananEq dihentikan sistem, efek tetap menyala "
             "tanpa latar belakang");
        umumkan(env, PESAN_SEKETIKA_TANPA_LATAR);
    }
}

static unsigned char native_sentuh(JNIEnv *env, jobject pendengar,
                                   jobject tampilan, jobject peristiwa) {
    jmethodID id_aksi, id_x, id_y;
    FnCallIntMethod panggil_int;
    FnCallFloatMethod panggil_float;
    int aksi, jenis;
    NusValue args[3];
    (void)pendengar;
    app.jni = env;
    id_aksi = metode_dari(env, "android/view/MotionEvent",
                          "getActionMasked", "()I");
    id_x = metode_dari(env, "android/view/MotionEvent", "getX", "()F");
    id_y = metode_dari(env, "android/view/MotionEvent", "getY", "()F");
    if (!id_aksi || !id_x || !id_y) return 1;
    panggil_int = (FnCallIntMethod)tabel_jni(env)[49];
    panggil_float = (FnCallFloatMethod)tabel_jni(env)[55]; /* CallFloatMethod */
    aksi = panggil_int(env, peristiwa, id_aksi);
    if (jni_ada_eksepsi(env)) return 1;
    if (aksi == 0 || aksi == 5) jenis = 0;
    else if (aksi == 2) jenis = 1;
    else if (aksi == 1 || aksi == 6 || aksi == 3) jenis = 2;
    else return 1;
    if (!app.vm_siap || !app.vm || !app.utama_sudah) return 1;
    /* Koordinat MotionEvent relatif terhadap view yang disentuh;
     * EditText kolom tidak berada di (0,0), jadi tambahkan posisi
     * view agar sentuh() Nusantara menerima koordinat layar.
     * SurfaceView di (0,0) sehingga tidak berubah. */
    {
        jmethodID id_kiri = metode_dari(env, "android/view/View",
                                        "getLeft", "()I");
        jmethodID id_atas = metode_dari(env, "android/view/View",
                                        "getTop", "()I");
        int kiri = 0, atas = 0;
        if (tampilan && id_kiri) {
            kiri = panggil_int(env, tampilan, id_kiri);
            if (jni_ada_eksepsi(env)) kiri = 0;
        }
        if (tampilan && id_atas) {
            atas = panggil_int(env, tampilan, id_atas);
            if (jni_ada_eksepsi(env)) atas = 0;
        }
        args[0] = nus_angka(kiri + panggil_float(env, peristiwa, id_x));
        args[1] = nus_angka(atas + panggil_float(env, peristiwa, id_y));
    }
    args[2] = nus_angka(jenis);
    if (jni_ada_eksepsi(env)) return 1;
    kunci();
    if (!nus_vm_panggil(app.vm, "sentuh", args, 3, NULL))
        LOGE("sentuh() gagal: %s", nus_vm_galat(app.vm));
    gambar_ulang();
    lepas_kunci();
    return 1;
}

/* Coba gambar berkala sampai frame pertama terposting (jalur
 * SurfaceView): menutup celah surface belum siap saat callback
 * pertama datang. Berhenti sendiri setelah berhasil / 15 detik. */
static void *utas_frame_awal(void *arg) {
    typedef int (*FnAttach)(JavaVM *, JNIEnv **, void *);
    typedef int (*FnDetach)(JavaVM *);
    JNIEnv *env = NULL;
    int i;
    (void)arg;
    /* Pasang ke JVM: gambar dari utas ini menyinkronkan view asli
     * lewat View.post(Runnable) ke utas UI. */
    if (app.java_vm) {
        FnAttach attach = (FnAttach)tabel_vm(app.java_vm)[4];
        if (attach(app.java_vm, &env, NULL) != 0) env = NULL;
    }
    for (i = 0; i < 300 && !app.frame_terposting; i++) {
        struct timespec tidur;
        tidur.tv_sec = 0;
        tidur.tv_nsec = 200000000L;
        nanosleep(&tidur, NULL);
        kunci();
        if (app.jendela && !app.frame_terposting)
            gambar_ulang();
        lepas_kunci();
    }
    app.utas_gambar_awal_jalan = 0;
    if (app.java_vm && env) {
        FnDetach detach = (FnDetach)tabel_vm(app.java_vm)[5];
        detach(app.java_vm);
    }
    return NULL;
}

static void permukaan_dipasang(JNIEnv *env, jobject pemegang) {
    jobject permukaan = jni_panggil_objek(
        env, pemegang, "android/view/SurfaceHolder", "getSurface",
        "()Landroid/view/Surface;");
    ANativeWindow *jendela = NULL;
    if (permukaan) {
        jendela = ANativeWindow_fromSurface(env, permukaan);
        jni_hapus_lokal(env, permukaan);
    }
    kunci();
    if (app.jendela) ANativeWindow_release(app.jendela);
    app.jendela = jendela;
    app.frame_terposting = 0;
    app.perlu_gambar = 1;
    if (app.jendela) {
        ANativeWindow_setBuffersGeometry(app.jendela, 0, 0,
                                         1 /* RGBA_8888 */);
        gambar_ulang(); /* gambar segera saat surface dibuat */
    }
    lepas_kunci();
}
static void native_permukaan_dibuat(JNIEnv *env, jobject pendengar,
                                    jobject pemegang) {
    (void)pendengar;
    app.jni = env;
    LOGI("checkpoint: surfaceCreated");
    permukaan_dipasang(env, pemegang);
}
static void native_permukaan_berubah(JNIEnv *env, jobject pendengar,
                                     jobject pemegang, int format,
                                     int lebar, int tinggi) {
    (void)pendengar; (void)format; (void)lebar; (void)tinggi;
    app.jni = env;
    if (!app.jendela) permukaan_dipasang(env, pemegang);
    else {
        kunci();
        gambar_ulang();
        lepas_kunci();
    }
}
static void native_permukaan_hancur(JNIEnv *env, jobject pendengar,
                                    jobject pemegang) {
    (void)pendengar; (void)pemegang;
    app.jni = env;
    kunci();
    if (app.jendela) {
        ANativeWindow_release(app.jendela);
        app.jendela = NULL;
    }
    app.frame_terposting = 0;
    lepas_kunci();
}
/* ---------- TalkBack: Button/EditText Android asli ---------- */
/* v6 menyajikan tombol/kolom sebagai pohon aksesibilitas virtual
 * (PlaView/PlaAkses); di HP Samsung pengguna TalkBack tidak
 * menjelajahinya — geser kanan/kiri mentok seperti dinding, fokus
 * terkunci di satu elemen. v7 membuang pendekatan virtual: di atas
 * SurfaceView gambar kita dipasang FrameLayout berisi 11 Button asli
 * dan 32 EditText asli yang transparan, persis di posisi tombol/
 * kolom yang digambar Nusantara. Elemen asli pasti dijelajahi
 * TalkBack (geser pindah, ketuk dua kali tombol, geser atas/bawah
 * atau tombol volume mengubah EditText). Nusantara tetap
 * mendaftarkan elemen tiap gambar() lewat catat_tombol/catat_kolom;
 * native menyinkronkan posisi/label/progress/visibility ke view
 * asli di utas UI (langsung, atau View.post Runnable bila gambar
 * dari utas lain). Sentuhan langsung: Button menerima klik di
 * areanya; EditText menerima sentuhan lewat PendengarSentuh yang
 * sama dengan permukaan (koordinat ditambah posisi view), sehingga
 * menggeser kolom tegak mengubah nilai mengikuti tinggi sentuhan
 * seperti gambarnya. Tanda tangan metode diperiksa terhadap
 * android.jar 34 (javap): View.setId/getId/getLeft/getTop,
 * setVisibility/setFocusable/setClickable/
 * setImportantForAccessibility/setContentDescription/
 * setBackgroundColor/setPadding/setMinimumWidth/setMinimumHeight/
 * setOnClickListener/setOnTouchListener/announceForAccessibility/
 * setLabelFor/setScreenReaderFocusable/post,
 * ViewGroup.addView(View,LayoutParams),
 * FrameLayout$LayoutParams(II) + MarginLayoutParams.setMargins,
 * TextView.setText/setTextColor/setMinWidth/setMinHeight,
 * ProgressBar.setMax/setProgress/setProgressDrawable,
 * AbsEditText.setThumb/setSplitTrack/setKeyProgressIncrement,
 * EditText.setOnEditTextChangeListener. */
#define ID_TOMBOL_AWAL 1000
#define ID_KOLOM_AWAL 2000
#define ID_KETERANGAN_AWAL 3000
#define TAMPIL 0                /* View.VISIBLE */
#define HILANG 8                /* View.GONE */
#define PENTING_YA 1            /* IMPORTANT_FOR_ACCESSIBILITY_YES */
#define PENTING_TIDAK 2         /* IMPORTANT_FOR_ACCESSIBILITY_NO */

static void view_void_int(JNIEnv *env, jobject view, const char *kelas,
                          const char *nama, const char *tanda,
                          int nilai) {
    jmethodID id = metode_dari(env, kelas, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !view) return;
    panggil = (FnCallVoidMethod)tabel_jni(env)[61];
    panggil(env, view, id, nilai);
    jni_ada_eksepsi(env);
}
static void view_void_objek(JNIEnv *env, jobject view,
                            const char *kelas, const char *nama,
                            const char *tanda, jobject argumen) {
    jmethodID id = metode_dari(env, kelas, nama, tanda);
    FnCallVoidMethod panggil;
    if (!id || !view) return;
    panggil = (FnCallVoidMethod)tabel_jni(env)[61];
    panggil(env, view, id, argumen);
    jni_ada_eksepsi(env);
}
static void view_void_teks(JNIEnv *env, jobject view, const char *kelas,
                           const char *nama, const char *teks) {
    jobject teks_java = jni_teks(env, teks ? teks : "");
    if (!teks_java) return;
    view_void_objek(env, view, kelas, nama,
                    "(Ljava/lang/CharSequence;)V", teks_java);
    jni_hapus_lokal(env, teks_java);
}
static jobject buat_view(JNIEnv *env, const char *kelas_nama,
                         jobject aktivitas) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID ctor;
    jobject view = NULL;
    FnNewObject buat;
    if (!kelas) return NULL;
    ctor = jni_metode(env, kelas, "<init>",
                      "(Landroid/content/Context;)V");
    if (ctor) {
        buat = (FnNewObject)tabel_jni(env)[28];
        view = buat(env, kelas, ctor, aktivitas);
        if (jni_ada_eksepsi(env)) {
            jni_hapus_lokal(env, view);
            view = NULL;
        }
    }
    jni_hapus_lokal(env, kelas);
    return view;
}
/* FrameLayout.LayoutParams(lebar,tinggi) + margin kiri/atas. */
static jobject buat_params(JNIEnv *env, int x, int y, int lebar,
                           int tinggi) {
    jclass kelas = jni_kelas(env, "android/widget/FrameLayout$LayoutParams");
    jmethodID ctor;
    jobject params = NULL;
    FnNewObject buat;
    if (!kelas) return NULL;
    ctor = jni_metode(env, kelas, "<init>", "(II)V");
    if (ctor) {
        buat = (FnNewObject)tabel_jni(env)[28];
        params = buat(env, kelas, ctor, lebar, tinggi);
        if (jni_ada_eksepsi(env)) {
            jni_hapus_lokal(env, params);
            params = NULL;
        }
    }
    jni_hapus_lokal(env, kelas);
    if (params) {
        jmethodID id = metode_dari(
            env, "android/view/ViewGroup$MarginLayoutParams",
            "setMargins", "(IIII)V");
        if (id) {
            FnCallVoidMethod panggil =
                (FnCallVoidMethod)tabel_jni(env)[61];
            panggil(env, params, id, x, y, 0, 0);
            jni_ada_eksepsi(env);
        }
    }
    return params;
}
static void tambah_ke_akar(JNIEnv *env, jobject akar, jobject view,
                           int x, int y, int lebar, int tinggi) {
    jobject params = buat_params(env, x, y, lebar, tinggi);
    jmethodID id = metode_dari(
        env, "android/view/ViewGroup", "addView",
        "(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V");
    if (id && akar && view && params) {
        FnCallVoidMethod panggil = (FnCallVoidMethod)tabel_jni(env)[61];
        panggil(env, akar, id, view, params);
        jni_ada_eksepsi(env);
    }
    jni_hapus_lokal(env, params);
}
static void umumkan(JNIEnv *env, const char *teks) {
    /* Sasaran pengumuman harus view yang penting untuk
     * aksesibilitas: akar FrameLayout disetel
     * IMPORTANT_FOR_ACCESSIBILITY_NO agar tidak jadi elemen
     * jelajah ganda (v12), dan pengumuman dari view seperti itu
     * bisa ditelan TalkBack. Tombol pertama (Nyalakan/Matikan)
     * selalu ada dan penting akses, jadi pengumuman tahap
     * benar-benar terdengar. */
    jobject sasaran = app.tombol_java[0] ? app.tombol_java[0]
                      : app.akar_java ? app.akar_java
                                      : app.tampilan_java;
    if (!teks || !teks[0]) return;
    /* Keterangan tahap juga jadi baris status di layar (v16):
     * pengumuman TalkBack bisa tertelan saat dialog sistem
     * berpindah, tetapi status teks selalu berubah di tiap
     * tahap sehingga tidak ada keadaan diam tanpa keterangan. */
    /* Hanya keterangan tahap singkat yang jadi baris status
     * layar. Pengumuman status akses lengkap (ratusan huruf,
     * dari klik tombol) tidak boleh menimpanya: teks sepanjang
     * itu menyusut jadi tidak terbaca di tangkapan layar dan
     * menghilangkan tahap terakhir DSP (keluhan bos v21). */
    if (app.vm_siap && app.vm &&
        (strlen(teks) <= 90 ||
         (strncmp(teks, "Gagal DSP:", 10) == 0 &&
          strlen(teks) <= 340)))
        nus_vm_atur_global_teks(app.vm, "tahap_status", teks);
    app.perlu_gambar = 1;
    if (app.jendela && app.mode_dex && !app.sedang_menggambar) {
        kunci();
        gambar_ulang();
        lepas_kunci();
    }
    if (!env || !sasaran) return;
    /* view_void_teks membersihkan eksepsi JNI sesudah panggilan,
     * jadi pengumuman tidak pernah meninggalkan eksepsi tertunda
     * yang menghentikan langkah berikutnya. Dipanggil hanya dari
     * utas UI/layanan (utas utama Android). */
    view_void_teks(env, sasaran, "android/view/View",
                   "announceForAccessibility", teks);
}
/* Pengumuman tahap + checkpoint logcat dengan teks yang sama,
 * agar tahap terakhir bisa dicocokkan dari laporan pengguna
 * maupun log tag Nusantara. */
static void umumkan_tahap(JNIEnv *env, const char *teks) {
    LOGI("tahap izin: %s", teks);
    umumkan(env, teks);
}

/* Buat FrameLayout akar + SurfaceView di bawah + 11 Button dan
 * 32 EditText transparan di atasnya. Mengembalikan rujukan lokal
 * akar (rujukan global disimpan di app) atau NULL bila gagal. */
/* Buat objek kelas kita dengan konstruktor (I)V, mis.
 * PendengarTeks(slot) agar TextWatcher tahu kolomnya. */
static jobject buat_objek_int(JNIEnv *env, const char *kelas_nama,
                              int argumen) {
    jclass kelas = jni_kelas(env, kelas_nama);
    jmethodID ctor;
    jobject hasil;
    FnNewObject buat;
    if (!kelas) return NULL;
    ctor = jni_metode(env, kelas, "<init>", "(I)V");
    if (!ctor) {
        jni_hapus_lokal(env, kelas);
        return NULL;
    }
    buat = (FnNewObject)tabel_jni(env)[28];
    hasil = buat(env, kelas, ctor, argumen);
    jni_hapus_lokal(env, kelas);
    if (jni_ada_eksepsi(env)) {
        jni_hapus_lokal(env, hasil);
        return NULL;
    }
    return hasil;
}
static jobject buat_lapisan_asli(JNIEnv *env, jobject aktivitas,
                                 jobject tampilan,
                                 jobject pendengar_sentuh) {
    jobject akar, klik, geser, sinkron, fokus;
    int i;
    akar = buat_view(env, "android/widget/FrameLayout", aktivitas);
    if (!akar) {
        LOGE("gagal membuat FrameLayout akar");
        return NULL;
    }
    /* Akar TIDAK diberi label dan tidak penting untuk
     * aksesibilitas: sebelumnya contentDescription "PlaEqualizer"
     * di akar terbaca TalkBack sebagai elemen tersendiri di
     * sebelah kiri tombol Nyalakan, menggandakan nama aplikasi
     * yang sudah diumumkan judul jendela. Jelajah harus mulai
     * langsung dari tombol Nyalakan; anak-anak akar (Button/
     * EditText asli) tetap dijelajahi karena yang disembunyikan
     * hanya akar itu sendiri (NO, bukan NO_HIDE_DESCENDANTS). */
    view_void_int(env, akar, "android/view/View",
                  "setImportantForAccessibility", "(I)V", PENTING_TIDAK);
    view_void_int(env, akar, "android/view/View", "setFocusable",
                  "(Z)V", 0);
    /* Permukaan gambar tidak boleh jadi elemen TalkBack (dinding
     * v6); yang dijelajahi hanya Button/EditText asli di atasnya. */
    view_void_int(env, tampilan, "android/view/View",
                  "setImportantForAccessibility", "(I)V", PENTING_TIDAK);
    view_void_int(env, tampilan, "android/view/View", "setFocusable",
                  "(Z)V", 0);
    tambah_ke_akar(env, akar, tampilan, 0, 0, -1, -1);

    klik = buat_objek_paket(env, "PendengarKlik");
    geser = buat_objek_paket(env, "PendengarIsi");
    fokus = buat_objek_paket(env, "PendengarFokus");
    sinkron = buat_objek_paket(env, "PendengarSinkron");
    jni_hapus_global(env, &app.pendengar_klik);
    jni_hapus_global(env, &app.pendengar_isi);
    jni_hapus_global(env, &app.pendengar_fokus);
    jni_hapus_global(env, &app.pendengar_sinkron);
    app.pendengar_klik = jni_jadikan_global(env, klik);
    app.pendengar_isi = jni_jadikan_global(env, geser);
    app.pendengar_fokus = jni_jadikan_global(env, fokus);
    app.pendengar_sinkron = jni_jadikan_global(env, sinkron);

    for (i = 0; i < TOMBOL_MAKS; i++) {
        jobject tombol = buat_view(env, "android/widget/Button",
                                   aktivitas);
        jni_hapus_global(env, &app.tombol_java[i]);
        app.sinkron_tombol_valid[i] = 0;
        if (!tombol) continue;
        view_void_int(env, tombol, "android/view/View", "setId",
                      "(I)V", ID_TOMBOL_AWAL + i);
        /* Transparan: yang terlihat gambar Nusantara di bawahnya,
         * teks Button hanya untuk TalkBack. */
        view_void_int(env, tombol, "android/view/View",
                      "setBackgroundColor", "(I)V", 0);
        view_void_int(env, tombol, "android/widget/TextView",
                      "setTextColor", "(I)V", 0);
        view_void_int(env, tombol, "android/view/View",
                      "setMinimumWidth", "(I)V", 0);
        view_void_int(env, tombol, "android/view/View",
                      "setMinimumHeight", "(I)V", 0);
        view_void_int(env, tombol, "android/widget/TextView",
                      "setMinWidth", "(I)V", 0);
        view_void_int(env, tombol, "android/widget/TextView",
                      "setMinHeight", "(I)V", 0);
        {
            jmethodID id = metode_dari(env, "android/view/View",
                                       "setPadding", "(IIII)V");
            if (id) {
                FnCallVoidMethod panggil =
                    (FnCallVoidMethod)tabel_jni(env)[61];
                panggil(env, tombol, id, 0, 0, 0, 0);
                jni_ada_eksepsi(env);
            }
        }
        view_void_int(env, tombol, "android/view/View", "setFocusable",
                      "(Z)V", 1);
        view_void_int(env, tombol, "android/view/View", "setClickable",
                      "(Z)V", 1);
        view_void_int(env, tombol, "android/view/View",
                      "setImportantForAccessibility", "(I)V",
                      PENTING_YA);
        if (klik)
            view_void_objek(env, tombol, "android/view/View",
                            "setOnClickListener",
                            "(Landroid/view/View$OnClickListener;)V",
                            klik);
        /* Sentuhan langsung jari diteruskan ke sentuh()
         * Nusantara (mengisi kolom mengikuti tinggi sentuhan)
         * dan dikonsumsi, jadi klik tidak dobel. Ketuk dua
         * kali TalkBack adalah aksi klik, bukan sentuhan,
         * sehingga membuka panel isi kolom. */
        if (pendengar_sentuh)
            view_void_objek(env, tombol, "android/view/View",
                            "setOnTouchListener",
                            "(Landroid/view/View$OnTouchListener;)V",
                            pendengar_sentuh);
        view_void_int(env, tombol, "android/view/View",
                      "setVisibility", "(I)V", HILANG);
        tambah_ke_akar(env, akar, tombol, 0, 0, 1, 1);
        app.tombol_java[i] = jni_jadikan_global(env, tombol);
        jni_hapus_lokal(env, tombol);
        /* Keterangan kolom: TextView asli slot yang sama,
         * SEBELUM EditText-nya di akar, jadi perhentian
         * TalkBack tersendiri persis sebelum kotaknya
         * (v26). Keluhan bos v25: label yang hanya digambar
         * di SurfaceView bukan perhentian aksesibilitas dan
         * contentDescription EditText tidak dibacakan
         * menggantikan angka di kotaknya, sehingga yang
         * terdengar hanya angka-angka tanpa keterangan.
         * Dokumentasi resmi Android (Principles for
         * improving app accessibility; Editable View labels,
         * support.google.com/accessibility/android):
         * pasangan EditText + View penjelas dihubungkan
         * dengan labelFor pada View penjelas, dan
         * contentDescription pada EditText dapat mengganggu
         * kemampuan layanan aksesibilitas menjelaskan teks
         * yang diketik pengguna. Karena itu keterangan ini
         * TextView asli berteks persis gambar bos
         * ("Frekuensi 1W Subwoofer 0%, 20 Hz"),
         * screenReaderFocusable agar dijelajahi tersendiri,
         * labelFor menunjuk EditText slot ini, dan EditText
         * tidak lagi diberi contentDescription/hint.
         * Teksnya transparan karena keterangan yang sama
         * sudah digambar Nusantara di bawahnya; batasnya
         * bagian atas baris (di atas kotak), jadi sentuh
         * langsung di keterangan membacakan keterangan dan
         * sentuh di kotak masuk ke EditText. */
        {
            jobject keterangan = buat_view(
                env, "android/widget/TextView", aktivitas);
            jni_hapus_global(env, &app.keterangan_java[i]);
            if (keterangan) {
                view_void_int(env, keterangan, "android/view/View",
                              "setId", "(I)V",
                              ID_KETERANGAN_AWAL + i);
                view_void_int(env, keterangan, "android/view/View",
                              "setBackgroundColor", "(I)V", 0);
                view_void_int(env, keterangan,
                              "android/widget/TextView",
                              "setTextColor", "(I)V", 0);
                view_void_int(env, keterangan, "android/view/View",
                              "setMinimumWidth", "(I)V", 0);
                view_void_int(env, keterangan, "android/view/View",
                              "setMinimumHeight", "(I)V", 0);
                view_void_int(env, keterangan,
                              "android/widget/TextView",
                              "setMinWidth", "(I)V", 0);
                view_void_int(env, keterangan,
                              "android/widget/TextView",
                              "setMinHeight", "(I)V", 0);
                view_void_int(env, keterangan, "android/view/View",
                              "setFocusable", "(Z)V", 0);
                view_void_int(env, keterangan, "android/view/View",
                              "setScreenReaderFocusable", "(Z)V", 1);
                view_void_int(env, keterangan, "android/view/View",
                              "setImportantForAccessibility", "(I)V",
                              PENTING_YA);
                view_void_int(env, keterangan, "android/view/View",
                              "setLabelFor", "(I)V",
                              ID_KOLOM_AWAL + i);
                view_void_int(env, keterangan, "android/view/View",
                              "setVisibility", "(I)V", HILANG);
                tambah_ke_akar(env, akar, keterangan, 0, 0, 1, 1);
                app.keterangan_java[i] =
                    jni_jadikan_global(env, keterangan);
                jni_hapus_lokal(env, keterangan);
            }
        }
        /* EditText asli slot yang sama, tepat sesudah
         * keterangan TextView slot ini di akar: urutan
         * jelajah TalkBack keterangan -> kotak -> keterangan
         * berikutnya -> kotak berikutnya, persis urutan
         * elemen layar. Kotak isian angka sungguhan seperti
         * kolom mengetik pesan: ketuk dua kali, papan ketik
         * angka muncul, bos mengetik sendiri, tiap ketikan
         * sah langsung diterapkan real time. Bukan
         * slider/geser. */
        {
            jobject kolom = buat_view(env, "android/widget/EditText",
                                      aktivitas);
            jni_hapus_global(env, &app.kolom_java[i]);
            app.sinkron_kolom_valid[i] = 0;
            if (kolom) {
                view_void_int(env, kolom, "android/view/View",
                              "setId", "(I)V", ID_KOLOM_AWAL + i);
                /* TYPE_CLASS_NUMBER=2; bertanda ditambah
                 * 4096 saat sinkron untuk Ambang negatif. */
                view_void_int(env, kolom, "android/widget/TextView",
                              "setInputType", "(I)V", 2);
                /* IME_ACTION_DONE=6: tombol Selesai. */
                view_void_int(env, kolom, "android/widget/TextView",
                              "setImeOptions", "(I)V", 6);
                view_void_int(env, kolom, "android/widget/TextView",
                              "setSingleLine", "(Z)V", 1);
                view_void_int(env, kolom, "android/widget/TextView",
                              "setSelectAllOnFocus", "(Z)V", 1);
                /* Transparan: kotak yang digambar Nusantara
                 * di bawahnya tetap terlihat; angka EditText
                 * duduk di dalam kotak gambar itu (gravity
                 * BOTTOM|LEFT = 80|3). Batas EditText hanya
                 * bagian kotak (bawah baris); bagian atas
                 * baris adalah batas TextView keterangan,
                 * jadi sentuh langsung di keterangan
                 * membacakan keterangan, bukan angka kotak. */
                view_void_int(env, kolom, "android/view/View",
                              "setBackgroundColor", "(I)V", 0);
                view_void_int(env, kolom, "android/widget/TextView",
                              "setTextColor", "(I)V",
                              (int)0xffffffff);
                view_void_int(env, kolom, "android/widget/TextView",
                              "setHintTextColor", "(I)V",
                              (int)0xff9fb4d8);
                view_void_int(env, kolom, "android/widget/TextView",
                              "setGravity", "(I)V", 83);
                {
                    jmethodID id = metode_dari(
                        env, "android/view/View", "setPadding",
                        "(IIII)V");
                    if (id) {
                        FnCallVoidMethod panggil =
                            (FnCallVoidMethod)tabel_jni(env)[61];
                        panggil(env, kolom, id, 16, 0, 16, 10);
                        jni_ada_eksepsi(env);
                    }
                }
                view_void_int(env, kolom, "android/view/View",
                              "setFocusable", "(Z)V", 1);
                view_void_int(env, kolom, "android/view/View",
                              "setImportantForAccessibility",
                              "(I)V", PENTING_YA);
                if (geser)
                    view_void_objek(
                        env, kolom, "android/widget/TextView",
                        "setOnEditorActionListener",
                        "(Landroid/widget/TextView$"
                        "OnEditorActionListener;)V", geser);
                /* Real time (v24): tiap ketikan yang sah
                 * langsung diterapkan lewat TextWatcher slot
                 * ini, tanpa menunggu Selesai/Enter. Fokus
                 * hilang juga menerapkan sebagai pengaman. */
                {
                    char nama_pengamat[96];
                    jobject pengamat;
                    nama_kelas_paket(nama_pengamat,
                                     sizeof(nama_pengamat),
                                     app.paket_media,
                                     "PendengarTeks");
                    pengamat = buat_objek_int(env, nama_pengamat, i);
                    if (!pengamat) {
                        nama_kelas_paket(nama_pengamat,
                                         sizeof(nama_pengamat),
                                         !app.paket_media,
                                         "PendengarTeks");
                        pengamat =
                            buat_objek_int(env, nama_pengamat, i);
                        if (pengamat)
                            app.paket_media = !app.paket_media;
                    }
                    if (pengamat) {
                        view_void_objek(
                            env, kolom, "android/widget/TextView",
                            "addTextChangedListener",
                            "(Landroid/text/TextWatcher;)V",
                            pengamat);
                        jni_hapus_lokal(env, pengamat);
                    }
                }
                if (fokus)
                    view_void_objek(
                        env, kolom, "android/view/View",
                        "setOnFocusChangeListener",
                        "(Landroid/view/View$"
                        "OnFocusChangeListener;)V", fokus);
                view_void_int(env, kolom, "android/view/View",
                              "setVisibility", "(I)V", HILANG);
                tambah_ke_akar(env, akar, kolom, 0, 0, 1, 1);
                app.kolom_java[i] =
                    jni_jadikan_global(env, kolom);
                jni_hapus_lokal(env, kolom);
            }
        }
    }
    jni_hapus_lokal(env, klik);
    jni_hapus_lokal(env, geser);
    jni_hapus_lokal(env, fokus);
    jni_hapus_lokal(env, sinkron);
    jni_hapus_global(env, &app.akar_java);
    app.akar_java = jni_jadikan_global(env, akar);
    app.sinkron_tertunda = 0;
    LOGI("checkpoint: lapisan Button/TextView/EditText asli dibuat");
    return akar;
}

static int elemen_sama(const ElemenAkses *a, const ElemenAkses *b) {
    return a->jenis == b->jenis && a->indeks == b->indeks &&
           a->x == b->x && a->y == b->y && a->lebar == b->lebar &&
           a->tinggi == b->tinggi && a->nilai == b->nilai &&
           strcmp(a->label, b->label) == 0 &&
           strcmp(a->isi, b->isi) == 0;
}
static void atur_posisi_view(JNIEnv *env, jobject view,
                             const ElemenAkses *e) {
    jobject params = buat_params(env, e->x, e->y, e->lebar, e->tinggi);
    if (params) {
        view_void_objek(env, view, "android/view/View",
                        "setLayoutParams",
                        "(Landroid/view/ViewGroup$LayoutParams;)V",
                        params);
        jni_hapus_lokal(env, params);
    }
}

/* Sinkronkan registri elemen ke Button/EditText asli. Pemanggil
 * memegang mutex dan berada di utas UI. Hanya yang berubah yang
 * disentuh, agar tidak memicu layout/aksesibilitas berulang. */
static void sinkronkan_view_asli(JNIEnv *env) {
    int i;
    if (!env || !app.akar_java) return;
    app.sedang_sinkron = 1;
    for (i = 0; i < TOMBOL_MAKS; i++) {
        const ElemenAkses *e =
            i < app.jumlah_elemen ? &app.elemen[i] : NULL;
        jobject tombol = app.tombol_java[i];
        jobject keterangan = app.keterangan_java[i];
        jobject kolom = app.kolom_java[i];
        if (!e) {
            if (tombol && app.sinkron_tombol_valid[i]) {
                view_void_int(env, tombol, "android/view/View",
                              "setVisibility", "(I)V", HILANG);
                app.sinkron_tombol_valid[i] = 0;
            }
            if (kolom && app.sinkron_kolom_valid[i]) {
                view_void_int(env, kolom, "android/view/View",
                              "setVisibility", "(I)V", HILANG);
                app.sinkron_kolom_valid[i] = 0;
            }
            if (keterangan)
                view_void_int(env, keterangan, "android/view/View",
                              "setVisibility", "(I)V", HILANG);
            continue;
        }
        if (e->jenis == ELEMEN_KOLOM) {
            if (tombol && app.sinkron_tombol_valid[i]) {
                view_void_int(env, tombol, "android/view/View",
                              "setVisibility", "(I)V", HILANG);
                app.sinkron_tombol_valid[i] = 0;
            }
            if (!kolom) continue;
            if (app.sinkron_kolom_valid[i] &&
                elemen_sama(&app.sinkron_kolom[i], e))
                continue;
            {
                /* Baris kolom dibagi dua persis gambar:
                 * keterangan TextView di atas (44% baris,
                 * sama dengan gambar_kolom Nusantara yang
                 * menggambar kotak mulai 0,44 tinggi baris),
                 * EditText di kotak bawahnya. Keterangan
                 * berubah real time mengikuti ketikan karena
                 * label elemen digambar ulang tiap ketikan
                 * sah dan disinkronkan ke TextView ini. */
                ElemenAkses batas = *e;
                int tinggi_keterangan = e->tinggi * 44 / 100;
                if (tinggi_keterangan < 1) tinggi_keterangan = 1;
                if (tinggi_keterangan > e->tinggi - 1)
                    tinggi_keterangan = e->tinggi - 1;
                if (keterangan) {
                    batas.tinggi = tinggi_keterangan;
                    atur_posisi_view(env, keterangan, &batas);
                    view_void_teks(env, keterangan,
                                   "android/widget/TextView",
                                   "setText", e->label);
                    view_void_int(env, keterangan,
                                  "android/view/View",
                                  "setVisibility", "(I)V", TAMPIL);
                }
                batas.y = e->y + tinggi_keterangan;
                batas.tinggi = e->tinggi - tinggi_keterangan;
                atur_posisi_view(env, kolom, &batas);
            }
            /* Tanpa contentDescription/hint pada EditText:
             * dokumentasi resmi Android menyebut
             * contentDescription pada elemen yang bisa
             * diedit dapat mengganggu pembacaan teks ketikan;
             * keterangan disampaikan TextView labelFor di
             * atasnya sebagai perhentian tersendiri. */
            /* Kolom band dB (0..31) dan Ambang kompresor
             * (140) boleh negatif: TYPE_NUMBER_FLAG_SIGNED. */
            view_void_int(env, kolom, "android/widget/TextView",
                          "setInputType", "(I)V",
                          e->indeks == 500 ? 1 :
                          (e->indeks >= 0 && e->indeks < 64) ||
                          e->indeks == 140 ? 4098 : 2);
            {
                /* Jangan timpa ketikan bos yang sedang berjalan. */
                jmethodID id_fokus = metode_dari(
                    env, "android/view/View", "isFocused", "()Z");
                int fokus = 0;
                if (id_fokus) {
                    FnCallBooleanMethod panggil =
                        (FnCallBooleanMethod)tabel_jni(env)[37];
                    fokus = panggil(env, kolom, id_fokus);
                    jni_ada_eksepsi(env);
                }
                if (!fokus) {
                    char nilai_teks[96];
                    if (e->indeks == 500)
                        snprintf(nilai_teks, sizeof(nilai_teks),
                                 "%s", e->isi);
                    else
                        snprintf(nilai_teks, sizeof(nilai_teks),
                                 "%d", e->nilai);
                    /* Nilai awal tampil apa adanya (crossover
                     * Frekuensi 0%, Volume 0%, band 0 dB);
                     * setText
                     * programatik ini tidak
                     * boleh memicu TextWatcher real time. */
                    app.mengisi_programatik = 1;
                    view_void_teks(env, kolom,
                                   "android/widget/TextView",
                                   "setText", nilai_teks);
                    app.mengisi_programatik = 0;
                    view_void_int(env, kolom,
                                  "android/widget/EditText",
                                  "setSelection", "(I)V",
                                  (int)strlen(nilai_teks));
                }
            }
            view_void_int(env, kolom, "android/view/View",
                          "setVisibility", "(I)V", TAMPIL);
            app.sinkron_kolom[i] = *e;
            app.sinkron_kolom_valid[i] = 1;
        } else {
            if (kolom && app.sinkron_kolom_valid[i]) {
                view_void_int(env, kolom, "android/view/View",
                              "setVisibility", "(I)V", HILANG);
                app.sinkron_kolom_valid[i] = 0;
            }
            if (keterangan)
                view_void_int(env, keterangan, "android/view/View",
                              "setVisibility", "(I)V", HILANG);
            if (!tombol) continue;
            if (app.sinkron_tombol_valid[i] &&
                elemen_sama(&app.sinkron_tombol[i], e))
                continue;
            atur_posisi_view(env, tombol, e);
            view_void_teks(env, tombol, "android/widget/TextView",
                           "setText", e->label);
            view_void_int(env, tombol, "android/view/View",
                          "setVisibility", "(I)V", TAMPIL);
            app.sinkron_tombol[i] = *e;
            app.sinkron_tombol_valid[i] = 1;
        }
    }
    app.sedang_sinkron = 0;
    app.sinkron_tertunda = 0;
}

/* Dipanggil gambar_ulang() (mutex dipegang): sinkron langsung di
 * utas UI, atau post Runnable ke akar bila dari utas lain. */
static void jadwalkan_sinkron(JNIEnv *env) {
    if (!env || !app.akar_java) return;
    if (app.utas_ui_ada && pthread_equal(pthread_self(), app.utas_ui)) {
        sinkronkan_view_asli(env);
        return;
    }
    if (app.sinkron_tertunda || !app.pendengar_sinkron) return;
    app.sinkron_tertunda = 1;
    {
        jmethodID id = metode_dari(env, "android/view/View", "post",
                                   "(Ljava/lang/Runnable;)Z");
        int terposting = 0;
        if (id) {
            FnCallBooleanMethod panggil =
                (FnCallBooleanMethod)tabel_jni(env)[37];
            terposting = panggil(env, app.akar_java, id,
                                 app.pendengar_sinkron);
            if (jni_ada_eksepsi(env)) terposting = 0;
        }
        /* v44: post yang gagal/ditolak tidak boleh mengunci
         * sinkronisasi kontrol selamanya (TalkBack mentok). */
        if (!terposting) app.sinkron_tertunda = 0;
    }
}
static void native_sinkron(JNIEnv *env, jobject pendengar) {
    char status_volume[200];
    int ada_status_volume = 0;
    (void)pendengar;
    app.jni = env;
    if (app.volume_status_tertunda) {
        snprintf(status_volume, sizeof(status_volume), "%s",
                 app.volume_status);
        app.volume_status_tertunda = 0;
        ada_status_volume = 1;
    }
    kunci();
    sinkronkan_view_asli(env);
    lepas_kunci();
    /* Status kuning jujur bila suara asli belum teredam penuh. */
    if (ada_status_volume) umumkan(env, status_volume);
    if (app.panel_status_tertunda) {
        app.panel_status_tertunda = 0;
        umumkan(env, "Dibuka dari pemutar musik, "
                     "PlaEqualizer siap");
    }
    if (toko_umum_tertunda) {
        char umum_toko[512];
        snprintf(umum_toko, sizeof(umum_toko), "%s",
                 toko_umum_teks);
        toko_umum_tertunda = 0;
        umumkan(env, umum_toko);
    }
}

static int id_view(JNIEnv *env, jobject view) {
    jmethodID id = metode_dari(env, "android/view/View", "getId",
                               "()I");
    FnCallIntMethod panggil;
    int hasil;
    if (!id || !view) return -1;
    panggil = (FnCallIntMethod)tabel_jni(env)[49];
    hasil = panggil(env, view, id);
    if (jni_ada_eksepsi(env)) return -1;
    return hasil;
}

/* Klik Button asli (sentuhan langsung maupun ketuk dua kali
 * TalkBack): jalankan logika sentuh() Nusantara di tengah tombol,
 * gambar ulang + sinkron, umumkan status baru. */
static void native_klik(JNIEnv *env, jobject pendengar, jobject view) {
    int indeks = id_view(env, view) - ID_TOMBOL_AWAL;
    ElemenAkses e;
    int ada = 0;
    char status[640];
    NusValue args[3];
    (void)pendengar;
    app.jni = env;
    if (indeks < 0 || indeks >= TOMBOL_MAKS) return;
    kunci();
    if (indeks < app.jumlah_elemen &&
        app.elemen[indeks].jenis == ELEMEN_TOMBOL) {
        e = app.elemen[indeks];
        ada = 1;
    }
    if (!ada || !app.vm_siap || !app.vm || !app.utama_sudah) {
        lepas_kunci();
        return;
    }
    args[0] = nus_angka(e.x + e.lebar / 2.0);
    args[1] = nus_angka(e.y + e.tinggi / 2.0);
    args[2] = nus_angka(0);
    /* Aplikasi boleh menyediakan klik_pada() sendiri
     * (PlaEqualizer membedakan klik dari sentuh kolom);
     * bila tidak ada, klik TalkBack langsung menjalankan
     * sentuh() — tanpa ini tombol aplikasi seperti
     * PlaMedia hanya membacakan keterangan. */
    if (nus_vm_ada_fungsi(app.vm, "klik_pada")) {
        if (!nus_vm_panggil(app.vm, "klik_pada", args, 3, NULL))
            LOGE("klik_pada() dari klik tombol gagal: %s",
                 nus_vm_galat(app.vm));
    } else if (!nus_vm_panggil(app.vm, "sentuh", args, 3,
                               NULL)) {
        LOGE("sentuh() dari klik tombol gagal: %s",
             nus_vm_galat(app.vm));
    }
    gambar_ulang();
    snprintf(status, sizeof(status), "%s", app.status_akses);
    lepas_kunci();
    /* Saat alur izin berjalan, pengumuman tahap sudah diucapkan
     * di dalam alur itu sendiri sebelum tiap dialog; jangan
     * mengumumkan apa pun lagi sesudahnya agar tidak menimpa
     * dialog sistem / tahap berikutnya. */
    if (app.tunda_aksi == TUNDA_TIDAK_ADA)
        umumkan(env, status);
}


/* Kolom isian angka (v24): bos mengetik angkanya sendiri dan
 * tiap ketikan yang sah langsung diterapkan real time lewat
 * TextWatcher (afterTextChanged), tanpa menunggu Selesai/
 * Enter/fokus hilang — di v23 penerapan hanya terjadi pada
 * Selesai/Enter, sehingga bos mengisi angka dan tidak ada
 * perubahan apa pun. Fokus hilang dan Selesai/Enter tetap
 * menerapkan sebagai pengaman dan mengkanonikkan isi kotak.
 * Nilai sementara belum lengkap (kotak kosong, tanda minus
 * saja) tidak merusak suara dan tidak diumumkan; begitu
 * angka sah terbentuk langsung diterapkan + diumumkan
 * singkat. Di luar rentang saat mengetik tidak diterapkan
 * dan tidak diumumkan berulang; pada Selesai/fokus hilang
 * ditolak dengan pengumuman rentang dan kotak kembali ke
 * nilai lama. */
static int urai_angka_kolom(const char *teks, int *hasil) {
    long nilai = 0;
    int negatif = 0, digit = 0;
    const char *p = teks;
    if (!p) return 0;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '-') { negatif = 1; p++; }
    else if (*p == '+') p++;
    for (; *p >= '0' && *p <= '9'; p++) {
        digit = 1;
        nilai = nilai * 10 + (*p - '0');
        if (nilai > 100000) return 0;
    }
    while (*p == ' ' || *p == '\t') p++;
    if (!digit || *p != '\0') return 0;
    *hasil = (int)(negatif ? -nilai : nilai);
    return 1;
}
/* Baca teks dari Editable/TextView menjadi buffer C. */
static void baca_teks_java(JNIEnv *env, jobject teks_java,
                           char *buf, int ukuran) {
    typedef const char *(*FnGetStringUTFChars)(JNIEnv *, jobject,
                                               unsigned char *);
    typedef void (*FnReleaseStringUTFChars)(JNIEnv *, jobject,
                                            const char *);
    buf[0] = '\0';
    if (!teks_java) return;
    {
        FnGetStringUTFChars ambil =
            (FnGetStringUTFChars)tabel_jni(env)[169];
        FnReleaseStringUTFChars lepas =
            (FnReleaseStringUTFChars)tabel_jni(env)[170];
        const char *chars = ambil(env, teks_java, NULL);
        if (chars) {
            snprintf(buf, ukuran, "%s", chars);
            lepas(env, teks_java, chars);
        }
        jni_ada_eksepsi(env);
    }
}
static void baca_isi_kotak(JNIEnv *env, jobject view,
                           char *buf, int ukuran) {
    jobject editable = jni_panggil_objek(
        env, view, "android/widget/EditText", "getText",
        "()Landroid/text/Editable;");
    jobject teks_java = editable ? jni_panggil_objek(
        env, editable, "java/lang/Object", "toString",
        "()Ljava/lang/String;") : NULL;
    baca_teks_java(env, teks_java, buf, ukuran);
    jni_hapus_lokal(env, teks_java);
    jni_hapus_lokal(env, editable);
}
/* mode: 0 = ketikan real time, 1 = Selesai/Enter,
 * 2 = fokus hilang. */
static void terapkan_isi_kolom(JNIEnv *env, int slot, jobject view,
                               const char *teks_kotak, int mode) {
    char status[640];
    int nilai = 0, sah, diterima = 0, nilai_lama = 0;
    NusValue args[2], hasil;
    if (slot < 0 || slot >= TOMBOL_MAKS) return;
    sah = urai_angka_kolom(teks_kotak, &nilai);
    if (!sah && mode == 0 &&
        !(slot < app.jumlah_elemen &&
          app.elemen[slot].indeks == 500))
        return;
    kunci();
    if (slot >= app.jumlah_elemen ||
        app.elemen[slot].jenis != ELEMEN_KOLOM ||
        !app.vm_siap || !app.vm || !app.utama_sudah) {
        lepas_kunci();
        return;
    }
    nilai_lama = app.elemen[slot].nilai;
    if (app.elemen[slot].indeks == 500) {
        args[0] = nus_angka(500);
        args[1] = nus_teks(teks_kotak);
        if (nus_vm_panggil(app.vm, "ubah_teks_kolom", args, 2,
                           &hasil)) {
            diterima = nus_ke_angka(hasil) != 0.0;
            nus_nilai_lepas(hasil);
        }
        nus_nilai_lepas(args[1]);
    } else if (sah) {
        args[0] = nus_angka(app.elemen[slot].indeks);
        args[1] = nus_angka(nilai);
        if (nus_vm_panggil(app.vm, "ubah_kolom", args, 2, &hasil)) {
            diterima = nus_ke_angka(hasil) != 0.0;
            nus_nilai_lepas(hasil);
        } else {
            LOGE("ubah_kolom() dari EditText gagal: %s",
                 nus_vm_galat(app.vm));
        }
    }
    gambar_ulang();
    snprintf(status, sizeof(status), "%s", app.status_akses);
    if (mode != 0 && view && slot < app.jumlah_elemen &&
        app.elemen[slot].jenis == ELEMEN_KOLOM) {
        /* Kanonikkan kotak ke nilai sah terakhir (penolakan
         * luar rentang mengembalikan nilai lama). setText
         * programatik dijaga agar TextWatcher tidak
         * menerapkannya lagi. */
        char nilai_teks[96];
        if (app.elemen[slot].indeks == 500)
            snprintf(nilai_teks, sizeof(nilai_teks), "%s",
                     app.elemen[slot].isi);
        else
            snprintf(nilai_teks, sizeof(nilai_teks), "%d",
                     app.elemen[slot].nilai);
        app.mengisi_programatik = 1;
        view_void_teks(env, view, "android/widget/TextView",
                       "setText", nilai_teks);
        app.mengisi_programatik = 0;
        view_void_int(env, view, "android/widget/EditText",
                      "setSelection", "(I)V",
                      (int)strlen(nilai_teks));
        app.sinkron_kolom[slot] = app.elemen[slot];
        app.sinkron_kolom_valid[slot] = 1;
    }
    lepas_kunci();
    (void)status; (void)diterima; (void)nilai_lama;
    /* Diam total (v26, penegasan bos): tidak ada pengumuman
     * suara per ketikan dan tidak ada teks ngambang/terbang
     * yang membuat TalkBack mengucapkan kata-kata panjang.
     * Bos cukup menekan angka yang diinginkan, suara berubah
     * real time diam-diam; kalau ingin tahu perubahannya,
     * bos geser ke keterangan TextView sebelum kolomnya.
     * Penolakan luar rentang juga diam: kotak kembali ke
     * nilai sah terakhir dan keterangan tetap menunjukkan
     * nilai yang berlaku. */
    return;
}
/* TextWatcher.afterTextChanged: real time per ketikan. */
static void native_teks(JNIEnv *env, jobject pendengar, int slot,
                        jobject editable) {
    char teks_kotak[64];
    jobject teks_java;
    (void)pendengar;
    app.jni = env;
    if (app.mengisi_programatik || app.sedang_sinkron) return;
    if (slot < 0 || slot >= TOMBOL_MAKS) return;
    teks_java = editable ? jni_panggil_objek(
        env, editable, "java/lang/Object", "toString",
        "()Ljava/lang/String;") : NULL;
    baca_teks_java(env, teks_java, teks_kotak,
                   sizeof(teks_kotak));
    jni_hapus_lokal(env, teks_java);
    terapkan_isi_kolom(env, slot, app.kolom_java[slot],
                       teks_kotak, 0);
}
/* OnFocusChangeListener: fokus hilang menerapkan isi kotak. */
static void native_fokus(JNIEnv *env, jobject pendengar,
                         jobject view, unsigned char punya_fokus) {
    char teks_kotak[64];
    int slot;
    (void)pendengar;
    app.jni = env;
    if (punya_fokus) return;
    slot = id_view(env, view) - ID_KOLOM_AWAL;
    if (slot < 0 || slot >= TOMBOL_MAKS) return;
    baca_isi_kotak(env, view, teks_kotak, sizeof(teks_kotak));
    terapkan_isi_kolom(env, slot, view, teks_kotak, 2);
}
static unsigned char native_isi(JNIEnv *env, jobject pendengar,
                                jobject view, int aksi_id,
                                jobject peristiwa) {
    int slot = id_view(env, view) - ID_KOLOM_AWAL;
    char teks_kotak[64];
    int enter_fisik = 0;
    (void)pendengar;
    app.jni = env;
    if (peristiwa) {
        jmethodID id_kode = metode_dari(env, "android/view/KeyEvent",
                                        "getKeyCode", "()I");
        jmethodID id_aksi = metode_dari(env, "android/view/KeyEvent",
                                        "getAction", "()I");
        FnCallIntMethod panggil =
            (FnCallIntMethod)tabel_jni(env)[49];
        int kode = id_kode ? panggil(env, peristiwa, id_kode) : 0;
        int aksi = id_aksi ? panggil(env, peristiwa, id_aksi) : 0;
        jni_ada_eksepsi(env);
        if (kode == 66 /* KEYCODE_ENTER */) {
            enter_fisik = 1;
            if (aksi != 0 /* ACTION_DOWN */) return 1;
        }
    }
    if (!enter_fisik && aksi_id != 6 /* IME_ACTION_DONE */ &&
        aksi_id != 0)
        return 0;
    if (slot < 0 || slot >= TOMBOL_MAKS) return 0;
    baca_isi_kotak(env, view, teks_kotak, sizeof(teks_kotak));
    terapkan_isi_kolom(env, slot, view, teks_kotak, 1);
    /* 0 untuk Done agar Android menutup papan ketik; 1 untuk
     * Enter fisik agar tidak dobel. */
    return enter_fisik ? 1 : 0;
}


/* Tombol kembali bawaan HP (v21): tutup layar daftar/menu/
 * panel saat ini ke menu sebelumnya dan umumkan tujuannya.
 * Kembali 0 hanya di layar utama, agar onBackPressed DEX
 * meneruskan ke super (keluar seperti biasa). */
static unsigned char native_kembali(JNIEnv *env, jobject aktivitas) {
    NusValue hasil;
    char status[640];
    int ditangani = 0;
    (void)aktivitas;
    app.jni = env;
    kunci();
    if (app.vm_siap && app.vm && app.utama_sudah &&
        nus_vm_panggil(app.vm, "kembali_layar", NULL, 0, &hasil)) {
        ditangani = nus_ke_angka(hasil) != 0.0;
        nus_nilai_lepas(hasil);
    }
    if (ditangani) {
        gambar_ulang();
        snprintf(status, sizeof(status), "%s", app.status_akses);
    }
    lepas_kunci();
    if (ditangani) umumkan(env, status);
    return ditangani ? 1 : 0;
}

/* Aksi notifikasi Matikan/Nyalakan (v30), dipanggil
 * PenerimaAksi.onReceive hasil generator DEX. Berlaku kedua
 * mode; sesudah mati notifikasi tetap dipasang dengan aksi
 * Nyalakan. DSP Murni yang dinyalakan dari notifikasi membuka
 * aplikasi dulu karena Android mewajibkan dialog izin
 * bagikan layar setiap kali. */
static void native_aksi_notifikasi(JNIEnv *env, jobject penerima,
                                   jobject konteks, jobject intent) {
    jobject kunci = NULL, nilai = NULL;
    char aksi[32];
    (void)penerima;
    app.jni = env;
    /* Status pasang/lepas, alarm periksa, dan BOOT urusan
     * mesin toko; aksi notifikasi EQ lanjut di bawah. */
    if (toko_tangani_intent(env, konteks, intent)) return;
    aksi[0] = '\0';
    if (intent) {
        jmethodID id = metode_dari(
            env, "android/content/Intent", "getStringExtra",
            "(Ljava/lang/String;)Ljava/lang/String;");
        kunci = jni_teks(env, "aksi");
        if (id && kunci) {
            FnCallObjectMethod panggil =
                (FnCallObjectMethod)tabel_jni(env)[34];
            nilai = panggil(env, intent, id, kunci);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, nilai);
                nilai = NULL;
            }
        }
        jni_hapus_lokal(env, kunci);
        if (nilai) {
            typedef const char *(*FnAmbil)(JNIEnv *, jobject,
                                           unsigned char *);
            typedef void (*FnLepas)(JNIEnv *, jobject,
                                    const char *);
            FnAmbil ambil = (FnAmbil)tabel_jni(env)[169];
            FnLepas lepas = (FnLepas)tabel_jni(env)[170];
            const char *chars = ambil(env, nilai, NULL);
            if (chars) {
                snprintf(aksi, sizeof(aksi), "%s", chars);
                lepas(env, nilai, chars);
            }
            jni_ada_eksepsi(env);
        }
        jni_hapus_lokal(env, nilai);
    }
    /* Sesi audio pemutar (v40): pemutar yang mengumumkan
     * ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION memberi
     * EXTRA_AUDIO_SESSION; PresetReverb dipasang di sesi
     * itu. CLOSE melepasnya. */
    if (intent) {
        char nama_aksi[96];
        jobject nilai_aksi = NULL;
        jmethodID id_aksi = metode_dari(
            env, "android/content/Intent", "getAction",
            "()Ljava/lang/String;");
        nama_aksi[0] = '\0';
        if (id_aksi) {
            FnCallObjectMethod panggil =
                (FnCallObjectMethod)tabel_jni(env)[34];
            nilai_aksi = panggil(env, intent, id_aksi);
            if (jni_ada_eksepsi(env)) {
                jni_hapus_lokal(env, nilai_aksi);
                nilai_aksi = NULL;
            }
        }
        if (nilai_aksi) {
            typedef const char *(*FnAmbil)(JNIEnv *, jobject,
                                           unsigned char *);
            typedef void (*FnLepas)(JNIEnv *, jobject,
                                    const char *);
            FnAmbil ambil = (FnAmbil)tabel_jni(env)[169];
            FnLepas lepas = (FnLepas)tabel_jni(env)[170];
            const char *chars = ambil(env, nilai_aksi, NULL);
            if (chars) {
                snprintf(nama_aksi, sizeof(nama_aksi), "%s",
                         chars);
                lepas(env, nilai_aksi, chars);
            }
            jni_ada_eksepsi(env);
        }
        jni_hapus_lokal(env, nilai_aksi);
        if (strstr(nama_aksi, "OPEN_AUDIO_EFFECT") ||
            strstr(nama_aksi, "CLOSE_AUDIO_EFFECT")) {
            jmethodID id_int = metode_dari(
                env, "android/content/Intent", "getIntExtra",
                "(Ljava/lang/String;I)I");
            jobject kunci_sesi =
                jni_teks(env, "android.media.extra.AUDIO_SESSION");
            int sesi = 0;
            if (id_int && kunci_sesi) {
                FnCallIntMethod panggil =
                    (FnCallIntMethod)tabel_jni(env)[49];
                sesi = panggil(env, intent, id_int, kunci_sesi,
                               0);
                if (jni_ada_eksepsi(env)) sesi = 0;
            }
            jni_hapus_lokal(env, kunci_sesi);
            if (strstr(nama_aksi, "OPEN_AUDIO_EFFECT") &&
                sesi > 0) {
                if (app.gema_sesi_pemutar != sesi)
                    lepas_efek_opsional(env,
                                        &app.gema_objek_sesi);
                app.gema_sesi_pemutar = sesi;
                gema_terapkan();
                LOGI("sesi pemutar dibuka: %d", sesi);
            } else if (strstr(nama_aksi, "CLOSE_AUDIO_EFFECT") &&
                       sesi == app.gema_sesi_pemutar) {
                lepas_efek_opsional(env, &app.gema_objek_sesi);
                app.gema_sesi_pemutar = 0;
                gema_terapkan();
                LOGI("sesi pemutar ditutup: %d", sesi);
            }
            return;
        }
    }
    LOGI("aksi notifikasi: %s", aksi);
    if (strcmp(aksi, "matikan") == 0) {
        eq_matikan_total();
        if (app.vm_siap && app.vm) {
            nus_vm_atur_global_angka(app.vm, "menyala", 0);
            nus_vm_atur_global_angka(app.vm, "ditolak", 0);
        }
        app.perlu_gambar = 1;
        pasang_notifikasi_mati(env, konteks);
        umumkan(env, "PlaEqualizer mati");
        return;
    }
    if (strcmp(aksi, "nyalakan") != 0) return;
    {
        int menyala = seketika_nyalakan();
        if (app.vm_siap && app.vm) {
            nus_vm_atur_global_angka(app.vm, "menyala",
                                     menyala ? 1 : 0);
            nus_vm_atur_global_angka(app.vm, "ditolak",
                                     menyala ? 0 : 1);
        }
        app.perlu_gambar = 1;
        if (!menyala) pasang_notifikasi_mati(env, konteks);
    }
}

/* Pendaftaran metode native untuk semua kelas DEX kita. */
static void daftar_untuk_kelas(JNIEnv *env, const char *kelas_nama,
                               const MetodeNative *metode, int jumlah) {
    jclass kelas = jni_kelas(env, kelas_nama);
    FnRegisterNatives daftar;
    if (!kelas) return; /* APK v1 dex kosong: wajar, abaikan */
    daftar = (FnRegisterNatives)tabel_jni(env)[215];
    if (daftar(env, kelas, metode, jumlah) != 0)
        jni_ada_eksepsi(env);
    jni_hapus_lokal(env, kelas);
}

/* Daftarkan metode native ke kelas yang sama di kedua
 * paket (id.pla.equalizer dan id.pla.media); paket yang
 * tidak ada di APK ini dilewati diam-diam oleh
 * daftar_untuk_kelas. */
static void daftar_untuk_kedua_paket(JNIEnv *env,
                                     const char *nama_kelas,
                                     const MetodeNative *metode,
                                     int jumlah) {
    char buf[128];
    int i;
    for (i = 0; i < 4; i++) {
        snprintf(buf, sizeof(buf), "%s/%s", PAKET_DIKENAL[i],
                 nama_kelas);
        daftar_untuk_kelas(env, buf, metode, jumlah);
    }
}

static void daftar_metode_native(JNIEnv *env) {
    static const MetodeNative metode_utama[] = {
        {"nativeMulai", "()V", (void *)native_mulai},
        {"nativeHasilIzinRekam", "(I[Ljava/lang/String;[I)V",
         (void *)native_hasil_izin_rekam},
        {"nativeHasilAktivitas",
         "(IILandroid/content/Intent;)V",
         (void *)native_hasil_aktivitas},
        {"nativeHancur", "()V", (void *)native_aktivitas_hancur},
        {"nativeKembali", "()Z", (void *)native_kembali},
    };
    static const MetodeNative metode_sentuh[] = {
        {"nativeSentuh",
         "(Landroid/view/View;Landroid/view/MotionEvent;)Z",
         (void *)native_sentuh},
    };
    static const MetodeNative metode_permukaan[] = {
        {"nativeDibuat", "(Landroid/view/SurfaceHolder;)V",
         (void *)native_permukaan_dibuat},
        {"nativeBerubah", "(Landroid/view/SurfaceHolder;III)V",
         (void *)native_permukaan_berubah},
        {"nativeHancur", "(Landroid/view/SurfaceHolder;)V",
         (void *)native_permukaan_hancur},
    };
    static const MetodeNative metode_klik[] = {
        {"nativeKlik", "(Landroid/view/View;)V",
         (void *)native_klik},
    };
    static const MetodeNative metode_isi[] = {
        {"nativeIsi",
         "(Landroid/widget/TextView;ILandroid/view/KeyEvent;)Z",
         (void *)native_isi},
    };
    static const MetodeNative metode_teks[] = {
        {"nativeTeks", "(ILandroid/text/Editable;)V",
         (void *)native_teks},
    };
    static const MetodeNative metode_fokus[] = {
        {"nativeFokus", "(Landroid/view/View;Z)V",
         (void *)native_fokus},
    };
    static const MetodeNative metode_sinkron[] = {
        {"nativeSinkron", "()V", (void *)native_sinkron},
    };
    static const MetodeNative metode_tunda[] = {
        {"nativeTunda", "()V", (void *)native_tunda},
    };
    daftar_untuk_kedua_paket(env, "MainActivity", metode_utama, 5);
    {
        static const MetodeNative metode_layanan_eq[] = {
            {"nativeEqLayananMulai", "()V",
             (void *)native_eq_layanan_mulai},
            {"nativeEqLayananHancur", "()V",
             (void *)native_eq_layanan_hancur},
        };
        {
            static const MetodeNative metode_penerima[] = {
                {"nativeAksiNotifikasi",
                 "(Landroid/content/Context;"
                 "Landroid/content/Intent;)V",
                 (void *)native_aksi_notifikasi},
            };
            daftar_untuk_kedua_paket(env, "PenerimaAksi", metode_penerima, 1);
        }
        daftar_untuk_kedua_paket(env, "LayananEq", metode_layanan_eq, 2);
    }
    daftar_untuk_kedua_paket(env, "PendengarSentuh", metode_sentuh, 1);
    daftar_untuk_kedua_paket(env, "PendengarPermukaan", metode_permukaan, 3);
    daftar_untuk_kedua_paket(env, "PendengarKlik", metode_klik, 1);
    daftar_untuk_kedua_paket(env, "PendengarIsi", metode_isi, 1);
    daftar_untuk_kedua_paket(env, "PendengarTeks", metode_teks, 1);
    daftar_untuk_kedua_paket(env, "PendengarFokus", metode_fokus, 1);
    daftar_untuk_kedua_paket(env, "PendengarSinkron", metode_sinkron, 1);
    daftar_untuk_kedua_paket(env, "PendengarTunda", metode_tunda, 1);
    {
        static const MetodeNative metode_sensor[] = {
            {"nativeSensor",
             "(Landroid/hardware/SensorEvent;)V",
             (void *)hp_native_sensor},
        };
        daftar_untuk_kedua_paket(env, "PendengarSensor",
                                 metode_sensor, 1);
    }
    {
        /* Kamera di dalam aplikasi sendiri (PlaMedia v4):
         * callback Camera2/ImageReader/TextureView kita. */
        static const MetodeNative metode_kamera[] = {
            {"nativeKameraPeristiwa",
             "(ILandroid/hardware/camera2/CameraDevice;I)V",
             (void *)hp_native_kamera_peristiwa},
        };
        static const MetodeNative metode_sesi_kamera[] = {
            {"nativeSesiKamera",
             "(ILandroid/hardware/camera2/"
             "CameraCaptureSession;)V",
             (void *)hp_native_sesi_kamera},
        };
        static const MetodeNative metode_gambar_kamera[] = {
            {"nativeGambarKamera",
             "(Landroid/media/ImageReader;)V",
             (void *)hp_native_gambar_kamera},
        };
        static const MetodeNative metode_tangkap_kamera[] = {
            {"nativeTangkapGagal", "()V",
             (void *)hp_native_tangkap_gagal},
        };
        static const MetodeNative metode_pratinjau_kamera[] = {
            {"nativePratinjauSiap",
             "(Landroid/graphics/SurfaceTexture;II)V",
             (void *)hp_native_pratinjau_siap},
            {"nativePratinjauUkuran",
             "(Landroid/graphics/SurfaceTexture;II)V",
             (void *)hp_native_pratinjau_ukuran},
            {"nativePratinjauHancur",
             "(Landroid/graphics/SurfaceTexture;)Z",
             (void *)hp_native_pratinjau_hancur},
        };
        daftar_untuk_kedua_paket(env, "PendengarKamera",
                                 metode_kamera, 1);
        daftar_untuk_kedua_paket(env, "PendengarSesiKamera",
                                 metode_sesi_kamera, 1);
        daftar_untuk_kedua_paket(env, "PendengarGambarKamera",
                                 metode_gambar_kamera, 1);
        daftar_untuk_kedua_paket(env, "PendengarTangkapKamera",
                                 metode_tangkap_kamera, 1);
        daftar_untuk_kedua_paket(env, "PendengarPratinjauKamera",
                                 metode_pratinjau_kamera, 3);
    }
}

int JNI_OnLoad(JavaVM *vm, void *dicadangkan) {
    typedef int (*FnGetEnv)(JavaVM *, JNIEnv **, int);
    FnGetEnv get_env;
    JNIEnv *env = NULL;
    (void)dicadangkan;
    LOGI("checkpoint: JNI_OnLoad");
    app.java_vm = vm;
    get_env = (FnGetEnv)tabel_vm(vm)[6];
    if (get_env(vm, &env, 0x00010006 /* JNI_VERSION_1_6 */) == 0 && env) {
        daftar_metode_native(env);
        jni_ada_eksepsi(env); /* jangan tinggalkan eksepsi */
    }
    LOGI("checkpoint: JNI_OnLoad selesai");
    return 0x00010006;
}

/* Simbol mangling JNI sebagai cadangan resolusi metode native. */
void Java_id_pla_equalizer_MainActivity_nativeMulai(
    JNIEnv *env, jobject aktivitas) {
    native_mulai(env, aktivitas);
}
void Java_id_pla_equalizer_MainActivity_nativeHasilIzinRekam(
    JNIEnv *env, jobject aktivitas, int kode_minta, jarray izin,
    jarray hasil) {
    native_hasil_izin_rekam(env, aktivitas, kode_minta, izin, hasil);
}
void Java_id_pla_equalizer_MainActivity_nativeHasilAktivitas(
    JNIEnv *env, jobject aktivitas, int kode, int hasil_kode,
    jobject data) {
    native_hasil_aktivitas(env, aktivitas, kode, hasil_kode, data);
}
void Java_id_pla_equalizer_MainActivity_nativeHancur(
    JNIEnv *env, jobject aktivitas) {
    native_aktivitas_hancur(env, aktivitas);
}
unsigned char Java_id_pla_equalizer_MainActivity_nativeKembali(
    JNIEnv *env, jobject aktivitas) {
    return native_kembali(env, aktivitas);
}
void Java_id_pla_equalizer_LayananEq_nativeEqLayananMulai(
    JNIEnv *env, jobject layanan) {
    native_eq_layanan_mulai(env, layanan);
}
void Java_id_pla_equalizer_LayananEq_nativeEqLayananHancur(
    JNIEnv *env, jobject layanan) {
    native_eq_layanan_hancur(env, layanan);
}
unsigned char Java_id_pla_equalizer_PendengarSentuh_nativeSentuh(
    JNIEnv *env, jobject pendengar, jobject tampilan, jobject peristiwa) {
    return native_sentuh(env, pendengar, tampilan, peristiwa);
}
void Java_id_pla_equalizer_PendengarPermukaan_nativeDibuat(
    JNIEnv *env, jobject pendengar, jobject pemegang) {
    native_permukaan_dibuat(env, pendengar, pemegang);
}
void Java_id_pla_equalizer_PendengarPermukaan_nativeBerubah(
    JNIEnv *env, jobject pendengar, jobject pemegang, int format,
    int lebar, int tinggi) {
    native_permukaan_berubah(env, pendengar, pemegang, format,
                             lebar, tinggi);
}
void Java_id_pla_equalizer_PendengarPermukaan_nativeHancur(
    JNIEnv *env, jobject pendengar, jobject pemegang) {
    native_permukaan_hancur(env, pendengar, pemegang);
}
void Java_id_pla_equalizer_PendengarKlik_nativeKlik(
    JNIEnv *env, jobject pendengar, jobject view) {
    native_klik(env, pendengar, view);
}
unsigned char Java_id_pla_equalizer_PendengarIsi_nativeIsi(
    JNIEnv *env, jobject pendengar, jobject view, int aksi_id,
    jobject peristiwa) {
    return native_isi(env, pendengar, view, aksi_id, peristiwa);
}
void Java_id_pla_equalizer_PendengarTeks_nativeTeks(
    JNIEnv *env, jobject pendengar, int slot, jobject editable) {
    native_teks(env, pendengar, slot, editable);
}
void Java_id_pla_equalizer_PendengarFokus_nativeFokus(
    JNIEnv *env, jobject pendengar, jobject view,
    unsigned char punya_fokus) {
    native_fokus(env, pendengar, view, punya_fokus);
}
void Java_id_pla_equalizer_PendengarSinkron_nativeSinkron(
    JNIEnv *env, jobject pendengar) {
    native_sinkron(env, pendengar);
}
void Java_id_pla_equalizer_PendengarTunda_nativeTunda(
    JNIEnv *env, jobject pendengar) {
    native_tunda(env, pendengar);
}
void Java_id_pla_equalizer_PenerimaAksi_nativeAksiNotifikasi(
    JNIEnv *env, jobject penerima, jobject konteks, jobject intent) {
    native_aksi_notifikasi(env, penerima, konteks, intent);
}

/* Simbol mangling JNI PlaMedia (id.pla.media), sejajar
 * PlaEqualizer di atas dan memanggil fungsi native yang
 * sama. RegisterNatives tetap jalur utama; simbol ini
 * cadangan resolusi metode untuk APK PlaMedia. */
void Java_id_pla_media_MainActivity_nativeMulai(
    JNIEnv *env, jobject aktivitas) {
    native_mulai(env, aktivitas);
}
void Java_id_pla_media_MainActivity_nativeHasilIzinRekam(
    JNIEnv *env, jobject aktivitas, int kode_minta, jarray izin,
    jarray hasil) {
    native_hasil_izin_rekam(env, aktivitas, kode_minta, izin, hasil);
}
void Java_id_pla_media_MainActivity_nativeHasilAktivitas(
    JNIEnv *env, jobject aktivitas, int kode, int hasil_kode,
    jobject data) {
    native_hasil_aktivitas(env, aktivitas, kode, hasil_kode, data);
}
void Java_id_pla_media_MainActivity_nativeHancur(
    JNIEnv *env, jobject aktivitas) {
    native_aktivitas_hancur(env, aktivitas);
}
unsigned char Java_id_pla_media_MainActivity_nativeKembali(
    JNIEnv *env, jobject aktivitas) {
    return native_kembali(env, aktivitas);
}
void Java_id_pla_media_LayananEq_nativeEqLayananMulai(
    JNIEnv *env, jobject layanan) {
    native_eq_layanan_mulai(env, layanan);
}
void Java_id_pla_media_LayananEq_nativeEqLayananHancur(
    JNIEnv *env, jobject layanan) {
    native_eq_layanan_hancur(env, layanan);
}
unsigned char Java_id_pla_media_PendengarSentuh_nativeSentuh(
    JNIEnv *env, jobject pendengar, jobject tampilan, jobject peristiwa) {
    return native_sentuh(env, pendengar, tampilan, peristiwa);
}
void Java_id_pla_media_PendengarPermukaan_nativeDibuat(
    JNIEnv *env, jobject pendengar, jobject pemegang) {
    native_permukaan_dibuat(env, pendengar, pemegang);
}
void Java_id_pla_media_PendengarPermukaan_nativeBerubah(
    JNIEnv *env, jobject pendengar, jobject pemegang, int format,
    int lebar, int tinggi) {
    native_permukaan_berubah(env, pendengar, pemegang, format,
                             lebar, tinggi);
}
void Java_id_pla_media_PendengarPermukaan_nativeHancur(
    JNIEnv *env, jobject pendengar, jobject pemegang) {
    native_permukaan_hancur(env, pendengar, pemegang);
}
void Java_id_pla_media_PendengarKlik_nativeKlik(
    JNIEnv *env, jobject pendengar, jobject view) {
    native_klik(env, pendengar, view);
}
unsigned char Java_id_pla_media_PendengarIsi_nativeIsi(
    JNIEnv *env, jobject pendengar, jobject view, int aksi_id,
    jobject peristiwa) {
    return native_isi(env, pendengar, view, aksi_id, peristiwa);
}
void Java_id_pla_media_PendengarTeks_nativeTeks(
    JNIEnv *env, jobject pendengar, int slot, jobject editable) {
    native_teks(env, pendengar, slot, editable);
}
void Java_id_pla_media_PendengarFokus_nativeFokus(
    JNIEnv *env, jobject pendengar, jobject view,
    unsigned char punya_fokus) {
    native_fokus(env, pendengar, view, punya_fokus);
}
void Java_id_pla_media_PendengarSinkron_nativeSinkron(
    JNIEnv *env, jobject pendengar) {
    native_sinkron(env, pendengar);
}
void Java_id_pla_media_PendengarTunda_nativeTunda(
    JNIEnv *env, jobject pendengar) {
    native_tunda(env, pendengar);
}
void Java_id_pla_media_PenerimaAksi_nativeAksiNotifikasi(
    JNIEnv *env, jobject penerima, jobject konteks, jobject intent) {
    native_aksi_notifikasi(env, penerima, konteks, intent);
}

/* Simbol mangling JNI id.pla.ujitoko (PlaUjiToko/PLA Store
 * Nusantara); RegisterNatives jalur utama, ini cadangan. */
void Java_id_pla_ujitoko_MainActivity_nativeMulai(
    JNIEnv *env, jobject aktivitas) {
    native_mulai(env, aktivitas);
}
void Java_id_pla_ujitoko_MainActivity_nativeHasilIzinRekam(
    JNIEnv *env, jobject aktivitas, int kode_minta, jarray izin,
    jarray hasil) {
    native_hasil_izin_rekam(env, aktivitas, kode_minta, izin, hasil);
}
void Java_id_pla_ujitoko_MainActivity_nativeHasilAktivitas(
    JNIEnv *env, jobject aktivitas, int kode, int hasil_kode,
    jobject data) {
    native_hasil_aktivitas(env, aktivitas, kode, hasil_kode, data);
}
void Java_id_pla_ujitoko_MainActivity_nativeHancur(
    JNIEnv *env, jobject aktivitas) {
    native_aktivitas_hancur(env, aktivitas);
}
unsigned char Java_id_pla_ujitoko_MainActivity_nativeKembali(
    JNIEnv *env, jobject aktivitas) {
    return native_kembali(env, aktivitas);
}
void Java_id_pla_ujitoko_PenerimaAksi_nativeAksiNotifikasi(
    JNIEnv *env, jobject penerima, jobject konteks, jobject intent) {
    native_aksi_notifikasi(env, penerima, konteks, intent);
}
unsigned char Java_id_pla_ujitoko_PendengarSentuh_nativeSentuh(
    JNIEnv *env, jobject pendengar, jobject tampilan, jobject peristiwa) {
    return native_sentuh(env, pendengar, tampilan, peristiwa);
}
void Java_id_pla_ujitoko_PendengarPermukaan_nativeDibuat(
    JNIEnv *env, jobject pendengar, jobject pemegang) {
    native_permukaan_dibuat(env, pendengar, pemegang);
}
void Java_id_pla_ujitoko_PendengarPermukaan_nativeBerubah(
    JNIEnv *env, jobject pendengar, jobject pemegang, int format,
    int lebar, int tinggi) {
    native_permukaan_berubah(env, pendengar, pemegang, format,
                             lebar, tinggi);
}
void Java_id_pla_ujitoko_PendengarPermukaan_nativeHancur(
    JNIEnv *env, jobject pendengar, jobject pemegang) {
    native_permukaan_hancur(env, pendengar, pemegang);
}
void Java_id_pla_ujitoko_PendengarKlik_nativeKlik(
    JNIEnv *env, jobject pendengar, jobject view) {
    native_klik(env, pendengar, view);
}
unsigned char Java_id_pla_ujitoko_PendengarIsi_nativeIsi(
    JNIEnv *env, jobject pendengar, jobject view, int aksi_id,
    jobject peristiwa) {
    return native_isi(env, pendengar, view, aksi_id, peristiwa);
}
void Java_id_pla_ujitoko_PendengarTeks_nativeTeks(
    JNIEnv *env, jobject pendengar, int slot, jobject editable) {
    native_teks(env, pendengar, slot, editable);
}
void Java_id_pla_ujitoko_PendengarFokus_nativeFokus(
    JNIEnv *env, jobject pendengar, jobject view,
    unsigned char punya_fokus) {
    native_fokus(env, pendengar, view, punya_fokus);
}
void Java_id_pla_ujitoko_PendengarSinkron_nativeSinkron(
    JNIEnv *env, jobject pendengar) {
    native_sinkron(env, pendengar);
}
void Java_id_pla_ujitoko_PendengarTunda_nativeTunda(
    JNIEnv *env, jobject pendengar) {
    native_tunda(env, pendengar);
}

/* Simbol mangling JNI id.pla.browser (PlaBrowser Nusantara); RegisterNatives jalur utama, ini cadangan. */
void Java_id_pla_browser_MainActivity_nativeMulai(
    JNIEnv *env, jobject aktivitas) {
    native_mulai(env, aktivitas);
}
void Java_id_pla_browser_MainActivity_nativeHasilIzinRekam(
    JNIEnv *env, jobject aktivitas, int kode_minta, jarray izin,
    jarray hasil) {
    native_hasil_izin_rekam(env, aktivitas, kode_minta, izin, hasil);
}
void Java_id_pla_browser_MainActivity_nativeHasilAktivitas(
    JNIEnv *env, jobject aktivitas, int kode, int hasil_kode,
    jobject data) {
    native_hasil_aktivitas(env, aktivitas, kode, hasil_kode, data);
}
void Java_id_pla_browser_MainActivity_nativeHancur(
    JNIEnv *env, jobject aktivitas) {
    native_aktivitas_hancur(env, aktivitas);
}
unsigned char Java_id_pla_browser_MainActivity_nativeKembali(
    JNIEnv *env, jobject aktivitas) {
    return native_kembali(env, aktivitas);
}
void Java_id_pla_browser_PenerimaAksi_nativeAksiNotifikasi(
    JNIEnv *env, jobject penerima, jobject konteks, jobject intent) {
    native_aksi_notifikasi(env, penerima, konteks, intent);
}
unsigned char Java_id_pla_browser_PendengarSentuh_nativeSentuh(
    JNIEnv *env, jobject pendengar, jobject tampilan, jobject peristiwa) {
    return native_sentuh(env, pendengar, tampilan, peristiwa);
}
void Java_id_pla_browser_PendengarPermukaan_nativeDibuat(
    JNIEnv *env, jobject pendengar, jobject pemegang) {
    native_permukaan_dibuat(env, pendengar, pemegang);
}
void Java_id_pla_browser_PendengarPermukaan_nativeBerubah(
    JNIEnv *env, jobject pendengar, jobject pemegang, int format,
    int lebar, int tinggi) {
    native_permukaan_berubah(env, pendengar, pemegang, format,
                             lebar, tinggi);
}
void Java_id_pla_browser_PendengarPermukaan_nativeHancur(
    JNIEnv *env, jobject pendengar, jobject pemegang) {
    native_permukaan_hancur(env, pendengar, pemegang);
}
void Java_id_pla_browser_PendengarKlik_nativeKlik(
    JNIEnv *env, jobject pendengar, jobject view) {
    native_klik(env, pendengar, view);
}
unsigned char Java_id_pla_browser_PendengarIsi_nativeIsi(
    JNIEnv *env, jobject pendengar, jobject view, int aksi_id,
    jobject peristiwa) {
    return native_isi(env, pendengar, view, aksi_id, peristiwa);
}
void Java_id_pla_browser_PendengarTeks_nativeTeks(
    JNIEnv *env, jobject pendengar, int slot, jobject editable) {
    native_teks(env, pendengar, slot, editable);
}
void Java_id_pla_browser_PendengarFokus_nativeFokus(
    JNIEnv *env, jobject pendengar, jobject view,
    unsigned char punya_fokus) {
    native_fokus(env, pendengar, view, punya_fokus);
}
void Java_id_pla_browser_PendengarSinkron_nativeSinkron(
    JNIEnv *env, jobject pendengar) {
    native_sinkron(env, pendengar);
}
void Java_id_pla_browser_PendengarTunda_nativeTunda(
    JNIEnv *env, jobject pendengar) {
    native_tunda(env, pendengar);
}


/* Simbol mangling JNI id.pla.store (PlaUjiToko/PLA Store
 * Nusantara); RegisterNatives jalur utama, ini cadangan. */
void Java_id_pla_store_MainActivity_nativeMulai(
    JNIEnv *env, jobject aktivitas) {
    native_mulai(env, aktivitas);
}
void Java_id_pla_store_MainActivity_nativeHasilIzinRekam(
    JNIEnv *env, jobject aktivitas, int kode_minta, jarray izin,
    jarray hasil) {
    native_hasil_izin_rekam(env, aktivitas, kode_minta, izin, hasil);
}
void Java_id_pla_store_MainActivity_nativeHasilAktivitas(
    JNIEnv *env, jobject aktivitas, int kode, int hasil_kode,
    jobject data) {
    native_hasil_aktivitas(env, aktivitas, kode, hasil_kode, data);
}
void Java_id_pla_store_MainActivity_nativeHancur(
    JNIEnv *env, jobject aktivitas) {
    native_aktivitas_hancur(env, aktivitas);
}
unsigned char Java_id_pla_store_MainActivity_nativeKembali(
    JNIEnv *env, jobject aktivitas) {
    return native_kembali(env, aktivitas);
}
void Java_id_pla_store_PenerimaAksi_nativeAksiNotifikasi(
    JNIEnv *env, jobject penerima, jobject konteks, jobject intent) {
    native_aksi_notifikasi(env, penerima, konteks, intent);
}
unsigned char Java_id_pla_store_PendengarSentuh_nativeSentuh(
    JNIEnv *env, jobject pendengar, jobject tampilan, jobject peristiwa) {
    return native_sentuh(env, pendengar, tampilan, peristiwa);
}
void Java_id_pla_store_PendengarPermukaan_nativeDibuat(
    JNIEnv *env, jobject pendengar, jobject pemegang) {
    native_permukaan_dibuat(env, pendengar, pemegang);
}
void Java_id_pla_store_PendengarPermukaan_nativeBerubah(
    JNIEnv *env, jobject pendengar, jobject pemegang, int format,
    int lebar, int tinggi) {
    native_permukaan_berubah(env, pendengar, pemegang, format,
                             lebar, tinggi);
}
void Java_id_pla_store_PendengarPermukaan_nativeHancur(
    JNIEnv *env, jobject pendengar, jobject pemegang) {
    native_permukaan_hancur(env, pendengar, pemegang);
}
void Java_id_pla_store_PendengarKlik_nativeKlik(
    JNIEnv *env, jobject pendengar, jobject view) {
    native_klik(env, pendengar, view);
}
unsigned char Java_id_pla_store_PendengarIsi_nativeIsi(
    JNIEnv *env, jobject pendengar, jobject view, int aksi_id,
    jobject peristiwa) {
    return native_isi(env, pendengar, view, aksi_id, peristiwa);
}
void Java_id_pla_store_PendengarTeks_nativeTeks(
    JNIEnv *env, jobject pendengar, int slot, jobject editable) {
    native_teks(env, pendengar, slot, editable);
}
void Java_id_pla_store_PendengarFokus_nativeFokus(
    JNIEnv *env, jobject pendengar, jobject view,
    unsigned char punya_fokus) {
    native_fokus(env, pendengar, view, punya_fokus);
}
void Java_id_pla_store_PendengarSinkron_nativeSinkron(
    JNIEnv *env, jobject pendengar) {
    native_sinkron(env, pendengar);
}
void Java_id_pla_store_PendengarTunda_nativeTunda(
    JNIEnv *env, jobject pendengar) {
    native_tunda(env, pendengar);
}


void Java_id_pla_equalizer_PendengarKamera_nativeKameraPeristiwa(
    JNIEnv *env, jobject pendengar, int kode, jobject perangkat,
    int galat) {
    hp_native_kamera_peristiwa(env, pendengar, kode, perangkat,
                               galat);
}
void Java_id_pla_equalizer_PendengarSesiKamera_nativeSesiKamera(
    JNIEnv *env, jobject pendengar, int kode, jobject sesi) {
    hp_native_sesi_kamera(env, pendengar, kode, sesi);
}
void Java_id_pla_equalizer_PendengarGambarKamera_nativeGambarKamera(
    JNIEnv *env, jobject pendengar, jobject pembaca) {
    hp_native_gambar_kamera(env, pendengar, pembaca);
}
void Java_id_pla_equalizer_PendengarTangkapKamera_nativeTangkapGagal(
    JNIEnv *env, jobject pendengar) {
    hp_native_tangkap_gagal(env, pendengar);
}
void Java_id_pla_equalizer_PendengarPratinjauKamera_nativePratinjauSiap(
    JNIEnv *env, jobject pendengar, jobject tekstur, int lebar,
    int tinggi) {
    hp_native_pratinjau_siap(env, pendengar, tekstur, lebar,
                             tinggi);
}
void Java_id_pla_equalizer_PendengarPratinjauKamera_nativePratinjauUkuran(
    JNIEnv *env, jobject pendengar, jobject tekstur, int lebar,
    int tinggi) {
    hp_native_pratinjau_ukuran(env, pendengar, tekstur, lebar,
                               tinggi);
}
unsigned char Java_id_pla_equalizer_PendengarPratinjauKamera_nativePratinjauHancur(
    JNIEnv *env, jobject pendengar, jobject tekstur) {
    return hp_native_pratinjau_hancur(env, pendengar, tekstur);
}

void Java_id_pla_media_PendengarKamera_nativeKameraPeristiwa(
    JNIEnv *env, jobject pendengar, int kode, jobject perangkat,
    int galat) {
    hp_native_kamera_peristiwa(env, pendengar, kode, perangkat,
                               galat);
}
void Java_id_pla_media_PendengarSesiKamera_nativeSesiKamera(
    JNIEnv *env, jobject pendengar, int kode, jobject sesi) {
    hp_native_sesi_kamera(env, pendengar, kode, sesi);
}
void Java_id_pla_media_PendengarGambarKamera_nativeGambarKamera(
    JNIEnv *env, jobject pendengar, jobject pembaca) {
    hp_native_gambar_kamera(env, pendengar, pembaca);
}
void Java_id_pla_media_PendengarTangkapKamera_nativeTangkapGagal(
    JNIEnv *env, jobject pendengar) {
    hp_native_tangkap_gagal(env, pendengar);
}
void Java_id_pla_media_PendengarPratinjauKamera_nativePratinjauSiap(
    JNIEnv *env, jobject pendengar, jobject tekstur, int lebar,
    int tinggi) {
    hp_native_pratinjau_siap(env, pendengar, tekstur, lebar,
                             tinggi);
}
void Java_id_pla_media_PendengarPratinjauKamera_nativePratinjauUkuran(
    JNIEnv *env, jobject pendengar, jobject tekstur, int lebar,
    int tinggi) {
    hp_native_pratinjau_ukuran(env, pendengar, tekstur, lebar,
                               tinggi);
}
unsigned char Java_id_pla_media_PendengarPratinjauKamera_nativePratinjauHancur(
    JNIEnv *env, jobject pendengar, jobject tekstur) {
    return hp_native_pratinjau_hancur(env, pendengar, tekstur);
}

/* ---------- titik masuk ---------- */
void ANativeActivity_onCreate(ANativeActivity *aktivitas,
                              void *keadaan_tersimpan,
                              nus_size_t ukuran_keadaan) {
    (void)keadaan_tersimpan; (void)ukuran_keadaan;
    app_inisialisasi();
    app.aktivitas = aktivitas;
    app.java_vm = aktivitas->vm;
    aktivitas->callbacks = &callbacks;
    aktivitas->instance = &app;
    muat_program(aktivitas->assetManager);
    if (pthread_create(&app.utas, NULL, utas_peristiwa, NULL) == 0) {
        app.utas_jalan = 1;
    } else {
        LOGE("gagal membuat utas peristiwa");
    }
}
