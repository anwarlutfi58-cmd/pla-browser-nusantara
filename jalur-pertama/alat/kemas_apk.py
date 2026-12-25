#!/usr/bin/env python3
"""Pengemas APK Nusantara — dibuat dari nol.

Tanpa Java, tanpa XML teks, tanpa aapt2/Gradle/apksigner saat membangun.
Yang dibuat sendiri di berkas ini:
  - AndroidManifest.xml BINER (format AXML) dari generator di bawah
  - classes.dex kosong (header dex valid, tanpa kelas)
  - penulisan ZIP dengan penyelarasan (zipalign sendiri)
  - tanda tangan APK Signature Scheme v2 (RSA PKCS#1 v1.5 SHA-256)
  - tanda tangan v1 JAR/PKCS#7 (agar bisa dipasang di Android 5-6)

OpenSSL hanya dipakai di luar berkas ini untuk membuat kunci dan
sertifikat (lihat bangun_apk.sh). Di sini hanya pustaka standar Python.

Contoh:
  python3 kemas_apk.py --so-arm64 libnusantara-arm64.so \
      --so-armv7 libnusantara-armv7.so \
      --nbc equalizer.nbc --nus equalizer.nus \
      --kunci kunci/kunci.pem --sertifikat kunci/sertifikat.pem \
      --out EqualizerNusantara.apk
"""

import argparse
import base64
import hashlib
import struct
import sys
import zlib

# ---------------------------------------------------------------- AXML

NS_ANDROID = "http://schemas.android.com/apk/res/android"

# ID sumber daya atribut android: dari public-final.xml platform android-34.
ID_ATRIBUT = {
    "label": 0x01010001,
    "icon": 0x01010002,
    "name": 0x01010003,
    "exported": 0x01010010,
    "configChanges": 0x0101001F,
    "value": 0x01010024,
    "minSdkVersion": 0x0101020C,
    "versionCode": 0x0101021B,
    "versionName": 0x0101021C,
    "targetSdkVersion": 0x01010270,
    "extractNativeLibs": 0x010104EA,
    "foregroundServiceType": 0x01010599,
    "allowAudioPlaybackCapture": 0x01010601,
    "required": 0x0101028E,
    # Mode toko (PlaUjiToko/PLA Store Nusantara): diverifikasi
    # dari android.R$attr android-34 (javap -constants).
    "allowBackup": 0x01010280,
    "usesCleartextTraffic": 0x010104EC,
}

# Jenis nilai Res_value
TYPE_REFERENCE = 0x01
TYPE_STRING = 0x03
TYPE_INT_DEC = 0x10
TYPE_INT_HEX = 0x11
TYPE_BOOLEAN = 0x12

# configChanges: orientation | screenSize | keyboardHidden
CONFIG_CHANGES = 0x0080 | 0x0400 | 0x0020


class KolamTeks:
    """String pool AXML UTF-8."""

    def __init__(self):
        self.daftar = []
        self.indeks = {}

    def tambah(self, teks):
        if teks not in self.indeks:
            self.indeks[teks] = len(self.daftar)
            self.daftar.append(teks)
        return self.indeks[teks]

    @staticmethod
    def _panjang(n):
        # Panjang di AXML UTF-8: 1 byte bila < 0x80, selain itu 2 byte.
        if n < 0x80:
            return bytes([n])
        return bytes([0x80 | (n >> 8), n & 0xFF])

    def bangun(self):
        data = bytearray()
        offset = []
        for teks in self.daftar:
            offset.append(len(data))
            utf8 = teks.encode("utf-8")
            utf16_len = len(teks.encode("utf-16-le")) // 2
            data += self._panjang(utf16_len)
            data += self._panjang(len(utf8))
            data += utf8
            data += b"\x00"
        while len(data) % 4:
            data += b"\x00"
        header_size = 28
        strings_start = header_size + 4 * len(self.daftar)
        ukuran = strings_start + len(data)
        kepala = struct.pack(
            "<HHIIIIII",
            0x0001,          # RES_STRING_POOL_TYPE
            header_size,
            ukuran,
            len(self.daftar),  # stringCount
            0,               # styleCount
            0x100,           # flags: UTF-8
            strings_start,
            0,               # stylesStart
        )
        return kepala + b"".join(struct.pack("<I", o) for o in offset) + bytes(data)


class ManifestBiner:
    def __init__(self):
        self.kolam = KolamTeks()
        # Nama atribut android harus di awal kolam agar peta sumber daya
        # (resource map) memetakan indeks kolam -> ID atribut.
        self.nama_atribut = list(ID_ATRIBUT.keys())
        for nama in self.nama_atribut:
            self.kolam.tambah(nama)
        self.badan = bytearray()
        self.baris = 1

    def _idx(self, teks):
        return self.kolam.tambah(teks)

    def mulai_namespace(self):
        self.badan += struct.pack(
            "<HHIIiII",
            0x0100, 16, 24, self.baris, -1,
            self._idx("android"), self._idx(NS_ANDROID),
        )

    def akhir_namespace(self):
        self.badan += struct.pack(
            "<HHIIiII",
            0x0101, 16, 24, self.baris, -1,
            self._idx("android"), self._idx(NS_ANDROID),
        )

    def mulai_elemen(self, nama, atribut):
        """atribut: daftar (nama, jenis, nilai, pakai_ns_android)."""
        ukuran = 36 + 20 * len(atribut)
        self.badan += struct.pack(
            "<HHIIiiIHHHHHH",
            0x0102, 16, ukuran, self.baris, -1,
            -1,                       # namespace elemen
            self._idx(nama),
            20,                       # attributeStart
            20,                       # attributeSize
            len(atribut),
            0, 0, 0,                  # id/class/style index
        )
        for nama_attr, jenis, nilai, pakai_ns in atribut:
            ns = self._idx(NS_ANDROID) if pakai_ns else -1
            if jenis == TYPE_STRING:
                raw = self._idx(nilai)
                data = raw
            elif jenis == TYPE_BOOLEAN:
                raw = -1
                data = 0xFFFFFFFF if nilai else 0
            else:
                raw = -1
                data = nilai & 0xFFFFFFFF
            self.badan += struct.pack(
                "<iIiHBBI",
                ns, self._idx(nama_attr), raw, 8, 0, jenis, data,
            )
        self.baris += 1

    def akhir_elemen(self, nama):
        self.badan += struct.pack(
            "<HHIIiiI",
            0x0103, 16, 24, self.baris, -1, -1, self._idx(nama),
        )
        self.baris += 1

    def bangun(self):
        # Bangun badan dulu supaya kolam teks lengkap, baru rakit berkas.
        badan = bytes(self.badan)
        kolam = self.kolam.bangun()
        peta = struct.pack("<HHI", 0x0180, 8, 8 + 4 * len(self.nama_atribut))
        peta += b"".join(
            struct.pack("<I", ID_ATRIBUT[nama]) for nama in self.nama_atribut
        )
        total = 8 + len(kolam) + len(peta) + len(badan)
        kepala = struct.pack("<HHI", 0x0003, 8, total)
        return kepala + kolam + peta + badan


