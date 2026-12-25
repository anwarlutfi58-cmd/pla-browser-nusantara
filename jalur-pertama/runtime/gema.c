/* Mesin Gema PlaEqualizer — implementasi dari nol.
 * Lihat gema.h. Jaringan rancangan sendiri:
 *
 *   masuk -> garis tunda -> lowpass redam -> umpan-balik
 *              |                               |
 *              +---- campuran (wet) <----------+
 *   keluar = kering + campuran * pantulan
 *
 * Karakter mixer digital yang rapi (v36, laporan bos:
 * v35 terdengar jelek seperti konser): pantulan pendek
 * (bawaan 150 ms), umpan-balik kecil 0,30 sehingga hanya
 * 1-2 ulangan halus, tiga tap pantulan (35%, 62%, 100%
 * waktu) berbobot kecil, dan lowpass satu kutub yang
 * kuat di lingkarnya sekaligus di keluaran basah, jadi
 * nada tinggi pantulan diredam dan ekornya pendek rapi,
 * bukan berdengung panjang seperti gua/konser.
 */
#include "gema.h"

static double jepit_gema(double x, double bawah, double atas) {
    if (!(x == x)) return bawah;
    if (x < bawah) return bawah;
    if (x > atas) return atas;
    return x;
}

void nus_gema_siapkan(NusGema *gema, double sample_rate) {
    int c, i;
    if (!gema) return;
    gema->sample_rate = sample_rate > 1000.0 ? sample_rate
                                             : 48000.0;
    gema->nyala_target = 0;
    gema->waktu_ms_target = 150.0f;
    gema->campuran_target = 35.0f;
    gema->campuran = 0.0;
    gema->umpan = 0.0;
    for (c = 0; c < 2; c++) {
        gema->posisi[c] = 0;
        gema->redam[c] = 0.0;
        for (i = 0; i < NUS_GEMA_MAKS_SAMPEL; i++)
            gema->penyangga[c][i] = 0.0f;
    }
}

void nus_gema_atur(NusGema *gema, int nyala, double waktu_ms,
                   double campuran_persen) {
    if (!gema) return;
    gema->nyala_target = nyala ? 1 : 0;
    gema->waktu_ms_target =
        (float)jepit_gema(waktu_ms, 20.0, 1000.0);
    gema->campuran_target =
        (float)jepit_gema(campuran_persen, 0.0, 100.0);
}

void nus_gema_reset(NusGema *gema) {
    int c, i;
    if (!gema) return;
    for (c = 0; c < 2; c++) {
        gema->posisi[c] = 0;
        gema->redam[c] = 0.0;
        for (i = 0; i < NUS_GEMA_MAKS_SAMPEL; i++)
            gema->penyangga[c][i] = 0.0f;
    }
    gema->campuran = 0.0;
    gema->umpan = 0.0;
}

double nus_gema_sampel(NusGema *gema, int kanal, double x) {
    double waktu_ms, campuran_tujuan, umpan_tujuan;
    double pantulan, teredam;
    int tunda, baca;
    if (!gema) return x;
    if (kanal < 0) kanal = 0;
    if (kanal > 1) kanal = 1;
    if (!(x == x)) x = 0.0;

    /* Haluskan campuran/umpan menuju target (~10 ms) agar
     * menyalakan/mematikan/menggeser tidak klik. */
    campuran_tujuan = gema->nyala_target
        ? jepit_gema(gema->campuran_target, 0.0, 100.0) / 100.0
        : 0.0;
    umpan_tujuan = gema->nyala_target ? 0.30 : 0.0;
    {
        double alpha = 1.0 / (0.010 * gema->sample_rate);
        if (alpha > 1.0) alpha = 1.0;
        gema->campuran += alpha * (campuran_tujuan - gema->campuran);
        gema->umpan += alpha * (umpan_tujuan - gema->umpan);
    }
    /* v34 real time: garis tunda SELALU diisi walau gema
     * mati. Di v33 garis tunda berhenti saat mati, sehingga
     * menyalakan gema di tengah aliran membaca penyangga
     * basi/kosong dan bos tidak mendengar gemanya. Sekarang
     * menyalakan langsung memantulkan suara terakhir, dan
     * mematikan memudarkan ekor lewat campuran terhaluskan. */

    waktu_ms = jepit_gema(gema->waktu_ms_target, 20.0, 1000.0);
    if (kanal == 1) waktu_ms *= 1.03; /* stereo sedikit lebar */
    tunda = (int)(waktu_ms * 0.001 * gema->sample_rate + 0.5);
    if (tunda < 1) tunda = 1;
    if (tunda > NUS_GEMA_MAKS_SAMPEL - 1)
        tunda = NUS_GEMA_MAKS_SAMPEL - 1;
    baca = gema->posisi[kanal] - tunda;
    if (baca < 0) baca += NUS_GEMA_MAKS_SAMPEL;
    pantulan = (double)gema->penyangga[kanal][baca];
    /* Tap awal khas gema mixer digital: pantulan pendek
     * membuat gema langsung terasa tanpa menunggu satu
     * waktu penuh, tap utama tetap di waktu gema bos. */
    {
        int tunda2 = tunda * 62 / 100;
        int tunda3 = tunda * 35 / 100;
        int baca2 = gema->posisi[kanal] - tunda2;
        int baca3 = gema->posisi[kanal] - tunda3;
        if (baca2 < 0) baca2 += NUS_GEMA_MAKS_SAMPEL;
        if (baca3 < 0) baca3 += NUS_GEMA_MAKS_SAMPEL;
        pantulan = 0.55 * pantulan +
                   0.30 * (double)gema->penyangga[kanal][baca2] +
                   0.18 * (double)gema->penyangga[kanal][baca3];
    }

    /* Redam nada tinggi pantulan: lowpass satu kutub kuat
     * (~1,7 kHz pada 48 kHz) di lingkar umpan DAN keluaran
     * basah, tiap ulangan makin lembut dan rapi. */
    gema->redam[kanal] += 0.22 * (pantulan - gema->redam[kanal]);
    teredam = gema->redam[kanal];
    gema->penyangga[kanal][gema->posisi[kanal]] =
        (float)(x + teredam * gema->umpan);
    gema->posisi[kanal]++;
    if (gema->posisi[kanal] >= NUS_GEMA_MAKS_SAMPEL)
        gema->posisi[kanal] = 0;

    /* v36: keluaran basah adalah pantulan teredam nada
     * tingginya, campuran sedang (bawaan 35% pada 150 ms).
     * Terdengar sebagai pantulan pendek mixer digital yang
     * rapi, bukan ekor konser. Bos tetap bisa menaikkan
     * waktu/campuran di menu Gema sesukanya. */
    return x + teredam * gema->campuran * 0.9;
}
