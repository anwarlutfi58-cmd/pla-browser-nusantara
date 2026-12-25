/* Mesin DSP equalizer murni Nusantara — implementasi dari nol.
 * Lihat dsp.h untuk kontrak real-time-nya. Tanpa header sistem:
 * fungsi matematika yang dipakai dideklarasikan sendiri di sini
 * (disediakan libm di Android maupun host). */
#include "dsp.h"

double sin(double x);
double cos(double x);
double pow(double x, double y);
double exp(double x);
double log(double x);
double sqrt(double x);

#define NUS_PI 3.14159265358979323846
#define NUS_LN2 0.69314718055994530942

static double mutlak(double x) { return x < 0.0 ? -x : x; }

static double jepit(double x, double bawah, double atas) {
    if (!(x == x)) return bawah; /* NaN */
    if (x < bawah) return bawah;
    if (x > atas) return atas;
    return x;
}

double nus_dsp_nilai_ke_db(double nilai) {
    /* v25: nilai kolom band adalah dB -12..+12, 0 datar. */
    return jepit(nilai, -12.0, 12.0);
}

static void koef_identitas(double koef[5]) {
    koef[0] = 1.0;
    koef[1] = 0.0;
    koef[2] = 0.0;
    koef[3] = 0.0;
    koef[4] = 0.0;
}

static int koef_sama_identitas(const double koef[5]) {
    return koef[0] == 1.0 && koef[1] == 0.0 && koef[2] == 0.0 &&
           koef[3] == 0.0 && koef[4] == 0.0;
}

/* Koefisien biquad peaking RBJ untuk satu band.
   Lebar band mengikuti jarak logaritmik ke band tetangga
   (BW dalam oktaf), sehingga 12 band lebar-lebar dan 32 band
   sempit-sempit, kurva gabungannya tetap mulus. */
static void hitung_koefisien(double sample_rate, double frekuensi,
                             double db, double bw_oktaf, double koef[5]) {
    double f, w0, alpha, a, cos_w0, a0;
    if (db == 0.0) {
        koef_identitas(koef);
        return;
    }
    f = jepit(frekuensi, 10.0, sample_rate * 0.45);
    bw_oktaf = jepit(bw_oktaf, 0.1, 2.0);
    w0 = 2.0 * NUS_PI * f / sample_rate;
    /* alpha bentuk bandwidth RBJ:
       sin(w0)/2 * sqrt( (ln2/2) * BW * w0/sin(w0) ) */
    alpha = sin(w0) * 0.5 *
            sqrt((NUS_LN2 * 0.5) * bw_oktaf * w0 / sin(w0));
    a = pow(10.0, db / 40.0);
    cos_w0 = cos(w0);
    a0 = 1.0 + alpha / a;
    koef[0] = (1.0 + alpha * a) / a0;
    koef[1] = (-2.0 * cos_w0) / a0;
    koef[2] = (1.0 - alpha * a) / a0;
    koef[3] = (-2.0 * cos_w0) / a0;
    koef[4] = (1.0 - alpha / a) / a0;
}

/* Baca potret target terbaru dan hitung koefisien tujuannya.
   Hanya dipanggil utas audio, hanya saat versi berubah. */
static void segarkan_target(NusDspEq *eq) {
    int jumlah = eq->target_jumlah;
    int i;
    if (jumlah < 0) jumlah = 0;
    if (jumlah > NUS_DSP_BAND_MAKS) jumlah = NUS_DSP_BAND_MAKS;
    for (i = 0; i < NUS_DSP_BAND_MAKS; i++) {
        if (i < jumlah) {
            double f = (double)eq->target_frekuensi[i];
            double db = nus_dsp_nilai_ke_db((double)eq->target_nilai[i]);
            double bw = 1.0;
            if (jumlah > 1) {
                double rasio;
                if (i == 0) {
                    rasio = (double)eq->target_frekuensi[1] / f;
                } else if (i == jumlah - 1) {
                    rasio = f / (double)eq->target_frekuensi[i - 1];
                } else {
                    rasio = sqrt((double)eq->target_frekuensi[i + 1] /
                                 (double)eq->target_frekuensi[i - 1]);
                }
                if (rasio > 1.0) bw = log(rasio) / NUS_LN2;
            }
            hitung_koefisien(eq->sample_rate, f, db, bw,
                             eq->koef_target[i]);
        } else {
            /* Band yang dihilangkan meluncur halus ke identitas. */
            koef_identitas(eq->koef_target[i]);
        }
        eq->bergerak[i] = 1;
    }
}

/* Koefisien target equalizer per channel (v28). */
static void segarkan_target_channel(NusDspEq *eq, int kanal) {
    int jumlah = eq->channel_jumlah_target[kanal];
    int aktif = eq->channel_aktif_target[kanal];
    int i;
    if (jumlah < 0) jumlah = 0;
    if (jumlah > NUS_DSP_BAND_MAKS) jumlah = NUS_DSP_BAND_MAKS;
    for (i = 0; i < NUS_DSP_BAND_MAKS; i++) {
        if (aktif && i < jumlah) {
            double f = (double)eq->channel_frekuensi_target[kanal][i];
            double db = nus_dsp_nilai_ke_db(
                (double)eq->channel_nilai_target[kanal][i]);
            double bw = 1.0;
            if (jumlah > 1) {
                double rasio;
                if (i == 0)
                    rasio = (double)eq->channel_frekuensi_target[kanal][1] / f;
                else if (i == jumlah - 1)
                    rasio = f / (double)eq->channel_frekuensi_target[kanal][i - 1];
                else
                    rasio = sqrt((double)eq->channel_frekuensi_target[kanal][i + 1] /
                                 (double)eq->channel_frekuensi_target[kanal][i - 1]);
                if (rasio > 1.0) bw = log(rasio) / NUS_LN2;
            }
            hitung_koefisien(eq->sample_rate, f, db, bw,
                             eq->channel_koef_target[kanal][i]);
        } else {
            koef_identitas(eq->channel_koef_target[kanal][i]);
        }
        eq->channel_bergerak[kanal][i] = 1;
    }
}