# Paket katalog PLA yang perlu dilihat toko (lapis kedua di
# samping QUERY_ALL_PACKAGES, sama seperti PLA Store sekarang).
PAKET_KATALOG_TOKO = [
    "id.pla.store", "com.pla.manajer", "com.pla.game",
    "com.pla.player", "com.pla.voice", "com.pla.tts",
    "id.pla.installer", "com.pla.roomplayer",
    "com.pla.smartvision", "com.pla.humantap",
    "com.lutfi.nusantaraai",
]


def buat_manifest(jalur_tangkap=False, version_code=1, version_name="1.0",
                  ikon=False, package="id.pla.equalizer",
                  label="PlaEqualizer", mode_toko=False, mode_browser=False):
    """Manifest biner. Bawaan: NativeActivity (jalur DynamicsProcessing).
    jalur_tangkap=True: MainActivity + LayananTangkap hasil generator
    DEX sendiri (alat/buat_dex.py) untuk DSP murni tangkap suara;
    izin dan foregroundServiceType mediaProjection ditambahkan,
    minSdk naik ke 29 (AudioPlaybackCapture, Android 10+).
    package/label menggeneralisasi APK kedua (PlaMedia:
    package id.pla.media, label PlaMedia) tanpa mengubah
    bawaan PlaEqualizer; nama activity/service/receiver
    mengikuti package. Panel efek suara pemutar hanya
    ditawarkan paket equalizer."""
    m = ManifestBiner()
    m.mulai_namespace()
    m.mulai_elemen("manifest", [
        ("package", TYPE_STRING, package, False),
        ("versionCode", TYPE_INT_DEC, version_code, True),
        ("versionName", TYPE_STRING, version_name, True),
    ])
    m.mulai_elemen("uses-sdk", [
        ("minSdkVersion", TYPE_INT_DEC,
         24 if (mode_toko or mode_browser) else 29 if jalur_tangkap else 21, True),
        ("targetSdkVersion", TYPE_INT_DEC, 34, True),
    ])
    m.akhir_elemen("uses-sdk")
    if mode_toko:
        # Izin minimal toko, sama seperti PLA Store sekarang:
        # tanpa kamera/lokasi/Bluetooth/mikrofon generik.
        izin_toko = [
            "android.permission.INTERNET",
            "android.permission.REQUEST_INSTALL_PACKAGES",
            "android.permission.REQUEST_DELETE_PACKAGES",
            "android.permission.UPDATE_PACKAGES_WITHOUT_USER_ACTION",
            "android.permission.POST_NOTIFICATIONS",
            "android.permission.QUERY_ALL_PACKAGES",
            # Jadwalkan ulang pemeriksaan latar sesudah HP hidup.
            "android.permission.RECEIVE_BOOT_COMPLETED",
        ]
        for nama_izin in izin_toko:
            m.mulai_elemen("uses-permission", [
                ("name", TYPE_STRING, nama_izin, True),
            ])
            m.akhir_elemen("uses-permission")
        m.mulai_elemen("queries", [])
        for paket_katalog in PAKET_KATALOG_TOKO:
            m.mulai_elemen("package", [
                ("name", TYPE_STRING, paket_katalog, True),
            ])
            m.akhir_elemen("package")
        m.akhir_elemen("queries")
    if mode_browser:
        # Browser: hanya internet. Tanpa kamera/lokasi/
        # Bluetooth/mikrofon/instal.
        for nama_izin in ["android.permission.INTERNET",
                          "android.permission.ACCESS_NETWORK_STATE"]:
            m.mulai_elemen("uses-permission", [
                ("name", TYPE_STRING, nama_izin, True),
            ])
            m.akhir_elemen("uses-permission")
    izin = [] if (mode_toko or mode_browser) else [
        "android.permission.MODIFY_AUDIO_SETTINGS",
        # Jalur HP/media/internet Nusantara v3 (runtime/
        # jalur_hp.h). Izin runtime (kamera/lokasi/bluetooth/
        # mikrofon/notifikasi) tidak otomatis diberikan;
        # aplikasi memintanya lewat host minta_izin().
        "android.permission.CAMERA",
        "android.permission.ACCESS_FINE_LOCATION",
        "android.permission.ACCESS_COARSE_LOCATION",
        # BLUETOOTH lama tanpa maxSdkVersion: generator
        # manifest ini belum mendukung atribut itu, jadi
        # sesuai keputusan v3 dipakai BLUETOOTH saja
        # (di Android 12+ izin runtime-nya BLUETOOTH_CONNECT).
        "android.permission.BLUETOOTH",
        "android.permission.BLUETOOTH_CONNECT",
        "android.permission.INTERNET",
        "android.permission.ACCESS_NETWORK_STATE",
    ]
    if jalur_tangkap:
        izin += [
            "android.permission.RECORD_AUDIO",
            "android.permission.FOREGROUND_SERVICE",
            # Wajib Android 14+ untuk tipe mediaProjection.
            # Wajib Android 14+ untuk tipe mediaPlayback (layanan
            # latar mode Seketika agar efek tidak mati saat aplikasi
            # ditutup dari recents).
            "android.permission.FOREGROUND_SERVICE_MEDIA_PLAYBACK",
            "android.permission.POST_NOTIFICATIONS",
        ]
    for nama_izin in izin:
        m.mulai_elemen("uses-permission", [
            ("name", TYPE_STRING, nama_izin, True),
        ])
        m.akhir_elemen("uses-permission")
    # Fitur perangkat jalur HP v3: semuanya required=false
    # agar aplikasi tetap bisa dipasang di HP tanpa
    # kamera/sensor/bluetooth itu.
    fitur = [] if (mode_toko or mode_browser) else [
        "android.hardware.camera",
        "android.hardware.bluetooth",
        "android.hardware.sensor.accelerometer",
        "android.hardware.sensor.light",
        "android.hardware.sensor.compass",
    ]
    if jalur_tangkap:
        # RECORD_AUDIO menyiratkan fitur mikrofon; tangkap suara
        # pemutar lain tidak butuh mikrofon fisik.
        fitur.append("android.hardware.microphone")
    for nama_fitur in fitur:
        m.mulai_elemen("uses-feature", [
            ("name", TYPE_STRING, nama_fitur, True),
            ("required", TYPE_BOOLEAN, False, True),
        ])
        m.akhir_elemen("uses-feature")
    atribut_aplikasi = [
        ("label", TYPE_STRING, label, True),
        ("extractNativeLibs", TYPE_BOOLEAN, True, True),
    ]
    if mode_toko or mode_browser:
        # Toko memegang izin instal: data tidak ikut cadangan
        # awan, lalu lintas teks jernih dimatikan (sama seperti
        # upgrade keamanan PLA Store 14 Des 2026).
        atribut_aplikasi += [
            ("allowBackup", TYPE_BOOLEAN, False, True),
            ("usesCleartextTraffic", TYPE_BOOLEAN, False, True),
        ]
    if ikon:
        atribut_aplikasi.append(
            ("icon", TYPE_REFERENCE, 0x7F010000, True))
    m.mulai_elemen("application", atribut_aplikasi)
    m.mulai_elemen("activity", [
        ("name", TYPE_STRING,
         package + ".MainActivity" if (jalur_tangkap or mode_toko or mode_browser)
         else "android.app.NativeActivity", True),
        ("label", TYPE_STRING, label, True),
        ("exported", TYPE_BOOLEAN, True, True),
        ("configChanges", TYPE_INT_HEX, CONFIG_CHANGES, True),
    ])
    if not jalur_tangkap and not mode_toko and not mode_browser:
        # Jalur tangkap memuat pustaka lewat System.loadLibrary di
        # <clinit> kelas DEX, bukan meta-data NativeActivity.
        m.mulai_elemen("meta-data", [
            ("name", TYPE_STRING, "android.app.lib_name", True),
            ("value", TYPE_STRING, "nusantara", True),
        ])
        m.akhir_elemen("meta-data")
    m.mulai_elemen("intent-filter", [])
    m.mulai_elemen("action", [
        ("name", TYPE_STRING, "android.intent.action.MAIN", True),
    ])
    m.akhir_elemen("action")
    m.mulai_elemen("category", [
        ("name", TYPE_STRING, "android.intent.category.LAUNCHER", True),
    ])
    m.akhir_elemen("category")
    m.akhir_elemen("intent-filter")
    if mode_browser:
        # Buka tautan http/https dari aplikasi lain.
        m.mulai_elemen("intent-filter", [])
        m.mulai_elemen("action", [
            ("name", TYPE_STRING,
             "android.intent.action.VIEW", True),
        ])
        m.akhir_elemen("action")
        m.mulai_elemen("category", [
            ("name", TYPE_STRING,
             "android.intent.category.DEFAULT", True),
        ])
        m.akhir_elemen("category")
        m.mulai_elemen("category", [
            ("name", TYPE_STRING,
             "android.intent.category.BROWSABLE", True),
        ])
        m.akhir_elemen("category")
        for skema in ("http", "https"):
            m.mulai_elemen("data", [
                ("scheme", TYPE_STRING, skema, True),
            ])
            m.akhir_elemen("data")
        m.akhir_elemen("intent-filter")
    # Panel efek suara resmi Android (v30): pemutar musik yang
    # memakai ACTION_DISPLAY_AUDIO_EFFECT_CONTROL_PANEL akan
    # menawarkan PlaEqualizer sebagai pilihan equalizer dan
    # membuka activity ini dengan extra sesi audio + paket.
    # Hanya PlaEqualizer yang menawarkan diri sebagai panel
    # efek; PlaMedia tidak.
    if package == "id.pla.equalizer":
        m.mulai_elemen("intent-filter", [])
        m.mulai_elemen("action", [
            ("name", TYPE_STRING,
             "android.media.action.DISPLAY_AUDIO_EFFECT_CONTROL_PANEL",
             True),
        ])
        m.akhir_elemen("action")
        m.mulai_elemen("category", [
            ("name", TYPE_STRING, "android.intent.category.DEFAULT",
             True),
        ])
        m.akhir_elemen("category")
        m.akhir_elemen("intent-filter")
    m.akhir_elemen("activity")
    if mode_toko:
        # Penerima status pasang/lepas + alarm pemeriksaan +
        # hidup ulang HP. TIDAK diekspor: hanya PendingIntent
        # kita sendiri dan siaran sistem BOOT_COMPLETED yang
        # sampai ke sini. Satu-satunya komponen diekspor toko
        # adalah MainActivity (launcher).
        m.mulai_elemen("receiver", [
            ("name", TYPE_STRING, package + ".PenerimaAksi", True),
            ("exported", TYPE_BOOLEAN, False, True),
        ])
        m.mulai_elemen("intent-filter", [])
        for aksi_toko in (package + ".STATUS_TOKO",
                          "android.intent.action.BOOT_COMPLETED"):
            m.mulai_elemen("action", [
                ("name", TYPE_STRING, aksi_toko, True),
            ])
            m.akhir_elemen("action")
        m.mulai_elemen("category", [
            ("name", TYPE_STRING,
             "android.intent.category.DEFAULT", True),
        ])
        m.akhir_elemen("category")
        m.akhir_elemen("intent-filter")
        m.akhir_elemen("receiver")
    if jalur_tangkap:
        m.mulai_elemen("service", [
            ("name", TYPE_STRING,
             package + ".LayananEq", True),
            ("exported", TYPE_BOOLEAN, False, True),
            # ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK
            ("foregroundServiceType", TYPE_INT_HEX, 0x2, True),
        ])
        m.akhir_elemen("service")
        # Penerima aksi notifikasi + sesi audio pemutar
        # (v40): diekspor agar pemutar bisa mengumumkan
        # ACTION_OPEN/CLOSE_AUDIO_EFFECT_CONTROL_SESSION;
        # aksi notifikasi tetap hanya dari PendingIntent
        # kita (extra aksi tidak dikenal diabaikan).
        m.mulai_elemen("receiver", [
            ("name", TYPE_STRING,
             package + ".PenerimaAksi", True),
            ("exported", TYPE_BOOLEAN, True, True),
        ])
        m.mulai_elemen("intent-filter", [])
        for aksi_sesi in (
                "android.media.action.OPEN_AUDIO_EFFECT_CONTROL_SESSION",
                "android.media.action.CLOSE_AUDIO_EFFECT_CONTROL_SESSION"):
            m.mulai_elemen("action", [
                ("name", TYPE_STRING, aksi_sesi, True),
            ])
            m.akhir_elemen("action")
        m.mulai_elemen("category", [
            ("name", TYPE_STRING,
             "android.intent.category.DEFAULT", True),
        ])
        m.akhir_elemen("category")
        m.akhir_elemen("intent-filter")
        m.akhir_elemen("receiver")
    m.akhir_elemen("application")
    m.akhir_elemen("manifest")
    m.akhir_namespace()
    return m.bangun()


