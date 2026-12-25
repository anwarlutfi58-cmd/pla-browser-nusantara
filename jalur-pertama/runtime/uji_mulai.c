/* Uji host jalur mulai PlaEqualizer dengan JNIEnv tiruan.
 *
 * Menjalankan JNI_OnLoad -> nativeMulai -> surfaceCreated/Changed ->
 * sentuh -> nativeHancur di Linux dengan ASAN/UBSAN, memakai tabel
 * JNI tiruan yang mencatat panggilan dan mengembalikan objek dummy.
 * Tujuannya menangkap dereferensi NULL, indeks tabel JNI salah, dan
 * argumen varargs yang tidak masuk akal di jalur mulai — kelas bug
 * yang membuat aplikasi crash begitu dibuka di HP fisik.
 * Ini BUKAN pengganti uji HP fisik.
 */
#include <stdarg.h>
#include <stddef.h>

void *malloc(size_t);
void free(void *);
void *memset(void *, int, size_t);
void *memcpy(void *, const void *, size_t);
size_t strlen(const char *);
int strcmp(const char *, const char *);
char *strcpy(char *, const char *);
char *strcat(char *, const char *);
int printf(const char *, ...);
int usleep(unsigned int);
void *fopen(const char *, const char *);
size_t fread(void *, size_t, size_t, void *);
int fseek(void *, long, int);
long ftell(void *);
int fclose(void *);
int vfprintf(void *, const char *, va_list);
extern void *stderr;

/* ---- objek/metode tiruan ---- */
typedef struct {
    char nama[160];      /* nama kelas / isi teks */
    int id;
    int visibility;      /* 0 VISIBLE, 8 GONE */
    int progress;
    int maks;
    int input_type;
    int ime_options;
    char petunjuk[160];
    int x, y, lebar, tinggi;
    int jumlah_anak;     /* addView */
    char teks[160];
    char keterangan[256];
    char elemen[4][160]; /* isi array String tiruan */
    int jumlah_elemen;
    int penting_akses;   /* setImportantForAccessibility */
    int label_untuk;     /* setLabelFor (TextView -> EditText) */
    int fokus_pembaca;   /* setScreenReaderFocusable */
    int pendengar_teks;  /* addTextChangedListener */
    int pendengar_fokus; /* setOnFocusChangeListener */
} ObjekTiruan;

typedef struct {
    char kelas[160];
    char nama[96];
    char tanda[160];
} MetodeTiruan;

static ObjekTiruan *objek_baru(const char *nama) {
    ObjekTiruan *o = (ObjekTiruan *)malloc(sizeof(ObjekTiruan));
    memset(o, 0, sizeof(*o));
    if (nama) {
        size_t i;
        for (i = 0; nama[i] && i < sizeof(o->nama) - 1; i++)
            o->nama[i] = nama[i];
    }
    return o;
}

static int jumlah_panggilan;
static int jumlah_register_natives;
static char pengumuman_terakhir[256];
static ObjekTiruan *tombol_tiruan[64];
static int jumlah_tombol_dibuat;
static ObjekTiruan *kolom_tiruan[64];
static int jumlah_kolom_dibuat;
static ObjekTiruan *keterangan_tiruan[64];
static int jumlah_keterangan_dibuat;
static ObjekTiruan *akar_tiruan;
static ObjekTiruan *permukaan_tiruan;
static char urutan_anak[256][64];
static int jumlah_urutan_anak;
static int jumlah_post_sinkron;
/* Simulasi jalur tangkap DSP Murni + eksepsi JNI. */
static int eksepsi_tiruan;
static const char *gagal_kelas;   /* kelas metode/konstruktor yang gagal */
static const char *gagal_nama;    /* nama metode yang melempar */
static int volume_tiruan = 7;      /* STREAM_MUSIC, maks 15 */
static int volume_akses_tiruan = 5; /* STREAM_ACCESSIBILITY, maks 10 */
static int musik_bisu_tiruan;
static int tolak_redam_tiruan;
static char label_aksi_notif[64];
static char label_aksi_semua[256]; /* semua label aksi notif terakhir */
static int jumlah_add_action;
static int aliran_tombol_volume = -1;
static int volume_penyedia_tiruan = -1;
static int jumlah_sesi_remote;
static int puncak_tulis_terakhir; /* puncak PCM16 x1000 */
static int jumlah_panel_volume;   /* FLAG_SHOW_UI panel DSP */
static int panel_aliran_terakhir = -1;
static int uid_kecuali_terakhir = -1;
static int usage_keluaran_terakhir = -1;
static int encoding_mask;
static char extra_aksi_tiruan[32];
static char intent_aksi_tiruan[96];
static int sesi_panel_tiruan;
static char paket_panel_tiruan[128];
static int rekam_berhenti = 1;
static int putar_berjalan;
static int jumlah_start_foreground;
static int jumlah_stop_self;
static int jumlah_baca_audio;
static int laju_format_terakhir;
static int jumlah_format_48000;
static int jumlah_format_44100;
static int simulasi_min_gagal_48000;
static int simulasi_state_gagal_48000;
static int simulasi_start_gagal_48000;
static int jumlah_get_play_state;
static int jumlah_get_playback_state_salah;
static unsigned char mock_buffer[8192];
static char urutan_dsp[64][64];
static int jumlah_urutan_dsp;
static void catat_urutan(const char *nama){ if(jumlah_urutan_dsp<64) strcpy(urutan_dsp[jumlah_urutan_dsp++],nama); }
static int jumlah_tulis_audio;
static int aksi_sentuh;
static float sentuh_x, sentuh_y;
/* Simulasi alur izin berurutan v9. */
static int izin_rekam_diberikan;   /* awal: belum diberikan */
static int izin_notif_diberikan;
static char pengumuman_log[256][256];
static int jumlah_pengumuman;
static char permintaan_izin_log[32][200];
static int jumlah_permintaan_izin;
static int jumlah_dialog_layar;    /* startActivityForResult */
static int kode_dialog_terakhir;
static int jumlah_tunda;           /* Handler.postDelayed */
static long long tunda_ms_terakhir;
/* Simulasi layanan latar Seketika v12 + label akar TalkBack. */
static int jumlah_start_foreground_service;
static int tipe_foreground_terakhir;
static int id_foreground_terakhir;
static int jumlah_stop_foreground;
static int jumlah_notify;
static char judul_notifikasi[160];
static char teks_notifikasi[160];
static int pending_flags_terakhir;
static int intent_flags_terakhir;
static int jumlah_pending_intent;
static int jumlah_efek_rantai;
static int jumlah_virtualizer;
static int jumlah_loudness;
static int jumlah_gema_dibuat;
static int jumlah_visualizer_metode_salah; /* AudioEffect pd Visualizer */
static int gema_sesi_terakhir = -1;
static int gema_prioritas_terakhir = -1;
static int gema_decay_terakhir = -1;
static int gema_room_terakhir = 9999;
static int gema_reverb_terakhir = 9999;
static int gema_reflections_terakhir = 9999;
static int bassboost_strength_terakhir = -1;
static int jumlah_bassboost_dibuat;
static double input_gain_terakhir = 999.0;
static double input_gain_kanal[2] = {999.0, 999.0};
static double eq_gain_terakhir[128];
static int jumlah_eq_gain;
static int jumlah_set_band_per_kanal;
static int jumlah_set_band_semua_kanal;
static int jumlah_metode_band_salah;
static int mbc_kanal_terakhir;
static char simpanan_tiruan[65536];
static char simpanan_kunci_terakhir[128];
static int jumlah_baca_simpanan;
static int mbc_aktif_terakhir[2][5];
static double mbc_rasio_terakhir[2][5];
static double mbc_post_terakhir[2][5];
static double mbc_potong_terakhir[2][5];
static double limiter_ambang_terakhir = 999.0;
static double limiter_rasio_terakhir = 0.0;

/* ---- tabel JNI tiruan ---- */
static void *tabel_jni_tiruan[256];
static void *tabel_vm_tiruan[16];
static void *env_tiruan = tabel_jni_tiruan;
static void *vm_tiruan = tabel_vm_tiruan;