/* Koefisien Butterworth orde-2 (RBJ) untuk satu seksi
   Linkwitz-Riley; dua seksi berurutan = LR 24 dB/oktaf. */
static void koef_butterworth(double fs, double f, int lowpass,
                             double koef[5]) {
    double w0 = 2.0 * NUS_PI * jepit(f, 10.0, fs * 0.45) / fs;
    double alpha = sin(w0) / (2.0 * 0.7071067811865476);
    double cw = cos(w0), a0 = 1.0 + alpha;
    if (lowpass) {
        koef[0] = (1.0 - cw) * 0.5 / a0;
        koef[1] = (1.0 - cw) / a0;
        koef[2] = (1.0 - cw) * 0.5 / a0;
    } else {
        koef[0] = (1.0 + cw) * 0.5 / a0;
        koef[1] = -(1.0 + cw) / a0;
        koef[2] = (1.0 + cw) * 0.5 / a0;
    }
    koef[3] = (-2.0 * cw) / a0;
    koef[4] = (1.0 - alpha) / a0;
}
static double biquad_sampel(const double koef[5], double s[2],
                            double x) {
    double y = koef[0] * x + s[0];
    s[0] = koef[1] * x - koef[3] * y + s[1];
    s[1] = koef[2] * x - koef[4] * y;
    if (mutlak(s[0]) < 1e-18) s[0] = 0.0;
    if (mutlak(s[1]) < 1e-18) s[1] = 0.0;
    return y;
}
void nus_dsp_atur_crossover(NusDspEq *eq, double sub, double low,
                            double mid, double high) {
    if (!eq) return;
    eq->xo_target[0] = (float)jepit(sub, 0.0, 200.0);
    eq->xo_target[1] = (float)jepit(low, 0.0, 200.0);
    eq->xo_target[2] = (float)jepit(mid, 0.0, 200.0);
    eq->xo_target[3] = (float)jepit(high, 0.0, 200.0);
}
void nus_dsp_atur_titik_crossover(NusDspEq *eq,
                                  const double titik[4],
                                  double kemiringan) {
    if (!eq || !titik) return;
    /* Rentang Frekuensi crossover 4-Way acuan bos (v22). */
    eq->xo_titik_target[0] = (float)jepit(titik[0], 20.0, 75.0);
    eq->xo_titik_target[1] = (float)jepit(titik[1], 80.0, 250.0);
    eq->xo_titik_target[2] = (float)jepit(titik[2], 300.0, 4500.0);
    eq->xo_titik_target[3] =
        (float)jepit(titik[3], 5000.0, 20000.0);
    eq->xo_kemiringan_target =
        kemiringan <= 6.0 ? 6.0f :
        kemiringan >= 24.0 ? 24.0f : 12.0f;
}
void nus_dsp_atur_potong_frekuensi(NusDspEq *eq, double bawah,
                                   double atas) {
    if (!eq) return;
    eq->potong_bawah_target =
        bawah <= 0.0 ? 0.0f : (float)jepit(bawah, 10.0, 200.0);
    eq->potong_atas_target =
        atas <= 0.0 ? 0.0f : (float)jepit(atas, 4000.0, 20000.0);
}
/* Koefisien satu seksi crossover menurut kemiringan:
   6 dB/okt = Butterworth orde-1, 12 dB/okt = Linkwitz-Riley
   orde-2 (Q 0,5), 24 dB/okt = dua Butterworth orde-2. */
static void koef_crossover_seksi(double fs, double f, int lowpass,
                                 double kemiringan, int seksi,
                                 double koef[5]) {
    double w0, cw, alpha, a0, q;
    if (kemiringan >= 24.0) {
        koef_butterworth(fs, f, lowpass, koef);
        return;
    }
    if (seksi > 0) { koef_identitas(koef); return; }
    f = jepit(f, 10.0, fs * 0.45);
    w0 = 2.0 * NUS_PI * f / fs;
    cw = cos(w0);
    if (kemiringan <= 6.0) {
        double k = sin(w0) / (1.0 + cw); /* tan(w0/2) */
        a0 = 1.0 + k;
        if (lowpass) {
            koef[0] = k / a0; koef[1] = k / a0;
        } else {
            koef[0] = 1.0 / a0; koef[1] = -1.0 / a0;
        }
        koef[2] = 0.0;
        koef[3] = (k - 1.0) / a0;
        koef[4] = 0.0;
        return;
    }
    q = 0.5;
    alpha = sin(w0) / (2.0 * q);
    a0 = 1.0 + alpha;
    if (lowpass) {
        koef[0] = (1.0 - cw) * 0.5 / a0;
        koef[1] = (1.0 - cw) / a0;
        koef[2] = (1.0 - cw) * 0.5 / a0;
    } else {
        koef[0] = (1.0 + cw) * 0.5 / a0;
        koef[1] = -(1.0 + cw) / a0;
        koef[2] = (1.0 + cw) * 0.5 / a0;
    }
    koef[3] = (-2.0 * cw) / a0;
    koef[4] = (1.0 - alpha) / a0;
}
static void segarkan_potong_frekuensi(NusDspEq *eq) {
    int seksi;
    if (eq->potong_bawah_target == eq->potong_bawah_terpakai &&
        eq->potong_atas_target == eq->potong_atas_terpakai &&
        eq->xo_kemiringan_target ==
            eq->potong_kemiringan_terpakai)
        return;
    for (seksi = 0; seksi < 2; seksi++) {
        if (eq->potong_bawah_target > 0.0f)
            koef_crossover_seksi(eq->sample_rate,
                                 eq->potong_bawah_target, 0,
                                 eq->xo_kemiringan_target, seksi,
                                 eq->potong_koef[0][seksi]);
        else
            koef_identitas(eq->potong_koef[0][seksi]);
        if (eq->potong_atas_target > 0.0f)
            koef_crossover_seksi(eq->sample_rate,
                                 eq->potong_atas_target, 1,
                                 eq->xo_kemiringan_target, seksi,
                                 eq->potong_koef[1][seksi]);
        else
            koef_identitas(eq->potong_koef[1][seksi]);
    }
    eq->potong_bawah_terpakai = eq->potong_bawah_target;
    eq->potong_atas_terpakai = eq->potong_atas_target;
    eq->potong_kemiringan_terpakai = eq->xo_kemiringan_target;
}
static void segarkan_titik_crossover(NusDspEq *eq) {
    double batas[4];
    double bawah = eq->xo_titik_target[2] < eq->xo_titik_target[3]
        ? eq->xo_titik_target[2] : eq->xo_titik_target[3];
    double atas = eq->xo_titik_target[2] > eq->xo_titik_target[3]
        ? eq->xo_titik_target[2] : eq->xo_titik_target[3];
    int t, seksi, berubah = 0;
    batas[0] = eq->xo_titik_target[0];
    batas[1] = eq->xo_titik_target[1];
    batas[2] = bawah;
    batas[3] = atas;
    for (t = 0; t < 4; t++)
        if (batas[t] != eq->xo_batas_terpakai[t]) berubah = 1;
    if (eq->xo_kemiringan_target != eq->xo_kemiringan_terpakai)
        berubah = 1;
    if (!berubah) return;
    for (t = 0; t < 4; t++) {
        eq->xo_batas_terpakai[t] = batas[t];
        for (seksi = 0; seksi < 2; seksi++) {
            koef_crossover_seksi(eq->sample_rate, batas[t], 1,
                                 eq->xo_kemiringan_target, seksi,
                                 eq->xo_koef[t * 2][seksi]);
            koef_crossover_seksi(eq->sample_rate, batas[t], 0,
                                 eq->xo_kemiringan_target, seksi,
                                 eq->xo_koef[t * 2 + 1][seksi]);
        }
    }
    eq->xo_kemiringan_terpakai = eq->xo_kemiringan_target;
}
/* Pisah satu sampel kanal ke Sub/Low/Mid/peralihan/High
   lalu jumlahkan dengan gain tiap jalur. Batas mengikuti
   titik pilihan pengguna; celah/tumpang tindih Mid-High
   menjadi jalur peralihan bergain rata-rata. */