# ------------------------------------------------------------------ DEX

def buat_dex_kosong():
    """classes.dex tanpa kelas: header valid + map_list saja."""
    header_size = 112
    map_off = header_size
    # map_list: 2 entri (header_item, map_list)
    map_list = struct.pack("<I", 2)
    map_list += struct.pack("<HHII", 0x0000, 0, 1, 0)
    map_list += struct.pack("<HHII", 0x1000, 0, 1, map_off)
    file_size = header_size + len(map_list)

    kepala = bytearray(header_size)
    kepala[0:8] = b"dex\n035\x00"
    struct.pack_into("<I", kepala, 32, file_size)
    struct.pack_into("<I", kepala, 36, header_size)
    struct.pack_into("<I", kepala, 40, 0x12345678)  # endian_tag
    # link_size/link_off, string_ids, type_ids, proto_ids, field_ids,
    # method_ids, class_defs: semua nol (tanpa kelas sama sekali)
    struct.pack_into("<I", kepala, 52, map_off)
    struct.pack_into("<I", kepala, 104, len(map_list))   # data_size
    struct.pack_into("<I", kepala, 108, map_off)         # data_off

    isi = bytes(kepala) + map_list
    # signature = SHA-1 dari byte 32..akhir; checksum = Adler32 dari 12..akhir
    isi = isi[:12] + hashlib.sha1(isi[32:]).digest() + isi[32:]
    checksum = zlib.adler32(isi[12:]) & 0xFFFFFFFF
    isi = isi[:8] + struct.pack("<I", checksum) + isi[12:]
    return isi


