/* Mesin DSP equalizer murni Nusantara.
 *
 * Ditulis dari nol: deretan filter biquad peaking (rumus koefisien
 * RBJ Audio EQ Cookbook sebagai matematika baku, implementasi di
 * dsp.c tulisan sendiri). Tanpa pustaka DSP luar dan tanpa header
 * sistem, agar bisa dikompilasi -nostdlib untuk Android maupun
 * sebagai kode host biasa.
 *
 * Sifat real-time:
 * - nus_dsp_proses() tidak melakukan malloc, lock, maupun IO.
 *   Semua keadaan sudah dialokasikan di dalam struct NusDspEq
 *   milik pemanggil (boleh di stack, statis, atau heap pemanggil).
 * - nus_dsp_atur_band() boleh dipanggil dari utas antarmuka saat
 *   audio berjalan di utas lain (satu penulis, satu pemroses).
 *   Nilai baru berlaku mulai blok berikutnya dan koefisien filter
 *   dihaluskan per sampel (konstanta waktu ~8 ms), sehingga
 *   perubahan kolom langsung terdengar tanpa bunyi klik/zipper.
 * - Pembatas lunak (soft limiter) bawaan menyala: linear penuh di
 *   bawah 0,8 dan melengkung halus mendekati 1,0 di atasnya, agar
 *   32 band yang dinaikkan semua tidak meledak/clipping kasar.
 */
#ifndef NUSANTARA_DSP_H
#define NUSANTARA_DSP_H

#include "gema.h"

#define NUS_DSP_BAND_MAKS 64
#define NUS_DSP_KANAL_MAKS 2
#define NUS_DSP_SPEKTRUM_PITA 10