static double crossover_sampel(NusDspEq *eq, int c, double x) {
    double jalur[5], sisa, gain_jalur[4];
    int t, seksi;
    /* Volume crossover mulai 0 seperti foto acuan: 0 = tanpa
       tambahan (gain 1, suara lewat apa adanya), menaikkan
       dari 0 menambah besar, 200 = 2x (+6 dB). */
    for (t = 0; t < 4; t++)
        gain_jalur[t] = 1.0 + jepit((double)eq->xo_target[t],
                                    0.0, 200.0) / 200.0;
    sisa = x;
    for (t = 0; t < 4; t++) {
        double lp = sisa;
        for (seksi = 0; seksi < 2; seksi++)
            lp = biquad_sampel(eq->xo_koef[t * 2][seksi],
                               eq->xo_keadaan[t * 2][seksi][c], lp);
        jalur[t] = lp;
        for (seksi = 0; seksi < 2; seksi++)
            sisa = biquad_sampel(eq->xo_koef[t * 2 + 1][seksi],
                                 eq->xo_keadaan[t * 2 + 1][seksi][c],
                                 sisa);
    }
    jalur[4] = sisa;
    {
        double target_gain[5];
        target_gain[0] = gain_jalur[0];
        target_gain[1] = gain_jalur[1];
        target_gain[2] = eq->xo_titik_target[2] <=
                         eq->xo_titik_target[3]
            ? gain_jalur[2]
            : (gain_jalur[2] + gain_jalur[3]) * 0.5;
        target_gain[3] = (gain_jalur[2] + gain_jalur[3]) * 0.5;
        target_gain[4] = gain_jalur[3];
        for (t = 0; t < 5; t++) {
            double target = target_gain[t];
            eq->xo_gain[t] += eq->alpha_halus *
                              (target - eq->xo_gain[t]);
        }
    }
    if (eq->xo_target[0] == 0.0f && eq->xo_target[1] == 0.0f &&
        eq->xo_target[2] == 0.0f && eq->xo_target[3] == 0.0f &&
        mutlak(eq->xo_gain[0] - 1.0) < 1e-6 &&
        mutlak(eq->xo_gain[1] - 1.0) < 1e-6 &&
        mutlak(eq->xo_gain[2] - 1.0) < 1e-6 &&
        mutlak(eq->xo_gain[3] - 1.0) < 1e-6 &&
        mutlak(eq->xo_gain[4] - 1.0) < 1e-6)
        return x;
    return jalur[0] * eq->xo_gain[0] + jalur[1] * eq->xo_gain[1] +
           jalur[2] * eq->xo_gain[2] + jalur[3] * eq->xo_gain[3] +
           jalur[4] * eq->xo_gain[4];
}