def buat_resources_arsc():
    """resources.arsc kosong: ResTable tanpa paket + string pool kosong.

    Acuan aapt2 selalu menyertakan berkas ini (40 byte) walau aplikasi
    tidak punya sumber daya; APK kita sebelumnya tidak punya sama
    sekali. Sebagian perangkat/OEM mengasumsikan keberadaannya saat
    membuat jendela/tema activity, jadi kita sertakan bentuk kosong
    yang sah, dibuat sendiri di sini.
    """
    # ResTable_header: type=2, headerSize=12, size=40, packageCount=0
    kepala = struct.pack("<HHII", 0x0002, 12, 40, 0)
    # ResStringPool_header kosong: type=1, headerSize=28, size=28,
    # stringCount=0, styleCount=0, flags=0, stringsStart=28, stylesStart=0
    kolam = struct.pack("<HHIIIIII", 0x0001, 28, 28, 0, 0, 0x100, 28, 0)
    return kepala + kolam


def _kolam_arsc(daftar):
    kolam = KolamTeks()
    for teks in daftar:
        kolam.tambah(teks)
    return kolam.bangun()


def _kolam_arsc_utf16(daftar):
    # Kolam tipe paket memakai UTF-16 (flags 0), beda dari kolam
    # global/kunci yang UTF-8; dipelajari dari acuan aapt2.
    data = bytearray()
    offset = []
    for teks in daftar:
        offset.append(len(data))
        data += struct.pack("<H", len(teks))
        data += teks.encode("utf-16-le") + b"\x00\x00"
    while len(data) % 4:
        data += b"\x00"
    strings_start = 28 + 4 * len(daftar)
    kepala = struct.pack("<HHIIIIII", 0x0001, 28,
                         strings_start + len(data), len(daftar),
                         0, 0, strings_start, 0)
    return kepala + b"".join(
        struct.pack("<I", o) for o in offset) + bytes(data)


