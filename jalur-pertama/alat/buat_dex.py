#!/usr/bin/env python3
"""Penulis DEX Nusantara — dibuat dari nol.

Menghasilkan classes.dex berisi kelas sungguhan (bukan dex kosong)
tanpa Java, tanpa javac/d8. Ini fondasi jalur DSP murni: Android
membutuhkan kelas Activity/Service sungguhan untuk izin
MediaProjection dan foreground service, dan kelas-kelas itu kita
tulis langsung sebagai bytecode DEX lewat pembangun di berkas ini.
Metode-metodenya meneruskan pekerjaan ke runtime native lewat
metode native (didaftarkan runtime C dengan JNI RegisterNatives
di JNI_OnLoad, atau nama mangling JNI sebagai cadangan).

API pembangun (ringkas):

    dex = PembangunDex()
    kelas = dex.tambah_kelas(
        "Lid/pla/equalizer/MainActivity;",   # deskriptor kelas
        "Landroid/app/Activity;",                 # deskriptor induk
        akses=AKSES_PUBLIK,
    )
    kelas.tambah_metode(
        "<init>", "V", [], AKSES_PUBLIK | AKSES_KONSTRUKTOR,
        kode=Kode(registers=1, ins=1, outs=1, instruksi=[
            ("invoke-super",
             ("Landroid/app/Activity;", "<init>", "V", ()), [0]),
            ("return-void",),
        ]),
    )
    kelas.tambah_metode("nativeMulai", "V", [],
                        AKSES_PUBLIK | AKSES_NATIVE)   # tanpa kode
    data = dex.bangun()   # bytes classes.dex lengkap

Instruksi yang didukung penulis kode (format DEX standar):
  ("return-void",)                  10x  return-void
  ("return", reg)                   11x  return vA
  ("return-object", reg)            11x  return-object vA
  ("move-result", reg)              11x  move-result vA
  ("const/4", reg, nilai)           11n  const/4 vA, #+B  (-8..7)
  ("const-string", reg, teks)       21c  const-string vAA, string@BBBB
  ("invoke-virtual", ref, [regs])   35c  invoke-virtual {regs}, method@CCCC
  ("invoke-super",   ref, [regs])   35c
  ("invoke-direct",  ref, [regs])   35c
  ("invoke-static",  ref, [regs])   35c
  ("if-nez", reg, "label")          21t  if-nez vAA, +BBBB
  ("if-eqz", reg, "label")          21t  if-eqz vAA, +BBBB
  ("iget", regA, regB, ref_field)   22c  iget vA, vB, field@CCCC
  ("iput", regA, regB, ref_field)   22c  iput vA, vB, field@CCCC
    dengan ref_field = (deskriptor_kelas, nama, deskriptor_jenis)
  ("label", "label")                penanda posisi (tanpa byte)
dengan ref = (deskriptor_kelas, nama, deskriptor_kembali,
              tuple deskriptor_parameter).

Yang dibangun sendiri di sini: kolam string (MUTF-8), type_ids,
proto_ids (+shorty), field_ids, method_ids, class_defs, class_data,
code_item, type_list, map_list, tanda tangan SHA-1 dan checksum
Adler32 header. Pengurutan semua tabel mengikuti spesifikasi DEX
(string menurut unit UTF-16, type menurut deskriptor, proto menurut
kembali+parameter, field/method menurut kelas+nama+...).

CLI:  python3 buat_dex.py --out classes.dex
      (membangun kelas MainActivity + LayananEq Nusantara)
"""

import argparse
import hashlib
import struct
import sys
import zlib

# ------------------------------------------------------------ bendera akses
AKSES_PUBLIK = 0x0001
AKSES_PRIVAT = 0x0002
AKSES_TERLINDUNG = 0x0004
AKSES_STATIS = 0x0008
AKSES_FINAL = 0x0010
AKSES_NATIVE = 0x0100
AKSES_ABSTRAK = 0x0400
AKSES_KONSTRUKTOR = 0x10000

NO_INDEX = 0xFFFFFFFF

OPCODE = {
    "return-void": 0x0E,
    "return": 0x0F,
    "return-object": 0x11,
    "move-result": 0x0A,
    "move-result-object": 0x0C,
    "const/4": 0x12,
    "const-string": 0x1A,
    "invoke-virtual": 0x6E,
    "invoke-super": 0x6F,
    "invoke-direct": 0x70,
    "invoke-static": 0x71,
    "if-nez": 0x39,
    "if-eqz": 0x38,
    "iget": 0x52,
    "iput": 0x59,
}


def uleb128(nilai):
    if nilai < 0:
        raise ValueError("uleb128 tidak boleh negatif: %r" % nilai)
    keluar = bytearray()
    while True:
        byte = nilai & 0x7F
        nilai >>= 7
        if nilai:
            keluar.append(byte | 0x80)
        else:
            keluar.append(byte)
            return bytes(keluar)


def mutf8(teks):
    """Kodekan teks sebagai MUTF-8 (NUL menjadi 0xC0 0x80)."""
    keluar = bytearray()
    for ch in teks:
        kode = ord(ch)
        if kode == 0:
            keluar += b"\xc0\x80"
        elif kode < 0x80:
            keluar.append(kode)
        elif kode < 0x800:
            keluar.append(0xC0 | (kode >> 6))
            keluar.append(0x80 | (kode & 0x3F))
        elif kode < 0x10000:
            keluar.append(0xE0 | (kode >> 12))
            keluar.append(0x80 | ((kode >> 6) & 0x3F))
            keluar.append(0x80 | (kode & 0x3F))
        else:
            # Di luar BMP: MUTF-8 memakai pasangan surrogate UTF-16.
            kode -= 0x10000
            for unit in (0xD800 + (kode >> 10), 0xDC00 + (kode & 0x3FF)):
                keluar.append(0xE0 | (unit >> 12))
                keluar.append(0x80 | ((unit >> 6) & 0x3F))
                keluar.append(0x80 | (unit & 0x3F))
    return bytes(keluar)


def panjang_utf16(teks):
    return len(teks.encode("utf-16-le")) // 2


def shorty_dari(kembali, parameter):
    def satu(deskriptor):
        huruf = deskriptor[0]
        return huruf if huruf in "VZBCSIJFD" else "L"
    return satu(kembali) + "".join(satu(p) for p in parameter)


class Kode:
    """Satu code_item: jumlah register + daftar instruksi simbolik."""

    def __init__(self, registers, ins, outs, instruksi):
        self.registers = registers
        self.ins = ins
        self.outs = outs
        self.instruksi = list(instruksi)


class Metode:
    def __init__(self, nama, kembali, parameter, akses, kode):
        self.nama = nama
        self.kembali = kembali
        self.parameter = tuple(parameter)
        self.akses = akses
        self.kode = kode  # None untuk native/abstrak

    @property
    def langsung(self):
        """Metode direct: statis, privat, atau konstruktor."""
        return bool(self.akses & (AKSES_STATIS | AKSES_PRIVAT
                                  | AKSES_KONSTRUKTOR))


class Field:
    def __init__(self, nama, jenis, akses):
        self.nama = nama
        self.jenis = jenis
        self.akses = akses

    @property
    def statis(self):
        return bool(self.akses & AKSES_STATIS)


class Kelas:
    def __init__(self, deskriptor, induk, akses, berkas_sumber=None,
                 antarmuka=()):
        self.deskriptor = deskriptor
        self.induk = induk  # None hanya untuk java.lang.Object
        self.akses = akses
        self.berkas_sumber = berkas_sumber
        self.antarmuka = tuple(antarmuka)  # deskriptor antarmuka
        self.metode = []
        self.field = []

    def tambah_metode(self, nama, kembali, parameter, akses, kode=None):
        metode = Metode(nama, kembali, parameter, akses, kode)
        self.metode.append(metode)
        return metode

    def tambah_field(self, nama, jenis, akses):
        field = Field(nama, jenis, akses)
        self.field.append(field)
        return field


