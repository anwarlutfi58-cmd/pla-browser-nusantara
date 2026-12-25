# PlaBrowser Nusantara

Browser uji dari nol Bahasa Nusantara jalur pertama.
Mesin HTML dan JavaScript subset buatan sendiri di
`jalur-pertama/runtime/jalur_browser.h`, program browser
di `browser.nus`. Tanpa WebView, tanpa pustaka HTML/JS
orang lain. Halaman ditampilkan sebagai daftar per bagian
(judul, tautan, paragraf, tombol, kolom isian) dengan satu
label TalkBack sekali per bagian.

Paket `id.pla.browser`, belum masuk PLA Store. Bos uji
dulu di HP dan menyatakan bagus sebelum diterbitkan resmi.

Kemampuan: kolom alamat/pencarian, tautan ketuk buka,
Kembali/Maju/Muat Ulang/Beranda, tab tidur (tab tidak
aktif hanya menyimpan alamat), bookmark, riwayat, unduh
halaman, blokir iklan/pelacak dasar, formulir GET,
JavaScript subset aman (var/let/const, hitung, teks,
if/else, document.write, alert, document.title).

Batas jujur: bukan mesin HTML/CSS/JavaScript penuh.
Situs yang bergantung JavaScript penuh, video, atau
tampilan visual kompleks tetap terbaca teks dan tautannya
sejauh ada di HTML, tetapi tidak sama seperti Chrome.
