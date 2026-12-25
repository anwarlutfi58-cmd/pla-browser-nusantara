"""Uji bahasa Nusantara: kompiler, VM, dan simulasi equalizer global.

Hanya pustaka standar. Jalankan dari ~/workspace/nusantara:
    python3 -m unittest discover -s uji -v
"""

import io
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "kompiler"))

from nusantara import NusantaraError, VM, compile_source  # noqa: E402


def buat_vm(sumber, host=None):
    return VM(compile_source(sumber), host)


def hasil(sumber, host=None):
    """Kompilasi sumber yang punya fungsi hasil(), lalu panggil."""
    return buat_vm(sumber, host).call("hasil")


class TestBahasa(unittest.TestCase):
    def test_aritmetika_dan_prioritas(self):
        self.assertEqual(hasil("fungsi hasil() { kembali 2 + 3 * 4 }"), 14)
        self.assertEqual(hasil("fungsi hasil() { kembali (2 + 3) * 4 }"), 20)
        self.assertEqual(hasil("fungsi hasil() { kembali 10 - 2 - 3 }"), 5)
        self.assertEqual(hasil("fungsi hasil() { kembali 17 % 5 }"), 2)
        self.assertEqual(hasil("fungsi hasil() { kembali 7 / 2 }"), 3.5)
        self.assertEqual(hasil("fungsi hasil() { kembali -3 + 1 }"), -2)
        # v3: pembagian/modulo nol melempar kesalahan (lihat
        # TestBahasaV3.test_pembagian_nol_tertangkap).

    def test_teks_dan_penggabungan(self):
        self.assertEqual(
            hasil('fungsi hasil() { kembali "Halo, " + "Nusantara" }'),
            "Halo, Nusantara")
        self.assertEqual(
            hasil('fungsi hasil() { kembali "nilai " + teks(50) }'),
            "nilai 50")
        self.assertEqual(hasil('fungsi hasil() { kembali "abc"[1] }'), "b")
        self.assertEqual(hasil('fungsi hasil() { kembali panjang("halo") }'), 4)
        self.assertEqual(hasil(r'fungsi hasil() { kembali "a\nb" }'), "a\nb")

    def test_jika_kalau_tidak_jika_kalau_tidak(self):
        sumber = """
        fungsi nilai_huruf(n) {
            jika n >= 90 { kembali "A" }
            kalau tidak jika n >= 75 { kembali "B" }
            kalau tidak jika n >= 60 { kembali "C" }
            kalau tidak { kembali "D" }
        }
        fungsi hasil() {
            kembali nilai_huruf(95) + nilai_huruf(80)
                  + nilai_huruf(65) + nilai_huruf(10)
        }
        """
        self.assertEqual(hasil(sumber), "ABCD")

    def test_selama(self):
        sumber = """
        fungsi hasil() {
            isi total = 0
            isi i = 1
            selama i <= 10 {
                total = total + i
                i = i + 1
            }
            kembali total
        }
        """
        self.assertEqual(hasil(sumber), 55)

    def test_untuk_dalam_rentang_dan_daftar(self):
        sumber = """
        fungsi hasil() {
            isi total = 0
            untuk i dalam rentang(0, 5) { total = total + i }
            untuk x dalam [10, 20, 30] { total = total + x }
            kembali total
        }
        """
        self.assertEqual(hasil(sumber), 70)

    def test_fungsi_dan_rekursi_fibonacci(self):
        sumber = """
        fungsi fib(n) {
            jika n < 2 { kembali n }
            kembali fib(n - 1) + fib(n - 2)
        }
        fungsi hasil() { kembali fib(15) }
        """
        self.assertEqual(hasil(sumber), 610)

    def test_fungsi_tanpa_kembali_kosong(self):
        sumber = """
        fungsi diam() { isi x = 1 }
        fungsi hasil() { kembali diam() }
        """
        self.assertIsNone(hasil(sumber))

    def test_daftar_indeks_tambah_panjang(self):
        sumber = """
        fungsi hasil() {
            isi daftar = [50, 50, 50]
            daftar[1] = 90
            tambah(daftar, 10)
            kembali daftar[0] + daftar[1] + daftar[3] + panjang(daftar)
        }
        """
        self.assertEqual(hasil(sumber), 154)
        self.assertIsNone(hasil(
            "fungsi hasil() { isi d = [1] kembali d[9] }"))

    def test_dan_atau_bukan(self):
        self.assertIs(hasil("fungsi hasil() { kembali benar dan benar }"), True)
        self.assertIs(hasil("fungsi hasil() { kembali benar dan salah }"), False)
        self.assertIs(hasil("fungsi hasil() { kembali salah atau benar }"), True)
        self.assertIs(hasil("fungsi hasil() { kembali bukan salah }"), True)
        self.assertIs(hasil("fungsi hasil() { kembali bukan 1 }"), False)
        self.assertIs(hasil("fungsi hasil() { kembali 3 > 2 dan 2 >= 2 }"), True)

    def test_dan_atau_hubung_singkat(self):
        sumber = """
        isi panggilan = 0
        fungsi efek() { panggilan = panggilan + 1 kembali benar }
        fungsi hasil() {
            isi a = salah dan efek()
            isi b = benar atau efek()
            kembali panggilan
        }
        """
        self.assertEqual(hasil(sumber), 0)

    def test_komentar(self):
        sumber = """
        // komentar di awal
        fungsi hasil() {  // komentar sesudah kode
            // isi fungsi
            kembali 42  // jawabannya
        }
        """
        self.assertEqual(hasil(sumber), 42)

    def test_fungsi_bawaan(self):
        self.assertEqual(hasil("fungsi hasil() { kembali mutlak(-7) }"), 7)
        self.assertEqual(hasil("fungsi hasil() { kembali akar(144) }"), 12)
        self.assertEqual(hasil("fungsi hasil() { kembali pangkat(2, 10) }"), 1024)
        self.assertEqual(hasil("fungsi hasil() { kembali lantai(3.9) }"), 3)
        self.assertEqual(hasil("fungsi hasil() { kembali bulat(3.5) }"), 4)
        self.assertEqual(hasil("fungsi hasil() { kembali bulat(-3.5) }"), -4)
        self.assertEqual(hasil("fungsi hasil() { kembali min(4, 9) }"), 4)
        self.assertEqual(hasil("fungsi hasil() { kembali maks(4, 9) }"), 9)
        self.assertAlmostEqual(hasil("fungsi hasil() { kembali sinus(0) }"), 0)
        self.assertAlmostEqual(hasil("fungsi hasil() { kembali kosinus(0) }"), 1)
        self.assertEqual(hasil('fungsi hasil() { kembali angka("12.5") }'), 12.5)
        self.assertEqual(hasil("fungsi hasil() { kembali teks(benar) }"), "benar")
        self.assertEqual(hasil("fungsi hasil() { kembali teks(kosong) }"), "kosong")
        self.assertEqual(
            hasil("fungsi hasil() { kembali panjang(rentang(2, 7)) }"), 5)

    def test_cetak(self):
        vm = buat_vm('fungsi utama() { cetak("Halo", 50, benar) }')
        keluaran = io.StringIO()
        with redirect_stdout(keluaran):
            vm.call("utama")
        self.assertEqual(keluaran.getvalue(), "Halo 50 benar\n")

    def test_global_dan_lingkup(self):
        sumber = """
        isi x = 10
        fungsi ubah() { x = 20 }
        fungsi bayangan() { isi x = 99 kembali x }
        fungsi hasil() {
            isi lokal = bayangan()
            ubah()
            kembali lokal * 1000 + x
        }
        """
        vm = buat_vm(sumber)
        self.assertEqual(vm.call("hasil"), 99020)
        self.assertEqual(vm.globals["x"], 20)

    def test_host_tidak_tersedia_aman(self):
        self.assertEqual(
            hasil("fungsi hasil() { kembali layar_lebar() + 5 }"), 5)

    def test_kesalahan_sintaks_nomor_baris(self):
        sumber = "isi a = 1\nisi b = 2\nfungsi hasil( { kembali a }\n"
        with self.assertRaises(NusantaraError) as ctx:
            compile_source(sumber)
        self.assertIn("Baris 3", str(ctx.exception))

    def test_format_bytecode(self):
        bytecode = compile_source("fungsi utama() { kembali 1 }")
        self.assertEqual(bytecode[:4], b"NUS1")
        jumlah_konstanta = struct.unpack_from("<I", bytecode, 4)[0]
        self.assertGreaterEqual(jumlah_konstanta, 1)

    def test_cli_compile_dan_run(self):
        with tempfile.TemporaryDirectory() as tmp:
            nus = Path(tmp) / "halo.nus"
            nbc = Path(tmp) / "halo.nbc"
            nus.write_text('fungsi utama() { cetak("dari Nusantara") }',
                           encoding="utf-8")
            cli = [sys.executable, str(ROOT / "kompiler" / "nusantara.py")]
            subprocess.run(cli + ["compile", str(nus), str(nbc)],
                           check=True, capture_output=True)
            self.assertTrue(nbc.exists())
            jalan = subprocess.run(cli + ["run", str(nus)],
                                   check=True, capture_output=True, text=True)
            self.assertEqual(jalan.stdout.strip(), "dari Nusantara")
            jalan_bc = subprocess.run(cli + ["run-bytecode", str(nbc)],
                                      check=True, capture_output=True, text=True)
            self.assertEqual(jalan_bc.stdout.strip(), "dari Nusantara")


