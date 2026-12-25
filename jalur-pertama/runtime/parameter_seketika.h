/* Parameter rantai efek Seketika (terpisah sejak v18).
 *
 * Semua angka penyetelan suara mode langsung menyala ada di
 * berkas ini saja: mengubah parameter suara tidak menyentuh
 * UI, TalkBack, preset, atau jalur DSP Murni. Fungsi murni
 * tanpa JNI agar bisa diuji langsung di host
 * (runtime/uji_parameter.c).
 *
 * Dasar: dokumentasi resmi Android DynamicsProcessing
 * (rantai inputGain -> Pre-EQ -> MBC -> Post-EQ -> Limiter;
 * tahap yang dimatikan dilewati/bypass) dan praktik headroom
 * equalizer: dorongan band membutuhkan ruang kepala agar
 * tidak clipping, tetapi preamp sebesar dorongan terbesar
 * membuat frekuensi lain terasa pelan. Karena itu pemetaan
 * gain lembut dan headroom hanya sebagian, limiter puncak
 * menjaga sisanya.
 */
#ifndef PLA_PARAMETER_SEKETIKA_H
#define PLA_PARAMETER_SEKETIKA_H

/* Kolom band persis gambar acuan bos: keterangan tetap
 * "20 Hz : 0 dB", kotak diisi dB -20..+20 (v38, bos:
 * paling tinggi 20 dB), mulai 0 dB datar. Gain band =
 * angka dB yang diketik bos. */
static double pla_gain_kolom_db(double nilai) {
    if (nilai < -20.0) return -20.0;
    if (nilai > 20.0) return 20.0;
    return nilai;
}

/* Low/Mid/High per channel Mixer (v38): kolom 0-100
 * normal 50, di bawah 50 mengurangi, di atas 50
 * menambahkan, maks +/-12 dB. Bobot halus: Low dominan
 * di bawah 250 Hz, Mid memuncak 1 kHz, High dominan di
 * atas 4 kHz. Semua 50 = 0 dB datar. */
static double pla_low_mid_high_db(double frekuensi, double low,
                                  double mid, double high) {
    double wl, wm, wh, x;
    if (frekuensi <= 0.0) frekuensi = 20.0;
    /* v40: bobot rak (shelf) tegas seperti kenop mixer:
     * Low penuh di bawah 250 Hz, Mid penuh 500Hz-2kHz,
     * High penuh di atas 4 kHz, maks +/-15 dB. Bobot lama
     * terlalu landai (Low 100 hanya +6 dB di 100 Hz dan
     * jauh lebih kecil di band tetangga) sehingga bos
     * menaikkan Low/Mid/High terasa tidak berubah. */
    wl = 400.0 / (400.0 + frekuensi);
    x = frekuensi / 1000.0;
    wm = 4.0 * x / ((1.0 + x) * (1.0 + x));
    if (wm > 1.0) wm = 1.0;
    wh = frekuensi / (frekuensi + 2500.0);
    return ((low - 50.0) * wl + (mid - 50.0) * wm +
            (high - 50.0) * wh) / 50.0 * 15.0;
}

/* Gema langsung tanpa DSP (v38): mesin EnvironmentalReverb
 * Android sesi global 0, setelan rancangan PlaEqualizer
 * karakter mixer digital rapi: ruang kecil, pantulan
 * pendek, campuran sedang, nada tinggi pantulan diredam
 * kuat agar tidak seperti gua/konser. Waktu kolom
 * 20-1000 ms memetakan decay 300-3000 ms; campuran
 * 0-100% memetakan level ruang/pantulan dalam mB
 * (rentang resmi EnvironmentalReverb). */
