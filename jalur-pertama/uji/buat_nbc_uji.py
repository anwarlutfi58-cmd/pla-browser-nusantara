#!/usr/bin/env python3
"""Pembuat bytecode .nbc uji untuk VM C, ditulis tangan sesuai
SPESIFIKASI.md (bukan memakai kompiler Python, agar VM C diuji
terhadap formatnya langsung). Menguji aritmetika, rekursi, daftar,
teks, perulangan, variabel global __awal, dan semantik khusus.
"""
import struct
import sys

OP = {
    "PUSH_CONST": 0, "POP": 1, "DUP": 2, "LOAD_VAR": 3, "STORE_VAR": 4,
    "DECLARE_VAR": 5, "ADD": 6, "SUB": 7, "MUL": 8, "DIV": 9, "MOD": 10,
    "NEG": 11, "NOT": 12, "EQ": 13, "NE": 14, "LT": 15, "LE": 16,
    "GT": 17, "GE": 18, "JUMP": 19, "JUMP_IF_FALSE": 20,
    "JUMP_IF_TRUE": 21, "CALL_FUNC": 22, "CALL_BUILTIN": 23,
    "RETURN": 24, "BUILD_LIST": 25, "INDEX": 26, "STORE_INDEX": 27,
    "CALL_HOST": 28, "TRY_BEGIN": 35, "TRY_END": 36,
}

konstanta = []


def konst(nilai):
    for i, k in enumerate(konstanta):
        if type(k) is type(nilai) and k == nilai:
            return i
    konstanta.append(nilai)
    return len(konstanta) - 1


class Fungsi:
    def __init__(self, nama, param):
        self.nama = nama
        self.param = param
        self.kode = []      # (opcode, operand) operand boleh ("label", nama)
        self.label = {}

    def tandai(self, nama):
        self.label[nama] = len(self.kode)

    def emit(self, op, operand=0):
        self.kode.append((OP[op], operand))


def dorong(f, nilai):
    f.emit("PUSH_CONST", konst(nilai))


def muat(f, nama):
    f.emit("LOAD_VAR", konst(nama))


def simpan(f, nama):
    f.emit("STORE_VAR", konst(nama))


def deklarasi(f, nama):
    f.emit("DECLARE_VAR", konst(nama))


def bawaan(f, nama, argc):
    f.emit("CALL_BUILTIN", (konst(nama) << 8) | argc)


def cetak(f, argc):
    bawaan(f, "cetak", argc)
    f.emit("POP")


# --- __awal: variabel global ---
awal = Fungsi("__awal", [])
dorong(awal, 41.0)
deklarasi(awal, "global_uji")
dorong(awal, None)
awal.emit("RETURN")

# --- faktorial: rekursi ---
faktorial = Fungsi("faktorial", ["n"])
muat(faktorial, "n")
dorong(faktorial, 1.0)
faktorial.emit("LE")
faktorial.emit("JUMP_IF_FALSE", ("label", "rekursi"))
dorong(faktorial, 1.0)
faktorial.emit("RETURN")
faktorial.tandai("rekursi")
muat(faktorial, "n")
muat(faktorial, "n")
dorong(faktorial, 1.0)
faktorial.emit("SUB")
faktorial.emit("CALL_FUNC", ("fungsi", "faktorial", 1))
faktorial.emit("MUL")
faktorial.emit("RETURN")

# --- utama ---
u = Fungsi("utama", [])
dorong(u, "mulai")
dorong(u, 1.0)
dorong(u, 2.0)
dorong(u, 3.0)
u.emit("MUL")
u.emit("ADD")
cetak(u, 2)

dorong(u, 10.0)
u.emit("CALL_FUNC", ("fungsi", "faktorial", 1))
cetak(u, 1)

# daftar
dorong(u, 10.0); dorong(u, 20.0); dorong(u, 30.0)
u.emit("BUILD_LIST", 3)
deklarasi(u, "d")
muat(u, "d"); dorong(u, 1.0); dorong(u, 99.0)
u.emit("STORE_INDEX"); u.emit("POP")
muat(u, "d"); dorong(u, 40.0)
bawaan(u, "tambah", 2); u.emit("POP")
muat(u, "d"); bawaan(u, "panjang", 1)
muat(u, "d"); dorong(u, 1.0); u.emit("INDEX")
muat(u, "d")
cetak(u, 3)

# teks
dorong(u, "Nus"); dorong(u, "antara"); u.emit("ADD")
deklarasi(u, "s")
muat(u, "s")
muat(u, "s"); bawaan(u, "panjang", 1)
muat(u, "s"); dorong(u, 0.0); u.emit("INDEX")
cetak(u, 3)