def buat_resources_arsc_ikon(package="id.pla.equalizer"):
    """resources.arsc dengan satu drawable ikon (0x7f010000).

    Struktur dipelajari dari acuan aapt2 (guru di /tmp, tidak
    masuk APK): ResTable + kolam global berisi path berkas +
    ResTable_package sesuai package aplikasi + kolam tipe/kunci +
    typeSpec + type dengan satu entri berkas. Dibuat sendiri di
    sini; hasilnya diverifikasi aapt2 dump resources/badging.
    """
    global_pool = _kolam_arsc(["res/drawable/ic_launcher.png"])
    type_pool = _kolam_arsc_utf16(["drawable"])
    key_pool = _kolam_arsc(["ic_launcher"])
    # ResTable_typeSpec: id=1, entryCount=1, flags[0]=0
    type_spec = struct.pack("<HHIBBH", 0x0202, 16, 20, 1, 0, 0)
    type_spec += struct.pack("<I", 1) + struct.pack("<I", 0)
    # ResTable_type: header 84 (termasuk config 64 byte nol),
    # entryCount=1, entriesStart=88, offset[0]=0, lalu entri:
    # size=8 flags=0 key=0, nilai string indeks 0 (path berkas).
    config = struct.pack("<I", 64) + b"\x00" * 60
    type_chunk = struct.pack("<HHIBB", 0x0201, 84, 104, 1, 0)
    type_chunk += b"\x00\x00"  # res0/res1
    type_chunk += struct.pack("<II", 1, 88)
    type_chunk += config
    type_chunk += struct.pack("<I", 0)          # offset entri 0
    type_chunk += struct.pack("<HHI", 8, 0, 0)  # entri
    type_chunk += struct.pack("<HBBI", 8, 0, TYPE_STRING, 0)
    assert len(type_chunk) == 104, len(type_chunk)
    badan_paket = type_pool + key_pool + type_spec + type_chunk
    # ResTable_package: header 288, id 0x7f, nama UTF-16 128 char,
    # typeStrings=288, lastPublicType=0, keyStrings sesudah kolam
    # tipe, lastPublicKey=0, typeIdOffset=0.
    nama = package.encode("utf-16-le")
    nama = nama + b"\x00" * (256 - len(nama))
    kepala_paket = struct.pack("<HHII", 0x0200, 288,
                               288 + len(badan_paket), 0x7F)
    kepala_paket += nama
    kepala_paket += struct.pack("<IIII", 288, 0,
                                288 + len(type_pool), 0)
    kepala_paket += struct.pack("<I", 0)
    assert len(kepala_paket) == 288, len(kepala_paket)
    paket = kepala_paket + badan_paket
    total = 12 + len(global_pool) + len(paket)
    kepala = struct.pack("<HHII", 0x0002, 12, total, 1)
    return kepala + global_pool + paket


# ------------------------------------------------------------------ ZIP

def bangun_zip(entri):
    """entri: daftar (nama, data, kompres, sejajar).
    Mengembalikan (byte sebelum direktori pusat, direktori pusat, EOCD
    dengan offset direktori yang harus diisi pemanggil)."""
    badan = bytearray()
    pusat = bytearray()
    for nama, data, kompres, sejajar in entri:
        nama_b = nama.encode("utf-8")
        crc = zlib.crc32(data) & 0xFFFFFFFF
        if kompres:
            metode = 8
            isi = zlib.compressobj(9, zlib.DEFLATED, -15).compress(data)
            isi += zlib.compressobj(9, zlib.DEFLATED, -15).flush()
            # kompres ulang dengan satu objek agar benar
            kompresor = zlib.compressobj(9, zlib.DEFLATED, -15)
            isi = kompresor.compress(data) + kompresor.flush()
        else:
            metode = 0
            isi = data
        offset = len(badan)
        # Isian penyelarasan pada extra field agar data mulai sejajar.
        extra = b""
        if sejajar > 1:
            tanpa_extra = offset + 30 + len(nama_b)
            sisa = (-tanpa_extra) % sejajar
            if sisa:
                if sisa < 4:
                    sisa += sejajar
                extra = struct.pack("<HH", 0xD935, sisa - 4) + b"\x00" * (sisa - 4)
        badan += struct.pack(
            "<IHHHHHIIIHH",
            0x04034B50, 20 if kompres else 10, 0x0800, metode,
            0, 0x21,  # waktu 00:00, tanggal 1980-01-01
            crc, len(isi), len(data), len(nama_b), len(extra),
        )
        badan += nama_b + extra + isi
        pusat += struct.pack(
            "<IHHHHHHIIIHHHHHII",
            0x02014B50, 20, 20 if kompres else 10, 0x0800, metode,
            0, 0x21, crc, len(isi), len(data),
            len(nama_b), 0, 0, 0, 0,
            0o100644 << 16, offset,
        )
        pusat += nama_b
    eocd = struct.pack(
        "<IHHHHIIH",
        0x06054B50, 0, 0, len(entri), len(entri),
        len(pusat), 0, 0,  # offset direktori diisi nanti
    )
    return bytes(badan), bytes(pusat), eocd


# ------------------------------------------------- DER & RSA (sendiri)

def baca_pem(path, label):
    teks = open(path, "r", encoding="ascii").read()
    awal = "-----BEGIN %s-----" % label
    akhir = "-----END %s-----" % label
    if awal not in teks:
        raise ValueError("%s: blok PEM %s tidak ditemukan" % (path, label))
    isi = teks.split(awal)[1].split(akhir)[0]
    return base64.b64decode("".join(isi.split()))