class PembangunDex:
    def __init__(self):
        self.kelas = []

    def tambah_kelas(self, deskriptor, induk, akses=AKSES_PUBLIK,
                     berkas_sumber=None, antarmuka=()):
        kelas = Kelas(deskriptor, induk, akses, berkas_sumber, antarmuka)
        self.kelas.append(kelas)
        return kelas

    # ------------------------------------------------ pengumpulan tabel
    def _kumpulkan(self):
        teks = set()
        jenis = set()
        proto = set()
        field = set()
        metode = set()

        def catat_proto(kembali, parameter):
            proto.add((kembali, tuple(parameter)))
            jenis.add(kembali)
            jenis.update(parameter)
            teks.add(shorty_dari(kembali, parameter))

        def catat_metode(kelas_deskriptor, nama, kembali, parameter):
            metode.add((kelas_deskriptor, nama, kembali, tuple(parameter)))
            jenis.add(kelas_deskriptor)
            teks.add(nama)
            catat_proto(kembali, parameter)

        for kelas in self.kelas:
            jenis.add(kelas.deskriptor)
            if kelas.induk:
                jenis.add(kelas.induk)
            jenis.update(kelas.antarmuka)
            if kelas.berkas_sumber:
                teks.add(kelas.berkas_sumber)
            for f in kelas.field:
                field.add((kelas.deskriptor, f.nama, f.jenis))
                jenis.add(kelas.deskriptor)
                jenis.add(f.jenis)
                teks.add(f.nama)
            for m in kelas.metode:
                catat_metode(kelas.deskriptor, m.nama, m.kembali,
                             m.parameter)
                if m.kode:
                    for ins in m.kode.instruksi:
                        if ins[0].startswith("invoke-"):
                            ref = ins[1]
                            catat_metode(ref[0], ref[1], ref[2], ref[3])
                        elif ins[0] == "const-string":
                            teks.add(ins[2])
                        elif ins[0] in ("iget", "iput"):
                            ref = ins[3]
                            field.add((ref[0], ref[1], ref[2]))
                            jenis.add(ref[0])
                            jenis.add(ref[2])
                            teks.add(ref[1])
        # Deskriptor jenis juga string di kolam.
        teks.update(jenis)

        # Urutan wajib spesifikasi DEX.
        daftar_teks = sorted(
            teks, key=lambda s: s.encode("utf-16-be", "surrogatepass"))
        idx_teks = {s: i for i, s in enumerate(daftar_teks)}

        daftar_jenis = sorted(jenis, key=lambda d: idx_teks[d])
        idx_jenis = {d: i for i, d in enumerate(daftar_jenis)}

        daftar_proto = sorted(
            proto,
            key=lambda p: (idx_jenis[p[0]],
                           [idx_jenis[x] for x in p[1]]))
        idx_proto = {p: i for i, p in enumerate(daftar_proto)}

        daftar_field = sorted(
            field,
            key=lambda f: (idx_jenis[f[0]], idx_teks[f[1]],
                           idx_jenis[f[2]]))
        idx_field = {f: i for i, f in enumerate(daftar_field)}

        daftar_metode = sorted(
            metode,
            key=lambda m: (idx_jenis[m[0]], idx_teks[m[1]],
                           idx_proto[(m[2], m[3])]))
        idx_metode = {m: i for i, m in enumerate(daftar_metode)}

        daftar_kelas = sorted(self.kelas,
                               key=lambda k: idx_jenis[k.deskriptor])
        return {
            "teks": daftar_teks, "idx_teks": idx_teks,
            "jenis": daftar_jenis, "idx_jenis": idx_jenis,
            "proto": daftar_proto, "idx_proto": idx_proto,
            "field": daftar_field, "idx_field": idx_field,
            "metode": daftar_metode, "idx_metode": idx_metode,
            "kelas": daftar_kelas,
        }

    # ------------------------------------------------ pengkodean instruksi
    def _kodekan_instruksi(self, kode, tabel):
        # Posisi label dihitung dulu (ukuran tiap instruksi
        # tetap) agar cabang if-nez tahu offset relatifnya,
        # persis acuan javac+d8 onBackPressed (v21).
        ukuran = {"const-string": 2, "if-nez": 2, "if-eqz": 2,
                  "label": 0,
                  "iget": 2, "iput": 2}
        posisi = {}
        letak = 0
        for ins in kode.instruksi:
            if ins[0] == "label":
                posisi[ins[1]] = letak
            letak += ukuran.get(
                ins[0], 3 if ins[0].startswith("invoke-") else 1)
        unit = []
        letak = 0
        for ins in kode.instruksi:
            if ins[0] == "label":
                continue
            nama = ins[0]
            op = OPCODE[nama]
            if nama == "return-void":
                unit.append(op)
            elif nama in ("return", "return-object", "move-result",
                          "move-result-object"):
                unit.append(op | (ins[1] << 8))
            elif nama == "const/4":
                reg, nilai = ins[1], ins[2]
                if not -8 <= nilai <= 7:
                    raise ValueError("const/4 di luar -8..7: %r" % nilai)
                unit.append(op | (reg << 8) | ((nilai & 0xF) << 12))
            elif nama == "const-string":
                reg, teks = ins[1], ins[2]
                unit.append(op | (reg << 8))
                unit.append(tabel["idx_teks"][teks])
            elif nama.startswith("invoke-"):
                ref, regs = ins[1], list(ins[2])
                if len(regs) > 5:
                    raise ValueError("invoke 35c maksimal 5 register")
                regs_penuh = regs + [0] * (5 - len(regs))
                # Format 35c: unit pertama = AAAA|G|op, A = jumlah
                # argumen di nibble TERTINGGI, G = register kelima di
                # nibble berikutnya. Tertukar di sini membuat verifier
                # ART menolak kelas (jumlah argumen invoke tidak cocok
                # dengan proto metode) dan aplikasi crash saat dibuka
                # (terbukti di HP fisik v2; dexdump menampilkan {}).
                unit.append(op | (regs_penuh[4] << 8) | (len(regs) << 12))
                unit.append(tabel["idx_metode"][
                    (ref[0], ref[1], ref[2], tuple(ref[3]))])
                unit.append(regs_penuh[0] | (regs_penuh[1] << 4)
                            | (regs_penuh[2] << 8) | (regs_penuh[3] << 12))
            elif nama in ("iget", "iput"):
                # Format 22c: unit pertama op|A<<8|B<<12,
                # unit kedua indeks field.
                reg_a, reg_b, ref = ins[1], ins[2], ins[3]
                unit.append(op | (reg_a << 8) | (reg_b << 12))
                unit.append(tabel["idx_field"][
                    (ref[0], ref[1], ref[2])])
            elif nama in ("if-nez", "if-eqz"):
                reg, label = ins[1], ins[2]
                if label not in posisi:
                    raise ValueError("label tidak dikenal: %r" % label)
                geser = posisi[label] - letak
                if not -32768 <= geser <= 32767:
                    raise ValueError("cabang if terlalu jauh")
                unit.append(op | (reg << 8))
                unit.append(geser & 0xFFFF)
            else:  # pragma: no cover - dijaga OPCODE
                raise ValueError("instruksi tidak dikenal: %r" % nama)
            letak += ukuran.get(
                nama, 3 if nama.startswith("invoke-") else 1)
        return unit

    def _bangun_code_item(self, kode, tabel):
        unit = self._kodekan_instruksi(kode, tabel)
        kepala = struct.pack(
            "<HHHHII", kode.registers, kode.ins, kode.outs,
            0,          # tries_size
            0,          # debug_info_off
            len(unit),  # insns_size (unit 16-bit)
        )
        return kepala + b"".join(struct.pack("<H", u) for u in unit)

    # ------------------------------------------------------------- bangun
    def bangun(self):
        tabel = self._kumpulkan()
        idx_teks = tabel["idx_teks"]
        idx_jenis = tabel["idx_jenis"]
        idx_proto = tabel["idx_proto"]
        idx_field = tabel["idx_field"]
        idx_metode = tabel["idx_metode"]

        ukuran_kepala = 112
        off_string_ids = ukuran_kepala
        off_type_ids = off_string_ids + 4 * len(tabel["teks"])
        off_proto_ids = off_type_ids + 4 * len(tabel["jenis"])
        off_field_ids = off_proto_ids + 12 * len(tabel["proto"])
        off_method_ids = off_field_ids + 8 * len(tabel["field"])
        off_class_defs = off_method_ids + 8 * len(tabel["metode"])
        off_data = off_class_defs + 32 * len(tabel["kelas"])

        # ---- bagian data, offset dihitung berurutan
        data = bytearray()
        peta = []  # (jenis_item, jumlah, offset_pertama)

        def sejajarkan4():
            while (off_data + len(data)) % 4:
                data.append(0)

        # type_list untuk parameter proto (hanya proto berparameter)
        off_type_list = {}
        for kembali, parameter in tabel["proto"]:
            if not parameter:
                continue
            sejajarkan4()
            off_type_list[(kembali, parameter)] = off_data + len(data)
            data += struct.pack("<I", len(parameter))
            for p in parameter:
                data += struct.pack("<H", idx_jenis[p])
            if len(parameter) % 2:
                data += struct.pack("<H", 0)
        off_antarmuka = {}
        for kelas in tabel["kelas"]:
            if not kelas.antarmuka:
                continue
            sejajarkan4()
            off_antarmuka[id(kelas)] = off_data + len(data)
            data += struct.pack("<I", len(kelas.antarmuka))
            for a in kelas.antarmuka:
                data += struct.pack("<H", idx_jenis[a])
            if len(kelas.antarmuka) % 2:
                data += struct.pack("<H", 0)
        if off_type_list or off_antarmuka:
            semua = list(off_type_list.values()) + list(off_antarmuka.values())
            peta.append((0x1001, len(semua), min(semua)))

        # string_data
        off_string_data = []
        for teks in tabel["teks"]:
            off_string_data.append(off_data + len(data))
            data += uleb128(panjang_utf16(teks))
            data += mutf8(teks)
            data += b"\x00"
        if off_string_data:
            peta.append((0x2002, len(off_string_data), off_string_data[0]))

        # code_item (sebelum class_data agar code_off diketahui)
        off_code = {}
        for kelas in tabel["kelas"]:
            for m in kelas.metode:
                if m.kode is None:
                    continue
                sejajarkan4()
                off_code[id(m)] = off_data + len(data)
                data += self._bangun_code_item(m.kode, tabel)
        if off_code:
            peta.append((0x2001, len(off_code), min(off_code.values())))

        # class_data
        off_class_data = {}
        for kelas in tabel["kelas"]:
            if not kelas.field and not kelas.metode:
                continue
            # class_data (uleb128) tidak butuh penyelarasan;
            # celah padding di antara item ditolak verifier
            # dexdump ("non-zero padding") begitu ukuran satu
            # class_data ganjil (terbukti saat field slot
            # PendengarTeks ditambahkan, v24).
            off_class_data[id(kelas)] = off_data + len(data)
            field_statis = sorted(
                (f for f in kelas.field if f.statis),
                key=lambda f: idx_field[(kelas.deskriptor, f.nama, f.jenis)])
            field_instans = sorted(
                (f for f in kelas.field if not f.statis),
                key=lambda f: idx_field[(kelas.deskriptor, f.nama, f.jenis)])
            metode_langsung = sorted(
                (m for m in kelas.metode if m.langsung),
                key=lambda m: idx_metode[(kelas.deskriptor, m.nama,
                                          m.kembali, m.parameter)])
            metode_virtual = sorted(
                (m for m in kelas.metode if not m.langsung),
                key=lambda m: idx_metode[(kelas.deskriptor, m.nama,
                                          m.kembali, m.parameter)])
            data += uleb128(len(field_statis))
            data += uleb128(len(field_instans))
            data += uleb128(len(metode_langsung))
            data += uleb128(len(metode_virtual))
            for daftar in (field_statis, field_instans):
                sebelumnya = 0
                for f in daftar:
                    idx = idx_field[(kelas.deskriptor, f.nama, f.jenis)]
                    data += uleb128(idx - sebelumnya)
                    data += uleb128(f.akses)
                    sebelumnya = idx
            for daftar in (metode_langsung, metode_virtual):
                sebelumnya = 0
                for m in daftar:
                    idx = idx_metode[(kelas.deskriptor, m.nama,
                                      m.kembali, m.parameter)]
                    data += uleb128(idx - sebelumnya)
                    data += uleb128(m.akses)
                    data += uleb128(off_code.get(id(m), 0))
                    sebelumnya = idx
        if off_class_data:
            peta.append((0x2000, len(off_class_data),
                         min(off_class_data.values())))

        # map_list (terakhir; isinya menunjuk semua bagian)
        sejajarkan4()
        off_map = off_data + len(data)
        entri_peta = [(0x0000, 1, 0)]
        if tabel["teks"]:
            entri_peta.append((0x0001, len(tabel["teks"]), off_string_ids))
        if tabel["jenis"]:
            entri_peta.append((0x0002, len(tabel["jenis"]), off_type_ids))
        if tabel["proto"]:
            entri_peta.append((0x0003, len(tabel["proto"]), off_proto_ids))
        if tabel["field"]:
            entri_peta.append((0x0004, len(tabel["field"]), off_field_ids))
        if tabel["metode"]:
            entri_peta.append((0x0005, len(tabel["metode"]),
                               off_method_ids))
        if tabel["kelas"]:
            entri_peta.append((0x0006, len(tabel["kelas"]),
                               off_class_defs))
        entri_peta += peta
        entri_peta.append((0x1000, 1, off_map))
        # Spesifikasi DEX: entri map_list terurut menurut offset.
        entri_peta.sort(key=lambda e: e[2])
        data += struct.pack("<I", len(entri_peta))
        for jenis_item, jumlah, offset in entri_peta:
            data += struct.pack("<HHII", jenis_item, 0, jumlah, offset)

        ukuran_berkas = off_data + len(data)

        # ---- tabel id + class_defs
        badan = bytearray()
        for offset in off_string_data:
            badan += struct.pack("<I", offset)
        for deskriptor in tabel["jenis"]:
            badan += struct.pack("<I", idx_teks[deskriptor])
        for kembali, parameter in tabel["proto"]:
            badan += struct.pack(
                "<III",
                idx_teks[shorty_dari(kembali, parameter)],
                idx_jenis[kembali],
                off_type_list.get((kembali, parameter), 0),
            )
        for kelas_d, nama, jenis_f in tabel["field"]:
            badan += struct.pack("<HHI", idx_jenis[kelas_d],
                                 idx_jenis[jenis_f], idx_teks[nama])
        for kelas_d, nama, kembali, parameter in tabel["metode"]:
            badan += struct.pack(
                "<HHI", idx_jenis[kelas_d],
                idx_proto[(kembali, parameter)], idx_teks[nama])
        for kelas in tabel["kelas"]:
            badan += struct.pack(
                "<IIIIIIII",
                idx_jenis[kelas.deskriptor],
                kelas.akses,
                idx_jenis[kelas.induk] if kelas.induk else NO_INDEX,
                off_antarmuka.get(id(kelas), 0),  # interfaces_off
                idx_teks[kelas.berkas_sumber]
                if kelas.berkas_sumber else NO_INDEX,
                0,  # annotations_off
                off_class_data.get(id(kelas), 0),
                0,  # static_values_off
            )
        assert len(badan) == off_data - ukuran_kepala, (
            len(badan), off_data - ukuran_kepala)

        # ---- kepala
        kepala = bytearray(ukuran_kepala)
        kepala[0:8] = b"dex\n035\x00"
        struct.pack_into("<I", kepala, 32, ukuran_berkas)
        struct.pack_into("<I", kepala, 36, ukuran_kepala)
        struct.pack_into("<I", kepala, 40, 0x12345678)  # endian_tag
        struct.pack_into("<I", kepala, 52, off_map)
        struct.pack_into("<II", kepala, 56, len(tabel["teks"]),
                         off_string_ids if tabel["teks"] else 0)
        struct.pack_into("<II", kepala, 64, len(tabel["jenis"]),
                         off_type_ids if tabel["jenis"] else 0)
        struct.pack_into("<II", kepala, 72, len(tabel["proto"]),
                         off_proto_ids if tabel["proto"] else 0)
        struct.pack_into("<II", kepala, 80, len(tabel["field"]),
                         off_field_ids if tabel["field"] else 0)
        struct.pack_into("<II", kepala, 88, len(tabel["metode"]),
                         off_method_ids if tabel["metode"] else 0)
        struct.pack_into("<II", kepala, 96, len(tabel["kelas"]),
                         off_class_defs if tabel["kelas"] else 0)
        struct.pack_into("<II", kepala, 104, len(data), off_data)

        isi = bytes(kepala) + bytes(badan) + bytes(data)
        assert len(isi) == ukuran_berkas
        # signature = SHA-1 byte 32..akhir; checksum = Adler32 byte 12..akhir
        isi = isi[:12] + hashlib.sha1(isi[32:]).digest() + isi[32:]
        checksum = zlib.adler32(isi[12:]) & 0xFFFFFFFF
        isi = isi[:8] + struct.pack("<I", checksum) + isi[12:]
        return isi


