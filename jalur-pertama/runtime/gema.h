/* Mesin Gema PlaEqualizer — berkas sendiri, dari nol.
 *
 * Gema seperti di mixer digital: satu garis tunda (delay)
 * berumpan-balik per kanal dengan peredaman nada tinggi di
 * lingkar umpan-baliknya, sehingga pantulannya makin lembut
 * tiap ulangan, bukan gema gua/konser yang berdengung.
 * Waktu gema (tempo pantulan) dan campuran (mix) diatur
 * pengguna; tiga tap pantulan (35/62/100% waktu) khas
 * mixer digital. Kanal kanan ditunda 3% lebih lama agar terasa
 * lebar seperti gema stereo mixer.
 *
 * Seluruh algoritma ditulis sendiri di gema.c: tidak ada
 * pustaka luar, tidak ada efek Android. Real-time aman:
 * tanpa malloc/lock/IO, penyangga tetap di dalam struct.
 */
#ifndef NUSANTARA_GEMA_H
#define NUSANTARA_GEMA_H

/* 1000 ms pada 48 kHz, stereo. */
#define NUS_GEMA_MAKS_SAMPEL 48000

typedef struct NusGema {
    double sample_rate;
    volatile int nyala_target;
    volatile float waktu_ms_target;   /* 20..1000 ms */
    volatile float campuran_target;   /* 0..100 persen */
    float penyangga[2][NUS_GEMA_MAKS_SAMPEL];
    int posisi[2];
    double redam[2];       /* keadaan lowpass lingkar umpan */
    double campuran;       /* terhaluskan anti-klik */
    double umpan;          /* gain umpan-balik terhaluskan */
} NusGema;

void nus_gema_siapkan(NusGema *gema, double sample_rate);
void nus_gema_atur(NusGema *gema, int nyala, double waktu_ms,
                   double campuran_persen);
void nus_gema_reset(NusGema *gema);
/* Satu sampel satu kanal: kering masuk, kering+gema keluar. */
double nus_gema_sampel(NusGema *gema, int kanal, double x);

#endif