def der_baca(data, pos=0):
    """Baca satu TLV DER. Kembalikan (tag, awal_isi, akhir, awal_tlv)."""
    awal_tlv = pos
    tag = data[pos]
    pos += 1
    if tag & 0x1F == 0x1F:  # tag multi-byte (tidak dipakai di sini)
        while data[pos] & 0x80:
            pos += 1
        pos += 1
    byte_panjang = data[pos]
    pos += 1
    if byte_panjang & 0x80:
        jumlah = byte_panjang & 0x7F
        panjang = int.from_bytes(data[pos:pos + jumlah], "big")
        pos += jumlah
    else:
        panjang = byte_panjang
    return tag, pos, pos + panjang, awal_tlv


def der_anak(data, awal, akhir):
    anak = []
    pos = awal
    while pos < akhir:
        tag, isi_awal, isi_akhir, tlv_awal = der_baca(data, pos)
        anak.append((tag, isi_awal, isi_akhir, tlv_awal))
        pos = isi_akhir
    return anak


def der_integer(data, awal, akhir):
    return int.from_bytes(data[awal:akhir], "big")


def kunci_rsa_dari_pem(path):
    """Kembalikan (n, d) dari kunci privat RSA PEM (PKCS#8 atau PKCS#1)."""
    teks = open(path, "r", encoding="ascii").read()
    if "BEGIN RSA PRIVATE KEY" in teks:
        der = baca_pem(path, "RSA PRIVATE KEY")
    else:
        der = baca_pem(path, "PRIVATE KEY")  # PKCS#8
        tag, awal, akhir, _ = der_baca(der)
        anak = der_anak(der, awal, akhir)
        # anak: versi, algoritma, OCTET STRING berisi RSAPrivateKey
        der = der[anak[2][1]:anak[2][2]]
    tag, awal, akhir, _ = der_baca(der)
    anak = der_anak(der, awal, akhir)
    # RSAPrivateKey: versi, n, e, d, p, q, ...
    n = der_integer(der, anak[1][1], anak[1][2])
    d = der_integer(der, anak[3][1], anak[3][2])
    return n, d


def spki_dari_sertifikat(der_sertifikat):
    """Ambil SubjectPublicKeyInfo mentah dari sertifikat X.509 DER."""
    tag, awal, akhir, _ = der_baca(der_sertifikat)
    anak = der_anak(der_sertifikat, awal, akhir)
    tbs = anak[0]
    isi_tbs = der_anak(der_sertifikat, tbs[1], tbs[2])
    # TBSCertificate: [0] versi (opsional), serial, signature, issuer,
    # validity, subject, subjectPublicKeyInfo, ...
    geser = 1 if isi_tbs[0][0] == 0xA0 else 0
    spki = isi_tbs[geser + 5]
    return der_sertifikat[spki[3]:spki[2]]


def tanda_tangan_rsa_sha256(n, d, pesan):
    digest = hashlib.sha256(pesan).digest()
    # DigestInfo SHA-256
    awalan = bytes.fromhex("3031300d060960864801650304020105000420")
    ukuran_kunci = (n.bit_length() + 7) // 8
    sisa = ukuran_kunci - len(awalan) - len(digest) - 3
    if sisa < 8:
        raise ValueError("kunci RSA terlalu kecil")
    em = b"\x00\x01" + b"\xff" * sisa + b"\x00" + awalan + digest
    m = int.from_bytes(em, "big")
    s = pow(m, d, n)
    return s.to_bytes(ukuran_kunci, "big")


# ------------------------------------------------------- Skema v2 APK

ID_BLOK_V2 = 0x7109871A
ALG_RSA_PKCS1_SHA256 = 0x0103


def berawalan_panjang(data):
    return struct.pack("<I", len(data)) + data


def digest_isi(bagian):
    """Digest isi v2: potongan 1 MiB per bagian, tidak melintasi bagian."""
    digest_potongan = []
    for isi in bagian:
        for i in range(0, len(isi), 1024 * 1024):
            potongan = isi[i:i + 1024 * 1024]
            h = hashlib.sha256()
            h.update(b"\xa5")
            h.update(struct.pack("<I", len(potongan)))
            h.update(potongan)
            digest_potongan.append(h.digest())
        if not isi:
            h = hashlib.sha256()
            h.update(b"\xa5")
            h.update(struct.pack("<I", 0))
            digest_potongan.append(h.digest())
    h = hashlib.sha256()
    h.update(b"\x5a")
    h.update(struct.pack("<I", len(digest_potongan)))
    for d in digest_potongan:
        h.update(d)
    return h.digest()


def buat_blok_penandatangan(digest, der_sertifikat, spki, n, d):
    # signed-data
    daftar_digest = berawalan_panjang(
        struct.pack("<I", ALG_RSA_PKCS1_SHA256) + berawalan_panjang(digest)
    )
    daftar_sertifikat = berawalan_panjang(der_sertifikat)
    atribut_tambahan = b""
    data_tertanda = (
        berawalan_panjang(daftar_digest)
        + berawalan_panjang(daftar_sertifikat)
        + berawalan_panjang(atribut_tambahan)
        + berawalan_panjang(b"")  # urutan kosong penutup, seperti apksigner
    )
    tanda_tangan = tanda_tangan_rsa_sha256(n, d, data_tertanda)
    daftar_tanda_tangan = berawalan_panjang(
        struct.pack("<I", ALG_RSA_PKCS1_SHA256)
        + berawalan_panjang(tanda_tangan)
    )
    penanda_tangan = (
        berawalan_panjang(data_tertanda)
        + berawalan_panjang(daftar_tanda_tangan)
        + berawalan_panjang(spki)
    )
    nilai_v2 = berawalan_panjang(berawalan_panjang(penanda_tangan))
    pasangan = struct.pack("<QI", 4 + len(nilai_v2), ID_BLOK_V2) + nilai_v2
    ukuran_blok = len(pasangan) + 8 + 16  # tanpa 8 byte ukuran pertama
    return (
        struct.pack("<Q", ukuran_blok)
        + pasangan
        + struct.pack("<Q", ukuran_blok)
        + b"APK Sig Block 42"
    )



