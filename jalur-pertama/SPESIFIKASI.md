# Bahasa Nusantara — Spesifikasi v3

Bahasa pemrograman baru buatan Aisyah dari nol. Tanpa Java, tanpa XML,
tanpa Dart/Flutter. Sintaks kata kunci Bahasa Indonesia.

## Sintaks

```nusantara
// komentar satu baris
isi nama = "Nusantara"          // deklarasi variabel
isi nilai = [50, 50, 50]        // daftar
isi aktif = benar               // benar | salah | kosong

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
    isi n = 0
    selama n < 3 {
        n = n + 1
    }
}
```

Aturan:
- Fungsi tingkat atas dan fungsi bersarang. Rekursi boleh.
  `utama()` titik masuk.
- `isi x = expr` deklarasi; `x = expr` penugasan (mencari lingkup
  terdekat, lalu global; jika tidak ada, buat di lingkup sekarang).
- `jika cond { } kalau tidak jika cond { } kalau tidak { }`
- `selama cond { }`, `untuk x dalam exprDaftar { }`
- `kembali expr` / `kembali`
- Operator: `+ - * / % == != < <= > >= dan atau bukan`, kurung.
  `+` untuk angka dan penggabungan teks. Indeks `daftar[i]`,
  penugasan indeks `daftar[i] = expr`. Indeks teks menghasilkan teks 1 huruf.
- Titik koma opsional. Angka: `12`, `3.14`. Teks: `"..."` dengan
  escape `\n \t \" \\`.
- Nilai: angka (double), teks, benar/salah, kosong, daftar, kamus,
  kelas, objek, closure (fungsi sebagai nilai).

Fungsi bawaan: `cetak(...)`, `panjang(x)`, `teks(x)`, `angka(x)`,
`rentang(a, b)` (daftar a..b-1), `tambah(daftar, x)`, `mutlak(x)`,
`akar(x)`, `pangkat(x, y)`, `lantai(x)`, `bulat(x)`, `min(a,b)`,
`maks(a,b)`, `sinus(x)`, `kosinus(x)`, `kamus()` (kamus kosong),
`hapus(kamus, kunci)`, `kunci(kamus)` (daftar kunci), `ada(kamus, kunci)`.

## Bytecode (.nbc)

Semua integer little-endian.
- Magic 4 byte: `NUS1`
- u32 jumlah konstanta; tiap konstanta: u8 jenis
  (0=angka f64, 1=teks u32 panjang+utf8, 2=benar/salah u8, 3=kosong)
- u32 jumlah fungsi; tiap fungsi: nama (u32 panjang+utf8),
  u32 jumlah parameter, nama parameter (u32+utf8) masing-masing,
  u32 alamat masuk (indeks instruksi)
- u32 jumlah instruksi; tiap instruksi: u8 opcode + i32 operand

Opcode:
0 PUSH_CONST idx | 1 POP | 2 DUP | 3 LOAD_VAR idxKonstantaTeks |
4 STORE_VAR idx | 5 DECLARE_VAR idx | 6 ADD | 7 SUB | 8 MUL | 9 DIV |
10 MOD | 11 NEG | 12 NOT | 13 EQ | 14 NE | 15 LT | 16 LE | 17 GT |
18 GE | 19 JUMP addr | 20 JUMP_IF_FALSE addr | 21 JUMP_IF_TRUE addr |
22 CALL_FUNC idxFungsi<<8|argc | 23 CALL_BUILTIN idxKonstantaTeks<<8|argc |
24 RETURN | 25 BUILD_LIST n | 26 INDEX | 27 STORE_INDEX |
28 CALL_HOST idxKonstantaTeks<<8|argc |
29 BUILD_DICT nPasangan | 30 GET_ATTR idxKonstantaTeks |
31 SET_ATTR idxKonstantaTeks | 32 MAKE_CLOSURE idxFungsi |
33 CALL_VALUE argc | 34 BUILD_CLASS

Semantik tumpukan:
- Binary op: pop b, pop a, push hasil. Perbandingan menghasilkan
  benar/salah. EQ/NE bekerja untuk semua jenis (daftar: identitas).
