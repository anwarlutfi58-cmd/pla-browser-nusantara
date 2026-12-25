# Bahasa Nusantara & PlaEqualizer

Bahasa pemrograman baru buatan Aisyah dari nol — tanpa Java, tanpa XML,
tanpa Dart/Flutter — dibuktikan dengan aplikasi Android equalizer global
yang ditulis memakai Nusantara.

## Bahasa Nusantara

Sintaks kata kunci Bahasa Indonesia:

```nusantara
isi nama = "Nusantara"

fungsi sapa(siapa) {
    kembali "Halo, " + siapa
}

fungsi utama() {
    cetak(sapa(nama))
    untuk i dalam rentang(0, 5) {
        jika i % 2 == 0 {
            cetak(i)
        } kalau tidak {
            cetak("ganjil")
        }
    }
}
```

Kemampuan v2: variabel, fungsi + rekursi, `jika/kalau tidak`,
`selama`, `untuk dalam`, teks, daftar, operator lengkap
(`dan/or/bukan` hubung-singkat), fungsi bawaan
(`cetak, panjang, teks, angka, rentang, tambah, mutlak, akar,
pangkat, lantai, bulat, min, maks, sinus, kosinus`), **kelas dan
objek** (bidang, metode, `buat`, `ini`, pewarisan `turunan dari`),
**fungsi bersarang/closure** yang menangkap dan berbagi variabel
luar, **kamus** pasangan nama-nilai (`hapus`, `kunci`, `ada`),
pesan kesalahan yang menunjuk berkas+baris, serta alat bantu
**pemeriksa** dan **pemformat** kode. Semua jalan di kompiler
Python dan VM C Android. Contoh tiap fitur di `contoh/`.
Lihat `SPESIFIKASI.md`.

Kompiler + VM (Python, pustaka standar saja):

```bash
python3 kompiler/nusantara.py compile aplikasi/equalizer.nus equalizer.nbc
python3 kompiler/nusantara.py run aplikasi/equalizer.nus
python3 kompiler/nusantara.py periksa aplikasi/equalizer.nus
python3 kompiler/nusantara.py format contoh/kelas.nus
python3 -m unittest discover -s uji -v
```

## PlaEqualizer (Android)

PlaEqualizer adalah aplikasi Android pertama yang ditulis dengan
bahasa Nusantara. Semua aplikasi buatan kami diawali "Pla";
"Nusantara" adalah nama bahasa pemrogramannya.

- **Global**: mengatur pemutar musik apa pun, bukan pemutar di dalam
  aplikasi. Di aplikasi cukup tombol **Nyalakan/Matikan**.
- **Kolom tegak, bukan slider.** Jumlah band bisa dipilih **12–32**,
  nilai 0–100, **normalnya 50**, semakin ke atas semakin tinggi.
- **Pilihan jumlah band (versi 11.0):** daftar empat tombol
  12 Band / 16 Band / 24 Band / 32 Band yang dipilih sendiri
  pengguna (32 berarti lengkap), menggantikan tombol - Band/+ Band.
  Yang aktif berwarna hijau terang dan label TalkBack-nya memuat
  "terpilih" (mis. "16 Band, terpilih"); menekan pilihan menerapkan
  EQ, mengumumkan misalnya "24 band dipilih", dan nilai kolom yang
  sudah diatur pengguna dipertahankan per indeks. Tata letak tiga
  baris: Nyalakan/Matikan + mode, pilihan band, preset. Kolom tetap
  tegak (bukan slider) dan diisi/diatur pengguna sendiri.
- **Daftar pilihan tegak (versi 15.0):** tombol Preset membuka
  daftar tegak 12 preset (yang aktif
  berlabel terpilih); tombol Jumlah Band membuka daftar tegak
  12/16/24/32 Band. Kolom band adalah Button asli yang diisi
  pengguna lewat panel Tambah 5/Tambah 1/Normal 50/Kurang 1/
  Kurang 5 — bukan SeekBar/slider lagi; sentuhan
  langsung tetap mengisi mengikuti tinggi sentuhan.
- **Crossover Sub/Low/Mid/High (versi 15.0):** empat kolom
  volume tegak diisi pengguna (normal 50). DSP Murni memakai
  crossover Linkwitz-Riley 24 dB/oktaf buatan kita
  (Sub <60 Hz, Low 60-250 Hz, Mid 250 Hz-4 kHz, High >4 kHz).
  Seketika memakai rantai efek Android sesi global:
  DynamicsProcessing Pre-EQ + MBC 4 band + limiter, BassBoost,
  dan Visualizer untuk spektrum — semua fitur bekerja di mode
  langsung menyala, DSP Murni adalah pilihan mesin buatan
  kita, bukan syarat. Kegagalan DSP Murni diumumkan menyebut
  tahap persisnya.
- **Kualitas Seketika + DSP cara acuan (versi 16.0):** alur
  DSP Murni meniru contoh resmi Android (acuan Java di /tmp
  hanya guru): kode hasil + data izin diteruskan sebagai
  extras Intent ke LayananTangkap dan dibaca di sana; tidak
  ada lagi jalur diam — keadaan macet diumumkan dan dimulai
  ulang, hasil izin yang sah selalu diteruskan, dan baris
  status layar berubah di tiap tahap selain pengumuman
  TalkBack. Rantai Seketika disetel ulang profesional:
  preamp/headroom otomatis (input gain = -dorongan terbesar,
  maks -9 dB, nilai 50 semua = 0 dB datar bersih),
  penghalusan gain antar band, crossover MBC +-9 dB lembut
  (rasio 1,3-2, ambang -20 dB, knee 12, release Sub/Low
  250-700 ms mengikuti ekor Bass Panjang, dorongan Sub maks
  +4 dB/Low +2 dB), limiter pengaman -0,8 dB rasio 12,
  BassBoost maks 200/1000, Virtualizer dan LoudnessEnhancer
  dimatikan secara bawaan. Preset disetel ulang lembut
  musikal: kurva lonceng lebar dibatasi nilai 30-76,
  dihaluskan antar tetangga, Bass Analog hangat moderat
  (Bass Panjang 65, crossover 62/57/50/48). Saturasi Bass
  Panjang DSP dihaluskan (harmonik-3 terukur 1,6%).
- **Preset Koplo/Dangdut (versi 17.0):** Koplo bukan bass
  saja — penekanan utama halus di 300 Hz-1 kHz (kendang,
  vokal, melodi; 16 band: 317 Hz=67, 502 Hz=67, 796 Hz=66)
  dengan bass bawah secukupnya (20-126 Hz=58-63). Dangdut
  bass bulat secukupnya, kendang ~300 Hz dan vokal tengah
  tetap jelas (317 Hz=65, 502 Hz=66, 796 Hz=66). Terverifikasi
  di 12/16/24/32 band oleh uji daerah tengah.
- **Rantai bersih + berkas sendiri-sendiri (versi 18.0):**
  Diagnosis keluhan "dinaikkan malah pelan mulai 300 Hz,
  berantakan, padahal belum mengatur apa-apa": Bass Panjang
  bawaan menyala 70, preset ikut mengubah crossover/bass,
  crossover dihitung dua kali (kolom + MBC), preamp turun
  sebesar dorongan terbesar (maks -9 dB), MBC mengompresi
  walau datar. Perbaikan: Bass Panjang bawaan **0/mati**,
  crossover bawaan semua 50, preset **hanya** mengubah kolom
  band, crossover Seketika hanya sekali lewat MBC, MBC
  bypass saat datar+bass mati (rasio 1,0 crossover murni,
  1,2 lembut Sub/Low hanya saat Bass Panjang nyala),
  BassBoost hanya dibuat saat Bass Panjang nyala (maks
  150/1000), Virtualizer/Loudness tidak dibuat, limiter
  hanya pengaman puncak (-1,0 dB, rasio 20, attack 1 ms,
  release 80 ms). Pemetaan kolom lembut +-9 dB; headroom
  preamp hanya secukupnya (kelonggaran 1,5 dB, lalu 45%
  kelebihan, maks 3 dB) sehingga satu kolom 75 hanya
  menurunkan preamp 0,94 dB dan band jauh tetap 0 dB —
  terverifikasi harness parameter. Tombol **Preset**
  menonjol tepat sesudah Nyalakan/Matikan (label
  "Preset, Datar. Ketuk dua kali untuk membuka daftar
  preset", ungu terang setengah layar, urutan jelajah
  Nyalakan -> Preset -> Seketika). Koplo vs Dangdut berbeda
  nyata: Koplo agresif kendang 300 Hz-1 kHz (16 band
  317-796 Hz = 71/71/70) + tak 2,5-3 kHz + bass nendang;
  Dangdut bulat lembut vokal maju kendang halus
  (317-796 Hz = 63/65/66).
  Sumber penyetelan: dokumentasi resmi Android
  DynamicsProcessing (developer.android.com/reference/
  kotlin/android/media/audiofx/DynamicsProcessing —
  rantai inputGain -> Pre-EQ -> MBC -> Post-EQ -> Limiter,
  tahap mati dilewati) dan praktik headroom equalizer
  (dorongan butuh ruang kepala anti-clipping, tetapi
  preamp sebesar dorongan terbesar membuat suara pelan).
  **Struktur berkas sendiri-sendiri:** kompiler Nusantara
  kini mendukung modul `masukkan "berkas.nus"` (digabung
  saat kompilasi, bersarang, lingkaran/hilang = kesalahan
  jelas, teruji). Aplikasi terpisah menjadi
  `aplikasi/equalizer.nus` (utama/tampilan),
  `aplikasi/preset-12.nus`, `preset-16.nus`,
  `preset-24.nus`, `preset-32.nus` (kurva per jumlah band;
  mengubah satu tidak mengubah yang lain),
  `aplikasi/preset.nus` (nama+penerapan),
  `aplikasi/crossover.nus`, `aplikasi/bass-panjang.nus`,
  `aplikasi/daftar-pilihan.nus`, `aplikasi/panel-isi.nus`.
  Parameter rantai Seketika terpisah di
  `runtime/parameter_seketika.h` + uji regresi
  `runtime/uji_parameter.c`. Sisa yang belum terpisah
  (jujur): logika sentuh/layar utama masih di
  equalizer.nus, dan runtime native android_main.c masih
  satu berkas besar selain parameter Seketika.
- **Bass lembut + crossover benar (versi 19.0):** keluhan
  v18 frekuensi 400 Hz ke atas sudah bagus tetapi bass
  kasar dan crossover diangkat tidak sesuai harapan.
  Penyebab crossover ketemu dari dokumentasi resmi Android
  DynamicsProcessing.MbcBand
  (developer.android.com/reference/android/media/audiofx/
  DynamicsProcessing.MbcBand): band MBC dengan
  enabled=false itu **dibisukan** (suara daerahnya nol),
  bukan dilewati/bypass; cutoffFrequency adalah frekuensi
  teratas band itu dan lebar band dihitung dari cutoff band
  sebelumnya. v15-v18 hanya mengaktifkan jalur crossover
  yang tidak datar, sehingga daerah lain dibisukan. v19:
  keempat band MBC (cutoff 60/250/4000/20000 Hz) enabled
  bersama bila tahap dipakai, jalur datar postGain 0 dB
  rasio 1,0; datar+bass mati tahap tidak dipakai.
  Pemetaan crossover naik terasa nyata: 75=+3,5 dB,
  100=+7 dB, turun 0=-6 dB, daerah jauh tetap 0 dB dan
  preamp turun <1 dB pada 75 (uji parameter). Bass
  dilembutkan: dorongan Bass Panjang Seketika Sub maks
  +2,2 dB/Low +1,0 dB, BassBoost maks 90/1000
  (dokumentasi BassBoost: strength 0-1000, satu band
  rendah), MBC attack 35 ms, ambang -16 dB, knee 18 dB,
  rasio Sub/Low 1,12, release bass 350-950 ms mengikuti
  ekor; saturasi/harmonik DSP Murni dikurangi lagi
  (sub 0,72, harmonik-2 0,12, saturasi 0,05, hentakan
  0,15). Bawaan tetap bersih datar, tombol Preset urutan
  kedua, daftar pilihan, kolom angka, Dangdut/Koplo
  berbeda, dan frekuensi atas tidak pelan tidak diubah.
- **Pustaka preset profesional:** 12 preset — Datar, Bass Analog, Vokal Jernih, Akustik,
  Dangdut, Koplo, Jazz, Rock, EDM, Podcast, Film, Treble Jernih —
  kurvanya didefinisikan per posisi logaritmik sehingga disetel
  benar untuk 12/16/24/32 band; label TalkBack memuat nama preset
  aktif dan pengumuman menyebut preset yang dipilih. Frekuensi
  logaritmik 20 Hz–20 kHz dihitung di kode Nusantara.
- **Bass Panjang Bergetar (versi 14.0):** mesin orisinal di
  `runtime/dsp.c` — deteksi nada bass (lowpass + amplop +
  estimasi fundamental zero-crossing), sub sinus 30–65 Hz berekor
  sustain, harmonik hangat saturasi lembut, hentakan 60–120 Hz,
  pembatas bersih. Tombol Bass Panjang mengatur kekuatan
  0/25/50/70/85/100, tombol Ekor Bass memilih
  Pendek/Sedang/Panjang/Sangat Panjang. **Hanya bekerja di DSP
  Murni**; di Seketika status/pengumuman menjelaskan jujur bahwa
  Seketika hanya menaikkan band yang ada dan tidak bisa
  membangkitkan nada bass baru. Tanpa berkas suara uji.
- **Analisis spektrum (versi 14.0):** 10 pita oktaf 31 Hz–16 kHz
  di DSP kita; tombol Spektrum mengumumkan band terkuat saat ini
  di DSP Murni, dan keterangan jujur tidak tersedia di Seketika.
- **Tampilan (versi 14.0):** ikon aplikasi buatan sendiri
  (`alat/buat_ikon.py`, resources.arsc ikon dibuat pengemas kita
  dan identik byte dengan acuan aapt2), tombol sudut membulat,
  huruf anti-alias, tema gelap. Runtime kini tiga ABI:
  arm64-v8a, armeabi-v7a, dan x86_64 (emulator).
- **Mode DSP Murni** — dapur buatan kita, dipilih lewat tombol mode. Suara pemutar lain
  ditangkap (MediaProjection + AudioPlaybackCapture, Android 10+),
  diproses mesin biquad 12–32 band buatan kita secara real-time
  (geser kolom langsung terdengar, tanpa bunyi klik), lalu
  dimainkan lagi lewat AudioTrack aliran aksesibilitas yang ditandai
  tidak boleh ditangkap. Suara asli diredam dengan menurunkan volume
  aliran musik ke 0 selama menyala dan memulihkannya persis saat
  mati/gagal.
- **Mode bawaan: Seketika** (sejak versi 10.0, atas perintah
  pengguna) — langsung menyala tanpa dialog bagikan layar dan
  tanpa memilih aplikasi apa pun. DynamicsProcessing Pre-EQ
  Android dengan jumlah band, frekuensi, dan gain yang ditentukan
  Nusantara (bukan equalizer bawaan 5 band HP), tanpa jeda
  tangkap-putar. Sebagian HP menolak efek global; status penolakan
  ditampilkan. Status awal: "Seketika - tekan Nyalakan, langsung
  menyala" / "Tanpa memilih aplikasi apa pun".
