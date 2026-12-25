"""Uji penulis DEX: encoding invoke 35c dan struktur dasar.

Regresi crash v2 di HP fisik: nibble A (jumlah argumen) dan G
(register kelima) pada unit pertama invoke tertukar, sehingga
verifier ART menolak kelas MainActivity saat dimuat dan aplikasi
crash begitu dibuka. Uji ini membaca kembali bytecode hasil
generator dan memastikan A/G benar untuk invoke 1..5 argumen.
"""

import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "alat"))
import buat_dex  # noqa: E402
import kemas_apk  # noqa: E402


def semua_unit_invoke(data):
    """Kumpulkan (opcode, A, G, regs) dari semua code_item di DEX."""
    hasil = []
    # Pindai map_list untuk code_item (jenis 0x2001).
    off_map = struct.unpack_from("<I", data, 52)[0]
    jumlah = struct.unpack_from("<I", data, off_map)[0]
    for i in range(jumlah):
        jenis, _pad, hitung, offset = struct.unpack_from(
            "<HHII", data, off_map + 4 + i * 12)
        if jenis != 0x2001:
            continue
        pos = offset
        for _ in range(hitung):
            while pos % 4:
                pos += 1
            _regs, _ins, _outs, _tries, _dbg, insns = struct.unpack_from(
                "<HHHHII", data, pos)
            unit = struct.unpack_from("<%dH" % insns, data, pos + 16)
            j = 0
            while j < len(unit):
                op = unit[j] & 0xFF
                if op in (0x6E, 0x6F, 0x70, 0x71):  # invoke-* 35c
                    a = (unit[j] >> 12) & 0xF
                    g = (unit[j] >> 8) & 0xF
                    regs = [unit[j + 2] & 0xF, (unit[j + 2] >> 4) & 0xF,
                            (unit[j + 2] >> 8) & 0xF,
                            (unit[j + 2] >> 12) & 0xF, g][:a]
                    hasil.append((op, a, g, regs))
                    j += 3
                elif op in (0x1A, 0x38, 0x39, 0x52, 0x59):
                    # const-string/if-eqz/if-nez 21c/21t, iget/iput 22c
                    j += 2
                else:
                    j += 1
            pos += 16 + insns * 2
    return hasil


# ---------- pemindai register DEX (temuan PlaBangun) ----------
# PendengarSentuh.onTouch dan PendengarIsi.onEditorAction
# memakai v0 (lokal belum terinisialisasi) sebagai penerima
# invoke, padahal register masuk ada di register terakhir
# (this di v1). ART menolak kelasnya (VerifyError); karena
# kegagalan FindClass ditelan runtime, pendengar sentuh dan
# aksi editor diam-diam tidak pernah terpasang. Pemindai ini
# (pola pla-bangun/alat/uji_dex_bangun.py) memeriksa SEMUA
# metode: register yang dibaca harus register masuk atau
# sudah ditulis instruksi sebelumnya.

_PANJANG_OP = {0x0A: 1, 0x0C: 1, 0x0E: 1, 0x0F: 1, 0x11: 1,
               0x12: 1, 0x1A: 2, 0x38: 2, 0x39: 2,
               0x52: 2, 0x59: 2,
               0x6E: 3, 0x6F: 3, 0x70: 3, 0x71: 3}
# opcode yang menulis register tujuan di byte tinggi unit 0
# (iget tujuannya nibble A, ditangani tersendiri).
_TULIS_OP = {0x0A, 0x0C, 0x12, 0x1A}


def _uleb(data, pos):
    hasil = 0
    geser = 0
    while True:
        b = data[pos]
        pos += 1
        hasil |= (b & 0x7F) << geser
        if not b & 0x80:
            return hasil, pos
        geser += 7


def _teks_dex(data, string_off, idx):
    off = struct.unpack_from("<I", data, string_off + idx * 4)[0]
    panjang, pos = _uleb(data, off)
    return data[pos:pos + panjang].decode("utf-8", "replace")


