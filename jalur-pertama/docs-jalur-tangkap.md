# Jalur DSP Murni: Tangkap Suara, Proses Sendiri, Mainkan Lagi

Catatan rancangan tahap DSP murni PlaEqualizer. Status: fondasi
kelas DEX + manifest sudah dibangun dan terverifikasi di sini
(`alat/buat_dex.py`, opsi `--dex`/`--jalur-tangkap` di
`alat/kemas_apk.py`). Alur tangkapnya sendiri **belum** diimplementasikan
di runtime C dan **belum teruji di HP fisik** — dokumen ini rancangan
jujur, bukan klaim sudah jalan.

## Kenapa perlu kelas DEX buatan sendiri

Aplikasi sekarang memakai `android.app.NativeActivity`. Itu cukup untuk
gambar kolom dan DynamicsProcessing, tetapi tidak punya
`onActivityResult` dan tidak bisa menjadi foreground service
`mediaProjection` — dua hal yang wajib untuk menangkap suara pemutar
lain. Keduanya butuh kelas Activity/Service sungguhan di
`classes.dex`.

Pengguna melarang Java, jadi kelas-kelas itu ditulis langsung sebagai
bytecode DEX oleh generator buatan kita (`alat/buat_dex.py`), bukan
dikompilasi dari Java. Isinya hanya jembatan tipis:

- `id.pla.equalizer.MainActivity` (extends `android.app.Activity`)
  - `<clinit>`: `System.loadLibrary("nusantara")`
  - `onCreate(Bundle)` → native `nativeMulai()`
  - `onActivityResult(int, int, Intent)` → native
    `nativeHasilIzin(int, int, Intent)`
- `id.pla.equalizer.LayananTangkap` (extends `android.app.Service`)
  - `<clinit>`: `System.loadLibrary("nusantara")`
  - `onBind(Intent)` → `null`
  - `onStartCommand(Intent, int, int)` → native `nativeLayananMulai()`,
    mengembalikan `START_STICKY` (1)

Semua logika tetap di runtime C + kode Nusantara. Runtime C **belum**
mengimplementasikan metode native itu (belum ada `JNI_OnLoad`/
`RegisterNatives` di `runtime/android_main.c` saat dokumen ini ditulis);
itu pekerjaan tahap berikutnya. Tanpa itu, APK uji jalur tangkap akan
gagal dengan `UnsatisfiedLinkError` saat `onCreate` memanggil
`nativeMulai()` — APK uji ini bukti pengemasan, bukan aplikasi jadi.

## Alur yang dirancang

1. Pengguna menekan **Nyalakan** di kolom equalizer (Nusantara).
2. Runtime meminta izin `RECORD_AUDIO` (runtime permission, Android 10+)
   lalu meluncurkan intent persetujuan MediaProjection
   (`MediaProjectionManager.createScreenCaptureIntent()`) lewat
   `startActivityForResult` dari MainActivity. Dialog sistem muncul;
   pengguna harus menyetujui **setiap kali** menyalakan (token
   MediaProjection sekali pakai, Android 14+ makin ketat).
3. Hasil izin masuk ke `onActivityResult` → `nativeHasilIzin`. Bila
   disetujui, runtime memulai `LayananTangkap` sebagai foreground
   service bertipe `mediaProjection` (manifest sudah menyatakan
   `foregroundServiceType=0x20` + izin `FOREGROUND_SERVICE` dan
   `FOREGROUND_SERVICE_MEDIA_PROJECTION`), menampilkan notifikasi
   tetap (izin `POST_NOTIFICATIONS` di Android 13+), lalu
   `getMediaProjection(resultCode, data)` — urutan ini wajib:
   foreground service dulu, baru token dipakai.
4. Di layanan: bangun `AudioRecord` dengan
   `AudioPlaybackCaptureConfiguration` (usage `USAGE_MEDIA` +
   `USAGE_GAME` + `USAGE_UNKNOWN`) dari token MediaProjection,
   format 48 kHz stereo float/PCM16.
5. Utas audio membaca blok kecil (mis. 128–256 frame), menjalankan DSP
   kita: kaskade biquad peaking 12–32 band (frekuensi/gain dari kolom
   Nusantara, nilai 50 = 0 dB, 100 = +12 dB, 0 = −12 dB, koefisien
   diperbarui halus saat kolom digeser agar real-time tanpa bunyi
   klik), lalu menulis ke `AudioTrack` mode stream.
6. Keluaran kita ditandai tidak boleh ditangkap
   (`allowAudioPlaybackCapture=false` sudah di manifest, dan
   AudioTrack diberi capture policy `ALLOW_CAPTURE_BY_NONE`) agar
   tidak umpan balik.
7. **Matikan**: hentikan AudioRecord/AudioTrack, lepaskan token,
   `stopForeground` + `stopSelf`, pulihkan volume/keadaan yang diubah.