- JUMP_IF_FALSE/TRUE: pop nilai; yang dianggap salah: salah, kosong,
  angka 0. Selain itu benar.
- CALL_*: argumen didorong berurutan arg0..argN-1, hasil didorong.
  Fungsi tanpa kembali menghasilkan kosong.
- INDEX: pop indeks, pop wadah, push isi. Indeks di luar jangkauan
  daftar/teks menghasilkan kosong.
- STORE_INDEX: tumpukan [wadah, indeks, nilai] -> pop ketiganya,
  simpan, push nilai.
- DECLARE_VAR: pop nilai, buat variabel di lingkup sekarang.
- STORE_VAR: pop nilai, simpan (lingkup terdekat yang punya nama itu,
  jika tidak ada buat di lingkup sekarang), tidak push.
- LOAD_VAR: variabel tidak ada -> kosong.
- Pembagian/modulo nol melempar galat tertangkap (v3).
- teks(x): angka bulat tanpa desimal ("50"), selain itu format %g;
  benar->"benar", salah->"salah", kosong->"kosong", daftar->"[a, b]".
- angka(x): teks diurai, benar->1, salah/kosong->0.
- panjang: teks = jumlah byte utf8? gunakan jumlah karakter unicode
  di Python; di C jumlah byte (teks aplikasi ASCII). daftar = isi.
- cetak: gabung teks(arg) dengan spasi + "\n", kembalikan kosong.

## Fungsi tuan rumah (host) untuk aplikasi Android

Disediakan runtime Android; di pengujian Python dicatat/ditiru.
Semua koordinat piksel, warna 0-255.

- `layar_lebar()` -> angka, `layar_tinggi()` -> angka
- `gambar_latar(r, g, b)`
- `gambar_kotak(x, y, lebar, tinggi, r, g, b)`
- `gambar_teks(x, y, ukuran, teks, r, g, b)` ukuran = tinggi huruf px
- `atur_eq(jumlahBand, daftarFrekuensi, daftarNilai)` nilai 0..100,
  50 = normal (0 dB), 100 = +12 dB, 0 = -12 dB. Nilai disimpan runtime
  dan diterapkan ke equalizer GLOBAL Android (efek sistem pada sesi
  keluaran global, dipanggil dari kode native lewat JNI, tanpa Java)
  sehingga mengatur pemutar musik apa pun, bukan pemutar di dalam
  aplikasi. Kolom Nusantara 12-32 band dipetakan (interpolasi
  log-frekuensi) ke jumlah band yang disediakan perangkat.
- `eq_global_nyalakan()` -> 1 berhasil, 0 ditolak perangkat;
  `eq_global_matikan()`; `eq_global_status()` -> 1/0.
  Catatan jujur: Android dan pabrikan HP membatasi efek sesi global;
  di sebagian HP bisa ditolak, aplikasi harus menampilkan statusnya.
- `dsp_murni_nyalakan()` -> 1/0, `dsp_murni_matikan()`,
  `dsp_murni_status()` -> 1/0: mode DSP murni buatan kita
  (tangkap suara pemutar lain -> DSP biquad Nusantara -> putar lagi).
  Perubahan kolom real-time; aliran tangkap-putar punya jeda kecil.
- `waktu_ms()` -> angka

Kontrak aplikasi: runtime memanggil `utama()` sekali, `gambar()`
setiap perlu digambar ulang, dan `sentuh(x, y, jenis)` untuk sentuhan
(jenis 0=tekan, 1=geser, 2=lepas). Setelah sentuh, runtime memanggil
gambar() lagi.

## Equalizer (aplikasi/equalizer.nus)

- Kolom vertikal, BUKAN slider. Jumlah band bisa dipilih 12 sampai 32.
- Nilai tiap band 0..100, normalnya 50, semakin ke atas semakin tinggi.
- Sentuh/geser pada kolom mengubah nilai sesuai tinggi sentuhan.
- Tombol: Nyalakan/Matikan (EQ global), band kurang/tambah (12..32),
  preset Datar/Bass/Vokal/Treble, dan tombol Nol (semua kembali 50).
  Tidak ada pemutar musik di dalam aplikasi.
