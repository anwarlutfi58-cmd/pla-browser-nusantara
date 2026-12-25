# Audit PlaEqualizer v18 — celah siap untuk v19 (jangan kirim sebelum bos menanggapi v18)

Audit independen 2026-12-20 setelah v18 terkirim. Uji host diulang: 33 unittest OK,
`./runtime/bangun.sh uji` exit 0, apksigner Verifies v2, aapt2 versionCode 18/18.0.
Belum teruji di HP fisik bos.

## Yang sudah benar di v18 (jangan rusak)
- Rantai bersih: Bass Panjang bawaan 0/mati, crossover 50 semua, preset hanya
  mengubah kolom band (tidak menyentuh bass/crossover), crossover Seketika
  sekali lewat MBC (bypass saat datar), preamp headroom sebagian (bukan sebesar
  dorongan terbesar), BassBoost hanya saat Bass Panjang nyala.
- Koplo puncak 300 Hz-1 kHz di atas bass di 12/16/24/32 band
  (16 band 317/502/796 Hz = 71/71/70, bass 61-67, tak 3,17 kHz = 69).
- Dangdut lebih bulat, tengah tetap tertinggi (63/65/66).
- Berkas terpisah per jumlah band/crossover/bass/daftar/panel; TalkBack daftar
  tegak + panel isi kolom; bukan slider.

## Celah untuk v19 (nilai usulan 16 band, sesuaikan berkas preset-12/24/32)
1. Vokal Jernih & Podcast masih berpuncak nasal 800 Hz-1,5 kHz dan mud
   200-500 Hz diangkat. Usulan Vokal: [43,42,43,45,46,46,45,46,48,52,57,61,64,63,61,59]
   (presence 3-5 kHz lembut). Podcast: [39,38,38,40,42,44,45,45,47,51,56,58,57,53,48,45].
2. Tak Koplo 24/32 band 71-72 di 2,4-3,4 kHz terlalu keras lalu jatuh 6 poin;
   haluskan (tak 68-69, 5 kHz 16 band ~65).
3. Film: dialog kalah dari bass. Usulan: [64,65,63,60,57,55,55,56,57,59,61,63,63,62,59,57].
4. Jazz hampir datar 56-59 (hanya lebih keras). Usulan:
   [55,56,57,56,55,54,54,54,55,56,56,57,57,57,57,55].
   Treble Jernih puncak 72-74 di 8-16 kHz berisiko kasar. Usulan:
   [46,45,46,47,49,50,50,52,54,57,60,63,64,66,66,65].
5. Datar belum total bila bos sudah mengatur manual (bass 85 + crossover 70
   tetap setelah pilih Datar). Rekomendasi: khusus Datar mengembalikan bass
   ke 0 dan crossover 50 semua; preset lain tetap tidak menyentuh kontrol bos.
   Tambah uji regresi urutan preset.

Dasar: perintah bos (Koplo 300 Hz-1 kHz penekanan utama, bass secukupnya,
naik harus naik, bass lembut tidak agresif, berkas sendiri-sendiri, teliti
internet dulu, bos bukan penguji satu per satu) + riset vokal generik
(mud 200-500, nasal 800-1,5k, presence 2-5k) untuk Vokal/Podcast saja.
