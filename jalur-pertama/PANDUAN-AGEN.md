# Panduan Mulai Cepat Bahasa Nusantara untuk Agen

Bahasa pemrograman Nusantara buatan Aisyah dari nol: kata kunci
Bahasa Indonesia, kompiler + VM Python (`kompiler/nusantara.py`),
VM C untuk Android (`runtime/vm.c`), runtime Android native
(`runtime/android_main.c`), pengemas APK buatan sendiri (`alat/`).
Tanpa Java, tanpa Kotlin, tanpa XML sumber. Mesin platform Android
(DynamicsProcessing, MediaCodec/MediaMuxer, BitmapFactory,
HttpURLConnection, SQLite, sensor/lokasi/Bluetooth) dipakai lewat
JNI dari kode native kita dan dinyatakan jujur di
`AUDIT-KEMAMPUAN.md`; bahasa, kompiler, VM, alur aplikasi, dan
pengemasnya rancangan kita.

## 1. Jalankan program pertama (1 menit)

```bash
python3 kompiler/nusantara.py run contoh/kelas.nus
python3 kompiler/nusantara.py run contoh/kesalahan.nus
python3 kompiler/nusantara.py run contoh/pustaka.nus
python3 kompiler/nusantara.py periksa contoh/kelas.nus
python3 kompiler/nusantara.py format contoh/kelas.nus
```

Program Nusantara minimal:

```nusantara
fungsi utama() {
    isi nama = "Nusantara"
    cetak("Halo", nama)
    coba {
        lempar "contoh galat"
    } tangkap galat {
        cetak("tertangkap:", galat)
    }
}
```

## 2. Peta berkas

- `SPESIFIKASI.md` — spesifikasi lengkap bahasa + bytecode + host.
- `AUDIT-KEMAMPUAN.md` — daftar kemampuan vs Java/Android, bukti,
  dan batas platform yang jujur.
- `contoh/` — contoh tiap kemampuan: kelas, closure, kamus,
  kesalahan, pustaka, berkas, internet, basis data, keamanan/JSON,
  alat bantu.
- `aplikasi/equalizer.nus` — PlaEqualizer (1000 preset berkas
  sendiri di `aplikasi/preset*/`).
- `aplikasi/pla-media.nus` — PlaMedia, aplikasi contoh terpisah:
  kamera buatan kita di dalam aplikasi, editor foto/audio/video
  sendiri (kolom angka + tombol kerjakan + pengumuman hasil),
  internet, lokasi/Bluetooth/sensor, tombol Button dan kolom
  EditText asli TalkBack.
- `kompiler/nusantara.py` — lexer, parser, kompiler bytecode
  `NUS1`, VM Python, pemeriksa, pemformat, host internet/basis
  data untuk CLI.
- `runtime/vm.c` — VM C yang sama semantiknya untuk Android/host.
- `runtime/android_main.c` + `runtime/jalur_hp.h` — runtime
  Android: UI kontrol asli TalkBack, EQ global, jalur HP dan
  mesin media/internet/basis data lewat JNI.
- `alat/buat_dex.py` — generator classes.dex buatan sendiri.
- `alat/kemas_apk.py` — manifest biner, resources, tanda tangan
  APK v1+v2 buatan sendiri.
- `uji/` — unittest bahasa, DEX, JNI.

## 3. Aturan bahasa yang wajib diingat agen

- Kata kunci: `isi fungsi kembali jika kalau tidak selama untuk
  dalam dan atau bukan benar salah kosong kelas turunan dari ini
  baru coba tangkap lempar`.
- Modul berkas terpisah: baris `masukkan "berkas.nus"`.
- `utama()` titik masuk; aplikasi Android juga `gambar()` dan
  `sentuh(x, y, jenis)`. Tombol TalkBack didaftarkan dengan
  `catat_tombol(x, y, lebar, tinggi, label)` dan status dengan
  `catat_status(teks)` — keduanya menjadi kontrol Android asli.