static void *mock_find_class(void *env, const char *nama) {
    (void)env; jumlah_panggilan++;
    return objek_baru(nama);
}
static void *mock_exception_occurred(void *env) {
    (void)env;
    return eksepsi_tiruan ? (void *)objek_baru("eksepsi") : NULL;
}
static void mock_exception_clear(void *env) {
    (void)env; eksepsi_tiruan = 0;
}
static void mock_void1(void *env, void *a) { (void)env; (void)a; }
static void *mock_get_object_class(void *env, void *o) {
    (void)env; (void)o; return objek_baru("java/lang/SecurityException");
}
static void *mock_global_ref(void *env, void *o) {
    (void)env; return o;
}
static int mengandung_nama(const char *teks, const char *cari) {
    int i, j;
    for (i = 0; teks[i]; i++) {
        for (j = 0; cari[j] && teks[i + j] == cari[j]; j++) ;
        if (!cari[j]) return 1;
    }
    return 0;
}
static int harus_gagal(const char *kelas, const char *nama) {
    if (!gagal_nama || !nama || strcmp(gagal_nama, nama) != 0) return 0;
    if (gagal_kelas && (!kelas || !mengandung_nama(kelas, gagal_kelas)))
        return 0;
    eksepsi_tiruan = 1;
    return 1;
}
static void *mock_new_object(void *env, void *kelas, void *metode, ...) {
    const char *nama = kelas ? ((ObjekTiruan *)kelas)->nama : "objek";
    ObjekTiruan *o;
    va_list ap;
    (void)env; jumlah_panggilan++;
    if (harus_gagal(nama, "<init>")) return NULL;
    o = objek_baru(nama);
    o->visibility = 0;
    o->penting_akses = -1;
    if (strcmp(nama, "android/widget/Button") == 0 &&
        jumlah_tombol_dibuat < 64)
        tombol_tiruan[jumlah_tombol_dibuat++] = o;
    if (strcmp(nama, "android/widget/EditText") == 0 &&
        jumlah_kolom_dibuat < 64)
        kolom_tiruan[jumlah_kolom_dibuat++] = o;
    if (strcmp(nama, "android/widget/TextView") == 0 &&
        jumlah_keterangan_dibuat < 64)
        keterangan_tiruan[jumlah_keterangan_dibuat++] = o;
    if (mengandung_nama(nama, "BassBoost")) jumlah_bassboost_dibuat++;
    if (mengandung_nama(nama, "Virtualizer")) jumlah_virtualizer++;
    if (mengandung_nama(nama, "LoudnessEnhancer")) jumlah_loudness++;
    if (mengandung_nama(nama, "PresetReverb")) {
        jumlah_gema_dibuat++;
        if (metode) {
            va_start(ap, metode);
            gema_prioritas_terakhir = va_arg(ap, int);
            gema_sesi_terakhir = va_arg(ap, int);
            va_end(ap);
        }
    }
    if (mengandung_nama(nama, "BassBoost") ||
        mengandung_nama(nama, "LoudnessEnhancer") ||
        mengandung_nama(nama, "Virtualizer") ||
        mengandung_nama(nama, "MbcBand") ||
        mengandung_nama(nama, "Limiter") ||
        mengandung_nama(nama, "Visualizer"))
        jumlah_efek_rantai++;
    if (strcmp(nama, "android/widget/FrameLayout") == 0)
        akar_tiruan = o;
    if (mengandung_nama(nama, "SurfaceView"))
        permukaan_tiruan = o;
    if (metode && mengandung_nama(nama, "DynamicsProcessing$EqBand")) {
        va_start(ap, metode);
        (void)va_arg(ap, int);
        (void)va_arg(ap, double);
        if (jumlah_eq_gain < 128)
            eq_gain_terakhir[jumlah_eq_gain++] = va_arg(ap, double);
        else
            (void)va_arg(ap, double);
        va_end(ap);
    }
    if (metode && mengandung_nama(nama, "DynamicsProcessing$MbcBand")) {
        int aktif, jalur = -1;
        double potong, nilai[10];
        int k;
        va_start(ap, metode);
        aktif = va_arg(ap, int);
        potong = va_arg(ap, double);
        nilai[0] = potong;
        for (k = 1; k < 10; k++) nilai[k] = va_arg(ap, double);
        va_end(ap);
        {
            static int urutan_mbc;
            jalur = urutan_mbc % 5;
            mbc_kanal_terakhir = (urutan_mbc / 5) % 2;
            urutan_mbc++;
        }
        mbc_potong_terakhir[mbc_kanal_terakhir][jalur] = potong;
        mbc_aktif_terakhir[mbc_kanal_terakhir][jalur] = aktif;
        mbc_rasio_terakhir[mbc_kanal_terakhir][jalur] = nilai[3];
        mbc_post_terakhir[mbc_kanal_terakhir][jalur] = nilai[9];
    }
    if (metode && mengandung_nama(nama, "DynamicsProcessing$Limiter")) {
        va_start(ap, metode);
        (void)va_arg(ap, int);
        (void)va_arg(ap, int);
        (void)va_arg(ap, int);
        (void)va_arg(ap, double);
        (void)va_arg(ap, double);
        limiter_rasio_terakhir = va_arg(ap, double);
        limiter_ambang_terakhir = va_arg(ap, double);
        (void)va_arg(ap, double);
        va_end(ap);
    }
    if (metode && mengandung_nama(nama, "LayoutParams")) {
        va_start(ap, metode);
        o->lebar = va_arg(ap, int);
        o->tinggi = va_arg(ap, int);
        va_end(ap);
    }
    return o;
}
static void *mock_get_method(void *env, void *kelas, const char *nama,
                             const char *tanda) {
    MetodeTiruan *m = (MetodeTiruan *)malloc(sizeof(MetodeTiruan));
    (void)env; jumlah_panggilan++;
    /* Nama resmi DynamicsProcessing adalah
     * setPreEqBandByChannelIndex; "setPreEqBand" tidak ada
     * (akar v40: metode null -> semua kanal berubah). */
    if (strcmp(nama, "setPreEqBand") == 0) {
        jumlah_metode_band_salah++;
        eksepsi_tiruan = 1;
        free(m);
        return NULL;
    }
    memset(m, 0, sizeof(*m));
    if (kelas) strcpy(m->kelas, ((ObjekTiruan *)kelas)->nama);
    strcpy(m->nama, nama);
    strcpy(m->tanda, tanda);
    return m;
}
static void *mock_call_object(void *env, void *objek, void *metode, ...) {
    MetodeTiruan *m = (MetodeTiruan *)metode;
    (void)env; (void)objek; jumlah_panggilan++;
    if (!m) return NULL;
    if (harus_gagal(m->kelas, m->nama)) return NULL;
    if (strcmp(m->nama, "getString") == 0) {
        jumlah_baca_simpanan++;
        va_list ap; ObjekTiruan *kunci, *hasil;
        va_start(ap, metode);
        kunci = va_arg(ap, ObjekTiruan *);
        (void)va_arg(ap, ObjekTiruan *);
        va_end(ap);
        if (kunci) strcpy(simpanan_kunci_terakhir, kunci->nama);
        hasil = (ObjekTiruan *)calloc(1, sizeof(ObjekTiruan));
        strcpy(hasil->nama, "java/lang/String");
        /* teks simpanan bisa panjang: simpan di keterangan */
        snprintf(hasil->keterangan, sizeof(hasil->keterangan),
                 "%s", simpanan_tiruan);
        return hasil;
    }
    if (strcmp(m->nama, "putString") == 0) {
        va_list ap; ObjekTiruan *kunci, *isi;
        va_start(ap, metode);
        kunci = va_arg(ap, ObjekTiruan *);
        isi = va_arg(ap, ObjekTiruan *);
        va_end(ap);
        if (kunci) strcpy(simpanan_kunci_terakhir, kunci->nama);
        if (isi) snprintf(simpanan_tiruan,
                          sizeof(simpanan_tiruan), "%s",
                          isi->nama);
        return objek;
    }
    if (strcmp(m->nama, "startForegroundService") == 0) {
        jumlah_start_foreground_service++;
        catat_urutan("startForegroundService");
    }
    if (strcmp(m->nama, "getMediaProjection") == 0)
        catat_urutan("getMediaProjection");
    if (strcmp(m->nama, "addMatchingUsage") == 0)
        catat_urutan("addMatchingUsage");
    if (strcmp(m->nama, "excludeUid") == 0) {
        va_list ap;
        va_start(ap, metode);
        uid_kecuali_terakhir = va_arg(ap, int);
        va_end(ap);
        catat_urutan("excludeUid");
    }
    if (strcmp(m->nama, "setUsage") == 0) {
        va_list ap;
        va_start(ap, metode);
        usage_keluaran_terakhir = va_arg(ap, int);
        va_end(ap);
    }
    if (strcmp(m->nama, "setEncoding") == 0) {
        va_list ap; int enc;
        va_start(ap, metode);
        enc = va_arg(ap, int);
        va_end(ap);
        if (enc >= 0 && enc < 8) encoding_mask |= 1 << enc;
    }
    if (strcmp(m->nama, "build") == 0 &&
        mengandung_nama(m->kelas, "AudioRecord$Builder"))
        catat_urutan("AudioRecord.build");
    if (strcmp(m->nama, "setSampleRate") == 0) {
        va_list ap;
        va_start(ap, metode);
        laju_format_terakhir = va_arg(ap, int);
        va_end(ap);
        if (laju_format_terakhir == 48000) jumlah_format_48000++;
        if (laju_format_terakhir == 44100) jumlah_format_44100++;
    }
    if (strcmp(m->nama, "getName") == 0)
        return objek_baru("java.lang.SecurityException");
    if (strcmp(m->nama, "getMessage") == 0)
        return objek_baru("layanan belum foreground (tiruan)");
    if (strcmp(m->nama, "getActivity") == 0 &&
        mengandung_nama(m->kelas, "PendingIntent")) {
        va_list ap;
        va_start(ap, metode);
        (void)va_arg(ap, ObjekTiruan *);
        (void)va_arg(ap, int);
        (void)va_arg(ap, ObjekTiruan *);
        pending_flags_terakhir = va_arg(ap, int);
        va_end(ap);
        jumlah_pending_intent++;
    }
    if (strcmp(m->nama, "getText") == 0) {
        ObjekTiruan *o = (ObjekTiruan *)objek;
        return objek_baru(o ? o->teks : "");
    }
    if (strcmp(m->nama, "toString") == 0) {
        ObjekTiruan *o = (ObjekTiruan *)objek;
        return objek_baru(o ? o->nama : "");
    }
    if (strcmp(m->nama, "addFlags") == 0) {
        va_list ap;
        va_start(ap, metode);
        intent_flags_terakhir = va_arg(ap, int);
        va_end(ap);
    }
    if (strcmp(m->nama, "putExtra") == 0) {
        va_list ap; ObjekTiruan *kunci, *nilai;
        va_start(ap, metode);
        kunci = va_arg(ap, ObjekTiruan *);
        nilai = va_arg(ap, ObjekTiruan *);
        va_end(ap);
        if (kunci && nilai && strcmp(kunci->nama, "aksi") == 0)
            strcpy(extra_aksi_tiruan, nilai->nama);
        return objek;
    }
    if (strcmp(m->nama, "getIntent") == 0)
        return objek_baru("IntentPanel");
    if (strcmp(m->nama, "getAction") == 0 &&
        mengandung_nama(m->kelas, "Intent"))
        return objek_baru(intent_aksi_tiruan);
    if (strcmp(m->nama, "getStringExtra") == 0) {
        va_list ap; ObjekTiruan *kunci;
        va_start(ap, metode);
        kunci = va_arg(ap, ObjekTiruan *);
        va_end(ap);
        if (kunci && mengandung_nama(kunci->nama, "PACKAGE_NAME"))
            return objek_baru(paket_panel_tiruan);
        return objek_baru(extra_aksi_tiruan);
    }
    if (strcmp(m->nama, "addAction") == 0) {
        va_list ap; ObjekTiruan *label;
        va_start(ap, metode);
        (void)va_arg(ap, int);
        label = va_arg(ap, ObjekTiruan *);
        (void)va_arg(ap, ObjekTiruan *);
        va_end(ap);
        if (label) {
            if (label_aksi_semua[0] == '\0')
                strcpy(label_aksi_notif, label->nama);
            strcat(label_aksi_semua, "|");
            strcat(label_aksi_semua, label->nama);
        }
        jumlah_add_action++;
        return objek;
    }
    if (strcmp(m->nama, "setContentTitle") == 0 ||
        strcmp(m->nama, "setContentText") == 0) {
        va_list ap;
        ObjekTiruan *arg;
        va_start(ap, metode);
        arg = va_arg(ap, ObjekTiruan *);
        va_end(ap);
        if (arg && strcmp(m->nama, "setContentTitle") == 0) {
            strcpy(judul_notifikasi, arg->nama);
            label_aksi_semua[0] = '\0';
            label_aksi_notif[0] = '\0';
        }
        if (arg && strcmp(m->nama, "setContentText") == 0)
            strcpy(teks_notifikasi, arg->nama);
    }
    return objek_baru(m->nama);
}
static int mock_call_int(void *env, void *objek, void *metode, ...) {
    MetodeTiruan *m = (MetodeTiruan *)metode;
    ObjekTiruan *o = (ObjekTiruan *)objek;
    (void)env; jumlah_panggilan++;
    if (!m) return 0;
    if (o && mengandung_nama(o->nama, "Visualizer") &&
        mengandung_nama(m->kelas, "AudioEffect"))
        jumlah_visualizer_metode_salah++;
    if (strcmp(m->nama, "checkSelfPermission") == 0) {
        va_list ap; ObjekTiruan *izin;
        va_start(ap, metode);
        izin = va_arg(ap, ObjekTiruan *);
        va_end(ap);
        if (izin && mengandung_nama(izin->nama, "RECORD_AUDIO"))
            return izin_rekam_diberikan ? 0 : -1;
        if (izin && mengandung_nama(izin->nama, "POST_NOTIFICATIONS"))
            return izin_notif_diberikan ? 0 : -1;
        return -1;
    }
    if (strcmp(m->nama, "getIntExtra") == 0) {
        va_list ap; ObjekTiruan *kunci;
        va_start(ap, metode);
        kunci = va_arg(ap, ObjekTiruan *);
        va_end(ap);
        if (kunci && mengandung_nama(kunci->nama, "AUDIO_SESSION"))
            return sesi_panel_tiruan;
        return 0;
    }
    if (strcmp(m->nama, "getActionMasked") == 0) return aksi_sentuh;
    if (strcmp(m->nama, "getChannelCount") == 0) return 2;
    if (strcmp(m->nama, "getId") == 0) return o ? o->id : -1;
    if (strcmp(m->nama, "getDecayTime") == 0)
        return gema_decay_terakhir;
    if (strcmp(m->nama, "getLeft") == 0) return o ? o->x : 0;
    if (strcmp(m->nama, "getTop") == 0) return o ? o->y : 0;
    if (harus_gagal(m->kelas, m->nama)) return -1;
    if (strcmp(m->nama, "getMinBufferSize") == 0) {
        va_list ap;
        int laju;
        va_start(ap, metode);
        laju = va_arg(ap, int);
        (void)va_arg(ap, int);
        (void)va_arg(ap, int);
        va_end(ap);
        if (simulasi_min_gagal_48000 && laju == 48000)
            return -2; /* ERROR_BAD_VALUE */
        return laju == 44100 ? 3528 : 3840;
    }
    if (strcmp(m->nama, "getState") == 0) {
        if (simulasi_state_gagal_48000 &&
            laju_format_terakhir == 48000 &&
            mengandung_nama(m->kelas, "AudioRecord"))
            return 0; /* STATE_UNINITIALIZED */
        return 1;
    }
    if (strcmp(m->nama, "getPlayState") == 0) {
        jumlah_get_play_state++;
        return putar_berjalan ? 3 : 1;
    }
    if (strcmp(m->nama, "getPlaybackState") == 0) {
        jumlah_get_playback_state_salah++;
        return 3;
    }
    if (strcmp(m->nama, "getRecordingState") == 0)
        return rekam_berhenti ? 1 : 3;
    if (strcmp(m->nama, "getStreamVolume") == 0) {
        va_list ap; int aliran;
        va_start(ap, metode); aliran = va_arg(ap, int); va_end(ap);
        return aliran == 10 ? volume_akses_tiruan : volume_tiruan;
    }
    if (strcmp(m->nama, "getStreamMaxVolume") == 0) {
        va_list ap; int aliran;
        va_start(ap, metode); aliran = va_arg(ap, int); va_end(ap);
        return aliran == 10 ? 10 : 15;
    }
    if (strcmp(m->nama, "read") == 0) {
        short *pcm = (short *)mock_buffer;
        int i;
        jumlah_baca_audio++;
        for (i = 0; i < 2048; i++) pcm[i] = (i % 32 < 16) ? 12000 : -12000;
        return rekam_berhenti ? -1 : 4096;
    }
    if (strcmp(m->nama, "myUid") == 0) return 12345;
    if (strcmp(m->nama, "write") == 0) {
        /* Keluaran v33 PCM16 aksesibilitas (jalur v30). */
        short *pcm = (short *)mock_buffer;
        int i; float puncak = 0.0f;
        va_list ap; int byte;
        va_start(ap, metode);
        (void)va_arg(ap, ObjekTiruan *);
        byte = va_arg(ap, int);
        va_end(ap);
        jumlah_tulis_audio++;
        for (i = 0; i < byte / 2 && i < 2048; i++) {
            float v = (pcm[i] < 0 ? -pcm[i] : pcm[i]) / 32768.0f;
            if (v > puncak) puncak = v;
        }
        puncak_tulis_terakhir = (int)(puncak * 1000.0f);
        return byte;
    }
    return 0;
}
static float mock_call_float(void *env, void *objek, void *metode, ...) {
    MetodeTiruan *m = (MetodeTiruan *)metode;
    (void)env; (void)objek; jumlah_panggilan++;
    if (m && strcmp(m->nama, "getStreamVolumeDb") == 0) {
        va_list ap; int aliran, indeks;
        va_start(ap, metode);
        aliran = va_arg(ap, int);
        indeks = va_arg(ap, int);
        (void)va_arg(ap, int);
        va_end(ap);
        /* Kurva tiruan musik umum: 15 indeks, maks 0 dB,
         * tiap langkah 3,2 dB. Aksesibilitas tidak disentuh
         * v32 sama sekali. */
        return aliran == 10 ? -42.0f + 3.0f * indeks
                            : -48.0f + 3.2f * indeks;
    }
    if (m && strcmp(m->nama, "getX") == 0) return sentuh_x;
    if (m && strcmp(m->nama, "getY") == 0) return sentuh_y;
    return 0.0f;
}
static void mock_call_void(void *env, void *objek, void *metode, ...) {
    MetodeTiruan *m = (MetodeTiruan *)metode;
    ObjekTiruan *o = (ObjekTiruan *)objek;
    va_list ap;
    (void)env; jumlah_panggilan++;
    if (!m || !o) return;
    if (mengandung_nama(o->nama, "Visualizer") &&
        mengandung_nama(m->kelas, "AudioEffect"))
        jumlah_visualizer_metode_salah++;
    if (harus_gagal(m->kelas, m->nama)) return;
    if (strcmp(m->nama, "startRecording") == 0 &&
        simulasi_start_gagal_48000 &&
        laju_format_terakhir == 48000) {
        simulasi_start_gagal_48000 = 0;
        eksepsi_tiruan = 1;
        catat_urutan("startRecording");
        return;
    }
    if (strcmp(m->nama, "requestPermissions") == 0) {
        va_list ap2; ObjekTiruan *daftar; int kode;
        va_start(ap2, metode);
        daftar = va_arg(ap2, ObjekTiruan *);
        kode = va_arg(ap2, int);
        va_end(ap2);
        if (jumlah_permintaan_izin < 32) {
            char *tujuan = permintaan_izin_log[jumlah_permintaan_izin++];
            int i;
            tujuan[0] = '\0';
            for (i = 0; daftar && i < daftar->jumlah_elemen; i++) {
                strcat(tujuan, daftar->elemen[i]);
                strcat(tujuan, " ");
            }
            {
                char kode_teks[32];
                int j = 0, k = kode;
                kode_teks[j++] = '#';
                if (k >= 1000) kode_teks[j++] = '0' + k / 1000;
                kode_teks[j++] = '0' + (k / 100) % 10;
                kode_teks[j++] = '0' + (k / 10) % 10;
                kode_teks[j++] = '0' + k % 10;
                kode_teks[j] = '\0';
                strcat(tujuan, kode_teks);
            }
        }
        return;
    }
    if (strcmp(m->nama, "startActivityForResult") == 0) {
        va_list ap2;
        va_start(ap2, metode);
        (void)va_arg(ap2, ObjekTiruan *);
        kode_dialog_terakhir = va_arg(ap2, int);
        va_end(ap2);
        jumlah_dialog_layar++;
        return;
    }
    if (strcmp(m->nama, "startForeground") == 0) {
        jumlah_start_foreground++;
        catat_urutan("startForeground");
    }
    if (strcmp(m->nama, "registerCallback") == 0)
        catat_urutan("registerCallback");
    if (strcmp(m->nama, "startRecording") == 0)
        catat_urutan("startRecording");
    if (strcmp(m->nama, "play") == 0 &&
        mengandung_nama(m->kelas, "AudioTrack"))
        catat_urutan("AudioTrack.play");
    if (strcmp(m->nama, "stopSelf") == 0) jumlah_stop_self++;
    if (strcmp(m->nama, "stop") == 0 &&
        mengandung_nama(m->kelas, "AudioRecord"))
        rekam_berhenti = 1;
    if (strcmp(m->nama, "play") == 0 &&
        mengandung_nama(m->kelas, "AudioTrack"))
        putar_berjalan = 1;
    if ((strcmp(m->nama, "pause") == 0 ||
         strcmp(m->nama, "stop") == 0) &&
        mengandung_nama(m->kelas, "AudioTrack"))
        putar_berjalan = 0;
    if (strcmp(m->nama, "startRecording") == 0) rekam_berhenti = 0;
    va_start(ap, metode);
    if (strcmp(m->nama, "startForeground") == 0) {
        id_foreground_terakhir = va_arg(ap, int);
        (void)va_arg(ap, ObjekTiruan *);
        if (mengandung_nama(m->tanda, "Notification;I"))
            tipe_foreground_terakhir = va_arg(ap, int);
    } else if (strcmp(m->nama, "stopForeground") == 0) {
        jumlah_stop_foreground++;
        (void)va_arg(ap, int);
    } else if (strcmp(m->nama, "notify") == 0) {
        jumlah_notify++;
        (void)va_arg(ap, int);
        (void)va_arg(ap, ObjekTiruan *);
    } else if (strcmp(m->nama, "setImportantForAccessibility") == 0) {
        o->penting_akses = va_arg(ap, int);
    } else if (strcmp(m->nama, "setLabelFor") == 0) {
        o->label_untuk = va_arg(ap, int);
    } else if (strcmp(m->nama, "setScreenReaderFocusable") == 0) {
        o->fokus_pembaca = va_arg(ap, int);
    } else if (strcmp(m->nama, "setStreamVolume") == 0) {
        int aliran = va_arg(ap, int);
        int nilai = va_arg(ap, int);
        if (aliran == 10) volume_akses_tiruan = nilai;
        else if (!(tolak_redam_tiruan &&
                   nilai != volume_tiruan)) {
            volume_tiruan = nilai;
            if (nilai > 0) musik_bisu_tiruan = 0;
        }
    } else if (strcmp(m->nama, "adjustStreamVolume") == 0) {
        int aliran = va_arg(ap, int);
        int arah = va_arg(ap, int);
        int bendera = va_arg(ap, int);
        if (bendera & 1) { /* FLAG_SHOW_UI */
            jumlah_panel_volume++;
            panel_aliran_terakhir = aliran;
        }
        if (arah == -100 && !tolak_redam_tiruan)
            musik_bisu_tiruan = 1;
        if (arah == 100) musik_bisu_tiruan = 0;
    } else if (strcmp(m->nama, "setStreamMute") == 0) {
        (void)va_arg(ap, int);
        if (!tolak_redam_tiruan)
            musik_bisu_tiruan = va_arg(ap, int);
        else (void)va_arg(ap, int);
    } else if (strcmp(m->nama, "setCurrentVolume") == 0) {
        volume_penyedia_tiruan = va_arg(ap, int);
    } else if (strcmp(m->nama, "setPlaybackToRemote") == 0) {
        jumlah_sesi_remote++;
        (void)va_arg(ap, ObjekTiruan *);
    } else if (strcmp(m->nama, "setVolumeControlStream") == 0) {
        aliran_tombol_volume = va_arg(ap, int);
    } else
    if (strcmp(m->nama, "setPreset") == 0) {
        gema_decay_terakhir = va_arg(ap, int);
        gema_room_terakhir = gema_decay_terakhir;
    } else
    if (mengandung_nama(m->kelas, "PresetReverb") &&
        (strcmp(m->nama, "setRoomLevel") == 0 ||
         strcmp(m->nama, "setReverbLevel") == 0 ||
         strcmp(m->nama, "setReflectionsLevel") == 0 ||
         strcmp(m->nama, "setDecayTime") == 0)) {
        int nilai = va_arg(ap, int);
        if (strcmp(m->nama, "setRoomLevel") == 0)
            gema_room_terakhir = nilai;
        if (strcmp(m->nama, "setReverbLevel") == 0)
            gema_reverb_terakhir = nilai;
        if (strcmp(m->nama, "setReflectionsLevel") == 0)
            gema_reflections_terakhir = nilai;
        if (strcmp(m->nama, "setDecayTime") == 0)
            gema_decay_terakhir = nilai;
    } else
    if (strcmp(m->nama, "setStrength") == 0 &&
        mengandung_nama(m->kelas, "BassBoost"))
        bassboost_strength_terakhir = va_arg(ap, int);
    else if (strcmp(m->nama, "setInputGainAllChannelsTo") == 0) {
        input_gain_terakhir = va_arg(ap, double);
        jumlah_eq_gain = 0;
    }
    else if (strcmp(m->nama, "setInputGainbyChannel") == 0) {
        int kanal = va_arg(ap, int);
        input_gain_terakhir = va_arg(ap, double);
        if (kanal >= 0 && kanal < 2)
            input_gain_kanal[kanal] = input_gain_terakhir;
        if (kanal == 0) jumlah_eq_gain = 0;
    }
    else if (strcmp(m->nama, "setPreEqBandByChannelIndex") == 0) {
        (void)va_arg(ap, int); (void)va_arg(ap, int);
        (void)va_arg(ap, ObjekTiruan *);
        jumlah_set_band_per_kanal++;
    }
    else if (strcmp(m->nama, "setPreEqBandAllChannelsTo") == 0) {
        (void)va_arg(ap, int); (void)va_arg(ap, ObjekTiruan *);
        jumlah_set_band_semua_kanal++;
    }
    else if (strcmp(m->nama, "setId") == 0) o->id = va_arg(ap, int);
    else if (strcmp(m->nama, "setVisibility") == 0)
        o->visibility = va_arg(ap, int);
    else if (strcmp(m->nama, "setProgress") == 0)
        o->progress = va_arg(ap, int);
    else if (strcmp(m->nama, "setInputType") == 0)
        o->input_type = va_arg(ap, int);
    else if (strcmp(m->nama, "setImeOptions") == 0)
        o->ime_options = va_arg(ap, int);
    else if (strcmp(m->nama, "addTextChangedListener") == 0) {
        (void)va_arg(ap, ObjekTiruan *);
        o->pendengar_teks++;
    } else if (strcmp(m->nama, "setOnFocusChangeListener") == 0) {
        (void)va_arg(ap, ObjekTiruan *);
        o->pendengar_fokus++;
    } else if (strcmp(m->nama, "setHint") == 0) {
        ObjekTiruan *arg = va_arg(ap, ObjekTiruan *);
        if (arg) strcpy(o->petunjuk, arg->nama);
    } else if (strcmp(m->nama, "setSelection") == 0)
        (void)va_arg(ap, int);
    else if (strcmp(m->nama, "setMax") == 0) o->maks = va_arg(ap, int);
    else if (strcmp(m->nama, "setText") == 0) {
        ObjekTiruan *arg = va_arg(ap, ObjekTiruan *);
        if (arg) strcpy(o->teks, arg->nama);
    } else if (strcmp(m->nama, "setContentDescription") == 0) {
        ObjekTiruan *arg = va_arg(ap, ObjekTiruan *);
        if (arg) strcpy(o->keterangan, arg->nama);
    } else if (strcmp(m->nama, "announceForAccessibility") == 0) {
        ObjekTiruan *arg = va_arg(ap, ObjekTiruan *);
        if (arg) {
            strcpy(pengumuman_terakhir, arg->nama);
            if (jumlah_pengumuman < 256)
                strcpy(pengumuman_log[jumlah_pengumuman++],
                       arg->nama);
        }
    } else if (strcmp(m->nama, "addView") == 0) {
        ObjekTiruan *anak = va_arg(ap, ObjekTiruan *);
        ObjekTiruan *params = va_arg(ap, ObjekTiruan *);
        o->jumlah_anak++;
        if (anak && jumlah_urutan_anak < 256)
            strcpy(urutan_anak[jumlah_urutan_anak++], anak->nama);
        if (anak && params) {
            anak->x = params->x; anak->y = params->y;
            anak->lebar = params->lebar; anak->tinggi = params->tinggi;
        }
    } else if (strcmp(m->nama, "setLayoutParams") == 0) {
        ObjekTiruan *params = va_arg(ap, ObjekTiruan *);
        if (params) {
            o->x = params->x; o->y = params->y;
            o->lebar = params->lebar; o->tinggi = params->tinggi;
        }
    } else if (strcmp(m->nama, "setMargins") == 0) {
        o->x = va_arg(ap, int);
        o->y = va_arg(ap, int);
    }
    va_end(ap);
}
static const char *mock_get_string_chars(void *env, void *teks,
                                         unsigned char *salin) {
    (void)env; (void)salin;
    return teks ? ((ObjekTiruan *)teks)->nama : "";
}
static void mock_release_string_chars(void *env, void *teks,
                                      const char *chars) {
    (void)env; (void)teks; (void)chars;
}
static unsigned char mock_call_boolean(void *env, void *o, void *metode,
                                       ...) {
    MetodeTiruan *m = (MetodeTiruan *)metode;
    (void)env; (void)o; jumlah_panggilan++;
    if (!m) return 0;
    if (harus_gagal(m->kelas, m->nama)) return 0;
    if (strcmp(m->nama, "isFocused") == 0) return 0;
    if (strcmp(m->nama, "isStreamMute") == 0)
        return musik_bisu_tiruan ? 1 : 0;
    if (strcmp(m->nama, "post") == 0) jumlah_post_sinkron++;
    if (strcmp(m->nama, "postDelayed") == 0) {
        va_list ap;
        va_start(ap, metode);
        (void)va_arg(ap, ObjekTiruan *);
        tunda_ms_terakhir = va_arg(ap, long long);
        va_end(ap);
        jumlah_tunda++;
    }
    return 1;
}
static short mock_call_short(void *env, void *o, void *m_v, ...) {
    MetodeTiruan *m = (MetodeTiruan *)m_v;
    (void)env; (void)o; jumlah_panggilan++;
    if (m && harus_gagal(m->kelas, m->nama)) return 0;
    if (m && strcmp(m->nama, "getRoomLevel") == 0)
        return (short)gema_room_terakhir;
    if (m && strcmp(m->nama, "getReverbLevel") == 0)
        return (short)gema_reverb_terakhir;
    if (m && strcmp(m->nama, "getPreset") == 0)
        return (short)gema_decay_terakhir;
    return 0;
}
static int mock_get_static_int_field(void *env, void *kelas, void *field) {
    (void)env; (void)kelas; (void)field;
    return 34; /* SDK_INT */
}
static void *mock_new_string(void *env, const char *teks) {
    (void)env; return objek_baru(teks);
}
static void *mock_new_object_array(void *env, int n, void *kelas,
                                   void *awal) {
    ObjekTiruan *o;
    (void)env; (void)kelas; (void)awal;
    o = objek_baru("array");
    o->jumlah_elemen = n < 4 ? n : 4;
    return o;
}
static void mock_set_array_element(void *env, void *arr, int i, void *v) {
    ObjekTiruan *a = (ObjekTiruan *)arr;
    ObjekTiruan *nilai = (ObjekTiruan *)v;
    (void)env;
    if (a && nilai && i >= 0 && i < 4)
        strcpy(a->elemen[i], nilai->nama);
}
static int mock_register_natives(void *env, void *kelas,
                                 const void *metode, int jumlah) {
    (void)env; (void)kelas; (void)metode;
    jumlah_register_natives += jumlah;
    return 0;
}
static int mock_get_java_vm(void *env, void **vm) {
    (void)env; *vm = &vm_tiruan; return 0;
}
static void *mock_direct_buffer(void *env, void *objek) {
    (void)env; (void)objek; return mock_buffer;
}
static int mock_get_env(void *vm, void **env, int versi) {
    (void)vm; (void)versi; *env = &env_tiruan; return 0;
}
static int mock_attach(void *vm, void **env, void *args) {
    (void)vm; (void)args; *env = &env_tiruan; return 0;
}
static int mock_detach(void *vm) { (void)vm; return 0; }

