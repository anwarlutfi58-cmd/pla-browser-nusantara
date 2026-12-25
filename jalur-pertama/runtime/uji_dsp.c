/* Uji host mesin DSP murni Nusantara. Lihat dsp.h. */
#define _POSIX_C_SOURCE 199309L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "dsp.h"

static int gagal = 0;

static void periksa(int kondisi, const char *nama) {
    printf("  [%s] %s\n", kondisi ? "LULUS" : "GAGAL", nama);
    if (!kondisi) gagal++;
}

static void buat_frekuensi(double *f, int jumlah) {
    int i;
    for (i = 0; i < jumlah; i++)
        f[i] = 20.0 * pow(1000.0, (double)i / (double)(jumlah - 1));
}

static int band_terdekat(const double *f, int jumlah, double target) {
    int i, terbaik = 0;
    for (i = 1; i < jumlah; i++)
        if (fabs(log(f[i] / target)) < fabs(log(f[terbaik] / target)))
            terbaik = i;
    return terbaik;
}

static void isi_sinus(float *buf, int frame, int kanal, double freq,
                      double amp, double fs) {
    int i, c;
    for (i = 0; i < frame; i++) {
        double x = amp * sin(2.0 * 3.141592653589793 * freq * i / fs);
        for (c = 0; c < kanal; c++) buf[i * kanal + c] = (float)x;
    }
}

static double rms(const float *buf, int awal, int frame, int kanal) {
    double jumlah = 0.0;
    int i;
    for (i = awal; i < awal + frame; i++) {
        double x = buf[i * kanal];
        jumlah += x * x;
    }
    return sqrt(jumlah / frame);
}

static void proses_blok(NusDspEq *eq, float *buf, int frame, int kanal,
                        int ukuran_blok) {
    int i;
    for (i = 0; i < frame; i += ukuran_blok) {
        int n = frame - i < ukuran_blok ? frame - i : ukuran_blok;
        nus_dsp_proses(eq, buf + i * kanal, n);
    }
}

/* Gain terukur (dB) nada sinus freq_uji saat satu band bernilai
   nilai_band dan band lain datar. */