# ------------------------------------------------------- kelas Nusantara

DESK_MAIN = "Lid/pla/equalizer/MainActivity;"
DESK_LAYANAN_EQ = "Lid/pla/equalizer/LayananEq;"
DESK_ACTIVITY = "Landroid/app/Activity;"
DESK_SERVICE = "Landroid/app/Service;"
DESK_BUNDLE = "Landroid/os/Bundle;"
DESK_INTENT = "Landroid/content/Intent;"
DESK_IBINDER = "Landroid/os/IBinder;"
DESK_SYSTEM = "Ljava/lang/System;"
DESK_STRING = "Ljava/lang/String;"
DESK_SENTUH = "Lid/pla/equalizer/PendengarSentuh;"
DESK_PERMUKAAN = "Lid/pla/equalizer/PendengarPermukaan;"
DESK_VIEW = "Landroid/view/View;"
DESK_MOTION = "Landroid/view/MotionEvent;"
DESK_ON_TOUCH = "Landroid/view/View$OnTouchListener;"
DESK_SURFACE_HOLDER = "Landroid/view/SurfaceHolder;"
DESK_SURFACE_CB = "Landroid/view/SurfaceHolder$Callback;"
DESK_OBJECT = "Ljava/lang/Object;"
DESK_STRING_ARRAY = "[Ljava/lang/String;"
DESK_INT_ARRAY = "[I"
DESK_KLIK = "Lid/pla/equalizer/PendengarKlik;"
DESK_ISI = "Lid/pla/equalizer/PendengarIsi;"
DESK_SINKRON = "Lid/pla/equalizer/PendengarSinkron;"
DESK_TUNDA = "Lid/pla/equalizer/PendengarTunda;"
DESK_TEKS = "Lid/pla/equalizer/PendengarTeks;"
DESK_FOKUS = "Lid/pla/equalizer/PendengarFokus;"
DESK_SENSOR_PENDENGAR = "Lid/pla/equalizer/PendengarSensor;"
DESK_SENSOR_EVENT = "Landroid/hardware/SensorEvent;"
DESK_SENSOR = "Landroid/hardware/Sensor;"
DESK_SENSOR_LISTENER = "Landroid/hardware/SensorEventListener;"
DESK_TEXT_WATCHER = "Landroid/text/TextWatcher;"
DESK_EDITABLE = "Landroid/text/Editable;"
DESK_CHARSEQ = "Ljava/lang/CharSequence;"
DESK_ON_FOCUS = "Landroid/view/View$OnFocusChangeListener;"
DESK_ON_CLICK = "Landroid/view/View$OnClickListener;"
DESK_TEXTVIEW = "Landroid/widget/TextView;"
DESK_ON_EDITOR = "Landroid/widget/TextView$OnEditorActionListener;"
DESK_KEYEVENT = "Landroid/view/KeyEvent;"
DESK_RUNNABLE = "Ljava/lang/Runnable;"
DESK_PENERIMA = "Lid/pla/equalizer/PenerimaAksi;"
DESK_BROADCAST_RECEIVER = "Landroid/content/BroadcastReceiver;"
DESK_CONTEXT = "Landroid/content/Context;"
# Kamera di dalam aplikasi sendiri (PlaMedia v4): pratinjau
# Camera2 di layar kita, bukan intent kamera bawaan HP.
# Kelas-kelas pendengar ini hanya jembatan callback Camera2/
# ImageReader/TextureView ke runtime native kita; sensor dan
# driver kamera milik HP/Android, layar dan alurnya buatan kita.
DESK_KAMERA_PENDENGAR = "Lid/pla/equalizer/PendengarKamera;"
DESK_SESI_KAMERA = "Lid/pla/equalizer/PendengarSesiKamera;"
DESK_GAMBAR_KAMERA = "Lid/pla/equalizer/PendengarGambarKamera;"
DESK_TANGKAP_KAMERA = "Lid/pla/equalizer/PendengarTangkapKamera;"
DESK_PRATINJAU_KAMERA = "Lid/pla/equalizer/PendengarPratinjauKamera;"
DESK_CAMERA_DEVICE = "Landroid/hardware/camera2/CameraDevice;"
DESK_CAMERA_STATE_CB = \
    "Landroid/hardware/camera2/CameraDevice$StateCallback;"
