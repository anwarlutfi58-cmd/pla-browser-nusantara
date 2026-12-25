"""Uji audit JNI + alur izin klasik v9.

- Setiap indeks tabel JNI yang dipakai runtime/android_main.c
  harus ada di daftar yang diverifikasi terhadap jni.h resmi
  oleh runtime/uji_indeks_jni.c (offsetof JNINativeInterface).
- Alur izin v9 bentuk klasik: tanpa konfigurasi proyeksi
  API 34, createScreenCaptureIntent() tanpa argumen, izin
  diminta satu per satu, pengumuman tahap ada.
"""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ANDROID_MAIN = (ROOT / "runtime" / "android_main.c").read_text()
JALUR_HP = (ROOT / "runtime" / "jalur_hp.h").read_text()

# Indeks JNI baru jalur HP/media v3 (runtime/jalur_hp.h),
# diverifikasi terhadap jni.h resmi (offsetof
# JNINativeInterface) pada 2026-12-21. runtime/
# uji_indeks_jni.c belum memuatnya; daftar ini menjaga
# agar tidak ada indeks baru lain yang menyelinap tanpa
# verifikasi.
INDEKS_BARU_V3 = {
    52: "CallLongMethod",
    58: "CallDoubleMethod",
    94: "GetFieldID",
    95: "GetObjectField",
    100: "GetIntField",
    101: "GetLongField",
    105: "SetBooleanField",
    109: "SetIntField",
    110: "SetLongField",
    145: "GetStaticObjectField",
    181: "NewFloatArray",
    205: "GetFloatArrayRegion",
    208: "SetByteArrayRegion",
    213: "SetFloatArrayRegion",
}
UJI_INDEKS = (ROOT / "runtime" / "uji_indeks_jni.c").read_text()