static double ukur_gain(int jumlah, int band, double nilai_band,
                        double freq_uji) {
    const double fs = 48000.0;
    const int frame = 48000;
    double f[64], nilai[64];
    float *buf = malloc(sizeof(float) * frame);
    NusDspEq eq;
    int i;
    double hasil;
    buat_frekuensi(f, jumlah);
    for (i = 0; i < jumlah; i++) nilai[i] = 0.0;
    nilai[band] = nilai_band;
    nus_dsp_siapkan(&eq, fs, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
    nus_dsp_atur_band(&eq, jumlah, f, nilai);
    isi_sinus(buf, frame, 1, freq_uji, 0.1, fs);
    proses_blok(&eq, buf, frame, 1, 256);
    hasil = 20.0 * log10(rms(buf, frame / 2, frame / 2, 1) /
                         (0.1 / sqrt(2.0)));
    free(buf);
    return hasil;
}

static unsigned int acak_keadaan = 22222u;
static double acak(void) { /* LCG deterministik, -1..1 */
    acak_keadaan = acak_keadaan * 1664525u + 1013904223u;
    return ((acak_keadaan >> 8) & 0xffffff) / 8388608.0 - 1.0;
}

int main(void) {
    double f16[16];
    int band;
    double g;

    buat_frekuensi(f16, 16);
    band = band_terdekat(f16, 16, 1000.0);
    printf("Band uji: indeks %d, %.1f Hz (dari 16 band)\n", band,
           f16[band]);

    printf("1) Gain di frekuensi tengah band\n");
    g = ukur_gain(16, band, 12.0, f16[band]);
    printf("  nilai +12 dB: %+.2f dB (target +12)\n", g);
    periksa(fabs(g - 12.0) < 0.6, "nilai +12 dB naik mendekati +12 dB");
    g = ukur_gain(16, band, -12.0, f16[band]);
    printf("  nilai -12 dB: %+.2f dB (target -12)\n", g);
    periksa(fabs(g + 12.0) < 0.6, "nilai -12 dB turun mendekati -12 dB");
    g = ukur_gain(16, band, 0.0, f16[band]);
    printf("  nilai 0 dB:  %+.3f dB (target 0)\n", g);
    periksa(fabs(g) < 0.2, "nilai 0 dB datar ~0 dB");

    printf("2) Pengaruh ke band lain (band uji +12 dB)\n");
    g = ukur_gain(16, band, 12.0, f16[band + 1]);
    printf("  tetangga sebelah %.1f Hz: %+.2f dB\n", f16[band + 1], g);
    periksa(g > 0.0 && g < 6.0, "tetangga sebelah berubah wajar (<6 dB)");
    g = ukur_gain(16, band, 12.0, f16[band + 6]);
    printf("  band jauh %.1f Hz:       %+.3f dB\n", f16[band + 6], g);
    periksa(fabs(g) < 1.0, "band jauh hampir tidak berubah (<1 dB)");

    printf("3) 32 band semua +12 dB, noise stereo\n");
    {
        const int frame = 96000;
        double f[32], nilai[32];
        float *buf = malloc(sizeof(float) * frame * 2);
        NusDspEq eq;
        int i, ada_nan = 0;
        double puncak = 0.0;
        buat_frekuensi(f, 32);
        for (i = 0; i < 32; i++) nilai[i] = 12.0;
        for (i = 0; i < frame * 2; i++) buf[i] = (float)(0.5 * acak());
        nus_dsp_siapkan(&eq, 48000.0, 2);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
        nus_dsp_atur_band(&eq, 32, f, nilai);
        proses_blok(&eq, buf, frame, 2, 256);
        for (i = 0; i < frame * 2; i++) {
            if (!(buf[i] == buf[i])) ada_nan = 1;
            if (fabs(buf[i]) > puncak) puncak = fabs(buf[i]);
        }
        printf("  puncak keluaran %.4f, RMS %.4f, NaN %s\n", puncak,
               rms(buf, frame / 2, frame / 2, 2),
               ada_nan ? "ADA" : "tidak ada");
        periksa(!ada_nan, "tidak ada NaN");
        periksa(puncak <= 1.0 && puncak > 0.5,
                "pembatas lunak menahan puncak <= 1,0");
        /* Reset: masuk diam, keluar harus diam persis. */
        nus_dsp_reset(&eq);
        memset(buf, 0, sizeof(float) * 4096);
        nus_dsp_proses(&eq, buf, 2048);
        periksa(rms(buf, 0, 2048, 2) == 0.0, "reset: diam masuk, diam keluar");
        free(buf);
    }

    printf("4) Perubahan real-time 0 -> +12 dB di tengah aliran\n");
    {
        const int frame = 48000, blok = 128, titik = 24000;
        double nilai[16];
        float *buf = malloc(sizeof(float) * frame);
        NusDspEq eq;
        int i;
        double rms_sebelum, rms_blok_pertama, rms_akhir;
        double delta_sebelum = 0.0, delta_ubah = 0.0, delta_akhir = 0.0;
        for (i = 0; i < 16; i++) nilai[i] = 0.0;
        nus_dsp_siapkan(&eq, 48000.0, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
        nus_dsp_atur_band(&eq, 16, f16, nilai);
        isi_sinus(buf, frame, 1, f16[band], 0.1, 48000.0);
        for (i = 0; i < titik; i += blok)
            nus_dsp_proses(&eq, buf + i,
                           titik - i < blok ? titik - i : blok);
        rms_sebelum = rms(buf, titik - blok, blok, 1);
        nilai[band] = 12.0;
        nus_dsp_atur_band(&eq, 16, f16, nilai); /* seperti geser kolom */
        for (i = titik; i < frame; i += blok)
            nus_dsp_proses(&eq, buf + i,
                           frame - i < blok ? frame - i : blok);
        rms_blok_pertama = rms(buf, titik, blok, 1);
        rms_akhir = rms(buf, frame - 4800, 4800, 1);
        for (i = titik - 4800; i < titik; i++)
            if (fabs(buf[i] - buf[i - 1]) > delta_sebelum)
                delta_sebelum = fabs(buf[i] - buf[i - 1]);
        for (i = titik; i < titik + 2400; i++)
            if (fabs(buf[i] - buf[i - 1]) > delta_ubah)
                delta_ubah = fabs(buf[i] - buf[i - 1]);
        for (i = frame - 4800; i < frame; i++)
            if (fabs(buf[i] - buf[i - 1]) > delta_akhir)
                delta_akhir = fabs(buf[i] - buf[i - 1]);
        printf("  RMS blok sebelum %.4f, blok pertama sesudah %.4f, "
               "akhir %.4f (gain akhir %+.2f dB)\n",
               rms_sebelum, rms_blok_pertama, rms_akhir,
               20.0 * log10(rms_akhir / (0.1 / sqrt(2.0))));
        printf("  lonjakan sampel maks: sebelum %.4f, saat berubah %.4f, "
               "steady akhir %.4f\n",
               delta_sebelum, delta_ubah, delta_akhir);
        periksa(rms_blok_pertama > rms_sebelum * 1.03,
                "berlaku mulai blok berikutnya");
        periksa(fabs(20.0 * log10(rms_akhir / (0.1 / sqrt(2.0))) - 12.0) <
                    1.0,
                "gain akhir mendekati +12 dB");
        periksa(delta_ubah < delta_akhir * 1.5 + 0.005,
                "tanpa klik: lonjakan saat berubah sebanding steady");
        free(buf);
    }

    printf("5) Kinerja: 10 detik stereo 48 kHz, 32 band aktif\n");
    {
        const int frame = 480000;
        double f[32], nilai[32];
        float *buf = malloc(sizeof(float) * frame * 2);
        NusDspEq eq;
        int i;
        struct timespec t0, t1;
        double ms;
        buat_frekuensi(f, 32);
        for (i = 0; i < 32; i++) nilai[i] = (i % 2) ? 6.0 : -6.0;
        for (i = 0; i < frame; i++) {
            double x = 0.3 * sin(2.0 * 3.141592653589793 * 440.0 * i /
                                 48000.0) +
                       0.2 * acak();
            buf[i * 2] = (float)x;
            buf[i * 2 + 1] = (float)(0.8 * x);
        }
        nus_dsp_siapkan(&eq, 48000.0, 2);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
        nus_dsp_atur_band(&eq, 32, f, nilai);
        clock_gettime(CLOCK_MONOTONIC, &t0);
        proses_blok(&eq, buf, frame, 2, 256);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        ms = (t1.tv_sec - t0.tv_sec) * 1000.0 +
             (t1.tv_nsec - t0.tv_nsec) / 1e6;
        printf("  waktu proses %.1f ms untuk 10000 ms audio "
               "(%.0fx real-time), RMS akhir %.4f\n",
               ms, 10000.0 / ms, rms(buf, frame - 4800, 4800, 2));
        /* Batas kecepatan: build produk -O2 tanpa sanitizer
         * terukur ~3,6 detik untuk 10 detik audio di host
         * ini. Di bawah ASAN/UBSAN instrumentasi memperlambat
         * 2-3x dan host bersama bisa terbebani agen lain,
         * jadi batas ASAN dilonggarkan 2,5x; yang dijaga di
         * sini adalah tidak ada ledakan biaya, bukan angka
         * produk. */
#if defined(__SANITIZE_ADDRESS__)
        periksa(ms < 25000.0,
                "lebih cepat dari real-time (batas ASAN 2,5x)");
#else
        periksa(ms < 10000.0, "lebih cepat dari real-time");
#endif
        free(buf);
    }


    printf("6) Bass Panjang Bergetar: nada pendek jadi ekor panjang\n");
    {
        /* Nada 45/60 Hz hanya 0,15 detik, lalu diam. Ukur RMS
           ekor sesudah nada berhenti untuk tiap panjang ekor. */
        const double fs = 48000.0;
        const int frame = 48000 * 4, ledak = 7200;
        static const char *nama_ekor[4] = {
            "pendek", "sedang", "panjang", "sangat panjang"};
        double rms_ekor[4];
        int e, uji;
        for (uji = 0; uji < 2; uji++) {
            double freq = uji == 0 ? 45.0 : 60.0;
            for (e = 0; e < 4; e++) {
                float *buf = malloc(sizeof(float) * frame);
                NusDspEq eq;
                int i, ada_nan = 0;
                double puncak = 0.0;
                for (i = 0; i < frame; i++)
                    buf[i] = i < ledak
                        ? (float)(0.5 * sin(2.0 * 3.141592653589793 *
                                            freq * i / fs))
                        : 0.0f;
                nus_dsp_siapkan(&eq, fs, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
                nus_dsp_atur_bass_panjang(&eq, 80.0, e);
                proses_blok(&eq, buf, frame, 1, 256);
                for (i = 0; i < frame; i++) {
                    if (!(buf[i] == buf[i])) ada_nan = 1;
                    if (fabs(buf[i]) > puncak) puncak = fabs(buf[i]);
                }
                /* Ekor 0,5-1,0 detik sesudah nada berhenti. */
                rms_ekor[e] = rms(buf, ledak + 24000, 24000, 1);
                printf("  %.0f Hz ekor %-14s RMS ekor 0,5-1,0 dtk "
                       "sesudah nada: %.4f, puncak %.3f\n",
                       freq, nama_ekor[e], rms_ekor[e], puncak);
                periksa(!ada_nan && puncak <= 1.0,
                        "tanpa NaN, puncak tertahan pembatas");
                free(buf);
            }
            periksa(rms_ekor[3] > rms_ekor[2] &&
                    rms_ekor[2] > rms_ekor[1] &&
                    rms_ekor[1] > rms_ekor[0],
                    "ekor lebih panjang = bertahan lebih lama");
            periksa(rms_ekor[2] > 0.02,
                    "ekor panjang masih terdengar 0,5-1,0 dtk sesudah nada pendek");
        }
        /* Harmonik hangat + peluruhan halus + diam tetap diam. */
        {
            float *buf = malloc(sizeof(float) * frame);
            NusDspEq eq;
            int i;
            double re1 = 0, im1 = 0, re3 = 0, im3 = 0, mag1, mag3;
            double rms_awal, rms_tengah, rms_akhir;
            for (i = 0; i < frame; i++)
                buf[i] = i < ledak
                    ? (float)(0.5 * sin(2.0 * 3.141592653589793 *
                                        45.0 * i / fs))
                    : 0.0f;
            nus_dsp_siapkan(&eq, fs, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
            nus_dsp_atur_bass_panjang(&eq, 80.0, 2);
            proses_blok(&eq, buf, frame, 1, 256);
            for (i = ledak + 12000; i < ledak + 36000; i++) {
                double ph = 2.0 * 3.141592653589793 * 45.0 * i / fs;
                re1 += buf[i] * cos(ph); im1 += buf[i] * sin(ph);
                re3 += buf[i] * cos(3 * ph); im3 += buf[i] * sin(3 * ph);
            }
            mag1 = sqrt(re1 * re1 + im1 * im1);
            mag3 = sqrt(re3 * re3 + im3 * im3);
            printf("  harmonik ekor 45 Hz: dasar %.1f, harmonik-3 "
                   "(135 Hz) %.1f (%.1f%%)\n",
                   mag1, mag3, 100.0 * mag3 / mag1);
            periksa(mag3 > mag1 * 0.005 && mag3 < mag1 * 0.6,
                    "harmonik hangat terukur, tidak berlebihan");
            rms_awal = rms(buf, ledak + 4800, 9600, 1);
            rms_tengah = rms(buf, ledak + 48000, 9600, 1);
            rms_akhir = rms(buf, frame - 9600, 9600, 1);
            printf("  peluruhan ekor: awal %.4f, +1 dtk %.4f, "
                   "akhir %.5f\n", rms_awal, rms_tengah, rms_akhir);
            periksa(rms_awal > rms_tengah && rms_tengah > rms_akhir &&
                    rms_akhir < 0.01,
                    "ekor meluruh halus sampai hampir diam");
            free(buf);
            /* Diam masuk = diam keluar persis. */
            buf = calloc(frame, sizeof(float));
            nus_dsp_siapkan(&eq, fs, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
            nus_dsp_atur_bass_panjang(&eq, 100.0, 3);
            proses_blok(&eq, buf, 48000, 1, 256);
            periksa(rms(buf, 0, 48000, 1) == 0.0,
                    "diam masuk, diam keluar (tidak berdengung)");
            free(buf);
        }
        /* Ubah kekuatan di tengah aliran tanpa klik besar. */
        {
            float *buf = malloc(sizeof(float) * 96000);
            NusDspEq eq;
            int i;
            double delta_ubah = 0.0, delta_steady = 0.0;
            isi_sinus(buf, 96000, 1, 50.0, 0.4, fs);
            nus_dsp_siapkan(&eq, fs, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
            nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
            proses_blok(&eq, buf, 48000, 1, 256);
            nus_dsp_atur_bass_panjang(&eq, 100.0, 3);
            proses_blok(&eq, buf + 48000, 48000, 1, 256);
            for (i = 48000; i < 52800; i++)
                if (fabs(buf[i] - buf[i - 1]) > delta_ubah)
                    delta_ubah = fabs(buf[i] - buf[i - 1]);
            for (i = 91200; i < 96000; i++)
                if (fabs(buf[i] - buf[i - 1]) > delta_steady)
                    delta_steady = fabs(buf[i] - buf[i - 1]);
            printf("  ubah kekuatan 0->100: lonjakan maks %.4f, "
                   "steady %.4f\n", delta_ubah, delta_steady);
            periksa(delta_ubah < delta_steady * 1.6 + 0.01,
                    "ubah parameter tanpa klik besar");
            free(buf);
        }
    }

    printf("7) Analisis spektrum 10 pita\n");
    {
        float *buf = malloc(sizeof(float) * 48000);
        float level[10];
        NusDspEq eq;
        int terkuat;
        isi_sinus(buf, 48000, 1, 1000.0, 0.5, 48000.0);
        nus_dsp_siapkan(&eq, 48000.0, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
        proses_blok(&eq, buf, 48000, 1, 256);
        terkuat = nus_dsp_spektrum(&eq, level);
        printf("  nada 1000 Hz: pita terkuat indeks %d level %.3f\n",
               terkuat, level[terkuat]);
        periksa(terkuat == 5, "1000 Hz terdeteksi di pita 1 kHz");
        isi_sinus(buf, 48000, 1, 45.0, 0.5, 48000.0);
        nus_dsp_siapkan(&eq, 48000.0, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
        proses_blok(&eq, buf, 48000, 1, 256);
        terkuat = nus_dsp_spektrum(&eq, level);
        printf("  nada 45 Hz: pita terkuat indeks %d level %.3f\n",
               terkuat, level[terkuat]);
        periksa(terkuat <= 1, "45 Hz terdeteksi di pita bass");
        free(buf);
    }

    printf("8) Crossover Sub/Low/Mid/High LR24\n");
    {
        /* Volume jalur 200 (2x) lain 0 (tanpa tambahan):
           jalur benar paling keras. Semua 0 datar. */
        static const double nada[4] = {40.0, 150.0, 1000.0,
                                       8000.0};
        static const int jalur_benar[4] = {0, 1, 2, 3};
        int t, j;
        for (t = 0; t < 4; t++) {
            double rms_jalur[4];
            for (j = 0; j < 4; j++) {
                float *buf = malloc(sizeof(float) * 48000);
                NusDspEq eq;
                double v[4] = {0, 0, 0, 0};
                v[j] = 200.0;
                isi_sinus(buf, 48000, 1, nada[t], 0.2, 48000.0);
                nus_dsp_siapkan(&eq, 48000.0, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
                nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
                {
                    double titik[4] = {75, 250, 4500, 5000};
                    nus_dsp_atur_titik_crossover(&eq, titik, 12.0);
                }
                nus_dsp_atur_crossover(&eq, v[0], v[1], v[2], v[3]);
                proses_blok(&eq, buf, 48000, 1, 256);
                rms_jalur[j] = rms(buf, 24000, 24000, 1);
                free(buf);
            }
            printf("  nada %.0f Hz RMS Sub=%.4f Low=%.4f Mid=%.4f "
                   "High=%.4f\n", nada[t], rms_jalur[0],
                   rms_jalur[1], rms_jalur[2], rms_jalur[3]);
            {
                int benar = jalur_benar[t], ok = 1;
                for (j = 0; j < 4; j++)
                    if (j != benar &&
                        rms_jalur[benar] < rms_jalur[j] * 1.5)
                        ok = 0;
                periksa(ok, "nada dominan di jalur crossover benar");
            }
        }
        {
            float *buf = malloc(sizeof(float) * 48000);
            NusDspEq eq;
            double keluar;
            isi_sinus(buf, 48000, 1, 1000.0, 0.5, 48000.0);
            nus_dsp_siapkan(&eq, 48000.0, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
            nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
            nus_dsp_atur_crossover(&eq, 0, 0, 0, 0);
            proses_blok(&eq, buf, 48000, 1, 256);
            keluar = rms(buf, 24000, 24000, 1);
            printf("  semua 0: RMS keluar %.4f (masuk %.4f)\n",
                   keluar, 0.5 / sqrt(2.0));
            periksa(fabs(keluar - 0.5 / sqrt(2.0)) <
                    0.08 * 0.5 / sqrt(2.0),
                    "crossover semua 0 datar seperti foto");
            free(buf);
        }
    }

    printf("9) Titik + kemiringan crossover pilihan pengguna\n");
    {
        /* Nada 70 Hz, hanya Sub 100: titik Sub 90 harus jauh
           lebih keras daripada titik 50. Kemiringan 24 harus
           memisahkan lebih tegas daripada 6 pada nada 150 Hz
           di jalur Sub. */
        double rms_titik[2], rms_miring[2];
        static const double titik_sub[2] = {50.0, 75.0};
        static const double miring[2] = {6.0, 24.0};
        int t;
        for (t = 0; t < 2; t++) {
            float *buf = malloc(sizeof(float) * 48000);
            NusDspEq eq;
            double titik[4] = {titik_sub[t], 250, 4500, 5000};
            isi_sinus(buf, 48000, 1, 70.0, 0.2, 48000.0);
            nus_dsp_siapkan(&eq, 48000.0, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
            nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
            nus_dsp_atur_crossover(&eq, 200, 0, 0, 0);
            nus_dsp_atur_titik_crossover(&eq, titik, 12.0);
            proses_blok(&eq, buf, 48000, 1, 256);
            rms_titik[t] = rms(buf, 24000, 24000, 1);
            free(buf);
        }
        printf("  70 Hz Sub titik50 RMS=%.4f titik75 RMS=%.4f\n",
               rms_titik[0], rms_titik[1]);
        periksa(rms_titik[1] > rms_titik[0] * 1.5,
                "titik Sub pilihan mengubah cutoff DSP");
        for (t = 0; t < 2; t++) {
            float *buf = malloc(sizeof(float) * 48000);
            NusDspEq eq;
            double titik[4] = {75, 250, 4500, 5000};
            isi_sinus(buf, 48000, 1, 150.0, 0.2, 48000.0);
            nus_dsp_siapkan(&eq, 48000.0, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
            nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
            nus_dsp_atur_crossover(&eq, 200, 0, 0, 0);
            nus_dsp_atur_titik_crossover(&eq, titik, miring[t]);
            proses_blok(&eq, buf, 48000, 1, 256);
            rms_miring[t] = rms(buf, 24000, 24000, 1);
            free(buf);
        }
        printf("  150 Hz Sub miring6 RMS=%.4f miring24 RMS=%.4f\n",
               rms_miring[0], rms_miring[1]);
        /* Jalur lain Volume 0 = tanpa tambahan (bukan mati,
         * seperti foto), jadi selisih total lebih kecil dari
         * saat jalur lain dibisukan; arahnya tetap jelas. */
        periksa(rms_miring[0] > rms_miring[1] * 1.25,
                "kemiringan 6 lebih lembut dari 24 di DSP");
    }

    printf("10) Potong frekuensi bawah/atas\n");
    {
        double rms_mati, rms_potong;
        float *buf = malloc(sizeof(float) * 48000);
        NusDspEq eq;
        isi_sinus(buf, 48000, 1, 30.0, 0.2, 48000.0);
        nus_dsp_siapkan(&eq, 48000.0, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
        nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
        nus_dsp_atur_potong_frekuensi(&eq, 0.0, 0.0);
        proses_blok(&eq, buf, 48000, 1, 256);
        rms_mati = rms(buf, 24000, 24000, 1);
        isi_sinus(buf, 48000, 1, 30.0, 0.2, 48000.0);
        nus_dsp_siapkan(&eq, 48000.0, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
        nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
        nus_dsp_atur_potong_frekuensi(&eq, 60.0, 0.0);
        proses_blok(&eq, buf, 48000, 1, 256);
        rms_potong = rms(buf, 24000, 24000, 1);
        printf("  30 Hz potong bawah mati RMS=%.4f 60Hz RMS=%.4f\n",
               rms_mati, rms_potong);
        periksa(rms_potong < rms_mati * 0.6,
                "potong bawah 60 Hz melemahkan 30 Hz");
        isi_sinus(buf, 48000, 1, 18000.0, 0.2, 48000.0);
        nus_dsp_siapkan(&eq, 48000.0, 1);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
        nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
        nus_dsp_atur_potong_frekuensi(&eq, 0.0, 16000.0);
        proses_blok(&eq, buf, 48000, 1, 256);
        rms_potong = rms(buf, 24000, 24000, 1);
        printf("  18 kHz potong atas 16k RMS=%.4f\n", rms_potong);
        periksa(rms_potong < 0.12,
                "potong atas 16 kHz melemahkan 18 kHz");
        free(buf);
    }

    printf("11) Kompresor Analog + Mixer\n");
    {
        float *buf = malloc(sizeof(float) * 48000 * 2);
        NusDspEq eq;
        double rms_kanan, rms_kiri;
        int i;
        for (i = 0; i < 48000; i++) {
            double v = 0.8 * sin(2.0 * 3.141592653589793 *
                                 1000.0 * i / 48000.0);
            buf[i * 2] = (float)v;
            buf[i * 2 + 1] = (float)v;
        }
        nus_dsp_siapkan(&eq, 48000.0, 2);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
        nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
        nus_dsp_atur_potong_frekuensi(&eq, 0.0, 0.0);
        nus_dsp_atur_kompresor(&eq, 1, -18.0, 4.0, 5.0, 100.0,
                               1, 0.0);
        nus_dsp_atur_mixer(&eq, 100.0, 100.0, 0.0);
        proses_blok(&eq, buf, 48000, 2, 256);
        rms_kiri = rms(buf, 24000, 24000, 2);
        printf("  kompresor 4:1 nada keras RMS=%.4f\n", rms_kiri);
        periksa(rms_kiri < 0.45 && rms_kiri > 0.1,
                "kompresor menahan nada keras lembut");
        for (i = 0; i < 48000; i++) {
            double v = 0.2 * sin(2.0 * 3.141592653589793 *
                                 1000.0 * i / 48000.0);
            buf[i * 2] = (float)v;
            buf[i * 2 + 1] = (float)v;
        }
        nus_dsp_siapkan(&eq, 48000.0, 2);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0, 1, 0.0);
        nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
        nus_dsp_atur_potong_frekuensi(&eq, 0.0, 0.0);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0, 200.0,
                               1, 0.0);
        nus_dsp_atur_mixer(&eq, 100.0, 0.0, 0.0);
        proses_blok(&eq, buf, 48000, 2, 256);
        {
            double sum_kiri = 0.0, sum_kanan = 0.0;
            for (i = 24000; i < 48000; i++) {
                sum_kiri += buf[i * 2] * buf[i * 2];
                sum_kanan += buf[i * 2 + 1] * buf[i * 2 + 1];
            }
            rms_kiri = sqrt(sum_kiri / 24000.0);
            rms_kanan = sqrt(sum_kanan / 24000.0);
        }
        printf("  mixer kiri100 kanan0 RMS kiri=%.4f kanan=%.4f\n",
               rms_kiri, rms_kanan);
        periksa(rms_kiri > rms_kanan * 4.0,
                "mixer volume kiri kanan terpisah");
        free(buf);
    }

    printf("12) 48/64 band + Equalizer per channel (v28)\n");
    {
        double f[64], nilai[64];
        int i, band;
        double gain64, gain48;
        buat_frekuensi(f, 64);
        band = band_terdekat(f, 64, 1000.0);
        gain64 = ukur_gain(64, band, 12.0, f[band]);
        buat_frekuensi(f, 48);
        band = band_terdekat(f, 48, 1000.0);
        gain48 = ukur_gain(48, band, 12.0, f[band]);
        printf("  gain 64 band=%.2f dB, 48 band=%.2f dB\n",
               gain64, gain48);
        periksa(gain64 > 8.0 && gain48 > 8.0,
                "48 dan 64 band benar-benar menaikkan bandnya");
        /* EQ kiri naik hanya kiri, kanan tetap. */
        {
            float *buf = malloc(sizeof(float) * 48000 * 2);
            NusDspEq eq;
            double sum_kiri = 0.0, sum_kanan = 0.0;
            double rms_kiri, rms_kanan;
            buat_frekuensi(f, 64);
            for (i = 0; i < 64; i++) nilai[i] = 0.0;
            band = band_terdekat(f, 64, 1000.0);
            nilai[band] = 12.0;
            for (i = 0; i < 48000; i++) {
                double v = 0.1 * sin(2.0 * 3.141592653589793 *
                                     f[band] * i / 48000.0);
                buf[i * 2] = (float)v;
                buf[i * 2 + 1] = (float)v;
            }
            nus_dsp_siapkan(&eq, 48000.0, 2);
            nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0,
                                   200.0, 1, 0.0);
            nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
            nus_dsp_atur_potong_frekuensi(&eq, 0.0, 0.0);
            nus_dsp_atur_mixer(&eq, 100.0, 100.0, 0.0);
            nus_dsp_atur_eq_channel(&eq, 0, 1, 64, f, nilai);
            proses_blok(&eq, buf, 48000, 2, 256);
            for (i = 24000; i < 48000; i++) {
                sum_kiri += buf[i * 2] * buf[i * 2];
                sum_kanan += buf[i * 2 + 1] * buf[i * 2 + 1];
            }
            rms_kiri = sqrt(sum_kiri / 24000.0);
            rms_kanan = sqrt(sum_kanan / 24000.0);
            printf("  EQ kiri +12dB RMS kiri=%.4f kanan=%.4f\n",
                   rms_kiri, rms_kanan);
            periksa(rms_kiri > rms_kanan * 2.5,
                    "EQ channel kiri hanya mengubah kiri");
            periksa(fabs(rms_kanan - 0.1 / sqrt(2.0)) < 0.01,
                    "channel kanan tetap datar");
            free(buf);
        }
    }

    printf("13) Gema mixer digital buatan kita (v32 multi-tap)\n");
    {
        static NusDspEq eq;
        float *buf = malloc(sizeof(float) * 48000 * 2);
        int i;
        double ekor1 = 0.0, ekor2 = 0.0, ekor_mati = 0.0;
        double puncak = 0.0;
        /* Letupan 50 ms lalu diam: pantulan harus muncul
         * sekitar waktu gema 200 ms dan ulangan berikutnya
         * sekitar 400 ms lebih pelan. */
        for (i = 0; i < 48000; i++) {
            double v = i < 2400
                ? 0.5 * sin(2.0 * 3.141592653589793 * 1000.0 *
                            i / 48000.0)
                : 0.0;
            buf[i * 2] = (float)v;
            buf[i * 2 + 1] = (float)v;
        }
        nus_dsp_siapkan(&eq, 48000.0, 2);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0,
                               200.0, 1, 0.0);
        nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
        nus_dsp_atur_potong_frekuensi(&eq, 0.0, 0.0);
        nus_dsp_atur_mixer(&eq, 100.0, 100.0, 0.0);
        nus_dsp_atur_gema(&eq, 1, 200.0, 60.0);
        proses_blok(&eq, buf, 48000, 2, 256);
        for (i = 9600; i < 12000; i++)
            ekor1 += buf[i * 2] * buf[i * 2];
        for (i = 19200; i < 21600; i++)
            ekor2 += buf[i * 2] * buf[i * 2];
        for (i = 0; i < 48000; i++)
            if (fabs(buf[i * 2]) > puncak)
                puncak = fabs(buf[i * 2]);
        printf("  energi pantulan 200ms=%.5f 400ms=%.5f "
               "puncak=%.3f\n", ekor1, ekor2, puncak);
        periksa(ekor1 > 0.01,
                "ekor gema terukur pada waktu gema");
        periksa(ekor2 > 0.0001 && ekor2 < ekor1,
                "ulangan gema berikutnya ada dan lebih pelan");
        periksa(puncak <= 1.0, "gema tidak clipping");
        /* Gema mati: tidak ada ekor. */
        for (i = 0; i < 48000; i++) {
            double v = i < 2400
                ? 0.5 * sin(2.0 * 3.141592653589793 * 1000.0 *
                            i / 48000.0)
                : 0.0;
            buf[i * 2] = (float)v;
            buf[i * 2 + 1] = (float)v;
        }
        nus_dsp_siapkan(&eq, 48000.0, 2);
        nus_dsp_atur_gema(&eq, 0, 200.0, 60.0);
        proses_blok(&eq, buf, 48000, 2, 256);
        for (i = 9600; i < 12000; i++)
            ekor_mati += buf[i * 2] * buf[i * 2];
        periksa(ekor_mati < 0.0001,
                "gema mati tidak meninggalkan ekor");
        free(buf);
    }


    printf("14) Gema bawaan 150ms/35%% pendek + pembatas v36\n");
    {
        static NusDspEq eq;
        float *buf = malloc(sizeof(float) * 48000 * 2);
        int i, putaran;
        double ekor_nyala = 0.0, ekor_mati = 0.0, puncak = 0.0;
        for (putaran = 0; putaran < 2; putaran++) {
            for (i = 0; i < 48000; i++) {
                double v = i < 2400
                    ? 0.5 * sin(2.0 * 3.141592653589793 *
                                1000.0 * i / 48000.0)
                    : 0.0;
                buf[i * 2] = (float)v;
                buf[i * 2 + 1] = (float)v;
            }
            nus_dsp_siapkan(&eq, 48000.0, 2);
            nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0,
                                   200.0, 1, 0.0);
            nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
            nus_dsp_atur_potong_frekuensi(&eq, 0.0, 0.0);
            nus_dsp_atur_mixer(&eq, 100.0, 100.0, 0.0);
            /* Persis bawaan menu/preset Akustik v36. */
            nus_dsp_atur_gema(&eq, putaran == 0, 150.0, 35.0);
            proses_blok(&eq, buf, 48000, 2, 256);
            for (i = 7200; i < 9600; i++) {
                if (putaran == 0)
                    ekor_nyala += buf[i * 2] * buf[i * 2];
                else
                    ekor_mati += buf[i * 2] * buf[i * 2];
            }
        }
        printf("  pantulan bawaan 150-200ms nyala=%.5f mati=%.6f\n",
               ekor_nyala, ekor_mati);
        periksa(ekor_nyala > 0.05,
                "pantulan gema bawaan 150ms terukur");
        periksa(ekor_mati < ekor_nyala * 0.02,
                "tanpa gema tidak ada pantulan bawaan");
        /* v36: gain besar ditahan pembatas analog akhir,
         * puncak tidak melewati 0,98 dan tidak pecah. */
        for (i = 0; i < 48000; i++) {
            double v = 0.25 * sin(2.0 * 3.141592653589793 *
                                  1000.0 * i / 48000.0);
            buf[i * 2] = (float)v;
            buf[i * 2 + 1] = (float)v;
        }
        nus_dsp_siapkan(&eq, 48000.0, 2);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0,
                               200.0, 1, 0.0);
        nus_dsp_atur_gema(&eq, 0, 150.0, 35.0);
        nus_dsp_atur_gain_keluaran(&eq, 16.0);
        proses_blok(&eq, buf, 48000, 2, 256);
        for (i = 24000; i < 48000; i++)
            if (fabs(buf[i * 2]) > puncak)
                puncak = fabs(buf[i * 2]);
        printf("  puncak gain 16x sesudah pembatas=%.3f\n", puncak);
        periksa(puncak > 0.8 && puncak <= 0.98,
                "pembatas analog akhir menahan puncak halus");
        free(buf);
    }

    printf("15) Gema real time di tengah aliran (v34)\n");
    {
        static NusDspEq eq;
        float *buf = malloc(sizeof(float) * 48000 * 2);
        int i;
        double ekor_nyala = 0.0, ekor_mati = 0.0;
        /* Aliran sudah jalan dengan gema MATI: letupan 50 ms
         * lalu diam. Garis tunda tetap terisi (v34), jadi
         * menyalakan gema di tengah aliran (saat diam, 100 ms
         * sesudah letupan) langsung memantulkan letupan itu
         * tanpa menyalakan ulang DSP. */
        for (i = 0; i < 48000; i++) {
            double v = i < 2400
                ? 0.5 * sin(2.0 * 3.141592653589793 * 1000.0 *
                            i / 48000.0)
                : 0.0;
            buf[i * 2] = (float)v;
            buf[i * 2 + 1] = (float)v;
        }
        nus_dsp_siapkan(&eq, 48000.0, 2);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0,
                               200.0, 1, 0.0);
        nus_dsp_atur_bass_panjang(&eq, 0.0, 2);
        nus_dsp_atur_potong_frekuensi(&eq, 0.0, 0.0);
        nus_dsp_atur_mixer(&eq, 100.0, 100.0, 0.0);
        nus_dsp_atur_gema(&eq, 0, 150.0, 35.0);
        proses_blok(&eq, buf, 4800, 2, 256); /* 100 ms, mati */
        nus_dsp_atur_gema(&eq, 1, 150.0, 35.0); /* nyala tengah */
        proses_blok(&eq, buf + 4800 * 2, 48000 - 4800, 2, 256);
        for (i = 7200; i < 9600; i++)
            ekor_nyala += buf[i * 2] * buf[i * 2];
        printf("  ekor nyala tengah aliran=%.5f\n", ekor_nyala);
        periksa(ekor_nyala > 0.01,
                "gema nyala tengah aliran pantulan terukur");
        /* Matikan di tengah aliran: ekor hilang. */
        for (i = 0; i < 48000; i++) {
            double v = i < 2400
                ? 0.5 * sin(2.0 * 3.141592653589793 * 1000.0 *
                            i / 48000.0)
                : 0.0;
            buf[i * 2] = (float)v;
            buf[i * 2 + 1] = (float)v;
        }
        nus_dsp_siapkan(&eq, 48000.0, 2);
        nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0,
                               200.0, 1, 0.0);
        nus_dsp_atur_potong_frekuensi(&eq, 0.0, 0.0);
        nus_dsp_atur_mixer(&eq, 100.0, 100.0, 0.0);
        nus_dsp_atur_gema(&eq, 1, 150.0, 35.0);
        proses_blok(&eq, buf, 4800, 2, 256);
        nus_dsp_atur_gema(&eq, 0, 150.0, 35.0); /* mati tengah */
        proses_blok(&eq, buf + 4800 * 2, 48000 - 4800, 2, 256);
        for (i = 7200; i < 9600; i++)
            ekor_mati += buf[i * 2] * buf[i * 2];
        printf("  ekor mati tengah aliran=%.6f\n", ekor_mati);
        periksa(ekor_mati < ekor_nyala * 0.02,
                "gema mati di tengah aliran ekor hilang");
        free(buf);
    }

    printf("16) Gain kompensasi kecil + pembatas analog THD rendah (v36)\n");
    {
        static NusDspEq eq;
        float *buf = malloc(sizeof(float) * 48000 * 2);
        int i, putaran;
        double rms[2] = {0.0, 0.0};
        for (putaran = 0; putaran < 2; putaran++) {
            for (i = 0; i < 48000; i++) {
                double v = 0.1 * sin(2.0 * 3.141592653589793 *
                                     1000.0 * i / 48000.0);
                buf[i * 2] = (float)v;
                buf[i * 2 + 1] = (float)v;
            }
            nus_dsp_siapkan(&eq, 48000.0, 2);
            nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0,
                                   200.0, 1, 0.0);
            nus_dsp_atur_gema(&eq, 0, 150.0, 35.0);
            /* Gain digital hanya kompensasi kecil (maks +6 dB
             * = 2x); pengangkat utama Volume DSP adalah
             * indeks volume HP, diuji di uji_mulai. */
            nus_dsp_atur_gain_keluaran(&eq,
                                       putaran == 0 ? 1.0 : 2.0);
            proses_blok(&eq, buf, 48000, 2, 256);
            for (i = 24000; i < 48000; i++)
                rms[putaran] += buf[i * 2] * buf[i * 2];
            rms[putaran] = sqrt(rms[putaran] / 24000.0);
        }
        printf("  RMS kompensasi 1x=%.4f 2x=%.4f\n",
               rms[0], rms[1]);
        periksa(rms[1] > rms[0] * 1.8,
                "kompensasi digital kecil menaikkan secukupnya");
        /* Distorsi harmonik sinyal keras 0,5 amplitudo,
         * gain kompensasi 1,41x (+3dB) dan 2x (+6dB): pembatas
         * analog akhir mengurangi gain perlahan, bentuk
         * gelombang utuh, THD harus rendah. */
        {
            int persen;
            for (persen = 150; persen <= 200; persen += 50) {
                double faktor = persen == 150 ? 1.414 : 2.0;
                double dasar = 0.0, harmonik = 0.0, thd;
                int h;
                for (i = 0; i < 48000; i++) {
                    double v = 0.5 * sin(2.0 * 3.141592653589793 *
                                         1000.0 * i / 48000.0);
                    buf[i * 2] = (float)v;
                    buf[i * 2 + 1] = (float)v;
                }
                nus_dsp_siapkan(&eq, 48000.0, 2);
                nus_dsp_atur_kompresor(&eq, 0, -18.0, 2.0, 20.0,
                                       200.0, 1, 0.0);
                nus_dsp_atur_gema(&eq, 0, 150.0, 35.0);
                nus_dsp_atur_gain_keluaran(&eq, faktor);
                proses_blok(&eq, buf, 48000, 2, 256);
                for (h = 1; h <= 5; h++) {
                    double re = 0.0, im = 0.0, mag;
                    for (i = 24000; i < 48000; i++) {
                        double fase = 2.0 * 3.141592653589793 *
                                      1000.0 * h * i / 48000.0;
                        re += buf[i * 2] * cos(fase);
                        im -= buf[i * 2] * sin(fase);
                    }
                    mag = sqrt(re * re + im * im) * 2.0 / 24000.0;
                    if (h == 1) dasar = mag;
                    else harmonik += mag * mag;
                }
                thd = sqrt(harmonik) / dasar;
                printf("  kompensasi %d THD=%.4f%% dasar=%.3f\n",
                       persen, thd * 100.0, dasar);
                periksa(thd < 0.01,
                        "THD kompensasi rendah, tidak pecah");
                periksa(dasar > 0.65,
                        "keluaran keras tetap besar");
            }
        }
        free(buf);
    }

    printf("%s (%d kegagalan)\n", gagal ? "ADA YANG GAGAL" : "SEMUA LULUS",
           gagal);
    return gagal ? 1 : 0;
}