DESK_CAPTURE_SESSION = \
    "Landroid/hardware/camera2/CameraCaptureSession;"
DESK_SESSION_STATE_CB = \
    "Landroid/hardware/camera2/CameraCaptureSession$StateCallback;"
DESK_CAPTURE_CB = \
    "Landroid/hardware/camera2/CameraCaptureSession$CaptureCallback;"
DESK_CAPTURE_REQUEST = "Landroid/hardware/camera2/CaptureRequest;"
DESK_CAPTURE_FAILURE = "Landroid/hardware/camera2/CaptureFailure;"
DESK_IMAGE_READER = "Landroid/media/ImageReader;"
DESK_IMAGE_AVAILABLE = \
    "Landroid/media/ImageReader$OnImageAvailableListener;"
DESK_SURFACE_TEXTURE = "Landroid/graphics/SurfaceTexture;"
DESK_TEXTURE_LISTENER = \
    "Landroid/view/TextureView$SurfaceTextureListener;"


def _muat_pustaka_native(kelas):
    """<clinit>: System.loadLibrary("nusantara")."""
    kelas.tambah_metode(
        "<clinit>", "V", [],
        AKSES_STATIS | AKSES_KONSTRUKTOR,
        kode=Kode(registers=1, ins=0, outs=1, instruksi=[
            ("const-string", 0, "nusantara"),
            ("invoke-static",
             (DESK_SYSTEM, "loadLibrary", "V", (DESK_STRING,)), [0]),
            ("return-void",),
        ]),
    )


def _konstruktor(kelas, deskriptor_induk):
    kelas.tambah_metode(
        "<init>", "V", [],
        AKSES_PUBLIK | AKSES_KONSTRUKTOR,
        kode=Kode(registers=1, ins=1, outs=1, instruksi=[
            # Konstruktor induk WAJIB invoke-direct (seperti acuan
            # javac+d8), bukan invoke-super: verifier ART menolak
            # invoke-super ke <init> dan kelas gagal dimuat.
            ("invoke-direct", (deskriptor_induk, "<init>", "V", ()), [0]),
            ("return-void",),
        ]),
    )