def periksa_register_dex(data, label):
    """Daftar masalah register belum terinisialisasi di DEX."""
    def u32(off):
        return struct.unpack_from("<I", data, off)[0]

    string_off = u32(0x3C)
    type_off = u32(0x44)
    method_off = u32(0x5C)
    class_size, class_off = u32(0x60), u32(0x64)

    def nama_jenis(idx):
        return _teks_dex(data, string_off, u32(type_off + idx * 4))

    masalah = []
    for ci in range(class_size):
        base = class_off + ci * 32
        class_idx = u32(base)
        data_off = u32(base + 24)
        if not data_off:
            continue
        pos = data_off
        n_static, pos = _uleb(data, pos)
        n_inst, pos = _uleb(data, pos)
        n_direct, pos = _uleb(data, pos)
        n_virtual, pos = _uleb(data, pos)
        for _ in range(n_static + n_inst):
            _, pos = _uleb(data, pos)
            _, pos = _uleb(data, pos)
        for kelompok in (n_direct, n_virtual):
            midx = 0
            for _ in range(kelompok):
                diff, pos = _uleb(data, pos)
                midx += diff
                _akses, pos = _uleb(data, pos)
                code_off, pos = _uleb(data, pos)
                if not code_off:
                    continue
                nama = _teks_dex(
                    data, string_off,
                    u32(method_off + midx * 8 + 4))
                regs, ins, _outs = struct.unpack_from(
                    "<HHH", data, code_off)
                insns_size = u32(code_off + 12)
                unit = struct.unpack_from(
                    "<%dH" % insns_size, data, code_off + 16)
                tertulis = set(range(regs - ins, regs))
                i = 0
                while i < insns_size:
                    op = unit[i] & 0xFF
                    panjang = _PANJANG_OP.get(op)
                    if panjang is None:
                        masalah.append(
                            "%s %s.%s: opcode tak dikenal 0x%02x"
                            % (label, nama_jenis(class_idx),
                               nama, op))
                        break
                    if 0x6E <= op <= 0x71:  # invoke 35c
                        jumlah = (unit[i] >> 12) & 0xF
                        nib = [unit[i + 2] & 0xF,
                               (unit[i + 2] >> 4) & 0xF,
                               (unit[i + 2] >> 8) & 0xF,
                               (unit[i + 2] >> 12) & 0xF,
                               (unit[i] >> 8) & 0xF]
                        dipakai = nib[:jumlah]
                    elif op in (0x0F, 0x11, 0x38, 0x39):
                        # return/if-*: register di byte tinggi
                        dipakai = [(unit[i] >> 8) & 0xFF]
                    elif op == 0x59:  # iput: nilai A, objek B
                        dipakai = [(unit[i] >> 8) & 0xF,
                                   (unit[i] >> 12) & 0xF]
                    elif op == 0x52:  # iget: objek B dibaca
                        dipakai = [(unit[i] >> 12) & 0xF]
                    else:
                        dipakai = []
                    for r in dipakai:
                        if r not in tertulis:
                            masalah.append(
                                "%s %s.%s: memakai v%d belum "
                                "terinisialisasi (registers=%d "
                                "ins=%d masuk=%s)"
                                % (label, nama_jenis(class_idx),
                                   nama, r, regs, ins,
                                   sorted(range(regs - ins, regs))))
                    if op in _TULIS_OP:
                        # const/4 tujuannya nibble A; yang lain
                        # (move-result*/const-string) byte tinggi.
                        if op == 0x12:
                            tertulis.add((unit[i] >> 8) & 0xF)
                        else:
                            tertulis.add((unit[i] >> 8) & 0xFF)
                    elif op == 0x52:  # iget menulis nibble A
                        tertulis.add((unit[i] >> 8) & 0xF)
                    i += panjang
    return masalah


