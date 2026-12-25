# Audit Kemampuan Bahasa Nusantara v3 vs Java/Android

Tujuan audit: bahasa Nusantara mampu melakukan apa pun yang
relevan seperti Java/Android, profesional, tidak ada yang
dikorbankan diam-diam. Tabel ini menyebut kemampuan, cara
memakainya dari Nusantara, buktinya, dan batas platform yang
jujur. "Mesin Android" berarti mesin resmi platform dipakai lewat
JNI dari runtime native kita; bahasa, kompiler, VM, alur, format,
dan pengemas APK rancangan kita sendiri. Itu sama seperti Java di
Android yang juga berdiri di atas mesin platform.

| Kemampuan | Dari Nusantara | Bukti | Batas jujur |
|---|---|---|---|
| Bahasa: variabel, fungsi, rekursi, percabangan, perulangan | kata kunci Indonesia | contoh + 64 uji bahasa | — |
| Kelas/objek, pewarisan, closure, kamus, daftar | `kelas`, `turunan dari`, fungsi bersarang, `{}` | contoh/kelas, closure, kamus; paritas Python/C | pewarisan tunggal, tanpa antarmuka/generik |
| Penanganan kesalahan | `coba/tangkap/lempar`, div/mod nol tertangkap | contoh/kesalahan, uji lintas fungsi | — |
| Modul berkas terpisah | `masukkan "berkas.nus"` | PlaEqualizer 1000 preset berkas sendiri | digabung saat kompilasi |
| Alat bantu | `periksa`, `format`, pesan berkas+baris | contoh/alat-bantu | pemformat membuang komentar |
| Teks, angka, tanggal, acak | pustaka murni v3 | contoh/pustaka, paritas Python/C | teks per byte UTF-8, tanggal UTC |
| Berkas/folder | `baca_berkas` s.d. `daftar_folder` | contoh/berkas | jalur relatif = cwd; Android pakai `folder_aplikasi()` |
| JSON, base64, SHA-256 | `json_teks/urai`, `kode64/dekode64`, `sidik_sha256` | contoh/keamanan-json | SHA-256 C ditulis dari nol (FIPS 180-4) |
| Internet ambil/kirim/unduh/unggah | `internet_*` | contoh/internet, uji loopback CLI; Android HttpURLConnection (mesin Android) | sinkron; aplikasi sungguhan jangan dari utas gambar/sentuh |
| Basis data SQLite | `basis_data_jalankan/tanya` | contoh/basis-data, uji CLI; Android SQLiteDatabase (mesin Android) | satu pernyataan per panggilan, hasil teks tab/newline |
| Tampilan + TalkBack | gambar + `catat_tombol/kolom/status` kontrol asli | PlaEqualizer, PlaMedia | bukan widget kaya Java; kontrol asli Button/EditText/TextView |
| Notifikasi + kerja latar | `kerja_latar(judul,persen)` | PlaMedia tombol Tampilkan Notifikasi | kanal IMPORTANCE_DEFAULT agar terlihat, bukan foreground service data-sync |
| Kamera dalam aplikasi | `kamera_buka(x,y,lebar,tinggi)`, `kamera_jepret()`, `kamera_tutup()` | PlaMedia layar Kamera PlaMedia (Jepret/Tutup Kamera) | pratinjau Camera2 di TextureView kita, JPEG sensor terbesar ke MediaStore Pictures/Pla, status lewat hasil_kamera; sensor/driver+Camera2 mesin HP/Android, layar/alur buatan kita; bukan intent kamera bawaan HP (`kamera_foto` lama dinyatakan begitu dan tidak dipakai PlaMedia) |
| Sensor | `sensor_baca(jenis)` cahaya/akselerometer/kompas/giroskop/jarak/tekanan | PlaMedia, kelas DEX PendengarSensor | nilai hidup terakhir lewat SensorEventListener; panggilan pertama bisa menunggu peristiwa pertama |
| Lokasi | `lokasi_terakhir()` | PlaMedia | lokasi terakhir diketahui; butuh izin, bisa kosong |
| Bluetooth | `bluetooth_status()`, `bluetooth_daftar()`, `bluetooth_kirim(alamat,teks)` | PlaMedia | status, perangkat terpasang, kirim teks serial SPP sinkron; BLE belum |
| Editor foto | `foto_info`, `foto_olah` | PlaMedia layar Editor Foto: kolom Lebar/Tinggi, pilihan efek, tombol Olah Foto Sekarang, hasil hasil-foto.jpg diumumkan; BitmapFactory/Canvas/ColorMatrix (mesin Android) | efek normal/hitam_putih/sepia/terang/gelap |
| Editor audio | `audio_info/potong/volume` | PlaMedia layar Editor Audio: kolom Mulai/Selesai detik, tombol Potong Audio Sekarang, hasil hasil-audio.m4a diumumkan; MediaExtractor/Muxer/Codec (mesin Android) | potong tanpa decode ulang; volume decode PCM skala encode AAC |
| Editor video | `video_info/potong/gabung/ekspor_bingkai` | PlaMedia layar Editor Video: kolom Mulai/Selesai detik, tombol Potong Video Sekarang + Ekspor Bingkai Video, hasil hasil-video.mp4/bingkai.jpg diumumkan; MediaExtractor/Muxer/Retriever (mesin Android) | potong/gabung tanpa decode ulang, format harus cocok wadah MP4 |
| Video tulisan/efek bergerak | `video_tulisan`, `video_efek` | mengembalikan status=belum_tersedia jujur | butuh decode+OpenGL+encode; tahap berikutnya, belum terbukti |
| Editor video garis waktu/pratinjau | — | — | belum; fondasi potong/gabung/efek foto/bingkai sudah ada, bukan sekelas CapCut |
| Audio global/equalizer | `atur_eq`, `eq_global_*`, crossover/mixer/gema | PlaEqualizer v47 | DynamicsProcessing dsb mesin Android, setelan rancangan kita; sebagian HP menolak sesi global |
| Paket aplikasi terpisah | `--package/--label` pengemas + DEX | PlaEqualizer id.pla.equalizer, PlaMedia id.pla.media | tanda tangan kunci yang sama dari alat kita |
| Multi-ABI 32/64-bit | runtime arm64/armv7/x86_64 | bangun.sh 3 ABI | — |

## Yang belum setara Java (dinyatakan, bukan disembunyikan)

1. Tulisan/efek video bergerak + garis waktu pratinjau editor.
2. Bluetooth BLE dan terima data SPP berkelanjutan (kirim
   SPP sekali jalan sudah ada); hasil kamera ke MediaStore,
   bukan jalur berkas bebas.
3. Antarmuka/generik, utas/parallel dari bahasa Nusantara,
   refleksi, dan pustaka raksasa Java (ribuan kelas) — Nusantara
   menyediakan jalur kemampuan yang relevan untuk aplikasi bos,
   ditambah per kebutuhan dengan pola host yang sama.
4. Kecepatan: VM bytecode; hitungan berat native/mesin Android.

Semua yang bertanda bukti contoh/uji di atas teruji di host;
yang menyentuh HP fisik menunggu penilaian bos di Samsung-nya.