static signed char fft_tiruan[512];
static int fft_mode_cerdas; /* 0 spektrum, 1 DJ, 2 Pop */
static void *mock_new_byte_array(void *env, int len) {
    (void)env; (void)len; jumlah_panggilan++;
    memset(fft_tiruan, 0, sizeof(fft_tiruan));
    if (fft_mode_cerdas != 3)
        fft_tiruan[24] = 100; /* bin ~12 = 1 kHz kuat */
    if (fft_mode_cerdas == 1) {
        int b;
        fft_tiruan[2] = 120;
        fft_tiruan[4] = 60; fft_tiruan[6] = 60;
        for (b = 4; b < 12; b++) fft_tiruan[b * 2] = 30;
        for (b = 12; b < 47; b++) fft_tiruan[b * 2] = 35;
        for (b = 47; b < 140; b++) fft_tiruan[b * 2] = 90;
    } else if (fft_mode_cerdas == 2) {
        int b;
        fft_tiruan[2] = 30;
        fft_tiruan[4] = 40; fft_tiruan[6] = 40;
        for (b = 4; b < 12; b++) fft_tiruan[b * 2] = 50;
        for (b = 12; b < 47; b++) fft_tiruan[b * 2] = 110;
        for (b = 47; b < 140; b++) fft_tiruan[b * 2] = 60;
    }
    return objek_baru("byte[]");
}
static signed char *mock_get_byte_array(void *env, void *arr,
                                        unsigned char *copy) {
    (void)env; (void)arr; (void)copy;
    return fft_mode_cerdas == 4 ? NULL : fft_tiruan;
}
static int mock_get_array_length(void *env, void *arr) {
    (void)env; (void)arr; return 512;
}
static void mock_release_byte_array(void *env, void *arr,
                                    signed char *data, int mode) {
    (void)env; (void)arr; (void)data; (void)mode;
}
static void siapkan_tabel(void) {
    memset(tabel_jni_tiruan, 0, sizeof(tabel_jni_tiruan));
    memset(tabel_vm_tiruan, 0, sizeof(tabel_vm_tiruan));
    tabel_jni_tiruan[6] = (void *)mock_find_class;
    tabel_jni_tiruan[15] = (void *)mock_exception_occurred;
    tabel_jni_tiruan[17] = (void *)mock_exception_clear;
    tabel_jni_tiruan[21] = (void *)mock_global_ref;
    tabel_jni_tiruan[22] = (void *)mock_void1;
    tabel_jni_tiruan[23] = (void *)mock_void1;
    tabel_jni_tiruan[28] = (void *)mock_new_object;
    tabel_jni_tiruan[31] = (void *)mock_get_object_class;
    tabel_jni_tiruan[33] = (void *)mock_get_method;
    tabel_jni_tiruan[34] = (void *)mock_call_object;
    tabel_jni_tiruan[37] = (void *)mock_call_boolean;
    tabel_jni_tiruan[46] = (void *)mock_call_short;
    tabel_jni_tiruan[49] = (void *)mock_call_int;
    tabel_jni_tiruan[55] = (void *)mock_call_float;
    tabel_jni_tiruan[61] = (void *)mock_call_void;
    tabel_jni_tiruan[113] = (void *)mock_get_method;
    tabel_jni_tiruan[114] = (void *)mock_call_object;
    tabel_jni_tiruan[129] = (void *)mock_call_int;
    tabel_jni_tiruan[144] = (void *)mock_get_method;
    tabel_jni_tiruan[150] = (void *)mock_get_static_int_field;
    tabel_jni_tiruan[25] = (void *)mock_global_ref;
    tabel_jni_tiruan[167] = (void *)mock_new_string;
    tabel_jni_tiruan[169] = (void *)mock_get_string_chars;
    tabel_jni_tiruan[170] = (void *)mock_release_string_chars;
    tabel_jni_tiruan[171] = (void *)mock_get_array_length;
    tabel_jni_tiruan[172] = (void *)mock_new_object_array;
    tabel_jni_tiruan[174] = (void *)mock_set_array_element;
    tabel_jni_tiruan[215] = (void *)mock_register_natives;
    tabel_jni_tiruan[219] = (void *)mock_get_java_vm;
    tabel_jni_tiruan[230] = (void *)mock_direct_buffer;
    tabel_jni_tiruan[176] = (void *)mock_new_byte_array;
    tabel_jni_tiruan[184] = (void *)mock_get_byte_array;
    tabel_jni_tiruan[192] = (void *)mock_release_byte_array;
    tabel_vm_tiruan[4] = (void *)mock_attach;
    tabel_vm_tiruan[5] = (void *)mock_detach;
    tabel_vm_tiruan[6] = (void *)mock_get_env;
}

/* ---- stub Android native ---- */
static unsigned int piksel_tiruan[1080 * 2400];
static int frame_diposting;
static long piksel_berwarna;

typedef struct {
    int width, height, stride, format;
    void *bits;
    unsigned int reserved[6];
} PenyanggaTiruan;

void ANativeWindow_acquire(void *j) { (void)j; }
void ANativeWindow_release(void *j) { (void)j; }
int ANativeWindow_setBuffersGeometry(void *j, int w, int h, int f) {
    (void)j; (void)w; (void)h; (void)f; return 0;
}
int ANativeWindow_lock(void *j, PenyanggaTiruan *p, void *batas) {
    (void)j; (void)batas;
    p->width = 1080; p->height = 2400; p->stride = 1080;
    p->format = 1; p->bits = piksel_tiruan;
    return 0;
}
int ANativeWindow_unlockAndPost(void *j) {
    long i;
    (void)j;
    frame_diposting++;
    piksel_berwarna = 0;
    for (i = 0; i < 1080L * 2400L; i++)
        if (piksel_tiruan[i] != 0 && piksel_tiruan[i] != 0xff000000u)
            piksel_berwarna++;
    return 0;
}
int ANativeWindow_getWidth(void *j) { (void)j; return 1080; }
int ANativeWindow_getHeight(void *j) { (void)j; return 2400; }
void *ANativeWindow_fromSurface(void *env, void *surface) {
    (void)env; (void)surface;
    return (void *)piksel_tiruan; /* penunjuk jendela dummy */
}
void *AAssetManager_fromJava(void *env, void *manager) {
    (void)env; return manager;
}

typedef struct {
    unsigned char *data;
    long panjang;
    long posisi;
} AsetTiruan;

static const char *jalur_nbc = "../dist/equalizer.nbc";

void *AAssetManager_open(void *manager, const char *nama, int mode) {
    void *f;
    AsetTiruan *aset;
    (void)manager; (void)nama; (void)mode;
    f = fopen(jalur_nbc, "rb");
    if (!f) return NULL;
    fseek(f, 0, 2);
    aset = (AsetTiruan *)malloc(sizeof(AsetTiruan));
    aset->panjang = ftell(f);
    fseek(f, 0, 0);
    aset->data = (unsigned char *)malloc((size_t)aset->panjang);
    aset->posisi = 0;
    if (fread(aset->data, 1, (size_t)aset->panjang, f)
            != (size_t)aset->panjang) {
        fclose(f);
        return NULL;
    }
    fclose(f);
    return aset;
}
int AAsset_read(void *aset_v, void *buf, size_t jumlah) {
    AsetTiruan *aset = (AsetTiruan *)aset_v;
    long sisa = aset->panjang - aset->posisi;
    if (sisa <= 0) return 0;
    if ((long)jumlah > sisa) jumlah = (size_t)sisa;
    memcpy(buf, aset->data + aset->posisi, jumlah);
    aset->posisi += (long)jumlah;
    return (int)jumlah;
}
long AAsset_getLength(void *aset_v) {
    return ((AsetTiruan *)aset_v)->panjang;
}
void AAsset_close(void *aset_v) {
    AsetTiruan *aset = (AsetTiruan *)aset_v;
    free(aset->data);
    free(aset);
}

void *ALooper_prepare(int pilihan) { (void)pilihan; return objek_baru("looper"); }
int ALooper_pollOnce(int batas, int *fd, int *peristiwa, void **data) {
    (void)batas; (void)fd; (void)peristiwa; (void)data;
    return -1;
}
void ALooper_wake(void *looper) { (void)looper; }
void AInputQueue_attachLooper(void *a, void *l, int i, void *c, void *d) {
    (void)a; (void)l; (void)i; (void)c; (void)d;
}
void AInputQueue_detachLooper(void *a) { (void)a; }
int AInputQueue_getEvent(void *a, void **e) { (void)a; (void)e; return -1; }
int AInputQueue_preDispatchEvent(void *a, void *e) {
    (void)a; (void)e; return 0;
}
void AInputQueue_finishEvent(void *a, void *e, int ditangani) {
    (void)a; (void)e; (void)ditangani;
}
int AInputEvent_getType(const void *e) { (void)e; return 2; }
int AMotionEvent_getAction(const void *e) { (void)e; return aksi_sentuh; }
float AMotionEvent_getX(const void *e, unsigned long i) {
    (void)e; (void)i; return sentuh_x;
}
float AMotionEvent_getY(const void *e, unsigned long i) {
    (void)e; (void)i; return sentuh_y;
}