static int pla_gema_decay_ms(double waktu) {
    /* v39: level v38 terlalu pelan (-29 dB ruang) sehingga
     * gema tidak keluar di HP bos. Decay bawaan 150 ms
     * kolom menjadi 600 ms, level campuran 35% sekitar
     * -14/-10 dB: jelas terdengar, tetap rapi mixer. */
    double ms = waktu * 4.0;
    if (ms < 500.0) return 500;
    if (ms > 3000.0) return 3000;
    return (int)ms;
}
static int pla_gema_room_level_mb(double campuran) {
    if (campuran < 0.0) campuran = 0.0;
    if (campuran > 100.0) campuran = 100.0;
    return (int)(-2400.0 + campuran * 28.0);
}
static int pla_gema_reverb_level_mb(double campuran) {
    if (campuran < 0.0) campuran = 0.0;
    if (campuran > 100.0) campuran = 100.0;
    return (int)(-2000.0 + campuran * 26.0);
}
static int pla_gema_reflections_level_mb(double campuran) {
    if (campuran < 0.0) campuran = 0.0;
    if (campuran > 100.0) campuran = 100.0;
    return (int)(-2200.0 + campuran * 26.0);
}
static int pla_gema_reflections_delay_ms(double waktu) {
    double ms = waktu / 6.0;
    if (ms < 2.0) return 2;
    if (ms > 40.0) return 40;
    return (int)ms;
}
#define PLA_GEMA_ROOM_HF_LEVEL_MB (-1400)
#define PLA_GEMA_DECAY_HF_RATIO 550
#define PLA_GEMA_REVERB_DELAY_MS 12
#define PLA_GEMA_DIFFUSION 760
#define PLA_GEMA_DENSITY 720

/* Crossover 4-Way acuan bos (v22): 1W Subwoofer 20-75 Hz,
 * 2W Bass 80-250 Hz, 3W Menengah 300-4500 Hz, 4W Tinggi
 * 5000-20000 Hz. Kontrol Frekuensi persen 0-100 memetakan
 * titik jalur dalam rentangnya; bawaan 0% = batas bawah.
 * MBC memakai titik itu sebagai cutoff; celah antar-rentang
 * tidak dibisukan karena semua band enabled bersama. */
static double pla_crossover_titik_bawaan(int jalur) {
    if (jalur == 0) return 20.0;
    if (jalur == 1) return 80.0;
    if (jalur == 2) return 300.0;
    return 5000.0;
}

/* Lima band MBC: Sub, Low, Mid, peralihan Mid-High, High.
 * Batasnya titik pilihan pengguna; daerah celah/tumpang
 * tindih antara titik atas Mid dan titik mulai High menjadi
 * band peralihan bergain rata-rata, tidak dibisukan. */
static double pla_crossover_batas_hz(const double titik[4],
                                     int band) {
    double bawah = titik[2] < titik[3] ? titik[2] : titik[3];
    double atas = titik[2] > titik[3] ? titik[2] : titik[3];
    /* Cutoff MBC wajib naik tegas; titik Tinggi 100% =
     * 20000 Hz tidak boleh sama dengan batas terakhir. */
    if (band == 0) return titik[0];
    if (band == 1) return titik[1] > titik[0] ? titik[1]
                                              : titik[0] + 1.0;
    if (band == 2) return bawah > titik[1] ? bawah
                                           : titik[1] + 1.0;
    if (band == 3) return atas >= 20000.0 ? 19999.0 : atas;
    return 20000.0;
}

/* Kemiringan potongan pilihan pengguna: 6 dB/oktaf lembut,
 * 12 dB/oktaf umum (bawaan), 24 dB/oktaf profesional.
 * API MBC Android tidak menyediakan parameter kemiringan;
 * di Seketika didekati dengan skala pemisahan gain crossover
 * (6 lebih lembut, 24 lebih tegas). DSP buatan kita
 * menerapkan kemiringan persis pada tapisnya. */
static double pla_crossover_skala_kemiringan(double kemiringan) {
    if (kemiringan <= 6.0) return 0.75;
    if (kemiringan >= 24.0) return 1.15;
    return 1.0;
}

/* Volume crossover/mixer acuan bos 0..200, normal 100.
 * 100 = datar 0 dB, 200 = naik penuh lembut +6 dB
 * (gain linear 2x), 50 = -6 dB (0,5x), 0 = mati.
 * Menaikkan satu jalur tidak menurunkan jalur lain. */