- Frekuensi band logaritmik 20 Hz..20 kHz dihitung di Nusantara.

## Bahasa v2: kelas, closure, kamus, alat bantu

### Kelas dan objek

```nusantara
kelas Preset {
    isi nama = ""
    isi nilai = []

    fungsi buat(nama) {
        ini.nama = nama
    }

    fungsi sapa() {
        kembali "Preset " + ini.nama
    }
}

kelas Koplo turunan dari Preset {
    isi tak = 9
    fungsi sapa() {
        kembali "Koplo " + ini.nama
    }
}

fungsi utama() {
    isi p = baru Koplo("satu")   // atau Koplo("satu")
    cetak(p.sapa(), p.tak)
}
```

- `isi` di dalam kelas adalah bidang dengan nilai bawaan; daftar/kamus
  bawaan disalin dalam per objek, tidak berbagi antar objek.
- `fungsi buat(...)` adalah pembuat objek (konstruktor); `ini`
  menunjuk objeknya. Tanpa `buat`, objek dibuat dari bidang bawaan.
- Pewarisan sederhana: `kelas Anak turunan dari Induk`. Bidang induk
  dipasang dulu, metode anak menimpa metode induk bernama sama.
- Bidang baru boleh ditambah sesudah objek dibuat: `p.catatan = "x"`.
- Metode yang diambil sebagai nilai tetap terikat ke objeknya:
  `isi sapa = p.sapa` lalu `sapa()` bekerja.

### Fungsi bersarang (closure)

```nusantara
fungsi buat_penghitung(awal) {
    isi n = awal
    fungsi naik() {
        n = n + 1
        kembali n
    }
    kembali naik
}
```

Fungsi di dalam fungsi menangkap variabel luar dan **berbagi**
nilainya (bukan salinan), serta hidup sesudah fungsi luar kembali.
Fungsi juga nilai: `isi kali = fungsi(x) { kembali x * 2 }`.

### Kamus

```nusantara
isi setelan = {"bass": 80, vokal: 65}
setelan["treble"] = 70
setelan.bass = 85
cetak(setelan.bass, kunci(setelan), ada(setelan, "vokal"))
hapus(setelan, "vokal")
untuk nama dalam setelan {
    cetak(nama, setelan[nama])
}
```

Kunci berupa teks; urutan kunci mengikuti urutan pertama ditulis.
`panjang(kamus)` adalah jumlah pasangan. `kamus()` membuat kamus kosong.

### Pesan kesalahan

Kesalahan kompiler menyebut berkas dan baris aslinya, termasuk di
dalam modul `masukkan`, beserta sebabnya dalam Bahasa Indonesia,
misalnya `aplikasi/preset.nus: Baris 12: diharapkan '}', ditemukan
akhir berkas`.

### Alat bantu

```bash
python3 kompiler/nusantara.py periksa berkas.nus   # tanpa menjalankan
python3 kompiler/nusantara.py format berkas.nus    # tampilkan rapi
python3 kompiler/nusantara.py format berkas.nus --tulis
```

Pemeriksa melaporkan variabel/fungsi tidak dikenal, `ini` di luar
metode, `kembali` di luar fungsi, nama ganda, jumlah argumen salah,
dan pernyataan sesudah `kembali`, masing-masing dengan berkas+baris.
Pemformat merapikan indentasi 4 spasi dan spasi operator; komentar
tidak dipertahankan karena pemformat bekerja dari pohon sintaks.
Contoh tiap fitur ada di folder `contoh/`.

Semantik bytecode v2: BUILD_DICT mem-pop n pasangan kunci,nilai;
GET_ATTR/SET_ATTR membaca/menulis bidang objek atau kunci kamus
(metode terbaca sebagai closure terikat); MAKE_CLOSURE menangkap
lingkup leksikal sekarang; CALL_VALUE memanggil closure atau kelas
(kelas membuat objek, memasang bidang bawaan rantai induk, lalu
menjalankan `buat` bila ada dan mengembalikan objeknya);
BUILD_CLASS mem-pop bidang, metode, induk, nama. INDEX/STORE_INDEX
bekerja juga untuk kamus (kunci teks; indeks angka pada kamus
menghasilkan kunci ke-i untuk perulangan) dan objek.