void nus_dsp_siapkan(NusDspEq *eq, double sample_rate, int kanal) {
    int i, k, c;
    if (!eq) return;
    eq->sample_rate = sample_rate > 1000.0 ? sample_rate : 48000.0;
    eq->kanal = kanal == 1 ? 1 : 2;
    eq->versi_target = 0;
    eq->versi_tulis = 0;
    eq->versi_terpakai = 0;
    eq->target_jumlah = 0;
    eq->pembatas_aktif = 1;
    eq->bass_kekuatan_target = 0.0f;
    eq->bass_ekor_target = 2;
    nus_gema_reset(&eq->gema);
    eq->bass_lp1 = eq->bass_lp2 = 0.0;
    eq->bass_env_deteksi = 0.0;
    eq->bass_env_ekor = 0.0;
    eq->bass_frek_deteksi = 45.0;
    eq->bass_frek_sub = 45.0;
    eq->bass_fase = 0.0;
    eq->bass_kekuatan = 0.0;
    eq->bass_lp_sebelum = 0.0;
    eq->bass_sampel_sejak_silang = 0;
    eq->komp_amplop = 0.0;
    eq->komp_gain_db = 0.0;
    /* Konstanta waktu penghalusan koefisien ~8 ms: cukup cepat
       terasa seketika, cukup lambat bebas klik/zipper. */
    eq->alpha_halus = 1.0 - exp(-1.0 / (0.008 * eq->sample_rate));
    {
        static const double titik_bawaan[4] =
            {20.0, 80.0, 300.0, 5000.0};
        int t, seksi, cc, kk;
        for (t = 0; t < 4; t++) {
            eq->xo_target[t] = 0.0f; /* Volume mulai 0 seperti foto */
            eq->xo_titik_target[t] = (float)titik_bawaan[t];
            eq->xo_batas_terpakai[t] = 0.0;
        }
        for (t = 0; t < 5; t++) eq->xo_gain[t] = 1.0;
        eq->xo_kemiringan_target = 12.0f;
        eq->xo_kemiringan_terpakai = 0.0;
        for (t = 0; t < 8; t++)
            for (seksi = 0; seksi < 2; seksi++)
                for (cc = 0; cc < NUS_DSP_KANAL_MAKS; cc++)
                    for (kk = 0; kk < 2; kk++)
                        eq->xo_keadaan[t][seksi][cc][kk] = 0.0;
        segarkan_titik_crossover(eq);
        eq->potong_bawah_target = 20.0f;
        eq->potong_atas_target = 0.0f;
        eq->potong_bawah_terpakai = -1.0;
        eq->potong_atas_terpakai = -1.0;
        eq->potong_kemiringan_terpakai = 0.0;
        for (t = 0; t < 2; t++)
            for (seksi = 0; seksi < 2; seksi++)
                for (cc = 0; cc < NUS_DSP_KANAL_MAKS; cc++)
                    for (kk = 0; kk < 2; kk++)
                        eq->potong_keadaan[t][seksi][cc][kk] = 0.0;
        segarkan_potong_frekuensi(eq);
        eq->komp_nyala_target = 1;
        eq->komp_ambang_target = -18.0f;
        eq->komp_rasio_target = 2.0f;
        eq->komp_serang_target = 20.0f;
        eq->komp_lepas_target = 200.0f;
        eq->komp_lutut_lembut_target = 1;
        eq->komp_penguat_target = 0.0f;
        eq->komp_amplop = 0.0;
        eq->komp_gain_db = 0.0;
        eq->komp_gain_frame = 1.0;
        eq->mixer_volume_target[0] = 100.0f;
        eq->mixer_volume_target[1] = 100.0f;
        eq->mixer_keseimbangan_target = 0.0f;
        eq->mixer_gain[0] = 1.0;
        eq->mixer_gain[1] = 1.0;
        eq->gain_keluaran_target = 1.0f;
        eq->gain_keluaran = 1.0;
        eq->pembatas_amplop = 0.0;
        eq->pembatas_gain = 1.0;
        nus_gema_siapkan(&eq->gema, eq->sample_rate);
    }
    for (i = 0; i < NUS_DSP_BAND_MAKS; i++) {
        eq->target_frekuensi[i] = 1000.0f;
        eq->target_nilai[i] = 0.0f; /* 0 dB datar */
        koef_identitas(eq->koef_saat_ini[i]);
        koef_identitas(eq->koef_target[i]);
        eq->bergerak[i] = 0;
        for (c = 0; c < NUS_DSP_KANAL_MAKS; c++)
            for (k = 0; k < 2; k++) eq->keadaan[i][c][k] = 0.0;
    }
    for (c = 0; c < 2; c++) {
        eq->channel_aktif_target[c] = 0;
        eq->channel_jumlah_target[c] = 0;
        eq->channel_versi_target[c] = 0;
        eq->channel_versi_tulis[c] = 0;
        eq->channel_versi_terpakai[c] = 0;
        for (i = 0; i < NUS_DSP_BAND_MAKS; i++) {
            eq->channel_frekuensi_target[c][i] = 1000.0f;
            eq->channel_nilai_target[c][i] = 0.0f;
            koef_identitas(eq->channel_koef_saat_ini[c][i]);
            koef_identitas(eq->channel_koef_target[c][i]);
            eq->channel_bergerak[c][i] = 0;
            eq->channel_keadaan[c][i][0] = 0.0;
            eq->channel_keadaan[c][i][1] = 0.0;
        }
    }
}

void nus_dsp_atur_band(NusDspEq *eq, int jumlah,
                       const double *frekuensi, const double *nilai) {
    int i;
    if (!eq || !frekuensi || !nilai) return;
    if (jumlah < 1) jumlah = 1;
    if (jumlah > NUS_DSP_BAND_MAKS) jumlah = NUS_DSP_BAND_MAKS;
    for (i = 0; i < jumlah; i++) {
        eq->target_frekuensi[i] =
            (float)jepit(frekuensi[i], 10.0, 24000.0);
        eq->target_nilai[i] = (float)jepit(nilai[i], -12.0, 12.0);
    }
    eq->target_jumlah = jumlah;
    eq->versi_tulis++;
    /* Terbitkan perubahan; utas audio mengambilnya di blok
       berikutnya. Tanpa lock di jalur audio. */
    __atomic_store_n(&eq->versi_target, eq->versi_tulis,
                     __ATOMIC_RELEASE);
}

void nus_dsp_atur_eq_channel(NusDspEq *eq, int kanal, int aktif,
                             int jumlah,
                             const double *frekuensi,
                             const double *nilai) {
    int i;
    if (!eq || kanal < 0 || kanal > 1 || !frekuensi || !nilai)
        return;
    if (jumlah < 1) jumlah = 1;
    if (jumlah > NUS_DSP_BAND_MAKS) jumlah = NUS_DSP_BAND_MAKS;
    for (i = 0; i < jumlah; i++) {
        eq->channel_frekuensi_target[kanal][i] =
            (float)jepit(frekuensi[i], 10.0, 24000.0);
        eq->channel_nilai_target[kanal][i] =
            (float)jepit(nilai[i], -12.0, 12.0);
    }
    eq->channel_jumlah_target[kanal] = jumlah;
    eq->channel_aktif_target[kanal] = aktif ? 1 : 0;
    eq->channel_versi_tulis[kanal]++;
    __atomic_store_n(&eq->channel_versi_target[kanal],
                     eq->channel_versi_tulis[kanal],
                     __ATOMIC_RELEASE);
}