static double pla_gain_volume_db(double nilai) {
    if (nilai <= 0.0) return -60.0;
    if (nilai >= 200.0) return 6.0;
    if (nilai >= 100.0) return (nilai - 100.0) / 100.0 * 6.0;
    if (nilai >= 50.0) return (nilai - 100.0) / 50.0 * 6.0;
    return -6.0 - (50.0 - nilai) / 50.0 * 54.0;
}
/* Volume crossover mulai 0 persis foto acuan bos (analog:
 * crossover mulai dari 0). 0 = tanpa tambahan (suara lewat
 * apa adanya, bukan mati), menaikkan dari 0 menambah besar
 * jalur itu: 100 = +3 dB, 200 = +6 dB. Tidak ada penurunan
 * preamp, jadi tidak pernah jadi pelan. */
static double pla_gain_crossover_db(double nilai) {
    if (nilai <= 0.0) return 0.0;
    if (nilai >= 200.0) return 6.0;
    return nilai / 200.0 * 6.0;
}

static double pla_crossover_gain_band_db(
        const double crossover[4], const double titik[4],
        double kemiringan, int band) {
    double g[4];
    double skala = pla_crossover_skala_kemiringan(kemiringan);
    int i;
    for (i = 0; i < 4; i++)
        g[i] = pla_gain_crossover_db(crossover[i]) * skala;
    if (band == 0) return g[0];
    if (band == 1) return g[1];
    if (band == 2)
        return titik[2] <= titik[3] ? g[2] : (g[2] + g[3]) * 0.5;
    if (band == 3) return (g[2] + g[3]) * 0.5;
    return g[3];
}

/* Potong frekuensi: bawah = high-pass, atas = low-pass,
 * 0 = mati. Di Seketika diterapkan sebagai gain Pre-EQ per
 * band: di titik potong -3 dB, menjauh turun sebesar
 * kemiringan pilihan (6/12/24 dB per oktaf), maks -30 dB.
 * Praktik umum: high-pass 20 Hz membuang dengung subsonik
 * tanpa memakan bass musik; low-pass membuang desis atas. */
static double pla_potong_frekuensi_db(double frekuensi,
                                      double bawah, double atas,
                                      double kemiringan) {
    double db = 0.0;
    if (frekuensi <= 0.0) return 0.0;
    if (bawah > 0.0 && frekuensi < bawah) {
        double oktaf = 0.0, rasio = bawah / frekuensi;
        while (rasio >= 2.0) { rasio *= 0.5; oktaf += 1.0; }
        oktaf += (rasio - 1.0); /* pendekatan log2 halus */
        db -= 3.0 + kemiringan * oktaf;
    }
    if (atas > 0.0 && frekuensi > atas) {
        double oktaf = 0.0, rasio = frekuensi / atas;
        while (rasio >= 2.0) { rasio *= 0.5; oktaf += 1.0; }
        oktaf += (rasio - 1.0);
        db -= 3.0 + kemiringan * oktaf;
    }
    return db < -30.0 ? -30.0 : db;
}

/* Dorongan Bass Panjang di Seketika (v19 lebih lembut):
 * Sub maks +2,2 dB, Low maks +1,0 dB, Mid/High tidak
 * didorong. Bass bulat hangat, bukan agresif. */
static double pla_dorong_bass_db(int jalur, double kekuatan) {
    if (kekuatan <= 0.0) return 0.0;
    if (jalur == 0) return kekuatan / 100.0 * 2.2;
    if (jalur == 1) return kekuatan / 100.0 * 1.0;
    return 0.0;
}

/* Kekuatan BassBoost Android 0..1000 (v19): sangat lembut,
 * maks 90. BassBoost satu band rendah yang kasar bila besar;
 * karakter utama dari MBC Sub/Low yang halus. */
static int pla_bassboost_strength(double kekuatan) {
    if (kekuatan <= 0.0) return 0;
    return (int)(kekuatan * 0.9);
}

/* TANPA penurunan preamp/headroom (keluhan bos): menaikkan
 * Volume/kolom harus benar-benar lebih besar, suara
 * keseluruhan tidak boleh turun mengimbangi. Preamp selalu
 * 0 dB; limiter hanya pengaman puncak di ujung. */
static double pla_headroom_db(double dorong_maks) {
    (void)dorong_maks;
    return 0.0;
}