def buat_dex_nusantara(package="id.pla.equalizer"):
    # Package aplikasi (v3): PlaEqualizer id.pla.equalizer,
    # PlaMedia id.pla.media. Deskriptor kelas kita mengikuti
    # package agar dua aplikasi tidak bentrok di HP.
    global DESK_MAIN, DESK_LAYANAN_EQ, DESK_SENTUH, DESK_PERMUKAAN
    global DESK_KLIK, DESK_ISI, DESK_SINKRON, DESK_TUNDA, DESK_TEKS
    global DESK_FOKUS, DESK_PENERIMA, DESK_SENSOR_PENDENGAR
    global DESK_KAMERA_PENDENGAR, DESK_SESI_KAMERA
    global DESK_GAMBAR_KAMERA, DESK_TANGKAP_KAMERA
    global DESK_PRATINJAU_KAMERA
    jalur = "L" + package.replace(".", "/") + "/"
    DESK_MAIN = jalur + "MainActivity;"
    DESK_LAYANAN_EQ = jalur + "LayananEq;"
    DESK_SENTUH = jalur + "PendengarSentuh;"
    DESK_PERMUKAAN = jalur + "PendengarPermukaan;"
    DESK_KLIK = jalur + "PendengarKlik;"
    DESK_ISI = jalur + "PendengarIsi;"
    DESK_SINKRON = jalur + "PendengarSinkron;"
    DESK_TUNDA = jalur + "PendengarTunda;"
    DESK_TEKS = jalur + "PendengarTeks;"
    DESK_FOKUS = jalur + "PendengarFokus;"
    DESK_PENERIMA = jalur + "PenerimaAksi;"
    DESK_SENSOR_PENDENGAR = jalur + "PendengarSensor;"
    DESK_KAMERA_PENDENGAR = jalur + "PendengarKamera;"
    DESK_SESI_KAMERA = jalur + "PendengarSesiKamera;"
    DESK_GAMBAR_KAMERA = jalur + "PendengarGambarKamera;"
    DESK_TANGKAP_KAMERA = jalur + "PendengarTangkapKamera;"
    DESK_PRATINJAU_KAMERA = jalur + "PendengarPratinjauKamera;"
    """classes.dex berisi MainActivity + LayananEq.

    Keduanya hanya jembatan tipis ke runtime native: semua logika
    (izin MediaProjection, tangkap suara, DSP, AudioTrack, gambar
    kolom) hidup di runtime C dan kode Nusantara, bukan di sini.
    """
    dex = PembangunDex()

    utama = dex.tambah_kelas(DESK_MAIN, DESK_ACTIVITY, AKSES_PUBLIK,
                             berkas_sumber="MainActivity.nus")
    _muat_pustaka_native(utama)
    _konstruktor(utama, DESK_ACTIVITY)
    utama.tambah_metode(
        "onCreate", "V", [DESK_BUNDLE], AKSES_TERLINDUNG,
        kode=Kode(registers=2, ins=2, outs=2, instruksi=[
            ("invoke-super",
             (DESK_ACTIVITY, "onCreate", "V", (DESK_BUNDLE,)), [0, 1]),
            ("invoke-virtual", (DESK_MAIN, "nativeMulai", "V", ()), [0]),
            ("return-void",),
        ]),
    )
    utama.tambah_metode(
        "onRequestPermissionsResult", "V",
        ["I", DESK_STRING_ARRAY, DESK_INT_ARRAY], AKSES_PUBLIK,
        kode=Kode(registers=4, ins=4, outs=4, instruksi=[
            ("invoke-super",
             (DESK_ACTIVITY, "onRequestPermissionsResult", "V",
              ("I", DESK_STRING_ARRAY, DESK_INT_ARRAY)),
             [0, 1, 2, 3]),
            ("invoke-virtual",
             (DESK_MAIN, "nativeHasilIzinRekam", "V",
              ("I", DESK_STRING_ARRAY, DESK_INT_ARRAY)),
             [0, 1, 2, 3]),
            ("return-void",),
        ]),
    )
    utama.tambah_metode(
        "onActivityResult", "V", ["I", "I", DESK_INTENT],
        AKSES_TERLINDUNG,
        kode=Kode(registers=4, ins=4, outs=4, instruksi=[
            ("invoke-super",
             (DESK_ACTIVITY, "onActivityResult", "V",
              ("I", "I", DESK_INTENT)), [0, 1, 2, 3]),
            ("invoke-virtual",
             (DESK_MAIN, "nativeHasilAktivitas", "V",
              ("I", "I", DESK_INTENT)), [0, 1, 2, 3]),
            ("return-void",),
        ]),
    )
    utama.tambah_metode(
        "onDestroy", "V", [], AKSES_TERLINDUNG,
        kode=Kode(registers=1, ins=1, outs=1, instruksi=[
            ("invoke-virtual", (DESK_MAIN, "nativeHancur", "V", ()), [0]),
            ("invoke-super", (DESK_ACTIVITY, "onDestroy", "V", ()), [0]),
            ("return-void",),
        ]),
    )
    utama.tambah_metode(
        "onBackPressed", "V", [], AKSES_PUBLIK,
        kode=Kode(registers=2, ins=1, outs=1, instruksi=[
            # Persis acuan Java (v21): if (!nativeKembali())
            # super.onBackPressed(); this di v1, hasil di v0,
            # if-nez +5 melewati invoke-super.
            ("invoke-virtual",
             (DESK_MAIN, "nativeKembali", "Z", ()), [1]),
            ("move-result", 0),
            ("if-nez", 0, "selesai"),
            ("invoke-super",
             (DESK_ACTIVITY, "onBackPressed", "V", ()), [1]),
            ("label", "selesai"),
            ("return-void",),
        ]),
    )
    utama.tambah_metode("nativeKembali", "Z", [],
                        AKSES_PUBLIK | AKSES_NATIVE)
    utama.tambah_metode("nativeMulai", "V", [],
                        AKSES_PUBLIK | AKSES_NATIVE)
    utama.tambah_metode(
        "nativeHasilAktivitas", "V", ["I", "I", DESK_INTENT],
        AKSES_PUBLIK | AKSES_NATIVE)
    utama.tambah_metode(
        "nativeHasilIzinRekam", "V",
        ["I", DESK_STRING_ARRAY, DESK_INT_ARRAY],
        AKSES_PUBLIK | AKSES_NATIVE)
    utama.tambah_metode("nativeHancur", "V", [],
                        AKSES_PUBLIK | AKSES_NATIVE)

    # LayananEq: foreground service tipe mediaPlayback yang menjaga
    # proses (dan efek global DynamicsProcessing mode Seketika)
    # tetap hidup saat aplikasi ditutup dari recents / layar
    # dikunci. Tanpa layanan ini efek lepas begitu proses mati.
    layanan_eq = dex.tambah_kelas(DESK_LAYANAN_EQ, DESK_SERVICE,
                                  AKSES_PUBLIK,
                                  berkas_sumber="LayananEq.nus")
    _muat_pustaka_native(layanan_eq)
    _konstruktor(layanan_eq, DESK_SERVICE)
    layanan_eq.tambah_metode(
        "onBind", DESK_IBINDER, [DESK_INTENT], AKSES_PUBLIK,
        kode=Kode(registers=2, ins=2, outs=0, instruksi=[
            ("const/4", 1, 0),
            ("return-object", 1),
        ]),
    )
    layanan_eq.tambah_metode(
        "onStartCommand", "I", [DESK_INTENT, "I", "I"], AKSES_PUBLIK,
        kode=Kode(registers=4, ins=4, outs=1, instruksi=[
            ("invoke-virtual",
             (DESK_LAYANAN_EQ, "nativeEqLayananMulai", "V", ()), [0]),
            # START_NOT_STICKY: bila sistem menghentikan layanan,
            # status harus jujur, bukan dimulai ulang diam-diam
            # tanpa efek yang menyala. Register persis acuan
            # javac+d8 (const/4 v1) — diaudit v13 sesudah crash
            # Nyalakan v12 di HP pengguna.
            ("const/4", 1, 2),  # START_NOT_STICKY
            ("return", 1),
        ]),
    )
    layanan_eq.tambah_metode(
        "onDestroy", "V", [], AKSES_PUBLIK,
        kode=Kode(registers=1, ins=1, outs=1, instruksi=[
            ("invoke-virtual",
             (DESK_LAYANAN_EQ, "nativeEqLayananHancur", "V", ()), [0]),
            ("invoke-super", (DESK_SERVICE, "onDestroy", "V", ()), [0]),
            ("return-void",),
        ]),
    )
    layanan_eq.tambah_metode("nativeEqLayananMulai", "V", [],
                             AKSES_PUBLIK | AKSES_NATIVE)
    layanan_eq.tambah_metode("nativeEqLayananHancur", "V", [],
                             AKSES_PUBLIK | AKSES_NATIVE)

    # PenerimaAksi: BroadcastReceiver aksi notifikasi
    # Matikan/Nyalakan (v30). onReceive meneruskan Context +
    # Intent ke native, bentuk persis acuan Java.
    penerima = dex.tambah_kelas(DESK_PENERIMA,
                                DESK_BROADCAST_RECEIVER,
                                AKSES_PUBLIK,
                                berkas_sumber="PenerimaAksi.nus")
    _muat_pustaka_native(penerima)
    _konstruktor(penerima, DESK_BROADCAST_RECEIVER)
    penerima.tambah_metode(
        "onReceive", "V", [DESK_CONTEXT, DESK_INTENT],
        AKSES_PUBLIK,
        kode=Kode(registers=3, ins=3, outs=3, instruksi=[
            ("invoke-virtual",
             (DESK_PENERIMA, "nativeAksiNotifikasi", "V",
              (DESK_CONTEXT, DESK_INTENT)), [0, 1, 2]),
            ("return-void",),
        ]),
    )
    penerima.tambah_metode("nativeAksiNotifikasi", "V",
                           [DESK_CONTEXT, DESK_INTENT],
                           AKSES_PUBLIK | AKSES_NATIVE)

    # Pendengar sentuh: View.OnTouchListener -> native.
    sentuh = dex.tambah_kelas(DESK_SENTUH, DESK_OBJECT, AKSES_PUBLIK,
                              berkas_sumber="PendengarSentuh.nus",
                              antarmuka=[DESK_ON_TOUCH])
    _muat_pustaka_native(sentuh)
    _konstruktor(sentuh, DESK_OBJECT)
    sentuh.tambah_metode(
        "onTouch", "Z", [DESK_VIEW, DESK_MOTION], AKSES_PUBLIK,
        kode=Kode(registers=4, ins=3, outs=3, instruksi=[
            # Register masuk (this, view, peristiwa) ada di
            # v1..v3 (ins di register terakhir); v0 lokal hasil.
            # Memakai v0 sebagai penerima = register belum
            # terinisialisasi -> VerifyError di ART, kelas
            # pendengar gagal dimuat dan sentuhan diam-diam
            # tidak pernah sampai ke native (temuan PlaBangun).
            ("invoke-virtual",
             (DESK_SENTUH, "nativeSentuh", "Z", (DESK_VIEW, DESK_MOTION)),
             [1, 2, 3]),
            ("move-result", 0),
            ("return", 0),
        ]),
    )
    sentuh.tambah_metode("nativeSentuh", "Z", [DESK_VIEW, DESK_MOTION],
                         AKSES_PUBLIK | AKSES_NATIVE)

    # Pendengar permukaan: SurfaceHolder.Callback -> native.
    permukaan = dex.tambah_kelas(
        DESK_PERMUKAAN, DESK_OBJECT, AKSES_PUBLIK,
        berkas_sumber="PendengarPermukaan.nus",
        antarmuka=[DESK_SURFACE_CB])
    _muat_pustaka_native(permukaan)
    _konstruktor(permukaan, DESK_OBJECT)
    permukaan.tambah_metode(
        "surfaceCreated", "V", [DESK_SURFACE_HOLDER], AKSES_PUBLIK,
        kode=Kode(registers=2, ins=2, outs=2, instruksi=[
            ("invoke-virtual",
             (DESK_PERMUKAAN, "nativeDibuat", "V",
              (DESK_SURFACE_HOLDER,)), [0, 1]),
            ("return-void",),
        ]),
    )
    permukaan.tambah_metode(
        "surfaceChanged", "V", [DESK_SURFACE_HOLDER, "I", "I", "I"],
        AKSES_PUBLIK,
        kode=Kode(registers=5, ins=5, outs=5, instruksi=[
            ("invoke-virtual",
             (DESK_PERMUKAAN, "nativeBerubah", "V",
              (DESK_SURFACE_HOLDER, "I", "I", "I")),
             [0, 1, 2, 3, 4]),
            ("return-void",),
        ]),
    )
    permukaan.tambah_metode(
        "surfaceDestroyed", "V", [DESK_SURFACE_HOLDER], AKSES_PUBLIK,
        kode=Kode(registers=2, ins=2, outs=2, instruksi=[
            ("invoke-virtual",
             (DESK_PERMUKAAN, "nativeHancur", "V",
              (DESK_SURFACE_HOLDER,)), [0, 1]),
            ("return-void",),
        ]),
    )
    permukaan.tambah_metode("nativeDibuat", "V", [DESK_SURFACE_HOLDER],
                            AKSES_PUBLIK | AKSES_NATIVE)
    permukaan.tambah_metode(
        "nativeBerubah", "V", [DESK_SURFACE_HOLDER, "I", "I", "I"],
        AKSES_PUBLIK | AKSES_NATIVE)
    permukaan.tambah_metode("nativeHancur", "V", [DESK_SURFACE_HOLDER],
                            AKSES_PUBLIK | AKSES_NATIVE)

    klik = dex.tambah_kelas(DESK_KLIK, DESK_OBJECT, AKSES_PUBLIK,
                            berkas_sumber="PendengarKlik.nus",
                            antarmuka=[DESK_ON_CLICK])
    _muat_pustaka_native(klik)
    _konstruktor(klik, DESK_OBJECT)
    klik.tambah_metode(
        "onClick", "V", [DESK_VIEW], AKSES_PUBLIK,
        kode=Kode(registers=2, ins=2, outs=2, instruksi=[
            ("invoke-virtual",
             (DESK_KLIK, "nativeKlik", "V", (DESK_VIEW,)), [0, 1]),
            ("return-void",),
        ]),
    )
    klik.tambah_metode("nativeKlik", "V", [DESK_VIEW],
                       AKSES_PUBLIK | AKSES_NATIVE)

    # PendengarIsi: TextView.OnEditorActionListener untuk
    # kotak isian angka EditText asli (v23). Bos mengetuk
    # kolom, mengetik angkanya sendiri, menekan Selesai/Enter;
    # onEditorAction meneruskan ke nativeIsi dan mengembalikan
    # boolean hasilnya (persis acuan Java: invoke-virtual,
    # move-result, return).
    isi = dex.tambah_kelas(DESK_ISI, DESK_OBJECT, AKSES_PUBLIK,
                           berkas_sumber="PendengarIsi.nus",
                           antarmuka=[DESK_ON_EDITOR])
    _muat_pustaka_native(isi)
    _konstruktor(isi, DESK_OBJECT)
    isi.tambah_metode(
        "onEditorAction", "Z", [DESK_TEXTVIEW, "I", DESK_KEYEVENT],
        AKSES_PUBLIK,
        kode=Kode(registers=5, ins=4, outs=4, instruksi=[
            # Register masuk (this, view, aksi, peristiwa)
            # ada di v1..v4; v0 lokal hasil. Pola lama memakai
            # v0 sebagai penerima (belum terinisialisasi)
            # sehingga ART menolak kelasnya dan aksi
            # Selesai/Enter diam-diam tidak pernah sampai
            # ke native (temuan PlaBangun).
            ("invoke-virtual",
             (DESK_ISI, "nativeIsi", "Z",
              (DESK_TEXTVIEW, "I", DESK_KEYEVENT)), [1, 2, 3, 4]),
            ("move-result", 0),
            ("return", 0),
        ]))
    isi.tambah_metode("nativeIsi", "Z",
                      [DESK_TEXTVIEW, "I", DESK_KEYEVENT],
                      AKSES_PUBLIK | AKSES_NATIVE)

    # PendengarSinkron: Runnable untuk menyinkronkan Button/EditText
    # asli di utas UI bila gambar() berjalan dari utas lain
    # (di-post lewat View.post dari native).
    sinkron = dex.tambah_kelas(DESK_SINKRON, DESK_OBJECT, AKSES_PUBLIK,
                               berkas_sumber="PendengarSinkron.nus",
                               antarmuka=[DESK_RUNNABLE])
    _muat_pustaka_native(sinkron)
    _konstruktor(sinkron, DESK_OBJECT)
    sinkron.tambah_metode(
        "run", "V", [], AKSES_PUBLIK,
        kode=Kode(registers=1, ins=1, outs=1, instruksi=[
            ("invoke-virtual",
             (DESK_SINKRON, "nativeSinkron", "V", ()), [0]),
            ("return-void",),
        ]),
    )
    sinkron.tambah_metode("nativeSinkron", "V", [],
                          AKSES_PUBLIK | AKSES_NATIVE)

    # PendengarTunda: Runnable Handler.postDelayed untuk memberi
    # jeda ~1 detik antara pengumuman tahap TalkBack dan dialog
    # sistem berikutnya (izin suara/notifikasi/bagikan layar),
    # agar pengumuman tidak bentrok dengan dialog.
    tunda = dex.tambah_kelas(DESK_TUNDA, DESK_OBJECT, AKSES_PUBLIK,
                             berkas_sumber="PendengarTunda.nus",
                             antarmuka=[DESK_RUNNABLE])
    _muat_pustaka_native(tunda)
    _konstruktor(tunda, DESK_OBJECT)
    tunda.tambah_metode(
        "run", "V", [], AKSES_PUBLIK,
        kode=Kode(registers=1, ins=1, outs=1, instruksi=[
            ("invoke-virtual",
             (DESK_TUNDA, "nativeTunda", "V", ()), [0]),
            ("return-void",),
        ]),
    )
    tunda.tambah_metode("nativeTunda", "V", [],
                        AKSES_PUBLIK | AKSES_NATIVE)

    # PendengarTeks: TextWatcher untuk kolom isian angka (v24).
    # Bos mengetik angka, tiap ketikan yang sah langsung
    # diterapkan real time lewat nativeTeks(slot, Editable),
    # tanpa menunggu Selesai/Enter/fokus hilang. Slot disimpan
    # di field agar native tahu kolom mana yang berubah.
    teks = dex.tambah_kelas(DESK_TEKS, DESK_OBJECT, AKSES_PUBLIK,
                            berkas_sumber="PendengarTeks.nus",
                            antarmuka=[DESK_TEXT_WATCHER])
    _muat_pustaka_native(teks)
    teks.tambah_field("slot", "I", AKSES_PUBLIK)
    teks.tambah_metode(
        "<init>", "V", ["I"],
        AKSES_PUBLIK | AKSES_KONSTRUKTOR,
        kode=Kode(registers=2, ins=2, outs=1, instruksi=[
            ("invoke-direct", (DESK_OBJECT, "<init>", "V", ()), [0]),
            ("iput", 1, 0, (DESK_TEKS, "slot", "I")),
            ("return-void",),
        ]))
    for nama_cb in ("beforeTextChanged", "onTextChanged"):
        teks.tambah_metode(
            nama_cb, "V", [DESK_CHARSEQ, "I", "I", "I"],
            AKSES_PUBLIK,
            kode=Kode(registers=5, ins=5, outs=0, instruksi=[
                ("return-void",),
            ]))
    teks.tambah_metode(
        "afterTextChanged", "V", [DESK_EDITABLE], AKSES_PUBLIK,
        kode=Kode(registers=4, ins=2, outs=3, instruksi=[
            # this=v2, editable=v3; slot dibaca ke v0 lalu
            # nativeTeks(slot, editable) di v2.
            ("iget", 0, 2, (DESK_TEKS, "slot", "I")),
            ("invoke-virtual",
             (DESK_TEKS, "nativeTeks", "V", ("I", DESK_EDITABLE)),
             [2, 0, 3]),
            ("return-void",),
        ]))
    teks.tambah_metode("nativeTeks", "V", ["I", DESK_EDITABLE],
                       AKSES_PUBLIK | AKSES_NATIVE)

    # PendengarFokus: View.OnFocusChangeListener (v24). Saat
    # fokus kolom hilang, isi kotak diterapkan/dikanonikkan
    # lewat nativeFokus; ketikan real time sudah menerapkan
    # lebih dulu, ini pengaman terakhirnya.
    fokus = dex.tambah_kelas(DESK_FOKUS, DESK_OBJECT, AKSES_PUBLIK,
                             berkas_sumber="PendengarFokus.nus",
                             antarmuka=[DESK_ON_FOCUS])
    _muat_pustaka_native(fokus)
    _konstruktor(fokus, DESK_OBJECT)
    fokus.tambah_metode(
        "onFocusChange", "V", [DESK_VIEW, "Z"], AKSES_PUBLIK,
        kode=Kode(registers=3, ins=3, outs=3, instruksi=[
            ("invoke-virtual",
             (DESK_FOKUS, "nativeFokus", "V", (DESK_VIEW, "Z")),
             [0, 1, 2]),
            ("return-void",),
        ]))
    fokus.tambah_metode("nativeFokus", "V", [DESK_VIEW, "Z"],
                        AKSES_PUBLIK | AKSES_NATIVE)

    # PendengarSensor: SensorEventListener -> native (v3.1).
    # Nilai sensor hidup hanya datang lewat pendengar ini;
    # nativeSensor menyimpan nilai terakhir per tipe sensor
    # dan sensor_baca membacanya. onAccuracyChanged kosong.
    sensor = dex.tambah_kelas(
        DESK_SENSOR_PENDENGAR, DESK_OBJECT, AKSES_PUBLIK,
        berkas_sumber="PendengarSensor.nus",
        antarmuka=[DESK_SENSOR_LISTENER])
    _muat_pustaka_native(sensor)
    _konstruktor(sensor, DESK_OBJECT)
    sensor.tambah_metode(
        "onSensorChanged", "V", [DESK_SENSOR_EVENT], AKSES_PUBLIK,
        kode=Kode(registers=2, ins=2, outs=2, instruksi=[
            ("invoke-virtual",
             (DESK_SENSOR_PENDENGAR, "nativeSensor", "V",
              (DESK_SENSOR_EVENT,)), [0, 1]),
            ("return-void",),
        ]))
    sensor.tambah_metode(
        "onAccuracyChanged", "V", [DESK_SENSOR, "I"], AKSES_PUBLIK,
        kode=Kode(registers=3, ins=3, outs=0, instruksi=[
            ("return-void",),
        ]))
    sensor.tambah_metode("nativeSensor", "V", [DESK_SENSOR_EVENT],
                         AKSES_PUBLIK | AKSES_NATIVE)

    # ---- Kamera di dalam aplikasi sendiri (PlaMedia v4) ----
    # Layar kamera buatan kita: pratinjau Camera2 di TextureView
    # kita, tombol Jepret kita, foto disimpan runtime kita ke
    # MediaStore. Bukan intent kamera bawaan Samsung/HP.
    # Sensor/driver kamera milik HP/Android (dinyatakan jujur),
    # kelas pendengar + alur + layarnya buatan kita.
    # Register masuk selalu di register TERAKHIR (temuan
    # PlaBangun): pola di bawah memakai v0/v1 hanya sebagai
    # lokal yang diisi const/4 sebelum invoke.
    kamera = dex.tambah_kelas(
        DESK_KAMERA_PENDENGAR, DESK_CAMERA_STATE_CB, AKSES_PUBLIK,
        berkas_sumber="PendengarKamera.nus")
    _muat_pustaka_native(kamera)
    _konstruktor(kamera, DESK_CAMERA_STATE_CB)
    # onOpened/onDisconnected(device) -> nativeKameraPeristiwa
    # (kode, device, 0); this=v2, device=v3, lokal v0=kode v1=0.
    for nama_cb, kode in (("onOpened", 1), ("onDisconnected", 2)):
        kamera.tambah_metode(
            nama_cb, "V", [DESK_CAMERA_DEVICE], AKSES_PUBLIK,
            kode=Kode(registers=4, ins=2, outs=4, instruksi=[
                ("const/4", 0, kode),
                ("const/4", 1, 0),
                ("invoke-virtual",
                 (DESK_KAMERA_PENDENGAR, "nativeKameraPeristiwa",
                  "V", ("I", DESK_CAMERA_DEVICE, "I")),
                 [2, 0, 3, 1]),
                ("return-void",),
            ]))
    # onError(device, error): this=v2, device=v3, error=v4.
    kamera.tambah_metode(
        "onError", "V", [DESK_CAMERA_DEVICE, "I"], AKSES_PUBLIK,
        kode=Kode(registers=5, ins=3, outs=4, instruksi=[
            ("const/4", 0, 3),
            ("invoke-virtual",
             (DESK_KAMERA_PENDENGAR, "nativeKameraPeristiwa",
              "V", ("I", DESK_CAMERA_DEVICE, "I")),
             [2, 0, 3, 4]),
            ("return-void",),
        ]))
    kamera.tambah_metode(
        "nativeKameraPeristiwa", "V",
        ["I", DESK_CAMERA_DEVICE, "I"],
        AKSES_PUBLIK | AKSES_NATIVE)

    sesi = dex.tambah_kelas(
        DESK_SESI_KAMERA, DESK_SESSION_STATE_CB, AKSES_PUBLIK,
        berkas_sumber="PendengarSesiKamera.nus")
    _muat_pustaka_native(sesi)
    _konstruktor(sesi, DESK_SESSION_STATE_CB)
    # onConfigured=1 / onConfigureFailed=2 (session):
    # this=v2, session=v3, lokal v0=kode.
    for nama_cb, kode in (("onConfigured", 1),
                          ("onConfigureFailed", 2)):
        sesi.tambah_metode(
            nama_cb, "V", [DESK_CAPTURE_SESSION], AKSES_PUBLIK,
            kode=Kode(registers=4, ins=2, outs=3, instruksi=[
                ("const/4", 0, kode),
                ("invoke-virtual",
                 (DESK_SESI_KAMERA, "nativeSesiKamera", "V",
                  ("I", DESK_CAPTURE_SESSION)),
                 [2, 0, 3]),
                ("return-void",),
            ]))
    sesi.tambah_metode("nativeSesiKamera", "V",
                       ["I", DESK_CAPTURE_SESSION],
                       AKSES_PUBLIK | AKSES_NATIVE)

    gambar_kamera = dex.tambah_kelas(
        DESK_GAMBAR_KAMERA, DESK_OBJECT, AKSES_PUBLIK,
        berkas_sumber="PendengarGambarKamera.nus",
        antarmuka=[DESK_IMAGE_AVAILABLE])
    _muat_pustaka_native(gambar_kamera)
    _konstruktor(gambar_kamera, DESK_OBJECT)
    gambar_kamera.tambah_metode(
        "onImageAvailable", "V", [DESK_IMAGE_READER], AKSES_PUBLIK,
        kode=Kode(registers=2, ins=2, outs=2, instruksi=[
            ("invoke-virtual",
             (DESK_GAMBAR_KAMERA, "nativeGambarKamera", "V",
              (DESK_IMAGE_READER,)), [0, 1]),
            ("return-void",),
        ]))
    gambar_kamera.tambah_metode(
        "nativeGambarKamera", "V", [DESK_IMAGE_READER],
        AKSES_PUBLIK | AKSES_NATIVE)

    tangkap = dex.tambah_kelas(
        DESK_TANGKAP_KAMERA, DESK_CAPTURE_CB, AKSES_PUBLIK,
        berkas_sumber="PendengarTangkapKamera.nus")
    _muat_pustaka_native(tangkap)
    _konstruktor(tangkap, DESK_CAPTURE_CB)
    tangkap.tambah_metode(
        "onCaptureFailed", "V",
        [DESK_CAPTURE_SESSION, DESK_CAPTURE_REQUEST,
         DESK_CAPTURE_FAILURE], AKSES_PUBLIK,
        kode=Kode(registers=4, ins=4, outs=1, instruksi=[
            ("invoke-virtual",
             (DESK_TANGKAP_KAMERA, "nativeTangkapGagal", "V", ()),
             [0]),
            ("return-void",),
        ]))
    tangkap.tambah_metode("nativeTangkapGagal", "V", [],
                          AKSES_PUBLIK | AKSES_NATIVE)

    pratinjau = dex.tambah_kelas(
        DESK_PRATINJAU_KAMERA, DESK_OBJECT, AKSES_PUBLIK,
        berkas_sumber="PendengarPratinjauKamera.nus",
        antarmuka=[DESK_TEXTURE_LISTENER])
    _muat_pustaka_native(pratinjau)
    _konstruktor(pratinjau, DESK_OBJECT)
    for nama_cb, nama_native in (
            ("onSurfaceTextureAvailable", "nativePratinjauSiap"),
            ("onSurfaceTextureSizeChanged",
             "nativePratinjauUkuran")):
        pratinjau.tambah_metode(
            nama_cb, "V", [DESK_SURFACE_TEXTURE, "I", "I"],
            AKSES_PUBLIK,
            kode=Kode(registers=4, ins=4, outs=4, instruksi=[
                ("invoke-virtual",
                 (DESK_PRATINJAU_KAMERA, nama_native, "V",
                  (DESK_SURFACE_TEXTURE, "I", "I")),
                 [0, 1, 2, 3]),
                ("return-void",),
            ]))
        pratinjau.tambah_metode(
            nama_native, "V", [DESK_SURFACE_TEXTURE, "I", "I"],
            AKSES_PUBLIK | AKSES_NATIVE)
    # onSurfaceTextureDestroyed(texture) -> boolean native:
    # this=v1, texture=v2, v0 lokal hasil.
    pratinjau.tambah_metode(
        "onSurfaceTextureDestroyed", "Z", [DESK_SURFACE_TEXTURE],
        AKSES_PUBLIK,
        kode=Kode(registers=3, ins=2, outs=2, instruksi=[
            ("invoke-virtual",
             (DESK_PRATINJAU_KAMERA, "nativePratinjauHancur", "Z",
              (DESK_SURFACE_TEXTURE,)), [1, 2]),
            ("move-result", 0),
            ("return", 0),
        ]))
    pratinjau.tambah_metode(
        "nativePratinjauHancur", "Z", [DESK_SURFACE_TEXTURE],
        AKSES_PUBLIK | AKSES_NATIVE)
    pratinjau.tambah_metode(
        "onSurfaceTextureUpdated", "V", [DESK_SURFACE_TEXTURE],
        AKSES_PUBLIK,
        kode=Kode(registers=2, ins=2, outs=0, instruksi=[
            ("return-void",),
        ]))

    return dex.bangun()


def main():
    parser = argparse.ArgumentParser(
        description="Penulis DEX Nusantara (kelas MainActivity + "
                    "LayananEq, tanpa Java)")
    parser.add_argument("--out", required=True,
                        help="berkas classes.dex yang ditulis")
    parser.add_argument("--package", default="id.pla.equalizer",
                        help="package aplikasi (PlaMedia: "
                             "id.pla.media)")
    args = parser.parse_args()
    data = buat_dex_nusantara(args.package)
    with open(args.out, "wb") as f:
        f.write(data)
    print("DEX ditulis: %s (%d byte)" % (args.out, len(data)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