void nus_dsp_reset(NusDspEq *eq) {
    int i, c, k;
    if (!eq) return;
    for (i = 0; i < NUS_DSP_BAND_MAKS; i++)
        for (c = 0; c < NUS_DSP_KANAL_MAKS; c++)
            for (k = 0; k < 2; k++) eq->keadaan[i][c][k] = 0.0;
    for (c = 0; c < 2; c++)
        for (i = 0; i < NUS_DSP_BAND_MAKS; i++) {
            eq->channel_keadaan[c][i][0] = 0.0;
            eq->channel_keadaan[c][i][1] = 0.0;
        }
    eq->bass_lp1 = eq->bass_lp2 = 0.0;
    eq->bass_env_deteksi = 0.0;
    eq->bass_env_ekor = 0.0;
    eq->bass_lp_sebelum = 0.0;
    eq->pembatas_amplop = 0.0;
    eq->pembatas_gain = 1.0;
    eq->bass_sampel_sejak_silang = 0;
    {
        int t, seksi, cc, kk;
        for (t = 0; t < 8; t++)
            for (seksi = 0; seksi < 2; seksi++)
                for (cc = 0; cc < NUS_DSP_KANAL_MAKS; cc++)
                    for (kk = 0; kk < 2; kk++)
                        eq->xo_keadaan[t][seksi][cc][kk] = 0.0;
        for (t = 0; t < 2; t++)
            for (seksi = 0; seksi < 2; seksi++)
                for (cc = 0; cc < NUS_DSP_KANAL_MAKS; cc++)
                    for (kk = 0; kk < 2; kk++)
                        eq->potong_keadaan[t][seksi][cc][kk] = 0.0;
    }
    {
        int i;
        for (i = 0; i < NUS_DSP_SPEKTRUM_PITA; i++) {
            eq->spektrum_lp[i] = 0.0;
            eq->spektrum_level[i] = 0.0f;
        }
    }
}

void nus_dsp_atur_bass_panjang(NusDspEq *eq, double kekuatan,
                               int ekor) {
    if (!eq) return;
    eq->bass_kekuatan_target =
        (float)jepit(kekuatan, 0.0, 100.0);
    if (ekor < 0) ekor = 0;
    if (ekor > 3) ekor = 3;
    eq->bass_ekor_target = ekor;
}

/* Saturasi lembut khas analog: melengkung halus, membangkitkan
   harmonik ganjil yang hangat tanpa clipping kasar. */
static double saturasi_lembut(double x) {
    return x / sqrt(1.0 + x * x);
}

/* Satu sampel Bass Panjang Bergetar dari masukan mono mentah.
   Deteksi: lowpass dua tingkat ~160 Hz + amplop energi +
   estimasi fundamental dari jarak zero-crossing naik (stabil
   untuk nada bass; dijepit 25-160 Hz lalu dilipat oktaf ke
   daerah sub 30-65 Hz). Ekor: amplop sustain menyerang mengikuti
   energi masuk lalu meluruh eksponensial sesuai pilihan panjang,
   sehingga nada bass pendek menjadi panjang bergetar. Diam masuk
   = ekor meluruh sampai nol, tidak berdengung sendiri. */
int nus_dsp_spektrum(NusDspEq *eq, float *level_keluar) {
    int i, terkuat = 0;
    if (!eq) return 0;
    for (i = 0; i < NUS_DSP_SPEKTRUM_PITA; i++) {
        float v = eq->spektrum_level[i];
        if (level_keluar) level_keluar[i] = v;
        if (v > eq->spektrum_level[terkuat]) terkuat = i;
    }
    return terkuat;
}

/* Spektrum: rantai lowpass oktaf, selisih antar tingkat = pita;
   amplop level per pita (serang 10 ms, lepas 250 ms). */
static void spektrum_sampel(NusDspEq *eq, double mono) {
    static const double fc[NUS_DSP_SPEKTRUM_PITA] = {
        44.0, 88.0, 177.0, 354.0, 707.0,
        1414.0, 2828.0, 5657.0, 11314.0, 20000.0
    };
    double sebelum = 0.0;
    int i;
    for (i = 0; i < NUS_DSP_SPEKTRUM_PITA; i++) {
        double alpha = 1.0 - exp(-2.0 * NUS_PI * fc[i] /
                                 eq->sample_rate);
        double pita, a, tau, level;
        if (alpha > 1.0) alpha = 1.0;
        eq->spektrum_lp[i] += alpha * (mono - eq->spektrum_lp[i]);
        pita = (i == 0) ? eq->spektrum_lp[i]
                        : eq->spektrum_lp[i] - sebelum;
        sebelum = eq->spektrum_lp[i];
        a = mutlak(pita);
        level = (double)eq->spektrum_level[i];
        tau = a > level ? 0.010 : 0.250;
        level += (1.0 - exp(-1.0 / (tau * eq->sample_rate))) *
                 (a - level);
        eq->spektrum_level[i] = (float)level;
    }
}