class TestDex(unittest.TestCase):
    def test_invoke_35c_a_dan_g_benar(self):
        data = buat_dex.buat_dex_nusantara()
        invokes = semua_unit_invoke(data)
        self.assertGreater(len(invokes), 10)
        # Invoke memakai register 0..A-1 berurutan, kecuali
        # onBackPressed persis acuan Java (this di v1, hasil
        # di v0), afterTextChanged PendengarTeks (this v2,
        # slot hasil iget di v0, editable v3), onTouch
        # PendengarSentuh {v1,v2,v3} dan onEditorAction
        # PendengarIsi {v1,v2,v3,v4} (register masuk di
        # terakhir, v0 lokal hasil — temuan PlaBangun), dan
        # onKeyDown/onKeyUp persis acuan javac+d8 v34
        # (native {v2,v3,v0}/{v1,v2,v0}, super {v2,v3,v4}/
        # {v1,v2,v3}).
        for op, a, g, regs in invokes:
            # PendengarKamera/SesiKamera (v4): this v2, kode
            # lokal v0, perangkat/sesi v3, nol/galat v1/v4.
            self.assertIn(regs, (list(range(a)), [1], [2, 0, 3],
                                 [2, 0, 3, 1], [2, 0, 3, 4],
                                 [2, 3, 0], [2, 3, 4],
                                 [1, 2], [1, 2, 0], [1, 2, 3],
                                 [1, 2, 3, 4]),
                          "invoke op=%#x A=%d G=%d regs=%s"
                          % (op, a, g, regs))
        # Ada invoke 1, 2, 3, 4, dan 5 argumen.
        self.assertEqual(sorted({a for _op, a, _g, _r in invokes}),
                         [1, 2, 3, 4, 5])

    def test_register_semua_terinisialisasi(self):
        # Regresi temuan PlaBangun: onTouch/onEditorAction
        # memakai v0 belum terinisialisasi sebagai penerima
        # invoke. Kedua paket harus bersih dari pemindai.
        for paket in ("id.pla.equalizer", "id.pla.media"):
            data = buat_dex.buat_dex_nusantara(paket)
            self.assertEqual(periksa_register_dex(data, paket), [])

    def test_pemindai_menangkap_pola_lama(self):
        # Pola buruk lama (registers=4, ins=3, penerima v0)
        # wajib ditandai pemindai, menyebut metodenya.
        dex = buat_dex.PembangunDex()
        kelas = dex.tambah_kelas(
            "Luji/Buruk;", buat_dex.DESK_OBJECT,
            buat_dex.AKSES_PUBLIK,
            antarmuka=[buat_dex.DESK_ON_TOUCH])
        kelas.tambah_metode(
            "onTouch", "Z",
            [buat_dex.DESK_VIEW, buat_dex.DESK_MOTION],
            buat_dex.AKSES_PUBLIK,
            kode=buat_dex.Kode(registers=4, ins=3, outs=3,
                               instruksi=[
                ("invoke-virtual",
                 ("Luji/Buruk;", "nativeSentuh", "Z",
                  (buat_dex.DESK_VIEW, buat_dex.DESK_MOTION)),
                 [0, 1, 2]),
                ("move-result", 3),
                ("return", 3),
            ]))
        masalah = periksa_register_dex(dex.bangun(), "uji")
        self.assertEqual(len(masalah), 1, masalah)
        self.assertIn("onTouch", masalah[0])
        self.assertIn("v0", masalah[0])

    def test_konstruktor_induk_invoke_direct(self):
        # Regresi crash v3: konstruktor induk ditulis invoke-super,
        # padahal acuan javac+d8 memakai invoke-direct untuk <init>;
        # verifier ART menolak invoke-super ke konstruktor.
        data = buat_dex.buat_dex_nusantara()
        invokes = semua_unit_invoke(data)
        # 17 kelas (v4: lima pendengar kamera ditambah;
        # v3.1: PendengarSensor ditambah;
        # v37: LayananTangkap/PendengarProyeksi/
        # PenyediaVolume dilepas bersama DSP Murni), semuanya konstruktor induk
        # (invoke-direct 1 argumen). PlaView/PlaAkses virtual v6
        # sudah dibuang di v7 (tidak dijelajahi TalkBack di HP
        # pengguna); penggantinya PendengarKlik/PendengarIsi/
        # PendengarSinkron untuk Button/TextView asli.
        direct = [x for x in invokes if x[0] == 0x70]
        self.assertEqual(len(direct), 17)
        self.assertEqual(
            sorted((a, tuple(regs)) for _op, a, _g, regs in direct),
            [(1, (0,))] * 17)

    def test_kepala_dan_kelas(self):
        data = buat_dex.buat_dex_nusantara()
        self.assertEqual(data[:8], b"dex\n035\x00")
        self.assertEqual(struct.unpack_from("<I", data, 32)[0], len(data))
        for nama in (b"Lid/pla/equalizer/MainActivity;",
                     b"Lid/pla/equalizer/LayananEq;",
                     b"nativeEqLayananMulai",
                     b"nativeEqLayananHancur",
                     b"Lid/pla/equalizer/PendengarSentuh;",
                     b"Lid/pla/equalizer/PendengarPermukaan;",
                     b"Lid/pla/equalizer/PendengarKlik;",
                     b"Lid/pla/equalizer/PendengarSinkron;",
                     b"Lid/pla/equalizer/PendengarTunda;",
                     b"onRequestPermissionsResult",
                     b"nativeHasilIzinRekam",
                     b"onBackPressed",
                     b"nativeKembali",
                     b"Landroid/view/KeyEvent;",
                     b"nativeTunda",
                     b"Landroid/view/View$OnClickListener;",
                     b"onClick",
                     b"nativeKlik",
                     b"nativeSinkron",
                     b"Lid/pla/equalizer/PenerimaAksi;",
                     b"Landroid/content/BroadcastReceiver;",
                     b"onReceive",
                     b"nativeAksiNotifikasi"):
            self.assertIn(nama, data)
        # Pohon virtual v6 dan kelas DSP v37 tidak boleh kembali.
        for nama in (b"PlaView", b"PlaAkses",
                     b"AccessibilityNodeProvider",
                     b"LayananTangkap", b"PendengarProyeksi",
                     b"PenyediaVolume", b"MediaProjection",
                     b"nativeTombolVolume"):
            self.assertNotIn(nama, data)
        # Kolom EditText asli: Selesai/Enter (PendengarIsi),
        # ketikan real time TextWatcher (PendengarTeks, v24),
        # dan fokus hilang (PendengarFokus, v24).
        for nama in (b"PendengarIsi",
                     b"Landroid/widget/TextView;",
                     b"onEditorAction", b"nativeIsi",
                     b"Lid/pla/equalizer/PendengarTeks;",
                     b"Landroid/text/TextWatcher;",
                     b"beforeTextChanged", b"onTextChanged",
                     b"afterTextChanged", b"nativeTeks",
                     b"Landroid/text/Editable;",
                     b"Lid/pla/equalizer/PendengarFokus;",
                     b"Landroid/view/View$OnFocusChangeListener;",
                     b"onFocusChange", b"nativeFokus",
                     b"Lid/pla/equalizer/PendengarSensor;",
                     b"Landroid/hardware/SensorEventListener;",
                     b"onSensorChanged", b"onAccuracyChanged",
                     b"nativeSensor"):
            self.assertIn(nama, data)