class TestSimulasiEqualizer(unittest.TestCase):
    """Equalizer global: kolom 12-64 band dB mulai 0, tombol Nyalakan."""

    def setUp(self):
        self.kotak = []
        self.teks_digambar = []
        self.atur_eq_panggilan = []
        self.eq_menyala = [0]
        self.bass_panggilan = []
        self.info_preset_panggilan = []
        self.atur_eq_channel_panggilan = []
        self.lmh_panggilan = []
        self.gema_panggilan = []
        self.ciri = [[0.0] * 9]
        self.simpanan = {}
        self.crossover_channel_panggilan = []

        def atur_eq(jumlah, frekuensi, nilai):
            self.atur_eq_panggilan.append(
                (jumlah, list(frekuensi), list(nilai)))
            return 0.0

        def nyalakan():
            self.eq_menyala[0] = 1
            return 1.0

        def matikan():
            self.eq_menyala[0] = 0
            return 0.0

        host = {
            "layar_lebar": lambda: 1080.0,
            "layar_tinggi": lambda: 1920.0,
            "gambar_latar": lambda r, g, b: 0.0,
            "gambar_kotak": lambda *a: self.kotak.append(a) or 0.0,
            "gambar_teks": lambda *a: self.teks_digambar.append(a) or 0.0,
            "atur_eq": atur_eq,
            "atur_eq_channel": lambda kanal, aktif, jumlah,
                frekuensi, nilai:
                self.atur_eq_channel_panggilan.append(
                    (kanal, aktif, jumlah, list(frekuensi),
                     list(nilai))) or 0.0,
            "atur_low_mid_high": lambda kanal, low, mid, high:
                self.lmh_panggilan.append(
                    (kanal, low, mid, high)) or 0.0,
            "atur_gema": lambda nyala, waktu, campuran:
                self.gema_panggilan.append(
                    (nyala, waktu, campuran)) or
                (1.0 if nyala else 0.0),
            "eq_global_nyalakan": nyalakan,
            "eq_global_matikan": matikan,
            "eq_global_status": lambda: float(self.eq_menyala[0]),
            "waktu_ms": lambda: 0.0,
            "gambar_kotak_bulat": lambda *a: 0.0,
            "atur_bass_panjang": lambda k, e:
                self.bass_panggilan.append((k, e)) or 0.0,
            "atur_info_preset": lambda nama, kelompok, cerdas:
                self.info_preset_panggilan.append(
                    (nama, kelompok, cerdas)) or 0.0,
            "ciri_suara": lambda: list(self.ciri[0]),
            "spektrum_teks": lambda:
                "Spektrum Seketika: band terkuat 1 kHz",
            "simpan_teks": lambda kunci, isi:
                self.simpanan.__setitem__(kunci, isi) or 1.0,
            "baca_teks": lambda kunci:
                self.simpanan.get(kunci, ""),
            "catat_kolom_teks": lambda *a: 0.0,
            "atur_crossover_channel": lambda *a:
                self.crossover_channel_panggilan.append(a) or 0.0,
        }
        sumber = (ROOT / "aplikasi" / "equalizer.nus").read_text(
            encoding="utf-8")
        self.vm = VM(compile_source(
            sumber, str(ROOT / "aplikasi")), host)
        self.vm.call("utama")
        self.vm.call("gambar")

    def klik_tombol(self, label):
        for t in self.vm.globals["tombol"]:
            if t[4] == label:
                x = t[0] + t[2] / 2
                y = t[1] + t[3] / 2
                self.vm.call("klik_pada", [x, y])
                self.vm.call("gambar")
                return
        self.fail(f"Tombol '{label}' tidak ditemukan")

    def tekan_kembali(self):
        # Tombol kembali bawaan HP (v21): tidak ada tombol
        # Kembali di dalam aplikasi.
        hasil = self.vm.call("kembali_layar")
        self.vm.call("gambar")
        return hasil

    def test_awal_band_0_db_dan_menggambar(self):
        self.assertEqual(self.vm.globals["jumlah_band"], 16)
        self.assertEqual(self.vm.globals["nilai"][:16], [0.0] * 16)
        self.assertEqual(self.vm.globals["menyala"], 0)
        self.assertGreaterEqual(len(self.kotak), 0)
        self.assertGreater(len(self.teks_digambar), 0)
        self.assertGreater(len(self.atur_eq_panggilan), 0)
        jumlah, frekuensi, nilai = self.atur_eq_panggilan[-1]
        self.assertEqual(jumlah, 16)
        self.assertEqual(len(frekuensi), 16)
        self.assertAlmostEqual(frekuensi[0], 20.0)
        self.assertAlmostEqual(frekuensi[-1], 20000.0)
        self.assertEqual(nilai, [0.0] * 16)
        # Bawaan bersih v18 + Preset tepat sesudah Nyalakan.
        self.assertEqual(self.vm.globals["bass_kekuatan"], 0)
        # Volume crossover mulai 0 persis foto acuan bos.
        self.assertEqual(self.vm.globals["crossover_a"],
                         [0.0, 0.0, 0.0, 0.0])
        self.assertEqual(self.vm.globals["crossover_a_frek"],
                         [0.0, 0.0, 0.0, 0.0])
        # Menu utama terpisah (v21): urutan jelajah persis,
        # Mixer/Kompresor sejajar Crossover, Mode terakhir
        # sebelum kolom band.
        label_awal = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label_awal,
                         ["Nyalakan", "Simpan Preset", "Preset",
                          "Preset Saya", "Jumlah Band",
                          "Crossover", "Kompresor Analog", "Mixer",
                          "Potong Frekuensi", "Bass Panjang",
                          "Spektrum", "Gema", "Mesin Cerdas",
                          "Kolom Band", "Kembali ke Nol"])
        # v38: DSP/Volume DSP tetap dilepas, Gema langsung
        # global Android kembali sebagai menu sendiri.
        for terlarang in ("DSP Murni", "Volume DSP", "Seketika"):
            self.assertNotIn(terlarang, label_awal)
        self.assertNotIn("mode_dsp", self.vm.globals)
        self.assertEqual(self.vm.globals["gema_nyala"], 0)
        self.assertEqual(self.vm.globals["gema_waktu"], 150)
        self.assertEqual(self.vm.globals["gema_campuran"], 35)
        self.assertNotIn("volume_dsp", self.vm.globals)

    def test_sentuh_atas_kolom_nilai_naik_tinggi(self):
        # Daftar kolom band pola acuan: label frekuensi+nilai
        # berurutan, kolom kotak isian angka diketik langsung (ubah_kolom
        # dari native), bukan panel isi.
        self.klik_tombol("Kolom Band")
        self.assertEqual(self.vm.globals["layar"], 13)
        label = [t[4] for t in self.vm.globals["tombol"]]
        # Keterangan tetap persis gambar bos (v25):
        # "20 Hz : 0 dB" tertulis di atas kotaknya dan sama
        # persis dengan label TalkBack; yang digambar di
        # layar juga keterangan itu, bukan pengumuman hilang.
        self.assertEqual(label[0], "20 Hz : 0 dB")
        digambar = [a[3] for a in self.teks_digambar]
        self.assertIn("20 Hz : 0 dB", digambar)
        self.assertIn("Band Berikutnya", label)
        self.assertNotIn("Tambah 5", label)
        # Kotak diisi dB -20..+20; ketik 6 keterangan tetap
        # langsung berubah real time jadi "20 Hz : 6 dB".
        self.vm.call("ubah_kolom", [0.0, 6.0])
        self.vm.call("gambar")
        self.assertEqual(self.vm.globals["nilai"][0], 6)
        self.assertEqual(self.vm.globals["nilai"][1], 0)
        self.assertEqual(self.vm.globals["pesan"],
                         "20 Hz : 6 dB")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "20 Hz : 6 dB")
        digambar = [a[3] for a in self.teks_digambar]
        self.assertIn("20 Hz : 6 dB", digambar)
        self.vm.call("ubah_kolom", [0.0, 20.0])
        self.assertEqual(self.vm.globals["nilai"][0], 20)
        self.vm.call("ubah_kolom", [0.0, 21.0])
        self.assertEqual(self.vm.globals["nilai"][0], 20)
        self.assertIn("harus -20 sampai 20",
                      self.vm.globals["pesan"])
        self.vm.call("ubah_kolom", [0.0, 6.0])
        self.vm.call("ubah_kolom", [0.0, -6.0])
        self.assertEqual(self.vm.globals["pesan"],
                         "20 Hz : -6 dB")
        self.vm.call("ubah_kolom", [0.0, 0.0])
        self.klik_tombol("Band Berikutnya")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertIn("Band Sebelumnya", label)
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)

    def test_pilihan_jumlah_band(self):
        # Daftar pilihan 12/16/24/32; nilai kolom pengguna
        # dipertahankan per indeks saat berpindah pilihan.
        self.vm.globals["nilai"][0] = 8.0
        for label, jumlah in [("4 Band", 4), ("6 Band", 6),
                              ("8 Band", 8), ("10 Band", 10),
                              ("32 Band", 32), ("48 Band", 48),
                              ("64 Band", 64), ("12 Band", 12),
                              ("24 Band", 24), ("16 Band", 16)]:
            self.klik_tombol("Jumlah Band")
            self.assertEqual(self.vm.globals["layar"], 2)
            self.klik_tombol(label)
            self.assertEqual(self.vm.globals["layar"], 0)
            self.assertEqual(self.vm.globals["jumlah_band"], jumlah)
            self.assertEqual(self.vm.globals["nilai"][0], 8.0)
            diterapkan, frekuensi, nilai = self.atur_eq_panggilan[-1]
            self.assertEqual(diterapkan, jumlah)
            self.assertEqual(len(frekuensi), jumlah)
            self.assertAlmostEqual(frekuensi[0], 20.0)
            self.assertAlmostEqual(frekuensi[-1], 20000.0)
            self.assertEqual(nilai[0], 8.0)
        # Daftar tegak, bukan berjajar di layar utama.
        label_tombol = [t[4] for t in self.vm.globals["tombol"]]
        self.assertNotIn("12 Band", label_tombol)
        self.assertIn("Jumlah Band", label_tombol)
        self.klik_tombol("Jumlah Band")
        label_daftar = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label_daftar,
                         ["4 Band", "6 Band", "8 Band", "10 Band",
                          "12 Band", "16 Band", "24 Band",
                          "32 Band", "48 Band", "64 Band"])
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)
        # Di layar utama kembali HP tidak ditangani aplikasi
        # (keluar seperti biasa).
        self.assertEqual(self.tekan_kembali(), 0)

    def test_panel_isi_kolom_bukan_slider(self):
        # Koreksi bos v22: kontrol kolom sungguhan kotak isian angka,
        # panel isi Tambah/Kurang tidak terjangkau lagi.
        for menu in ("Crossover", "Mixer", "Kompresor Analog",
                     "Bass Panjang", "Potong Frekuensi",
                     "Gema", "Kolom Band"):
            self.klik_tombol(menu)
            label = [t[4] for t in self.vm.globals["tombol"]]
            self.assertNotIn("Tambah 5", label, menu)
            self.assertNotIn("Kurang 5", label, menu)
            self.assertEqual(self.tekan_kembali(), 1)
            self.assertEqual(self.vm.globals["layar"], 0)

    def test_crossover_sub_low_mid_high(self):
        self.klik_tombol("Crossover")
        self.assertEqual(self.vm.globals["layar"], 4)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label, ["Channel A", "Channel B"])
        self.klik_tombol("Channel A")
        self.assertEqual(self.vm.globals["layar"], 21)
        label = [t[4] for t in self.vm.globals["tombol"]]
        # Layar Crossover 4-Way pola foto acuan bos: tiap
        # jalur Frekuensi lalu Volume berurutan, label jelas
        # nama + rentang + nilai sekarang; Frekuensi mulai
        # 0 persen dan Volume mulai 0 persis foto (analog
        # crossover mulai dari 0). Judul jalur bukan elemen
        # tersendiri. Kemiringan sesudah keempat jalur.
        # Tidak memuat Mixer/Kompresor/Potong Frekuensi.
        self.assertEqual(label, [
            "Channel A Frekuensi 1W Subwoofer 0%, 20 Hz",
            "Channel A Volume 1W Subwoofer 0%",
            "Channel A Frekuensi 2W Bass 0%, 80 Hz",
            "Channel A Volume 2W Bass 0%",
            "Channel A Frekuensi 3W Menengah 0%, 300 Hz",
            "Channel A Volume 3W Menengah 0%",
            "Channel A Frekuensi 4W Tinggi 0%, 5000 Hz",
            "Channel A Volume 4W Tinggi 0%",
            "Potongan 12 dB, umum"])
        # Keterangan tetap itu juga yang digambar di layar.
        digambar = [a[3] for a in self.teks_digambar]
        self.assertIn("Channel A Frekuensi 1W Subwoofer 0%, 20 Hz",
                      digambar)
        self.assertIn("Channel A Volume 1W Subwoofer 0%", digambar)
        # Ketik 40 frekuensi 1W: keterangan tetap langsung
        # "40%, 42 Hz" persis gambar bos; volume 95 -> 95%.
        self.vm.call("ubah_kolom", [100.0, 40.0])
        self.vm.call("ubah_kolom", [110.0, 95.0])
        self.vm.call("gambar")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0],
                         "Channel A Frekuensi 1W Subwoofer 40%, 42 Hz")
        self.assertEqual(label[1], "Channel A Volume 1W Subwoofer 95%")
        digambar = [a[3] for a in self.teks_digambar]
        self.assertIn("Channel A Frekuensi 1W Subwoofer 40%, 42 Hz",
                      digambar)
        self.assertIn("Channel A Volume 1W Subwoofer 95%", digambar)
        self.vm.call("ubah_kolom", [100.0, 0.0])
        self.vm.call("ubah_kolom", [110.0, 0.0])
        self.vm.call("gambar")
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 4)
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)
        # Menu Kompresor Analog + daftar parameter tegak.
        self.assertEqual(self.vm.globals["kompresor_nyala"], 1.0)
        self.assertEqual(self.vm.globals["kompresor_ambang"], -18.0)
        self.assertEqual(self.vm.globals["kompresor_rasio"], 2.0)
        self.klik_tombol("Kompresor Analog")
        self.assertEqual(self.vm.globals["layar"], 8)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label, [
            "Kompresor Nyala",
            "Ambang -18 dB",
            "Rasio 2 banding 1",
            "Serang 20 milidetik",
            "Lepas 200 milidetik",
            "Penguat Akhir +0 dB",
            "Lutut Lembut"])
        # Parameter angka diketik sendiri di kotak isian.
        self.vm.call("ubah_kolom", [141.0, 4.0])
        self.assertEqual(self.vm.globals["kompresor_rasio"], 4.0)
        self.vm.call("ubah_kolom", [140.0, -12.0])
        self.assertEqual(self.vm.globals["kompresor_ambang"], -12.0)
        self.vm.call("ubah_kolom", [144.0, 3.0])
        self.assertEqual(self.vm.globals["kompresor_penguat"], 3.0)
        # Di luar rentang ditolak, nilai lama tetap.
        self.vm.call("ubah_kolom", [141.0, 99.0])
        self.assertEqual(self.vm.globals["kompresor_rasio"], 4.0)
        self.assertIn("harus 1 sampai 20",
                      self.vm.globals["pesan"])
        self.vm.call("gambar")
        self.klik_tombol("Lutut Lembut")
        self.assertEqual(self.vm.globals["kompresor_lutut_lembut"], 0.0)
        self.assertEqual(self.vm.globals["layar"], 8)
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)
        # Menu Mixer kiri/kanan + keseimbangan, dari menu utama.
        self.klik_tombol("Mixer")
        self.assertEqual(self.vm.globals["layar"], 10)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label, [
            "Channel Kiri",
            "Channel Kanan",
            "Keseimbangan Tengah",
            "Samakan Kiri Kanan"])
        # Channel Kiri menu sendiri: Volume, Low/Mid/High
        # normal 50, Tambah Equalizer.
        self.klik_tombol("Channel Kiri")
        self.assertEqual(self.vm.globals["layar"], 15)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label, ["Volume Kiri 100%",
                                 "Low Channel Kiri 50",
                                 "Mid Channel Kiri 50",
                                 "High Channel Kiri 50",
                                 "Tambah Equalizer"])
        self.vm.call("ubah_kolom", [122.0, 100.0])
        self.assertEqual(self.vm.globals["low_kiri"], 100.0)
        self.assertEqual(self.vm.globals["low_kanan"], 50.0)
        self.assertEqual(self.lmh_panggilan[-2],
                         (0.0, 100.0, 50.0, 50.0))
        self.vm.call("ubah_kolom", [122.0, 50.0])
        self.vm.call("ubah_kolom", [120.0, 150.0])
        self.assertEqual(self.vm.globals["volume_kiri"], 150.0)
        self.vm.call("ubah_kolom", [120.0, 201.0])
        self.assertEqual(self.vm.globals["volume_kiri"], 150.0)
        self.assertIn("harus 0 sampai 200",
                      self.vm.globals["pesan"])
        self.vm.call("gambar")
        # Tambah Equalizer: pilih jumlah band dulu.
        self.klik_tombol("Tambah Equalizer")
        self.assertEqual(self.vm.globals["layar"], 18)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "4 Band")
        self.assertEqual(label[-1], "64 Band")
        self.klik_tombol("6 Band")
        self.assertEqual(self.vm.globals["layar"], 15)
        self.assertEqual(self.vm.globals["eq_jumlah_kiri"], 6)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "Volume Kiri 150%")
        self.assertEqual(label[4], "Hapus Equalizer")
        self.assertEqual(label[5], "Jumlah Band Equalizer")
        self.assertEqual(label[6], "Kiri 20 Hz : 0 dB")
        self.vm.call("ubah_kolom", [200.0, 6.0])
        self.assertEqual(self.vm.globals["nilai_kiri"][0], 6.0)
        self.assertEqual(self.vm.globals["nilai_kanan"][0], 0.0)
        kanal, aktif, jumlah_ch, frek_ch, nilai_ch = \
            self.atur_eq_channel_panggilan[-2]
        self.assertEqual((kanal, aktif, jumlah_ch), (0.0, 1.0, 6.0))
        self.assertEqual(nilai_ch[0], 6.0)
        kanal, aktif, jumlah_ch, frek_ch, nilai_ch = \
            self.atur_eq_channel_panggilan[-1]
        self.assertEqual((kanal, aktif), (1.0, 0.0))
        self.assertEqual(nilai_ch[0], 0.0)
        self.vm.call("gambar")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[6], "Kiri 20 Hz : 6 dB")
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 10)
        # Channel Kanan menu sendiri.
        self.klik_tombol("Channel Kanan")
        self.assertEqual(self.vm.globals["layar"], 16)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label, ["Volume Kanan 100%",
                                 "Low Channel Kanan 50",
                                 "Mid Channel Kanan 50",
                                 "High Channel Kanan 50",
                                 "Tambah Equalizer"])
        self.vm.call("ubah_kolom", [127.0, 0.0])
        self.assertEqual(self.vm.globals["high_kanan"], 0.0)
        self.assertEqual(self.vm.globals["high_kiri"], 50.0)
        self.vm.call("ubah_kolom", [127.0, 50.0])
        self.vm.call("ubah_kolom", [121.0, 200.0])
        self.assertEqual(self.vm.globals["volume_kanan"], 200.0)
        self.vm.call("gambar")
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 10)
        self.klik_tombol("Keseimbangan Tengah")
        self.assertEqual(self.vm.globals["layar"], 11)
        self.klik_tombol("Kiri")
        self.assertEqual(self.vm.globals["keseimbangan"], -1.0)
        self.klik_tombol("Samakan Kiri Kanan")
        self.assertEqual(self.vm.globals["volume_kiri"], 100.0)
        self.assertEqual(self.vm.globals["keseimbangan"], 0.0)
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)
        self.assertEqual(self.vm.globals["potong_bawah"], 20.0)
        self.assertEqual(self.vm.globals["potong_atas"], 0.0)
        self.klik_tombol("Potong Frekuensi")
        self.assertEqual(self.vm.globals["layar"], 7)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label, [
            "Potong Bawah 20 Hz",
            "Potong Atas 0 kHz"])
        self.vm.call("ubah_kolom", [150.0, 40.0])
        self.assertEqual(self.vm.globals["potong_bawah"], 40.0)
        self.vm.call("ubah_kolom", [151.0, 16.0])
        self.assertEqual(self.vm.globals["potong_atas"], 16000.0)
        self.vm.call("gambar")
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)
        self.klik_tombol("Crossover")
        self.klik_tombol("Channel A")
        self.assertEqual(self.vm.globals["crossover_a_frek"],
                         [0.0, 0.0, 0.0, 0.0])
        self.assertEqual(self.vm.globals["crossover_a_titik"],
                         [20.0, 80.0, 300.0, 5000.0])
        self.assertEqual(self.vm.globals["crossover_a_kemiringan"],
                         12.0)
        # Daftar kemiringan tegak dengan centang.
        self.klik_tombol("Potongan 12 dB, umum")
        self.assertEqual(self.vm.globals["layar"], 6)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label, ["Potongan 6 dB, lembut",
                                 "Potongan 12 dB, umum",
                                 "Potongan 24 dB, profesional"])
        self.klik_tombol("Potongan 24 dB, profesional")
        self.assertEqual(self.vm.globals["crossover_a_kemiringan"],
                         24.0)
        self.assertEqual(self.vm.globals["layar"], 21)
        # Frekuensi 1W diketik kolomnya langsung (persen):
        # 0% = 20 Hz, naik memetakan titiknya, label % + Hz.
        self.vm.call("ubah_kolom", [100.0, 5.0])
        self.assertEqual(self.vm.globals["crossover_a_frek"][0], 5)
        self.assertEqual(self.vm.globals["crossover_a_titik"][0], 23)
        self.assertIn("5%, 23 Hz",
                      self.vm.globals["pesan"])
        self.vm.call("ubah_kolom", [100.0, 100.0])
        self.assertEqual(self.vm.globals["crossover_a_titik"][0], 75)
        self.vm.call("ubah_kolom", [103.0, 100.0])
        self.assertEqual(self.vm.globals["crossover_a_titik"][3],
                         20000)
        self.vm.call("ubah_kolom", [100.0, 0.0])
        self.vm.call("ubah_kolom", [103.0, 0.0])
        # Volume 1W sendiri 0-200 mulai 0; 201 ditolak.
        self.vm.call("ubah_kolom", [110.0, 200.0])
        self.assertEqual(self.vm.globals["crossover_a"][0], 200)
        self.vm.call("ubah_kolom", [110.0, 201.0])
        self.assertEqual(self.vm.globals["crossover_a"][0], 200)
        self.assertIn("harus 0 sampai 200",
                      self.vm.globals["pesan"])
        self.vm.call("gambar")
        self.assertEqual(self.vm.globals["layar"], 21)
        # Channel B sendiri: B naik, A tetap.
        self.assertEqual(self.tekan_kembali(), 1)
        self.klik_tombol("Channel B")
        self.assertEqual(self.vm.globals["layar"], 22)
        self.vm.call("ubah_kolom", [410.0, 150.0])
        self.assertEqual(self.vm.globals["crossover_b"][0], 150)
        self.assertEqual(self.vm.globals["crossover_a"][0], 200)
        self.vm.call("ubah_kolom", [410.0, 0.0])
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)

    def test_preset_saya_simpan_muat_hapus(self):
        self.vm.globals["nilai"][0] = 7.0
        self.vm.globals["crossover_b"][0] = 123.0
        self.vm.globals["volume_kiri"] = 88.0
        self.klik_tombol("Simpan Preset")
        self.assertEqual(self.vm.globals["layar"], 24)
        self.vm.call("ubah_teks_kolom", [500.0, "Setelan Bos"])
        self.klik_tombol("Simpan")
        self.assertEqual(self.vm.globals["layar"], 0)
        self.assertIn("preset_saya", self.simpanan)
        self.vm.globals["nilai"][0] = 0.0
        self.vm.globals["crossover_b"][0] = 0.0
        self.vm.globals["volume_kiri"] = 100.0
        self.klik_tombol("Preset Saya")
        self.assertEqual(self.vm.globals["layar"], 25)
        self.klik_tombol("Setelan Bos")
        self.assertEqual(self.vm.globals["nilai"][0], 7.0)
        self.assertEqual(self.vm.globals["crossover_b"][0], 123.0)
        self.assertEqual(self.vm.globals["volume_kiri"], 88.0)
        self.klik_tombol("Preset Saya")
        self.klik_tombol("Hapus Setelan Bos")
        self.assertEqual(self.simpanan["preset_saya"], "")

    def test_preset_saya_dasar_koplo_dan_hapus_semua(self):
        # v45: preset dasar yang dipilih (Koplo 12 = indeks
        # 211) ikut tersimpan beserta ubahan bos, memuatnya
        # mengembalikan persis; simpanan bisa dihapus semua
        # sampai kosong, tidak wajib sisa satu.
        self.vm.call("terapkan_preset", [211.0])
        self.assertEqual(self.vm.globals["preset_terpilih"], 211)
        self.vm.call("ubah_kolom", [0.0, 9.0])
        # Mengubah kolom sendiri tidak membuang dasar Koplo.
        self.assertEqual(self.vm.globals["preset_terpilih"], 211)
        self.vm.globals["crossover_a"][0] = 77.0
        for nama in ("Satu", "Dua"):
            self.klik_tombol("Simpan Preset")
            self.vm.call("ubah_teks_kolom", [500.0, nama])
            self.klik_tombol("Simpan")
        self.assertIn("dasar", self.vm.globals["pesan"])
        # Ubah semua, lalu muat lagi: dasar + ubahan kembali.
        self.vm.call("terapkan_preset", [0.0])
        self.vm.globals["crossover_a"][0] = 0.0
        self.klik_tombol("Preset Saya")
        self.klik_tombol("Satu")
        self.assertEqual(self.vm.globals["preset_terpilih"], 211)
        self.assertEqual(self.vm.globals["nilai"][0], 9.0)
        self.assertEqual(self.vm.globals["crossover_a"][0], 77.0)
        self.assertEqual(self.info_preset_panggilan[-1][1],
                         "Preset Koplo")
        # Hapus semuanya sampai kosong.
        self.klik_tombol("Preset Saya")
        self.klik_tombol("Hapus Satu")
        self.klik_tombol("Hapus Dua")
        self.assertEqual(self.simpanan["preset_saya"], "")
        self.assertEqual(
            len(self.vm.globals["preset_saya_nama"]), 0)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertIn("Belum ada Preset Saya", label)

    def test_kembali_ke_nol_semua_tanpa_kecuali(self):
        # v45: tombol Kembali ke Nol mengembalikan semua
        # setelan ke awal tanpa kecuali.
        self.vm.call("terapkan_preset", [211.0])
        self.vm.globals["jumlah_band"] = 32.0
        self.vm.globals["crossover_a"] = [10.0, 20.0, 30.0, 40.0]
        self.vm.globals["crossover_b_frek"] = [50.0] * 4
        self.vm.globals["crossover_a_kemiringan"] = 24.0
        self.vm.globals["volume_kiri"] = 55.0
        self.vm.globals["low_kiri"] = 90.0
        self.vm.globals["high_kanan"] = 10.0
        self.vm.globals["eq_kiri_ada"] = 1.0
        self.vm.globals["kompresor_ambang"] = -6.0
        self.vm.globals["bass_kekuatan"] = 80.0
        self.vm.globals["potong_bawah"] = 60.0
        self.vm.globals["potong_atas"] = 16000.0
        self.vm.globals["gema_nyala"] = 1.0
        self.vm.globals["gema_waktu"] = 500.0
        self.klik_tombol("Kembali ke Nol")
        g = self.vm.globals
        self.assertEqual(g["preset_terpilih"], 0)
        self.assertEqual(g["jumlah_band"], 16)
        self.assertEqual(g["nilai"][:16], [0.0] * 16)
        self.assertEqual(g["crossover_a"], [0.0] * 4)
        self.assertEqual(g["crossover_b"], [0.0] * 4)
        self.assertEqual(g["crossover_a_frek"], [0.0] * 4)
        self.assertEqual(g["crossover_b_frek"], [0.0] * 4)
        self.assertEqual(g["crossover_a_kemiringan"], 12)
        self.assertEqual(g["crossover_b_kemiringan"], 12)
        self.assertEqual(g["volume_kiri"], 100)
        self.assertEqual(g["volume_kanan"], 100)
        self.assertEqual(g["low_kiri"], 50)
        self.assertEqual(g["mid_kiri"], 50)
        self.assertEqual(g["high_kanan"], 50)
        self.assertEqual(g["eq_kiri_ada"], 0)
        self.assertEqual(g["kompresor_ambang"], -18)
        self.assertEqual(g["kompresor_rasio"], 2)
        self.assertEqual(g["bass_kekuatan"], 0)
        self.assertEqual(g["potong_bawah"], 20)
        self.assertEqual(g["potong_atas"], 0)
        self.assertEqual(g["gema_nyala"], 0)
        self.assertEqual(g["gema_waktu"], 150)
        self.assertEqual(g["gema_campuran"], 35)
        self.assertIn("kembali ke nol", g["pesan"])

    def test_preset_koplo_dangdut_daerah_tengah(self):
        # Koplo bukan bass saja: daerah 300 Hz-1 kHz (kendang,
        # vokal, melodi) harus lebih tinggi dari bass bawah di
        # semua jumlah band. Dangdut: tengah tetap jelas.
        for jumlah in (4, 6, 8, 10, 12, 16, 24, 32, 48, 64):
            self.vm.globals["jumlah_band"] = float(jumlah)
            for preset in (5, 4):  # Koplo, Dangdut
                self.vm.call("terapkan_preset", [float(preset)])
                diterapkan, frekuensi, nilai = \
                    self.atur_eq_panggilan[-1]
                self.assertEqual(diterapkan, jumlah)
                bass_bawah = max(
                    v for f, v in zip(frekuensi, nilai) if f < 150)
                # 4/6 band tidak punya titik persis 300-1000;
                # band terdekat daerah tengah yang dinilai.
                batas_tengah = (150, 2000) if jumlah < 12 \
                    else (300, 1000)
                tengah = max(
                    v for f, v in zip(frekuensi, nilai)
                    if batas_tengah[0] <= f <= batas_tengah[1])
                self.assertGreater(tengah, bass_bawah)
                self.assertLessEqual(max(nilai), 4)
                self.assertGreaterEqual(min(nilai), -2)
                for a, b in zip(nilai, nilai[1:]):
                    # Band sedikit = titik kasar, lompatan
                    # antar band wajar lebih besar.
                    self.assertLessEqual(
                        abs(b - a), 3 if jumlah < 12 else 2)
        self.vm.globals["jumlah_band"] = 16.0

    def test_modul_masukkan(self):
        # Dukungan modul: masukkan "berkas.nus" digabung saat
        # kompilasi, modul bersarang jalan, lingkaran/hilang
        # adalah kesalahan yang jelas.
        with tempfile.TemporaryDirectory() as d:
            Path(d, "a.nus").write_text(
                'masukkan "b.nus"\n'
                "fungsi dari_a() { kembali dari_b() + 1 }\n")
            Path(d, "b.nus").write_text(
                "fungsi dari_b() { kembali 40 }\n")
            vm = VM(compile_source(
                'masukkan "a.nus"\n'
                "fungsi hasil() { kembali dari_a() + 1 }", d))
            self.assertEqual(vm.call("hasil"), 42)
            with self.assertRaises(NusantaraError):
                compile_source('masukkan "tidak-ada.nus"', d)
            Path(d, "c.nus").write_text('masukkan "c.nus"\n')
            with self.assertRaises(NusantaraError):
                compile_source('masukkan "c.nus"', d)

    def test_preset_satu_per_satu_berkas_sendiri(self):
        # Bos: preset banyak dibuat satu persatu, tiap preset
        # berkasnya sendiri; bagian lain juga berkas sendiri.
        # Delapan kelompok, masing-masing tepat 100 berkas:
        # Umum, Dangdut, Koplo, DJ, Pop, Slow Rock, Hip Hop,
        # Akustik. Dangdut dan Koplo terpisah (v42).
        for folder, awalan in (("preset", ""),
                               ("preset-dangdut", "dg_"),
                               ("preset-koplo", "kp_"),
                               ("preset-dj", "dj_"),
                               ("preset-pop", "pop_"),
                               ("preset-slow-rock", "sr_"),
                               ("preset-hip-hop", "hh_"),
                               ("preset-akustik", "ak_")):
            berkas = sorted((ROOT / "aplikasi" / folder).glob(
                "preset-*.nus"))
            self.assertEqual(len(berkas), 100, folder)
            for i, b in enumerate(berkas):
                teks = b.read_text(encoding="utf-8")
                self.assertIn(
                    f"nama_preset_{awalan}{i + 1:03d}", teks)
                for jumlah in (12, 16, 24, 32):
                    self.assertIn(
                        f"kurva_preset_{awalan}{i + 1:03d}"
                        f"_{jumlah}", teks)
                # Satu berkas hanya memuat presetnya sendiri.
                self.assertEqual(
                    teks.count("isi nama_preset_"), 1)
        for modul in ("preset.nus", "preset-dangdut.nus",
                      "preset-koplo.nus",
                      "preset-dj.nus", "preset-pop.nus",
                      "preset-slow-rock.nus", "preset-hip-hop.nus",
                      "kolom-isian.nus",
                      "crossover.nus", "mixer.nus",
                      "kompresor.nus", "bass-panjang.nus",
                      "potong-frekuensi.nus",
                      "mixer-kiri.nus", "mixer-kanan.nus",
                      "daftar-pilihan.nus"):
            self.assertTrue((ROOT / "aplikasi" / modul).exists(),
                            modul)
        utama = (ROOT / "aplikasi" / "equalizer.nus").read_text(
            encoding="utf-8")
        for modul in ("preset.nus", "kolom-isian.nus",
                      "crossover.nus", "mixer.nus",
                      "kompresor.nus", "bass-panjang.nus",
                      "potong-frekuensi.nus"):
            self.assertIn(f'masukkan "{modul}"', utama)
        # Dangdut vs Koplo berbeda nyata di tengah/atas.
        self.vm.globals["jumlah_band"] = 16.0
        kurva = {}
        for preset in (4, 5):
            self.vm.call("terapkan_preset", [float(preset)])
            kurva[preset] = list(
                self.atur_eq_panggilan[-1][2])
        beda = sum(abs(a - b) for a, b in
                   zip(kurva[4], kurva[5]))
        self.assertGreaterEqual(beda, 11)
        frek = self.atur_eq_panggilan[-1][1]
        tengah = lambda k: max(
            v for f, v in zip(frek, k) if 300 <= f <= 1000)
        tak = lambda k: max(
            v for f, v in zip(frek, k) if 2000 <= f <= 4000)
        self.assertGreaterEqual(tengah(kurva[5]) - tengah(kurva[4]), 1)
        self.assertGreaterEqual(tak(kurva[5]) - tak(kurva[4]), 1)

    def test_sepuluh_kelompok_preset_1000(self):
        # Umum/Dangdut/Koplo/DJ/Pop/Slow Rock/Hip Hop/Akustik 1-100.
        self.assertEqual(self.vm.globals["jumlah_preset"], 1000)
        nama = [self.vm.call("nama_preset", [float(i)])
                for i in range(1000)]
        self.assertEqual(len(set(nama)), 1000)
        for wajib in ("Dangdut", "Koplo", "Campursari", "Pop",
                      "Rock", "Jazz", "EDM", "Akustik",
                      "Vokal Jernih", "Podcast", "Film",
                      "Bass Analog", "Treble Jernih",
                      "Dangdut Bulat 1", "Koplo Kendang 1",
                      "Koplo Live 5", "DJ Bass Dalam 1",
                      "DJ Kick 1", "DJ Malam 5",
                      "Pop Seimbang 1", "Pop Vokal Jernih 1",
                      "Pop Live 5", "Slow Rock Hangat 1",
                      "Slow Rock Gitar 1", "Slow Rock Jernih 5",
                      "Hip Hop Bass Dalam 1",
                      "Hip Hop Kick 1",
                      "Hip Hop Seimbang 5", "Akustik Jernih 1",
                      "Akustik Santai 5",
                      "Sound Horeg Sub Dalam 1",
                      "Sound Horeg Horeg Lengkap 5",
                      "Nrotok Mudee Mulup Tak Sub 1",
                      "Nrotok Mudee Mulup Lengkap Tak 5"):
            self.assertIn(wajib, nama)
        for jumlah in (12, 16, 24, 32):
            for preset in range(1000):
                kurva = self.vm.call(
                    f"kurva_preset_{jumlah}", [float(preset)])
                self.assertEqual(len(kurva), jumlah)
                self.assertGreaterEqual(min(kurva), -3)
                self.assertLessEqual(max(kurva), 6)
                for a, b in zip(kurva, kurva[1:]):
                    self.assertLessEqual(abs(b - a), 2)
        # Karakter kelompok di 16 band (v42 terpisah):
        # Dangdut bulat lembut vokal maju kendang halus;
        # Koplo bass sampai 1 kHz, tak/kendang 300 Hz-1 kHz
        # tertinggi di atas bass pendukung, tak terkendali.
        frek16 = [20 * 1000 ** (i / 15) for i in range(16)]
        rata = {}
        for nama_k, rentang_k in (("dangdut", range(100, 200)),
                                  ("koplo", range(200, 300))):
            jumlah_kendang = jumlah_vokal = 0
            for preset in rentang_k:
                kurva = self.vm.call("kurva_preset_16",
                                     [float(preset)])
                bass = max(v for f, v in zip(frek16, kurva)
                           if f < 150)
                kendang = max(v for f, v in zip(frek16, kurva)
                              if 300 <= f <= 1000)
                vokal = max(v for f, v in zip(frek16, kurva)
                            if 1000 <= f <= 4000)
                jumlah_kendang += kendang
                jumlah_vokal += vokal
                if nama_k == "koplo":
                    self.assertGreaterEqual(kendang, 4)
                    self.assertGreater(kendang, bass)
                    self.assertEqual(kendang, max(kurva))
                    self.assertLessEqual(
                        max(v for f, v in zip(frek16, kurva)
                            if 2000 <= f <= 4000), 3)
                else:
                    self.assertGreaterEqual(vokal, 3)
                    self.assertLessEqual(kendang, 3)
                    self.assertGreaterEqual(vokal, kendang)
            rata[nama_k] = (jumlah_kendang / 100,
                            jumlah_vokal / 100)
        # Berbeda nyata: kendang Koplo jauh di atas Dangdut.
        self.assertGreaterEqual(rata["koplo"][0] -
                                rata["dangdut"][0], 1.5)
        # DJ bass dalam + treble terangkat, tidak kasar.
        for preset in range(300, 400):
            kurva = self.vm.call("kurva_preset_16",
                                 [float(preset)])
            bass = max(v for f, v in zip(frek16, kurva)
                       if f < 150)
            treble = max(v for f, v in zip(frek16, kurva)
                         if f >= 5000)
            self.assertGreaterEqual(bass, 3)
            self.assertGreaterEqual(treble, 2)
            self.assertLessEqual(max(kurva), 6)
        # Pop: vokal 1-4 kHz jernih terangkat, seimbang
        # (maks <= 4 dB, tidak kasar).
        for preset in range(400, 500):
            kurva = self.vm.call("kurva_preset_16",
                                 [float(preset)])
            vokal = max(v for f, v in zip(frek16, kurva)
                        if 1000 <= f <= 4000)
            self.assertGreaterEqual(vokal, 2)
            self.assertLessEqual(max(kurva), 4)
        # Slow Rock: gitar/vokal 400 Hz-2 kHz hangat
        # terangkat, treble tidak tajam (maks <= 4 dB).
        for preset in range(500, 600):
            kurva = self.vm.call("kurva_preset_16",
                                 [float(preset)])
            gitar = max(v for f, v in zip(frek16, kurva)
                        if 400 <= f <= 2000)
            self.assertGreaterEqual(gitar, 2)
            self.assertLessEqual(max(kurva), 4)
        # Hip Hop: bass dalam + kick < 150 Hz kuat,
        # vokal 1-4 kHz maju, maks <= 6 dB.
        for preset in range(600, 700):
            kurva = self.vm.call("kurva_preset_16",
                                 [float(preset)])
            bass = max(v for f, v in zip(frek16, kurva)
                       if f < 150)
            vokal = max(v for f, v in zip(frek16, kurva)
                        if 1000 <= f <= 4000)
            self.assertGreaterEqual(bass, 4)
            self.assertGreaterEqual(vokal, 2)
            self.assertLessEqual(max(kurva), 6)
        # Akustik: nada rendah -3/-2 dB, jernih di atas,
        # jernih.
        for preset in range(700, 800):
            kurva = self.vm.call("kurva_preset_16",
                                 [float(preset)])
            self.assertIn(kurva[0], (-3, -2))
            self.assertLessEqual(
                max(v for f, v in zip(frek16, kurva)
                    if f < 100), -2)
            self.assertGreaterEqual(
                max(v for f, v in zip(frek16, kurva)
                    if f >= 3000), 2)
        # Sound Horeg: sub <100 Hz dominan tertinggi.
        for preset in range(800, 900):
            kurva = self.vm.call("kurva_preset_16",
                                 [float(preset)])
            sub = max(v for f, v in zip(frek16, kurva)
                      if f < 100)
            self.assertGreaterEqual(sub, 4)
            self.assertEqual(sub, max(kurva))
        # Nrotok: sub dominan + tak/kendang 300 Hz-1 kHz kuat.
        for preset in range(900, 1000):
            kurva = self.vm.call("kurva_preset_16",
                                 [float(preset)])
            sub = max(v for f, v in zip(frek16, kurva)
                      if f < 100)
            kendang = max(v for f, v in zip(frek16, kurva)
                          if 300 <= f <= 1000)
            self.assertGreaterEqual(sub, 4)
            self.assertGreaterEqual(kendang, 3)
            self.assertEqual(sub, max(kurva))
        # Jarak kurva antar preset berurutan terasa jelas
        # (Koplo v43 diperkuat, Horeg, Nrotok).
        import math as _math
        for awal, minimum in ((200, 1.0), (800, 0.3),
                              (900, 0.3)):
            kurvas = [self.vm.call("kurva_preset_16",
                                   [float(i)])
                      for i in range(awal, awal + 100)]
            jarak = [_math.sqrt(sum((a - b) ** 2 for a, b in
                                    zip(kurvas[i],
                                        kurvas[i + 1])) / 16)
                     for i in range(99)]
            self.assertGreaterEqual(min(jarak), minimum)
            self.assertGreaterEqual(sum(jarak) / 99, 1.0)
        self.vm.call("terapkan_preset", [700.0])
        self.assertEqual(self.vm.globals["gema_nyala"], 1)
        self.assertEqual(self.gema_panggilan[-1],
                         (1.0, 150.0, 35.0))
        self.vm.call("terapkan_preset", [0.0])
        self.assertEqual(self.vm.globals["gema_nyala"], 0)
        # Preset hanya mengubah kolom band.
        self.vm.globals["crossover_a"] = [150.0, 100.0, 100.0, 100.0]
        self.vm.globals["bass_kekuatan"] = 25.0
        self.vm.call("terapkan_preset", [799.0])
        self.assertEqual(self.vm.globals["crossover_a"],
                         [150.0, 100.0, 100.0, 100.0])
        self.assertEqual(self.vm.globals["bass_kekuatan"], 25.0)
        # Daftar tegak berkelompok: Preset -> kelompok ->
        # daftar 1-100 kelompok itu; kembali HP ke kelompok.
        self.vm.globals["preset_terpilih"] = 0.0
        self.klik_tombol("Preset")
        self.assertEqual(self.vm.globals["layar"], 14)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label, ["Preset Umum",
                                 "Preset Dangdut",
                                 "Preset Koplo",
                                 "Preset DJ",
                                 "Preset Pop",
                                 "Preset Slow Rock",
                                 "Preset Hip Hop",
                                 "Preset Akustik",
                                 "Preset Sound Horeg",
                                 "Preset Nrotok Mudee Mulup"])
        self.klik_tombol("Preset DJ")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "DJ Bass Dalam 1")
        self.assertIn("Preset Berikutnya", label)
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 14)
        self.klik_tombol("Preset Dangdut")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "Dangdut Bulat 1")
        self.assertEqual(self.tekan_kembali(), 1)
        self.klik_tombol("Preset Koplo")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "Koplo Kendang 1")
        self.assertEqual(self.tekan_kembali(), 1)
        self.klik_tombol("Preset Pop")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "Pop Seimbang 1")
        self.assertEqual(self.tekan_kembali(), 1)
        self.klik_tombol("Preset Slow Rock")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "Slow Rock Hangat 1")
        self.assertEqual(self.tekan_kembali(), 1)
        self.klik_tombol("Preset Hip Hop")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "Hip Hop Bass Dalam 1")
        self.assertEqual(self.tekan_kembali(), 1)
        self.klik_tombol("Preset Akustik")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "Akustik Jernih 1")
        self.assertEqual(self.tekan_kembali(), 1)
        self.klik_tombol("Preset Umum")
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0], "Datar")
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)

    def test_preset_bass_dan_nyalakan_global(self):
        # Daftar preset tegak berkelompok: Preset membuka
        # kelompok, Preset Umum membuka daftar, pilih
        # Bass Analog dari daftar.
        self.klik_tombol("Preset")
        self.assertEqual(self.vm.globals["layar"], 14)
        self.klik_tombol("Preset Umum")
        self.assertEqual(self.vm.globals["layar"], 1)
        label_daftar = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label_daftar[0], "Datar")
        self.assertNotIn("Kembali", label_daftar)
        self.assertIn("Vokal Jernih", label_daftar)
        self.assertEqual(len(label_daftar), 11)  # 10 preset + Berikutnya
        self.klik_tombol("Bass Analog")
        self.assertEqual(self.vm.globals["layar"], 0)
        self.assertEqual(self.vm.globals["preset_terpilih"], 1)
        jumlah = int(self.vm.globals["jumlah_band"])
        nilai = self.vm.globals["nilai"]
        self.assertGreater(nilai[0], nilai[jumlah - 1])
        # Preset HANYA mengubah kolom band (v18): Bass Panjang
        # tetap bawaan 0/mati dan crossover tetap semua 0.
        self.assertEqual(self.vm.globals["bass_kekuatan"], 0)
        self.assertEqual(self.vm.globals["crossover_a"],
                         [0.0, 0.0, 0.0, 0.0])
        self.assertNotIn((65.0, 2.0), self.bass_panggilan)
        # Kurva preset lembut: dibatasi dan tanpa lonjakan.
        self.assertLessEqual(max(nilai[:jumlah]), 4)
        self.assertGreaterEqual(min(nilai[:jumlah]), -2)
        for a, b in zip(nilai[:jumlah], nilai[1:jumlah]):
            self.assertLessEqual(abs(b - a), 2)
        self.klik_tombol("Preset")
        self.klik_tombol("Preset Umum")
        self.klik_tombol("Datar")
        self.assertEqual(self.vm.globals["preset_terpilih"], 0)
        self.assertEqual(self.vm.globals["nilai"][:jumlah],
                         [0.0] * jumlah)
        # Bass Panjang + ekor bisa diubah; spektrum jujur di
        # Seketika.
        self.klik_tombol("Bass Panjang")
        self.assertEqual(self.vm.globals["layar"], 12)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label[0],
                         "Kekuatan Bass Panjang 0%")
        self.vm.call("ubah_kolom", [130.0, 25.0])
        self.assertEqual(self.vm.globals["bass_kekuatan"], 25)
        self.vm.call("gambar")
        self.klik_tombol("Ekor Bass Panjang")
        self.assertEqual(self.vm.globals["bass_ekor"], 3)
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)
        self.klik_tombol("Spektrum")
        self.assertIn("Spektrum", self.vm.globals["hasil_spektrum"])

        # Seketika global (v37): langsung menyala tanpa dialog
        # bagikan layar / memilih aplikasi, tidak ada mode DSP.
        self.klik_tombol("Nyalakan")
        self.assertEqual(self.vm.globals["menyala"], 1)
        self.assertEqual(self.eq_menyala[0], 1)
        self.klik_tombol("Matikan")
        self.assertEqual(self.vm.globals["menyala"], 0)
        self.assertEqual(self.eq_menyala[0], 0)

    def test_gema_langsung_global_v38(self):
        self.klik_tombol("Gema")
        self.assertEqual(self.vm.globals["layar"], 17)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertEqual(label, [
            "Gema Mati", "Waktu Gema 150 ms",
            "Campuran Gema 35%",
            "Mesin gema Android, setelan PlaEqualizer"])
        self.klik_tombol("Gema Mati")
        self.assertEqual(self.vm.globals["gema_nyala"], 1)
        self.assertEqual(self.vm.globals["gema_status"], 1)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertIn("Gema aktif di pemutar, mesin Android", label)
        self.assertEqual(self.gema_panggilan[-1],
                         (1.0, 150.0, 35.0))
        self.vm.call("ubah_kolom", [160.0, 200.0])
        self.vm.call("ubah_kolom", [161.0, 50.0])
        self.assertEqual(self.gema_panggilan[-1],
                         (1.0, 200.0, 50.0))
        self.vm.call("gambar")
        self.klik_tombol("Gema Nyala")
        self.assertEqual(self.vm.globals["gema_nyala"], 0)
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)

    def test_info_preset_notifikasi_v37(self):
        # Info preset untuk notifikasi: nama + kelompok.
        self.vm.call("terapkan_preset", [100.0])
        self.assertEqual(self.info_preset_panggilan[-1],
                         ("Dangdut Bulat 1",
                          "Preset Dangdut",
                          "Mesin Cerdas mati"))

    def test_mesin_cerdas_klasifikasi_semua_genre(self):
        # Contoh ciri tiap genre: [sub, kick, bass, kendang
        # 300Hz-1kHz, vokal, treble, energi, tempo, pukulan]
        contoh = {
            0: [0.22, 0.24, 0.12, 0.10, 0.12, 0.20, 0.9, 128, 0.9],
            1: [0.05, 0.08, 0.12, 0.18, 0.34, 0.23, 0.7, 104, 0.45],
            2: [0.06, 0.10, 0.16, 0.24, 0.28, 0.16, 0.7, 106, 0.5],
            3: [0.06, 0.10, 0.14, 0.38, 0.18, 0.14, 0.8, 132, 0.75],
            4: [0.04, 0.07, 0.14, 0.24, 0.32, 0.10, 0.6, 76, 0.35],
            5: [0.30, 0.26, 0.12, 0.08, 0.16, 0.08, 0.85, 88, 0.85],
            6: [0.01, 0.02, 0.08, 0.24, 0.36, 0.29, 0.5, 92, 0.15],
        }
        for genre, ciri in contoh.items():
            hasil = self.vm.call("klasifikasikan_ciri", [ciri])
            self.assertEqual(hasil[0], genre,
                             f"ciri genre {genre} -> {hasil}")
            self.assertGreaterEqual(hasil[1], 40)
        # DJ realistis di HP bos: tempo terbaca separuh 64,
        # mid ramai, treble kuat -> tetap DJ, bukan Slow
        # Rock/Dangdut/Hip Hop.
        hasil = self.vm.call(
            "klasifikasikan_ciri",
            [[0.20, 0.22, 0.12, 0.24, 0.10, 0.20, 0.9, 64,
              0.85, 0, 0.9]])
        self.assertEqual(hasil[0], 0, f"DJ tempo separuh {hasil}")
        self.assertGreaterEqual(hasil[1], 65)
        # Diam: tidak menebak.
        self.assertEqual(
            self.vm.call("klasifikasikan_ciri",
                         [[0.0] * 9])[0], -1)

    def test_mesin_cerdas_otomatis_dj_lalu_pop_halus(self):
        self.klik_tombol("Mesin Cerdas")
        self.assertEqual(self.vm.globals["layar"], 20)
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertIn("Mesin Cerdas Mati", label)
        self.klik_tombol("Mesin Cerdas Mati")
        self.assertEqual(self.vm.globals["cerdas_nyala"], 1)
        # DJ terbaca: keputusan ditahan 8 analisis sama.
        self.ciri[0] = [0.22, 0.24, 0.12, 0.10, 0.12, 0.20,
                        0.9, 128, 0.9]
        self.vm.call("gambar")
        self.assertEqual(self.vm.globals["cerdas_genre"], -1)
        for _ in range(7):
            self.vm.call("gambar")
        self.assertEqual(self.vm.globals["cerdas_genre"], 0)
        self.assertIn("DJ terdeteksi",
                      self.vm.globals["cerdas_keterangan"])
        self.assertEqual(self.vm.globals["preset_terpilih"], 300)
        self.assertIn("DJ terdeteksi",
                      self.info_preset_panggilan[-1][2])
        # Geser perlahan: langkah berikutnya maks 1 dB/band.
        sebelum = list(self.vm.globals["nilai"][:16])
        self.vm.call("gambar")
        sesudah = list(self.vm.globals["nilai"][:16])
        for a, b in zip(sebelum, sesudah):
            self.assertLessEqual(abs(b - a), 1)
        # Lagu berganti Pop: otomatis menyesuaikan lagi.
        self.ciri[0] = [0.05, 0.08, 0.12, 0.18, 0.34, 0.23,
                        0.7, 104, 0.45]
        for _ in range(8):
            self.vm.call("gambar")
        self.assertEqual(self.vm.globals["cerdas_genre"], 1)
        self.assertEqual(self.vm.globals["preset_terpilih"], 400)
        self.assertIn("Pop terdeteksi",
                      self.vm.globals["cerdas_keterangan"])
        # Matikan dari menu.
        self.klik_tombol("Mesin Cerdas Nyala")
        self.assertEqual(self.vm.globals["cerdas_nyala"], 0)
        self.assertEqual(self.tekan_kembali(), 1)
        self.assertEqual(self.vm.globals["layar"], 0)