## Meredam suara asli: dua pilihan, dua-duanya berkompromi

AudioPlaybackCapture hanya **menyalin** suara; suara asli pemutar lain
tetap berbunyi. Tanpa peredaman hasilnya dobel/bergema. Pilihan:

### A. Turunkan volume STREAM_MUSIC + keluaran aliran lain

- Turunkan volume aliran musik ke (hampir) nol saat menyala, mainkan
  hasil DSP kita di aliran yang volumenya terpisah (mis. aksesibilitas).
- Kelebihan: tanpa izin khusus, tanpa komputer.
- Kekurangan/risiko: belum terbukti apakah tangkapan ikut mengecil
  saat volume musik diturunkan (laporan pengguna aplikasi sejenis
  beragam antar perangkat/Android); tombol volume fisik jadi
  membingungkan; aplikasi yang memakai aliran selain musik tidak
  teredam; memulihkan volume saat aplikasi mati mendadak harus
  dijaga. Ini harus dibuktikan di HP fisik sebelum dijanjikan.

### B. DynamicsProcessing −200 dB per sesi pemutar (butuh izin DUMP)

- Lampirkan efek peredam ke sesi audio tiap pemutar yang ditangkap.
  ID sesi aplikasi lain tidak dibuka API publik; membacanya butuh
  izin `android.permission.DUMP` yang hanya bisa diberikan sekali
  lewat adb dari komputer (`adb shell pm grant ...`), seperti
  dilakukan aplikasi EQ global yang sudah ada.
- Kelebihan: peredaman bersih per aplikasi, volume tetap normal.
- Kekurangan: butuh komputer sekali di awal (pengguna mungkin tidak
  mau), tetap memakai efek Android hanya untuk membungkam (DSP
  equalizer-nya tetap murni kita), dan efek yang tertinggal bila
  aplikasi mati paksa bisa membungkam pemutar sampai sesi berakhir —
  perlu catatan pemulihan yang hati-hati. Jangan pernah membungkam
  aplikasi yang menolak ditangkap: itu membisukannya, bukan
  meng-equalize-nya.

Rekomendasi: uji A di HP fisik dulu; bila tangkapan ikut mengecil atau
tidak bersih, tawarkan B sebagai mode lanjutan dengan penjelasan izin
adb-nya. Jangan mengklaim salah satunya berhasil sebelum terbukti.

## Keterlambatan dan batas lain

- Perkiraan keterlambatan tangkap→DSP→speaker: sekitar 100–250 ms
  (blok tangkap + blok keluaran + penjadwalan). Perubahan kolom
  terasa real-time untuk musik, tetapi video akan tidak sinkron
  bibir/suara sebesar keterlambatan itu. Blok lebih kecil mengurangi
  latensi tetapi menaikkan risiko putus-putus (underrun).
- Aplikasi bisa menolak ditangkap: kebijakan tangkap per aplikasi
  (`allowAudioPlaybackCapture=false`, konten DRM, sebagian aplikasi
  streaming) membuat tangkapan sunyi untuk aplikasi itu. Panggilan,
  alarm, dan navigasi memang tidak ditangkap (usage-nya bukan media).
- Perlu Android 10+ (API 29, sudah jadi minSdk manifest jalur
  tangkap); Android 14+ mewajibkan izin foreground-service spesifik
  dan token sekali pakai per persetujuan.
- Baterai: tangkap+proses+putar terus-menerus memakai CPU; layanan
  foreground dengan notifikasi tetap wajib dan memang terlihat.
- Pembaca layar: antarmuka kolom masih gambar native; status
  nyala/mati dan penolakan izin harus diumumkan apa adanya.

## Yang sudah terbukti vs belum

Sudah: generator DEX menghasilkan kelas nyata yang diterima `dexdump`
(MainActivity/LayananTangkap, metode native, disassembly benar); APK
uji jalur tangkap lulus `apksigner verify` dan manifest-nya terbaca
benar oleh `aapt2` (activity kita, service mediaProjection, semua
izin); jalur lama NativeActivity tetap bisa dikemas seperti sebelumnya.

Belum: pemasangan dan jalan di HP fisik, `RegisterNatives` di runtime,
alur izin MediaProjection, tangkapan suara sungguhan, peredaman suara
asli (pilihan A maupun B), latensi nyata, dan perilaku aplikasi yang
menolak ditangkap. Semua itu hanya bisa dibuktikan di perangkat nyata.

## Pembaruan v8: crash sesudah dialog bagikan layar