/* PENTING (dokumentasi resmi Android DynamicsProcessing
 * .MbcBand): band MBC yang enabled=false itu DIBISUKAN
 * (suara daerahnya nol), bukan dilewati. Karena itu bila
 * tahap MBC dipakai, KEEMPAT band wajib enabled; jalur
 * datar postGain 0 dB rasio 1,0. Menyalakan satu crossover
 * saja seperti v15-v18 membisukan daerah lain.
 * Tahap hanya dipakai bila ada crossover tidak datar atau
 * Bass Panjang menyala; datar+bass mati semua band mati
 * bersama (tahap tidak mengolah apa pun). */
static int pla_mbc_tahap_aktif(const double crossover[4],
                               double bass_kekuatan) {
    int i;
    if (bass_kekuatan > 0.0) return 1;
    for (i = 0; i < 4; i++)
        if (crossover[i] != 0.0) return 1;
    return 0;
}

/* Rasio MBC: 1,0 = tanpa kompresi (crossover murni);
 * 1,2 sangat lembut hanya Sub/Low saat Bass Panjang nyala. */
static double pla_mbc_rasio(int jalur, double bass_kekuatan) {
    return bass_kekuatan > 0.0 && jalur < 2 ? 1.12 : 1.0;
}

#define PLA_MBC_ATTACK_MS 35.0
#define PLA_MBC_RELEASE_MID_HIGH_MS 200.0
#define PLA_MBC_AMBANG_DB (-16.0)
#define PLA_MBC_KNEE_DB 18.0
#define PLA_MBC_NOISE_GATE_DB (-90.0)
/* Release Sub/Low mengikuti ekor Bass Panjang, panjang dan
 * halus agar getaran bass bertahan tanpa memompa kasar. */
static double pla_mbc_release_bass_ms(double ekor) {
    return 350.0 + ekor * 200.0; /* 350..950 ms */
}

/* Kompresor Analog Seketika lewat MBC DynamicsProcessing:
 * ambang/rasio/serang/lepas/lutut dipasang ke band MBC,
 * penguat akhir ditambahkan ke postGain. Bawaan lembut:
 * ambang -18 dB, rasio 2:1, serang 20 ms, lepas 200 ms,
 * lutut lembut 12 dB, penguat +1 dB (praktik bus lembut
 * 1,5-2:1, serang 10-30 ms, lepas 100-300 ms). */
static double pla_kompresor_lutut_db(int lembut) {
    return lembut ? 12.0 : 0.0;
}
static double pla_kompresor_pengurangan_db(double level_db,
                                           double ambang,
                                           double rasio,
                                           int lembut) {
    double lebih = level_db - ambang;
    double lutut = pla_kompresor_lutut_db(lembut);
    if (rasio <= 1.0) return 0.0;
    if (lembut && lebih > -lutut * 0.5 && lebih < lutut * 0.5) {
        double x = lebih + lutut * 0.5;
        return (1.0 - 1.0 / rasio) * x * x / (2.0 * lutut);
    }
    if (lebih <= 0.0) return 0.0;
    return lebih * (1.0 - 1.0 / rasio);
}

/* Mixer kiri/kanan: volume acuan bos 0..200 normal 100
 * = 0 dB, 200 = +6 dB lembut, 0 = mati. Keseimbangan
 * -1 kiri, 0 tengah, 1 kanan: sisi lawan -6 dB.
 * Bawaan 100/100 tengah bersih datar. */
static double pla_mixer_gain_db(double volume, double keseimbangan,
                                int kanal) {
    double db = pla_gain_volume_db(volume);
    if (keseimbangan < 0.0 && kanal == 1) db -= 6.0;
    if (keseimbangan > 0.0 && kanal == 0) db -= 6.0;
    return db;
}

/* Limiter hanya pengaman puncak. */
#define PLA_LIMITER_ATTACK_MS 1.0
#define PLA_LIMITER_RELEASE_MS 80.0
#define PLA_LIMITER_RASIO 20.0
#define PLA_LIMITER_AMBANG_DB (-1.0)
#define PLA_LIMITER_POST_GAIN_DB 0.0

#endif