# ------------------------------------------- Tanda tangan v1 (JAR/PKCS#7)
# Diperlukan agar APK bisa dipasang di Android 5-6 (API 21-23) yang
# belum mengenal skema v2. MANIFEST.MF, CERT.SF, dan blok PKCS#7
# CERT.RSA semuanya dibangun sendiri di sini.

def der_panjang(n):
    if n < 0x80:
        return bytes([n])
    b = n.to_bytes((n.bit_length() + 7) // 8, "big")
    return bytes([0x80 | len(b)]) + b


def der_tlv(tag, isi):
    return bytes([tag]) + der_panjang(len(isi)) + isi


def der_oid(komponen):
    isi = bytes([komponen[0] * 40 + komponen[1]])
    for nilai in komponen[2:]:
        tumpuk = [nilai & 0x7F]
        nilai >>= 7
        while nilai:
            tumpuk.append(0x80 | (nilai & 0x7F))
            nilai >>= 7
        isi += bytes(reversed(tumpuk))
    return der_tlv(0x06, isi)


OID_DATA = (1, 2, 840, 113549, 1, 7, 1)
OID_SIGNED_DATA = (1, 2, 840, 113549, 1, 7, 2)
OID_CONTENT_TYPE = (1, 2, 840, 113549, 1, 9, 3)
OID_MESSAGE_DIGEST = (1, 2, 840, 113549, 1, 9, 4)
OID_SHA256 = (2, 16, 840, 1, 101, 3, 4, 2, 1)
OID_RSA_ENCRYPTION = (1, 2, 840, 113549, 1, 1, 1)


def der_algoritma(oid):
    return der_tlv(0x30, der_oid(oid) + b"\x05\x00")  # + NULL


def issuer_dan_serial(der_sertifikat):
    tag, awal, akhir, _ = der_baca(der_sertifikat)
    anak = der_anak(der_sertifikat, awal, akhir)
    tbs = anak[0]
    isi_tbs = der_anak(der_sertifikat, tbs[1], tbs[2])
    geser = 1 if isi_tbs[0][0] == 0xA0 else 0
    serial = isi_tbs[geser]
    issuer = isi_tbs[geser + 2]
    return (der_sertifikat[issuer[3]:issuer[2]],
            der_sertifikat[serial[3]:serial[2]])


def buat_pkcs7(isi_sf, der_sertifikat, n, d):
    atribut = [
        der_tlv(0x30, der_oid(OID_CONTENT_TYPE)
                + der_tlv(0x31, der_oid(OID_DATA))),
        der_tlv(0x30, der_oid(OID_MESSAGE_DIGEST)
                + der_tlv(0x31, der_tlv(
                    0x04, hashlib.sha256(isi_sf).digest()))),
    ]
    atribut.sort()  # SET OF diurutkan menurut pengkodean DER
    isi_atribut = b"".join(atribut)
    # Tanda tangan dihitung atas pengkodean SET OF (tag 0x31)...
    tanda_tangan = tanda_tangan_rsa_sha256(
        n, d, der_tlv(0x31, isi_atribut))
    issuer, serial = issuer_dan_serial(der_sertifikat)
    info_penanda = der_tlv(0x30, b"".join([
        der_tlv(0x02, b"\x01"),                              # versi 1
        der_tlv(0x30, issuer + serial),                       # issuer+serial
        der_algoritma(OID_SHA256),
        der_tlv(0xA0, isi_atribut),                           # atribut [0]
        der_algoritma(OID_RSA_ENCRYPTION),
        der_tlv(0x04, tanda_tangan),
    ]))
    data_tertanda = der_tlv(0x30, b"".join([
        der_tlv(0x02, b"\x01"),                              # versi 1
        der_tlv(0x31, der_algoritma(OID_SHA256)),             # digestAlgorithms
        der_tlv(0x30, der_oid(OID_DATA)),                     # contentInfo
        der_tlv(0xA0, der_sertifikat),                        # sertifikat [0]
        der_tlv(0x31, info_penanda),                          # signerInfos
    ]))
    return der_tlv(0x30, der_oid(OID_SIGNED_DATA)
                   + der_tlv(0xA0, data_tertanda))


def b64_digest(data):
    return base64.b64encode(hashlib.sha256(data).digest()).decode("ascii")


def buat_tanda_tangan_v1(entri, der_sertifikat, n, d):
    """entri: daftar (nama, data, kompres, sejajar).
    Mengembalikan 3 entri META-INF untuk ditambahkan ke APK."""
    bagian_manifest = []
    manifest = b"Manifest-Version: 1.0\r\nCreated-By: Nusantara\r\n\r\n"
    for nama, data, _kompres, _sejajar in entri:
        bagian = ("Name: %s\r\nSHA-256-Digest: %s\r\n\r\n"
                  % (nama, b64_digest(data))).encode("utf-8")
        bagian_manifest.append((nama, bagian))
        manifest += bagian
    sf = ("Signature-Version: 1.0\r\nCreated-By: Nusantara\r\n"
          "SHA-256-Digest-Manifest: %s\r\nX-Android-APK-Signed: 2\r\n\r\n"
          % b64_digest(manifest)).encode("utf-8")
    for nama, bagian in bagian_manifest:
        sf += ("Name: %s\r\nSHA-256-Digest: %s\r\n\r\n"
               % (nama, b64_digest(bagian))).encode("utf-8")
    pkcs7 = buat_pkcs7(sf, der_sertifikat, n, d)
    return [
        ("META-INF/MANIFEST.MF", manifest, True, 4),
        ("META-INF/CERT.SF", sf, True, 4),
        ("META-INF/CERT.RSA", pkcs7, True, 4),
    ]


# ----------------------------------------------------------------- Utama

def kemas(args):
    dex = (open(args.dex, "rb").read() if getattr(args, "dex", None)
           else buat_dex_kosong())
    ikon = getattr(args, "ikon", None)
    package = getattr(args, "package", None) or "id.pla.equalizer"
    label = getattr(args, "label", None) or "PlaEqualizer"
    # Aset bytecode mengikuti aplikasi: PlaMedia memuat
    # pla-media.nbc, PlaEqualizer equalizer.nbc (runtime
    # mencoba pla-media.nbc dulu, lalu equalizer.nbc).
    mode_toko = getattr(args, "mode_toko", False)
    mode_browser = getattr(args, "mode_browser", False)
    nama_aset = ("program" if (mode_toko or mode_browser) else
                 "pla-media" if package == "id.pla.media"
                 else "equalizer")
    entri = [
        ("AndroidManifest.xml",
         buat_manifest(jalur_tangkap=getattr(args, "jalur_tangkap", False),
                       version_code=getattr(args, "version_code", 1),
                       version_name=getattr(args, "version_name", "1.0"),
                       ikon=bool(ikon), package=package,
                       label=label, mode_toko=mode_toko,
                       mode_browser=mode_browser),
         True, 4),
        ("classes.dex", dex, True, 4),
        # resources.arsc tidak boleh dikompresi (dipetakan langsung).
        ("resources.arsc",
         buat_resources_arsc_ikon(package) if ikon
         else buat_resources_arsc(),
         False, 4),
        ("assets/%s.nbc" % nama_aset,
         open(args.nbc, "rb").read(), True, 4),
        ("assets/%s.nus" % nama_aset,
         open(args.nus, "rb").read(), True, 4),
        ("lib/arm64-v8a/libnusantara.so",
         open(args.so_arm64, "rb").read(), False, 4096),
        ("lib/armeabi-v7a/libnusantara.so",
         open(args.so_armv7, "rb").read(), False, 4096),
    ]
    if ikon:
        entri.append(("res/drawable/ic_launcher.png",
                      open(ikon, "rb").read(), True, 4))
    if getattr(args, "so_x86_64", None):
        entri.append(("lib/x86_64/libnusantara.so",
                      open(args.so_x86_64, "rb").read(), False, 4096))
    n, d = kunci_rsa_dari_pem(args.kunci)
    der_sertifikat = baca_pem(args.sertifikat, "CERTIFICATE")
    spki = spki_dari_sertifikat(der_sertifikat)

    entri = entri + buat_tanda_tangan_v1(entri, der_sertifikat, n, d)
    badan, pusat, eocd = bangun_zip(entri)

    # EOCD untuk digest: offset direktori pusat diganti offset blok
    # penandatangan (= akhir badan).
    eocd_digest = bytearray(eocd)
    struct.pack_into("<I", eocd_digest, 16, len(badan))
    digest = digest_isi([badan, pusat, bytes(eocd_digest)])

    blok = buat_blok_penandatangan(digest, der_sertifikat, spki, n, d)

    eocd_akhir = bytearray(eocd)
    struct.pack_into("<I", eocd_akhir, 16, len(badan) + len(blok))

    with open(args.out, "wb") as f:
        f.write(badan)
        f.write(blok)
        f.write(pusat)
        f.write(bytes(eocd_akhir))
    print("APK ditulis: %s (%d byte)" % (args.out,
          len(badan) + len(blok) + len(pusat) + len(eocd_akhir)))


def main():
    parser = argparse.ArgumentParser(
        description="Pengemas APK Nusantara (manifest biner, dex, "
                    "tanda tangan v2 — semua buatan sendiri)")
    parser.add_argument("--so-arm64", required=True)
    parser.add_argument("--so-armv7", required=True)
    parser.add_argument("--so-x86-64", default=None,
                        help="libnusantara.so x86_64 (emulator)")
    parser.add_argument("--ikon", default=None,
                        help="PNG ikon aplikasi")
    parser.add_argument("--nbc", required=True)
    parser.add_argument("--nus", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--kunci", required=True)
    parser.add_argument("--sertifikat", required=True)
    parser.add_argument("--dex", default=None,
                        help="classes.dex dari alat/buat_dex.py; "
                             "tanpa ini dipakai dex kosong lama")
    parser.add_argument("--package", default="id.pla.equalizer",
                        help="package aplikasi (PlaMedia: "
                             "id.pla.media); bawaan PlaEqualizer")
    parser.add_argument("--label", default="PlaEqualizer",
                        help="label aplikasi (PlaMedia: PlaMedia)")
    parser.add_argument("--version-code", type=int, default=1)
    parser.add_argument("--version-name", default="1.0")
    parser.add_argument("--jalur-tangkap", action="store_true",
                        help="manifest DSP murni: MainActivity + "
                             "LayananTangkap, izin tangkap suara, "
                             "foregroundServiceType mediaProjection")
    parser.add_argument("--mode-browser", action="store_true",
                        help="manifest browser: MainActivity, "
                             "izin internet saja, VIEW http/https")
    parser.add_argument("--mode-toko", action="store_true",
                        help="manifest toko: MainActivity + "
                             "PenerimaAksi tidak diekspor, izin "
                             "minimal instal/notifikasi, "
                             "allowBackup=false, cleartext=false")
    args = parser.parse_args()
    kemas(args)
    return 0


if __name__ == "__main__":
    sys.exit(main())