- **Latar belakang Seketika (versi 12.0):** menekan Nyalakan
  memulai foreground service `LayananEq` tipe mediaPlayback
  (izin `FOREGROUND_SERVICE` +
  `FOREGROUND_SERVICE_MEDIA_PLAYBACK`) dengan notifikasi tetap
  "PlaEqualizer menyala" / "Seketika - N band" (ketuk notifikasi
  membuka aplikasi; teks mengikuti jumlah band). Layanan menjaga
  proses tetap hidup sehingga efek global tidak lepas saat
  aplikasi ditutup dari daftar terakhir (recents) atau layar
  dikunci. Matikan dari aplikasi menghentikan layanan dan
  notifikasi hilang. Batas jujur: "paksa berhenti" di pengaturan
  dan sebagian penghemat baterai OEM tetap bisa mematikannya.
  Hanya satu layanan foreground aktif pada satu waktu: beralih ke
  DSP Murni mematikan layanan Seketika dan sebaliknya. Sekalian
  di v12: label "PlaEqualizer" tidak lagi terbaca dua kali di
  awal jelajah TalkBack (akar layout tanpa label dan tidak
  penting untuk aksesibilitas; jelajah mulai langsung dari tombol
  Nyalakan), dan batas Button/SeekBar asli menutupi seluruh sel
  tombol/kolom tanpa celah (termasuk celah gambar antar tombol
  dan jarak preset ke kolom), urutan z SurfaceView di bawah lalu
  Button lalu SeekBar, agar jelajah sentuh satu jari membacakan
  elemen di bawah jari di seluruh area tombol dan kolom.
- **Tahap menyalakan Seketika (versi 13.0):** v12 crash di HP
  pengguna begitu Nyalakan ditekan. Jalur `LayananEq` diaudit
  ulang melawan acuan Java (javac+d8 di /tmp, hanya guru):
  kelas DEX kini identik dengan acuan untuk semua metode
  (termasuk onBind null dan onStartCommand START_NOT_STICKY),
  izin dan `foregroundServiceType=0x2` cocok, kanal notifikasi
  dibuat sebelum `startForeground`, PendingIntent immutable.
  Menyalakan Seketika kini mengumumkan tahapnya berurutan
  sebelum tiap langkah: "Menyalakan Seketika", "Membuat efek
  suara", "Memulai layanan latar" (diberi jeda ~1 detik agar
  sempat terdengar sebelum `startForegroundService` dipanggil),
  lalu dari layanan "Layanan latar jalan" dan "Seketika
  menyala"; gagal membuat efek diumumkan "Gagal menyalakan
  Seketika". Pengumuman kini lewat tombol pertama yang penting
  untuk aksesibilitas, bukan akar layout yang tidak penting
  akses (pengumuman dari sana bisa ditelan TalkBack). Perilaku
  gagal yang dipilih: bila layanan latar gagal/dihentikan
  sistem tetapi efek sudah jalan, efek **tetap menyala** dan
  diumumkan "Seketika menyala, latar belakang tidak aktif" —
  lebih aman dan jujur daripada melepas efek (v12) yang membuat
  Nyalakan terasa crash/mati; equalizer tetap bekerja selama
  aplikasi terbuka, hanya tidak bertahan ditutup dari recents.
- **Bisa dipakai TalkBack (versi 7.0, elemen Android asli).**
  Nusantara mendaftarkan tiap tombol/kolom ke native
  (`catat_tombol`/`catat_kolom`/`catat_status`), lalu native
  menyinkronkannya ke **10 Button asli dan 32 SeekBar asli**
  yang transparan di FrameLayout di atas gambar, persis di posisi
  tombol/kolom: teks Button = label, SeekBar maks 100 dengan
  keterangan misalnya "Band 1, 20 Hz, nilai 50", band di luar
  jumlah saat ini GONE. Cara pakai: geser kanan/kiri untuk pindah
  elemen, ketuk dua kali untuk menekan tombol, saat penggeser
  terfokus geser atas/bawah atau tombol volume untuk mengubah
  nilai per 5. Perubahan diterapkan real-time lewat
  `atur_nilai_band()` Nusantara, label/progress disinkronkan, dan
  status/nilai diumumkan. Sentuhan langsung tanpa TalkBack tetap
  bekerja: Button menerima klik di areanya dan sentuhan di area
  kolom mengubah nilai mengikuti tinggi sentuhan.
- Runtime native C (VM Nusantara + gambar + sentuh + JNI + DSP)
  untuk arm64-v8a dan armeabi-v7a, tanpa header NDK dan tanpa kode
  Java/XML. Kelas Activity/Service/pendengar di `classes.dex`
  (package `id.pla.equalizer`) ditulis langsung sebagai bytecode
  DEX oleh generator buatan sendiri (`alat/buat_dex.py`), dan
  manifest APK adalah format biner wajib Android yang dihasilkan
  pengemas buatan sendiri (`alat/kemas_apk.py`).

### Batasan mode DSP Murni (jujur)

- Perlu Android 10+ dan izin `RECORD_AUDIO`; dialog persetujuan
  MediaProjection muncul **setiap kali** menyalakan, dan layanan
  latar dengan notifikasi tetap berjalan selama menyala.
- Aliran tangkap→DSP→speaker punya jeda kecil (perkiraan
  100–250 ms): perubahan kolom real-time untuk musik, tetapi video
  bisa tidak sinkron bibir/suara sebesar jeda itu.
- Aplikasi bisa menolak ditangkap (kebijakan tangkap/DRM): untuk
  aplikasi itu tangkapan sunyi. Panggilan, alarm, dan navigasi
  memang tidak ditangkap.
- Peredaman suara asli mengandalkan penurunan volume aliran musik;
  di sebagian perangkat tangkapan bisa ikut mengecil atau suara asli
  tidak teredam bersih. Tombol volume fisik selama menyala
  membingungkan karena volume musik sengaja 0.
- **Belum teruji di HP fisik.** Yang terverifikasi di sini: uji
  bahasa, uji DSP, uji host VM, tanda tangan APK, manifest, dan
  kelas DEX. Alur izin, tangkapan sungguhan, peredaman, dan latensi
  nyata hanya bisa dibuktikan di perangkat nyata.
- Perbaikan crash v2 (versi 3.0): encoding invoke DEX format 35c
  di alat/buat_dex.py tertukar nibble A (jumlah argumen) dan G
  (register kelima), sehingga verifier ART menolak kelas
  MainActivity saat dimuat dan aplikasi crash begitu dibuka di HP
  fisik. Sudah diperbaiki dan dikunci uji regresi uji/test_dex.py.
  Sekalian diperbaiki: indeks JNI CallFloatMethod (55, bukan 58),
  JNIEnv tidak lagi dipakai lintas utas, guard NULL pada pembantu
  JNI, validasi buffer jendela, fallback layar status terang bila
  SurfaceView gagal, dan log checkpoint jalur mulai (tag Nusantara).
- Perbaikan crash v3 (versi 4.0), ditemukan dengan membandingkan
  DEX/manifest kita terhadap acuan javac+d8+aapt2 (acuan hanya guru
  di luar APK, tidak masuk hasil): konstruktor induk ditulis
  invoke-super padahal yang benar invoke-direct untuk <init>
  (verifier ART menolaknya), dan APK tidak menyertakan
  resources.arsc kosong yang selalu disertakan aapt2. Keduanya
  diperbaiki; uji jalur mulai host dengan JNIEnv tiruan
  (runtime/uji_mulai.c, ASAN/UBSAN) ditambahkan ke bangun.sh uji.
- Perbaikan aksesibilitas v5 (versi 6.0): aplikasi terbuka dan
  tampilannya rapi, tetapi pengguna TalkBack menggeser/menyentuh
  dan tidak terjadi apa-apa selain nama aplikasi disebut, karena
  SurfaceView tanpa pohon aksesibilitas tidak terlihat TalkBack.
  Ditambah pohon virtual PlaView/PlaAkses — tetapi di HP Samsung
  pengguna pohon virtual itu tidak dijelajahi TalkBack: geser
  kanan/kiri mentok seperti menabrak dinding, fokus terkunci.
- Perbaikan aksesibilitas v6 (versi 7.0): pohon virtual dibuang,
  diganti Button/SeekBar Android asli transparan seperti di atas
  (kelas pendengar PendengarKlik/PendengarGeser/PendengarSinkron
  dari generator DEX kita, dibandingkan terhadap acuan javac+d8
  di /tmp dan identik semantik). Harness host JNIEnv tiruan
  mensimulasikan pembuatan 9 Button + 32 SeekBar, sinkronisasi
  label/posisi/progress/visibility, klik Nyalakan, ubah SeekBar
  dari pengguna 50→55, fromUser=false diabaikan, +Band
  menampilkan SeekBar ke-17, preset Bass tercermin, dan sentuhan
  langsung di kolom. Belum teruji TalkBack di HP fisik.
- Perbaikan crash setelah dialog bagikan layar v7 (versi 8.0):
  TalkBack v7 sudah bagus di HP pengguna, tetapi sesudah memilih
  aplikasi di dialog MediaProjection aplikasi terhenti. Penyebab
  yang ditemukan: pola pemeriksaan `if (!hasil ||
  jni_ada_eksepsi(env))` di 16 tempat — bila panggilan JNI
  melempar (mis. `getMediaProjection` ditolak), hasilnya NULL dan
  short-circuit `||` membuat eksepsi tidak pernah dibersihkan;
  panggilan JNI berikutnya dan kembali ke Java dengan eksepsi
  tertunda menghentikan aplikasi. Semua pola dibalik agar eksepsi
  selalu diperiksa/dibersihkan dulu. Sekalian: di Android 14+
  dialog diminta konfigurasi layar bawaan
  (`MediaProjectionConfig.createConfigForDefaultDisplay`) agar
  tidak menawarkan memilih satu aplikasi (tangkapan satu aplikasi
  membatasi/menggagalkan tangkap suara); sebelum dialog muncul
  aplikasi mengumumkan dan menampilkan penjelasan bahwa "bagikan
  layar" di sini hanya izin menangkap suara pemutar lain, layar
  tidak direkam, pilih Mulai sekarang; kegagalan tahap apa pun
  membersihkan keadaan, memulihkan volume, menghentikan layanan,
  mengembalikan status mati, dan mengumumkan "Gagal menyalakan
  DSP Murni, coba mode Seketika"; `registerCallback` dan
  `startRecording`/`play` yang melempar kini fatal bersih, bukan
  tertelan; ByteBuffer audio diberi urutan byte native dan
  clear/rewind tiap blok; layanan `START_NOT_STICKY` (token sekali
  pakai). Harness host kini mensimulasikan seluruh jalur
  onActivityResult -> layanan foreground -> getMediaProjection ->
  registerCallback -> tangkap/DSP/putar -> matikan, plus eksepsi
  tiruan di 9 tahap, membuktikan tidak ada eksepsi tertunda dan
  volume pulih. Kelas MainActivity/LayananTangkap/
  PendengarProyeksi dibandingkan lagi terhadap acuan javac+d8:
  identik kecuali pilihan register onStartCommand. Belum teruji
  di HP fisik.
- Perbaikan crash awal dialog izin v8 (versi 9.0): di HP pengguna
  aplikasi terhenti justru saat dialog bagikan layar mulai muncul.
  Alur izin disederhanakan ke bentuk paling klasik dan teruji:
  konfigurasi proyeksi API 34 dibuang sepenuhnya, dialog dibuka
  dengan `createScreenCaptureIntent()` tanpa argumen +
  `startActivityForResult`; izin `RECORD_AUDIO` dan
  `POST_NOTIFICATIONS` diminta berurutan satu per satu (bukan
  sekaligus dalam satu array); `onActivityResult`/
  `onRequestPermissionsResult` di DEX kini memanggil super dulu
  seperti acuan Java (dibandingkan per metode melawan javac+d8:
  registers/ins/outs dan instruksi identik, termasuk kelas
  PendengarTunda baru). Tiap tahap diumumkan singkat ke TalkBack
  sebelum dialognya dibuka, dengan jeda ~1 detik lewat
  Handler.postDelayed agar pengumuman tidak bentrok dengan dialog
  sistem: "Meminta izin suara", "Meminta izin notifikasi",
  "Membuka dialog bagikan layar", "Izin diterima, menyalakan
  DSP", "DSP Murni menyala", atau "Gagal menyalakan DSP Murni,
  coba mode Seketika" — tahap terakhir yang terdengar menunjukkan
  titik berhentinya bila masih bermasalah. Semua indeks tabel JNI
  diverifikasi terhadap jni.h resmi (runtime/uji_indeks_jni.c,
  offsetof JNINativeInterface; dijaga uji/test_jni.py). Harness
  host mensimulasikan alur izin dari keadaan belum ada izin,
  penolakan dialog, dan eksepsi di tahap awal
  (requestPermissions/createScreenCaptureIntent/
  startActivityForResult/postDelayed/announceForAccessibility).
  Belum teruji di HP fisik.
- Versi 10.0: mode Seketika menjadi bawaan (langsung menyala
  tanpa memilih aplikasi; DSP Murni tetap lewat tombol mode, dan
  mengganti mode saat menyala mematikan dulu). Crash v9 sesudah
  "Izin diterima, menyalakan DSP" ditangani dengan pengumuman
  tahap kecil sebelum tiap langkah layanan/penangkapan:
  "Memulai layanan", "Mengambil izin proyeksi", "Mendaftarkan
  penangkap", "Menyiapkan penangkap suara", "Menyiapkan pemutar
  hasil", "Memulai aliran suara", lalu "DSP Murni menyala" —
  tahap terakhir yang terdengar menunjuk langkah persisnya.
  Kelas MainActivity/LayananTangkap/PendengarProyeksi dibandingkan
  lagi per metode melawan acuan javac+d8 di /tmp (identik kecuali
  pilihan register onStartCommand), tanda tangan API jalur
  tangkap diperiksa javap android.jar 34, state pemutar sesudah
  play kini diperiksa. Harness memverifikasi urutan tahap,
  bawaan Seketika tanpa dialog, dan eksepsi tiruan di 14 tahap
  sesudah izin. Belum teruji di HP fisik.
- Perbaikan layar hitam v1: frame pertama sekarang digambar segera
  saat jendela/surface dibuat, diperiksa sebelum tidur menunggu
  peristiwa, dicoba ulang berkala sampai berhasil diposting, dan
  kegagalan tampil sebagai layar status terang berteks besar, bukan
  hitam polos.

## Membangun APK

```bash
./runtime/bangun.sh uji          # runtime 3 ABI + uji host
python3 kompiler/nusantara.py compile aplikasi/equalizer.nus dist/equalizer.nbc
python3 alat/buat_dex.py --out dist/classes-tangkap.dex
./alat/bangun_apk.sh --jalur-tangkap --dex dist/classes-tangkap.dex \
  --version-code 46 --version-name 46.0 \
  --so-arm64 runtime/build/arm64-v8a/libnusantara.so \
  --so-armv7 runtime/build/armeabi-v7a/libnusantara.so \
  --so-x86-64 runtime/build/x86_64/libnusantara.so \
  --ikon aplikasi/ikon.png \
  --nbc dist/equalizer.nbc --nus aplikasi/equalizer.nus \
  --out dist/PlaEqualizer.apk
```

Pengemas APK (manifest biner, dex, penyelarasan, tanda tangan
v1+v2) semuanya implementasi sendiri di Python; OpenSSL hanya membuat
kunci/sertifikat. APK terverifikasi `apksigner verify` dan
`aapt2 dump badging`, tetapi belum teruji dipasang di HP fisik.

## Versi 20.0

- Crossover ukuran bos persis: Sub 20-75 Hz, Low 80-250 Hz,
  Mid 300 Hz-4 kHz, High 5-20 kHz, volume kolom angka normal 50
  sendiri-sendiri. Titik frekuensi tiap jalur bisa dipilih dari
  daftar tegak (Sub 50/60/75/90, Low 150/200/250/300,
  Mid 1000/2000/3000/4000, High mulai 4000/5000/6000/8000 Hz);
  bawaan tetap ukuran bos. Seketika: cutoff MBC mengikuti titik
  (5 band termasuk peralihan Mid-High agar tidak ada celah
  membisukan, semua band enabled bersama — dokumentasi resmi
  Android DynamicsProcessing.MbcBand: band mati dibisukan,
  cutoff adalah frekuensi teratas band). DSP Murni: crossover
  buatan sendiri titik dinamis.
- Kemiringan potongan crossover daftar tegak bercentang:
  6 dB/oktaf lembut, 12 dB/oktaf umum (bawaan tercentang,
  paling umum crossover pasif/komponen), 24 dB/oktaf
  profesional (standar aktif). DSP persis (orde-1 Butterworth /
  Linkwitz-Riley orde-2 / dua Butterworth orde-2); Seketika API
  MBC Android tidak menyediakan parameter kemiringan, didekati
  skala pemisahan gain 0,75/1,0/1,15.