int __android_log_print(int prioritas, const char *tag,
                        const char *format, ...) {
    va_list ap;
    (void)prioritas;
    printf("[%s] ", tag);
    va_start(ap, format);
    vfprintf(stderr, format, ap);
    va_end(ap);
    printf("\n");
    return 0;
}

/* ---- simbol runtime yang diuji ---- */
int JNI_OnLoad(void *vm, void *cadangan);
void Java_id_pla_equalizer_MainActivity_nativeMulai(void *env, void *thiz);
void Java_id_pla_equalizer_MainActivity_nativeHancur(void *env, void *thiz);
unsigned char Java_id_pla_equalizer_MainActivity_nativeKembali(
    void *env, void *thiz);
unsigned char Java_id_pla_equalizer_MainActivity_nativeTombolVolume(
    void *env, void *thiz, int kode, unsigned char turun);
void Java_id_pla_equalizer_PendengarPermukaan_nativeDibuat(
    void *env, void *thiz, void *holder);
void Java_id_pla_equalizer_PendengarPermukaan_nativeBerubah(
    void *env, void *thiz, void *holder, int format, int w, int h);
void Java_id_pla_equalizer_PendengarPermukaan_nativeHancur(
    void *env, void *thiz, void *holder);
unsigned char Java_id_pla_equalizer_PendengarSentuh_nativeSentuh(
    void *env, void *thiz, void *view, void *event);
void Java_id_pla_equalizer_PenerimaAksi_nativeAksiNotifikasi(
    void *env, void *thiz, void *konteks, void *intent);
void Java_id_pla_equalizer_PendengarKlik_nativeKlik(
    void *env, void *thiz, void *view);
void Java_id_pla_equalizer_PendengarSinkron_nativeSinkron(
    void *env, void *thiz);
void Java_id_pla_equalizer_MainActivity_nativeHasilIzinRekam(
    void *env, void *thiz, int kode_minta, void *izin, void *hasil);
void Java_id_pla_equalizer_PendengarTunda_nativeTunda(
    void *env, void *thiz);
void Java_id_pla_equalizer_LayananEq_nativeEqLayananMulai(
    void *env, void *thiz);
void Java_id_pla_equalizer_LayananEq_nativeEqLayananHancur(
    void *env, void *thiz);
unsigned char Java_id_pla_equalizer_PendengarIsi_nativeIsi(
    void *env, void *thiz, void *view, int aksi_id, void *peristiwa);
void Java_id_pla_equalizer_PendengarTeks_nativeTeks(
    void *env, void *thiz, int slot, void *editable);
void Java_id_pla_equalizer_PendengarFokus_nativeFokus(
    void *env, void *thiz, void *view, unsigned char punya_fokus);
/* Bos mengetik angka: tiap ketikan TextWatcher langsung
 * menerapkan real time (v24), tanpa Selesai/Enter. */
