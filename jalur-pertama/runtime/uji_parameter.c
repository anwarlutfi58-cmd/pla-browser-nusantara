/* Uji regresi parameter Seketika (v18): mengunci perilaku
 * suara agar perbaikan satu bagian tidak merusak bagian lain. */
#include <stdio.h>
#include "parameter_seketika.h"

static int gagal;

static void periksa(int ok, const char *nama) {
    printf("%s: %s\n", ok ? "OK" : "GAGAL", nama);
    if (!ok) gagal++;
}

static double mutlak(double x) { return x < 0 ? -x : x; }

int main(void) {
    /* Bawaan bersih: semua datar, tidak ada dorongan. */
    periksa(pla_gain_kolom_db(0) == 0.0, "kolom 0 dB datar");
    periksa(pla_gain_kolom_db(6) == 6.0, "kolom ketik 6 = +6 dB");
    periksa(pla_gain_kolom_db(20) == 20.0 &&
            pla_gain_kolom_db(-20) == -20.0 &&
            pla_gain_kolom_db(99) == 20.0 &&
            pla_gain_kolom_db(-99) == -20.0,
            "kolom dB -20..+20 dijepit");
    /* Low/Mid/High per channel normal 50. */
    periksa(pla_low_mid_high_db(100, 50, 50, 50) == 0.0 &&
            pla_low_mid_high_db(1000, 50, 50, 50) == 0.0 &&
            pla_low_mid_high_db(100, 100, 50, 50) > 10.0 &&
            pla_low_mid_high_db(100, 0, 50, 50) < -5.0 &&
            pla_low_mid_high_db(1000, 50, 100, 50) == 15.0 &&
            pla_low_mid_high_db(10000, 50, 50, 100) > 10.0 &&
            pla_low_mid_high_db(10000, 100, 50, 50) <
                pla_low_mid_high_db(100, 100, 50, 50),
            "Low Mid High normal 50 per daerah");
    /* Gema global Android, setelan mixer digital rapi. */
    periksa(pla_gema_decay_ms(150) == 600 &&
            pla_gema_decay_ms(20) == 500 &&
            pla_gema_decay_ms(1000) == 3000 &&
            pla_gema_room_level_mb(35) == -1420 &&
            pla_gema_reverb_level_mb(35) == -1090 &&
            pla_gema_reflections_level_mb(35) == -1290 &&
            pla_gema_reflections_delay_ms(150) == 25 &&
            PLA_GEMA_ROOM_HF_LEVEL_MB == -1400 &&
            PLA_GEMA_DECAY_HF_RATIO == 550,
            "gema ruang kecil pantulan pendek campuran sedang");
    /* Volume crossover mulai 0 persis foto acuan: 0 tanpa
     * tambahan, naik dari 0 menambah besar. */
    periksa(pla_gain_crossover_db(0) == 0.0 &&
            pla_gain_crossover_db(100) == 3.0 &&
            pla_gain_crossover_db(150) == 4.5 &&
            pla_gain_crossover_db(200) == 6.0,
            "volume crossover 0 awal, naik menambah besar");
    periksa(pla_dorong_bass_db(0, 0) == 0.0 &&
            pla_bassboost_strength(0) == 0,
            "bass bawaan mati tanpa dorongan");
    periksa(pla_headroom_db(0) == 0.0, "datar preamp 0 dB");

    /* Keluhan bos: volume dinaikkan tidak boleh pelan.
     * Tidak ada penurunan preamp/headroom sama sekali. */
    periksa(pla_headroom_db(3.6) == 0.0 &&
            pla_headroom_db(6.0) == 0.0 &&
            pla_headroom_db(9.0) == 0.0,
            "tanpa headroom: preamp tidak turun");

    /* MBC: band mati = dibisukan (dokumentasi Android),
     * jadi tahap aktif berarti keempat band enabled.
     * Datar+bass mati tahap tidak dipakai. */
    {
        double datar[4] = {0, 0, 0, 0};
        double sub75[4] = {150, 0, 0, 0};
        periksa(!pla_mbc_tahap_aktif(datar, 0),
                "MBC tahap mati saat datar+bass mati");
        periksa(pla_mbc_tahap_aktif(sub75, 0) &&
                pla_mbc_tahap_aktif(datar, 70),
                "MBC tahap aktif saat crossover/bass dipakai");
    }
    periksa(pla_mbc_rasio(2, 0) == 1.0,
            "crossover aktif tanpa kompresi");
    periksa(pla_mbc_rasio(0, 70) == 1.12 &&
            pla_mbc_rasio(2, 70) == 1.0,
            "rasio bass sangat lembut hanya Sub/Low");
    periksa(mutlak(pla_dorong_bass_db(0, 100) - 2.2) < 0.001 &&
            pla_dorong_bass_db(1, 100) == 1.0 &&
            pla_dorong_bass_db(2, 100) == 0.0,
            "dorongan bass lembut Sub/Low saja");
    periksa(pla_bassboost_strength(100) == 90,
            "BassBoost maks 90 sangat lembut");
    /* Volume 0->150->200: jalur naik nyata, daerah lain
     * tetap 0 dB, keseluruhan tidak turun (headroom 0). */
    periksa(pla_gain_crossover_db(150) == 4.5 &&
            pla_gain_crossover_db(200) == 6.0 &&
            pla_gain_crossover_db(0) == 0.0 &&
            pla_headroom_db(pla_gain_crossover_db(200)) == 0.0,
            "volume 150/200 naik, lain tetap, total tidak turun");
    {
        double titik_bawaan[4] = {pla_crossover_titik_bawaan(0),
                                  pla_crossover_titik_bawaan(1),
                                  pla_crossover_titik_bawaan(2),
                                  pla_crossover_titik_bawaan(3)};
        double titik_pilih[4] = {75, 250, 4500, 20000};
        double xo[4] = {150, 0, 150, 0};
        periksa(pla_crossover_batas_hz(titik_bawaan, 0) == 20.0 &&
                pla_crossover_batas_hz(titik_bawaan, 1) == 80.0 &&
                pla_crossover_batas_hz(titik_bawaan, 2) == 300.0 &&
                pla_crossover_batas_hz(titik_bawaan, 3) == 5000.0 &&
                pla_crossover_batas_hz(titik_bawaan, 4) == 20000.0,
                "batas crossover bawaan 0 persen acuan bos");
        periksa(pla_crossover_batas_hz(titik_pilih, 0) == 75.0 &&
                pla_crossover_batas_hz(titik_pilih, 1) == 250.0 &&
                pla_crossover_batas_hz(titik_pilih, 2) == 4500.0 &&
                pla_crossover_batas_hz(titik_pilih, 3) == 19999.0 &&
                pla_crossover_batas_hz(titik_pilih, 4) == 20000.0,
                "frekuensi 100 persen mengubah cutoff MBC");
        periksa(pla_crossover_gain_band_db(xo, titik_bawaan, 12, 0)
                    == 4.5 &&
                pla_crossover_gain_band_db(xo, titik_bawaan, 12, 1)
                    == 0.0 &&
                pla_crossover_gain_band_db(xo, titik_bawaan, 12, 3)
                    == 2.25,
                "gain band crossover + peralihan rata-rata");
        periksa(pla_crossover_skala_kemiringan(6) == 0.75 &&
                pla_crossover_skala_kemiringan(12) == 1.0 &&
                pla_crossover_skala_kemiringan(24) == 1.15 &&
                pla_crossover_gain_band_db(xo, titik_bawaan, 6, 0) <
                pla_crossover_gain_band_db(xo, titik_bawaan, 12, 0),
                "kemiringan 6 lembut 12 umum 24 tegas Seketika");
    }
    periksa(PLA_MBC_ATTACK_MS == 35.0 &&
            PLA_MBC_AMBANG_DB == -16.0 &&
            PLA_MBC_KNEE_DB == 18.0 &&
            pla_mbc_release_bass_ms(3) == 950.0,
            "MBC halus attack/ambang/knee/release");

    /* Potong frekuensi: bawah 20 bawaan aman, atas mati. */
    periksa(pla_potong_frekuensi_db(1000, 20, 0, 12) == 0.0 &&
            pla_potong_frekuensi_db(20, 20, 0, 12) == 0.0 &&
            pla_potong_frekuensi_db(10, 20, 0, 12) < -10.0 &&
            pla_potong_frekuensi_db(20000, 0, 16000, 12) < -5.0 &&
            pla_potong_frekuensi_db(1000, 0, 0, 12) == 0.0,
            "potong bawah/atas Seketika");
    periksa(pla_potong_frekuensi_db(10, 20, 0, 24) <
            pla_potong_frekuensi_db(10, 20, 0, 6),
            "potong mengikuti kemiringan 6/12/24");

    /* Kompresor Analog bawaan lembut + kurva lutut. */
    periksa(pla_kompresor_lutut_db(1) == 12.0 &&
            pla_kompresor_lutut_db(0) == 0.0,
            "lutut kompresor lembut/keras");
    periksa(pla_kompresor_pengurangan_db(-30, -18, 2, 1) == 0.0 &&
            pla_kompresor_pengurangan_db(-6, -18, 2, 1) == 6.0 &&
            pla_kompresor_pengurangan_db(-6, -18, 4, 0) == 9.0,
            "pengurangan kompresor ambang/rasio");
    /* Mixer bawaan datar, keseimbangan sisi lawan -6 dB. */
    periksa(pla_mixer_gain_db(100, 0, 0) == 0.0 &&
            pla_mixer_gain_db(150, 0, 0) == 3.0 &&
            pla_mixer_gain_db(200, 0, 0) == 6.0 &&
            pla_mixer_gain_db(0, 0, 0) <= -40.0 &&
            pla_mixer_gain_db(100, -1, 1) == -6.0 &&
            pla_mixer_gain_db(100, 1, 0) == -6.0,
            "mixer volume 100 datar 150/200 naik 0 mati");

    /* Limiter hanya pengaman puncak. */
    periksa(PLA_LIMITER_AMBANG_DB == -1.0 &&
            PLA_LIMITER_RASIO == 20.0 &&
            PLA_LIMITER_POST_GAIN_DB == 0.0,
            "limiter pengaman puncak");

    if (gagal) {
        printf("UJI PARAMETER SEKETIKA GAGAL (%d)\n", gagal);
        return 1;
    }
    printf("UJI PARAMETER SEKETIKA LULUS\n");
    return 0;
}