## Bahasa v3: kesalahan, pustaka, internet, HP, media

### Penanganan kesalahan

```nusantara
fungsi bagi(a, b) {
    jika b == 0 { lempar {"kode": 1, pesan: "pembagi nol"} }
    kembali a / b
}
fungsi utama() {
    coba {
        cetak(bagi(10, 0))
    } tangkap galat {
        cetak(galat.pesan, galat.kode)
    }
}
```

`lempar nilai` melempar nilai apa pun (teks/angka/kamus/objek);
`coba { } tangkap nama { }` menangkapnya, termasuk lemparan dari
fungsi/closure yang dipanggil di dalam blok coba. `kembali` di
dalam coba membuang penangkapnya. Lemparan tanpa penangkap
menghentikan panggilan dengan galat berisi teks nilainya.
Pembagian dan modulo dengan nol melempar `"pembagian dengan nol"`
/ `"modulo dengan nol"` (sejak v3; sebelumnya diam-diam 0).
Opcode baru: 35 TRY_BEGIN alamatHandler, 36 TRY_END, 37 THROW.

### Pustaka murni (Python dan C VM hasil sama)

- Teks (per byte UTF-8): `huruf_besar`, `huruf_kecil`,
  `potong_teks(s, awal, akhir)`, `ganti_teks(s, lama, baru)`,
  `pisah_teks(s, pemisah)`, `gabung_teks(daftar, pemisah)`,
  `mengandung(s, cari)`, `mulai_dengan`, `akhir_dengan`,
  `rapikan_teks`, `ulang_teks(s, n)`.
- Angka: `batas_angka(x, min, maks)`, `tanda_angka`,
  `logaritma`, `eksponen`, `tangen`, `benih_acak(n)`, `acak()`
  (LCG deterministik sama di kedua VM, hasil 0 sampai <1).
- Tanggal UTC: `tanggal_dari(epoch)` kamus
  `{tahun, bulan, tanggal, jam, menit, detik, hari}` hari
  0=Minggu; `epoch_dari(tahun, bulan, tanggal, jam, menit,
  detik)`; `waktu_sekarang()` epoch detik.
- Berkas/folder: `baca_berkas` (gagal `""`), `tulis_berkas`,
  `tambah_berkas`, `ada_berkas`, `hapus_berkas`, `buat_folder`
  (benar/salah), `daftar_folder` (daftar nama terurut),
  `ukuran_berkas` (gagal -1). Jalur relatif terhadap folder
  kerja proses; di Android pakai jalur mutlak dari
  `folder_aplikasi()`.
- Keamanan/JSON: `sidik_sha256(teks)` heksadesimal,
  `kode64`/`dekode64`, `json_teks(nilai)`, `json_urai(teks)`
  (tak sah menghasilkan kosong).

### Fungsi host internet dan basis data

Tersedia di Android (HttpURLConnection/SQLiteDatabase, mesin
Android resmi) dan di CLI Python (`run`/`run-bytecode`, urllib/
sqlite3) dengan kontrak sama:

- `internet_ambil(url)` -> teks isi (gagal `""`)
- `internet_kirim(url, teks)` -> teks balasan POST
- `internet_unduh(url, jalur)` -> 1/0
- `internet_unggah(url, jalur)` -> teks balasan
- `basis_data_jalankan(jalur, sql)` -> 1/0, satu pernyataan
- `basis_data_tanya(jalur, sql)` -> teks, baris dipisah newline,
  kolom dipisah tab

Panggilan internet sinkron (di Android dijalankan di utas native
sendiri lalu ditunggu dengan batas waktu); aplikasi sungguhan
sebaiknya tidak memanggilnya dari `gambar()`/`sentuh()`.

### Fungsi host HP dan media (Android)