Di HP pengguna, TalkBack v7 sudah bagus, tetapi sesudah memilih
aplikasi di dialog MediaProjection aplikasi terhenti. Audit jalur
ini menemukan pola pemeriksaan eksepsi JNI yang salah di runtime:
`if (!hasil || jni_ada_eksepsi(env))`. Bila panggilan JNI melempar
(misalnya `getMediaProjection` ditolak sesudah pilihan satu
aplikasi), hasilnya NULL dan short-circuit `||` melewatkan
pembersihan eksepsi; panggilan JNI berikutnya dan pengembalian ke
Java dengan eksepsi tertunda menghentikan aplikasi. Ke-16 tempat
dibalik urutannya agar eksepsi selalu diperiksa dulu.

Perubahan lain v8:

- Android 14+: intent persetujuan memakai
  `MediaProjectionConfig.createConfigForDefaultDisplay()` agar
  dialog hanya menawarkan seluruh layar / Mulai sekarang, bukan
  memilih satu aplikasi. Tangkapan satu aplikasi membatasi suara
  ke aplikasi itu dan di sebagian HP menggagalkan tangkap suara.
  Equalizer lain tidak menampilkan dialog ini karena mereka memakai
  efek audio Android; DSP murni kita menangkap suara pemutar lain,
  dan Android hanya memberi izin itu lewat dialog MediaProjection
  yang dinamainya "bagikan layar" — layar tidak direkam/dikirim.
- Sebelum dialog muncul, penjelasan itu diumumkan ke TalkBack dan
  ditampilkan di status UI.
- Setiap kegagalan (izin ditolak, proyeksi null, callback gagal,
  AudioRecord/AudioTrack gagal, dsb.) membersihkan keadaan,
  memulihkan volume musik, menghentikan layanan, mengembalikan
  status mati, dan mengumumkan "Gagal menyalakan DSP Murni, coba
  mode Seketika". Status menyala hanya ditampilkan setelah aliran
  benar-benar jalan.
- `registerCallback` wajib berhasil sebelum tangkap suara;
  `startRecording`/`play` yang melempar fatal bersih.
- ByteBuffer audio: urutan byte native, clear sebelum baca dan
  rewind sebelum tulis tiap blok.
- Layanan `START_NOT_STICKY`; layanan tanpa permintaan aktif tetap
  `startForeground` dulu sebelum berhenti agar tidak dihentikan
  sistem.
- Harness host JNIEnv tiruan mensimulasikan jalur lengkap dan
  eksepsi di 9 tahap (getMediaProjection, registerCallback,
  addMatchingUsage, build AudioRecord, build AudioTrack,
  startRecording, startForeground, allocateDirect, konstruktor
  PendengarProyeksi): semua bersih, volume pulih, pengumuman gagal
  terkirim. Belum teruji di HP fisik.

## Pembaruan v9: crash di awal dialog izin, alur klasik

Di HP pengguna v8 terhenti justru saat dialog bagikan layar mulai
muncul, sebelum sempat memilih. Alur izin disederhanakan ke bentuk
paling klasik: konfigurasi proyeksi API 34 dibuang,
`createScreenCaptureIntent()` tanpa argumen +
`startActivityForResult`; `RECORD_AUDIO` lalu
`POST_NOTIFICATIONS` diminta berurutan satu per satu;
`onActivityResult`/`onRequestPermissionsResult` memanggil super
dulu (identik acuan javac+d8 per metode). Tiap tahap diumumkan
singkat ke TalkBack sebelum dialognya dibuka, dengan jeda ~1 detik
(Handler.postDelayed, kelas PendengarTunda dari generator DEX):
"Meminta izin suara", "Meminta izin notifikasi", "Membuka dialog
bagikan layar", "Izin diterima, menyalakan DSP", "DSP Murni
menyala", atau "Gagal menyalakan DSP Murni, coba mode Seketika".
Tahap terakhir yang terdengar menunjukkan titik berhentinya.
Semua indeks tabel JNI diverifikasi terhadap jni.h resmi
(runtime/uji_indeks_jni.c). Belum teruji di HP fisik.

## Pembaruan v10: bawaan Seketika + tahap sesudah izin

Atas perintah pengguna, mode bawaan kini Seketika: langsung
menyala tanpa dialog bagikan layar dan tanpa memilih aplikasi.
DSP Murni tetap tersedia lewat tombol mode. Crash v9 terjadi
sesudah "Izin diterima, menyalakan DSP", jadi tiap langkah
sesudahnya diumumkan sebelum dijalankan: "Memulai layanan",
"Mengambil izin proyeksi", "Mendaftarkan penangkap",
"Menyiapkan penangkap suara", "Menyiapkan pemutar hasil",
"Memulai aliran suara", lalu "DSP Murni menyala". Pengumuman
lewat view akar aktivitas (proses/utas utama sama dengan
layanan). Kegagalan tahap mana pun membersihkan keadaan,
memulihkan volume, menghentikan layanan, dan mengumumkan
"Gagal menyalakan DSP Murni, coba mode Seketika". Belum teruji
di HP fisik.