class TestBahasaV2(unittest.TestCase):
    """Bahasa Nusantara v2: kelas, closure, kamus, galat, alat bantu."""

    def test_kelas_objek_dan_pewarisan(self):
        sumber = """
        kelas Preset {
            isi nama = ""
            isi nilai = [1]
            fungsi buat(n) { ini.nama = n }
            fungsi sapa() { kembali "Preset " + ini.nama }
        }
        kelas Koplo turunan dari Preset {
            isi tak = 9
            fungsi sapa() { kembali "Koplo " + ini.nama }
        }
        fungsi hasil() {
            isi p = baru Koplo("satu")
            tambah(p.nilai, 2)
            isi q = Koplo("dua")
            kembali p.sapa() + "|" + teks(p.tak) + "|"
                + teks(panjang(p.nilai)) + "|" + teks(panjang(q.nilai))
                + "|" + q.sapa()
        }
        """
        self.assertEqual(hasil(sumber), "Koplo satu|9|2|1|Koplo dua")

    def test_metode_terikat_dan_bidang_baru(self):
        sumber = """
        kelas Kotak {
            isi isi_kotak = 0
            fungsi buat(x) { ini.isi_kotak = x }
            fungsi ambil() { kembali ini.isi_kotak }
        }
        fungsi hasil() {
            isi k = Kotak(7)
            isi ambil = k.ambil
            k.catatan = "baru"
            kembali ambil() + panjang(k.catatan)
        }
        """
        self.assertEqual(hasil(sumber), 11)

    def test_closure_menangkap_dan_berbagi(self):
        sumber = """
        fungsi buat_penghitung(awal) {
            isi n = awal
            fungsi naik() { n = n + 1 kembali n }
            kembali naik
        }
        fungsi hasil() {
            isi a = buat_penghitung(10)
            isi b = buat_penghitung(100)
            a()
            a()
            b()
            kembali a() * 1000 + b()
        }
        """
        self.assertEqual(hasil(sumber), 13102)

    def test_fungsi_bersarang_rekursif_dan_ekspresi(self):
        sumber = """
        fungsi hasil() {
            fungsi faktorial(n) {
                jika n <= 1 { kembali 1 }
                kembali n * faktorial(n - 1)
            }
            isi kali = fungsi(x) { kembali x * 3 }
            kembali faktorial(5) + kali(2)
        }
        """
        self.assertEqual(hasil(sumber), 126)

    def test_kamus_buat_baca_tulis_hapus_kunci(self):
        sumber = """
        fungsi hasil() {
            isi k = {"bass": 80, vokal: 65}
            k["treble"] = 70
            k.bass = 85
            isi ada_vokal = ada(k, "vokal")
            hapus(k, "vokal")
            isi jumlah = 0
            untuk nama dalam k { jumlah = jumlah + k[nama] }
            kembali teks(k.bass) + "|" + teks(panjang(k)) + "|"
                + teks(ada_vokal) + "|" + teks(kunci(k)) + "|"
                + teks(jumlah) + "|" + teks(k)
        }
        """
        self.assertEqual(
            hasil(sumber),
            '85|2|benar|[bass, treble]|155|{"bass": 85, "treble": 70}')

    def test_kamus_kosong_bawaan(self):
        self.assertEqual(
            hasil('fungsi hasil() { isi k = kamus() k["a"] = 1 '
                  'kembali k.a + panjang(k) }'), 2)

    def test_galat_menunjuk_berkas_dan_baris(self):
        with self.assertRaises(NusantaraError) as ctx:
            compile_source("isi a = 1\nisi b = \n", None, "uji.nus")
        self.assertIn("uji.nus", str(ctx.exception))
        self.assertIn("Baris 2", str(ctx.exception))
        self.assertEqual(ctx.exception.berkas, "uji.nus")
        self.assertEqual(ctx.exception.baris, 2)

    def test_galat_di_dalam_modul_menunjuk_modulnya(self):
        with tempfile.TemporaryDirectory() as d:
            Path(d, "rusak.nus").write_text(
                "isi a = 1\nfungsi f( { kembali 1 }\n", encoding="utf-8")
            with self.assertRaises(NusantaraError) as ctx:
                compile_source('masukkan "rusak.nus"\n', d, "utama.nus")
            self.assertIn("rusak.nus", str(ctx.exception))
            self.assertIn("Baris 2", str(ctx.exception))

    def test_pemeriksa_menemukan_kesalahan(self):
        from nusantara import periksa_source
        temuan = periksa_source(
            "fungsi hasil() { kembali x + ini }\nkembali 1\n",
            None, "uji.nus")
        pesan = " ".join(t["pesan"] for t in temuan)
        self.assertIn("variabel 'x' tidak dikenal", pesan)
        self.assertIn("'ini' hanya boleh", pesan)
        self.assertIn("'kembali' hanya boleh", pesan)
        self.assertTrue(all(t["berkas"] == "uji.nus" for t in temuan))
        self.assertEqual(periksa_source(
            "kelas A { isi x = 1 fungsi ambil() { kembali ini.x } }\n"
            "fungsi utama() { isi a = A() cetak(a.ambil()) }"), [])

    def test_pemformat_rapi_dan_stabil(self):
        from nusantara import format_source
        sumber = ("kelas A{isi x=1 fungsi buat(n){ini.x=n}} "
                  "fungsi utama(){isi a=A(2) jika a.x>1{cetak(a.x)}"
                  "kalau tidak{cetak(0)}}")
        rapi = format_source(sumber)
        self.assertIn("kelas A {\n    isi x = 1\n", rapi)
        self.assertIn("        ini.x = n\n", rapi)
        self.assertEqual(format_source(rapi), rapi)
        # Hasil format tetap terkompilasi dan jalan sama.
        vm = VM(compile_source(rapi + "\nfungsi hasil() { kembali A(3).x }"))
        self.assertEqual(vm.call("hasil"), 3)

    def test_contoh_v2_jalan(self):
        for nama in ("kelas.nus", "closure.nus", "kamus.nus"):
            sumber = (ROOT / "contoh" / nama).read_text(encoding="utf-8")
            vm = VM(compile_source(sumber, str(ROOT / "contoh"), nama))
            with redirect_stdout(io.StringIO()):
                vm.call("utama")