- Menu Potong Frekuensi daftar tegak bercentang: potong bawah
  (high-pass) Mati/20/30/40/60 Hz bawaan 20 Hz, potong atas
  (low-pass) Mati/16/18/20 kHz bawaan mati, kemiringan mengikuti
  pilihan crossover. Praktik umum (riset web 2026-12-20:
  hve.hexart.io, theghostproduction.com, sonusgearflow.com,
  aiaudiotoolhub.com, soundslikeyoumusic.com): high-pass membuang
  dengung/rumble di bawah cutoff, low-pass membuang desis di
  atasnya, cutoff titik -3 dB, 6 lembut/12 seimbang/24 tegas,
  high-pass ~20 Hz membuang subsonik tanpa memakan bass musik.
  Seketika lewat gain band Pre-EQ, DSP filter buatan sendiri.
- Menu Kompresor Analog daftar tegak: Nyala/Mati bercentang
  (bawaan nyala), Ambang -24/-18/-12/-6 dB (bawaan -18),
  Rasio 2:1/3:1/4:1/8:1 (bawaan 2:1), Serang 5/10/20/50 ms
  (20), Lepas 100/200/400/800 ms (200), Lutut Lembut/Keras
  (lembut), Penguat Akhir 0/+1/+2/+4/+6 dB (0, bersih).
  Praktik kompresor analog (riset web 2026-12-20: armonai.app,
  sounds.f8ware.com, clearedtodrop.com, tabdsp.com): bus lembut
  rasio 1,5-2:1, serang 10-30 ms, lepas 100-300 ms, pengurangan
  1-2 dB; vokal 3-4:1 serang 5-15 ms; bass 4:1 serang 10-20 ms.
  Seketika lewat MBC DynamicsProcessing, DSP kompresor buatan
  sendiri detektor puncak + saturasi lembut 8% kehangatan.
- Menu Mixer daftar tegak: Volume Kiri/Kanan kolom angka normal
  50, Keseimbangan Tengah/Kiri/Kanan bercentang (bawaan tengah),
  Samakan Kiri Kanan (50/50 tengah). Seketika lewat inputGain
  tiap kanal DynamicsProcessing (setInputGainbyChannel), DSP
  gain L/R buatan sendiri dihaluskan anti-klik. Bawaan 50/50
  tengah bersih datar.
- Uji: 33 unittest Python OK; bangun.sh uji ASAN/UBSAN lulus
  (DSP crossover titik/kemiringan/potong/kompresor/mixer,
  parameter Seketika, harness JNIEnv tiruan label TalkBack
  semua menu baru). Belum teruji di HP fisik.

## Versi 21.0

- Struktur menu utama terpisah jelas, urutan jelajah TalkBack:
  Nyalakan/Matikan, Preset, Jumlah Band, Crossover,
  Kompresor Analog, Mixer, Potong Frekuensi, Bass Panjang,
  Spektrum, Mode, lalu kolom band. Mixer dan Kompresor adalah
  menu sendiri sejajar Crossover — bukan di dalam layar
  Crossover (layar Crossover hanya potongan + Sub/Low/Mid/High)
  dan bukan tercampur kolom band. Bass Panjang juga menu
  sendiri (Kekuatan + Ekor). Penyetelan suara tidak diubah.
- Tidak ada tombol Kembali/Selesai di dalam aplikasi.
  Tombol kembali bawaan HP (`onBackPressed` di MainActivity
  hasil generator DEX, dibandingkan acuan Java di /tmp)
  memanggil native `kembali_layar`: dari daftar/menu/panel
  mana pun kembali ke menu sebelumnya (panel isi crossover ke
  menu Crossover, panel volume mixer ke menu Mixer, daftar
  titik frekuensi ke panel isi, daftar kemiringan ke
  Crossover, daftar parameter kompresor ke Kompresor, daftar
  keseimbangan ke Mixer, menu lain ke layar utama) dan layar
  tujuan diumumkan TalkBack. Hanya di layar utama tombol
  kembali HP keluar seperti biasa.
- Baris status tahap DSP di layar utama kini kotak kuning
  kontras tinggi berteks hitam besar di bawah judul, tidak
  tertutup tombol/kolom; tahap terakhir selalu tampil di
  tangkapan layar walau TalkBack tidak membacakannya.
  Pengumuman status akses yang panjang tidak lagi menimpa
  teks tahap singkat. Bila alur berhenti, status layar
  menyebut tahap berhentinya.
- Harness memverifikasi urutan label menu utama, layar
  Crossover tanpa Mixer/Kompresor/Potong, kembali HP dari
  daftar preset/panel/menu ke layar sebelumnya dan keluar di
  layar utama, serta piksel kotak status tahap tergambar.
  Belum teruji di HP fisik.

## Versi 22.0

- Kontrol kolom sungguhan pola acuan bos: label keterangan di
  atas, SeekBar asli Android di bawahnya dengan garis kolom
  dan nilai terbaca TalkBack, diatur langsung dengan geser
  atas/bawah, tombol volume, atau sentuh langsung menggeser
  kolomnya. Panel isi Tambah/Kurang untuk kontrol kolom
  dihapus. Slot Button/SeekBar berurutan di FrameLayout akar
  agar urutan jelajah TalkBack persis urutan layar.
- Layar "Crossover 4-Way" persis acuan, satu daftar tegak:
  1W Subwoofer 20-75 Hz, 2W Bass 80-250 Hz, 3W Menengah
  300-4500 Hz, 4W Tinggi 5000-20000 Hz; tiap jalur kontrol
  Frekuensi sendiri (persen 0-100 memetakan Hz dalam
  rentangnya, label selalu persen + Hz) dan Volume sendiri
  (normal 50). Menggeser Frekuensi mengubah titik crossover
  Seketika (cutoff MBC) dan DSP Murni; Volume mengubah gain
  jalur; semua band MBC enabled bersama agar daerah lain
  tidak dibisukan/pelan, bass lembut dijaga. Kemiringan
  potongan bercentang 6/12/24 dB sesudah keempat jalur.
- Pola sama untuk Mixer (Volume Kiri/Kanan normal 50,
  Keseimbangan, Samakan), Kompresor Analog (Ambang, Rasio,
  Serang, Lepas, Penguat Akhir tiap parameter label + kolom
  sendiri, Lutut pilihan), Bass Panjang (Kekuatan kolom,
  Ekor pilihan), Potong Frekuensi (Bawah 0-60 Hz, Atas
  0-20 kHz), dan daftar kolom band "32 Band Frekuensi"
  (mengikuti jumlah band terpilih; tiap band baris
  "20 Hz : 50" + kolom, 8 band per halaman dengan tombol
  Band Sebelumnya/Berikutnya, menu Kolom Band di layar
  utama).
- Uji: 33 unittest Python OK; bangun.sh uji ASAN/UBSAN
  lulus termasuk harness SeekBar asli (label, progress,
  callback pengguna menerapkan suara, callback programatik
  diabaikan), urutan Crossover 4-Way, menu terpisah,
  kembali HP, status tahap, preset. Pratinjau visual tiap
  layar diperiksa menyerupai acuan. Belum teruji di HP
  fisik.

## Versi 23.0

- Kolom = kotak isian angka sungguhan (EditText Android asli,
  inputType number; Ambang kompresor bertanda), label pendek di
  atasnya persis acuan. Bos mengetuk kolom, papan ketik angka
  muncul, mengetik sendiri, Selesai/Enter menerapkan langsung
  ke suara + pengumuman singkat. SeekBar/slider dan panel
  tambah-kurang dihapus. Berlaku kolom band, Crossover
  Frekuensi persen+Hz dan Volume, Mixer, Kompresor, Bass
  Panjang, Potong Frekuensi. Nilai luar rentang ditolak,
  nilai lama tetap, pengumuman menyebut rentangnya.
- Volume crossover dan Mixer 0-200, normal 100: 100 datar,
  150 = +3 dB, 200 = +6 dB lembut, 0 mati. Tanpa penurunan
  preamp/headroom yang mengimbangi: menaikkan Volume benar
  benar lebih besar, daerah lain tetap, keseluruhan tidak
  turun. Limiter hanya pengaman puncak.
- 100 preset bernama jelas (Dangdut, Koplo, Campursari, Pop,
  Rock, Jazz, EDM, Akustik, Vokal, Podcast, Film, Bass
  Analog, Treble, alat musik, kegunaan, variasinya), daftar
  tegak 10 per halaman dengan Preset Sebelumnya/Berikutnya,
  terpilih tercentang. Kurva lembut 12/16/24/32 band,
  Dangdut vs Koplo jelas berbeda, Koplo 300 Hz-1 kHz
  terangkat. Preset hanya mengubah kolom band.
- Berkas sendiri-sendiri: tiap preset satu berkas
  `aplikasi/preset/preset-001-datar.nus` sampai
  `preset-100-...nus`; kolom isian, crossover, mixer,
  kompresor, bass, potong, daftar pilihan masing-masing
  berkas modul `masukkan` sendiri.
- Deskripsi panjang di aplikasi dihapus; label pendek saja.
  Status tahap DSP kuning tetap singkat.
- Uji: 34 unittest Python OK; bangun.sh uji ASAN/UBSAN lulus
  (EditText asli/inputType/imeOptions/label/nilai/Selesai,
  penolakan >200, gain Volume 150/200 crossover+mixer tanpa
  preamp turun, 100 berkas preset, menu terpisah, kembali
  HP). Pratinjau visual tiap layar diperiksa. Belum teruji
  di HP fisik.

## Versi 24.0

- Keluhan bos v23: mengisi angka tidak ada perubahan, susunan
  kolom membingungkan langsung angka tanpa penjelasan, volume
  semuanya nol. Akar masalahnya: penerapan hanya terjadi saat
  Selesai/Enter (bos yang tidak menekan Selesai tidak mendapat
  perubahan apa pun), label TalkBack tidak menyebut rentang,
  judul jalur crossover adalah perhentian tombol yang tidak
  melakukan apa-apa, dan batas kolom hanya kotak bawahnya
  sehingga label di atasnya bukan bagian kolom. Sekarang tiap
  ketikan yang sah langsung diterapkan real time lewat
  TextWatcher (`PendengarTeks` DEX, slot di field kelas),
  tanpa menunggu Selesai/Enter/fokus hilang; fokus hilang
  (`PendengarFokus`) dan Selesai/Enter tetap menerapkan
  sebagai pengaman. Kotak kosong/tanda minus sementara tidak
  merusak suara dan tidak diumumkan; angka luar rentang saat
  mengetik tidak diterapkan, pada Selesai/fokus hilang
  ditolak dengan pengumuman rentang dan kotak kembali ke
  nilai lama. setText programatik dijaga agar tidak memicu
  TextWatcher. Deskriptor TextWatcher/OnFocusChangeListener
  dibandingkan acuan Java yang dikompilasi lokal terhadap
  android.jar 34; DEX lolos dexdump (celah padding class_data
  yang ditolak verifier diperbaiki di generator).
- Label tiap kolom jelas singkat di atas kolomnya: nama
  kontrol + rentangnya, mis. "Volume 1W Subwoofer, 0 sampai
  200" dengan angka di kotaknya; label TalkBack menyebut
  nilai sekarang. Seluruh baris label+kotak adalah batas
  kolomnya; EditText transparan dengan angka di bagian bawah
  baris agar label gambar tidak tertutup.