static double bass_panjang_sampel(NusDspEq *eq, double mono) {
    static const double tau_ekor[4] = {0.18, 0.45, 0.90, 1.60};
    double fs = eq->sample_rate;
    double alpha_lp = 1.0 - exp(-2.0 * NUS_PI * 160.0 / fs);
    double target_kekuatan =
        (double)eq->bass_kekuatan_target / 100.0;
    double sub, hasil;
    int ekor = eq->bass_ekor_target;

    /* Kekuatan dihaluskan (~30 ms) agar perubahan parameter di
       tengah aliran tidak berbunyi klik. */
    eq->bass_kekuatan += (1.0 - exp(-1.0 / (0.030 * fs))) *
                         (target_kekuatan - eq->bass_kekuatan);
    if (eq->bass_kekuatan < 0.0005 && target_kekuatan == 0.0)
        eq->bass_kekuatan = 0.0;

    eq->bass_lp1 += alpha_lp * (mono - eq->bass_lp1);
    eq->bass_lp2 += alpha_lp * (eq->bass_lp1 - eq->bass_lp2);

    /* Amplop deteksi: serang cepat, lepas ~80 ms. */
    {
        double a = mutlak(eq->bass_lp2);
        double tau = a > eq->bass_env_deteksi ? 0.005 : 0.080;
        eq->bass_env_deteksi +=
            (1.0 - exp(-1.0 / (tau * fs))) * (a - eq->bass_env_deteksi);
    }

    /* Estimasi fundamental dari zero-crossing naik sinyal lowpass. */
    eq->bass_sampel_sejak_silang++;
    if (eq->bass_lp_sebelum < 0.0 && eq->bass_lp2 >= 0.0) {
        if (eq->bass_sampel_sejak_silang > 0 &&
            eq->bass_env_deteksi > 0.01) {
            double f = fs / (double)eq->bass_sampel_sejak_silang;
            if (f >= 25.0 && f <= 160.0) {
                double rasio = f / eq->bass_frek_deteksi;
                double bobot = (rasio > 0.7 && rasio < 1.45)
                                   ? 0.35 : 0.65;
                eq->bass_frek_deteksi +=
                    bobot * (f - eq->bass_frek_deteksi);
            }
        }
        eq->bass_sampel_sejak_silang = 0;
    }
    eq->bass_lp_sebelum = eq->bass_lp2;
    if (eq->bass_sampel_sejak_silang > (long)fs)
        eq->bass_sampel_sejak_silang = (long)fs;

    /* Amplop ekor: menyerang mengikuti energi, meluruh sesuai
       panjang pilihan. Di bawah ambang diam, ekor dipadamkan. */
    if (eq->bass_env_deteksi > eq->bass_env_ekor) {
        eq->bass_env_ekor +=
            (1.0 - exp(-1.0 / (0.008 * fs))) *
            (eq->bass_env_deteksi - eq->bass_env_ekor);
    } else {
        if (ekor < 0) ekor = 0;
        if (ekor > 3) ekor = 3;
        eq->bass_env_ekor *= exp(-1.0 / (tau_ekor[ekor] * fs));
    }
    if (eq->bass_env_ekor < 0.002 && eq->bass_env_deteksi < 0.002)
        eq->bass_env_ekor = 0.0;

    if (eq->bass_kekuatan == 0.0 || eq->bass_env_ekor == 0.0) {
        /* Fase tetap berjalan pelan agar mulai lagi tidak klik. */
        eq->bass_fase += 2.0 * NUS_PI * eq->bass_frek_sub / fs;
        if (eq->bass_fase > 2.0 * NUS_PI)
            eq->bass_fase -= 2.0 * NUS_PI;
        return 0.0;
    }

    /* Frekuensi sub: fundamental dilipat ke 30-65 Hz, digeser
       halus (~40 ms) saat nada berubah agar tidak klik. */
    {
        double f = eq->bass_frek_deteksi;
        while (f > 65.0) f *= 0.5;
        while (f < 30.0) f *= 2.0;
        eq->bass_frek_sub +=
            (1.0 - exp(-1.0 / (0.040 * fs))) * (f - eq->bass_frek_sub);
    }
    eq->bass_fase += 2.0 * NUS_PI * eq->bass_frek_sub / fs;
    if (eq->bass_fase > 2.0 * NUS_PI) eq->bass_fase -= 2.0 * NUS_PI;

    sub = sin(eq->bass_fase);
    /* Sub dalam + harmonik ke-2 (hentakan/kehangatan 60-130 Hz)
       + saturasi lembut (harmonik ganjil 90-195 Hz, daerah hangat
       120-250 Hz) + hentakan dari bass asli yang disaturasi
       ringan selama nada masuk masih ada. */
    /* Dihaluskan v16: sub dominan bersih, harmonik dan
     * saturasi dikurangi agar hangat tidak kasar. */
    /* v19 lebih lembut lagi: sub bersih dominan, harmonik
     * dan saturasi kecil, hentakan halus. Bass bulat hangat
     * panjang bergetar, tidak agresif/kasar. */
    hasil = eq->bass_kekuatan * eq->bass_env_ekor *
            (0.72 * sub + 0.12 * sin(2.0 * eq->bass_fase) +
             0.05 * saturasi_lembut(1.1 * sub));
    hasil += eq->bass_kekuatan * 0.15 *
             saturasi_lembut(0.9 * eq->bass_lp2);
    return hasil;
}

void nus_dsp_atur_gain_keluaran(NusDspEq *eq, double gain) {
    if (!eq) return;
    /* v36: gain besar boleh masuk, tetapi pembatas analog
     * akhir di nus_dsp_proses (sesudah gain ini) yang
     * menahan puncak secara halus, bukan jepitan PCM16. */
    eq->gain_keluaran_target = (float)jepit(gain, 0.0, 64.0);
}

void nus_dsp_atur_gema(NusDspEq *eq, int nyala, double waktu_ms,
                       double campuran_persen) {
    if (!eq) return;
    nus_gema_atur(&eq->gema, nyala, waktu_ms, campuran_persen);
}

void nus_dsp_atur_pembatas(NusDspEq *eq, int aktif) {
    if (eq) eq->pembatas_aktif = aktif ? 1 : 0;
}

/* Lutut lunak analog akhir (v36): linear penuh di bawah
   0,85, di atasnya melengkung sangat halus mendekati 0,98.
   Ini hanya pengaman transien; penahan utama adalah
   pembatas amplop di bawah yang mengurangi gain secara
   perlahan, sehingga bentuk gelombang tidak terpotong dan
   distorsi harmonik tetap rendah walau Volume DSP 200. */
static double batasi_lunak(double x) {
    double a = mutlak(x);
    double u, y;
    if (a <= 0.85) return x;
    u = (a - 0.85) / 0.13;
    y = 0.85 + 0.13 * (u / (1.0 + u));
    return x < 0.0 ? -y : y;
}