typedef struct NusDspEq {
    double sample_rate;
    int kanal;

    /* Ditulis utas antarmuka lewat nus_dsp_atur_band(), dibaca
       utas audio. Float 32-bit yang sejajar dibaca/ditulis utuh
       di ARM/x86; versi_target menjadi penanda perubahan. */
    volatile int versi_target;
    int versi_tulis;
    volatile int target_jumlah;
    volatile float target_frekuensi[NUS_DSP_BAND_MAKS];
    volatile float target_nilai[NUS_DSP_BAND_MAKS];

    /* Hanya disentuh utas audio (dan penyiapan awal). */
    int versi_terpakai;
    volatile int pembatas_aktif;

    /* Bass Panjang Bergetar (v14): parameter dari utas UI. */
    volatile float bass_kekuatan_target; /* 0..100 */
    volatile int bass_ekor_target;       /* 0 pendek .. 3 sangat panjang */
    /* Keadaan mesin bass, hanya utas audio. */
    double bass_lp1, bass_lp2;           /* lowpass deteksi ~160 Hz */
    double bass_env_deteksi;             /* amplop energi bass masuk */
    double bass_env_ekor;                /* amplop sustain/ekor */
    double bass_frek_deteksi;            /* fundamental terdeteksi */
    double bass_frek_sub;                /* frekuensi sub saat ini */
    double bass_fase;                    /* fase osilator sub */
    double bass_kekuatan;                /* kekuatan terhaluskan 0..1 */
    double bass_lp_sebelum;              /* untuk zero-crossing */
    /* Analisis spektrum 10 pita oktaf 31 Hz..16 kHz. */
    double spektrum_lp[NUS_DSP_SPEKTRUM_PITA];
    volatile float spektrum_level[NUS_DSP_SPEKTRUM_PITA];
    long bass_sampel_sejak_silang;       /* jarak antar silang naik */
    double alpha_halus;
    double koef_saat_ini[NUS_DSP_BAND_MAKS][5]; /* b0 b1 b2 a1 a2 */
    double koef_target[NUS_DSP_BAND_MAKS][5];
    int bergerak[NUS_DSP_BAND_MAKS];
    double keadaan[NUS_DSP_BAND_MAKS][NUS_DSP_KANAL_MAKS][2];
    /* Equalizer per channel Mixer (v28): tiap kanal punya
       bandnya sendiri, hanya mengubah kanal itu. */
    volatile int channel_aktif_target[2];
    volatile int channel_jumlah_target[2];
    volatile float channel_frekuensi_target[2][NUS_DSP_BAND_MAKS];
    volatile float channel_nilai_target[2][NUS_DSP_BAND_MAKS];
    volatile int channel_versi_target[2];
    int channel_versi_tulis[2];
    int channel_versi_terpakai[2];
    double channel_koef_saat_ini[2][NUS_DSP_BAND_MAKS][5];
    double channel_koef_target[2][NUS_DSP_BAND_MAKS][5];
    int channel_bergerak[2][NUS_DSP_BAND_MAKS];
    double channel_keadaan[2][NUS_DSP_BAND_MAKS][2];
    /* Crossover 4 jalur Linkwitz-Riley 24 dB/oktaf,
       ukuran bos (v20): Sub 20-75Hz, Low 80-250Hz,
       Mid 300Hz-4kHz, High 5-20kHz.
       6 tapis (LP/HP tiap titik potong) x 2 seksi Butterworth. */
    volatile float xo_target[4];  /* volume persen 0..200, mulai 0 */
    volatile float xo_titik_target[4]; /* Sub/Low/Mid atas, High mulai */
    volatile float xo_kemiringan_target; /* 6, 12, atau 24 dB/okt */
    double xo_batas_terpakai[4];
    double xo_kemiringan_terpakai;
    double xo_gain[5];            /* 4 jalur + peralihan Mid-High */
    double xo_koef[8][2][5];
    double xo_keadaan[8][2][NUS_DSP_KANAL_MAKS][2];
    /* Potong frekuensi: bawah high-pass, atas low-pass,
       0 = mati; kemiringan mengikuti crossover. */
    volatile float potong_bawah_target;
    volatile float potong_atas_target;
    double potong_bawah_terpakai;
    double potong_atas_terpakai;
    double potong_kemiringan_terpakai;
    double potong_koef[2][2][5];
    double potong_keadaan[2][2][NUS_DSP_KANAL_MAKS][2];
    /* Kompresor Analog buatan kita. */
    volatile int komp_nyala_target;
    volatile float komp_ambang_target;
    volatile float komp_rasio_target;
    volatile float komp_serang_target;
    volatile float komp_lepas_target;
    volatile int komp_lutut_lembut_target;
    volatile float komp_penguat_target;
    double komp_amplop;
    double komp_gain_db;
    double komp_gain_frame;
    volatile float mixer_volume_target[2];
    volatile float mixer_keseimbangan_target;
    double mixer_gain[2];
    /* Gain keluaran DSP Murni (v31): kompensasi beda kurva
       dB aliran musik vs aksesibilitas, dihaluskan anti-klik
       dan tetap melewati pembatas lunak pengaman puncak. */
    volatile float gain_keluaran_target;
    double gain_keluaran;
    /* Pembatas analog akhir (v36): amplop puncak + gain
       pengurang terhaluskan, sesudah gain keluaran. */
    double pembatas_amplop;
    double pembatas_gain;
    /* Mesin Gema mixer digital buatan kita (v31, gema.c). */
    NusGema gema;
} NusDspEq;

/* Siapkan mesin. sample_rate mis. 44100/48000, kanal 1 atau 2.
   Semua band mulai datar (identitas), pembatas lunak menyala. */
void nus_dsp_siapkan(NusDspEq *eq, double sample_rate, int kanal);

/* Atur band: jumlah 12-32 (dijepit 1-32), frekuensi[] dalam Hz
   menaik, nilai[] dB -12..+12 dengan 0 = datar,
   0 = -12 dB. Lebar band (Q) diturunkan dari jarak logaritmik
   antar band tetangga agar kurvanya mulus. Aman dipanggil saat
   audio berjalan; berlaku mulai blok proses berikutnya. */
void nus_dsp_atur_band(NusDspEq *eq, int jumlah,
                       const double *frekuensi, const double *nilai);

/* Equalizer per channel (v28): kanal 0 kiri, 1 kanan.
   aktif=0 mematikan EQ channel itu (meluncur ke datar).
   Hanya kanal tersebut yang diubah. */