- Nilai awal persis foto acuan bos: crossover Frekuensi
  0 persen semuanya (0 = Hz awal rentang jalurnya: 1W 20 Hz,
  2W 80 Hz, 3W 300 Hz, 4W 5000 Hz; label "Frekuensi 1W
  Subwoofer, 0 persen, 20 Hz") dan Volume 0 semuanya, rentang
  Volume 0-200. Analog crossover memang mulai dari nol.
  Volume 0 = tanpa tambahan (suara lewat apa adanya, bukan
  mati); menaikkan dari 0 menambah besar jalur itu real time
  (100 = +3 dB, 200 = +6 dB), tanpa penurunan preamp, jadi
  tidak pernah jadi pelan. Berlaku Seketika (MBC) dan DSP
  Murni (gain jalur 1 + volume/200).
- Kolom band equalizer labelnya frekuensi Hz jelas (mis.
  "20 Hz, sekarang 50, 0 sampai 100, normal 50"), nilai
  diketik 0-100 normal 50: di bawah 50 mengurangi, 50 ke
  atas menambahkan. 100 preset berkas sendiri-sendiri tetap,
  hanya mengubah kolom band.
- Uji: 34 unittest Python OK; bangun.sh uji ASAN/UBSAN lulus
  termasuk harness ketikan per huruf real time (band 7 lalu
  75 langsung berubah, kotak kosong/101 tidak merusak, fokus
  hilang menolak; Volume crossover 1-15-150 langsung naik
  +4,5 dB jalur lain tetap, 200 +6 dB, 201 ditolak), nilai
  awal crossover 0/0 dan band 50 tampil di kotak, label
  Hz+rentang, 100 preset, menu terpisah, kembali HP, status
  tahap. Pratinjau visual `dist/pratinjau-v24.png` diperiksa:
  crossover Frekuensi 0/Volume 0, band 50, mixer 100.
  Belum teruji di HP fisik.

## Versi 25.0

- Keterangan TETAP di tiap kolom, persis dua tangkapan layar
  acuan bos. Keluhan v24: keterangan hanya pengumuman suara
  saat mengetik lalu cepat hilang, jadi bos tidak tahu sudah
  sampai frekuensi berapa, volume berapa. Sekarang label
  tertulis di atas kotaknya dan berubah real time setiap
  ketikan angka yang sah; label yang digambar dan label
  TalkBack kolomnya sama persis. Pengumuman suara singkat
  tetap ada, tetapi keterangan utama adalah label tetap itu.
  Contoh persis gambar: "Frekuensi 1W Subwoofer 40%, 42 Hz"
  kotak 40, "Volume 1W Subwoofer 95%" kotak 95,
  "Frekuensi 3W Menengah 20%, 1140 Hz",
  "Volume 3W Menengah 110%", "20 Hz : 0 dB" kotak 0,
  "232 Hz : 0 dB". Pemetaan persen ke Hz linear dalam
  rentang jalur sama seperti gambar (0% = 20/80/300/5000 Hz,
  40% 1W = 42 Hz, 20% 3W = 1140 Hz).
- Satuan mengikuti gambar: band equalizer dB mulai 0
  (kotak diisi dB -12 sampai +12, papan ketik bertanda
  minus; gain band = angka dB yang diketik, Seketika dan
  DSP Murni sama), crossover Frekuensi persen+Hz mulai 0,
  Volume persen mulai 0 sampai 200. Ini menggantikan nilai
  band normal 50 di tampilan; 100 preset Umum dipetakan ke
  dB dari kurva lama 0-100 normal 50 (gain Seketika lama
  dipertahankan, maks +4 dB) agar karakter lembutnya sama.
  Pola label tetap nama+nilai+satuan juga di Mixer
  ("Volume Kiri 100%"), Kompresor ("Ambang -18 dB",
  "Rasio 2 banding 1"), Bass Panjang
  ("Kekuatan Bass Panjang 0%"), Potong Frekuensi
  ("Potong Bawah 20 Hz", "Potong Atas 0 kHz").
- Preset berkelompok 300: Umum 1-100 yang sudah ada,
  Dangdut Koplo 1-100 baru, DJ 1-100 baru. Daftar tegak
  berkelompok label pendek: tombol Preset membuka
  "Preset Umum / Preset Dangdut Koplo / Preset DJ"
  (masing-masing 1 sampai 100), lalu daftar 10 per halaman
  kelompok itu; tombol kembali HP dari daftar ke kelompok,
  dari kelompok ke layar utama. Tiap preset berkasnya
  sendiri satu per satu: `aplikasi/preset/` (Umum),
  `aplikasi/preset-dangdut-koplo/` (dk-001..100),
  `aplikasi/preset-dj/` (dj-001..100), indeks kelompok
  `aplikasi/preset-dangdut-koplo.nus` dan
  `aplikasi/preset-dj.nus`. Kurva Dangdut Koplo: kendang
  300 Hz-1 kHz terangkat di atas bass (maks +6 dB),
  bass lembut hangat, variasi dangdut bulat vs koplo
  agresif tak tajam (Dangdut Bulat, Koplo Kendang,
  Koplo Tak, Kendang Dut/Tung/Tak, Orkes Melayu, dll
  masing-masing variasi 1-5). Kurva DJ: bass dalam dan
  kick terangkat, vokal jernih, treble naik, maks +6 dB
  tidak kasar dan tidak pelan (EDM, House, Trance,
  Techno, Dubstep, Trap, Hardstyle, Club, Festival, dll
  variasi 1-5). Preset hanya mengubah kolom band.
- Uji: 34 unittest Python OK (label tetap digambar =
  label TalkBack, ketik 40 -> "40%, 42 Hz", volume 95 ->
  "95%", band 6 -> "20 Hz : 6 dB", 300 nama unik, tiap
  kelompok tepat 100 berkas, kurva dB -2..+6 tanpa
  lonjakan, karakter kendang DJ/Dangdut Koplo, alur
  kelompok + kembali HP); bangun.sh uji ASAN/UBSAN lulus
  (harness JNI: ketik -6 lalu 6 dB keterangan tetap dan
  gain berubah real time band jauh tetap 0, crossover
  40%/95% keterangan tetap, mixer/kompresor/bass/potong
  label tetap, 300 preset berkelompok, menu terpisah,
  kembali HP, status tahap). Pratinjau visual
  `dist/pratinjau-v25.png` diperiksa menyerupai gambar
  bos. Belum teruji di HP fisik.

## Versi 26.0

- Keterangan kolom menjadi perhentian TalkBack tersendiri
  SEBELUM kotaknya, di semua layar kolom (band equalizer,
  Crossover, Mixer, Kompresor, Bass Panjang, Potong
  Frekuensi). Keluhan bos v25 dari tangkapan layar Crossover:
  yang terdengar saat menjelajah hanya kolom-kolom dan angka,
  tanpa keterangan di sebelahnya. Penyebabnya: keterangan
  v25 hanya digambar di SurfaceView (bukan perhentian
  aksesibilitas) dan label TalkBack hanya menempel sebagai
  contentDescription/hint EditText, yang tidak dibacakan
  menggantikan angka di kotaknya. Dokumentasi resmi Android
  (developer.android.com/guide/topics/ui/accessibility/
  views/principles-views, bagian Editable elements dan
  Pairs of elements where one describes the other; Android
  Accessibility Help, Editable View labels,
  support.google.com/accessibility/android/answer/6378120):
  pasangan EditText + View penjelas dihubungkan dengan
  labelFor pada View penjelas, dan contentDescription pada
  EditText dapat mengganggu kemampuan layanan aksesibilitas
  menjelaskan teks yang diketik pengguna.
- Sekarang tiap slot kolom berisi Button + TextView
  keterangan asli + EditText asli berurutan di akar, jadi
  urutan jelajah TalkBack persis: keterangan, kotak,
  keterangan berikutnya, kotak berikutnya. TextView
  berteks persis gambar bos ("Frekuensi 1W Subwoofer 0%,
  20 Hz", "Volume 1W Subwoofer 0%", "20 Hz : 0 dB"),
  importantForAccessibility YES, screenReaderFocusable,
  labelFor menunjuk EditText slotnya, batasnya bagian atas
  baris di atas kotak (sentuh langsung di keterangan
  membacakan keterangan, sentuh di kotak masuk EditText).
  EditText tidak lagi diberi contentDescription/hint.
  Keterangan TextView berubah real time mengikuti ketikan
  angka yang sah, sama seperti label gambar.
- Diam saat mengetik (penegasan bos): tidak ada pengumuman
  suara per ketikan dan tidak ada teks ngambang/terbang
  yang membuat TalkBack mengucapkan kata-kata panjang.
  Bos cukup menekan angka yang diinginkan, suara berubah
  real time diam-diam; kalau ingin tahu perubahannya, bos
  geser ke keterangan sebelum kolomnya. Penolakan luar
  rentang juga diam: kotak kembali ke nilai sah terakhir
  dan keterangan tetap menunjukkan nilai yang berlaku.
- Uji: harness JNI tiruan membuktikan 64 Button + 64
  TextView keterangan + 64 EditText, urutan anak akar
  Button/TextView/EditText per slot, keterangan terlihat/
  penting akses/screenReaderFocusable/labelFor/batas di
  atas kotak untuk band dan kedelapan kolom Crossover,
  teks keterangan berubah saat mengetik (band -6/6 dB,
  Frekuensi 40% 42 Hz, Volume 95%/150%), dan pengumuman
  tetap kosong sesudah ketikan/selesai/fokus hilang di
  band, crossover, mixer, bass. Regresi preset 300
  berkelompok, menu terpisah, kembali HP, rantai bersih,
  dan jalur tangkap tetap lulus. Pratinjau visual
  `dist/pratinjau-v26.png` diperiksa menyerupai gambar bos
  (keterangan di atas kotak kolom). Belum teruji di HP
  fisik.


## Versi 27.0

- Fokus DSP Murni (mesin buatan kita dari nol). Audit jalur
  tangkap melawan dokumentasi resmi Android (Media
  projection, Foreground service types, Capture video and
  audio playback) dan acuan Java resmi yang dikompilasi lokal
  sebagai guru (javac + d8, dexdump dibandingkan; acuan tidak
  ikut dikirim). Manifest/DEX terbukti benar: izin
  RECORD_AUDIO, FOREGROUND_SERVICE,
  FOREGROUND_SERVICE_MEDIA_PROJECTION, POST_NOTIFICATIONS;
  LayananTangkap exported=false foregroundServiceType 0x20;
  onActivityResult/onStartCommand/onStop identik acuan.
- Akar masalah yang ditemukan dan diperbaiki:
  1. Sebab eksepsi JNI dibuang diam-diam dan pesan gagal
     panjang (>90 huruf) ditolak baris status, sehingga
     status kuning berhenti di tahap lama tanpa sebab.
     Sekarang nama kelas + pesan eksepsi Android dicatat,
     status singkat "Gagal DSP: <tahap>" selalu tertulis,
     pengumuman lengkap menyebut tahap + Sebab.
  2. startForeground kini PERTAMA di onStartCommand
     LayananTangkap, bertipe mediaProjection, sebelum
     extras/getMediaProjection (urutan resmi Android 14);
     fallback startForeground tak bertipe dihapus.
  3. Android 14+ memakai
     MediaProjectionConfig.createConfigForDefaultDisplay
     (seluruh layar resmi) agar tangkapan mencakup semua
     aplikasi, bukan satu aplikasi yang bisa sunyi.
  4. Format tangkap diganti float -> PCM16 48 kHz stereo
     (format contoh resmi, paling umum diterima antar-HP),
     dikonversi ke float untuk DSP kita lalu kembali PCM16.
  5. Volume musik asli hanya diredam sesudah bukti sampel
     tertangkap tidak sunyi; token persetujuan sekali pakai
     dibuang sesudah getMediaProjection; extras dibaca
     dengan getParcelableExtra bertipe di Android 13+.
- Uji: harness JNIEnv tiruan membuktikan urutan resmi
  startForegroundService -> startForeground tipe 0x20 ->
  getMediaProjection -> registerCallback ->
  addMatchingUsage -> AudioRecord.build -> startRecording
  -> AudioTrack.play, sampel PCM16 diproses DSP dan ditulis,
  volume diredam sesudah tangkapan dan dipulihkan saat mati,
  eksepsi tiap tahap mengumumkan Sebab. 34 unittest dan
  bangun.sh uji ASAN/UBSAN lulus. Belum teruji di HP fisik;
  bila masih gagal, status kuning + pengumuman kini menyebut
  tahap dan sebab Android-nya.

## Versi 28.0

- Jumlah Band daftar tegak: 12/16/24/32/**48/64 Band**
  (64 lengkap). Frekuensi tersebar log 20 Hz-20 kHz,
  keterangan sebelum kolom "20 Hz : 0 dB" pola v26,
  ketik dB real time diam. Preset 300 berkelompok tetap
  bekerja di 48/64: kurva 32 band tiap preset (berkasnya
  sendiri-sendiri) dipetakan interpolasi log.
- Mixer per channel dipisah: menu **Channel Kiri** dan
  **Channel Kanan** masing-masing menu sendiri
  (berkas `aplikasi/mixer-kiri.nus` dan
  `aplikasi/mixer-kanan.nus`). Di tiap menu channel ada
  Volume channel itu (kolom angka 0-200 normal 100),
  lalu tombol **Tambah Equalizer**; sesudah ditambah,
  equalizer channel itu langsung bisa dikontrol di menu
  channel tersebut (kolom band dB khusus channel itu,
  keterangan "Kiri 20 Hz : 0 dB" sebelum kolom, 6 band
  per halaman), dan bisa dihapus lewat Hapus Equalizer.
  Keseimbangan dan Samakan Kiri Kanan tetap di menu
  Mixer. Tombol kembali HP dari menu channel kembali ke
  Mixer.
- Equalizer per channel benar-benar hanya mengubah
  channel itu: DSP Murni memakai biquad per kanal buatan
  kita; Seketika memakai `setPreEqBand(kanal, band)`
  DynamicsProcessing yang memang per kanal (gain channel
  ditambahkan ke gain band utama kanal itu saja). Bila
  HP tidak menyediakan metode per kanal, Seketika jatuh
  ke semua kanal dan EQ channel tidak terpisah di HP itu.
- Uji: 34 unittest Python OK (daftar 48/64, preset
  Koplo/Dangdut daerah tengah di 48/64, alur Mixer ->
  Channel Kiri -> Tambah Equalizer -> ketik dB kiri
  saja); `bangun.sh uji` ASAN/UBSAN lulus termasuk DSP
  48/64 band gain terukur 12,00 dB, EQ kiri +12 dB RMS
  kiri 0,2815 kanan tetap 0,0707, harness JNI pilihan
  64/48 Band dan EQ kiri Seketika selisih gain antar
  kanal tepat 6 dB, regresi DSP v27/preset 300/menu/
  kembali HP. Pratinjau `dist/pratinjau-v28.png`
  diperiksa. Belum teruji di HP fisik.


## Versi 29.0

- Fokus tahap memulai aliran suara DSP Murni. Screenshot
  bos menunjukkan status kuning "Gagal DSP: memulai aliran
  suara" tanpa sebab. Akar masalahnya ditemukan dengan
  memeriksa `javap android.jar` 34: kode memanggil
  `AudioTrack.getPlaybackState()I`, metode yang tidak ada;
  nama resmi Android adalah `getPlayState()I`. Panggilan
  itu melempar NoSuchMethodError setiap kali, sehingga DSP
  selalu gagal tepat sesudah `play()`.
- Aliran kini dicoba berurutan 48000 Hz lalu 44100 Hz
  (PCM16 stereo). Tiap percobaan memeriksa
  `getMinBufferSize` AudioRecord dan AudioTrack (nilai
  <= 0 dicatat sebagai ERROR/ERROR_BAD_VALUE), buffer
  2 x minimum atau 200 ms, `getState` sebelum start
  (STATE_UNINITIALIZED dicatat), `getRecordingState`
  sebelum/sesudah `startRecording`, dan `getPlayState`
  sebelum/sesudah `play`; start tidak dipanggil dua kali
  bila sudah berjalan. Percobaan gagal dibersihkan lalu
  laju berikutnya dicoba; DSP disiapkan pada laju yang
  berhasil dengan semua setelan UI diterapkan lagi.
- Bila dua laju gagal, kotak kuning dua baris memuat tahap
  dan sebab persisnya (kelas eksepsi + pesan Android,
  atau state/kode buffer + laju), dan pengumuman TalkBack
  menyebut sebab yang sama. Screenshot berikutnya akan
  menunjukkan sebabnya.
- Uji: harness JNIEnv tiruan mensimulasikan kegagalan
  48000 Hz (getMinBufferSize=-2 ERROR_BAD_VALUE,
  getState=0 STATE_UNINITIALIZED, startRecording
  melempar) lalu keberhasilan fallback 44100 Hz, kegagalan
  dua laju dengan sebab persis di status, dan memastikan
  getPlayState dipakai serta getPlaybackState tidak pernah
  dipanggil. 35 unittest dan `bangun.sh uji` ASAN/UBSAN
  lulus termasuk regresi keterangan kolom, preset 300,
  48/64 band, dan mixer channel. Belum teruji di HP fisik.

## Versi 30.0

- Suara dobel DSP Murni (laporan bos sesudah v29 menyala):
  v29 hanya menurunkan volume musik sekali tanpa
  verifikasi dan hasil DSP di aliran aksesibilitas tidak
  disetarakan, sehingga volume musik mudah naik lagi dan
  suara asli terdengar bersama hasil DSP. Kini sesudah
  tangkapan terbukti tidak sunyi, volume musik + aksesibilitas
  disimpan, volume aksesibilitas disetarakan proporsional
  dengan volume musik asli (hasil DSP setara, tidak pelan),
  tombol volume diarahkan ke aliran aksesibilitas, lalu
  musik diredam berlapis dan diverifikasi
  (`setStreamVolume` 0, `adjustStreamVolume` ADJUST_MUTE,
  `setStreamMute`) sampai `getStreamVolume` 0 atau
  `isStreamMute` benar. Penjaga berkala di utas audio
  mengalihkan kenaikan volume musik ke hasil DSP dan
  meredam lagi. Volume asli dipulihkan persis saat DSP
  mati/gagal/dihentikan sistem. Bila HP menolak peredaman
  penuh, status kuning + pengumuman menyebut jujur
  "suara asli belum teredam penuh". Audio focus ducking
  sengaja tidak dipakai: hanya menurunkan sekitar -14 dB,
  masih terdengar dobel.
- Notifikasi punya aksi: "Matikan" saat menyala,
  "Nyalakan" saat mati (PendingIntent siaran eksplisit ke
  `PenerimaAksi` hasil generator DEX, dibandingkan acuan
  Java; label terbaca TalkBack, badan notifikasi membuka
  aplikasi). Berlaku Seketika dan DSP Murni; menyalakan
  DSP dari notifikasi membuka aplikasi untuk dialog izin
  bagikan layar yang diwajibkan Android.
- Preset baru Pop 1-100, Slow Rock 1-100, Hip Hop 1-100,
  tiap preset berkasnya sendiri. Kelompok kini enam:
  Umum, Dangdut Koplo, DJ, Pop, Slow Rock, Hip Hop,
  total 600. Pop vokal jernih seimbang (maks 4 dB),
  Slow Rock gitar/vokal hangat (maks 4 dB), Hip Hop bass
  dalam + kick dengan vokal maju (maks 6 dB); semua kurva
  lembut tanpa lonjakan antarband di atas 2 dB.
- Muncul sebagai pilihan equalizer pemutar musik:
  manifest mendaftarkan intent-filter resmi
  `android.media.action.DISPLAY_AUDIO_EFFECT_CONTROL_PANEL`
  + kategori DEFAULT pada MainActivity (label
  PlaEqualizer). Extra `EXTRA_AUDIO_SESSION` dan
  `EXTRA_PACKAGE_NAME` dibaca dan dicatat; pengumuman
  "Dibuka dari pemutar musik, PlaEqualizer siap". Efek
  Seketika global sesi 0 tetap mengatur pemutar itu.
  Catatan jujur: hanya pemutar yang memakai panel efek
  sistem Android yang akan menawarkan pilihan ini;
  pemutar dengan daftar equalizer sendiri (mis. sebagian
  pemutar Samsung/Spotify dengan EQ internal) tidak
  menampilkan aplikasi luar di daftarnya, dan itu di luar
  kendali aplikasi mana pun. Di pemutar seperti itu
  PlaEqualizer tetap bekerja global lewat Nyalakan.
- Uji: 36 unittest Python OK (600 preset enam kelompok,
  100 berkas tiap kelompok, karakter Pop/Slow Rock/Hip
  Hop, manifest panel efek); `bangun.sh uji` ASAN/UBSAN
  lulus termasuk peredaman penuh + penjaga volume,
  status peredaman ditolak jujur, aksi notifikasi
  Seketika + DSP, intent panel pemutar, daftar 600
  preset, keterangan kolom, mixer channel. APK
  versionCode 30 / 30.0, 605120 byte, SHA-256
  7f7b64e4f7dbf5e41b3af228e99b20ecde4f9668f57e1c4114c7d129fc382922,
  apksigner v2 + aapt2 badging/xmltree terverifikasi
  (intent panel + DEFAULT terbaca). Belum teruji di HP
  fisik; jangan klaim suara dobel hilang / panel muncul
  sebelum bos mengonfirmasi.

## Versi 31.0

Laporan bos sesudah v30: DSP satu suara, tetapi pelan dan
volume tidak bisa dinaikkan. Akar masalahnya dua: indeks
volume aliran aksesibilitas disetarakan proporsional dengan
indeks musik padahal kurva dB kedua aliran berbeda (di
banyak HP, termasuk Samsung, aksesibilitas jauh lebih pelan
pada indeks setara), dan penjaga volume menafsirkan tombol
volume naik di pemutar (musik 0 menjadi 1) sebagai volume
mutlak kecil, sehingga target jatuh ke sekitar 1 berapa
kali pun ditekan.

- Volume DSP kini targetnya disimpan dalam skala indeks
  musik bos sendiri. Indeks aksesibilitas tetap proporsional
  agar TalkBack tidak ikut sangat keras, lalu gain digital
  DSP buatan kita mengompensasi selisih kurva dB kedua
  aliran yang dibaca lewat API resmi
  `AudioManager.getStreamVolumeDb` (dijepit -12..+18 dB,
  dihaluskan per sampel, pembatas lunak hanya pengaman
  puncak). Hasil DSP setara kerasnya dengan sebelum
  dinyalakan pada volume bos.
- Tombol volume HP diterima lewat MediaSession +
  VolumeProvider resmi Android (`PenyediaVolume` hasil
  generator DEX kita): naik/turun benar-benar menaikkan/
  menurunkan target sampai maksimum skala musik, panel
  volume nilai mutlak juga diterima. Penjaga berkala tetap
  cadangan: kenaikan kecil aliran musik ditafsirkan langkah
  naik, lompatan besar ditafsirkan panel, perubahan
  aksesibilitas diselaraskan; musik selalu diredam lagi
  agar tidak dobel. Saat DSP mati volume musik pulih ke
  target terakhir bos dan aksesibilitas ke nilai semula.
  Aliran aksesibilitas tetap dipilih karena satu-satunya
  aliran mandiri yang tidak ikut tertangkap dan bisa
  diredam aslinya terpisah; alarm/dering tidak pantas untuk
  musik dan bisa menembus mode senyap.
- Mesin efek Gema buatan kita sendiri dari nol
  (`runtime/gema.c`, berkas sendiri): gema seperti di mixer
  digital, bukan gua/konser. Garis tunda stereo
  berumpan-balik 0,35 dengan peredaman nada tinggi di
  lingkarnya sehingga pantulan berulang makin lembut,
  kanal kanan 3% lebih lama agar lebar. Tanpa pustaka
  luar, tanpa efek Android. Menu Gema sendiri: Gema
  Nyala/Mati, Waktu Gema kolom angka 20-1000 ms, Campuran
  Gema kolom angka 0-100%, keterangan sebelum kolom pola
  v26, diam saat mengetik, berubah real time.
- Jujur soal Seketika: API Android hanya menyediakan
  reverb ruangan/preset reverb orang lain yang karakternya
  gua/konser, bertentangan permintaan bos, jadi tidak
  dipakai diam-diam. Gema penuh hanya di DSP Murni mesin
  kita; di Seketika menu Gema tetap bisa diatur dan
  setelannya berlaku begitu DSP Murni menyala.
- Kelompok preset ketujuh Akustik 1-100, tiap preset
  berkasnya sendiri di `aplikasi/preset-akustik/`. Nada
  rendah dikurangi -3/-2 dB, karakter akustik jernih
  (tengah/treble lembut terangkat, tanpa lonjakan
  antarband di atas 2 dB). Memilih preset Akustik
  menyalakan Gema (280 ms, campuran 25% bila belum
  diatur); kelompok lain mematikannya agar bersih. Total
  preset kini 700.
- Uji: 36 unittest Python OK (700 preset tujuh kelompok,
  Akustik bass -3/-2 dB + gema menyala, 14 kelas DEX
  termasuk PenyediaVolume, manifest panel efek);
  `bangun.sh uji` ASAN/UBSAN lulus termasuk volume DSP
  naik/turun/maksimum/panel/aksesibilitas dengan kurva dB
  tiruan mirip Samsung, peredaman penuh tanpa dobel, menu
  Gema + keterangan kolom + diam saat mengetik, ekor gema
  terukur pada waktu gema dan ulangan berikutnya lebih
  pelan, gema mati tanpa ekor, notifikasi, daftar 700
  preset. APK versionCode 31 / 31.0, 637815 byte, SHA-256
  77d7bec195b6477f112230011090caff4804dc30d46a9697caca69e5f8f33006,
  apksigner v2 + aapt2 badging terverifikasi, dexdump
  menunjukkan PenyediaVolume extends VolumeProvider.
  Belum teruji di HP fisik; jangan klaim volume/gema/
  Akustik bekerja di HP bos sebelum bos mengonfirmasi.

## Versi 32.0

Laporan bos sesudah v31: gema belum keluar, suara DSP
masih pelan, dinaikkan volumenya langsung ke nol tetapi
tetap terdengar pelan. Pendekatan v30-v31 (keluaran aliran
aksesibilitas + musik diredam ke 0 + MediaSession/
VolumeProvider) dinyatakan gagal di HP bos dan diganti
berdasarkan dokumentasi resmi Android
(developer.android.com/media/platform/av-capture dan
referensi AudioPlaybackCaptureConfiguration.Builder,
AudioAttributes, AudioManager, AudioTrack):

- Keluaran AudioTrack kini USAGE_MEDIA + CONTENT_TYPE_MUSIC
  + ALLOW_CAPTURE_BY_NONE, PCM float. Tangkapan memakai
  addMatchingUsage MEDIA/GAME/UNKNOWN ditambah
  excludeUid(Process.myUid()) resmi agar hasil DSP kita
  sendiri tidak tertangkap ulang: tidak dobel, tidak gema
  umpan. Kegagalan excludeUid fatal dan disebut sebabnya.
- Suara asli pemutar lain tidak lagi diredam ke nol.
  Aliran musik ditahan di indeks jaga rendah (indeks
  tertinggi yang dB-nya <= dB target bos - 24 dB menurut
  getStreamVolumeDb resmi, minimal indeks 1), dan gain
  digital DSP buatan kita mengompensasi selisihnya (maks
  +36 dB, dihaluskan per sampel, sesudah pembatas lunak
  sehingga PCM float tidak clipping). Hasil DSP setara
  keras target bos; suara asli sekurang-kurangnya sekitar
  24 dB di bawahnya pada kurva volume umumnya.
- Tombol volume musik normal: penjaga berkala membaca
  indeks STREAM_MUSIC, selisih kecil dari indeks jaga
  ditafsirkan langkah naik/turun target, lompatan besar
  ditafsirkan panel volume nilai mutlak, lalu indeks jaga
  + gain diterapkan lagi. Volume tidak jatuh ke nol dan
  target bisa naik sampai maksimum. MediaSession/
  VolumeProvider tidak lagi dimulai (itulah yang membuat
  panel menunjukkan nol di HP bos). Saat DSP mati/gagal
  aliran musik pulih ke target terakhir bos; aliran
  aksesibilitas tidak disentuh sama sekali sehingga
  TalkBack tetap pada volumenya sendiri. Bila aliran musik
  tidak terbukti di indeks jaga, status kuning jujur
  menyebut sebab/indeksnya.
- Gema: akar belum keluar adalah campuran bawaan v31 25%
  x wet 0,8 terlalu halus, apalagi keluaran DSP pelan.
  Mesin gema buatan kita sendiri di runtime/gema.c kini
  multi-tap khas mixer digital (pantulan 35%/62%/100%
  waktu gema, umpan-balik 0,42, wet penuh, kanal kanan 3%
  lebih lama, peredaman nada tinggi di lingkar umpan).
  Bawaan menu nyala dan preset Akustik 320 ms campuran
  45% agar jelas terdengar; tetap bisa diatur kolom angka
  20-1000 ms dan 0-100%, diam saat mengetik, real time.
  Gema penuh hanya DSP Murni; tidak memakai reverb
  Android/orang lain diam-diam di Seketika.
- Uji: 36 unittest Python OK (preset Akustik menyalakan
  gema 320 ms/45%); bangun.sh uji ASAN/UBSAN lulus
  termasuk keluaran USAGE_MEDIA PCM float, excludeUid UID
  sendiri, indeks jaga bukan nol, tombol volume naik tiap
  langkah sampai maksimum dengan kekerasan efektif
  (puncak float x dB indeks jaga) naik, turun, panel
  mutlak, pemulihan notifikasi ke target terakhir,
  aksesibilitas tidak disentuh, ekor gema bawaan
  300-360 ms terukur di keluaran akhir DSP, gain float
  16x tidak dijepit, regresi preset 700/notifikasi/panel
  efek/kolom. APK versionCode 32 / 32.0, 630839 byte,
  SHA-256
  a2e1ebbfc015fd5571227efbfa9381a71ce0b48dfd137f06f51c0a42b8adee2c,
  apksigner v2 + aapt2 badging terverifikasi (package
  id.pla.equalizer, minSdk 29, target 34, native
  arm64-v8a + armeabi-v7a + x86_64). Belum teruji di HP
  fisik; jangan klaim volume/gema bekerja di HP bos
  sebelum bos mengonfirmasi.

## Versi 33.0

Laporan bos sesudah v32: Gema dinyalakan tidak ada suara
gemanya, DSP suaranya tidak ada sama sekali dan dinaikkan
tidak ada perubahan. Ini regresi v32 (keluaran USAGE_MEDIA
PCM float + excludeUid + indeks jaga) dari v30 yang satu
suara walau pelan. V33 mengutamakan suara kembali:

- Jalur keluaran dikembalikan persis yang terbukti bunyi
  di HP bos pada v30: AudioTrack
  USAGE_ASSISTANCE_ACCESSIBILITY, PCM16, musik diredam
  PENUH ke 0 terverifikasi berlapis (setStreamVolume 0 +
  ADJUST_MUTE + setStreamMute), satu suara tidak dobel.
  excludeUid/indeks jaga/PCM float v32 dibuang.
- Pelan v30 diperbaiki tanpa MediaSession/VolumeProvider
  v31 (yang membuat volume jatuh ke nol): indeks
  aksesibilitas proporsional target dibulatkan ke atas +
  gain digital kompensasi selisih kurva dB musik vs
  aksesibilitas lewat getStreamVolumeDb resmi (+6 dB,
  maks +18 dB, dihaluskan, pembatas lunak sebelum gain,
  jepit lunak PCM16 sesudahnya agar tidak kasar).
- Tombol volume diarahkan ke aliran aksesibilitas:
  naik/turun langsung mengubah keluaran DSP sampai
  maksimum, panel tidak menunjukkan nol. Penjaga berkala
  menyelaraskan target simpanan dan meredam lagi musik
  bila dinaikkan pihak lain. Saat mati musik pulih ke
  target terakhir dan aksesibilitas ke nilai semula bos.
- Gema: mesin multi-tap mixer digital buatan kita tetap,
  bawaan 320 ms/45% jelas terdengar, menu Gema
  menyalakan mengubah rantai DSP real time; ekor gema
  terukur di keluaran akhir DSP (energi 300-360 ms
  41,2 saat nyala vs 0,000000 saat mati). Gema penuh
  hanya DSP Murni, tanpa reverb orang lain.
- Uji: 36 unittest Python OK; bangun.sh uji ASAN/UBSAN
  lulus termasuk keluaran akses PCM16 + redam penuh,
  tombol volume naik sampai maks/turun/panel, pemulihan
  notifikasi, status redam ditolak jujur, preset 700,
  menu Gema, kolom keterangan. APK versionCode 33/33.0,
  631512 byte, SHA-256
  aaabf6b80f17af209406d5608a2c86c0a5113e7b66bb7dc864da79651484cff9,
  apksigner v2 + aapt2 badging terverifikasi. Belum
  teruji di HP fisik bos; jangan klaim suara/volume/
  gema bekerja sebelum bos mengonfirmasi.

## Versi 34.0

Laporan bos sesudah v33: DSP ada suaranya, tapi volume
tidak bisa dinaikkan; dinaikkan volume asli langsung ke
nol. Bos bertanya apa karena HP tidak di-root. Bukan soal
root: tombol volume menaikkan aliran musik, lalu penjaga
v33 meredamnya lagi ke nol tanpa menaikkan target DSP.
Gema dimatikan/dinyalakan juga masih belum ada suaranya.

- Tombol volume di depan ditangkap onKeyDown/onKeyUp
  MainActivity hasil generator DEX kita, urutan instruksi
  identik acuan Java yang dikompilasi lokal (javac+d8 di
  /tmp/acuan-pla34, hanya guru): nativeTombolVolume
  mengonsumsi KEYCODE_VOLUME_UP/DOWN hanya saat DSP
  menyala dan langsung mengubah target+gain keluaran DSP
  kita; panel sistem menunjukkan nilai keluaran DSP
  (ADJUST_SAME + FLAG_SHOW_UI pada aliran aksesibilitas),
  bukan volume asli yang diredam. Di luar DSP menyala
  tombol diteruskan ke super seperti biasa.
- Di latar, penjaga berkala menafsirkan kenaikan aliran
  musik dari 0 sebagai langkah naik target DSP (lompatan
  besar sebagai panel nilai mutlak), lalu musik diredam
  lagi dan panel menunjukkan nilai DSP; peredaman yang
  ditolak HP tidak diterapkan/ditampilkan berulang.
- Gema real time: akar belum keluar adalah garis tunda
  berhenti diisi saat gema mati (v33), sehingga
  menyalakan di tengah aliran membaca penyangga
  basi/kosong. Sekarang garis tunda selalu terisi,
  menyalakan langsung memantulkan suara terakhir dan
  mematikan memudarkan ekor, tanpa menyalakan ulang DSP.
  Bawaan menu/preset Akustik 320 ms campuran 60% agar
  jelas terdengar. Mesin gema tetap buatan kita dari nol,
  penuh hanya DSP Murni.
- Uji: 36 unittest Python OK; bangun.sh uji ASAN/UBSAN
  lulus termasuk tombol volume depan naik 3x dikonsumsi
  (akses 8 ke 10, musik tetap 0, panel nilai DSP), turun,
  penjaga latar musik 0 ke 1 menjadi langkah naik target
  sampai maks, gema nyala/mati di tengah aliran (ekor
  73,278 saat nyala tengah aliran vs 0,000000 saat mati
  tengah aliran), menu Gema 320 ms/60%, regresi preset
  700/notifikasi/kolom. APK versionCode 34/34.0, 636277
  byte, SHA-256
  34ca338c0e576f247faefce6937c27acf58fe6b370b1177d17fc67509c918037,
  apksigner v2 + aapt2 badging terverifikasi (package
  id.pla.equalizer, minSdk 29, target 34, native
  arm64-v8a + armeabi-v7a + x86_64). Belum teruji di HP
  fisik bos; jangan klaim volume/gema bekerja sebelum
  bos mengonfirmasi.

## Versi 35.0

Laporan bos sesudah v34 masih sama: DSP dinyalakan volume
tidak mau naik, yang naik volume yang dinolkan lalu 0 lagi,
DSP sendiri tidak ada tambahan; Gema dinyalakan/dimatikan
tidak terasa bedanya. Tambahan bos: di notifikasi preset
yang dipakai tidak muncul, hanya tulisan 16 Band.

- Jalan pasti tanpa tombol volume HP: menu **Volume DSP**
  sendiri (berkas `aplikasi/volume-dsp.nus`), kolom angka
  0-200 normal 100, keterangan sebelum kolom, ketik real
  time diam. Faktor gain keluaran DSP kuadrat persen:
  100% = 1x, 150% = 2,25x, 200% = 4x (+12 dB, jauh
  lebih keras), 0 = bisu. Nilai tersimpan dipakai saat
  DSP menyala berikutnya. Tombol volume HP tetap dicoba
  seperti v34, tapi bos tidak bergantung padanya.
- Notifikasi tambah aksi **Volume Naik** dan **Volume
  Turun** (langkah 20%) selain Matikan/Nyalakan; langsung
  mengubah gain DSP yang jalan, mengumumkan persennya,
  dan memperbarui teks notifikasi.
- Teks notifikasi wajib menyebut preset aktif dan
  kelompoknya, jumlah band, dan mode, mis. judul
  "PlaEqualizer menyala" + "Preset Dangdut Bulat 1,
  Preset Dangdut Koplo, 16 Band, DSP Murni, Volume DSP
  100%". Nusantara mengirim nama+kelompok preset ke
  native tiap `terapkan()`; notifikasi diperbarui setiap
  preset/band/mode/volume berubah, di Seketika, DSP
  Murni, maupun notifikasi mati.
- Gema dibuat bedanya tidak mungkin tidak terasa:
  campuran bawaan menu/preset Akustik 85% waktu 320 ms,
  wet mesin gema buatan kita diperkuat 1,6x dan
  umpan-balik 0,52 (karakter mixer digital, pembatas
  lunak menjaga tidak kasar). Menu Gema benar-benar
  mengubah rantai DSP yang jalan; bila DSP belum
  menyala, menu menulis keterangan "Gema berlaku saat
  DSP menyala".
- Uji: 37 unittest Python OK; bangun.sh uji ASAN/UBSAN
  lulus penuh termasuk kolom Volume DSP 50% ke 200%
  puncak PCM naik nyata, RMS Volume DSP 100% 0,0707 vs
  200% 0,2827, aksi notifikasi Volume Naik/Turun
  180%/200%, teks notifikasi preset+kelompok+band+mode,
  ekor gema bawaan 85% energi 278,3 vs 0 saat mati,
  regresi preset 700/kolom/notifikasi. APK versionCode
  35/35.0, 643677 byte, SHA-256
  1c9209d096003f466d1bb0dff0f13b7b78aeefa81d17bd2ff2b0f90cce91054b,
  apksigner v2 + aapt2 badging terverifikasi (package
  id.pla.equalizer, minSdk 29, target 34, native
  arm64-v8a + armeabi-v7a + x86_64). Belum teruji di HP
  fisik bos; jangan klaim volume/gema/notifikasi
  bekerja sebelum bos mengonfirmasi.

## Versi 36.0

Laporan bos sesudah v35: volume dalam aplikasi cara
kerjanya terbatas, dinaikkan hasilnya pecah; yang perlu
dinaikkan adalah volume HP. Efek Gema hanya berlaku di
DSP dan suara gemanya jelek seperti konser. Koreksi bos:
bukan volumenya dilepas -- kolom Volume DSP harus bekerja
mengangkat volume HP; kalau itu tidak bisa, DSP-nya
dilepas saja. Tambahan bos: volume jangan langsung 100,
harus berdasarkan berhenti di volume berapa, nanti
dinaikkan sendiri; bos tidak tahu berhenti di volume
berapa karena tombol tidak ada skala penuh yang jelas.

- Menu **Volume DSP** kolom 0-200 dipertahankan, tetapi
  kolom itu sekarang mengangkat **indeks volume HP**
  aliran keluaran DSP secara nyata, bukan gain digital
  berlebihan: persen adalah posisi dari skala penuh
  200% (indeks HP / indeks maksimum x 200), 200% =
  volume HP maksimum aliran itu, 0 = bisu. Aksi
  notifikasi Volume Naik/Turun juga mengangkat indeks
  volume HP yang sama.
- **Tidak langsung 100**: saat DSP dinyalakan kolom diisi
  posisi volume HP bos saat itu dari skala penuh 200%
  (mis. indeks 8 dari maks 10 = kolom 160%), keterangan
  sebelum kolom menyebut "Volume DSP 160% dari 200%
  maksimum", volume tidak melonjak, lalu bos ketik naik
  sendiri sampai 200 bila mau. Tombol volume HP dan
  panel juga menyinkronkan kolom ke posisi baru.
- Gain digital hanya kompensasi kecil selisih kurva dB
  pada posisi awal bos, dibatasi maks +6 dB dan tetap
  saat kolom berubah, sehingga menaikkan kolom murni
  mengangkat volume HP dan tidak pecah. Pembatas analog
  akhir buatan kita (amplop puncak + gain pengurang
  terhaluskan + lutut lunak, ambang -1 dBFS) kini berada
  sesudah gain di `runtime/dsp.c`; jepitan keras PCM16
  v35 dihapus, tinggal jepit pengaman 0,98.
- **Gema mixer digital yang rapi** (mesin buatan kita
  sendiri `runtime/gema.c`): pantulan pendek bawaan
  150 ms, campuran sedang 35%, umpan-balik kecil 0,30
  (1-2 ulangan halus), tap pantulan berbobot kecil, nada
  tinggi pantulan diredam kuat di lingkar dan keluaran
  basah. Bukan ekor konser panjang seperti v35
  (320 ms/85%/umpan 0,52/wet 1,6x). Menu Gema tetap bisa
  mengatur waktu 20-1000 ms dan campuran 0-100%.
  Jujur: gema penuh hanya berlaku di DSP Murni mesin
  kita; mode Seketika tidak memakai reverb ruangan
  Android/orang lain diam-diam.
- Uji: 37 unittest Python OK; `runtime/bangun.sh uji`
  ASAN/UBSAN lulus penuh termasuk harness indeks volume
  HP mengikuti kolom (posisi awal bos 160% -> indeks 8
  tidak melonjak, 50% -> 3, 100% -> 5, 200% -> 10
  maksimum), aksi notifikasi Volume Turun 180% ->
  indeks 9 dan Naik 200% -> indeks 10, THD kompensasi
  +3 dB 0,0000% dan +6 dB 0,2981% pada sinyal keras
  (target <1%, tidak pecah), pantulan gema bawaan
  150-200 ms terukur 6,64 vs 0 saat mati, regresi
  preset 700/notifikasi/kolom/menu/kembali HP.
- APK versionCode 36/36.0, 649883 byte, SHA-256
  c81d742c1fa6cc045239bfbf4d3041fd8d2b2e11340551f284d79012c6eb4a58,
  apksigner v2 + aapt2 badging terverifikasi (package
  id.pla.equalizer, minSdk 29, target 34, native
  arm64-v8a + armeabi-v7a + x86_64). Belum teruji di HP
  fisik bos; jangan klaim volume HP/gema bekerja sebelum
  bos mengonfirmasi. Bila di HP bos kolom ini tetap tidak
  mengangkat volume HP, versi berikutnya DSP dilepas
  sesuai kata bos.

## Versi 37.0

Keputusan bos sesudah v36: DSP dinyalakan volumenya
ternyata 13, dinaikkan tidak mau, tidak ada perubahan;
kalau memang tidak bisa mending dilepas saja. Volume HP
tidak bisa diangkat lewat jalur tangkap di HP bos, jadi
DSP Murni dilepas dari aplikasi.

- Menu **Mode**, dialog izin bagikan layar, menu
  **Volume DSP**, dan menu **Gema** (hanya berlaku di
  DSP) dihapus. Aplikasi langsung menyala mode Seketika
  global, Nyalakan/Matikan, tanpa memilih aplikasi.
  Urutan menu utama: Nyalakan/Matikan, Preset, Jumlah
  Band, Crossover, Kompresor Analog, Mixer, Potong
  Frekuensi, Bass Panjang, Spektrum, Kolom Band.
- Semua fitur lain tetap: preset 700 berkelompok
  (Umum/Dangdut Koplo/DJ/Pop/Slow Rock/Hip Hop/Akustik
  1-100, tiap preset berkasnya sendiri), band
  12/16/24/32/48/64, Crossover 4-Way, Kompresor Analog,
  Mixer Channel Kiri/Kanan + Tambah Equalizer per
  channel, Bass Panjang, Potong Frekuensi, Spektrum,
  notifikasi menyebut preset + kelompok + band +
  Seketika dengan aksi Matikan/Nyalakan, panel efek
  pemutar musik, keterangan TextView sebelum kolom.
- Berkas/izin khusus DSP dibersihkan dari APK: kelas
  DEX LayananTangkap/PendengarProyeksi/PenyediaVolume
  dihapus, layanan mediaProjection dan izin
  FOREGROUND_SERVICE_MEDIA_PROJECTION dihapus dari
  manifest, `runtime/dsp.c` + `runtime/gema.c` tidak
  lagi dihubungkan ke APK (jalur tangkap yang tidak
  dirujuk dibuang linker `--gc-sections`; string
  "DSP Murni"/"Volume DSP"/"MediaProjection"/"Gema"
  tidak ada di .so maupun classes.dex). Kode sumber
  DSP tetap di proyek (`runtime/dsp.c`, `runtime/gema.c`,
  `aplikasi/gema.nus`, `aplikasi/volume-dsp.nus`), tidak
  di APK. Izin RECORD_AUDIO tetap hanya untuk
  Spektrum (Visualizer sesi global).
- Uji: 37 unittest Python OK; `runtime/bangun.sh uji`
  ASAN/UBSAN lulus penuh termasuk harness urutan menu
  utama 10 tombol tanpa DSP/Gema/Volume DSP, preset
  Akustik tanpa menu Gema, regresi preset 700/
  crossover/mixer channel/notifikasi/panel efek/kolom/
  kembali HP.
- APK versionCode 37/37.0, 457107 byte, SHA-256
  7c4e95e0bdade501f943284cda0a161805dbb3fd0cf748980afb82228fd14ffd,
  apksigner v2 + aapt2 badging terverifikasi (package
  id.pla.equalizer, minSdk 29, target 34, native
  arm64-v8a + armeabi-v7a + x86_64). Belum teruji di HP
  fisik bos.

## Versi 38.0

Tambahan bos sesudah DSP dilepas di v37; DSP tetap tidak
dikembalikan.

- **Gema tanpa DSP:** menu Gema langsung menyala lewat
  efek audio global Android sesi 0. Jujur: mesin gemanya
  Android (`EnvironmentalReverb`), setelan/karakternya
  rancangan PlaEqualizer — ruang kecil, pantulan pendek
  (bawaan waktu 150 ms, campuran 35%), nada tinggi
  pantulan diredam, karakter mixer digital rapi, bukan
  gua/konser. Nyala/mati + Waktu Gema (20-1000 ms) +
  Campuran Gema (0-100%) kolom angka, keterangan
  TextView sebelum kolom, diam saat mengetik, real time.
  Preset Akustik menyalakan gema, kelompok lain
  mematikannya.
- **Mixer Low/Mid/High per channel:** Channel 1/Kiri dan
  Channel 2/Kanan masing-masing Low, Mid, High kolom
  angka 0-100, normal 50 (bawah 50 mengurangi, atas 50
  menambah, maks sekitar 12 dB di daerahnya), keterangan
  sebelum kolom, real time, hanya channel itu.
- **Equalizer sampai 20 dB:** kolom band -20 sampai
  +20 dB (21 ditolak, kotak kembali nilai lama).
- **Jumlah band ditambah:** pilihan daftar tegak
  4/6/8/10/12/16/24/32/48/64 Band; 700 preset bekerja
  di semua pilihan (kurva preset dipetakan interpolasi
  log untuk jumlah band tanpa kurva sendiri).
- **Mixer Tambah Equalizer:** menekan Tambah Equalizer
  (atau Jumlah Band Equalizer) membuka daftar jumlah
  band dulu; sesudah dipilih, EQ channel muncul sesuai
  pilihan itu dan bisa dikontrol di channel tersebut.
- **Mesin Cerdas** (`aplikasi/mesin-cerdas.nus`, berkas
  sendiri): menu Mesin Cerdas Nyala/Mati. Saat nyala,
  ciri spektrum lagu yang sedang diputar dibaca dari
  Visualizer global Android sesi 0 (izin suara; pengukuran
  RMS porsi sub/kick/bass/kendang 300 Hz-1 kHz/vokal
  1-4 kHz/treble, energi, tempo dari jarak pukulan
  rendah, kekuatan pukulan; dibatasi 4x/detik agar hemat
  baterai). Mesin analisis/klasifikasi rancangan kita
  mengenali karakter DJ, Pop, Dangdut Koplo, Slow Rock,
  Hip Hop, dan Akustik, menahan keputusan sampai ciri
  sama terbaca 3x berturut-turut, lalu otomatis memilih
  preset kelompok itu dan menggeser kolom band perlahan
  (maks 1 dB per langkah) tanpa lonjakan. Keterangan di
  menu dan notifikasi menyebut genre terdeteksi +
  persen kepercayaan. Memilih preset manual mematikan
  Mesin Cerdas agar pilihan bos tidak ditimpa. Batas
  jujur: pengenalan ciri spektrum/tempo, bukan
  pendengaran manusia; lagu campuran bisa terbaca genre
  terdekatnya.
- Uji: 40 unittest Python OK (termasuk klasifikasi contoh
  ciri keenam genre, Mesin Cerdas DJ lalu Pop otomatis
  dengan histeresis + geser maks 1 dB/langkah, Gema,
  Low/Mid/High per channel, band -20..+20, pilihan
  4-64 band, Tambah Equalizer pilih jumlah band dulu);
  `runtime/bangun.sh uji` ASAN/UBSAN lulus penuh
  (DSP host, parameter Seketika, harness JNI tiruan
  termasuk UJI PRESET AKUSTIK + GEMA GLOBAL, UJI MIXER
  CHANNEL + TAMBAH EQUALIZER, UJI MESIN CERDAS DJ POP
  OTOMATIS dengan Visualizer tiruan + notifikasi genre,
  regresi v37 menu tanpa DSP/Volume DSP, preset 700,
  crossover, notifikasi, panel efek, kolom, kembali HP).
- APK versionCode 38/38.0, 480724 byte, SHA-256
  12a84d0dbe809e9370444745b84bd1d4039434b4fec250f6049d464278dcfeb6,
  apksigner v2 + aapt2 badging terverifikasi (package
  id.pla.equalizer, minSdk 29, target 34, native
  arm64-v8a + armeabi-v7a + x86_64). String
  "Volume DSP" tidak ada di APK; "DSP Murni" hanya di
  komentar sumber assets/equalizer.nus, tidak di
  .so/classes.dex/manifest. Belum teruji di HP fisik
  bos; gema global, Low/Mid/High, band baru, dan
  ketepatan Mesin Cerdas di lagu sungguhan menunggu
  penilaian bos.

## Versi 39.0

Perbaikan crash Mesin Cerdas dan gema belum keluar yang
dilaporkan bos pada v38.

- **Akar crash Mesin Cerdas:** Visualizer bukan turunan
  AudioEffect (javap android.jar 34: Visualizer extends
  Object, punya setEnabled/release sendiri), tetapi v38
  membuatnya lewat jalur efek opsional yang memanggil
  AudioEffect.setEnabled/release pada objek Visualizer.
  MethodID kelas lain pada objek itu tidak sah. Sekarang
  Visualizer dibuat/dilepas lewat kelasnya sendiri dengan
  urutan resmi buat -> setEnabled(false) ->
  setCaptureSize(512) -> setEnabled(true), tiap
  hasil/eksepsi diperiksa. Spektrum memakai jalur yang
  sama.
- **Gagal aman tertulis:** izin RECORD_AUDIO diminta
  sekali per penyalaan dengan keterangan "Mesin Cerdas
  menyala, butuh izin suara"; Visualizer/getFft yang
  melempar eksepsi, array pendek, atau data kosong
  menghentikan Mesin Cerdas dengan keterangan "Mesin
  Cerdas gagal, Visualizer ditolak HP", timer tidak
  dijadwalkan ulang, aplikasi tetap hidup. Menyalakan
  lagi sesudah gagal memulai percobaan bersih.
- **Gema keluar:** prioritas EnvironmentalReverb sesi
  global dinaikkan 1000 agar kontrol tidak kalah,
  diterapkan sesudah DynamicsProcessing dalam rantai,
  level bawaan diperkuat dari ruang -29,4 dB menjadi
  -14,2 dB (reverb -10,9 dB, pantulan -12,9 dB, decay
  600 ms pada campuran 35%/waktu 150 ms) agar jelas
  terdengar tetap rapi. Sesudah dipasang dibuktikan
  hasControl + getEnabled + parameter terbaca kembali;
  menu Gema menulis "Gema aktif, mesin Android" atau
  "Gema ditolak HP ini". Preset Akustik tetap menyalakan
  gema. Jujur: EnvironmentalReverb adalah efek
  auxiliary Android; pemutar yang tidak mengarahkan
  kiriman auxiliary ke efek ini bisa tetap tidak
  terdengar gemanya, status menu menunjukkan mesinnya
  terpasang atau ditolak HP.
- Uji: 40 unittest Python OK; `runtime/bangun.sh uji`
  ASAN/UBSAN lulus penuh termasuk UJI MESIN CERDAS
  GAGAL AMAN (izin ditolak diminta sekali, getFft
  melempar eksepsi, data kosong, timer, tidak ada
  metode AudioEffect pada Visualizer), UJI MESIN CERDAS
  DJ POP OTOMATIS, UJI PRESET AKUSTIK + GEMA GLOBAL
  (prioritas 1000 sesi 0, parameter baru, status aktif),
  indeks JNI GetArrayLength/CallShortMethod terverifikasi
  jni.h resmi, regresi preset 700/mixer/kolom/notifikasi.
- APK versionCode 39/39.0, 492448 byte, SHA-256
  7137afc3de5e6508c7189820d37c4c331ea79410ba5d12fac90e45f7b7eb1918,
  apksigner v2 + aapt2 badging terverifikasi (package
  id.pla.equalizer, minSdk 29, target 34, native
  arm64-v8a + armeabi-v7a + x86_64). Belum teruji di HP
  fisik bos; crash Mesin Cerdas dan keluarnya gema di
  Samsung bos menunggu penilaian bos.

## Versi 40.0

Laporan bos v39: Mesin Cerdas salah deteksi (DJ terbaca
Dangdut/Hip Hop/Slow Rock), Gema tidak terdengar, Low/Mid/High
channel tidak berubah (hanya volume).

- **Mesin Cerdas:** analisis tiap 200 ms (timer khusus) agar
  kick DJ 128 BPM tidak terlewat selang satu; ciri baru
  keteraturan pukulan; tempo separuh dengan rendah+pukulan
  kuat digandakan untuk penilaian DJ; gerbang genre (Koplo
  wajib kendang 300Hz-1kHz menonjol, Slow Rock gugur oleh
  kick dansa kuat/tempo cepat/tidak diketahui, Hip Hop gugur
  oleh tempo dansa+treble). Keputusan ditahan 8 analisis sama
  dan kepercayaan minimum 65%; ragu tidak mengganti preset.
- **Gema:** riset dokumentasi resmi Android: EnvironmentalReverb
  dan PresetReverb sama-sama efek auxiliary, pemutar harus
  mengarahkan kiriman auxiliary-nya; sesi global 0 saja tidak
  terdengar di pemutar bos. Sekarang PresetReverb (ruang
  kecil/sedang/besar dari waktu bos) dipasang di sesi global
  DAN sesi audio pemutar yang diumumkan lewat
  ACTION_OPEN/CLOSE_AUDIO_EFFECT_CONTROL_SESSION (receiver
  diekspor) atau panel efek. Status jujur: "Gema aktif di
  pemutar" vs "Gema terpasang, menunggu pemutar
  mengarahkan" vs "Gema ditolak HP ini". Pemutar yang tidak
  mengumumkan sesi/mengarahkan auxiliary tetap bisa tidak
  terdengar gemanya, di luar kendali aplikasi mana pun tanpa
  DSP/root.
- **Low/Mid/High per channel:** bobot rak tegas maks +/-15 dB
  (Low penuh <250 Hz, Mid penuh 500Hz-2kHz, High penuh
  >4 kHz; sebelumnya terlalu landai), efek mono merata-rata
  kedua channel, tanpa metode per kanal dirata-rata ke semua
  kanal agar tetap terdengar berubah.
- Uji: 40 unittest Python OK (termasuk DJ realistis tempo
  terbaca separuh 64 tetap DJ kepercayaan >=65);
  `runtime/bangun.sh uji` ASAN/UBSAN lulus penuh (Mesin Cerdas
  DJ lalu Pop otomatis, preset Akustik + gema, mixer channel,
  regresi preset/kolom/notifikasi).
- APK versionCode 40/40.0, 492740 byte, SHA-256
  b57cf3397b9c2a5eeb77e5a71f4453929eff2aeaa88b5491cba3225c71a9e0c9,
  apksigner v2 + aapt2 terverifikasi (manifest receiver sesi
  pemutar terbukti). Belum teruji di HP fisik bos.

## Versi 41.0

Laporan bos v40: mengatur Low/Mid/High channel kiri, kedua
channel ikut berubah.

- **Akar masalah:** nama metode per kanal yang dipanggil salah.
  Metode resmi DynamicsProcessing adalah
  `setPreEqBandByChannelIndex(channelIndex, band, eqBand)`
  (diperiksa `javap android.jar` 34 dan dokumentasi resmi
  Android DynamicsProcessing: tiap channel parameternya
  independen). Kode lama mencari `setPreEqBand`, yang tidak
  ada di DynamicsProcessing, sehingga metode null dan aplikasi
  jatuh ke `setPreEqBandAllChannelsTo` dengan Low/Mid/High
  kedua channel dirata-rata — kedua channel berubah.
- **Perbaikan:** memakai `setPreEqBandByChannelIndex` resmi;
  jumlah kanal sebenarnya dibaca dari `getChannelCount()` mesin
  efek sesudah dibuat (konstruktor menimpa channelCount config
  dengan jumlah kanal mesin), bukan angka config yang diminta.
  Low/Mid/High dan EQ channel ditambahkan hanya ke channelnya.
  Fallback rata-rata dihapus: bila per kanal ditolak HP atau
  efek mono, hanya EQ utama diterapkan ke semua kanal, status
  "per channel ditolak HP ini" dicatat, dan Low/Mid/High tidak
  mengubah channel lain.
- **Bukti uji:** harness JNIEnv tiruan kini menolak nama metode
  salah `setPreEqBand` seperti Android sungguhan dan mencatat
  panggilan per kanal; Low kiri 100 gain kiri naik kanan tetap,
  Low kanan 100 gain kanan naik kiri tetap
  (UJI LOW MID HIGH PER CHANNEL TERPISAH LULUS). 40 unittest
  Python OK; `runtime/bangun.sh uji` ASAN/UBSAN lulus penuh
  termasuk regresi Mesin Cerdas/gema/preset/mixer.
- APK versionCode 41/41.0, 492573 byte, SHA-256
  0771284ded5df53ae2e4c24fef6669e2c262092f2682d2e00c3201e77968fafd,
  apksigner v2 + aapt2 terverifikasi. Belum teruji di HP
  fisik bos.

## Versi 42.0

Koreksi bos: preset Dangdut dan Koplo dijadikan satu, padahal
Dangdut sendiri Koplo sendiri.

- Kelompok preset dipisah: **Dangdut 1-100**
  (`aplikasi/preset-dangdut/`, indeks `preset-dangdut.nus`) dan
  **Koplo 1-100** (`aplikasi/preset-koplo/`, indeks
  `preset-koplo.nus`), masing-masing berkas sendiri satu per
  satu. Kelompok lama Dangdut Koplo dihapus. Total **800
  preset, delapan kelompok**: Umum/Dangdut/Koplo/DJ/Pop/Slow
  Rock/Hip Hop/Akustik 1-100.
- Karakter Dangdut: bulat lembut, vokal 1-4 kHz maju
  (>=3 dB dan >= daerah kendang), kendang 300 Hz-1 kHz halus
  (<=3 dB). Karakter Koplo: bass sampai 1 kHz, tak/kendang
  300 Hz-1 kHz tertinggi (>=4 dB, di atas bass pendukung dan
  sama dengan puncak kurva), tak 2-4 kHz terkendali
  (<=3 dB). Rata-rata kendang Koplo >1,5 dB di atas Dangdut
  di harness, jadi berbeda nyata.
- Mesin Cerdas mengenali Dangdut dan Koplo terpisah: Dangdut
  vokal maju + kendang halus + tempo santai, Koplo kendang
  menonjol + pukulan tegas + tempo cepat; tempo tidak
  diketahui tidak memenangkan keduanya. Preset wakil Dangdut
  indeks 100, Koplo 200; indeks kelompok sesudahnya bergeser
  (DJ 300, Pop 400, Slow Rock 500, Hip Hop 600, Akustik 700).
- Bukti uji: 40 unittest Python OK (800 nama unik, delapan
  kelompok tepat 100 berkas, karakter Dangdut/Koplo, klasifikasi
  tujuh genre); `runtime/bangun.sh uji` ASAN/UBSAN lulus penuh
  termasuk UJI DAFTAR 800 PRESET BERKELOMPOK, UJI LOW MID HIGH
  PER CHANNEL TERPISAH, gema Akustik, dan Mesin Cerdas.
- APK versionCode 42/42.0, 496662 byte, SHA-256
  6828037e1e741611569a0b46974623434243a48e9d7b2d0dd5d9c43922c8f0ee,
  apksigner v2 + aapt2 terverifikasi. Belum teruji di HP
  fisik bos.

## Versi 43.0

- **Crossover Channel A dan Channel B** menu sendiri-sendiri
  (berkas `crossover-a.nus` / `crossover-b.nus` terpisah).
  Tiap channel 4-Way lengkap: 1W Subwoofer 20-75 Hz,
  2W Bass 80-250 Hz, 3W Menengah 300-4500 Hz,
  4W Tinggi 5000-20000 Hz; tiap jalur kolom Frekuensi
  persen+Hz dan Volume 0-200 dengan keterangan sebelum
  kolom, potongan 6/12/24 dB sendiri per channel.
  Channel A hanya mengubah kiri, Channel B hanya kanan,
  lewat metode per kanal resmi Android
  (`setPreEqBandByChannelIndex` /
  `setMbcBandByChannelIndex`), tanpa fallback rata-rata.
- **Simpan Preset** di sebelah Nyalakan/Matikan: menyimpan
  semua setelan jadi satu (equalizer + jumlah band,
  crossover A/B, mixer, kompresor, bass, potong, gema).
  Menu **Preset Saya** daftar tegak terpisah dari preset
  jadi; bisa dipilih untuk memuat lagi, dihapus, nama
  otomatis berurutan atau diberi nama lewat kolom teks.
  Tersimpan permanen (SharedPreferences Android) sesudah
  aplikasi ditutup.
- **Preset Koplo diperkuat bedanya**: jarak kurva antar
  preset berurutan terukur min 1,12 dB RMS di 16 band,
  tak/kendang 300 Hz-1 kHz tetap tertinggi.
- **Preset Sound Horeg 1-100** kelompok sendiri, hanya
  subwoofer: sub dalam bergetar panjang dominan, daerah
  lain secukupnya.
- **Preset Nrotok Mudee Mulup 1-100** kelompok sendiri:
  subwoofer horeg dan tak kendang sama-sama menonjol.
- Total **1000 preset, sepuluh kelompok**, tiap preset
  berkas sendiri. Mesin Cerdas juga mengenali Sound
  Horeg (sub sangat dominan) dan Nrotok (sub + tak).
- Gema mesinnya Android (PresetReverb/EnvironmentalReverb)
  dengan setelan rancangan PlaEqualizer; DSP Murni tetap
  dilepas; anti-bobol tidak diterapkan.
- Terverifikasi host: 41 unittest lulus, harness
  ASAN/UBSAN lulus (termasuk Channel A/B terpisah,
  1000 preset, karakter Horeg/Nrotok), apksigner v1+v2
  dan aapt2 (versionCode 43 / 43.0). Belum teruji di HP
  fisik bos.

## Versi 44.0

Laporan bos v43: layar hitam penuh seperti awal, geser kanan
kiri TalkBack mentok tidak ada apa-apa.

- **Regresi startup v43:** `utama()` memuat Preset Saya dari
  SharedPreferences dan berjalan sambil memegang kunci
  jendela frame pertama, dengan penyangga baca 64 KB di
  stack. Di HP bos frame pertama tidak terposting dan
  kontrol asli tidak pernah disinkronkan: layar hitam,
  TalkBack mentok.
- **Perbaikan:** Preset Saya dimuat malas saat menu Preset
  Saya/Simpan dibuka, bukan di `utama()`; `utama()`
  dijalankan sebelum jendela dikunci; penyangga baca
  simpanan di heap; gambar tanpa elemen aksesibilitas
  tampil sebagai layar status terang, bukan kosong;
  sinkronisasi kontrol yang gagal di-post tidak mengunci
  selamanya; utas frame awal mencoba sampai 60 detik.
- **Bukti uji:** harness startup membuktikan frame pertama
  terposting dan menu utama tersinkron tanpa membaca
  SharedPreferences (UJI STARTUP TANPA BACA SIMPANAN
  LULUS); 41 unittest Python OK; `runtime/bangun.sh uji`
  ASAN/UBSAN lulus penuh termasuk regresi v43 (Crossover
  Channel A/B, 1000 preset, Preset Saya, mixer, gema,
  Mesin Cerdas).
- APK versionCode 44/44.0, 532678 byte, SHA-256
  2503fb911b700e044e3eb920078b3eda9c9e5dcc06596c79c7d4444de4015898,
  apksigner v2 + aapt2 terverifikasi. Belum teruji di HP
  fisik bos.

## Versi 45.0

Laporan bos v44: notifikasi tidak muncul, Preset Saya
tidak bisa dihapus semuanya, tidak ada tombol kembali ke
setelan awal nol, dan preset dasar yang dipilih tidak ikut
tersimpan.

- **Notifikasi muncul lagi:** izin POST_NOTIFICATIONS kini
  diminta saat equalizer dinyalakan (sejak Android 13
  notifikasi layanan latar tersembunyi tanpa izin itu, dan
  dulu izin hanya diminta di alur DSP yang sudah dilepas).
  Kanal notifikasi baru `pla_equalizer` IMPORTANCE_DEFAULT
  (kanal lama IMPORTANCE_LOW tidak bisa dinaikkan dari
  kode), kategori service, visibilitas publik. Notifikasi
  menyala menyebut preset + kelompok + jumlah band dengan
  aksi Matikan; dimatikan dari aplikasi maupun notifikasi
  memasang notifikasi mati dengan aksi Nyalakan. Izin yang
  baru diberikan memasang ulang notifikasi yang tersembunyi.
- **Preset Saya bisa dihapus semuanya** sampai kosong,
  tidak wajib disisakan satu; daftar kosong menampilkan
  "Belum ada Preset Saya". Satu ketukan hanya satu aksi
  (dulu lingkaran hapus bisa keluar batas/menghapus nama
  sama dua kali), nama otomatis tidak bentrok.
- **Tombol Kembali ke Nol** di menu utama
  (`aplikasi/setelan-awal.nus`, berkas sendiri): semua
  setelan kembali awal tanpa kecuali — band 0 dB 16 band,
  crossover A/B frekuensi dan volume 0 potongan 12 dB,
  mixer volume 100 Low/Mid/High 50, EQ channel mati,
  kompresor bawaan, bass 0, potong 20 Hz/mati, gema mati,
  Mesin Cerdas mati, preset Datar.
- **Simpan Preset menyimpan preset dasar** yang sedang
  dipilih (mis. Koplo 12) di ekor data beserta semua
  ubahan bos; memuatnya mengembalikan persis, termasuk
  nama preset/kelompok di notifikasi. Mengubah kolom band
  sendiri tidak lagi membuang preset dasar. Simpanan lama
  tanpa ekor tetap terbaca.
- **Bukti uji:** 43 unittest Python OK (dasar Koplo
  tersimpan + hapus semua sampai kosong, Kembali ke Nol
  semua tanpa kecuali); `runtime/bangun.sh uji`
  ASAN/UBSAN lulus penuh termasuk izin notifikasi diminta
  saat menyalakan, notifikasi mati dari aplikasi, menu
  utama 15 tombol, startup tanpa baca simpanan.
- APK versionCode 45/45.0, 537632 byte, SHA-256
  395a23ac7e84bd9a28832af6c89acd4666d104e245bc412b543a46daf21b817a,
  apksigner v2 + aapt2 terverifikasi. Belum teruji di HP
  fisik bos.

## Versi 46.0 — Bahasa Nusantara v2

Perintah bos: semua kekurangan bahasa Nusantara ditulis, kecuali
pustaka internet. PlaEqualizer-nya sendiri tidak berubah perilaku;
mesin bahasanya yang naik kelas, di kompiler Python dan VM C
Android sekaligus:

- **Kelas dan objek**: `kelas Nama { isi bidang = bawaan,
  fungsi buat(...) { ini.bidang = ... }, fungsi metode() {...} }`,
  objek dibuat `baru Nama(...)` atau `Nama(...)`, akses titik,
  pewarisan sederhana `kelas Anak turunan dari Induk` (metode anak
  menimpa induk, bidang bawaan daftar/kamus disalin per objek),
  metode terikat tetap membawa objeknya.
- **Fungsi bersarang (closure)**: fungsi di dalam fungsi menangkap
  variabel luar dan berbagi nilainya, hidup sesudah fungsi luar
  kembali; fungsi tanpa nama sebagai nilai juga bisa.
- **Kamus**: `{"bass": 80, vokal: 65}`, baca/tulis lewat
  `k["bass"]` atau `k.bass`, `hapus(k, kunci)`, `kunci(k)`,
  `ada(k, kunci)`, `panjang(k)`, perulangan `untuk nama dalam k`.
- **Pesan kesalahan** menunjuk berkas dan baris aslinya beserta
  sebabnya, termasuk kesalahan di dalam modul `masukkan`.
- **Alat bantu**: `nusantara.py periksa berkas.nus` (variabel tidak
  dikenal, `ini` di luar metode, `kembali` di luar fungsi, nama
  ganda, argumen salah — tanpa menjalankan) dan
  `nusantara.py format berkas.nus [--tulis]` (indentasi 4 spasi;
  komentar tidak dipertahankan).
- Bytecode tetap `NUS1` dengan opcode baru 29-34 (BUILD_DICT,
  GET_ATTR, SET_ATTR, MAKE_CLOSURE, CALL_VALUE, BUILD_CLASS);
  program lama, termasuk PlaEqualizer, tetap terkompilasi dan jalan.
- Contoh tiap fitur di `contoh/` (kelas, closure, kamus, alat bantu).
- **Bukti uji:** 54 unittest Python OK (11 uji v2 baru + regresi
  penuh PlaEqualizer); `runtime/bangun.sh uji` ASAN/UBSAN lulus
  penuh termasuk contoh kelas/closure/kamus dijalankan di VM C;
  pemeriksa bersih pada `aplikasi/equalizer.nus`.
- APK versionCode 46/46.0, 573404 byte, SHA-256
  966ce302554e898fad3fdfb6b7b4644bc7f083f9e0af002c24a64421b85cbc9d,
  apksigner v2 + aapt2 terverifikasi. Belum teruji di HP fisik bos.

## Versi 47.0 — Bahasa Nusantara v3 + PlaMedia

Perintah bos: Nusantara harus benar-benar lengkap mampu
melakukan apa pun seperti Java (editor video, audio, foto,
internet, profesional), aplikasi contoh baru terpisah dari
PlaEqualizer, dan agen lain langsung bisa memakai bahasanya
dari ZIP. PlaEqualizer perilakunya tidak diubah selain mesin
bahasanya naik dan izin manifest bertambah untuk jalur v3.

- **Kesalahan**: `coba { } tangkap galat { }`, `lempar nilai`,
  lintas fungsi/closure; pembagian/modulo nol tertangkap.
  Opcode 35-37. Contoh `contoh/kesalahan.nus`.
- **Pustaka murni** Python+C sama hasil: teks, angka, tanggal
  UTC, berkas/folder, SHA-256 (C dari nol), base64, JSON.
  Contoh `contoh/pustaka.nus`, `berkas.nus`, `keamanan-json.nus`.
- **Internet** (nomor 4 kini ditambahkan atas perintah bos):
  `internet_ambil/kirim/unduh/unggah`, Android
  HttpURLConnection, CLI Python urllib. Contoh
  `contoh/internet.nus`, uji loopback lokal.
- **Basis data**: `basis_data_jalankan/tanya`, Android SQLite,
  CLI sqlite3. Contoh `contoh/basis-data.nus`.
- **Jalur HP** (`runtime/jalur_hp.h`): folder aplikasi, izin,
  kamera sistem, sensor (ada/nama; nilai hidup belum), lokasi
  terakhir, Bluetooth status, notifikasi kemajuan kerja latar.
- **Mesin media** (mesin Android resmi, alur/rancangan kita):
  foto info/olah efek, audio info/potong/volume, video
  info/potong/gabung/ekspor bingkai. `video_tulisan` dan
  `video_efek` mengembalikan status belum_tersedia jujur —
  butuh decode+OpenGL+encode, tahap berikutnya. Ini fondasi
  editor, bukan sekelas CapCut.
- **PlaMedia** aplikasi baru terpisah (`aplikasi/pla-media.nus`,
  package `id.pla.media`, label PlaMedia, aset pla-media.nbc):
  tombol Button asli TalkBack Olah Foto, Potong Audio, Potong
  Video, Buka Kamera, Ambil Data Internet, Lokasi Bluetooth
  Sensor. Pengemas dan generator DEX menerima
  `--package/--label`; runtime mendaftarkan native untuk
  package equalizer maupun media dan memuat aset yang ada.
- **Untuk agen lain**: `PANDUAN-AGEN.md` mulai cepat,
  `SPESIFIKASI.md` v3 lengkap, `AUDIT-KEMAMPUAN.md` audit vs
  Java/Android beserta batas platform jujur, contoh tiap
  kemampuan di `contoh/`.
- **Bukti uji host**: 77 unittest OK; contoh v3 paritas
  Python/C ASAN/UBSAN; runtime 3 ABI terbangun; harness
  `bangun.sh uji` — satu-satunya kegagalan adalah uji kinerja
  DSP lama "lebih cepat dari real-time" saat mesin host sedang
  terbebani agen lain, dan uji DSP yang sama lulus penuh
  dijalankan sendiri (SEMUA LULUS). apksigner v2 + aapt2:
  PlaEqualizer 47/47.0 id.pla.equalizer 880976 byte SHA-256
  28eeab5a047d048f1545e6ed4d374ba71098b2d51cc149c7b287ff216479132b;
  PlaMedia 1/1.0 id.pla.media 782665 byte SHA-256
  6b5e632085b8e7b5c268bf2c2a5334427d7d5f8389b542d40fe255f86aed937d.
  Belum teruji di HP fisik bos.

Membangun PlaMedia:

```bash
python3 kompiler/nusantara.py compile aplikasi/pla-media.nus dist/pla-media.nbc
python3 alat/buat_dex.py --out dist/classes-media.dex --package id.pla.media
./alat/bangun_apk.sh --jalur-tangkap --package id.pla.media \
  --label PlaMedia \
  --so-arm64 runtime/build/arm64-v8a/libnusantara.so \
  --so-armv7 runtime/build/armeabi-v7a/libnusantara.so \
  --so-x86-64 runtime/build/x86_64/libnusantara.so \
  --dex dist/classes-media.dex --ikon aplikasi/ikon.png \
  --nbc dist/pla-media.nbc --nus aplikasi/pla-media.nus \
  --version-code 1 --version-name 1.0 --out dist/PlaMedia.apk
```

## Versi 48.0 — Nusantara v3.1 + PlaMedia 2.0

Penyelesaian audit v3: tiga celah yang sebelumnya dinyatakan
belum kini ditutup, tanpa mengubah perilaku PlaEqualizer.

- **Sensor nilai hidup**: kelas DEX baru `PendengarSensor`
  (SensorEventListener) meneruskan SensorEvent ke native;
  `sensor_baca(jenis)` cahaya/akselerometer/kompas/giroskop/
  jarak/tekanan mengembalikan nilai terakhir nilai0/1/2.
  Panggilan pertama bisa nilai_hidup=0 menunggu peristiwa
  pertama (peristiwa lewat looper utama), panggil lagi.
- **Kamera hasil ke MediaStore**: `kamera_foto(jalur)`
  menyimpan hasil kamera sistem ke Pictures/Pla lewat
  EXTRA_OUTPUT Uri konten (tanpa FileProvider) dan
  mengembalikan status + uri tempat foto muncul.
- **Bluetooth data**: `bluetooth_daftar()` perangkat
  terpasang nama|alamat; `bluetooth_kirim(alamat, teks)`
  mengirim teks profil serial SPP sinkron. BLE dan terima
  berkelanjutan belum.
- PlaMedia naik 2/2.0 memakai ketiganya di tombol Buka
  Kamera dan Lokasi Bluetooth Sensor.
- **Bukti uji host**: unittest penuh dan
  `./runtime/bangun.sh uji` ASAN/UBSAN dijalankan ulang
  untuk versi ini; apksigner v2 + aapt2: PlaEqualizer
  48/48.0 id.pla.equalizer 913193 byte SHA-256
  ceb41c31304a33a1fb756e8bb98c45e08a4c75c2f09d3ec1b3419167b8fc1056;
  PlaMedia 2/2.0 id.pla.media 814890 byte SHA-256
  481b533532b82dfb25d9704791b360d2ffce98ca7b398d609c0853bf71c57746.
  Belum teruji di HP fisik bos; tulisan/efek video bergerak
  dan garis waktu pratinjau tetap tahap berikutnya, jujur
  di AUDIT-KEMAMPUAN.md.

## PlaMedia 3.0 — semua tombol aksi sungguhan

Bos melaporkan ketuk Kamera hanya keterangan. Akarnya: klik
TalkBack pada Button asli masuk lewat `klik_pada()`, PlaMedia
hanya menyediakan `sentuh()`, jadi semua tombol hanya
membacakan status. Perbaikan: PlaMedia menyediakan
`klik_pada()`, runtime jatuh ke `sentuh()` bila aplikasi
tidak menyediakan `klik_pada()`.

Sepuluh tombol aksi sungguhan: Buka Kamera (izin CAMERA
dulu, kamera dibuka dari hasil izin; EXTRA_OUTPUT MediaStore
Pictures/Pla + ClipData + FLAG_GRANT baca/tulis, is_pending
dibersihkan, status lewat `hasil_kamera`), Pilih dan Olah
Foto / Potong Audio / Potong Video (pemilih berkas sistem
`pilih_berkas`, berkas pilihan disalin lalu langsung diolah,
hasil lewat `hasil_pilih`), Ambil Data Internet, Sensor
Hidup, Lokasi dan Bluetooth (aksi dilanjutkan sesudah dialog
izin lewat `hasil_izin`), Berkas dan Basis Data (tulis-baca
berkas + SQLite), Tampilkan Notifikasi (kanal
IMPORTANCE_DEFAULT agar terlihat). `onActivityResult` DEX
meneruskan hasil kamera/pemilih ke native.

Bukti host: 79 unittest OK termasuk uji tiap tombol
PlaMedia; `./runtime/bangun.sh uji` ASAN/UBSAN exit 0
(SEMUA LULUS); apksigner v2 + aapt2: PlaMedia 3/3.0
id.pla.media 843817 byte SHA-256
525bba67f902fe02daa3077ca7a591cff1c1a8af5e82040fff93583ce963dc0a.
Belum teruji di HP fisik bos.

## PlaMedia 4.0 — kamera dan editor buatan kita sendiri

Umpan balik bos atas v3: kamera ternyata kamera bawaan
Samsung, dan Potong Audio (juga foto/video) sesudah memilih
berkas tidak ada interaksi, kembali halaman awal. Bos
menegaskan semuanya alat dibuat sendiri mulai kamera, edit
foto, video, audio; yang tidak bekerja sungguhan dilepas.

- **Kamera PlaMedia** di dalam aplikasi sendiri: layar
  pratinjau Camera2 kita (TextureView di akar aplikasi, di
  atas gambar Nusantara, di bawah Button/EditText asli),
  tombol Jepret dan Tutup Kamera, JPEG ukuran sensor
  terbesar disimpan runtime kita ke MediaStore Pictures/Pla
  dengan nama `pla-foto-<epoch>.jpg` diumumkan TalkBack.
  Host baru `kamera_buka(x,y,lebar,tinggi)`,
  `kamera_jepret()`, `kamera_tutup()`; callback DEX kita
  PendengarKamera/PendengarSesiKamera/PendengarGambarKamera/
  PendengarTangkapKamera/PendengarPratinjauKamera
  (RegisterNatives kedua paket + simbol mangling).
  Bukan intent kamera bawaan HP; `kamera_foto` lama
  dinyatakan jujur kamera sistem dan tidak dipakai PlaMedia.
  Sensor/driver dan mesin Camera2/ImageReader milik
  HP/Android; layar, pratinjau, alur jepret, dan
  penyimpanannya rancangan kita.
- **Editor Foto** sendiri: sesudah memilih foto, layar
  editor terbuka dengan info ukuran asli, kolom angka
  Lebar Foto/Tinggi Foto diketik bos, pilihan efek
  Normal/Hitam Putih/Sepia/Terang/Gelap, tombol Olah Foto
  Sekarang, pengumuman proses/hasil, hasil `hasil-foto.jpg`
  disebutkan namanya.
- **Editor Audio** sendiri: durasi diumumkan, kolom Mulai
  Audio/Selesai Audio dalam detik, tombol Potong Audio
  Sekarang (selesai <= mulai ditolak dengan pengumuman),
  hasil `hasil-audio.m4a` disebutkan namanya.
- **Editor Video** sendiri: durasi+ukuran diumumkan, kolom
  Mulai Video/Selesai Video dalam detik, tombol Potong
  Video Sekarang dan Ekspor Bingkai Video, hasil
  `hasil-video.mp4`/`bingkai.jpg` disebutkan namanya.
- Mesin codec/media (MediaExtractor/Muxer/Retriever,
  BitmapFactory/Canvas) milik Android; editor, kolom,
  pilihan, dan alurnya buatan kita. Tombol kembali HP dari
  layar kamera/editor kembali ke menu PlaMedia.
- Perbaikan register DEX (temuan PlaBangun) ikut terkirim:
  register masuk di register terakhir, pemindai register di
  uji/test_dex.py bersih untuk kedua paket termasuk lima
  kelas pendengar kamera baru.

Bukti host: 87 unittest OK (termasuk simulasi alur bos
kamera/editor foto/audio/video dengan host tiruan);
`./runtime/bangun.sh uji` ASAN/UBSAN exit 0 (runtime 3 ABI,
indeks JNI termasuk GetObjectArrayElement=173); apksigner
v2 + aapt2: PlaMedia 4/4.0 id.pla.media 936828 byte SHA-256
4a83eefae4986a61c70bb815b80e3c48cb0b9f5cbca472c5598ae67db8fecd50.
Belum teruji di HP fisik bos — terutama pratinjau Camera2,
jepret, dan editor di Samsung-nya.