/* Pembatas analog akhir satu frame stereo (v36), dipanggil
   SESUDAH gain keluaran (termasuk Volume DSP bos). Amplop
   puncak menyerang cepat dan melepas perlahan; gain pengurang
   dihaluskan (serang ~2 ms, lepas ~120 ms) agar tidak
   memodulasi gelombang (penyebab suara pecah). Ambang
   0,89 (-1 dBFS): di bawahnya tidak disentuh sama sekali. */
static void pembatas_analog_frame(NusDspEq *eq, float *frame_sampel) {
    double puncak = 0.0, target = 1.0, alpha;
    int c;
    for (c = 0; c < eq->kanal; c++) {
        double a = mutlak((double)frame_sampel[c]);
        if (a == a && a > puncak) puncak = a;
    }
    {
        double lepas = 1.0 - 1.0 / (0.150 * eq->sample_rate);
        eq->pembatas_amplop *= lepas;
        if (puncak > eq->pembatas_amplop)
            eq->pembatas_amplop = puncak;
    }
    if (eq->pembatas_amplop > 0.89)
        target = 0.89 / eq->pembatas_amplop;
    if (target < eq->pembatas_gain)
        alpha = 1.0 / (0.002 * eq->sample_rate);   /* serang */
    else
        alpha = 1.0 / (0.120 * eq->sample_rate);   /* lepas */
    if (alpha > 1.0) alpha = 1.0;
    eq->pembatas_gain += alpha * (target - eq->pembatas_gain);
    for (c = 0; c < eq->kanal; c++) {
        double x = (double)frame_sampel[c] * eq->pembatas_gain;
        frame_sampel[c] = (float)batasi_lunak(x);
    }
}

void nus_dsp_atur_mixer(NusDspEq *eq, double kiri, double kanan,
                        double keseimbangan) {
    if (!eq) return;
    eq->mixer_volume_target[0] = (float)jepit(kiri, 0.0, 200.0);
    eq->mixer_volume_target[1] = (float)jepit(kanan, 0.0, 200.0);
    eq->mixer_keseimbangan_target =
        keseimbangan < 0.0 ? -1.0f :
        keseimbangan > 0.0 ? 1.0f : 0.0f;
}
static double mixer_gain_target(NusDspEq *eq, int kanal) {
    /* Volume 0-200 normal 100: linear volume/100,
       200 = 2x lembut, 0 = mati. */
    double gain = jepit(eq->mixer_volume_target[kanal],
                        0.0, 200.0) / 100.0;
    if (eq->mixer_keseimbangan_target < 0.0 && kanal == 1)
        gain *= 0.5;
    if (eq->mixer_keseimbangan_target > 0.0 && kanal == 0)
        gain *= 0.5;
    return gain;
}
void nus_dsp_atur_kompresor(NusDspEq *eq, int nyala,
                            double ambang, double rasio,
                            double serang_ms, double lepas_ms,
                            int lutut_lembut, double penguat_db) {
    if (!eq) return;
    eq->komp_nyala_target = nyala ? 1 : 0;
    eq->komp_ambang_target = (float)jepit(ambang, -60.0, 0.0);
    eq->komp_rasio_target = (float)jepit(rasio, 1.0, 20.0);
    eq->komp_serang_target = (float)jepit(serang_ms, 0.1, 200.0);
    eq->komp_lepas_target = (float)jepit(lepas_ms, 10.0, 2000.0);
    eq->komp_lutut_lembut_target = lutut_lembut ? 1 : 0;
    eq->komp_penguat_target = (float)jepit(penguat_db, 0.0, 12.0);
}
/* Gain kompresor analog untuk satu frame (detektor puncak
   terhubung antar kanal). Kurva lutut lembut/keras baku,
   amplop serang/lepas satu kutub, penguat akhir. */
static double kompresor_gain(NusDspEq *eq, double puncak) {
    double tau, alpha, level_db, lebih, pengurangan, target_db;
    if (!eq->komp_nyala_target) {
        eq->komp_gain_db = 0.0;
        eq->komp_amplop = 0.0;
        return 1.0;
    }
    tau = puncak > eq->komp_amplop
        ? eq->komp_serang_target : eq->komp_lepas_target;
    alpha = exp(-1.0 / (tau * 0.001 * eq->sample_rate));
    eq->komp_amplop = alpha * eq->komp_amplop +
                      (1.0 - alpha) * puncak;
    level_db = 20.0 * log(eq->komp_amplop + 1e-12) / log(10.0);
    lebih = level_db - eq->komp_ambang_target;
    if (eq->komp_lutut_lembut_target && lebih > -6.0 &&
        lebih < 6.0) {
        double x = lebih + 6.0;
        pengurangan = (1.0 - 1.0 / eq->komp_rasio_target) *
                      x * x / 24.0;
    } else if (lebih > 0.0) {
        pengurangan = lebih *
                      (1.0 - 1.0 / eq->komp_rasio_target);
    } else {
        pengurangan = 0.0;
    }
    target_db = eq->komp_penguat_target - pengurangan;
    eq->komp_gain_db += eq->alpha_halus *
                        (target_db - eq->komp_gain_db);
    return pow(10.0, eq->komp_gain_db / 20.0);
}