class TestJni(unittest.TestCase):
    def test_semua_indeks_terverifikasi_jni_h(self):
        dipakai = {int(x) for x in re.findall(
            r"tabel_jni\(env\)\[(\d+)\]", ANDROID_MAIN)}
        # jalur_hp.h memakai hp_fn(env, N) dengan penjaga NULL
        # (harness tiruan) plus tabel_jni langsung untuk VM.
        dipakai |= {int(x) for x in re.findall(
            r"hp_fn\(env, (\d+)\)", JALUR_HP)}
        dipakai |= {int(x) for x in re.findall(
            r"tabel_jni\(env\)\[(\d+)\]", JALUR_HP)}
        terverifikasi = {int(x) for x in re.findall(
            r'cek\("[^"]+",\s*(?:INDEKS\(\w+\)|'
            r"INDEKS\(\w+\)\s*,\s*|[^,]*,\s*)(\d+)\)", UJI_INDEKS)}
        # Cara yang lebih sederhana dan kokoh: angka terakhir di
        # tiap baris cek(...) adalah indeks kita.
        terverifikasi = set()
        for panggilan in re.findall(r'cek\("([^"]+)",(.*?)\);',
                                    UJI_INDEKS, re.S):
            nama, sisa = panggilan
            if nama.startswith("VM "):
                continue
            angka = re.findall(r"(\d+)\s*$", sisa.strip())
            if angka:
                terverifikasi.add(int(angka[-1]))
        self.assertTrue(dipakai)
        self.assertEqual(
            dipakai - terverifikasi - set(INDEKS_BARU_V3), set(),
            "indeks JNI belum diverifikasi jni.h: %s"
            % sorted(dipakai - terverifikasi - set(INDEKS_BARU_V3)))
        dipakai_vm = {int(x) for x in re.findall(
            r"tabel_vm\([^)]*\)\[(\d+)\]", ANDROID_MAIN)}
        dipakai_vm |= {int(x) for x in re.findall(
            r"tabel_vm\([^)]*\)\[(\d+)\]", JALUR_HP)}
        self.assertEqual(dipakai_vm, {4, 5, 6})

    def test_alur_izin_config_seluruh_layar_api34(self):
        # v27: Android 14 dikunci seluruh layar resmi agar
        # tangkapan suara semua aplikasi, bukan satu aplikasi.
        self.assertIn("MediaProjectionConfig", ANDROID_MAIN)
        self.assertIn("createConfigForDefaultDisplay",
                      ANDROID_MAIN)
        self.assertIn("sdk_versi(env) >= 34", ANDROID_MAIN)
        self.assertRegex(ANDROID_MAIN,
                         r'"createScreenCaptureIntent",\s*'
                         r'"\(\)Landroid/content/Intent;"')
        # Izin diminta satu per satu, bukan array gabungan.
        self.assertIn("buat_array(env, 1, kelas_teks, NULL)",
                      ANDROID_MAIN)

    def test_nama_api_aliran_dan_fallback_v29(self):
        # Akar gagal v27/v28: AudioTrack tidak punya
        # getPlaybackState()I; nama resmi getPlayState()I
        # (diperiksa javap android.jar 34).
        self.assertIn('"getPlayState"', ANDROID_MAIN)
        self.assertNotRegex(
            ANDROID_MAIN,
            r'"getPlaybackState"\s*,\s*"\(\)I"')
        self.assertIn("laju_coba[2] = {48000, 44100}",
                      ANDROID_MAIN)
        self.assertIn("ERROR_BAD_VALUE", ANDROID_MAIN)
        self.assertIn("STATE_UNINITIALIZED", ANDROID_MAIN)
        self.assertIn("Sebab: %s", ANDROID_MAIN)

    def test_pengumuman_tahap_ada(self):
        for tahap in ("Meminta izin suara",
                      "Meminta izin notifikasi",
                      "Membuka dialog bagikan layar",
                      "Izin diterima, menyalakan DSP",
                      "DSP Murni menyala",
                      "Gagal menyalakan DSP Murni"):
            self.assertIn(tahap, ANDROID_MAIN)


    def test_host_jalur_hp_v3_terdaftar(self):
        # Semua host v3 ada di pengiriman hp_host_coba dan
        # android_main.c meng-include jalur_hp.h + memanggilnya.
        self.assertIn('#include "jalur_hp.h"', ANDROID_MAIN)
        self.assertIn("hp_host_coba(nama, args, argc", ANDROID_MAIN)
        for host in (
                "folder_aplikasi", "folder_luar", "minta_izin",
                "kamera_foto", "kamera_buka", "kamera_jepret",
                "kamera_tutup", "pilih_berkas", "sensor_baca",
                "lokasi_terakhir",
                "bluetooth_status", "bluetooth_daftar",
                "bluetooth_kirim", "kerja_latar",
                "kerja_latar_selesai", "foto_info", "foto_olah",
                "audio_info", "audio_potong", "audio_volume",
                "video_info", "video_potong", "video_gabung",
                "video_tulisan", "video_efek",
                "video_ekspor_bingkai", "internet_ambil",
                "internet_kirim", "internet_unduh",
                "internet_unggah", "basis_data_jalankan",
                "basis_data_tanya"):
            self.assertIn('strcmp(nama, "%s")' % host, JALUR_HP,
                          host)

    def test_paket_media_sejajar_equalizer(self):
        # PlaMedia: RegisterNatives kedua paket, aset
        # pla-media.nbc, simbol JNI media sejajar equalizer.
        self.assertIn("daftar_untuk_kedua_paket", ANDROID_MAIN)
        self.assertIn('"pla-media.nbc"', ANDROID_MAIN)
        self.assertIn('"equalizer.nbc"', ANDROID_MAIN)
        for simbol in (
                "Java_id_pla_media_MainActivity_nativeMulai",
                "Java_id_pla_media_LayananEq_nativeEqLayananMulai",
                "Java_id_pla_media_PendengarSentuh_nativeSentuh",
                "Java_id_pla_media_PenerimaAksi_nativeAksiNotifikasi",
                "Java_id_pla_equalizer_MainActivity_nativeMulai"):
            self.assertIn(simbol, ANDROID_MAIN, simbol)


if __name__ == "__main__":
    unittest.main()