# perulangan selama: jumlah 1..100
dorong(u, 0.0); deklarasi(u, "total")
dorong(u, 0.0); deklarasi(u, "i")
u.tandai("ulang")
muat(u, "i"); dorong(u, 100.0); u.emit("LT")
u.emit("JUMP_IF_FALSE", ("label", "selesai_ulang"))
muat(u, "i"); dorong(u, 1.0); u.emit("ADD"); simpan(u, "i")
muat(u, "total"); muat(u, "i"); u.emit("ADD"); simpan(u, "total")
u.emit("JUMP", ("label", "ulang"))
u.tandai("selesai_ulang")
muat(u, "total")
cetak(u, 1)

# global dari __awal
muat(u, "global_uji"); dorong(u, 1.0); u.emit("ADD")
cetak(u, 1)

# semantik khusus: fmod, bagi nol tertangkap (v3: pembagian
# nol melempar galat, handler menerima nilainya), EQ peka jenis
dorong(u, 7.0); dorong(u, 3.0); u.emit("MOD")
dorong(u, -7.0); dorong(u, 3.0); u.emit("MOD")
u.emit("TRY_BEGIN", ("label", "tangkap_bagi_nol"))
dorong(u, 7.0); dorong(u, 0.0); u.emit("DIV")
u.emit("TRY_END")
u.emit("JUMP", ("label", "lewat_bagi_nol"))
u.tandai("tangkap_bagi_nol")
u.emit("POP")  # buang nilai galat yang dilempar
dorong(u, "tertangkap")
u.tandai("lewat_bagi_nol")
dorong(u, True); dorong(u, 1.0); u.emit("EQ")
dorong(u, True); dorong(u, True); u.emit("EQ")
cetak(u, 5)

# bulat setengah menjauhi nol, teks(), angka()
dorong(u, 2.5); bawaan(u, "bulat", 1)
dorong(u, -2.5); bawaan(u, "bulat", 1)
dorong(u, 50.0); bawaan(u, "teks", 1)
dorong(u, "3.5"); bawaan(u, "angka", 1); dorong(u, 1.0); u.emit("ADD")
cetak(u, 4)

# indeks luar jangkauan -> kosong; host tak terdaftar -> 0
muat(u, "d"); dorong(u, 99.0); u.emit("INDEX")
u.emit("CALL_HOST", (konst("tidak_ada") << 8) | 0)
cetak(u, 2)

dorong(u, "selesai")
cetak(u, 1)
dorong(u, None)
u.emit("RETURN")

fungsi_semua = [awal, faktorial, u]
indeks_fungsi = {f.nama: i for i, f in enumerate(fungsi_semua)}

# alamat masuk tiap fungsi
alamat = {}
posisi = 0
for f in fungsi_semua:
    alamat[f.nama] = posisi
    posisi += len(f.kode)

keluar = bytearray(b"NUS1")
keluar += struct.pack("<I", len(konstanta))
for k in konstanta:
    if k is None:
        keluar += struct.pack("<B", 3)
    elif isinstance(k, bool):
        keluar += struct.pack("<BB", 2, 1 if k else 0)
    elif isinstance(k, float):
        keluar += struct.pack("<Bd", 0, k)
    else:
        b = k.encode("utf-8")
        keluar += struct.pack("<BI", 1, len(b)) + b
keluar += struct.pack("<I", len(fungsi_semua))
for f in fungsi_semua:
    b = f.nama.encode()
    keluar += struct.pack("<I", len(b)) + b
    keluar += struct.pack("<I", len(f.param))
    for p in f.param:
        b = p.encode()
        keluar += struct.pack("<I", len(b)) + b
    keluar += struct.pack("<I", alamat[f.nama])

instruksi = []
for f in fungsi_semua:
    for op, operand in f.kode:
        if isinstance(operand, tuple) and operand[0] == "label":
            operand = alamat[f.nama] + f.label[operand[1]]
        elif isinstance(operand, tuple) and operand[0] == "fungsi":
            operand = (indeks_fungsi[operand[1]] << 8) | operand[2]
        instruksi.append((op, operand))
keluar += struct.pack("<I", len(instruksi))
for op, operand in instruksi:
    keluar += struct.pack("<Bi", op, operand)

tujuan = sys.argv[1] if len(sys.argv) > 1 else "/tmp/uji.nbc"
with open(tujuan, "wb") as berkas:
    berkas.write(keluar)
print(f"ditulis {tujuan}: {len(keluar)} byte, {len(konstanta)} konstanta, "
      f"{len(instruksi)} instruksi")