void nus_dsp_proses(NusDspEq *eq, float *sampel, int jumlah_frame) {
    int versi, frame, i, c, k;
    if (!eq || !sampel || jumlah_frame <= 0) return;

    segarkan_titik_crossover(eq);
    segarkan_potong_frekuensi(eq);
    versi = __atomic_load_n(&eq->versi_target, __ATOMIC_ACQUIRE);
    if (versi != eq->versi_terpakai) {
        segarkan_target(eq);
        eq->versi_terpakai = versi;
    }
    {
        int ch;
        for (ch = 0; ch < 2; ch++) {
            int vch = __atomic_load_n(
                &eq->channel_versi_target[ch], __ATOMIC_ACQUIRE);
            if (vch != eq->channel_versi_terpakai[ch]) {
                segarkan_target_channel(eq, ch);
                eq->channel_versi_terpakai[ch] = vch;
            }
        }
    }

    for (frame = 0; frame < jumlah_frame; frame++) {
        /* Haluskan koefisien menuju target, per sampel. */
        for (i = 0; i < NUS_DSP_BAND_MAKS; i++) {
            double selisih_terbesar = 0.0;
            if (!eq->bergerak[i]) continue;
            for (k = 0; k < 5; k++) {
                double d = eq->koef_target[i][k] -
                           eq->koef_saat_ini[i][k];
                eq->koef_saat_ini[i][k] += eq->alpha_halus * d;
                if (mutlak(d) > selisih_terbesar)
                    selisih_terbesar = mutlak(d);
            }
            if (selisih_terbesar < 1e-9) {
                for (k = 0; k < 5; k++)
                    eq->koef_saat_ini[i][k] = eq->koef_target[i][k];
                eq->bergerak[i] = 0;
            }
        }

        {
            int ch;
            for (ch = 0; ch < 2; ch++)
                for (i = 0; i < NUS_DSP_BAND_MAKS; i++) {
                    double selisih = 0.0;
                    if (!eq->channel_bergerak[ch][i]) continue;
                    for (k = 0; k < 5; k++) {
                        double d = eq->channel_koef_target[ch][i][k] -
                            eq->channel_koef_saat_ini[ch][i][k];
                        eq->channel_koef_saat_ini[ch][i][k] +=
                            eq->alpha_halus * d;
                        if (mutlak(d) > selisih) selisih = mutlak(d);
                    }
                    if (selisih < 1e-9) {
                        for (k = 0; k < 5; k++)
                            eq->channel_koef_saat_ini[ch][i][k] =
                                eq->channel_koef_target[ch][i][k];
                        eq->channel_bergerak[ch][i] = 0;
                    }
                }
        }

        {
            double mono = 0.0, bass;
            int c0;
            for (c0 = 0; c0 < eq->kanal; c0++) {
                double v = (double)sampel[frame * eq->kanal + c0];
                if (v == v) mono += v;
            }
            mono /= (double)eq->kanal;
            {
                double puncak = 0.0;
                for (c0 = 0; c0 < eq->kanal; c0++) {
                    double v = mutlak((double)
                        sampel[frame * eq->kanal + c0]);
                    if (v == v && v > puncak) puncak = v;
                }
                eq->komp_gain_frame = kompresor_gain(eq, puncak);
            }
            spektrum_sampel(eq, jepit(mono, -4.0, 4.0));
            bass = bass_panjang_sampel(eq, jepit(mono, -4.0, 4.0));
            for (c = 0; c < eq->kanal; c++) {
            double x = (double)sampel[frame * eq->kanal + c];
            if (!(x == x)) x = 0.0;          /* NaN tidak meracuni */
            x = jepit(x, -4.0, 4.0);
            for (i = 0; i < NUS_DSP_BAND_MAKS; i++) {
                const double *koef = eq->koef_saat_ini[i];
                double *s = eq->keadaan[i][c];
                double y;
                if (koef_sama_identitas(koef)) continue;
                /* Biquad Direct Form II transposed. */
                y = koef[0] * x + s[0];
                s[0] = koef[1] * x - koef[3] * y + s[1];
                s[1] = koef[2] * x - koef[4] * y;
                if (mutlak(s[0]) < 1e-18) s[0] = 0.0;
                if (mutlak(s[1]) < 1e-18) s[1] = 0.0;
                x = y;
            }
            if (c < 2) {
                for (i = 0; i < NUS_DSP_BAND_MAKS; i++) {
                    const double *koef =
                        eq->channel_koef_saat_ini[c][i];
                    double *s = eq->channel_keadaan[c][i];
                    double y;
                    if (koef_sama_identitas(koef)) continue;
                    y = koef[0] * x + s[0];
                    s[0] = koef[1] * x - koef[3] * y + s[1];
                    s[1] = koef[2] * x - koef[4] * y;
                    if (mutlak(s[0]) < 1e-18) s[0] = 0.0;
                    if (mutlak(s[1]) < 1e-18) s[1] = 0.0;
                    x = y;
                }
            }
            {
                int seksi;
                for (seksi = 0; seksi < 2; seksi++) {
                    x = biquad_sampel(eq->potong_koef[0][seksi],
                                      eq->potong_keadaan[0][seksi][c],
                                      x);
                    x = biquad_sampel(eq->potong_koef[1][seksi],
                                      eq->potong_keadaan[1][seksi][c],
                                      x);
                }
            }
            x = crossover_sampel(eq, c, x);
            if (eq->komp_nyala_target) {
                /* Kehangatan analog secukupnya: campuran
                   saturasi lembut kecil, tidak kasar. */
                x = x * eq->komp_gain_frame;
                x = 0.92 * x + 0.08 * saturasi_lembut(1.2 * x);
            }
            x += bass;
            {
                double target = mixer_gain_target(eq, c);
                eq->mixer_gain[c] += eq->alpha_halus *
                    (target - eq->mixer_gain[c]);
                x *= eq->mixer_gain[c];
            }
            x = nus_gema_sampel(&eq->gema, c, x);
            sampel[frame * eq->kanal + c] = (float)x;
            }
        }
        /* v36: gain kompensasi kecil diterapkan sekali per
           frame, LALU pembatas analog akhir menahan
           puncak. Pengangkat utama adalah indeks volume
           HP (kolom Volume DSP), bukan gain digital. */
        eq->gain_keluaran += eq->alpha_halus *
            ((double)eq->gain_keluaran_target -
             eq->gain_keluaran);
        {
            int c;
            for (c = 0; c < eq->kanal; c++)
                sampel[frame * eq->kanal + c] =
                    (float)((double)sampel[frame * eq->kanal + c] *
                            eq->gain_keluaran);
            if (eq->pembatas_aktif)
                pembatas_analog_frame(
                    eq, sampel + frame * eq->kanal);
        }
    }
}