Hasil terstruktur berupa teks `kunci=nilai;kunci=nilai` dengan
`status=ok/gagal/belum_tersedia` sebagai kunci pertama (VM host
belum menyediakan pembuat kamus). Semua gagal aman.

- `folder_aplikasi()`, `folder_luar()` -> jalur teks
- `minta_izin(nama)` nama: kamera/lokasi/bluetooth/mikrofon/
  notifikasi -> 1 bila diizinkan/permintaan terkirim
- `kamera_foto(jalur)` -> membuka kamera sistem sungguhan;
  izin CAMERA diminta dulu bila belum (kamera dibuka dari
  hasil izin), foto disimpan ke Pictures/Pla lewat
  EXTRA_OUTPUT Uri konten + ClipData + FLAG_GRANT baca/tulis
  (tanpa FileProvider), is_pending dibersihkan sesudah
  memotret. Aplikasi boleh menyediakan
  `hasil_kamera(status)` untuk menerima
  "berhasil, foto tersimpan..." / "dibatalkan"
- `pilih_berkas(jenis, tujuan)` jenis foto/audio/video ->
  membuka pemilih berkas sistem (ACTION_OPEN_DOCUMENT);
  berkas pilihan pengguna disalin ke `tujuan`, lalu aplikasi
  menerima `hasil_pilih(jenis, status)` status
  berhasil/dibatalkan/gagal disalin
- sesudah dialog `minta_izin`, aplikasi menerima
  `hasil_izin(nama, diberikan)` untuk melanjutkan aksinya
- `sensor_baca(jenis)` cahaya/akselerometer/kompas/giroskop/
  jarak/tekanan -> status, nama sensor, dan nilai hidup
  terakhir (nilai0/1/2) lewat pendengar DEX PendengarSensor;
  panggilan pertama bisa nilai_hidup=0 menunggu peristiwa
  pertama, panggil lagi sebentar lagi
- `lokasi_terakhir()` -> status, lintang, bujur, akurasi_m
- `bluetooth_status()` -> status, ada, nyala, nama
- `bluetooth_daftar()` -> perangkat terpasang nama|alamat
- `bluetooth_kirim(alamat, teks)` -> kirim teks profil serial
  SPP ke perangkat terpasang, sinkron
- `kerja_latar(judul, persen)`, `kerja_latar_selesai()` ->
  notifikasi kemajuan
- `foto_info(jalur)` -> lebar, tinggi, mime
- `foto_olah(masuk, keluar, lebar, tinggi, efek)` efek
  normal/hitam_putih/sepia/terang/gelap, potong tengah +
  ukuran persis, JPEG -> 1/0 (BitmapFactory/Canvas/ColorMatrix)
- `audio_info(jalur)` -> durasi_ms, laju, kanal, mime
- `audio_potong(masuk, keluar, awal_ms, akhir_ms)` -> 1/0
  (MediaExtractor+MediaMuxer, tanpa decode ulang)
- `audio_volume(masuk, keluar, persen)` -> 1/0 (decode
  MediaCodec, skala PCM, encode AAC+Muxer)
- `video_info(jalur)` -> lebar, tinggi, durasi_ms, rotasi
- `video_potong(masuk, keluar, awal_ms, akhir_ms)` -> 1/0
- `video_gabung(keluar, masuk1, masuk2)` -> 1/0, format cocok
- `video_ekspor_bingkai(masuk, keluar_jpg, waktu_ms)` -> 1/0
- `video_tulisan(...)`, `video_efek(...)` ->
  `status=belum_tersedia;...` jujur; butuh decode+OpenGL+encode,
  tahap berikutnya

Mesin media/internet/SQLite/sensor adalah mesin Android resmi;
bahasa, alur, format, dan rancangannya punya kita. Aplikasi
contoh terpisah: `aplikasi/pla-media.nus` (PlaMedia,
id.pla.media), tombol Button asli TalkBack. Audit lengkap dan
batas platform: `AUDIT-KEMAMPUAN.md`. Panduan agen:
`PANDUAN-AGEN.md`.