- Kolom angka adalah EditText asli lewat `catat_kolom(...)`
  (lihat PlaEqualizer), bukan slider.
- Kesalahan: `coba { ... } tangkap galat { ... }`,
  `lempar nilai`. Pembagian/modulo nol melempar galat tertangkap.
- Nama aplikasi selalu diawali `Pla`. Kode dipisah per berkas
  bagian; preset satu berkas per preset.

## 4. Bangun dan uji

```bash
# Uji bahasa + DEX + JNI
python3 -m unittest discover -s uji -v

# Runtime Android 3 ABI + uji host ASAN/UBSAN
./runtime/bangun.sh uji

# Kompilasi aplikasi ke bytecode
python3 kompiler/nusantara.py compile aplikasi/equalizer.nus dist/equalizer.nbc
python3 kompiler/nusantara.py compile aplikasi/pla-media.nus dist/pla-media.nbc
```

Membangun APK (kunci tanda tangan dibuat otomatis sekali oleh
OpenSSL bila belum ada; kunci privat tidak masuk ZIP sumber):

```bash
python3 alat/buat_dex.py dist/classes-pla.dex
./alat/bangun_apk.sh --jalur-tangkap \
  --so-arm64 runtime/build/arm64-v8a/libnusantara.so \
  --so-armv7 runtime/build/armeabi-v7a/libnusantara.so \
  --so-x86-64 runtime/build/x86_64/libnusantara.so \
  --dex dist/classes-pla.dex --ikon aplikasi/ikon.png \
  --nbc dist/equalizer.nbc --nus aplikasi/equalizer.nus \
  --version-code 48 --version-name 48.0 \
  --out dist/PlaEqualizer.apk
```

PlaMedia dikemas terpisah dengan package/label/asetnya sendiri
(perintah persisnya di README bagian PlaMedia). Periksa hasil
dengan `apksigner verify` dan `aapt2 dump badging` bila SDK ada.

## 5. Kemampuan dari program Nusantara

Pustaka murni (Python dan C sama): teks, angka, tanggal UTC,
berkas/folder, SHA-256, base64, JSON — daftar persis di
SPESIFIKASI.md bagian v3.

Fungsi host Android (di CLI Python, internet dan basis data juga
tersedia): `folder_aplikasi`, `minta_izin`,
`kamera_buka`, `kamera_jepret`, `kamera_tutup` (kamera di
dalam aplikasi sendiri, pratinjau Camera2 kita; `kamera_foto`
lama adalah kamera sistem HP, bukan buatan kita),
`pilih_berkas` (pemilih berkas sistem, hasil lewat
`hasil_pilih`; kamera lewat `hasil_kamera`, izin lewat
`hasil_izin`),
`sensor_baca` (nilai hidup lewat PendengarSensor),
`lokasi_terakhir`, `bluetooth_status`, `bluetooth_daftar`,
`bluetooth_kirim` (serial SPP),
`kerja_latar`, `foto_info`, `foto_olah`, `audio_info`,
`audio_potong`, `audio_volume`, `video_info`, `video_potong`,
`video_gabung`, `video_ekspor_bingkai`, `internet_ambil`,
`internet_kirim`, `internet_unduh`, `internet_unggah`,
`basis_data_jalankan`, `basis_data_tanya`. Format kembalian dan
batas jujurnya di SPESIFIKASI.md dan AUDIT-KEMAMPUAN.md.

## 6. Jangan diklaim

- Belum teruji di HP fisik sampai pemilik HP mengonfirmasi.
- Editor video fondasi (potong/gabung/ekspor bingkai/efek foto),
  bukan sekelas CapCut; tulisan/efek video bergerak dan garis
  waktu pratinjau tahap berikutnya.
- Mesin media/internet/SQLite adalah mesin Android resmi;
  bahasa, alur, dan rancangannya punya kita.