class TestBahasaV3(unittest.TestCase):
    """Bahasa Nusantara v3: coba/tangkap/lempar dan pustaka bawaan."""

    def test_coba_tangkap_lempar_lintas_fungsi(self):
        sumber = """
        fungsi ke_dalam() { lempar {"kode": 7, pesan: "gagal"} }
        fungsi tengah() { kembali ke_dalam() + 1 }
        fungsi hasil() {
            isi keluar = "awal"
            coba {
                tengah()
                keluar = "tidak sampai"
            } tangkap galat {
                keluar = galat.pesan + teks(galat.kode)
            }
            kembali keluar
        }
        """
        self.assertEqual(hasil(sumber), "gagal7")

    def test_lempar_teks_dan_objek_dan_closure(self):
        sumber = """
        kelas GalatKu {
            isi pesan = ""
            fungsi buat(p) { ini.pesan = p }
        }
        fungsi hasil() {
            isi lempar_teks = fungsi() { lempar "ledak" }
            isi keluar = ""
            coba { lempar_teks() } tangkap e { keluar = e }
            coba { lempar baru GalatKu("objek") } tangkap e {
                keluar = keluar + "|" + e.pesan
            }
            kembali keluar
        }
        """
        self.assertEqual(hasil(sumber), "ledak|objek")

    def test_coba_bersarang_lempar_ulang(self):
        sumber = """
        fungsi hasil() {
            isi keluar = ""
            coba {
                coba { lempar "dalam" } tangkap e {
                    keluar = e
                    lempar "luar"
                }
            } tangkap e {
                keluar = keluar + "+" + e
            }
            kembali keluar
        }
        """
        self.assertEqual(hasil(sumber), "dalam+luar")

    def test_kembali_dalam_coba_handler_dibuang(self):
        sumber = """
        fungsi f() {
            coba { kembali 5 } tangkap e { kembali 9 }
        }
        fungsi g() {
            coba { kembali 1 / 0 } tangkap e { kembali 3 }
        }
        fungsi hasil() { kembali f() * 10 + g() }
        """
        self.assertEqual(hasil(sumber), 53)
        # Sesudah kembali dari coba, lemparan berikutnya tidak
        # tertangkap handler lama yang sudah dibuang.
        with self.assertRaises(NusantaraError) as ctx:
            hasil("""
            fungsi f() { coba { kembali 1 } tangkap e { kembali 2 } }
            fungsi hasil() { f() lempar "sesudah" }
            """)
        self.assertIn("sesudah", str(ctx.exception))

    def test_lempar_tanpa_tangkap_jadi_galat(self):
        with self.assertRaises(NusantaraError) as ctx:
            hasil('fungsi hasil() { lempar "ledak besar" }')
        self.assertIn("ledak besar", str(ctx.exception))

    def test_pembagian_nol_tertangkap(self):
        sumber = """
        fungsi hasil() {
            isi keluar = ""
            coba { isi x = 1 / 0 keluar = "tidak" } tangkap e {
                keluar = e
            }
            coba { isi y = 1 % 0 keluar = keluar + "tidak" } tangkap e {
                keluar = keluar + "|" + e
            }
            kembali keluar
        }
        """
        self.assertEqual(
            hasil(sumber), "pembagian dengan nol|modulo dengan nol")
        with self.assertRaises(NusantaraError):
            hasil("fungsi hasil() { kembali 1 / 0 }")

    def test_pustaka_teks(self):
        sumber = """
        fungsi hasil() {
            kembali huruf_besar("Pla") + "|" + huruf_kecil("PLA") + "|"
                + potong_teks("Nusantara", 3, 6) + "|"
                + potong_teks("abc", 5, 9) + "|"
                + ganti_teks("satu dua satu", "satu", "tiga") + "|"
                + gabung_teks(pisah_teks("a,b,c", ","), "-") + "|"
                + teks(mengandung("Nusantara", "santa")) + "|"
                + teks(mulai_dengan("PlaBrowser", "Pla")) + "|"
                + teks(akhir_dengan("PlaBrowser", "wser")) + "|"
                + rapikan_teks("  halo \\t") + "|"
                + ulang_teks("ha", 3)
        }
        """
        self.assertEqual(
            hasil(sumber),
            "PLA|pla|ant||tiga dua tiga|a-b-c|benar|benar|benar|halo|hahaha")

    def test_pustaka_angka_dan_acak_deterministik(self):
        sumber = """
        fungsi hasil() {
            benih_acak(42)
            isi a = bulat(acak() * 1000000)
            isi b = bulat(acak() * 1000000)
            kembali teks(batas_angka(250, 0, 200)) + "|"
                + teks(batas_angka(-5, 0, 200)) + "|"
                + teks(tanda_angka(-7)) + teks(tanda_angka(0))
                + teks(tanda_angka(3)) + "|"
                + teks(bulat(logaritma(eksponen(2)))) + "|"
                + teks(bulat(tangen(0))) + "|"
                + teks(a) + "|" + teks(b)
        }
        """
        self.assertEqual(hasil(sumber), "200|0|-101|2|0|252345|88125")
        # Benih sama di VM baru: urutan acak sama persis.
        self.assertEqual(hasil(sumber), hasil(sumber))
        # Tanpa benih_acak pun deterministik dari benih awal.
        acak_awal = "fungsi hasil() { kembali bulat(acak() * 1000000) }"
        self.assertEqual(hasil(acak_awal), hasil(acak_awal))

    def test_pustaka_tanggal_utc_bolak_balik(self):
        sumber = """
        fungsi hasil() {
            isi t = tanggal_dari(1700000000)
            isi epoch = epoch_dari(t.tahun, t.bulan, t.tanggal,
                                   t.jam, t.menit, t.detik)
            isi nol = tanggal_dari(0)
            kembali teks(t.tahun) + "-" + teks(t.bulan) + "-"
                + teks(t.tanggal) + " " + teks(t.jam) + ":"
                + teks(t.menit) + ":" + teks(t.detik)
                + " hari" + teks(t.hari) + "|" + teks(epoch) + "|"
                + teks(nol.tahun) + "-" + teks(nol.bulan) + "-"
                + teks(nol.tanggal) + " hari" + teks(nol.hari) + "|"
                + teks(epoch_dari(1970, 1, 1, 0, 0, 0)) + "|"
                + teks(waktu_sekarang() > 1700000000)
        }
        """
        self.assertEqual(
            hasil(sumber),
            "2023-11-14 22:13:20 hari2|1700000000|1970-1-1 hari4|0|benar")

    def test_pustaka_berkas_di_folder_sementara(self):
        with tempfile.TemporaryDirectory() as d:
            jalur = os.path.join(d, "catatan.txt")
            folder = os.path.join(d, "sub")
            sumber = f"""
            fungsi hasil() {{
                isi keluar = teks(tulis_berkas("{jalur}", "halo"))
                keluar = keluar + teks(tambah_berkas("{jalur}", " dunia"))
                keluar = keluar + "|" + baca_berkas("{jalur}")
                keluar = keluar + "|" + teks(ukuran_berkas("{jalur}"))
                keluar = keluar + "|" + teks(buat_folder("{folder}"))
                keluar = keluar + "|" + teks(buat_folder("{folder}"))
                keluar = keluar + "|" + gabung_teks(
                    daftar_folder("{d}"), ",")
                keluar = keluar + "|" + teks(ada_berkas("{jalur}"))
                keluar = keluar + teks(hapus_berkas("{jalur}"))
                keluar = keluar + "|" + teks(ada_berkas("{jalur}"))
                keluar = keluar + "|[" + baca_berkas("{jalur}") + "]"
                keluar = keluar + "|" + teks(ukuran_berkas("{jalur}"))
                kembali keluar
            }}
            """
            self.assertEqual(
                hasil(sumber),
                "benarbenar|halo dunia|10|benar|salah|"
                "catatan.txt,sub|benarbenar|salah|[]|-1")

    def test_pemeriksa_dan_format_coba(self):
        from nusantara import format_source, periksa_source
        sumber = ('fungsi utama(){coba{lempar "x"}'
                  'tangkap galat{cetak(galat)}}')
        self.assertEqual(periksa_source(sumber), [])
        rapi = format_source(sumber)
        self.assertIn("    coba {\n        lempar \"x\"\n"
                      "    } tangkap galat {\n", rapi)
        self.assertEqual(format_source(rapi), rapi)
        # Variabel tangkap tidak dikenal di luar blok tangkap.
        temuan = periksa_source(
            'fungsi utama() { coba { lempar 1 } tangkap galat { } '
            'cetak(galat) }')
        self.assertTrue(any("galat" in t["pesan"] for t in temuan))

    def test_contoh_v3_jalan(self):
        for nama in ("kesalahan.nus", "pustaka.nus", "berkas.nus",
                         "keamanan-json.nus"):
            sumber = (ROOT / "contoh" / nama).read_text(encoding="utf-8")
            vm = VM(compile_source(sumber, str(ROOT / "contoh"), nama))
            cwd = os.getcwd()
            os.chdir(ROOT)
            try:
                with redirect_stdout(io.StringIO()):
                    vm.call("utama")
            finally:
                os.chdir(cwd)

    @unittest.skipUnless(shutil.which("gcc"), "gcc tidak tersedia")
    def test_vm_c_sama_dengan_python_v3(self):
        """Contoh v3 di VM C (ASAN) keluarannya sama dengan Python."""
        with tempfile.TemporaryDirectory() as d:
            uji_host = os.path.join(d, "uji_host")
            subprocess.run(
                ["gcc", "-std=c99", "-Wall", "-Wextra",
                 "-fsanitize=address,undefined", "-g", "-o", uji_host,
                 str(ROOT / "runtime" / "vm.c"),
                 str(ROOT / "runtime" / "uji_host.c"), "-lm"],
                check=True, capture_output=True, text=True)
            for nama in ("kesalahan.nus", "pustaka.nus", "berkas.nus",
                         "keamanan-json.nus"):
                sumber = (ROOT / "contoh" / nama).read_text(
                    encoding="utf-8")
                bytecode = compile_source(sumber, str(ROOT / "contoh"),
                                          nama)
                nbc = os.path.join(d, nama + ".nbc")
                Path(nbc).write_bytes(bytecode)
                vm = VM(bytecode)
                keluar_py = io.StringIO()
                cwd = os.getcwd()
                os.chdir(ROOT)
                try:
                    with redirect_stdout(keluar_py):
                        vm.call("utama")
                    jalan_c = subprocess.run(
                        [uji_host, nbc], capture_output=True, text=True,
                        cwd=ROOT)
                finally:
                    os.chdir(cwd)
                self.assertEqual(jalan_c.returncode, 0, jalan_c.stderr)
                keluar_c = "\n".join(
                    baris for baris in jalan_c.stdout.splitlines()
                    if not baris.startswith("RINGKASAN"))
                self.assertEqual(keluar_c + "\n", keluar_py.getvalue(),
                                 nama)
            # Lempar tanpa tangkap di VM C: galat berisi teksnya.
            nbc = os.path.join(d, "ledak.nbc")
            Path(nbc).write_bytes(compile_source(
                'fungsi utama() { lempar "ledak besar" }'))
            jalan_c = subprocess.run([uji_host, nbc],
                                     capture_output=True, text=True)
            self.assertEqual(jalan_c.returncode, 1)
            self.assertIn("ledak besar", jalan_c.stderr)


    def test_internet_host_loopback_cli(self):
        """internet_* lewat CLI run melawan server HTTP lokal."""
        import http.server
        import threading

        class Penangan(http.server.BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def _balas(self, isi):
                data = isi.encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)

            def do_GET(self):
                if self.path == "/ambil":
                    self._balas("halo internet")
                elif self.path == "/unduh":
                    self._balas("isi berkas unduhan")
                else:
                    self.send_response(404)
                    self.end_headers()

            def do_POST(self):
                panjang = int(self.headers.get("Content-Length", 0))
                isi = self.rfile.read(panjang).decode("utf-8")
                if self.path == "/kirim":
                    self._balas("balas:" + isi)
                elif self.path == "/unggah":
                    self._balas("diterima:" + isi)
                else:
                    self.send_response(404)
                    self.end_headers()

        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Penangan)
        utas = threading.Thread(target=server.serve_forever, daemon=True)
        utas.start()
        try:
            basis = f"http://127.0.0.1:{server.server_address[1]}"
            with tempfile.TemporaryDirectory() as d:
                jalur = os.path.join(d, "unduhan.txt")
                sumber = f"""
                fungsi utama() {{
                    cetak(internet_ambil("{basis}/ambil"))
                    cetak(internet_kirim("{basis}/kirim", "pesan"))
                    cetak(internet_unduh("{basis}/unduh", "{jalur}"))
                    cetak(baca_berkas("{jalur}"))
                    cetak(internet_unggah("{basis}/unggah", "{jalur}"))
                    coba {{
                        isi gagal = internet_ambil("{basis}/tidak-ada")
                        jika panjang(gagal) == 0 {{ lempar "gagal ambil" }}
                        cetak("tidak sampai")
                    }} tangkap galat {{
                        cetak("tertangkap:", galat)
                    }}
                }}
                """
                berkas = os.path.join(d, "uji-internet.nus")
                Path(berkas).write_text(sumber, encoding="utf-8")
                jalan = subprocess.run(
                    [sys.executable, str(ROOT / "kompiler" / "nusantara.py"),
                     "run", berkas],
                    capture_output=True, text=True, timeout=60)
                self.assertEqual(jalan.returncode, 0, jalan.stderr)
                self.assertEqual(
                    jalan.stdout,
                    "halo internet\nbalas:pesan\n1\n"
                    "isi berkas unduhan\nditerima:isi berkas unduhan\n"
                    "tertangkap: gagal ambil\n")
        finally:
            server.shutdown()
            server.server_close()

    def test_sidik_sha256_dikenal(self):
        self.assertEqual(
            hasil('fungsi hasil() { kembali sidik_sha256("abc") }'),
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
        self.assertEqual(
            hasil('fungsi hasil() { kembali sidik_sha256("") }'),
            "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")

    def test_base64_bolak_balik(self):
        sumber = """
        fungsi hasil() {
            kembali kode64("Nusantara") + "|" + dekode64("TnVzYW50YXJh")
                + "|" + dekode64(kode64("halo dunia!")) + "|"
                + kode64("") + "|" + dekode64("!!bukan64!!") + "|"
                + dekode64("YQ==")
        }
        """
        self.assertEqual(hasil(sumber),
                         "TnVzYW50YXJh|Nusantara|halo dunia!|||a")

    def test_json_bolak_balik(self):
        sumber = r"""
        fungsi hasil() {
            isi k = {"nama": "Pla", nilai: [1, 2.5, benar, kosong],
                     aktif: salah}
            isi j = json_teks(k)
            isi u = json_urai(j)
            isi v = json_urai("{\"a\": [1, -2.5e2, null], \"b\": \"x\\ny\"}")
            kembali j + "|" + u.nama + teks(u.nilai[1])
                + teks(u.aktif) + "|" + teks(v.a[1]) + "|" + v.b + "|"
                + teks(json_urai("{rusak") == kosong) + "|"
                + teks(json_urai("[1,]") == kosong) + "|"
                + json_teks("a\"b")
        }
        """
        self.assertEqual(
            hasil(sumber),
            '{"nama":"Pla","nilai":[1,2.5,true,null],"aktif":false}'
            '|Pla2.5salah|-250|x\ny|benar|benar|"a\\"b"')

    def test_basis_data_sqlite_folder_sementara_cli(self):
        with tempfile.TemporaryDirectory() as d:
            jalur = os.path.join(d, "uji.db")
            sumber = f"""
            fungsi utama() {{
                cetak(basis_data_jalankan("{jalur}",
                    "CREATE TABLE preset (nama TEXT, nilai INTEGER)"))
                cetak(basis_data_jalankan("{jalur}",
                    "INSERT INTO preset VALUES ('koplo', 80), "
                    + "('dangdut', 65)"))
                cetak(basis_data_tanya("{jalur}",
                    "SELECT nama, nilai FROM preset ORDER BY nilai DESC"))
                cetak(basis_data_jalankan("{jalur}", "SQL RUSAK"))
                cetak(panjang(basis_data_tanya("{jalur}",
                    "SELECT * FROM tidak_ada")))
            }}
            """
            berkas = os.path.join(d, "uji-basis.nus")
            Path(berkas).write_text(sumber, encoding="utf-8")
            jalan = subprocess.run(
                [sys.executable, str(ROOT / "kompiler" / "nusantara.py"),
                 "run", berkas],
                capture_output=True, text=True, timeout=60)
            self.assertEqual(jalan.returncode, 0, jalan.stderr)
            self.assertEqual(jalan.stdout,
                             "1\n1\nkoplo\t80\ndangdut\t65\n0\n0\n")

class TestPlaMediaTombolAksi(unittest.TestCase):
    """Tiap tombol PlaMedia aksi sungguhan, bukan keterangan.

    Regresi bos bertahap: v2 tombol hanya keterangan (klik
    TalkBack masuk lewat klik_pada yang tidak ada); v3 kamera
    ternyata kamera bawaan Samsung dan foto/audio/video
    diketuk tidak ada interaksi sesudah memilih berkas.
    v4: kamera buatan kita di dalam aplikasi (kamera_buka/
    jepret/tutup, pratinjau Camera2 kita), editor foto/audio/
    video sendiri dengan kolom angka + pilihan bos + tombol
    kerjakan + pengumuman proses/hasil + nama berkas hasil.
    Uji simulasi di bawah menjalankan alur persis bos dengan
    host tiruan yang mencatat panggilan."""

    LABEL = ["Kamera PlaMedia", "Jepret", "Tutup Kamera",
             "Editor Foto", "Olah Foto Sekarang",
             "Editor Audio", "Potong Audio Sekarang",
             "Editor Video", "Potong Video Sekarang",
             "Ekspor Bingkai Video",
             "Ambil Data Internet", "Sensor Hidup", "Lokasi",
             "Bluetooth", "Berkas dan Basis Data",
             "Tampilkan Notifikasi"]
    HOST = ["kamera_buka", "kamera_jepret", "kamera_tutup",
            "pilih_berkas", "internet_ambil",
            "sensor_baca", "lokasi_terakhir", "bluetooth_status",
            "bluetooth_daftar", "tulis_berkas", "baca_berkas",
            "basis_data_jalankan", "basis_data_tanya",
            "kerja_latar", "foto_info", "foto_olah",
            "audio_info", "audio_potong",
            "video_info", "video_potong",
            "video_ekspor_bingkai"]

    def test_klik_pada_dan_semua_tombol_beraksi(self):
        sumber = (ROOT / "aplikasi" / "pla-media.nus").read_text(
            encoding="utf-8")
        self.assertIn("fungsi klik_pada(x, y)", sumber)
        self.assertIn("fungsi hasil_kamera(status)", sumber)
        self.assertIn("fungsi hasil_pilih(jenis, status)", sumber)
        self.assertIn("fungsi hasil_izin(nama, diberikan)", sumber)
        self.assertIn("fungsi ubah_kolom(indeks, v)", sumber)
        self.assertIn("fungsi kembali_layar()", sumber)
        for label in self.LABEL:
            # label didaftarkan sebagai tombol DAN ditangani
            self.assertGreaterEqual(sumber.count(f'"{label}"'), 2,
                                    label)
        for host in self.HOST:
            self.assertIn(host + "(", sumber, host)
        # Kamera bawaan HP tidak dipakai PlaMedia lagi.
        self.assertNotIn("kamera_foto(", sumber)

    def test_runtime_klik_jatuh_ke_sentuh(self):
        main = (ROOT / "runtime" / "android_main.c").read_text(
            encoding="utf-8")
        self.assertIn('nus_vm_ada_fungsi(app.vm, "klik_pada")',
                      main)
        self.assertIn('nus_vm_panggil(app.vm, "sentuh", args, 3',
                      main)
        self.assertIn("nativeHasilAktivitas", main)
        jalur = (ROOT / "runtime" / "jalur_hp.h").read_text(
            encoding="utf-8")
        # kamera dalam aplikasi: Camera2 + TextureView kita,
        # bukan intent kamera sistem di jalur PlaMedia.
        self.assertIn("HP_KODE_IZIN_KAMERA", jalur)
        self.assertIn("android/hardware/camera2/CameraManager",
                      jalur)
        self.assertIn("openCamera", jalur)
        self.assertIn("android/view/TextureView", jalur)
        self.assertIn("createCaptureSession", jalur)
        self.assertIn("TEMPLATE_STILL_CAPTURE", jalur)
        self.assertIn("hp_native_gambar_kamera", jalur)
        self.assertIn("Pictures/Pla", jalur)
        self.assertIn("OPEN_DOCUMENT", jalur)
        self.assertIn("hp_hasil_aktivitas", jalur)
        self.assertIn("hp_hasil_izin", jalur)
        # callback kamera terdaftar untuk kedua paket
        for kelas in ("PendengarKamera", "PendengarSesiKamera",
                      "PendengarGambarKamera",
                      "PendengarTangkapKamera",
                      "PendengarPratinjauKamera"):
            self.assertIn(kelas, main)


class TestPlaMediaSimulasi(unittest.TestCase):
    """Alur bos disimulasikan: ketuk tombol, pilih berkas,
    isi kolom, ketuk kerjakan, dengar pengumuman hasil."""

    def setUp(self):
        self.panggilan = []
        self.kolom = []
        self.status = []

        def catat(nama, hasil):
            def host(*args):
                self.panggilan.append((nama, args))
                return hasil
            return host

        host = {
            "layar_lebar": lambda: 1080.0,
            "layar_tinggi": lambda: 1920.0,
            "gambar_latar": lambda *a: 0.0,
            "gambar_kotak_bulat": lambda *a: 0.0,
            "gambar_teks": lambda *a: 0.0,
            "catat_tombol": lambda *a: 0.0,
            "catat_kolom": lambda *a: self.kolom.append(a) or 0.0,
            "catat_status": lambda s: self.status.append(s) or 0.0,
            "folder_aplikasi": lambda: "/data/pla",
            "kamera_buka": catat("kamera_buka", "status=ok"),
            "kamera_jepret": catat("kamera_jepret", "status=ok"),
            "kamera_tutup": catat("kamera_tutup", 1.0),
            "pilih_berkas": catat("pilih_berkas", "status=ok"),
            "foto_info": catat(
                "foto_info",
                "status=ok;lebar=4000;tinggi=3000;mime=image/jpeg"),
            "foto_olah": catat("foto_olah", 1.0),
            "audio_info": catat(
                "audio_info",
                "status=ok;durasi_ms=120000;laju=44100;kanal=2"),
            "audio_potong": catat("audio_potong", 1.0),
            "video_info": catat(
                "video_info",
                "status=ok;lebar=1920;tinggi=1080;"
                "durasi_ms=90000;rotasi=0"),
            "video_potong": catat("video_potong", 1.0),
            "video_ekspor_bingkai": catat(
                "video_ekspor_bingkai", 1.0),
            "kerja_latar": catat("kerja_latar", 1.0),
            "internet_ambil": catat("internet_ambil", "halo"),
            "internet_unduh": catat("internet_unduh", 1.0),
            "sensor_baca": catat(
                "sensor_baca",
                "status=ok;nilai_hidup=1;nilai0=10;nilai1=2;"
                "nilai2=3"),
            "lokasi_terakhir": catat(
                "lokasi_terakhir",
                "status=ok;lintang=-6.2;bujur=106.8;"
                "akurasi_m=5"),
            "bluetooth_status": catat("bluetooth_status",
                                      "status=ok;nyala=1"),
            "bluetooth_daftar": catat("bluetooth_daftar", ""),
            "minta_izin": catat("minta_izin", 1.0),
            "tulis_berkas": catat("tulis_berkas", 1.0),
            "baca_berkas": catat("baca_berkas", "isi"),
            "basis_data_jalankan": catat("basis_data_jalankan",
                                         1.0),
            "basis_data_tanya": catat("basis_data_tanya", "halo"),
        }
        sumber = (ROOT / "aplikasi" / "pla-media.nus").read_text(
            encoding="utf-8")
        self.vm = VM(compile_source(sumber), host)
        self.vm.call("utama")
        self.vm.call("gambar")

    def klik(self, label):
        for t in self.vm.globals["tombol"]:
            if t[4] == label:
                self.vm.call("klik_pada",
                             [t[0] + t[2] / 2, t[1] + t[3] / 2])
                self.vm.call("gambar")
                return
        self.fail(f"Tombol '{label}' tidak ditemukan, ada: "
                  f"{[t[4] for t in self.vm.globals['tombol']]}")

    def nama_panggilan(self):
        return [n for n, _ in self.panggilan]

    def test_kamera_sendiri_jepret_tutup(self):
        self.klik("Kamera PlaMedia")
        self.assertEqual(self.vm.globals["layar"], "kamera")
        self.assertIn("kamera_buka", self.nama_panggilan())
        label = [t[4] for t in self.vm.globals["tombol"]]
        self.assertIn("Jepret", label)
        self.assertIn("Tutup Kamera", label)
        self.vm.call("hasil_kamera",
                     ["pratinjau menyala, ketuk Jepret"])
        self.vm.call("gambar")
        self.assertIn("pratinjau menyala",
                      self.vm.globals["pesan"])
        self.klik("Jepret")
        self.assertIn("kamera_jepret", self.nama_panggilan())
        self.vm.call(
            "hasil_kamera",
            ["berhasil, foto tersimpan di Pictures/Pla "
             "nama pla-foto-1.jpg"])
        self.vm.call("gambar")
        self.assertIn("pla-foto-1.jpg", self.vm.globals["pesan"])
        self.klik("Tutup Kamera")
        self.assertIn("kamera_tutup", self.nama_panggilan())
        self.assertEqual(self.vm.globals["layar"], "awal")

    def test_editor_foto_interaksi(self):
        self.klik("Editor Foto")
        self.assertIn("pilih_berkas", self.nama_panggilan())
        self.vm.call("hasil_pilih", ["foto", "berhasil"])
        self.vm.call("gambar")
        self.assertEqual(self.vm.globals["layar"], "foto")
        self.assertIn("Foto terpilih", self.vm.globals["pesan"])
        self.assertIn("4000", self.vm.globals["pesan"])
        # kolom lebar/tinggi terdaftar untuk TalkBack
        indeks = [k[0] for k in self.kolom]
        self.assertIn(601, indeks)
        self.assertIn(602, indeks)
        self.vm.call("ubah_kolom", [601.0, 800.0])
        self.vm.call("ubah_kolom", [602.0, 600.0])
        self.vm.call("gambar")
        self.klik("Efek Sepia")
        self.assertIn("Sepia", self.vm.globals["pesan"])
        self.klik("Olah Foto Sekarang")
        olah = [a for n, a in self.panggilan
                if n == "foto_olah"]
        self.assertEqual(len(olah), 1)
        self.assertEqual(olah[0][2:], (800.0, 600.0, "sepia"))
        self.assertIn("hasil-foto.jpg",
                      self.vm.globals["pesan"])

    def test_editor_audio_interaksi(self):
        self.klik("Editor Audio")
        self.vm.call("hasil_pilih", ["audio", "berhasil"])
        self.vm.call("gambar")
        self.assertEqual(self.vm.globals["layar"], "audio")
        self.assertIn("120", self.vm.globals["pesan"])
        indeks = [k[0] for k in self.kolom]
        self.assertIn(603, indeks)
        self.assertIn(604, indeks)
        self.vm.call("ubah_kolom", [603.0, 5.0])
        self.vm.call("ubah_kolom", [604.0, 5.0])
        self.vm.call("gambar")
        self.klik("Potong Audio Sekarang")
        # selesai == mulai ditolak dengan pengumuman jelas
        self.assertNotIn("audio_potong", self.nama_panggilan())
        self.assertIn("lebih besar", self.vm.globals["pesan"])
        self.vm.call("ubah_kolom", [604.0, 20.0])
        self.vm.call("gambar")
        self.klik("Potong Audio Sekarang")
        potong = [a for n, a in self.panggilan
                  if n == "audio_potong"]
        self.assertEqual(potong[0][2:], (5000.0, 20000.0))
        self.assertIn("hasil-audio.m4a",
                      self.vm.globals["pesan"])

    def test_editor_video_interaksi(self):
        self.klik("Editor Video")
        self.vm.call("hasil_pilih", ["video", "berhasil"])
        self.vm.call("gambar")
        self.assertEqual(self.vm.globals["layar"], "video")
        self.assertIn("90", self.vm.globals["pesan"])
        indeks = [k[0] for k in self.kolom]
        self.assertIn(605, indeks)
        self.assertIn(606, indeks)
        self.vm.call("ubah_kolom", [605.0, 10.0])
        self.vm.call("ubah_kolom", [606.0, 40.0])
        self.vm.call("gambar")
        self.klik("Potong Video Sekarang")
        potong = [a for n, a in self.panggilan
                  if n == "video_potong"]
        self.assertEqual(potong[0][2:], (10000.0, 40000.0))
        self.assertIn("hasil-video.mp4",
                      self.vm.globals["pesan"])
        self.klik("Ekspor Bingkai Video")
        bingkai = [a for n, a in self.panggilan
                   if n == "video_ekspor_bingkai"]
        self.assertEqual(bingkai[0][2], 10000.0)
        self.assertIn("bingkai.jpg", self.vm.globals["pesan"])

    def test_kembali_ke_menu_dan_tombol_lain(self):
        self.klik("Editor Audio")
        self.vm.call("hasil_pilih", ["audio", "dibatalkan"])
        self.vm.call("gambar")
        self.assertIn("dibatalkan", self.vm.globals["pesan"])
        self.assertEqual(self.vm.call("kembali_layar"), 1)
        self.vm.call("gambar")
        self.assertEqual(self.vm.globals["layar"], "awal")
        self.assertEqual(self.vm.call("kembali_layar"), 0)
        self.klik("Sensor Hidup")
        self.assertIn("Sensor cahaya", self.vm.globals["pesan"])
        self.klik("Lokasi")
        self.assertIn("lintang", self.vm.globals["pesan"])


if __name__ == "__main__":
    unittest.main()