static void ketik_kolom(int i, const char *teks) {
    /* v26: ketikan kolom harus diam, tanpa pengumuman
     * ngambang; kosongkan dulu agar uji membuktikannya. */
    pengumuman_terakhir[0] = '\0';
    strcpy(kolom_tiruan[i]->teks, teks);
    Java_id_pla_equalizer_PendengarTeks_nativeTeks(
        &env_tiruan, objek_baru("PendengarTeks"), i,
        objek_baru(teks));
}
static void fokus_hilang(int i) {
    pengumuman_terakhir[0] = '\0';
    Java_id_pla_equalizer_PendengarFokus_nativeFokus(
        &env_tiruan, objek_baru("PendengarFokus"),
        kolom_tiruan[i], 0);
}
/* Bos mengetik angka sendiri lalu menekan Selesai (Done=6). */
static int isi_kolom(int i, const char *teks) {
    pengumuman_terakhir[0] = '\0';
    strcpy(kolom_tiruan[i]->teks, teks);
    return Java_id_pla_equalizer_PendengarIsi_nativeIsi(
        &env_tiruan, objek_baru("PendengarIsi"),
        kolom_tiruan[i], 6, NULL);
}
static void isi_angka(int i, int nilai) {
    char buf[24];
    int j = 0, k = nilai;
    if (k < 0) { buf[j++] = '-'; k = -k; }
    if (k >= 1000) buf[j++] = '0' + k / 1000;
    if (k >= 100) buf[j++] = '0' + (k / 100) % 10;
    if (k >= 10) buf[j++] = '0' + (k / 10) % 10;
    buf[j++] = '0' + k % 10;
    buf[j] = '\0';
    isi_kolom(i, buf);
}
static void klik_tombol(int i) {
    Java_id_pla_equalizer_PendengarKlik_nativeKlik(
        &env_tiruan, objek_baru("PendengarKlik"), tombol_tiruan[i]);
}
static int tekan_kembali(void) {
    return Java_id_pla_equalizer_MainActivity_nativeKembali(
        &env_tiruan, objek_baru("MainActivity"));
}
static void jalankan_tunda(void) {
    Java_id_pla_equalizer_PendengarTunda_nativeTunda(
        &env_tiruan, objek_baru("PendengarTunda"));
}
static int mengandung(const char *teks, const char *cari) {
    int i, j;
    for (i = 0; teks[i]; i++) {
        for (j = 0; cari[j] && teks[i + j] == cari[j]; j++) ;
        if (!cari[j]) return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    void *aktivitas, *holder;
    if (argc > 1) jalur_nbc = argv[1];
    siapkan_tabel();
    memset(piksel_tiruan, 0, sizeof(piksel_tiruan));

    if (JNI_OnLoad(&vm_tiruan, NULL) != 0x00010006) {
        printf("GAGAL: JNI_OnLoad versi salah\n");
        return 1;
    }
    aktivitas = objek_baru("MainActivity");
    holder = objek_baru("SurfaceHolder");

    strcpy(intent_aksi_tiruan,
           "android.media.action.DISPLAY_AUDIO_EFFECT_CONTROL_PANEL");
    sesi_panel_tiruan = 123;
    strcpy(paket_panel_tiruan, "com.pemutar.tiruan");
    Java_id_pla_equalizer_MainActivity_nativeMulai(&env_tiruan, aktivitas);
    Java_id_pla_equalizer_PendengarPermukaan_nativeDibuat(
        &env_tiruan, objek_baru("PendengarPermukaan"), holder);
    Java_id_pla_equalizer_PendengarPermukaan_nativeBerubah(
        &env_tiruan, objek_baru("PendengarPermukaan"), holder, 1, 1080, 2400);

    Java_id_pla_equalizer_PendengarSinkron_nativeSinkron(
        &env_tiruan, objek_baru("PendengarSinkron"));
    if (!mengandung(pengumuman_terakhir,
                    "Dibuka dari pemutar musik")) {
        printf("GAGAL: intent panel efek pemutar tidak "
               "ditangani (%s)\n", pengumuman_terakhir);
        return 1;
    }
    intent_aksi_tiruan[0] = '\0';
    printf("UJI INTENT PANEL EFEK PEMUTAR LULUS\n");
    /* --- simulasi lapisan Button/EditText asli (TalkBack v7) --- */
    {
        int i;
        printf("Button dibuat: %d, TextView keterangan dibuat: %d, "
               "EditText dibuat: %d, anak akar: %d\n",
               jumlah_tombol_dibuat, jumlah_keterangan_dibuat,
               jumlah_kolom_dibuat,
               akar_tiruan ? akar_tiruan->jumlah_anak : -1);
        if (jumlah_tombol_dibuat != 64 ||
            jumlah_keterangan_dibuat != 64 ||
            jumlah_kolom_dibuat != 64 ||
            !akar_tiruan || akar_tiruan->jumlah_anak != 193) {
            printf("GAGAL: harus 64 Button + 64 TextView keterangan "
                   "+ 64 EditText + permukaan di FrameLayout akar\n");
            return 1;
        }
        /* Label ganda v11: akar berlabel PlaEqualizer terbaca
         * sebagai elemen tersendiri sebelum tombol Nyalakan.
         * Akar kini tanpa label dan tidak penting untuk
         * aksesibilitas; jelajah mulai dari tombol pertama dan
         * tidak ada elemen berlabel persis PlaEqualizer. */
        if (akar_tiruan->keterangan[0] != '\0' ||
            akar_tiruan->penting_akses != 2) {
            printf("GAGAL: akar harus tanpa label dan tidak penting "
                   "untuk aksesibilitas (ket=%s penting=%d)\n",
                   akar_tiruan->keterangan,
                   akar_tiruan->penting_akses);
            return 1;
        }
        {
            int duplikat = 0;
            for (i = 0; i < jumlah_tombol_dibuat; i++)
                if (strcmp(tombol_tiruan[i]->teks,
                           "PlaEqualizer") == 0)
                    duplikat++;
            if (duplikat != 0 ||
                strcmp(tombol_tiruan[0]->teks, "Nyalakan") != 0) {
                printf("GAGAL: label PlaEqualizer ganda / jelajah "
                       "tidak mulai dari Nyalakan (duplikat=%d "
                       "tombol0=%s)\n", duplikat,
                       tombol_tiruan[0]->teks);
                return 1;
            }
            printf("UJI LABEL AWAL TALKBACK LULUS\n");
            /* v44 regresi layar hitam: frame pertama/menu
             * utama tidak boleh membaca SharedPreferences
             * Preset Saya di jalur startup. */
            if (jumlah_baca_simpanan != 0) {
                printf("GAGAL: startup membaca simpanan %d kali\n",
                       jumlah_baca_simpanan);
                return 1;
            }
            printf("UJI STARTUP TANPA BACA SIMPANAN LULUS\n");
        }
        /* Sinkronisasi setelah gambar(): label, posisi, progress,
         * visibility 16 band terlihat dan 16 sisanya GONE. */
        printf("tombol0: teks=%s id=%d vis=%d pos=%d,%d %dx%d\n",
               tombol_tiruan[0]->teks, tombol_tiruan[0]->id,
               tombol_tiruan[0]->visibility, tombol_tiruan[0]->x,
               tombol_tiruan[0]->y, tombol_tiruan[0]->lebar,
               tombol_tiruan[0]->tinggi);
        if (strcmp(tombol_tiruan[0]->teks, "Nyalakan") != 0 ||
            tombol_tiruan[0]->id != 1000 ||
            tombol_tiruan[0]->visibility != 0 ||
            tombol_tiruan[0]->lebar < 50 ||
            tombol_tiruan[0]->tinggi < 50) {
            printf("GAGAL: tombol Nyalakan tidak tersinkron\n");
            return 1;
        }
        printf("menu11: teks=%s id=%d vis=%d\n",
               tombol_tiruan[11]->teks, tombol_tiruan[11]->id,
               tombol_tiruan[11]->visibility);
        if (!mengandung(tombol_tiruan[11]->teks, "Gema") ||
            !mengandung(tombol_tiruan[12]->teks, "Mesin Cerdas") ||
            !mengandung(tombol_tiruan[13]->teks, "Kolom Band") ||
            tombol_tiruan[13]->visibility != 0) {
            printf("GAGAL: tombol Kolom Band tidak tersinkron\n");
            return 1;
        }
        for (i = 0; i < 15; i++)
            if (tombol_tiruan[i]->visibility != 0 ||
                keterangan_tiruan[i]->visibility != 8 ||
                kolom_tiruan[i]->visibility != 8) {
                printf("GAGAL: menu %d Button terlihat keterangan/"
                       "EditText GONE\n", i);
                return 1;
            }
        for (i = 15; i < 64; i++)
            if (tombol_tiruan[i]->visibility != 8 ||
                keterangan_tiruan[i]->visibility != 8 ||
                kolom_tiruan[i]->visibility != 8) {
                printf("GAGAL: sisa slot %d harus GONE\n", i);
                return 1;
            }
        /* --- Jelajah sentuh TalkBack: bounds tanpa celah, urutan
         * z benar, tidak ada lapisan transparan lain di atasnya.
         * Anak akar: SurfaceView (tidak penting akses) di bawah,
         * lalu 10 Button, lalu 32 EditText; tidak ada elemen lain. */
        {
            int j;
            if (jumlah_urutan_anak != 193 ||
                !mengandung(urutan_anak[0], "SurfaceView") ||
                !permukaan_tiruan ||
                permukaan_tiruan->penting_akses != 2) {
                printf("GAGAL: urutan z / permukaan bawah salah "
                       "(anak=%d pertama=%s penting=%d)\n",
                       jumlah_urutan_anak, urutan_anak[0],
                       permukaan_tiruan ?
                           permukaan_tiruan->penting_akses : -99);
                return 1;
            }
            /* Slot berurutan: Button, lalu TextView
             * keterangan, lalu EditText slot sama, agar
             * urutan jelajah TalkBack keterangan -> kotak
             * -> keterangan berikutnya -> kotak berikutnya
             * persis layar (v26). */
            for (j = 1; j < 193; j++) {
                const char *harap = ((j - 1) % 3 == 0)
                    ? "android/widget/Button"
                    : ((j - 1) % 3 == 1)
                    ? "android/widget/TextView"
                    : "android/widget/EditText";
                if (strcmp(urutan_anak[j], harap) != 0) {
                    printf("GAGAL: anak %d harus %s (%s)\n", j,
                           harap, urutan_anak[j]);
                    return 1;
                }
            }
            for (j = 0; j < 12; j++)
                if (tombol_tiruan[j]->penting_akses != 1) {
                    printf("GAGAL: tombol %d tidak penting akses\n",
                           j);
                    return 1;
                }
            /* Tidak ada celah mendatar antar tombol sebaris dan
             * antar kolom; tepi kanan mencapai kanan area gambar. */
            {
                static const int baris[][2] = {
                    {0, 1}, {2, 3}, {4, 5}, {6, 7}, {8, 9}
                };
                for (j = 0; j < 5; j++) {
                    ObjekTiruan *a = tombol_tiruan[baris[j][0]];
                    ObjekTiruan *b = tombol_tiruan[baris[j][1]];
                    if (b->x > a->x + a->lebar) {
                        printf("GAGAL: celah tombol %d-%d (%d > %d)\n",
                               baris[j][0], baris[j][1], b->x,
                               a->x + a->lebar);
                        return 1;
                    }
                }
                if (tombol_tiruan[1]->x + tombol_tiruan[1]->lebar <
                        1036 ||
                    tombol_tiruan[13]->x + tombol_tiruan[13]->lebar <
                        1036) {
                    printf("GAGAL: tepi kanan bounds tidak mencapai "
                           "area gambar\n");
                    return 1;
                }
            }
            /* Tidak ada celah tegak antar baris menu dan kolom. */
            if (tombol_tiruan[2]->y >
                    tombol_tiruan[0]->y + tombol_tiruan[0]->tinggi ||
                tombol_tiruan[4]->y >
                    tombol_tiruan[2]->y + tombol_tiruan[2]->tinggi ||
                tombol_tiruan[6]->y >
                    tombol_tiruan[4]->y + tombol_tiruan[4]->tinggi ||
                tombol_tiruan[8]->y >
                    tombol_tiruan[6]->y + tombol_tiruan[6]->tinggi ||
                tombol_tiruan[8]->y >
                    tombol_tiruan[6]->y + tombol_tiruan[6]->tinggi) {
                printf("GAGAL: celah tegak antar baris menu/kolom\n");
                return 1;
            }
            printf("UJI JELAJAH SENTUH TANPA CELAH LULUS\n");
        }
        /* --- Bawaan v10: Seketika langsung menyala, tanpa
         * dialog bagikan layar / memilih aplikasi. --- */
        {
            static const char *menu_utama[15] = {
                "Nyalakan", "Simpan Preset", "Preset",
                "Preset Saya", "Jumlah Band", "Crossover",
                "Kompresor Analog", "Mixer",
                "Potong Frekuensi", "Bass Panjang",
                "Spektrum", "Gema", "Mesin Cerdas", "Kolom Band",
                "Kembali ke Nol"
            };
            int m;
            for (m = 0; m < 15; m++)
                if (!mengandung(tombol_tiruan[m]->teks,
                                menu_utama[m]) ||
                    tombol_tiruan[m]->visibility != 0) {
                    printf("GAGAL: urutan menu utama %d harus %s "
                           "(%s)\n", m, menu_utama[m],
                           tombol_tiruan[m]->teks);
                    return 1;
                }
            if (!mengandung(tombol_tiruan[13]->teks, "Kolom Band") ||
                tombol_tiruan[1]->lebar < 400 ||
                tombol_tiruan[1]->tinggi < 100) {
                printf("GAGAL: kolom band sesudah menu utama\n");
                return 1;
            }
            printf("UJI URUTAN MENU UTAMA LULUS\n");
            /* Kotak status tahap kuning kontras tinggi harus
             * benar-benar tergambar di bawah judul (v21):
             * piksel (60,225) di dalam kotak status. */
            if (piksel_tiruan[225 * 1080 + 60] != 0xff00c4ffu) {
                printf("GAGAL: kotak status tahap tidak tergambar "
                       "(%08x)\n", piksel_tiruan[225 * 1080 + 60]);
                return 1;
            }
            printf("UJI KOTAK STATUS TAHAP TERGAMBAR LULUS\n");
        }
        {
            int tahap_awal = jumlah_pengumuman;
            int tunda_sebelum = jumlah_tunda;
            klik_tombol(0);
            printf("seketika bawaan: teks=%s dialog=%d minta_izin=%d "
                   "layanan_diminta=%d tahap=%s\n",
                   tombol_tiruan[0]->teks, jumlah_dialog_layar,
                   jumlah_permintaan_izin,
                   jumlah_start_foreground_service,
                   pengumuman_terakhir);
            /* v13: tahap diumumkan berurutan dan layanan latar
             * baru diminta sesudah jeda PendengarTunda, agar
             * "Memulai layanan latar" sempat terdengar. */
            /* v45: izin notifikasi diminta saat menyalakan
             * (Android 13+), agar notifikasi benar muncul. */
            if (strcmp(tombol_tiruan[0]->teks, "Matikan") != 0 ||
                jumlah_dialog_layar != 0 ||
                jumlah_permintaan_izin != 1 ||
                !mengandung(permintaan_izin_log[0],
                            "POST_NOTIFICATIONS") ||
                jumlah_start_foreground_service != 0 ||
                jumlah_tunda != tunda_sebelum + 1 ||
                jumlah_pengumuman < tahap_awal + 4 ||
                !mengandung(pengumuman_log[tahap_awal],
                            "Menyalakan Seketika") ||
                !mengandung(pengumuman_log[tahap_awal + 1],
                            "Membuat efek suara") ||
                !mengandung(pengumuman_log[tahap_awal + 2],
                            "Meminta izin notifikasi") ||
                !mengandung(pengumuman_log[tahap_awal + 3],
                            "Memulai layanan latar") ||
                eksepsi_tiruan != 0) {
                printf("GAGAL: tahap Seketika/jeda layanan tidak "
                       "benar\n");
                return 1;
            }
            jalankan_tunda();
            if (jumlah_start_foreground_service != 1 ||
                eksepsi_tiruan != 0) {
                printf("GAGAL: layanan latar tidak diminta sesudah "
                       "jeda\n");
                return 1;
            }
            printf("UJI TAHAP SEKETIKA LULUS\n");
        }
        /* LayananEq.onStartCommand: foreground mediaPlayback (0x2)
         * + notifikasi tetap PlaEqualizer menyala / Seketika band,
         * PendingIntent immutable membuka MainActivity. */
        {
            int fg_sebelum = jumlah_start_foreground;
            Java_id_pla_equalizer_LayananEq_nativeEqLayananMulai(
                &env_tiruan, objek_baru("LayananEq"));
            printf("layanan eq: foreground=%d tipe=%d id=%d "
                   "judul=%s teks=%s pending_flags=%x "
                   "intent_flags=%x\n",
                   jumlah_start_foreground, tipe_foreground_terakhir,
                   id_foreground_terakhir, judul_notifikasi,
                   teks_notifikasi, pending_flags_terakhir,
                   intent_flags_terakhir);
            if (!mengandung(pengumuman_log[jumlah_pengumuman - 2],
                            "Layanan latar jalan") ||
                !mengandung(pengumuman_terakhir,
                            "Seketika menyala") ||
                jumlah_start_foreground != fg_sebelum + 1 ||
                tipe_foreground_terakhir != 0x2 ||
                id_foreground_terakhir != 4105 ||
                strcmp(judul_notifikasi,
                       "PlaEqualizer menyala") != 0 ||
                !mengandung(teks_notifikasi, "Seketika") ||
                !mengandung(teks_notifikasi, "16 Band") ||
                !mengandung(teks_notifikasi, "Preset") ||
                !mengandung(teks_notifikasi, "Preset Umum") ||
                jumlah_pending_intent < 1 ||
                (pending_flags_terakhir & 0x04000000) == 0 ||
                (intent_flags_terakhir & 0x10000000) == 0 ||
                eksepsi_tiruan != 0) {
            printf("GAGAL: foreground mediaPlayback/notifikasi "
                   "Seketika tidak benar\n");
            return 1;
            }
        }
        /* Aksi notifikasi Seketika (v30): label Matikan saat
         * menyala, ketuk aksi mematikan + notifikasi mati
         * berlabel Nyalakan, ketuk lagi menyalakan. */
        if (strcmp(label_aksi_notif, "Matikan") != 0 ||
            jumlah_add_action < 1) {
            printf("GAGAL: aksi notifikasi Seketika bukan "
                   "Matikan (%s)\n", label_aksi_notif);
            return 1;
        }
        strcpy(extra_aksi_tiruan, "matikan");
        Java_id_pla_equalizer_PenerimaAksi_nativeAksiNotifikasi(
            &env_tiruan, objek_baru("PenerimaAksi"),
            objek_baru("Context"), objek_baru("IntentAksi"));
        Java_id_pla_equalizer_LayananEq_nativeEqLayananHancur(
            &env_tiruan, objek_baru("LayananEq"));
        if (strcmp(tombol_tiruan[0]->teks, "Nyalakan") != 0 ||
            strcmp(judul_notifikasi, "PlaEqualizer mati") != 0 ||
            strcmp(label_aksi_notif, "Nyalakan") != 0) {
            printf("GAGAL: aksi Matikan notifikasi Seketika "
                   "(tombol=%s judul=%s label=%s)\n",
                   tombol_tiruan[0]->teks, judul_notifikasi,
                   label_aksi_notif);
            return 1;
        }
        strcpy(extra_aksi_tiruan, "nyalakan");
        Java_id_pla_equalizer_PenerimaAksi_nativeAksiNotifikasi(
            &env_tiruan, objek_baru("PenerimaAksi"),
            objek_baru("Context"), objek_baru("IntentAksi"));
        jalankan_tunda();
        Java_id_pla_equalizer_LayananEq_nativeEqLayananMulai(
            &env_tiruan, objek_baru("LayananEq"));
        if (strcmp(tombol_tiruan[0]->teks, "Matikan") != 0 ||
            strcmp(judul_notifikasi,
                   "PlaEqualizer menyala") != 0 ||
            strcmp(label_aksi_notif, "Matikan") != 0 ||
            eksepsi_tiruan != 0) {
            printf("GAGAL: aksi Nyalakan notifikasi Seketika "
                   "(tombol=%s judul=%s label=%s)\n",
                   tombol_tiruan[0]->teks, judul_notifikasi,
                   label_aksi_notif);
            return 1;
        }
        printf("UJI AKSI NOTIFIKASI SEKETIKA LULUS\n");
        /* Rantai bersih v18: bawaan datar, bass mati, MBC
         * bypass, limiter pengaman saja, tanpa BassBoost. */
        if (input_gain_terakhir != 0.0 || jumlah_eq_gain != 32 ||
            jumlah_bassboost_dibuat != 0 ||
            bassboost_strength_terakhir != -1 ||
            limiter_ambang_terakhir != -1.0 ||
            limiter_rasio_terakhir != 20.0) {
            printf("GAGAL: rantai bawaan tidak bersih "
                   "(preamp=%.2f eq=%d bassboost=%d/%d "
                   "limiter=%.1f/%.1f)\n", input_gain_terakhir,
                   jumlah_eq_gain, jumlah_bassboost_dibuat,
                   bassboost_strength_terakhir,
                   limiter_ambang_terakhir, limiter_rasio_terakhir);
            return 1;
        }
        {
            int j;
            for (j = 0; j < 32; j++)
                if (eq_gain_terakhir[j] != 0.0) {
                    printf("GAGAL: gain bawaan band %d %.2f\n",
                           j, eq_gain_terakhir[j]);
                    return 1;
                }
            for (j = 0; j < 5; j++)
                if (mbc_aktif_terakhir[0][j] != 1 ||
                    mbc_post_terakhir[0][j] != 0.0 ||
                    mbc_post_terakhir[1][j] != 0.0) {
                    printf("GAGAL: MBC kompresor bawaan jalur "
                           "%d aktif=%d post=%.2f\n", j,
                           mbc_aktif_terakhir[0][j],
                           mbc_post_terakhir[0][j]);
                    return 1;
                }
        }
        printf("UJI RANTAI BERSIH BAWAAAN LULUS\n");
        /* Kolom band persis gambar bos (v25): keterangan
         * tetap "20 Hz : 0 dB", kotak diisi dB. Ketik -6
         * lalu 6: keterangan tetap dan gain berubah real
         * time tiap ketikan sah, band jauh tetap 0 dB. */
        klik_tombol(13); /* Kolom Band -> daftar band */
        /* v26: keterangan TextView asli perhentian TalkBack
         * tersendiri SEBELUM kotaknya: terlihat, penting
         * akses, screenReaderFocusable, labelFor menunjuk
         * EditText slot ini, batasnya di atas kotak, dan
         * EditText tanpa contentDescription/hint yang
         * mengganggu pembacaan angka ketikan. */
        if (keterangan_tiruan[0]->visibility != 0 ||
            keterangan_tiruan[0]->penting_akses != 1 ||
            keterangan_tiruan[0]->fokus_pembaca != 1 ||
            keterangan_tiruan[0]->label_untuk !=
                kolom_tiruan[0]->id ||
            keterangan_tiruan[0]->id != 3000 ||
            keterangan_tiruan[0]->y +
                    keterangan_tiruan[0]->tinggi >
                kolom_tiruan[0]->y ||
            kolom_tiruan[0]->keterangan[0] != '\0' ||
            kolom_tiruan[0]->petunjuk[0] != '\0') {
            printf("GAGAL: keterangan band bukan perhentian "
                   "tersendiri (vis=%d penting=%d fokus=%d "
                   "labelFor=%d id=%d batas=%d+%d>%d ket=%s "
                   "hint=%s)\n",
                   keterangan_tiruan[0]->visibility,
                   keterangan_tiruan[0]->penting_akses,
                   keterangan_tiruan[0]->fokus_pembaca,
                   keterangan_tiruan[0]->label_untuk,
                   keterangan_tiruan[0]->id,
                   keterangan_tiruan[0]->y,
                   keterangan_tiruan[0]->tinggi,
                   kolom_tiruan[0]->y,
                   kolom_tiruan[0]->keterangan,
                   kolom_tiruan[0]->petunjuk);
            return 1;
        }
        printf("UJI KETERANGAN TEXTVIEW SEBELUM KOTAK LULUS\n");
        if (kolom_tiruan[0]->visibility != 0 ||
            strcmp(kolom_tiruan[0]->teks, "0") != 0 ||
            strcmp(keterangan_tiruan[0]->teks,
                   "20 Hz : 0 dB") != 0 ||
            kolom_tiruan[0]->input_type != 4098 ||
            kolom_tiruan[0]->ime_options != 6 ||
            kolom_tiruan[0]->pendengar_teks != 1 ||
            kolom_tiruan[0]->pendengar_fokus != 1) {
            printf("GAGAL: EditText band pertama salah (%s %s "
                   "teks=%d fokus=%d)\n",
                   keterangan_tiruan[0]->teks,
                   kolom_tiruan[0]->teks,
                   kolom_tiruan[0]->pendengar_teks,
                   kolom_tiruan[0]->pendengar_fokus);
            return 1;
        }
        ketik_kolom(0, "-"); /* belum lengkap: diam saja */
        ketik_kolom(0, "-6"); /* langsung turun real time */
        if (pengumuman_terakhir[0] != '\0' ||
            strcmp(keterangan_tiruan[0]->teks,
                   "20 Hz : -6 dB") != 0 ||
            eq_gain_terakhir[0] > -3.0) {
            printf("GAGAL: ketik -6 tidak real time (%s %s "
                   "gain=%.2f)\n", pengumuman_terakhir,
                   keterangan_tiruan[0]->teks,
                   eq_gain_terakhir[0]);
            return 1;
        }
        ketik_kolom(0, "6"); /* menjadi +6 dB, langsung naik */
        if (pengumuman_terakhir[0] != '\0' ||
            strcmp(keterangan_tiruan[0]->teks,
                   "20 Hz : 6 dB") != 0) {
            printf("GAGAL: ketik 6 keterangan tetap/diam salah "
                   "(%s|%s)\n", pengumuman_terakhir,
                   keterangan_tiruan[0]->teks);
            return 1;
        }
        printf("satu band +6 dB: preamp=%.2f gain0=%.2f "
               "gain2=%.2f\n",
               input_gain_terakhir, eq_gain_terakhir[0],
               eq_gain_terakhir[2]);
        /* Band tepi: 6 dB dihaluskan tetangga jadi 4,8 dB;
         * band jauh tetap 0, preamp tetap 0. */
        if (input_gain_terakhir != 0.0 ||
            eq_gain_terakhir[0] < 4.6 || eq_gain_terakhir[0] > 5.0 ||
            eq_gain_terakhir[4] != 0.0) {
            printf("GAGAL: naik satu kolom membuat band lain "
                   "pelan\n");
            return 1;
        }
        /* Kotak kosong sementara tidak merusak suara; angka
         * luar rentang saat mengetik tidak diterapkan dan
         * tidak diumumkan berulang; fokus hilang menolaknya
         * dan mengembalikan nilai lama ke kotak. */
        ketik_kolom(0, "");
        if (pengumuman_terakhir[0] != '\0' ||
            eq_gain_terakhir[0] < 4.6) {
            printf("GAGAL: kotak kosong merusak suara\n");
            return 1;
        }
        ketik_kolom(0, "20");
        if (pengumuman_terakhir[0] != '\0' ||
            strcmp(keterangan_tiruan[0]->teks,
                   "20 Hz : 20 dB") != 0 ||
            eq_gain_terakhir[0] < 15.0) {
            printf("GAGAL: 20 dB tidak diterapkan (%s gain=%.2f)\n",
                   keterangan_tiruan[0]->teks,
                   eq_gain_terakhir[0]);
            return 1;
        }
        ketik_kolom(0, "21");
        if (pengumuman_terakhir[0] != '\0' ||
            eq_gain_terakhir[0] < 15.0) {
            printf("GAGAL: 21 saat mengetik ikut diterapkan\n");
            return 1;
        }
        fokus_hilang(0);
        if (strcmp(kolom_tiruan[0]->teks, "20") != 0 ||
            pengumuman_terakhir[0] != '\0') {
            printf("GAGAL: fokus hilang menolak 21 (%s|%s)\n",
                   kolom_tiruan[0]->teks, pengumuman_terakhir);
            return 1;
        }
        isi_angka(0, 0); /* 0 dB datar lagi */
        if (tekan_kembali() != 1) {
            printf("GAGAL: kembali HP dari daftar band\n");
            return 1;
        }
        if (input_gain_terakhir != 0.0) {
            printf("GAGAL: preamp tidak kembali 0 (%.2f)\n",
                   input_gain_terakhir);
            return 1;
        }
        printf("UJI NAIK SATU KOLOM LULUS\n");
        /* Ganti jumlah band saat menyala: notifikasi diperbarui. */
        {
            int notify_sebelum = jumlah_notify;
            klik_tombol(4); /* Jumlah Band -> daftar tegak */
            klik_tombol(6); /* 24 Band di daftar */
            if (jumlah_notify != notify_sebelum + 1 ||
                !mengandung(teks_notifikasi, "24 Band")) {
                printf("GAGAL: notifikasi tidak mengikuti 24 band "
                       "(notify=%d teks=%s)\n", jumlah_notify,
                       teks_notifikasi);
                return 1;
            }
            klik_tombol(4); /* Jumlah Band */
            klik_tombol(5); /* kembali 16 Band */
            if (!mengandung(teks_notifikasi, "16 Band") ||
                !mengandung(teks_notifikasi, "Preset") ||
                !mengandung(teks_notifikasi, "Preset Umum")) {
                printf("GAGAL: notifikasi tidak kembali 16 band\n");
                return 1;
            }
        }
        /* Matikan dari aplikasi: layanan + notifikasi berhenti. */
        {
            int stop_sebelum = jumlah_stop_self;
            int stop_fg_sebelum = jumlah_stop_foreground;
            Java_id_pla_equalizer_PendengarKlik_nativeKlik(
                &env_tiruan, objek_baru("PendengarKlik"),
                tombol_tiruan[0]);
            Java_id_pla_equalizer_LayananEq_nativeEqLayananHancur(
                &env_tiruan, objek_baru("LayananEq"));
            if (strcmp(tombol_tiruan[0]->teks, "Nyalakan") != 0 ||
                jumlah_stop_self != stop_sebelum + 1 ||
                jumlah_stop_foreground != stop_fg_sebelum + 1 ||
                strcmp(judul_notifikasi,
                       "PlaEqualizer mati") != 0 ||
                strcmp(label_aksi_notif, "Nyalakan") != 0 ||
                eksepsi_tiruan != 0) {
                printf("GAGAL: Matikan tidak menghentikan layanan "
                       "latar / notifikasi mati tidak muncul\n");
                return 1;
            }
        }
        printf("UJI LAYANAN LATAR SEKETIKA LULUS\n");
        /* Eksepsi startForegroundService (v13): efek TETAP
         * menyala, diumumkan latar belakang tidak aktif,
         * aplikasi tetap terbuka, tanpa eksepsi tertunda. */
        gagal_kelas = "Context";
        gagal_nama = "startForegroundService";
        pengumuman_terakhir[0] = '\0';
        klik_tombol(0);
        jalankan_tunda();
        gagal_kelas = NULL;
        gagal_nama = NULL;
        if (strcmp(tombol_tiruan[0]->teks, "Matikan") != 0 ||
            eksepsi_tiruan != 0 ||
            !mengandung(pengumuman_terakhir,
                        "latar belakang tidak aktif")) {
            printf("GAGAL: eksepsi layanan Seketika tidak aman "
                   "(teks=%s eksepsi=%d pengumuman=%s)\n",
                   tombol_tiruan[0]->teks, eksepsi_tiruan,
                   pengumuman_terakhir);
            return 1;
        }
        klik_tombol(0); /* Matikan: bersih-bersih */
        if (strcmp(tombol_tiruan[0]->teks, "Nyalakan") != 0) {
            printf("GAGAL: Matikan sesudah fallback latar\n");
            return 1;
        }
        /* Eksepsi startForeground di dalam layanan (v13):
         * layanan berhenti, efek tetap menyala, diumumkan
         * latar belakang tidak aktif, tidak crash. */
        klik_tombol(0);
        jalankan_tunda();
        gagal_kelas = "Service";
        gagal_nama = "startForeground";
        pengumuman_terakhir[0] = '\0';
        Java_id_pla_equalizer_LayananEq_nativeEqLayananMulai(
            &env_tiruan, objek_baru("LayananEq"));
        gagal_kelas = NULL;
        gagal_nama = NULL;
        Java_id_pla_equalizer_LayananEq_nativeEqLayananHancur(
            &env_tiruan, objek_baru("LayananEq"));
        if (strcmp(tombol_tiruan[0]->teks, "Matikan") != 0 ||
            eksepsi_tiruan != 0 ||
            !mengandung(pengumuman_terakhir,
                        "latar belakang tidak aktif")) {
            printf("GAGAL: eksepsi startForeground Seketika tidak "
                   "bersih (teks=%s eksepsi=%d pengumuman=%s)\n",
                   tombol_tiruan[0]->teks, eksepsi_tiruan,
                   pengumuman_terakhir);
            return 1;
        }
        klik_tombol(0); /* Matikan */
        if (strcmp(tombol_tiruan[0]->teks, "Nyalakan") != 0) {
            printf("GAGAL: Matikan sesudah startForeground gagal\n");
            return 1;
        }
        /* Layanan dihentikan sistem saat menyala (v13): efek
         * tetap menyala selama proses hidup, diumumkan latar
         * belakang tidak aktif; pengguna tetap bisa Matikan. */
        klik_tombol(0);
        jalankan_tunda();
        Java_id_pla_equalizer_LayananEq_nativeEqLayananMulai(
            &env_tiruan, objek_baru("LayananEq"));
        if (strcmp(tombol_tiruan[0]->teks, "Matikan") != 0) {
            printf("GAGAL: Seketika tidak menyala sebelum layanan "
                   "dihentikan sistem\n");
            return 1;
        }
        pengumuman_terakhir[0] = '\0';
        Java_id_pla_equalizer_LayananEq_nativeEqLayananHancur(
            &env_tiruan, objek_baru("LayananEq"));
        if (strcmp(tombol_tiruan[0]->teks, "Matikan") != 0 ||
            eksepsi_tiruan != 0 ||
            !mengandung(pengumuman_terakhir,
                        "latar belakang tidak aktif")) {
            printf("GAGAL: sesudah layanan dihentikan sistem "
                   "(teks=%s pengumuman=%s)\n",
                   tombol_tiruan[0]->teks, pengumuman_terakhir);
            return 1;
        }
        klik_tombol(0); /* Matikan */
        printf("UJI EKSEPSI + LAYANAN DIHENTIKAN SISTEM LULUS\n");
        /* Matriks eksepsi v13 di tiap langkah notifikasi/
         * layanan: kanal, PendingIntent, builder, ikon, build.
         * Semua berakhir efek menyala (dengan atau tanpa latar
         * belakang), tanpa eksepsi tertunda, bisa dimatikan. */
        {
            static const char *kasus[][2] = {
                {"NotificationManager", "createNotificationChannel"},
                {"PendingIntent", "getActivity"},
                {"Notification$Builder", "<init>"},
                {"Notification$Builder", "setSmallIcon"},
                {"Notification$Builder", "build"},
                {"Intent", "addFlags"},
            };
            int k;
            for (k = 0; k < 6; k++) {
                gagal_kelas = kasus[k][0];
                gagal_nama = kasus[k][1];
                pengumuman_terakhir[0] = '\0';
                klik_tombol(0);
                jalankan_tunda();
                Java_id_pla_equalizer_LayananEq_nativeEqLayananMulai(
                    &env_tiruan, objek_baru("LayananEq"));
                gagal_kelas = NULL;
                gagal_nama = NULL;
                if (strcmp(tombol_tiruan[0]->teks, "Matikan") != 0 ||
                    eksepsi_tiruan != 0) {
                    printf("GAGAL: eksepsi %s.%s tidak aman "
                           "(teks=%s eksepsi=%d pengumuman=%s)\n",
                           kasus[k][0], kasus[k][1],
                           tombol_tiruan[0]->teks, eksepsi_tiruan,
                           pengumuman_terakhir);
                    return 1;
                }
                klik_tombol(0); /* Matikan */
                Java_id_pla_equalizer_LayananEq_nativeEqLayananHancur(
                    &env_tiruan, objek_baru("LayananEq"));
                if (strcmp(tombol_tiruan[0]->teks,
                           "Nyalakan") != 0 ||
                    eksepsi_tiruan != 0) {
                    printf("GAGAL: bersih-bersih kasus %s.%s\n",
                           kasus[k][0], kasus[k][1]);
                    return 1;
                }
            }
            printf("UJI MATRIKS EKSEPSI NOTIFIKASI/LAYANAN LULUS\n");
        }
        /* Eksepsi membuat efek (DynamicsProcessing <init>):
         * gagal diumumkan, status mati jujur, tidak crash. */
        gagal_kelas = "DynamicsProcessing";
        gagal_nama = "<init>";
        pengumuman_terakhir[0] = '\0';
        klik_tombol(0);
        gagal_kelas = NULL;
        gagal_nama = NULL;
        if (strcmp(tombol_tiruan[0]->teks, "Nyalakan") != 0 ||
            eksepsi_tiruan != 0 ||
            !mengandung(pengumuman_terakhir,
                        "Gagal menyalakan Seketika")) {
            printf("GAGAL: eksepsi efek tidak jujur (teks=%s "
                   "pengumuman=%s)\n", tombol_tiruan[0]->teks,
                   pengumuman_terakhir);
            return 1;
        }
        printf("UJI EKSEPSI EFEK SEKETIKA LULUS\n");
        /* Kolom band sungguhan EditText (v22): daftar tegak
         * label frekuensi+nilai, geser langsung, tanpa panel. */
        klik_tombol(13); /* Kolom Band */
        if (kolom_tiruan[0]->visibility != 0 ||
            !mengandung(keterangan_tiruan[0]->teks, "20 Hz") ||
            mengandung(tombol_tiruan[0]->teks, "Tambah")) {
            printf("GAGAL: daftar kolom band salah (%s|%s)\n",
                   keterangan_tiruan[0]->teks,
                   tombol_tiruan[0]->teks);
            return 1;
        }
        isi_angka(0, 6);
        if (pengumuman_terakhir[0] != '\0' ||
            strcmp(kolom_tiruan[0]->teks, "6") != 0 ||
            strcmp(keterangan_tiruan[0]->teks,
                   "20 Hz : 6 dB") != 0) {
            printf("GAGAL: kolom band 6 dB (%s|%s)\n",
                   pengumuman_terakhir,
                   keterangan_tiruan[0]->teks);
            return 1;
        }
        isi_angka(0, 20);
        if (strcmp(keterangan_tiruan[0]->teks,
                   "20 Hz : 20 dB") != 0) {
            printf("GAGAL: kolom band 20 dB (%s)\n",
                   keterangan_tiruan[0]->teks);
            return 1;
        }
        /* Luar rentang ditolak: kotak kembali nilai lama. */
        isi_angka(0, 21);
        if (strcmp(kolom_tiruan[0]->teks, "20") != 0 ||
            pengumuman_terakhir[0] != '\0') {
            printf("GAGAL: penolakan luar rentang (%s|%s)\n",
                   kolom_tiruan[0]->teks, pengumuman_terakhir);
            return 1;
        }
        if (tekan_kembali() != 1 ||
            !mengandung(pengumuman_terakhir, "Layar utama")) {
            printf("GAGAL: kembali HP daftar band ke utama (%s)\n",
                   pengumuman_terakhir);
            return 1;
        }
        printf("UJI KOLOM ISIAN ANGKA BAND LULUS\n");
        /* Daftar jumlah band tegak v15. */
        if (!mengandung(tombol_tiruan[2]->teks, "Preset") ||
            !mengandung(tombol_tiruan[4]->teks, "Jumlah Band")) {
            printf("GAGAL: tombol daftar awal salah (%s|%s)\n",
                   tombol_tiruan[2]->teks, tombol_tiruan[4]->teks);
            return 1;
        }
        klik_tombol(4); /* Jumlah Band -> daftar */
        if (strcmp(tombol_tiruan[0]->teks, "4 Band") != 0 ||
            strcmp(tombol_tiruan[1]->teks, "6 Band") != 0 ||
            strcmp(tombol_tiruan[2]->teks, "8 Band") != 0 ||
            strcmp(tombol_tiruan[3]->teks, "10 Band") != 0 ||
            strcmp(tombol_tiruan[4]->teks, "12 Band") != 0 ||
            strcmp(tombol_tiruan[5]->teks, "16 Band, terpilih") != 0 ||
            strcmp(tombol_tiruan[7]->teks, "32 Band") != 0 ||
            strcmp(tombol_tiruan[8]->teks, "48 Band") != 0 ||
            strcmp(tombol_tiruan[9]->teks, "64 Band, lengkap") != 0 ||
            tombol_tiruan[10]->visibility != 8) {
            printf("GAGAL: daftar band tegak salah (%s|%s|%s|%s)\n",
                   tombol_tiruan[0]->teks, tombol_tiruan[1]->teks,
                   tombol_tiruan[2]->teks, tombol_tiruan[3]->teks);
            return 1;
        }
        klik_tombol(9); /* 64 Band */
        if (!mengandung(pengumuman_terakhir, "64 band dipilih")) {
            printf("GAGAL: pilihan 64 Band (%s)\n",
                   pengumuman_terakhir);
            return 1;
        }
        klik_tombol(4); klik_tombol(8); /* 48 Band */
        if (!mengandung(pengumuman_terakhir, "48 band dipilih")) {
            printf("GAGAL: pilihan 48 Band (%s)\n",
                   pengumuman_terakhir);
            return 1;
        }
        klik_tombol(4); klik_tombol(7); /* 32 Band */
        for (i = 0; i < 14; i++)
            if (tombol_tiruan[i]->visibility != 0) {
                printf("GAGAL: 32 Band menu %d harus terlihat\n", i);
                return 1;
            }
        if (!mengandung(tombol_tiruan[13]->teks, "Kolom Band") ||
            !mengandung(pengumuman_terakhir, "32 band dipilih")) {
            printf("GAGAL: pilihan 32 Band tidak benar (%s %s)\n",
                   tombol_tiruan[11]->teks, pengumuman_terakhir);
            return 1;
        }
        klik_tombol(4); klik_tombol(4); /* daftar -> 12 Band */
        for (i = 0; i < 15; i++)
            if (tombol_tiruan[i]->visibility != 0) {
                printf("GAGAL: 12 Band menu %d harus terlihat\n", i);
                return 1;
            }
        for (i = 15; i < 64; i++)
            if (tombol_tiruan[i]->visibility != 8) {
                printf("GAGAL: 12 Band sisa %d harus GONE\n", i);
                return 1;
            }
        if (!mengandung(pengumuman_terakhir, "12 band dipilih")) {
            printf("GAGAL: pilihan 12 Band tidak diumumkan (%s)\n",
                   pengumuman_terakhir);
            return 1;
        }
        klik_tombol(4); klik_tombol(5); /* kembali 16 Band */
        printf("UJI DAFTAR BAND LULUS\n");
        /* Daftar preset tegak berkelompok: Umum/Dangdut/
         * Koplo/DJ/Pop/Slow Rock/Hip Hop/Akustik 1-100. */
        klik_tombol(2); /* Preset -> kelompok preset */
        if (strcmp(tombol_tiruan[0]->teks,
                   "Preset Umum, 1 sampai 100, terpilih") != 0 ||
            strcmp(tombol_tiruan[1]->teks,
                   "Preset Dangdut, 1 sampai 100") != 0 ||
            strcmp(tombol_tiruan[2]->teks,
                   "Preset Koplo, 1 sampai 100") != 0 ||
            strcmp(tombol_tiruan[3]->teks,
                   "Preset DJ, 1 sampai 100") != 0 ||
            strcmp(tombol_tiruan[4]->teks,
                   "Preset Pop, 1 sampai 100") != 0 ||
            strcmp(tombol_tiruan[5]->teks,
                   "Preset Slow Rock, 1 sampai 100") != 0 ||
            strcmp(tombol_tiruan[6]->teks,
                   "Preset Hip Hop, 1 sampai 100") != 0 ||
            strcmp(tombol_tiruan[7]->teks,
                   "Preset Akustik, 1 sampai 100") != 0 ||
            strcmp(tombol_tiruan[8]->teks,
                   "Preset Sound Horeg, 1 sampai 100") != 0 ||
            strcmp(tombol_tiruan[9]->teks,
                   "Preset Nrotok Mudee Mulup, 1 sampai 100") != 0 ||
            tombol_tiruan[10]->visibility != 8) {
            printf("GAGAL: kelompok preset salah (%s|%s|%s)\n",
                   tombol_tiruan[0]->teks, tombol_tiruan[1]->teks,
                   tombol_tiruan[2]->teks);
            return 1;
        }
        klik_tombol(0); /* Preset Umum -> daftar tegak */
        if (strcmp(tombol_tiruan[0]->teks, "Datar, terpilih") != 0 ||
            strcmp(tombol_tiruan[1]->teks, "Bass Analog") != 0 ||
            strcmp(tombol_tiruan[4]->teks, "Dangdut") != 0 ||
            strcmp(tombol_tiruan[5]->teks, "Koplo") != 0 ||
            strcmp(tombol_tiruan[10]->teks,
                   "Preset Berikutnya") != 0 ||
            tombol_tiruan[11]->visibility != 8) {
            printf("GAGAL: daftar preset tegak salah (%s|%s|%s|%s)\n",
                   tombol_tiruan[0]->teks, tombol_tiruan[1]->teks,
                   tombol_tiruan[4]->teks, tombol_tiruan[10]->teks);
            return 1;
        }
        klik_tombol(10); /* halaman preset 11-20 */
        if (strcmp(tombol_tiruan[0]->teks, "Film") != 0 ||
            strcmp(tombol_tiruan[2]->teks, "Campursari") != 0) {
            printf("GAGAL: halaman preset kedua (%s|%s)\n",
                   tombol_tiruan[0]->teks, tombol_tiruan[2]->teks);
            return 1;
        }
        if (tekan_kembali() != 1) return 1; /* ke kelompok */
        klik_tombol(1); /* Preset Dangdut */
        if (strcmp(tombol_tiruan[0]->teks,
                   "Dangdut Bulat 1") != 0 ||
            strcmp(tombol_tiruan[5]->teks,
                   "Dangdut Lembut 1") != 0) {
            printf("GAGAL: daftar Dangdut (%s|%s)\n",
                   tombol_tiruan[0]->teks, tombol_tiruan[5]->teks);
            return 1;
        }
        if (tekan_kembali() != 1) return 1; /* ke kelompok */
        klik_tombol(2); /* Preset Koplo */
        if (strcmp(tombol_tiruan[0]->teks,
                   "Koplo Kendang 1") != 0 ||
            strcmp(tombol_tiruan[5]->teks,
                   "Koplo Tak 1") != 0) {
            printf("GAGAL: daftar Koplo (%s|%s)\n",
                   tombol_tiruan[0]->teks, tombol_tiruan[5]->teks);
            return 1;
        }
        if (tekan_kembali() != 1) return 1; /* ke kelompok */
        klik_tombol(3); /* Preset DJ */
        if (strcmp(tombol_tiruan[0]->teks,
                   "DJ Bass Dalam 1") != 0 ||
            strcmp(tombol_tiruan[5]->teks, "DJ Kick 1") != 0) {
            printf("GAGAL: daftar DJ (%s|%s)\n",
                   tombol_tiruan[0]->teks, tombol_tiruan[5]->teks);
            return 1;
        }
        if (tekan_kembali() != 1) return 1; /* ke kelompok */
        if (tekan_kembali() != 1 ||
            !mengandung(pengumuman_terakhir, "Layar utama") ||
            !mengandung(tombol_tiruan[2]->teks, "Preset")) {
            printf("GAGAL: kembali HP kelompok preset ke "
                   "utama (%s)\n", pengumuman_terakhir);
            return 1;
        }
        klik_tombol(2); klik_tombol(0); klik_tombol(1);
        /* Preset -> Umum -> Bass Analog */
        if (!mengandung(pengumuman_terakhir, "Preset Bass Analog dipilih") ||
            !mengandung(tombol_tiruan[13]->teks, "Kolom Band")) {
            printf("GAGAL: preset Bass Analog tidak tercermin (%s)\n",
                   pengumuman_terakhir);
            return 1;
        }
        printf("UJI DAFTAR 1000 PRESET BERKELOMPOK + KEMBALI HP "
               "LULUS\n");
        /* Preset Akustik menyalakan Gema global Android
         * sesi 0 dengan setelan mixer digital kita (v38). */
        {
            int gema_sebelum = jumlah_gema_dibuat;
            klik_tombol(2); klik_tombol(7); klik_tombol(0);
            if (!mengandung(pengumuman_terakhir,
                            "Preset Akustik Jernih 1 dipilih") ||
                !mengandung(tombol_tiruan[11]->teks, "Gema") ||
                tombol_tiruan[11]->visibility != 0 ||
                jumlah_gema_dibuat < gema_sebelum + 1 ||
                gema_prioritas_terakhir != 1000 ||
                (gema_sesi_terakhir != 0 && gema_sesi_terakhir != 123) ||
                gema_decay_terakhir != 1) {
                printf("GAGAL: preset Akustik / Gema global "
                       "(%s|%s dibuat=%d sesi=%d decay=%d "
                       "room=%d reverb=%d refl=%d)\n",
                       pengumuman_terakhir, tombol_tiruan[9]->teks,
                       jumlah_gema_dibuat, gema_sesi_terakhir,
                       gema_decay_terakhir, gema_room_terakhir,
                       gema_reverb_terakhir,
                       gema_reflections_terakhir);
                return 1;
            }
            /* Menu Gema: nyala, waktu/campuran kolom real time. */
            klik_tombol(11);
            if (!mengandung(tombol_tiruan[0]->teks, "Gema Nyala") ||
                strcmp(keterangan_tiruan[1]->teks,
                       "Waktu Gema 150 ms") != 0 ||
                strcmp(keterangan_tiruan[2]->teks,
                       "Campuran Gema 35%") != 0 ||
                !mengandung(tombol_tiruan[3]->teks,
                            "Gema aktif")) {
                printf("GAGAL: menu Gema (%s|%s|%s)\n",
                       tombol_tiruan[0]->teks,
                       keterangan_tiruan[1]->teks,
                       keterangan_tiruan[2]->teks);
                return 1;
            }
            isi_angka(1, 200);
            isi_angka(2, 50);
            if (gema_decay_terakhir != 1 ||
                strcmp(keterangan_tiruan[1]->teks,
                       "Waktu Gema 200 ms") != 0 ||
                strcmp(keterangan_tiruan[2]->teks,
                       "Campuran Gema 50%") != 0) {
                printf("GAGAL: kolom Gema real time "
                       "(decay=%d room=%d)\n",
                       gema_decay_terakhir, gema_room_terakhir);
                return 1;
            }
            klik_tombol(0); /* Gema mati */
            if (!mengandung(tombol_tiruan[0]->teks, "Gema Mati"))
                return 1;
            if (tekan_kembali() != 1) return 1;
        }
        printf("UJI PRESET AKUSTIK + GEMA GLOBAL LULUS\n");
        if (strcmp(tombol_tiruan[0]->teks, "Matikan") == 0)
            klik_tombol(0);
        klik_tombol(0); /* Seketika menyala untuk uji gain */
        jalankan_tunda();
        /* Crossover 4-Way pola acuan bos (v22): tiap jalur
         * keterangan, Frekuensi, Volume berurutan; kemiringan
         * sesudahnya. Mixer/Kompresor/Potong tidak di sini. */
        klik_tombol(5); /* Crossover -> Channel A/B */
        if (strcmp(tombol_tiruan[0]->teks, "Channel A") != 0 ||
            strcmp(tombol_tiruan[1]->teks, "Channel B") != 0) {
            printf("GAGAL: daftar Channel A/B (%s|%s)\n",
                   tombol_tiruan[0]->teks,
                   tombol_tiruan[1]->teks);
            return 1;
        }
        klik_tombol(0); /* Channel A */
        {
            /* Persis foto acuan: Frekuensi 0 persen (= Hz awal
             * rentang) dan Volume 0 semuanya; label jelas
             * nama + persen/Hz atau rentang + nilai sekarang.
             * Judul jalur bukan perhentian TalkBack. */
            static const char *label_acuan[9] = {
                "Channel A Frekuensi 1W Subwoofer 0%, 20 Hz",
                "Channel A Volume 1W Subwoofer 0%",
                "Channel A Frekuensi 2W Bass 0%, 80 Hz",
                "Channel A Volume 2W Bass 0%",
                "Channel A Frekuensi 3W Menengah 0%, 300 Hz",
                "Channel A Volume 3W Menengah 0%",
                "Channel A Frekuensi 4W Tinggi 0%, 5000 Hz",
                "Channel A Volume 4W Tinggi 0%",
                "Channel A Potongan 12 dB, umum, tercentang"
            };
            int m;
            for (m = 0; m < 9; m++) {
                int kolom = m < 8;
                const char *label_slot = kolom
                    ? keterangan_tiruan[m]->teks
                    : tombol_tiruan[m]->teks;
                int vis = kolom ? kolom_tiruan[m]->visibility
                                : tombol_tiruan[m]->visibility;
                if (!mengandung(label_slot, label_acuan[m]) ||
                    vis != 0 ||
                    (kolom && strcmp(kolom_tiruan[m]->teks,
                                     "0") != 0) ||
                    (kolom &&
                     (keterangan_tiruan[m]->visibility != 0 ||
                      keterangan_tiruan[m]->penting_akses != 1 ||
                      keterangan_tiruan[m]->fokus_pembaca != 1 ||
                      keterangan_tiruan[m]->label_untuk !=
                          kolom_tiruan[m]->id ||
                      keterangan_tiruan[m]->y +
                              keterangan_tiruan[m]->tinggi >
                          kolom_tiruan[m]->y ||
                      (m > 0 && keterangan_tiruan[m]->y + 1 <
                           kolom_tiruan[m - 1]->y +
                               kolom_tiruan[m - 1]->tinggi))) ||
                    mengandung(label_slot, "Mixer") ||
                    mengandung(label_slot, "Kompresor")) {
                    printf("GAGAL: urutan Crossover 4-Way "
                           "baris %d (%s vis=%d teks=%s "
                           "ketvis=%d penting=%d fokus=%d "
                           "labelFor=%d kolId=%d ketY=%d+%d "
                           "kolY=%d+%d ketSblY=%d)\n", m,
                           label_slot, vis,
                           kolom ? kolom_tiruan[m]->teks : "-",
                           kolom ? keterangan_tiruan[m]->visibility : -1,
                           kolom ? keterangan_tiruan[m]->penting_akses : -1,
                           kolom ? keterangan_tiruan[m]->fokus_pembaca : -1,
                           kolom ? keterangan_tiruan[m]->label_untuk : -1,
                           kolom ? kolom_tiruan[m]->id : -1,
                           kolom ? keterangan_tiruan[m]->y : -1,
                           kolom ? keterangan_tiruan[m]->tinggi : -1,
                           kolom ? kolom_tiruan[m]->y : -1,
                           kolom ? kolom_tiruan[m]->tinggi : -1,
                           (kolom && m > 0) ? kolom_tiruan[m-1]->y +
                               kolom_tiruan[m-1]->tinggi : -1);
                    return 1;
                }
            }
            if (tombol_tiruan[9]->visibility != 8 ||
                keterangan_tiruan[8]->visibility != 8 ||
                keterangan_tiruan[9]->visibility != 8 ||
                kolom_tiruan[9]->visibility != 8) {
                printf("GAGAL: layar Crossover kelebihan baris\n");
                return 1;
            }
        }
        /* Persis gambar bos: ketik Frekuensi 1W 40 ->
         * keterangan tetap "40%, 42 Hz"; Volume 95 ->
         * "Channel A Volume 1W Subwoofer 95%", real time. */
        ketik_kolom(0, "40");
        if (strcmp(keterangan_tiruan[0]->teks,
                   "Channel A Frekuensi 1W Subwoofer 40%, 42 Hz") != 0 ||
            pengumuman_terakhir[0] != '\0') {
            printf("GAGAL: keterangan Frekuensi 40%% (%s|%s)\n",
                   keterangan_tiruan[0]->teks,
                   pengumuman_terakhir);
            return 1;
        }
        ketik_kolom(1, "95");
        if (strcmp(keterangan_tiruan[1]->teks,
                   "Channel A Volume 1W Subwoofer 95%") != 0 ||
            pengumuman_terakhir[0] != '\0') {
            printf("GAGAL: keterangan Volume 95%% (%s|%s)\n",
                   keterangan_tiruan[1]->teks,
                   pengumuman_terakhir);
            return 1;
        }
        ketik_kolom(0, "0");
        ketik_kolom(1, "0");
        klik_tombol(8); /* Potongan -> daftar kemiringan */
        if (!mengandung(tombol_tiruan[0]->teks,
                        "Potongan 6 dB, lembut, "
                        "tidak dicentang") ||
            !mengandung(tombol_tiruan[1]->teks,
                        "Potongan 12 dB, umum, "
                        "tercentang") ||
            !mengandung(tombol_tiruan[2]->teks,
                        "Potongan 24 dB, profesional, "
                        "tidak dicentang")) {
            printf("GAGAL: daftar kemiringan salah (%s|%s|%s)\n",
                   tombol_tiruan[0]->teks, tombol_tiruan[1]->teks,
                   tombol_tiruan[2]->teks);
            return 1;
        }
        klik_tombol(2); /* 24 dB -> kembali crossover */
        /* Frekuensi 1W diketik 5 persen = 23 Hz, langsung
         * real time, titik MBC ikut berubah. */
        ketik_kolom(0, "5");
        if (pengumuman_terakhir[0] != '\0' ||
            strcmp(keterangan_tiruan[0]->teks,
                   "Channel A Frekuensi 1W Subwoofer 5%, 23 Hz") != 0 ||
            strcmp(kolom_tiruan[0]->teks, "5") != 0) {
            printf("GAGAL: Frekuensi 1W tidak real time (%s)\n",
                   pengumuman_terakhir);
            return 1;
        }
        ketik_kolom(0, "0");
        if (strcmp(keterangan_tiruan[0]->teks,
                   "Channel A Frekuensi 1W Subwoofer 0%, 20 Hz") != 0) {
            printf("GAGAL: label Frekuensi 1W 0%% (%s)\n",
                   keterangan_tiruan[0]->teks);
            return 1;
        }
        /* Volume 1W mulai 0, diketik naik per ketikan:
         * 1 -> 15 -> 150 langsung menambah besar real time,
         * jalur lain tetap, preamp tidak turun (tidak pelan).
         * Kemiringan kembali 12 dB agar gain persis. */
        klik_tombol(8); klik_tombol(1);
        ketik_kolom(1, "1");
        ketik_kolom(1, "15");
        ketik_kolom(1, "150");
        if (pengumuman_terakhir[0] != '\0' ||
            strcmp(keterangan_tiruan[1]->teks,
                   "Channel A Volume 1W Subwoofer 150%") != 0 ||
            strcmp(kolom_tiruan[1]->teks, "150") != 0 ||
            kolom_tiruan[1]->input_type != 2 ||
            mbc_post_terakhir[0][0] < 4.4 ||
            mbc_post_terakhir[0][1] != 0.0 ||
            mbc_post_terakhir[1][0] != 0.0 ||
            input_gain_terakhir != 0.0) {
            printf("GAGAL: Volume 150 tidak naik real time / "
                   "lain turun (%s post=%.2f/%.2f "
                   "preamp=%.2f)\n",
                   pengumuman_terakhir, mbc_post_terakhir[0][0],
                   mbc_post_terakhir[1][0], input_gain_terakhir);
            return 1;
        }
        ketik_kolom(1, "200");
        if (mbc_post_terakhir[0][0] < 5.9 ||
            mbc_post_terakhir[1][0] != 0.0 ||
            input_gain_terakhir != 0.0) {
            printf("GAGAL: Volume 200 tidak naik penuh\n");
            return 1;
        }
        isi_angka(1, 201);
        if (strcmp(kolom_tiruan[1]->teks, "200") != 0 ||
            pengumuman_terakhir[0] != '\0') {
            printf("GAGAL: Volume 201 harus ditolak (%s|%s)\n",
                   kolom_tiruan[1]->teks, pengumuman_terakhir);
            return 1;
        }
        isi_angka(1, 0); /* kembali 0 seperti foto */
        printf("UJI VOLUME CROSSOVER DARI 0 NAIK REAL TIME "
               "LULUS\n");
        /* Channel B sendiri: B naik, A tetap; A naik B tetap
         * sudah terbukti di atas (post B 0 saat A 150/200). */
        if (tekan_kembali() != 1 ||
            !mengandung(pengumuman_terakhir, "Channel A")) {
            printf("GAGAL: kembali A ke daftar channel\n");
            return 1;
        }
        klik_tombol(1); /* Channel B */
        if (strcmp(keterangan_tiruan[0]->teks,
                   "Channel B Frekuensi 1W Subwoofer 0%, 20 Hz")
                != 0 ||
            strcmp(keterangan_tiruan[1]->teks,
                   "Channel B Volume 1W Subwoofer 0%") != 0) {
            printf("GAGAL: layar Channel B (%s|%s)\n",
                   keterangan_tiruan[0]->teks,
                   keterangan_tiruan[1]->teks);
            return 1;
        }
        ketik_kolom(1, "150");
        if (mbc_post_terakhir[1][0] < 4.4 ||
            mbc_post_terakhir[0][0] != 0.0) {
            printf("GAGAL: Channel B naik A ikut "
                   "(A=%.2f B=%.2f)\n",
                   mbc_post_terakhir[0][0],
                   mbc_post_terakhir[1][0]);
            return 1;
        }
        isi_angka(1, 0);
        printf("UJI CROSSOVER CHANNEL A B TERPISAH LULUS\n");
        if (tekan_kembali() != 1 ||
            !mengandung(pengumuman_terakhir, "Channel A") ||
            tekan_kembali() != 1 ||
            !mengandung(pengumuman_terakhir, "Layar utama")) {
            printf("GAGAL: kembali HP Crossover ke utama (%s)\n",
                   pengumuman_terakhir);
            return 1;
        }
        printf("UJI CROSSOVER 4-WAY ACUAN BOS LULUS\n");
        /* Potong Frekuensi menu sendiri dari menu utama. */
        klik_tombol(8);
        if (strcmp(keterangan_tiruan[0]->teks,
                   "Potong Bawah 20 Hz") != 0 ||
            strcmp(keterangan_tiruan[1]->teks,
                   "Potong Atas 0 kHz") != 0) {
            printf("GAGAL: kolom potong salah (%s|%s)\n",
                   keterangan_tiruan[0]->teks,
                   keterangan_tiruan[1]->teks);
            return 1;
        }
        isi_angka(0, 40); /* Bawah 40 Hz */
        isi_angka(1, 16); /* Atas 16 kHz */
        if (strcmp(keterangan_tiruan[0]->teks,
                   "Potong Bawah 40 Hz") != 0 ||
            strcmp(keterangan_tiruan[1]->teks,
                   "Potong Atas 16 kHz") != 0) {
            printf("GAGAL: keterangan potong berubah (%s|%s)\n",
                   keterangan_tiruan[0]->teks,
                   keterangan_tiruan[1]->teks);
            return 1;
        }
        if (tekan_kembali() != 1) return 1;
        /* Kompresor Analog menu sendiri. */
        klik_tombol(6);
        if (!mengandung(tombol_tiruan[0]->teks,
                        "Kompresor Nyala, tercentang") ||
            strcmp(keterangan_tiruan[1]->teks,
                   "Ambang -18 dB") != 0 ||
            strcmp(keterangan_tiruan[2]->teks,
                   "Rasio 2 banding 1") != 0) {
            printf("GAGAL: menu kompresor salah (%s|%s)\n",
                   tombol_tiruan[0]->teks,
                   keterangan_tiruan[2]->teks);
            return 1;
        }
        if (tekan_kembali() != 1 ||
            !mengandung(pengumuman_terakhir, "Layar utama"))
            return 1;
        /* Mixer: Channel Kiri/Kanan menu sendiri (v28). */
        klik_tombol(7);
        if (strcmp(tombol_tiruan[0]->teks, "Channel Kiri") != 0 ||
            strcmp(tombol_tiruan[1]->teks, "Channel Kanan") != 0 ||
            !mengandung(tombol_tiruan[2]->teks,
                        "Keseimbangan Tengah, tercentang")) {
            printf("GAGAL: menu mixer salah (%s|%s)\n",
                   tombol_tiruan[0]->teks,
                   tombol_tiruan[2]->teks);
            return 1;
        }
        klik_tombol(0); /* Channel Kiri */
        if (strcmp(keterangan_tiruan[0]->teks,
                   "Volume Kiri 100%") != 0 ||
            strcmp(kolom_tiruan[0]->teks, "100") != 0 ||
            strcmp(keterangan_tiruan[1]->teks,
                   "Low Channel Kiri 50") != 0 ||
            strcmp(keterangan_tiruan[2]->teks,
                   "Mid Channel Kiri 50") != 0 ||
            strcmp(keterangan_tiruan[3]->teks,
                   "High Channel Kiri 50") != 0 ||
            !mengandung(tombol_tiruan[4]->teks,
                        "Tambah Equalizer")) {
            printf("GAGAL: menu channel kiri salah (%s|%s|%s)\n",
                   keterangan_tiruan[0]->teks,
                   keterangan_tiruan[1]->teks,
                   tombol_tiruan[4]->teks);
            return 1;
        }
        /* Low kiri 100: gain band bawah kiri naik, kanan
         * tidak ikut (hanya channel itu). */
        isi_angka(1, 100);
        if (strcmp(keterangan_tiruan[1]->teks,
                   "Low Channel Kiri 100") != 0 ||
            eq_gain_terakhir[0] - eq_gain_terakhir[1] < 3.0) {
            printf("GAGAL: Low Channel Kiri (%s gain=%.2f/%.2f)\n",
                   keterangan_tiruan[1]->teks,
                   eq_gain_terakhir[0], eq_gain_terakhir[1]);
            return 1;
        }
        isi_angka(1, 50);
        isi_angka(0, 150); /* Volume Kiri 100 -> 150 */
        if (pengumuman_terakhir[0] != '\0' ||
            strcmp(keterangan_tiruan[0]->teks,
                   "Volume Kiri 150%") != 0 ||
            input_gain_kanal[0] < 2.9 ||
            input_gain_kanal[1] != 0.0) {
            printf("GAGAL: Volume Kiri 150 (%s gain=%.2f/%.2f)\n",
                   pengumuman_terakhir, input_gain_kanal[0],
                   input_gain_kanal[1]);
            return 1;
        }
        isi_angka(0, 200);
        if (input_gain_kanal[0] < 5.9 ||
            input_gain_kanal[1] != 0.0) {
            printf("GAGAL: Volume Kiri 200 tidak naik\n");
            return 1;
        }
        isi_angka(0, 201);
        if (strcmp(kolom_tiruan[0]->teks, "200") != 0 ||
            pengumuman_terakhir[0] != '\0') {
            printf("GAGAL: Volume Kiri 201 ditolak\n");
            return 1;
        }
        isi_angka(0, 100);
        printf("UJI VOLUME MIXER NAIK TANPA PREAMP TURUN LULUS\n");
        /* Tambah Equalizer kiri: pilih jumlah band dulu,
           baru EQ channel muncul dan bisa dikontrol. */
        klik_tombol(4); /* Tambah Equalizer */
        if (strcmp(tombol_tiruan[0]->teks, "4 Band") != 0 ||
            strcmp(tombol_tiruan[9]->teks, "64 Band, lengkap") != 0) {
            printf("GAGAL: pilih band channel kiri dulu (%s|%s)\n",
                   tombol_tiruan[0]->teks, tombol_tiruan[9]->teks);
            return 1;
        }
        klik_tombol(1); /* 6 Band */
        if (!mengandung(tombol_tiruan[4]->teks,
                        "Hapus Equalizer") ||
            !mengandung(tombol_tiruan[5]->teks,
                        "Jumlah Band Equalizer") ||
            strcmp(keterangan_tiruan[6]->teks,
                   "Kiri 20 Hz : 0 dB") != 0) {
            printf("GAGAL: EQ channel kiri tidak tampil (%s|%s)\n",
                   tombol_tiruan[4]->teks,
                   keterangan_tiruan[6]->teks);
            return 1;
        }
        isi_angka(6, 6); /* Kiri 20 Hz +6 dB */
        if (pengumuman_terakhir[0] != '\0' ||
            strcmp(keterangan_tiruan[6]->teks,
                   "Kiri 20 Hz : 6 dB") != 0 ||
            eq_gain_terakhir[0] - eq_gain_terakhir[1] < 5.9 ||
            eq_gain_terakhir[0] - eq_gain_terakhir[1] > 6.1) {
            printf("GAGAL: EQ kiri Seketika (%s gain=%.2f/%.2f)\n",
                   keterangan_tiruan[2]->teks,
                   eq_gain_terakhir[0], eq_gain_terakhir[1]);
            return 1;
        }
        isi_angka(6, 0);
        if (tekan_kembali() != 1 ||
            !mengandung(pengumuman_terakhir, "Mixer")) return 1;
        klik_tombol(1); /* Channel Kanan */
        if (strcmp(keterangan_tiruan[0]->teks,
                   "Volume Kanan 100%") != 0 ||
            strcmp(keterangan_tiruan[1]->teks,
                   "Low Channel Kanan 50") != 0 ||
            strcmp(keterangan_tiruan[2]->teks,
                   "Mid Channel Kanan 50") != 0 ||
            strcmp(keterangan_tiruan[3]->teks,
                   "High Channel Kanan 50") != 0 ||
            !mengandung(tombol_tiruan[4]->teks,
                        "Tambah Equalizer")) {
            printf("GAGAL: menu channel kanan salah (%s|%s)\n",
                   keterangan_tiruan[0]->teks,
                   tombol_tiruan[4]->teks);
            return 1;
        }
        /* Low kanan 100: kanan naik, kiri tetap (v41). */
        isi_angka(1, 100);
        if (strcmp(keterangan_tiruan[1]->teks,
                   "Low Channel Kanan 100") != 0 ||
            eq_gain_terakhir[1] - eq_gain_terakhir[0] < 3.0 ||
            jumlah_set_band_per_kanal <= 0 ||
            jumlah_metode_band_salah != 0) {
            printf("GAGAL: Low Channel Kanan (%s gain=%.2f/%.2f "
                   "perkanal=%d salah=%d)\n",
                   keterangan_tiruan[1]->teks,
                   eq_gain_terakhir[0], eq_gain_terakhir[1],
                   jumlah_set_band_per_kanal,
                   jumlah_metode_band_salah);
            return 1;
        }
        isi_angka(1, 50);
        printf("UJI LOW MID HIGH PER CHANNEL TERPISAH LULUS\n");
        printf("UJI MIXER CHANNEL + TAMBAH EQUALIZER LULUS\n");
        if (tekan_kembali() != 1) return 1;
        if (tekan_kembali() != 1) return 1;
        printf("UJI MENU TERPISAH + KEMBALI HP LULUS\n");
        klik_tombol(9); /* Bass Panjang menu sendiri */
        isi_angka(0, 25); /* Kekuatan Bass Panjang */
        if (pengumuman_terakhir[0] != '\0' ||
            strcmp(keterangan_tiruan[0]->teks,
                   "Kekuatan Bass Panjang 25%") != 0) {
            printf("GAGAL: Bass Panjang diam/keterangan salah (%s)\n",
                   pengumuman_terakhir);
            return 1;
        }
        if (tekan_kembali() != 1 ||
            !mengandung(pengumuman_terakhir, "Layar utama"))
            return 1;
        klik_tombol(10); /* Spektrum */
        if (!mengandung(pengumuman_terakhir, "Spektrum")) {
            printf("GAGAL: pengumuman Spektrum tidak jujur "
                   "(%s tombol8=%s)\n", pengumuman_terakhir,
                   tombol_tiruan[8]->teks);
            return 1;
        }
        /* Mesin Cerdas v39: izin ditolak, Visualizer
         * melempar eksepsi, dan data kosong harus gagal aman
         * tertulis, aplikasi tetap hidup (crash v38 bos). */
        izin_rekam_diberikan = 0;
        klik_tombol(12); /* Mesin Cerdas */
        if (!mengandung(tombol_tiruan[0]->teks,
                        "Mesin Cerdas Mati")) {
            printf("GAGAL: menu Mesin Cerdas (%s)\n",
                   tombol_tiruan[0]->teks);
            return 1;
        }
        {
            int izin_sebelum = jumlah_permintaan_izin;
            int tunda_sebelum;
            klik_tombol(0); /* nyalakan tanpa izin */
            usleep(260000);
            klik_tombol(1);
            Java_id_pla_equalizer_PendengarTunda_nativeTunda(
                &env_tiruan, objek_baru("PendengarTunda"));
            usleep(260000);
            klik_tombol(1);
            if (!mengandung(tombol_tiruan[1]->teks,
                            "butuh izin suara") ||
                jumlah_permintaan_izin != izin_sebelum + 1 ||
                eksepsi_tiruan != 0) {
                printf("GAGAL: Mesin Cerdas izin ditolak "
                       "(%s izin %d->%d)\n",
                       tombol_tiruan[1]->teks, izin_sebelum,
                       jumlah_permintaan_izin);
                return 1;
            }
            klik_tombol(0); /* matikan, reset percobaan */
            izin_rekam_diberikan = 1;
            gagal_kelas = "Visualizer"; gagal_nama = "getFft";
            klik_tombol(0); /* nyalakan, getFft melempar */
            usleep(260000);
            klik_tombol(1);
            gagal_kelas = NULL; gagal_nama = NULL;
            tunda_sebelum = jumlah_tunda;
            Java_id_pla_equalizer_PendengarTunda_nativeTunda(
                &env_tiruan, objek_baru("PendengarTunda"));
            if (!mengandung(tombol_tiruan[1]->teks,
                            "Mesin Cerdas gagal") ||
                !mengandung(tombol_tiruan[0]->teks,
                            "Mesin Cerdas Mati") ||
                jumlah_tunda != tunda_sebelum ||
                eksepsi_tiruan != 0 ||
                jumlah_visualizer_metode_salah != 0) {
                printf("GAGAL: Mesin Cerdas Visualizer gagal "
                       "(%s|%s tunda %d->%d salah %d)\n",
                       tombol_tiruan[0]->teks,
                       tombol_tiruan[1]->teks, tunda_sebelum,
                       jumlah_tunda,
                       jumlah_visualizer_metode_salah);
                return 1;
            }
            fft_mode_cerdas = 3; /* data kosong */
            klik_tombol(0);
            usleep(260000);
            klik_tombol(1);
            if (!mengandung(tombol_tiruan[1]->teks,
                            "menunggu lagu") ||
                eksepsi_tiruan != 0) {
                printf("GAGAL: Mesin Cerdas data kosong (%s)\n",
                       tombol_tiruan[1]->teks);
                return 1;
            }
            printf("UJI MESIN CERDAS GAGAL AMAN LULUS\n");
        }
        /* Mesin Cerdas: DJ otomatis, lalu Pop otomatis. */
        fft_mode_cerdas = 1;
        {
            int langkah;
            for (langkah = 0; langkah < 16; langkah++) {
                usleep(260000);
                klik_tombol(1); /* gambar ulang: analisis jalan */
            }
        }
        if (!mengandung(tombol_tiruan[1]->teks, "DJ terdeteksi") ||
            !mengandung(teks_notifikasi, "DJ terdeteksi")) {
            printf("GAGAL: Mesin Cerdas DJ (%s | notif %s)\n",
                   tombol_tiruan[1]->teks, teks_notifikasi);
            return 1;
        }
        fft_mode_cerdas = 2;
        {
            int langkah;
            for (langkah = 0; langkah < 16; langkah++) {
                usleep(260000);
                klik_tombol(1); /* gambar ulang: analisis jalan */
            }
        }
        if (!mengandung(tombol_tiruan[1]->teks, "Pop terdeteksi") ||
            !mengandung(teks_notifikasi, "Pop terdeteksi")) {
            printf("GAGAL: Mesin Cerdas Pop (%s | notif %s)\n",
                   tombol_tiruan[1]->teks, teks_notifikasi);
            return 1;
        }
        klik_tombol(0);
        fft_mode_cerdas = 0;
        if (tekan_kembali() != 1) return 1;
        printf("UJI MESIN CERDAS DJ POP OTOMATIS LULUS\n");
        if (jumlah_virtualizer != 0 || jumlah_loudness != 0) {
            printf("GAGAL: Virtualizer/Loudness masih dibuat (%d/%d)\n",
                   jumlah_virtualizer, jumlah_loudness);
            return 1;
        }
        if (bassboost_strength_terakhir < -1 ||
            bassboost_strength_terakhir > 90) {
            printf("GAGAL: kekuatan BassBoost %d\n",
                   bassboost_strength_terakhir);
            return 1;
        }
        if (input_gain_terakhir != 0.0) {
            printf("GAGAL: preamp harus 0 tanpa headroom %.2f dB\n",
                   input_gain_terakhir);
            return 1;
        }
        printf("parameter Seketika: BassBoost=%d preamp=%.2f dB "
               "Virtualizer=0 Loudness=0\n",
               bassboost_strength_terakhir, input_gain_terakhir);
        if (jumlah_efek_rantai < 8) {
            printf("GAGAL: rantai efek Seketika tidak dibuat (%d)\n",
                   jumlah_efek_rantai);
            return 1;
        }
        /* Kegagalan BassBoost tidak boleh menjatuhkan Seketika. */
        gagal_kelas = "BassBoost"; gagal_nama = "setStrength";
        klik_tombol(9); isi_angka(0, 30);
        gagal_kelas = NULL; gagal_nama = NULL;
        if (eksepsi_tiruan != 0) {
            printf("GAGAL: eksepsi rantai efek tertunda\n");
            return 1;
        }
        if (tekan_kembali() != 1) return 1;
        /* Di layar utama kembali HP tidak ditangani aplikasi:
         * keluar seperti biasa. */
        if (tekan_kembali() != 0) {
            printf("GAGAL: kembali HP di utama harus keluar\n");
            return 1;
        }
        printf("UJI KEMBALI HP DI UTAMA KELUAR LULUS\n");
        printf("UJI RANTAI EFEK SEKETIKA LULUS (%d objek efek)\n",
               jumlah_efek_rantai);
        printf("UJI PRESET BASS SPEKTRUM LULUS\n");
        Java_id_pla_equalizer_PendengarSinkron_nativeSinkron(
            &env_tiruan, objek_baru("PendengarSinkron"));
        /* Sentuhan langsung di kolom: nilai mengikuti tinggi. */
        aksi_sentuh = 0; sentuh_x = 10.0f; sentuh_y = 30.0f;
        Java_id_pla_equalizer_PendengarSentuh_nativeSentuh(
            &env_tiruan, objek_baru("PendengarSentuh"),
            tombol_tiruan[11], objek_baru("MotionEvent"));
        printf("setelah sentuh layar utama: %s\n",
               tombol_tiruan[11]->teks);
        if (!mengandung(tombol_tiruan[13]->teks, "Kolom Band")) {
            printf("GAGAL: sentuhan layar utama merusak menu (%s)\n",
                   tombol_tiruan[11]->teks);
            return 1;
        }
        printf("UJI VIEW ASLI TALKBACK LULUS\n");
    }

    aksi_sentuh = 0; sentuh_x = 200.0f; sentuh_y = 300.0f;
    Java_id_pla_equalizer_PendengarSentuh_nativeSentuh(
        &env_tiruan, objek_baru("PendengarSentuh"),
        objek_baru("SurfaceView"), objek_baru("MotionEvent"));
    aksi_sentuh = 2; sentuh_y = 900.0f;
    Java_id_pla_equalizer_PendengarSentuh_nativeSentuh(
        &env_tiruan, objek_baru("PendengarSentuh"),
        objek_baru("SurfaceView"), objek_baru("MotionEvent"));

    Java_id_pla_equalizer_PendengarPermukaan_nativeHancur(
        &env_tiruan, objek_baru("PendengarPermukaan"), holder);
    Java_id_pla_equalizer_MainActivity_nativeHancur(&env_tiruan, aktivitas);

    printf("panggilan JNI tiruan: %d, RegisterNatives total: %d\n",
           jumlah_panggilan, jumlah_register_natives);
    printf("frame diposting: %d, piksel berwarna: %ld\n",
           frame_diposting, piksel_berwarna);
    if (frame_diposting < 1 || piksel_berwarna < 100000) {
        printf("GAGAL: frame pertama tidak tampil di harness\n");
        return 1;
    }
    printf("UJI MULAI LULUS\n");
    return 0;
}