class TestManifestPanelEfek(unittest.TestCase):
    def test_intent_filter_panel_efek_pemutar(self):
        # Pemutar musik menawarkan equalizer lewat intent
        # resmi DISPLAY_AUDIO_EFFECT_CONTROL_PANEL + DEFAULT.
        manifest = kemas_apk.buat_manifest(
            jalur_tangkap=True, version_code=31,
            version_name="31.0", ikon=True)
        for teks in (
                "android.media.action."
                "DISPLAY_AUDIO_EFFECT_CONTROL_PANEL",
                "android.intent.category.DEFAULT",
                "android.intent.action.MAIN",
                "android.intent.category.LAUNCHER",
                "id.pla.equalizer.MainActivity",
                "id.pla.equalizer.PenerimaAksi",
                "PlaEqualizer"):
            self.assertIn(teks.encode("utf-8"), manifest)


class TestManifestJalurHpDanPlaMedia(unittest.TestCase):
    def test_izin_dan_fitur_v3(self):
        for jalur in (False, True):
            manifest = kemas_apk.buat_manifest(jalur_tangkap=jalur)
            for teks in (
                    "android.permission.CAMERA",
                    "android.permission.ACCESS_FINE_LOCATION",
                    "android.permission.ACCESS_COARSE_LOCATION",
                    "android.permission.BLUETOOTH",
                    "android.permission.BLUETOOTH_CONNECT",
                    "android.permission.INTERNET",
                    "android.permission.ACCESS_NETWORK_STATE",
                    "android.hardware.camera",
                    "android.hardware.bluetooth",
                    "android.hardware.sensor.accelerometer",
                    "android.hardware.sensor.light",
                    "android.hardware.sensor.compass"):
                self.assertIn(teks.encode("utf-8"), manifest, teks)
            # kerja_latar adalah notifikasi biasa, bukan
            # foreground service: izin ini tidak dideklarasikan.
            self.assertNotIn(
                b"FOREGROUND_SERVICE_DATA_SYNC", manifest)

    def test_package_label_plamedia(self):
        manifest = kemas_apk.buat_manifest(
            jalur_tangkap=True, package="id.pla.media",
            label="PlaMedia", ikon=True)
        for teks in ("id.pla.media",
                     "id.pla.media.MainActivity",
                     "id.pla.media.LayananEq",
                     "id.pla.media.PenerimaAksi",
                     "PlaMedia"):
            self.assertIn(teks.encode("utf-8"), manifest, teks)
        # PlaMedia tidak menawarkan diri sebagai panel efek
        # suara pemutar; itu khusus PlaEqualizer.
        self.assertNotIn(b"DISPLAY_AUDIO_EFFECT_CONTROL_PANEL",
                         manifest)
        self.assertNotIn(b"id.pla.equalizer.MainActivity", manifest)
        # Bawaan tetap PlaEqualizer.
        bawaan = kemas_apk.buat_manifest(jalur_tangkap=True)
        self.assertIn(b"id.pla.equalizer.MainActivity", bawaan)
        self.assertIn(b"PlaEqualizer", bawaan)
        self.assertIn(b"DISPLAY_AUDIO_EFFECT_CONTROL_PANEL", bawaan)