void nus_dsp_atur_eq_channel(NusDspEq *eq, int kanal, int aktif,
                             int jumlah,
                             const double *frekuensi,
                             const double *nilai);

/* Proses jumlah_frame frame float interleaved di tempat.
   Real-time aman: tanpa malloc/lock/IO. */
void nus_dsp_proses(NusDspEq *eq, float *sampel, int jumlah_frame);

/* Nolkan keadaan filter (koefisien dan nilai band tidak berubah). */
void nus_dsp_reset(NusDspEq *eq);

/* Bass Panjang Bergetar: kekuatan 0..100 (0 = mati), ekor
   0=pendek 1=sedang 2=panjang 3=sangat panjang. Mendeteksi nada
   bass masuk, membangkitkan sub sinus 30-65 Hz berekor sustain,
   harmonik hangat 120-250 Hz dan hentakan 60-120 Hz. Hanya
   bekerja pada aliran yang diproses mesin ini (mode DSP Murni);
   aman dipanggil saat audio berjalan. */
void nus_dsp_atur_bass_panjang(NusDspEq *eq, double kekuatan,
                               int ekor);

/* Salin level spektrum 10 pita (31,62,125,250,500,1k,2k,4k,8k,
   16k Hz) sebagai amplitudo 0..~1; mengembalikan indeks pita
   terkuat. Hanya bermakna saat aliran DSP Murni berjalan. */
int nus_dsp_spektrum(NusDspEq *eq, float *level_keluar);

/* Crossover Sub/Low/Mid/High: nilai 0..100 per jalur,
   0 dB = datar, +12/-12 dB penuh, gain dihaluskan
   anti-klik. Semua 0 = datar. Aman saat audio berjalan. */
void nus_dsp_atur_crossover(NusDspEq *eq, double sub, double low,
                            double mid, double high);

/* Titik frekuensi crossover pilihan pengguna (Hz) dan
   kemiringan potongan 6/12/24 dB per oktaf. Bawaan titik
   20/80/300/5000 dan kemiringan 12. Aman saat audio
   berjalan; koefisien dihitung ulang di utas audio. */
void nus_dsp_atur_titik_crossover(NusDspEq *eq,
                                  const double titik[4],
                                  double kemiringan);

/* Potong frekuensi: bawah (high-pass) dan atas (low-pass)
   dalam Hz, 0 = mati. Kemiringan mengikuti pilihan
   crossover. Bawaan bawah 20 Hz, atas mati. */
void nus_dsp_atur_potong_frekuensi(NusDspEq *eq, double bawah,
                                   double atas);

/* Kompresor Analog: nyala, ambang dB, rasio, serang/lepas ms,
   lutut lembut 1/keras 0, penguat akhir dB. Saturasi hangat
   lembut secukupnya. Aman saat audio berjalan. */
void nus_dsp_atur_mixer(NusDspEq *eq, double kiri, double kanan,
                        double keseimbangan);
void nus_dsp_atur_kompresor(NusDspEq *eq, int nyala,
                            double ambang, double rasio,
                            double serang_ms, double lepas_ms,
                            int lutut_lembut, double penguat_db);

/* Nyalakan/matikan pembatas lunak (bawaan menyala). */
/* Gain keluaran keseluruhan DSP Murni (v31), 0..8 linear;
   1 = apa adanya. Aman dipanggil saat audio berjalan. */
void nus_dsp_atur_gain_keluaran(NusDspEq *eq, double gain);

/* Gema mixer digital buatan kita (v31): nyala/mati, waktu
   gema 20-1000 ms, campuran 0-100 persen. Aman saat audio
   berjalan. */
void nus_dsp_atur_gema(NusDspEq *eq, int nyala, double waktu_ms,
                       double campuran_persen);

void nus_dsp_atur_pembatas(NusDspEq *eq, int aktif);

/* Nilai kolom band adalah dB -12..+12 (0 datar). */
double nus_dsp_nilai_ke_db(double nilai);

#endif