class TestDexPlaMedia(unittest.TestCase):
    def test_kelas_kamera_sendiri_kedua_paket(self):
        # PlaMedia v4: pendengar Camera2/ImageReader/
        # TextureView buatan kita ada di kedua paket dan
        # bersih dari pemindai register (temuan PlaBangun).
        for paket in ("id.pla.media", "id.pla.equalizer"):
            data = buat_dex.buat_dex_nusantara(paket)
            jalur = "L" + paket.replace(".", "/") + "/"
            for kelas in ("PendengarKamera;",
                          "PendengarSesiKamera;",
                          "PendengarGambarKamera;",
                          "PendengarTangkapKamera;",
                          "PendengarPratinjauKamera;"):
                self.assertIn((jalur + kelas).encode(), data,
                              kelas)
            self.assertEqual(
                periksa_register_dex(data, paket), [])

    def test_package_media_terpisah(self):
        media = buat_dex.buat_dex_nusantara("id.pla.media")
        self.assertIn(b"Lid/pla/media/MainActivity;", media)
        self.assertNotIn(b"Lid/pla/equalizer/MainActivity;", media)
        # Sesudah media, bawaan equalizer kembali benar.
        eq = buat_dex.buat_dex_nusantara()
        self.assertIn(b"Lid/pla/equalizer/MainActivity;", eq)
        self.assertNotIn(b"Lid/pla/media/MainActivity;", eq)


if __name__ == "__main__":
    unittest.main()
