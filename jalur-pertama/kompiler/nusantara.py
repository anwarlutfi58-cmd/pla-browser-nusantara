#!/usr/bin/env python3
"""Bahasa Nusantara — kompiler dan mesin virtual, dibuat dari nol.

Tanpa pustaka luar (hanya pustaka standar Python untuk alat kompiler ini).
Bahasa: kata kunci Bahasa Indonesia. Kompiler menghasilkan bytecode .nbc
persis format SPESIFIKASI.md; VM di berkas ini menjalankan bytecode itu.

Konvensi inisialisasi: pernyataan tingkat atas (mis. `isi jumlah_band = 16`)
dikompilasi menjadi fungsi sintetis `__awal` yang dijalankan VM sekali
saat VM dibuat, sebelum `utama()` dipanggil. Runtime lain (mis. C/Android)
wajib melakukan hal yang sama agar variabel global terisi.

Pemakaian CLI:
    python3 nusantara.py compile masuk.nus keluar.nbc
    python3 nusantara.py run masuk.nus
    python3 nusantara.py run-bytecode masuk.nbc
    python3 nusantara.py format masuk.nus [--tulis]
    python3 nusantara.py periksa masuk.nus

Bahasa v2 menambah kelas/objek, fungsi bersarang (closure),
kamus, pesan kesalahan berberkas+baris, pemformat, dan pemeriksa.
Bahasa v3 menambah penanganan kesalahan coba/tangkap/lempar dan
pustaka bawaan tanpa internet (teks, angka, tanggal UTC, berkas).
"""

import math
import os
import re
import struct
import sys
import time

__all__ = ["compile_source", "gabung_modul", "VM", "NusantaraError",
           "BUILTIN_NAMES", "OPCODES", "format_source", "periksa_source"]


class NusantaraError(Exception):
    """Kesalahan bahasa Nusantara (Bahasa Indonesia, berkas + baris).

    Atribut baris/berkas/pesan terpisah agar alat bantu bisa
    menampilkannya; str() memuat ketiganya.
    """

    def __init__(self, pesan, baris=None, berkas=None):
        self.pesan = pesan
        self.baris = baris
        self.berkas = berkas
        teks = pesan
        if baris is not None and not pesan.startswith("Baris "):
            teks = f"Baris {baris}: {pesan}"
        if berkas:
            teks = f"{berkas}: {teks}"
        super().__init__(teks)


# ---------------------------------------------------------------------------
# Lexer
# ---------------------------------------------------------------------------

KEYWORDS = {
    "isi", "fungsi", "kembali", "jika", "kalau", "tidak", "selama",
    "untuk", "dalam", "dan", "atau", "bukan", "benar", "salah", "kosong",
    "kelas", "turunan", "dari", "ini", "baru",
    "coba", "tangkap", "lempar",
}

_TWO_CHAR = {"==", "!=", "<=", ">="}
_ONE_CHAR = set("+-*/%<>=(){}[],;:.")


class Token:
    __slots__ = ("kind", "value", "line")

    def __init__(self, kind, value, line):
        self.kind = kind      # 'angka' | 'teks' | 'nama' | 'simbol' | 'akhir'
        self.value = value
        self.line = line

    def __repr__(self):
        return f"Token({self.kind!r}, {self.value!r}, baris={self.line})"


def _lex(source):
    tokens = []
    i = 0
    line = 1
    n = len(source)
    while i < n:
        c = source[i]
        if c == "\n":
            line += 1
            i += 1
            continue
        if c in " \t\r":
            i += 1
            continue
        if source.startswith("//", i):
            while i < n and source[i] != "\n":
                i += 1
            continue
        if c.isdigit() or (c == "." and i + 1 < n and source[i + 1].isdigit()):
            start = i
            seen_dot = False
            while i < n and (source[i].isdigit() or source[i] == "."):
                if source[i] == ".":
                    if seen_dot:
                        break
                    seen_dot = True
                i += 1
            text = source[start:i]
            try:
                value = float(text)
            except ValueError:
                raise NusantaraError(f"angka tidak sah '{text}'", baris=line)
            tokens.append(Token("angka", value, line))
            continue
        if c == '"':
            start_line = line
            i += 1
            chars = []
            while True:
                if i >= n:
                    raise NusantaraError(f"teks tidak ditutup dengan tanda kutip", baris=start_line)
                ch = source[i]
                if ch == '"':
                    i += 1
                    break
                if ch == "\n":
                    raise NusantaraError(f"teks tidak boleh pindah baris", baris=start_line)
                if ch == "\\":
                    i += 1
                    if i >= n:
                        raise NusantaraError(f"escape teks tidak lengkap", baris=start_line)
                    esc = source[i]
                    chars.append({"n": "\n", "t": "\t", '"': '"',
                                  "\\": "\\"}.get(esc, esc))
                    i += 1
                    continue
                chars.append(ch)
                i += 1
            tokens.append(Token("teks", "".join(chars), start_line))
            continue
        if c.isalpha() or c == "_":
            start = i
            while i < n and (source[i].isalnum() or source[i] == "_"):
                i += 1
            tokens.append(Token("nama", source[start:i], line))
            continue
        two = source[i:i + 2]
        if two in _TWO_CHAR:
            tokens.append(Token("simbol", two, line))
            i += 2
            continue
        if c in _ONE_CHAR:
            tokens.append(Token("simbol", c, line))
            i += 1
            continue
        raise NusantaraError(f"karakter tidak dikenal '{c}'", baris=line)
    tokens.append(Token("akhir", None, line))
    return tokens


# ---------------------------------------------------------------------------
# Parser — menghasilkan AST berupa tuple (jenis, ...)
# ---------------------------------------------------------------------------

class _Parser:
    def __init__(self, tokens):
        self.tokens = tokens
        self.pos = 0

    def peek(self, ahead=0):
        idx = min(self.pos + ahead, len(self.tokens) - 1)
        return self.tokens[idx]

    def advance(self):
        tok = self.tokens[self.pos]
        if self.pos < len(self.tokens) - 1:
            self.pos += 1
        return tok

    def error(self, pesan, tok=None):
        tok = tok or self.peek()
        raise NusantaraError(pesan, baris=tok.line)

    def at_symbol(self, sym):
        t = self.peek()
        return t.kind == "simbol" and t.value == sym

    def at_keyword(self, word):
        t = self.peek()
        return t.kind == "nama" and t.value == word

    def expect_symbol(self, sym):
        if not self.at_symbol(sym):
            self.error(f"diharapkan '{sym}', ditemukan {self._describe()}")
        return self.advance()

    def expect_keyword(self, word):
        if not self.at_keyword(word):
            self.error(f"diharapkan '{word}', ditemukan {self._describe()}")
        return self.advance()

    def expect_name(self, what="nama"):
        t = self.peek()
        if t.kind != "nama" or t.value in KEYWORDS:
            self.error(f"diharapkan {what}, ditemukan {self._describe()}")
        return self.advance()

    def _describe(self):
        t = self.peek()
        if t.kind == "akhir":
            return "akhir berkas"
        return f"'{t.value}'"

    def skip_semicolons(self):
        while self.at_symbol(";"):
            self.advance()

    # -- program & pernyataan ------------------------------------------------

    def parse_program(self):
        items = []
        self.skip_semicolons()
        while self.peek().kind != "akhir":
            if self.at_keyword("fungsi"):
                items.append(self.parse_function())
            elif self.at_keyword("kelas"):
                items.append(self.parse_class())
            else:
                items.append(self.parse_statement(top_level=True))
            self.skip_semicolons()
        return items

    def parse_params(self):
        self.expect_symbol("(")
        params = []
        if not self.at_symbol(")"):
            while True:
                params.append(self.expect_name("nama parameter").value)
                if self.at_symbol(","):
                    self.advance()
                    continue
                break
        self.expect_symbol(")")
        return params

    def parse_function(self, nama_wajib=True):
        tok = self.expect_keyword("fungsi")
        if nama_wajib:
            name = self.expect_name("nama fungsi").value
        elif self.peek().kind == "nama" and self.peek().value not in KEYWORDS:
            name = self.advance().value
        else:
            name = None
        params = self.parse_params()
        body = self.parse_block()
        return ("fungsi", name, params, body, tok.line)

    def parse_class(self):
        tok = self.expect_keyword("kelas")
        name = self.expect_name("nama kelas").value
        parent = None
        if self.at_keyword("turunan"):
            self.advance()
            if self.at_keyword("dari"):
                self.advance()
            parent = self.expect_name("nama kelas induk").value
        self.expect_symbol("{")
        members = []
        self.skip_semicolons()
        while not self.at_symbol("}"):
            if self.peek().kind == "akhir":
                self.error("kelas tidak ditutup dengan '}'")
            if self.at_keyword("isi"):
                members.append(self.parse_statement())
            elif self.at_keyword("fungsi"):
                members.append(self.parse_function())
            else:
                self.error("di dalam kelas hanya boleh 'isi' bidang "
                           "atau 'fungsi' metode")
            self.skip_semicolons()
        self.expect_symbol("}")
        return ("kelas", name, parent, members, tok.line)

    def parse_block(self):
        self.expect_symbol("{")
        stmts = []
        self.skip_semicolons()
        while not self.at_symbol("}"):
            if self.peek().kind == "akhir":
                self.error("blok tidak ditutup dengan '}'")
            stmts.append(self.parse_statement())
            self.skip_semicolons()
        self.expect_symbol("}")
        return stmts

    def parse_statement(self, top_level=False):
        if self.at_keyword("fungsi"):
            return self.parse_function()
        if self.at_keyword("kelas"):
            return self.parse_class()
        if self.at_keyword("isi"):
            tok = self.advance()
            name = self.expect_name("nama variabel").value
            value = None
            if self.at_symbol("="):
                self.advance()
                value = self.parse_expr()
            return ("isi", name, value, tok.line)
        if self.at_keyword("jika"):
            return self.parse_if()
        if self.at_keyword("selama"):
            tok = self.advance()
            cond = self.parse_expr()
            body = self.parse_block()
            return ("selama", cond, body, tok.line)
        if self.at_keyword("untuk"):
            tok = self.advance()
            var = self.expect_name("nama variabel perulangan").value
            self.expect_keyword("dalam")
            iterable = self.parse_expr()
            body = self.parse_block()
            return ("untuk", var, iterable, body, tok.line)
        if self.at_keyword("coba"):
            tok = self.advance()
            badan_coba = self.parse_block()
            self.expect_keyword("tangkap")
            var = self.expect_name("nama variabel tangkap").value
            badan_tangkap = self.parse_block()
            return ("coba", badan_coba, var, badan_tangkap, tok.line)
        if self.at_keyword("lempar"):
            tok = self.advance()
            return ("lempar", self.parse_expr(), tok.line)
        if self.at_keyword("kembali"):
            tok = self.advance()
            value = None
            nxt = self.peek()
            # Nilai kembali hanya diambil bila sebaris dan bukan '}'/';'.
            if (nxt.line == tok.line and nxt.kind != "akhir"
                    and not (nxt.kind == "simbol" and nxt.value in ("}", ";"))):
                value = self.parse_expr()
            return ("kembali", value, tok.line)
        if self.at_symbol("{"):
            line = self.peek().line
            return ("blok", self.parse_block(), line)
        # Pernyataan ekspresi atau penugasan.
        expr = self.parse_expr()
        if self.at_symbol("="):
            eq = self.advance()
            if expr[0] not in ("var", "indeks", "titik"):
                self.error("sisi kiri penugasan harus variabel, indeks, "
                           "atau bidang objek (objek.bidang)", eq)
            value = self.parse_expr()
            return ("tugas", expr, value, eq.line)
        return ("ekspr", expr, expr[-1] if isinstance(expr[-1], int) else 0)

    def parse_if(self):
        tok = self.expect_keyword("jika")
        cond = self.parse_expr()
        then = self.parse_block()
        otherwise = None
        if self.at_keyword("kalau"):
            self.advance()
            self.expect_keyword("tidak")
            if self.at_keyword("jika"):
                otherwise = [self.parse_if()]
            else:
                otherwise = self.parse_block()
        return ("jika", cond, then, otherwise, tok.line)

    # -- ekspresi -------------------------------------------------------------

    def parse_expr(self):
        return self.parse_or()

    def parse_or(self):
        left = self.parse_and()
        while self.at_keyword("atau"):
            tok = self.advance()
            left = ("atau", left, self.parse_and(), tok.line)
        return left

    def parse_and(self):
        left = self.parse_equality()
        while self.at_keyword("dan"):
            tok = self.advance()
            left = ("dan", left, self.parse_equality(), tok.line)
        return left

    def parse_equality(self):
        left = self.parse_comparison()
        while self.peek().kind == "simbol" and self.peek().value in ("==", "!="):
            tok = self.advance()
            left = ("bin", tok.value, left, self.parse_comparison(), tok.line)
        return left

    def parse_comparison(self):
        left = self.parse_additive()
        while self.peek().kind == "simbol" and self.peek().value in ("<", "<=", ">", ">="):
            tok = self.advance()
            left = ("bin", tok.value, left, self.parse_additive(), tok.line)
        return left

    def parse_additive(self):
        left = self.parse_multiplicative()
        while self.peek().kind == "simbol" and self.peek().value in ("+", "-"):
            tok = self.advance()
            left = ("bin", tok.value, left, self.parse_multiplicative(), tok.line)
        return left

    def parse_multiplicative(self):
        left = self.parse_unary()
        while self.peek().kind == "simbol" and self.peek().value in ("*", "/", "%"):
            tok = self.advance()
            left = ("bin", tok.value, left, self.parse_unary(), tok.line)
        return left

    def parse_unary(self):
        if self.at_keyword("bukan"):
            tok = self.advance()
            return ("bukan", self.parse_unary(), tok.line)
        if self.at_symbol("-"):
            tok = self.advance()
            return ("neg", self.parse_unary(), tok.line)
        if self.at_symbol("+"):
            self.advance()
            return self.parse_unary()
        if self.at_keyword("baru"):
            # baru Nama(...) sama dengan Nama(...)
            self.advance()
            return self.parse_unary()
        return self.parse_postfix()

    def parse_args(self):
        self.expect_symbol("(")
        args = []
        if not self.at_symbol(")"):
            while True:
                args.append(self.parse_expr())
                if self.at_symbol(","):
                    self.advance()
                    continue
                break
        self.expect_symbol(")")
        return args

    def parse_postfix(self):
        expr = self.parse_primary()
        while True:
            if self.at_symbol("["):
                tok = self.advance()
                index = self.parse_expr()
                self.expect_symbol("]")
                expr = ("indeks", expr, index, tok.line)
            elif self.at_symbol("."):
                tok = self.advance()
                attr = self.peek()
                if attr.kind != "nama":
                    self.error("diharapkan nama bidang sesudah '.'")
                self.advance()
                expr = ("titik", expr, attr.value, tok.line)
            elif self.at_symbol("("):
                line = self.peek().line
                args = self.parse_args()
                expr = ("panggil_nilai", expr, args, line)
            else:
                break
        return expr

    def parse_primary(self):
        tok = self.peek()
        if tok.kind == "angka":
            self.advance()
            return ("angka", tok.value, tok.line)
        if tok.kind == "teks":
            self.advance()
            return ("teks", tok.value, tok.line)
        if tok.kind == "nama":
            word = tok.value
            if word == "benar":
                self.advance()
                return ("benar", tok.line)
            if word == "salah":
                self.advance()
                return ("salah", tok.line)
            if word == "kosong":
                self.advance()
                return ("kosong", tok.line)
            if word == "ini":
                self.advance()
                return ("var", "ini", tok.line)
            if word == "fungsi":
                return self.parse_function(nama_wajib=False)
            if word in KEYWORDS:
                self.error(f"kata kunci '{word}' tidak boleh dipakai di sini")
            self.advance()
            if self.at_symbol("("):
                args = self.parse_args()
                return ("panggil", word, args, tok.line)
            return ("var", word, tok.line)
        if self.at_symbol("("):
            self.advance()
            expr = self.parse_expr()
            self.expect_symbol(")")
            return expr
        if self.at_symbol("["):
            line = tok.line
            self.advance()
            items = []
            if not self.at_symbol("]"):
                while True:
                    items.append(self.parse_expr())
                    if self.at_symbol(","):
                        self.advance()
                        if self.at_symbol("]"):
                            break
                        continue
                    break
            self.expect_symbol("]")
            return ("daftar", items, line)
        if self.at_symbol("{"):
            # Kamus: {"nama": nilai, kunci: nilai}
            line = tok.line
            self.advance()
            pairs = []
            if not self.at_symbol("}"):
                while True:
                    ktok = self.peek()
                    if ktok.kind == "teks":
                        self.advance()
                        key = ktok.value
                    elif ktok.kind == "nama" and ktok.value not in KEYWORDS:
                        self.advance()
                        key = ktok.value
                    else:
                        self.error("kunci kamus harus teks atau nama")
                    self.expect_symbol(":")
                    pairs.append((key, self.parse_expr()))
                    if self.at_symbol(","):
                        self.advance()
                        if self.at_symbol("}"):
                            break
                        continue
                    break
            self.expect_symbol("}")
            return ("kamus", pairs, line)
        self.error(f"diharapkan ekspresi, ditemukan {self._describe()}")


# ---------------------------------------------------------------------------
# Kompiler ke bytecode .nbc (format persis SPESIFIKASI.md)
# ---------------------------------------------------------------------------

OPCODES = {
    "PUSH_CONST": 0, "POP": 1, "DUP": 2, "LOAD_VAR": 3, "STORE_VAR": 4,
    "DECLARE_VAR": 5, "ADD": 6, "SUB": 7, "MUL": 8, "DIV": 9, "MOD": 10,
    "NEG": 11, "NOT": 12, "EQ": 13, "NE": 14, "LT": 15, "LE": 16,
    "GT": 17, "GE": 18, "JUMP": 19, "JUMP_IF_FALSE": 20,
    "JUMP_IF_TRUE": 21, "CALL_FUNC": 22, "CALL_BUILTIN": 23, "RETURN": 24,
    "BUILD_LIST": 25, "INDEX": 26, "STORE_INDEX": 27, "CALL_HOST": 28,
    # v2: kamus, kelas/objek, closure
    "BUILD_DICT": 29, "GET_ATTR": 30, "SET_ATTR": 31,
    "MAKE_CLOSURE": 32, "CALL_VALUE": 33, "BUILD_CLASS": 34,
    # v3: penanganan kesalahan
    "TRY_BEGIN": 35, "TRY_END": 36, "THROW": 37,
}

BUILTIN_NAMES = {
    "cetak", "panjang", "teks", "angka", "rentang", "tambah", "mutlak",
    "akar", "pangkat", "lantai", "bulat", "min", "maks", "sinus", "kosinus",
    "kamus", "hapus", "kunci", "ada",
    # v3: pustaka tanpa internet (teks, angka, tanggal, berkas)
    "huruf_besar", "huruf_kecil", "potong_teks", "ganti_teks",
    "pisah_teks", "gabung_teks", "mengandung", "mulai_dengan",
    "akhir_dengan", "rapikan_teks", "ulang_teks",
    "batas_angka", "tanda_angka", "logaritma", "eksponen", "tangen",
    "benih_acak", "acak",
    "tanggal_dari", "epoch_dari", "waktu_sekarang",
    "baca_berkas", "tulis_berkas", "tambah_berkas", "ada_berkas",
    "hapus_berkas", "daftar_folder", "buat_folder", "ukuran_berkas",
    "sidik_sha256", "kode64", "dekode64", "json_teks", "json_urai",
}

_BIN_OPCODE = {
    "+": "ADD", "-": "SUB", "*": "MUL", "/": "DIV", "%": "MOD",
    "==": "EQ", "!=": "NE", "<": "LT", "<=": "LE", ">": "GT", ">=": "GE",
}


class _FuncDef:
    __slots__ = ("name", "params", "body", "snapshot", "global_init",
                 "code", "line")

    def __init__(self, name, params, body, snapshot, global_init, line):
        self.name = name
        self.params = params
        self.body = body
        self.snapshot = snapshot      # lingkup leksikal penangkap
        self.global_init = global_init
        self.code = []
        self.line = line


class _Compiler:
    """Kompiler per fungsi: tiap fungsi punya penyangga kode sendiri,
    lalu digabung. Fungsi bersarang/metode didaftarkan saat ditemukan
    dan menangkap lingkup leksikalnya (closure)."""

    def __init__(self):
        self.constants = []
        self._const_index = {}
        self.defs = []                # _FuncDef, indeks = indeks fungsi
        self.top_functions = {}       # nama -> indeks
        self.global_names = set()     # isi/kelas tingkat atas
        self.code = []                # penyangga fungsi yang sedang dikompilasi
        self.scopes = []
        self._slot_counter = 0
        self._hidden_counter = 0
        self.in_global_init = False

    def const(self, value):
        if isinstance(value, bool):
            key = ("bool", value)
        elif value is None:
            key = ("kosong", None)
        elif isinstance(value, float):
            key = ("angka", value)
        else:
            key = ("teks", value)
        if key not in self._const_index:
            self._const_index[key] = len(self.constants)
            self.constants.append(value)
        return self._const_index[key]

    def emit(self, opcode_name, operand=0):
        self.code.append([OPCODES[opcode_name], operand])
        return len(self.code) - 1

    def patch(self, at, target):
        self.code[at][1] = target

    def here(self):
        return len(self.code)

    def register(self, name, params, body, snapshot, global_init=False,
                 line=0):
        self.defs.append(_FuncDef(name, params, body, snapshot,
                                  global_init, line))
        return len(self.defs) - 1

    def snapshot(self):
        return [dict(s) for s in self.scopes]

    # -- lingkup variabel -----------------------------------------------------
    # Variabel lokal diganti nama slot unik per blok agar lingkup blok benar
    # walau VM hanya mengenal lingkup fungsi + global. Nama global dan nama
    # yang tidak dideklarasikan lokal dibiarkan apa adanya. Fungsi
    # bersarang mewarisi peta slot ini, jadi menangkap variabel luar
    # yang sama (berbagi, bukan salinan).

    def push_scope(self):
        self.scopes.append({})

    def pop_scope(self):
        self.scopes.pop()

    def declare(self, name):
        if self.in_global_init:
            self.global_names.add(name)
            return name
        self._slot_counter += 1
        slot = f"{name}#{self._slot_counter}"
        self.scopes[-1][name] = slot
        return slot

    def is_local(self, name):
        return any(name in scope for scope in self.scopes)

    def resolve(self, name):
        for scope in reversed(self.scopes):
            if name in scope:
                return scope[name]
        return name

    def hidden(self, base):
        self._hidden_counter += 1
        return f"__{base}_{self._hidden_counter}"

    # -- pernyataan -----------------------------------------------------------

    def compile_block(self, stmts, new_scope=True):
        if new_scope:
            self.push_scope()
        for stmt in stmts:
            self.compile_stmt(stmt)
        if new_scope:
            self.pop_scope()

    def compile_stmt(self, stmt):
        kind = stmt[0]
        if kind == "isi":
            _, name, value, _line = stmt
            if value is None:
                self.emit("PUSH_CONST", self.const(None))
            else:
                self.compile_expr(value)
            slot = self.declare(name)
            self.emit("DECLARE_VAR", self.const(slot))
        elif kind == "fungsi":
            # Fungsi bersarang: daftarkan, buat closure yang menangkap
            # lingkup sekarang, ikat ke nama lokal/global.
            _, name, params, body, line = stmt
            slot = self.declare(name)
            idx = self.register(name, params, body, self.snapshot(),
                                line=line)
            self.emit("MAKE_CLOSURE", idx)
            self.emit("DECLARE_VAR", self.const(slot))
        elif kind == "kelas":
            self.compile_class(stmt)
        elif kind == "tugas":
            _, target, value, _line = stmt
            if target[0] == "var":
                self.compile_expr(value)
                self.emit("STORE_VAR", self.const(self.resolve(target[1])))
            elif target[0] == "titik":
                self.compile_expr(target[1])
                self.compile_expr(value)
                self.emit("SET_ATTR", self.const(target[2]))
                self.emit("POP")
            else:  # indeks
                self.compile_expr(target[1])
                self.compile_expr(target[2])
                self.compile_expr(value)
                self.emit("STORE_INDEX")
                self.emit("POP")
        elif kind == "ekspr":
            self.compile_expr(stmt[1])
            self.emit("POP")
        elif kind == "blok":
            self.compile_block(stmt[1])
        elif kind == "jika":
            _, cond, then, otherwise, _line = stmt
            self.compile_expr(cond)
            jump_false = self.emit("JUMP_IF_FALSE", 0)
            self.compile_block(then)
            if otherwise is not None:
                jump_end = self.emit("JUMP", 0)
                self.patch(jump_false, self.here())
                self.compile_block(otherwise)
                self.patch(jump_end, self.here())
            else:
                self.patch(jump_false, self.here())
        elif kind == "selama":
            _, cond, body, _line = stmt
            start = self.here()
            self.compile_expr(cond)
            jump_false = self.emit("JUMP_IF_FALSE", 0)
            self.compile_block(body)
            self.emit("JUMP", start)
            self.patch(jump_false, self.here())
        elif kind == "untuk":
            _, var, iterable, body, _line = stmt
            self.push_scope()
            iter_name = self.hidden("iter")
            idx_name = self.hidden("indeks")
            self.compile_expr(iterable)
            self.emit("DECLARE_VAR", self.const(iter_name))
            self.emit("PUSH_CONST", self.const(0.0))
            self.emit("DECLARE_VAR", self.const(idx_name))
            start = self.here()
            self.emit("LOAD_VAR", self.const(idx_name))
            self.emit("LOAD_VAR", self.const(iter_name))
            self.emit("CALL_BUILTIN", (self.const("panjang") << 8) | 1)
            self.emit("LT")
            jump_false = self.emit("JUMP_IF_FALSE", 0)
            # variabel perulangan dideklarasikan di lingkup perulangan;
            # kamus diiterasi menurut kunci-kuncinya.
            slot = self.declare(var)
            self.emit("LOAD_VAR", self.const(iter_name))
            self.emit("LOAD_VAR", self.const(idx_name))
            self.emit("INDEX")
            self.emit("DECLARE_VAR", self.const(slot))
            self.compile_block(body)
            self.emit("LOAD_VAR", self.const(idx_name))
            self.emit("PUSH_CONST", self.const(1.0))
            self.emit("ADD")
            self.emit("STORE_VAR", self.const(idx_name))
            self.emit("JUMP", start)
            self.patch(jump_false, self.here())
            self.pop_scope()
        elif kind == "coba":
            _, badan_coba, var, badan_tangkap, _line = stmt
            try_begin = self.emit("TRY_BEGIN", 0)
            self.compile_block(badan_coba)
            self.emit("TRY_END")
            jump_end = self.emit("JUMP", 0)
            self.patch(try_begin, self.here())
            # Nilai yang dilempar ada di puncak tumpukan saat handler
            # mulai; ikat ke variabel tangkap di lingkupnya sendiri.
            self.push_scope()
            slot = self.declare(var)
            self.emit("DECLARE_VAR", self.const(slot))
            self.compile_block(badan_tangkap)
            self.pop_scope()
            self.patch(jump_end, self.here())
        elif kind == "lempar":
            self.compile_expr(stmt[1])
            self.emit("THROW")
        elif kind == "kembali":
            if stmt[1] is None:
                self.emit("PUSH_CONST", self.const(None))
            else:
                self.compile_expr(stmt[1])
            self.emit("RETURN")
        else:  # pragma: no cover - AST internal
            raise NusantaraError(f"Pernyataan tidak dikenal: {kind}",
                                 baris=stmt[-1] if isinstance(stmt[-1], int)
                                 else None)

    def compile_class(self, stmt):
        _, name, parent, members, line = stmt
        slot = self.declare(name)
        snap = self.snapshot()
        fields = [m for m in members if m[0] == "isi"]
        methods = [m for m in members if m[0] == "fungsi"]
        # Tumpukan BUILD_CLASS: nama, induk, kamus metode, kamus bidang.
        self.emit("PUSH_CONST", self.const(name))
        if parent is None:
            self.emit("PUSH_CONST", self.const(None))
        else:
            self.emit("LOAD_VAR", self.const(self.resolve(parent)))
        for m in methods:
            _, mname, params, body, mline = m
            idx = self.register(f"{name}.{mname}", ["ini"] + params, body,
                                [dict(s) for s in snap], line=mline)
            self.emit("PUSH_CONST", self.const(mname))
            self.emit("MAKE_CLOSURE", idx)
        self.emit("BUILD_DICT", len(methods))
        for f in fields:
            _, fname, value, _fline = f
            self.emit("PUSH_CONST", self.const(fname))
            if value is None:
                self.emit("PUSH_CONST", self.const(None))
            else:
                self.compile_expr(value)
        self.emit("BUILD_DICT", len(fields))
        self.emit("BUILD_CLASS")
        self.emit("DECLARE_VAR", self.const(slot))

    # -- ekspresi -------------------------------------------------------------

    def compile_expr(self, expr):
        kind = expr[0]
        if kind == "angka":
            self.emit("PUSH_CONST", self.const(float(expr[1])))
        elif kind == "teks":
            self.emit("PUSH_CONST", self.const(expr[1]))
        elif kind == "benar":
            self.emit("PUSH_CONST", self.const(True))
        elif kind == "salah":
            self.emit("PUSH_CONST", self.const(False))
        elif kind == "kosong":
            self.emit("PUSH_CONST", self.const(None))
        elif kind == "var":
            self.emit("LOAD_VAR", self.const(self.resolve(expr[1])))
        elif kind == "daftar":
            for item in expr[1]:
                self.compile_expr(item)
            self.emit("BUILD_LIST", len(expr[1]))
        elif kind == "kamus":
            for key, value in expr[1]:
                self.emit("PUSH_CONST", self.const(key))
                self.compile_expr(value)
            self.emit("BUILD_DICT", len(expr[1]))
        elif kind == "fungsi":
            _, name, params, body, line = expr
            snap = self.snapshot()
            if name:
                # Nama fungsi ekspresi terlihat di dalam dirinya (rekursi).
                self._slot_counter += 1
                slot = f"{name}#{self._slot_counter}"
                snap = snap + [{name: slot}]
                idx = self.register(name, params, body, snap, line=line)
                self.emit("MAKE_CLOSURE", idx)
                self.emit("DUP")
                self.emit("DECLARE_VAR", self.const(slot))
            else:
                idx = self.register("<tanpa nama>", params, body, snap,
                                    line=line)
                self.emit("MAKE_CLOSURE", idx)
        elif kind == "titik":
            self.compile_expr(expr[1])
            self.emit("GET_ATTR", self.const(expr[2]))
        elif kind == "indeks":
            self.compile_expr(expr[1])
            self.compile_expr(expr[2])
            self.emit("INDEX")
        elif kind == "neg":
            self.compile_expr(expr[1])
            self.emit("NEG")
        elif kind == "bukan":
            self.compile_expr(expr[1])
            self.emit("NOT")
        elif kind == "bin":
            self.compile_expr(expr[2])
            self.compile_expr(expr[3])
            self.emit(_BIN_OPCODE[expr[1]])
        elif kind == "dan":
            self.compile_expr(expr[1])
            jump_false = self.emit("JUMP_IF_FALSE", 0)
            self.compile_expr(expr[2])
            jump_end = self.emit("JUMP", 0)
            self.patch(jump_false, self.here())
            self.emit("PUSH_CONST", self.const(False))
            self.patch(jump_end, self.here())
            # Hasil dinormalkan ke benar/salah lewat NOT NOT.
            self.emit("NOT")
            self.emit("NOT")
        elif kind == "atau":
            self.compile_expr(expr[1])
            jump_true = self.emit("JUMP_IF_TRUE", 0)
            self.compile_expr(expr[2])
            jump_end = self.emit("JUMP", 0)
            self.patch(jump_true, self.here())
            self.emit("PUSH_CONST", self.const(True))
            self.patch(jump_end, self.here())
            self.emit("NOT")
            self.emit("NOT")
        elif kind == "panggil":
            _, name, args, _line = expr
            argc = len(args)
            if self.is_local(name) or name in self.global_names:
                # Closure, kelas, atau nilai yang bisa dipanggil.
                self.emit("LOAD_VAR", self.const(self.resolve(name)))
                for arg in args:
                    self.compile_expr(arg)
                self.emit("CALL_VALUE", argc)
            elif name in self.top_functions:
                for arg in args:
                    self.compile_expr(arg)
                self.emit("CALL_FUNC",
                          (self.top_functions[name] << 8) | argc)
            elif name in BUILTIN_NAMES:
                for arg in args:
                    self.compile_expr(arg)
                self.emit("CALL_BUILTIN", (self.const(name) << 8) | argc)
            else:
                for arg in args:
                    self.compile_expr(arg)
                self.emit("CALL_HOST", (self.const(name) << 8) | argc)
        elif kind == "panggil_nilai":
            _, callee, args, _line = expr
            self.compile_expr(callee)
            for arg in args:
                self.compile_expr(arg)
            self.emit("CALL_VALUE", len(args))
        else:  # pragma: no cover - AST internal
            raise NusantaraError(f"Ekspresi tidak dikenal: {kind}",
                                 baris=expr[-1] if isinstance(expr[-1], int)
                                 else None)

    def compile_all(self):
        i = 0
        while i < len(self.defs):
            d = self.defs[i]
            self.code = d.code
            self.scopes = [dict(s) for s in d.snapshot]
            self.scopes.append({param: param for param in d.params})
            self.in_global_init = d.global_init
            if d.global_init:
                for stmt in d.body:
                    self.compile_stmt(stmt)
            else:
                self.compile_block(d.body, new_scope=False)
            self.in_global_init = False
            self.emit("PUSH_CONST", self.const(None))
            self.emit("RETURN")
            self.scopes = []
            i += 1
        # Gabungkan penyangga; alamat lompat digeser ke alamat gabungan.
        code = []
        entries = []
        for d in self.defs:
            entries.append(len(code))
            for opcode, operand in d.code:
                if opcode in (OPCODES["JUMP"], OPCODES["JUMP_IF_FALSE"],
                              OPCODES["JUMP_IF_TRUE"],
                              OPCODES["TRY_BEGIN"]):
                    operand += entries[-1]
                code.append((opcode, operand))
        return entries, code


_MASUKKAN = re.compile(r'^\s*masukkan\s+"([^"]+)"\s*$')


def gabung_modul_peta(sumber, basis=None, nama_berkas=None, _rantai=()):
    """Gabungkan modul `masukkan "berkas.nus"` beserta peta baris.

    Kembali (sumber_gabungan, peta) dengan peta[i] = (berkas, baris)
    untuk baris ke-(i+1) sumber gabungan, agar pesan kesalahan
    menunjuk berkas dan baris aslinya, termasuk di dalam modul.
    """
    hasil = []
    peta = []
    berkas_ini = nama_berkas or "<sumber>"
    for nomor, baris in enumerate(sumber.splitlines(), 1):
        cocok = _MASUKKAN.match(baris)
        if not cocok:
            hasil.append(baris)
            peta.append((berkas_ini, nomor))
            continue
        nama = cocok.group(1)
        jalur = os.path.join(basis, nama) if basis else nama
        mutlak = os.path.abspath(jalur)
        if mutlak in _rantai:
            raise NusantaraError(
                f"modul '{nama}' memasukkan dirinya sendiri berputar",
                baris=nomor, berkas=berkas_ini)
        try:
            with open(jalur, "r", encoding="utf-8") as fh:
                isi = fh.read()
        except OSError:
            raise NusantaraError(
                f"modul '{nama}' tidak ditemukan",
                baris=nomor, berkas=berkas_ini)
        sub_sumber, sub_peta = gabung_modul_peta(
            isi, os.path.dirname(mutlak), jalur, _rantai + (mutlak,))
        hasil.extend(sub_sumber.splitlines())
        peta.extend(sub_peta)
    return "\n".join(hasil), peta


def gabung_modul(sumber, basis=None, _rantai=()):
    """Gabungkan pernyataan modul `masukkan "berkas.nus"`.

    Setiap berkas modul berdiri sendiri-sendiri; kompiler
    menyisipkan isinya tepat di baris masukkan, relatif
    terhadap folder berkas yang memasukkan (basis). Modul
    boleh memasukkan modul lain; lingkaran dan berkas hilang
    adalah kesalahan berbahasa Indonesia, bukan diam.
    """
    return gabung_modul_peta(sumber, basis, None, _rantai)[0]


def _petakan_galat(exc, peta):
    """Ubah baris gabungan pada kesalahan menjadi berkas+baris asli."""
    if exc.baris is not None and 1 <= exc.baris <= len(peta):
        berkas, baris = peta[exc.baris - 1]
        return NusantaraError(exc.pesan, baris=baris, berkas=berkas)
    return exc


def compile_source(sumber, basis=None, nama_berkas=None):
    """Kompilasi kode sumber Nusantara menjadi bytecode .nbc.

    Pernyataan `masukkan "berkas.nus"` digabungkan dulu;
    basis adalah folder acuan modul (bawaan folder kerja).
    nama_berkas dipakai pada pesan kesalahan.
    """
    sumber_gabung, peta = gabung_modul_peta(sumber, basis, nama_berkas)
    try:
        items = _Parser(_lex(sumber_gabung)).parse_program()
        return _compile_items(items)
    except NusantaraError as exc:
        raise _petakan_galat(exc, peta) from None


def _compile_items(items):
    functions = [it for it in items if it[0] == "fungsi"]
    top_level = [it for it in items if it[0] != "fungsi"]

    names = [f[1] for f in functions]
    for f in functions:
        if names.count(f[1]) > 1:
            raise NusantaraError(f"Fungsi '{f[1]}' dibuat lebih dari sekali",
                                 baris=f[4])
        if f[1] in BUILTIN_NAMES:
            raise NusantaraError(
                f"Nama fungsi '{f[1]}' bentrok dengan fungsi bawaan",
                baris=f[4])

    compiler = _Compiler()
    # Nama global diketahui sejak awal agar panggilan kelas/closure
    # tingkat atas dikenali walau definisinya sesudah pemakaian.
    for it in top_level:
        if it[0] in ("isi", "kelas"):
            compiler.global_names.add(it[1])
    # Fungsi sintetis __awal untuk pernyataan tingkat atas selalu di
    # indeks 0 bila ada; VM menjalankannya sekali sebelum utama().
    if top_level:
        compiler.register("__awal", [], top_level, [], global_init=True)
    for _, name, params, body, line in functions:
        compiler.top_functions[name] = compiler.register(
            name, params, body, [], line=line)

    entries, code = compiler.compile_all()

    out = bytearray()
    out += b"NUS1"
    out += struct.pack("<I", len(compiler.constants))
    for value in compiler.constants:
        if value is None:
            out.append(3)
        elif isinstance(value, bool):
            out.append(2)
            out.append(1 if value else 0)
        elif isinstance(value, float):
            out.append(0)
            out += struct.pack("<d", value)
        else:
            encoded = value.encode("utf-8")
            out.append(1)
            out += struct.pack("<I", len(encoded))
            out += encoded
    out += struct.pack("<I", len(compiler.defs))
    for d, entry in zip(compiler.defs, entries):
        encoded = d.name.encode("utf-8")
        out += struct.pack("<I", len(encoded)) + encoded
        out += struct.pack("<I", len(d.params))
        for param in d.params:
            encoded = param.encode("utf-8")
            out += struct.pack("<I", len(encoded)) + encoded
        out += struct.pack("<I", entry)
    out += struct.pack("<I", len(code))
    for opcode, operand in code:
        out.append(opcode)
        out += struct.pack("<i", operand)
    return bytes(out)


# ---------------------------------------------------------------------------
# Nilai & fungsi bawaan
# ---------------------------------------------------------------------------

class _Closure:
    """Fungsi bersarang: indeks fungsi + lingkup yang ditangkap."""
    __slots__ = ("func", "locals", "induk", "terikat")

    def __init__(self, func, locals_, induk, terikat=None):
        self.func = func
        self.locals = locals_
        self.induk = induk
        self.terikat = terikat  # objek `ini` untuk metode terikat


class _Kelas:
    __slots__ = ("nama", "induk", "metode", "bidang")

    def __init__(self, nama, induk, metode, bidang):
        self.nama = nama
        self.induk = induk if isinstance(induk, _Kelas) else None
        self.metode = metode
        self.bidang = bidang


class _Objek:
    __slots__ = ("kelas", "bidang")

    def __init__(self, kelas):
        self.kelas = kelas
        self.bidang = {}


def _salin_dalam(value):
    if isinstance(value, list):
        return [_salin_dalam(v) for v in value]
    if isinstance(value, dict):
        return {k: _salin_dalam(v) for k, v in value.items()}
    return value


def _cari_metode(kelas, nama):
    while isinstance(kelas, _Kelas):
        if nama in kelas.metode:
            return kelas.metode[nama]
        kelas = kelas.induk
    return None


def _ambil_atribut(objek, nama):
    if isinstance(objek, _Objek):
        if nama in objek.bidang:
            return objek.bidang[nama]
        metode = _cari_metode(objek.kelas, nama)
        if isinstance(metode, _Closure):
            return _Closure(metode.func, metode.locals, metode.induk,
                            terikat=objek)
        return None
    if isinstance(objek, dict):
        return objek.get(nama)
    if isinstance(objek, _Kelas):
        return _cari_metode(objek, nama)
    return None


def _is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def _truthy(value):
    if value is None or value is False:
        return False
    if _is_number(value) and value == 0:
        return False
    return True


def _to_number(value):
    if _is_number(value):
        return float(value)
    if value is True:
        return 1.0
    if value is False or value is None:
        return 0.0
    if isinstance(value, str):
        try:
            return float(value.strip())
        except ValueError:
            return 0.0
    return 0.0


def _to_text(value):
    if value is None:
        return "kosong"
    if value is True:
        return "benar"
    if value is False:
        return "salah"
    if _is_number(value):
        if float(value).is_integer() and abs(value) < 1e15:
            return str(int(value))
        return "%g" % value
    if isinstance(value, str):
        return value
    if isinstance(value, list):
        return "[" + ", ".join(_to_text(v) for v in value) + "]"
    if isinstance(value, dict):
        return "{" + ", ".join(
            f'"{k}": {_to_text(v)}' for k, v in value.items()) + "}"
    if isinstance(value, _Objek):
        return f"<{value.kelas.nama}>"
    if isinstance(value, _Kelas):
        return f"<kelas {value.nama}>"
    if isinstance(value, _Closure):
        return "<fungsi>"
    return str(value)


def _round_half_away(x):
    if x >= 0:
        return float(math.floor(x + 0.5))
    return float(math.ceil(x - 0.5))


# --- pustaka v3 (tanpa internet) -------------------------------------------
# Operasi teks bekerja per byte UTF-8 dan huruf besar/kecil hanya
# ASCII, persis seperti VM C, agar hasil kedua VM sama.

def _teks_bytes(value):
    return _to_text(value).encode("utf-8", "surrogatepass")


def _dari_bytes(data):
    return data.decode("utf-8", "replace")


def _tanggal_dari_epoch(epoch):
    """Epoch detik -> kamus tanggal UTC (hari 0=Minggu)."""
    epoch = int(epoch)
    hari_total = epoch // 86400
    detik_hari = epoch - hari_total * 86400
    # civil_from_days (algoritma kalender Gregorian proleptik)
    z = hari_total + 719468
    era = z // 146097
    doe = z - era * 146097
    yoe = (doe - doe // 1460 + doe // 36524 - doe // 146096) // 365
    tahun = yoe + era * 400
    doy = doe - (365 * yoe + yoe // 4 - yoe // 100)
    mp = (5 * doy + 2) // 153
    tanggal = doy - (153 * mp + 2) // 5 + 1
    bulan = mp + (3 if mp < 10 else -9)
    if bulan <= 2:
        tahun += 1
    return {
        "tahun": float(tahun), "bulan": float(bulan),
        "tanggal": float(tanggal),
        "jam": float(detik_hari // 3600),
        "menit": float((detik_hari % 3600) // 60),
        "detik": float(detik_hari % 60),
        "hari": float((hari_total + 4) % 7),  # 1970-01-01 Kamis
    }


def _epoch_dari_tanggal(tahun, bulan, tanggal, jam, menit, detik):
    """Kebalikan _tanggal_dari_epoch (UTC)."""
    y = tahun - (1 if bulan <= 2 else 0)
    era = y // 400
    yoe = y - era * 400
    mp = bulan + (-3 if bulan > 2 else 9)
    doy = (153 * mp + 2) // 5 + tanggal - 1
    doe = yoe * 365 + yoe // 4 - yoe // 100 + doy
    hari_total = era * 146097 + doe - 719468
    return float(hari_total * 86400 + jam * 3600 + menit * 60 + detik)


def _builtin_v3(name, args, vm):
    """Pustaka v3; kembali (True, nilai) bila nama dikenal."""
    def arg(i, default=None):
        return args[i] if i < len(args) else default

    # -- teks --
    if name in ("huruf_besar", "huruf_kecil"):
        data = bytearray(_teks_bytes(arg(0, "")))
        for i, b in enumerate(data):
            if name == "huruf_besar" and 97 <= b <= 122:
                data[i] = b - 32
            elif name == "huruf_kecil" and 65 <= b <= 90:
                data[i] = b + 32
        return True, _dari_bytes(bytes(data))
    if name == "potong_teks":
        data = _teks_bytes(arg(0, ""))
        awal = max(0, min(len(data), int(_to_number(arg(1, 0)))))
        akhir_arg = arg(2, None)
        akhir = len(data) if akhir_arg is None else max(
            0, min(len(data), int(_to_number(akhir_arg))))
        if akhir < awal:
            akhir = awal
        return True, _dari_bytes(data[awal:akhir])
    if name == "ganti_teks":
        data = _teks_bytes(arg(0, ""))
        lama = _teks_bytes(arg(1, ""))
        if not lama:
            return True, _dari_bytes(data)
        return True, _dari_bytes(data.replace(lama, _teks_bytes(arg(2, ""))))
    if name == "pisah_teks":
        data = _teks_bytes(arg(0, ""))
        pemisah = _teks_bytes(arg(1, ""))
        if not pemisah:
            return True, [_dari_bytes(data)]
        return True, [_dari_bytes(b) for b in data.split(pemisah)]
    if name == "gabung_teks":
        daftar = arg(0, None)
        pemisah = _to_text(arg(1, ""))
        if not isinstance(daftar, list):
            return True, ""
        return True, pemisah.join(_to_text(v) for v in daftar)
    if name == "mengandung":
        return True, _teks_bytes(arg(1, "")) in _teks_bytes(arg(0, ""))
    if name == "mulai_dengan":
        return True, _teks_bytes(arg(0, "")).startswith(_teks_bytes(arg(1, "")))
    if name == "akhir_dengan":
        return True, _teks_bytes(arg(0, "")).endswith(_teks_bytes(arg(1, "")))
    if name == "rapikan_teks":
        return True, _dari_bytes(_teks_bytes(arg(0, "")).strip(b" \t\n\r"))
    if name == "ulang_teks":
        data = _teks_bytes(arg(0, ""))
        n = int(_to_number(arg(1, 0)))
        if n <= 0 or not data:
            return True, ""
        n = min(n, 1000000 // len(data) + 1)
        return True, _dari_bytes(data * n)

    # -- angka --
    if name == "batas_angka":
        x, bawah, atas = (_to_number(arg(0, 0)), _to_number(arg(1, 0)),
                          _to_number(arg(2, 0)))
        return True, bawah if x < bawah else (atas if x > atas else x)
    if name == "tanda_angka":
        x = _to_number(arg(0, 0))
        return True, -1.0 if x < 0 else (1.0 if x > 0 else 0.0)
    if name == "logaritma":
        x = _to_number(arg(0, 0))
        return True, math.log(x) if x > 0 else 0.0
    if name == "eksponen":
        x = _to_number(arg(0, 0))
        try:
            return True, math.exp(x)
        except OverflowError:
            return True, 0.0
    if name == "tangen":
        return True, math.tan(_to_number(arg(0, 0)))
    if name == "benih_acak":
        if vm is not None:
            vm._benih_acak = int(_to_number(arg(0, 0))) & 0xFFFFFFFF
        return True, None
    if name == "acak":
        # LCG 32-bit deterministik, sama persis dengan VM C.
        benih = vm._benih_acak if vm is not None else 123456789
        benih = (benih * 1664525 + 1013904223) & 0xFFFFFFFF
        if vm is not None:
            vm._benih_acak = benih
        return True, benih / 4294967296.0

    # -- tanggal UTC --
    if name == "tanggal_dari":
        return True, _tanggal_dari_epoch(_to_number(arg(0, 0)))
    if name == "epoch_dari":
        nilai = [int(_to_number(arg(i, 0))) for i in range(6)]
        return True, _epoch_dari_tanggal(*nilai)
    if name == "waktu_sekarang":
        return True, float(int(time.time()))

    # -- berkas/folder (jalur relatif terhadap folder kerja proses;
    #    di Android host memberi jalur mutlak dari folder_aplikasi) --
    if name == "baca_berkas":
        try:
            with open(_to_text(arg(0, "")), "rb") as fh:
                return True, _dari_bytes(fh.read())
        except OSError:
            return True, ""
    if name in ("tulis_berkas", "tambah_berkas"):
        try:
            mode = "wb" if name == "tulis_berkas" else "ab"
            with open(_to_text(arg(0, "")), mode) as fh:
                fh.write(_teks_bytes(arg(1, "")))
            return True, True
        except OSError:
            return True, False
    if name == "ada_berkas":
        return True, os.path.exists(_to_text(arg(0, "")))
    if name == "hapus_berkas":
        try:
            os.remove(_to_text(arg(0, "")))
            return True, True
        except OSError:
            return True, False
    if name == "daftar_folder":
        try:
            nama_nama = os.listdir(_to_text(arg(0, "")))
        except OSError:
            return True, []
        return True, sorted(nama_nama, key=lambda n: n.encode("utf-8", "replace"))
    if name == "buat_folder":
        try:
            os.mkdir(_to_text(arg(0, "")))
            return True, True
        except OSError:
            return True, False
    if name == "ukuran_berkas":
        try:
            return True, float(os.path.getsize(_to_text(arg(0, ""))))
        except OSError:
            return True, -1.0
    return False, None



# --- sidik/base64/JSON v3: hasil sama persis dengan VM C ---

def _json_escape(data):
    hasil = bytearray(b'"')
    for b in data:
        if b == 34:
            hasil += b'\\"'
        elif b == 92:
            hasil += b"\\\\"
        elif b == 8:
            hasil += b"\\b"
        elif b == 12:
            hasil += b"\\f"
        elif b == 10:
            hasil += b"\\n"
        elif b == 13:
            hasil += b"\\r"
        elif b == 9:
            hasil += b"\\t"
        elif b < 32:
            hasil += ("\\u%04x" % b).encode("ascii")
        else:
            hasil.append(b)
    hasil += b'"'
    return bytes(hasil)


def _json_teks_bytes(value, kedalaman=0):
    if kedalaman > 128:
        return b"null"
    if value is None:
        return b"null"
    if value is True:
        return b"true"
    if value is False:
        return b"false"
    if _is_number(value):
        if not math.isfinite(value):
            return b"null"
        return _to_text(value).encode("ascii")
    if isinstance(value, str):
        return _json_escape(_teks_bytes(value))
    if isinstance(value, list):
        return b"[" + b",".join(
            _json_teks_bytes(v, kedalaman + 1) for v in value) + b"]"
    if isinstance(value, dict):
        return b"{" + b",".join(
            _json_escape(_teks_bytes(k)) + b":" +
            _json_teks_bytes(v, kedalaman + 1)
            for k, v in value.items()) + b"}"
    return b"null"  # objek/kelas/closure tidak punya bentuk JSON


class _JsonGagal(Exception):
    pass


class _JsonUrai:
    """Pengurai JSON per byte, tata bahasa sama dengan VM C."""

    def __init__(self, data):
        self.data = data
        self.pos = 0

    def gagal(self):
        raise _JsonGagal()

    def lewati_spasi(self):
        while self.pos < len(self.data) and \
                self.data[self.pos] in b" \t\n\r":
            self.pos += 1

    def urai(self):
        nilai = self.nilai(0)
        self.lewati_spasi()
        if self.pos != len(self.data):
            self.gagal()
        return nilai

    def nilai(self, kedalaman):
        if kedalaman > 128:
            self.gagal()
        self.lewati_spasi()
        if self.pos >= len(self.data):
            self.gagal()
        c = self.data[self.pos]
        if c == 123:  # {
            return self.objek(kedalaman)
        if c == 91:  # [
            return self.daftar(kedalaman)
        if c == 34:  # "
            return self.teks()
        if self.data.startswith(b"true", self.pos):
            self.pos += 4
            return True
        if self.data.startswith(b"false", self.pos):
            self.pos += 5
            return False
        if self.data.startswith(b"null", self.pos):
            self.pos += 4
            return None
        return self.angka()

    def objek(self, kedalaman):
        hasil = {}
        self.pos += 1
        self.lewati_spasi()
        if self.pos < len(self.data) and self.data[self.pos] == 125:
            self.pos += 1
            return hasil
        while True:
            self.lewati_spasi()
            if self.pos >= len(self.data) or self.data[self.pos] != 34:
                self.gagal()
            kunci = self.teks()
            self.lewati_spasi()
            if self.pos >= len(self.data) or self.data[self.pos] != 58:
                self.gagal()
            self.pos += 1
            hasil[kunci] = self.nilai(kedalaman + 1)
            self.lewati_spasi()
            if self.pos < len(self.data) and self.data[self.pos] == 44:
                self.pos += 1
                continue
            if self.pos < len(self.data) and self.data[self.pos] == 125:
                self.pos += 1
                return hasil
            self.gagal()

    def daftar(self, kedalaman):
        hasil = []
        self.pos += 1
        self.lewati_spasi()
        if self.pos < len(self.data) and self.data[self.pos] == 93:
            self.pos += 1
            return hasil
        while True:
            hasil.append(self.nilai(kedalaman + 1))
            self.lewati_spasi()
            if self.pos < len(self.data) and self.data[self.pos] == 44:
                self.pos += 1
                continue
            if self.pos < len(self.data) and self.data[self.pos] == 93:
                self.pos += 1
                return hasil
            self.gagal()

    def teks(self):
        hasil = bytearray()
        self.pos += 1  # kutip pembuka
        while True:
            if self.pos >= len(self.data):
                self.gagal()
            c = self.data[self.pos]
            self.pos += 1
            if c == 34:
                return _dari_bytes(bytes(hasil))
            if c < 32:
                self.gagal()
            if c != 92:  # bukan backslash
                hasil.append(c)
                continue
            if self.pos >= len(self.data):
                self.gagal()
            esc = chr(self.data[self.pos])
            self.pos += 1
            peta = {'"': 34, "\\": 92, "/": 47, "b": 8, "f": 12,
                    "n": 10, "r": 13, "t": 9}
            if esc in peta:
                hasil.append(peta[esc])
            elif esc == "u":
                titik = self.hex4()
                if 0xD800 <= titik <= 0xDBFF:
                    # pasangan surrogate bila diikuti \uDC00-\uDFFF
                    if self.data[self.pos:self.pos + 2] == b"\\u":
                        simpan = self.pos
                        self.pos += 2
                        rendah = self.hex4()
                        if 0xDC00 <= rendah <= 0xDFFF:
                            titik = 0x10000 + ((titik - 0xD800) << 10) \
                                + (rendah - 0xDC00)
                        else:
                            self.pos = simpan
                            titik = 0xFFFD
                    else:
                        titik = 0xFFFD
                elif 0xDC00 <= titik <= 0xDFFF:
                    titik = 0xFFFD
                hasil += chr(titik).encode("utf-8")
            else:
                self.gagal()

    def hex4(self):
        if self.pos + 4 > len(self.data):
            self.gagal()
        nilai = 0
        for i in range(4):
            c = chr(self.data[self.pos + i])
            if c not in "0123456789abcdefABCDEF":
                self.gagal()
            nilai = nilai * 16 + int(c, 16)
        self.pos += 4
        return nilai

    def angka(self):
        mulai = self.pos
        data = self.data
        if self.pos < len(data) and data[self.pos] == 45:  # -
            self.pos += 1
        if self.pos < len(data) and data[self.pos] == 48:  # 0
            self.pos += 1
        elif self.pos < len(data) and 49 <= data[self.pos] <= 57:
            while self.pos < len(data) and 48 <= data[self.pos] <= 57:
                self.pos += 1
        else:
            self.gagal()
        if self.pos < len(data) and data[self.pos] == 46:  # .
            self.pos += 1
            if not (self.pos < len(data) and 48 <= data[self.pos] <= 57):
                self.gagal()
            while self.pos < len(data) and 48 <= data[self.pos] <= 57:
                self.pos += 1
        if self.pos < len(data) and data[self.pos] in b"eE":
            self.pos += 1
            if self.pos < len(data) and data[self.pos] in b"+-":
                self.pos += 1
            if not (self.pos < len(data) and 48 <= data[self.pos] <= 57):
                self.gagal()
            while self.pos < len(data) and 48 <= data[self.pos] <= 57:
                self.pos += 1
        return float(data[mulai:self.pos].decode("ascii"))


def _builtin_keamanan(name, args):
    """sidik_sha256/kode64/dekode64/json_*; (True, nilai) bila dikenal."""
    def arg(i, default=None):
        return args[i] if i < len(args) else default

    if name == "sidik_sha256":
        import hashlib
        return True, hashlib.sha256(_teks_bytes(arg(0, ""))).hexdigest()
    if name == "kode64":
        import base64
        return True, base64.b64encode(
            _teks_bytes(arg(0, ""))).decode("ascii")
    if name == "dekode64":
        import base64
        import binascii
        data = bytes(b for b in _teks_bytes(arg(0, ""))
                     if b not in b" \t\n\r")
        try:
            return True, _dari_bytes(base64.b64decode(data, validate=True))
        except (binascii.Error, ValueError):
            return True, ""
    if name == "json_teks":
        return True, _dari_bytes(_json_teks_bytes(arg(0, None)))
    if name == "json_urai":
        try:
            return True, _JsonUrai(_teks_bytes(arg(0, ""))).urai()
        except _JsonGagal:
            return True, None
    return False, None

def _builtin(name, args, vm=None):
    def arg(i, default=0.0):
        return args[i] if i < len(args) else default

    dikenal, nilai_v3 = _builtin_v3(name, args, vm)
    if dikenal:
        return nilai_v3
    dikenal, nilai_keamanan = _builtin_keamanan(name, args)
    if dikenal:
        return nilai_keamanan
    if name == "cetak":
        print(" ".join(_to_text(a) for a in args))
        return None
    if name == "panjang":
        value = arg(0, None)
        if isinstance(value, (str, list, dict)):
            return float(len(value))
        return 0.0
    if name == "teks":
        return _to_text(arg(0, None))
    if name == "angka":
        return _to_number(arg(0, None))
    if name == "rentang":
        start = int(_to_number(arg(0)))
        end = int(_to_number(arg(1)))
        return [float(i) for i in range(start, end)]
    if name == "tambah":
        daftar = arg(0, None)
        if isinstance(daftar, list):
            daftar.append(arg(1, None))
            return daftar
        return None
    if name == "kamus":
        return {}
    if name == "hapus":
        wadah = arg(0, None)
        if isinstance(wadah, dict) and isinstance(arg(1, None), str):
            ada = arg(1) in wadah
            wadah.pop(arg(1), None)
            return ada
        if isinstance(wadah, _Objek) and isinstance(arg(1, None), str):
            ada = arg(1) in wadah.bidang
            wadah.bidang.pop(arg(1), None)
            return ada
        return False
    if name == "kunci":
        wadah = arg(0, None)
        if isinstance(wadah, dict):
            return list(wadah.keys())
        if isinstance(wadah, _Objek):
            return list(wadah.bidang.keys())
        return []
    if name == "ada":
        wadah = arg(0, None)
        if isinstance(wadah, dict):
            return arg(1, None) in wadah
        if isinstance(wadah, _Objek):
            return arg(1, None) in wadah.bidang or \
                _cari_metode(wadah.kelas, arg(1, None)) is not None
        return False
    if name == "mutlak":
        return abs(_to_number(arg(0)))
    if name == "akar":
        x = _to_number(arg(0))
        return math.sqrt(x) if x > 0 else 0.0
    if name == "pangkat":
        try:
            return float(math.pow(_to_number(arg(0)), _to_number(arg(1))))
        except (ValueError, OverflowError):
            return 0.0
    if name == "lantai":
        return float(math.floor(_to_number(arg(0))))
    if name == "bulat":
        return _round_half_away(_to_number(arg(0)))
    if name == "min":
        return min(_to_number(arg(0)), _to_number(arg(1)))
    if name == "maks":
        return max(_to_number(arg(0)), _to_number(arg(1)))
    if name == "sinus":
        return math.sin(_to_number(arg(0)))
    if name == "kosinus":
        return math.cos(_to_number(arg(0)))
    return None


def _equals(a, b):
    if isinstance(a, (list, dict, _Objek, _Kelas, _Closure)) or \
            isinstance(b, (list, dict, _Objek, _Kelas, _Closure)):
        return a is b
    if isinstance(a, bool) or isinstance(b, bool):
        return a is b
    if _is_number(a) and _is_number(b):
        return float(a) == float(b)
    if type(a) is not type(b):
        return False
    return a == b


def _compare(op, a, b):
    if _is_number(a) and _is_number(b):
        a, b = float(a), float(b)
    elif isinstance(a, str) and isinstance(b, str):
        pass
    else:
        return False
    if op == "LT":
        return a < b
    if op == "LE":
        return a <= b
    if op == "GT":
        return a > b
    return a >= b


def _index(container, index):
    if isinstance(container, dict):
        if isinstance(index, str):
            return container.get(index)
        kunci = list(container.keys())
        i = int(_to_number(index))
        if 0 <= i < len(kunci):
            return kunci[i]
        return None
    if isinstance(container, _Objek) and isinstance(index, str):
        return _ambil_atribut(container, index)
    if isinstance(container, (list, str)):
        i = int(_to_number(index))
        if 0 <= i < len(container):
            return container[i]
    return None


# ---------------------------------------------------------------------------
# Mesin virtual bytecode
# ---------------------------------------------------------------------------

class _Function:
    __slots__ = ("name", "params", "entry")

    def __init__(self, name, params, entry):
        self.name = name
        self.params = params
        self.entry = entry


class _Frame:
    __slots__ = ("func", "pc", "locals", "stack_base", "induk",
                 "hasil_objek")

    def __init__(self, func, locals_, stack_base, induk=None,
                 hasil_objek=None):
        self.func = func
        self.pc = func.entry
        self.locals = locals_
        self.stack_base = stack_base
        self.induk = induk or []       # lingkup closure yang ditangkap
        self.hasil_objek = hasil_objek  # konstruktor kelas mengembalikan ini


class VM:
    """Mesin virtual Nusantara.

    bytecode: bytes hasil compile_source().
    host_functions: dict nama -> callable Python; fungsi host yang tidak
    tersedia mengembalikan 0 agar program tetap aman berjalan.
    Variabel global dapat diakses lewat vm.globals.
    """

    def __init__(self, bytecode, host_functions=None):
        self.host_functions = dict(host_functions or {})
        self.globals = {}
        self._benih_acak = 123456789  # benih awal acak(), sama dgn VM C
        self.constants, self.functions, self.code = self._parse(bytecode)
        self._by_name = {f.name: f for f in self.functions}
        if "__awal" in self._by_name:
            self._run(self._by_name["__awal"], [])

    @staticmethod
    def _parse(bytecode):
        data = bytes(bytecode)
        pos = 0

        def need(count):
            if pos + count > len(data):
                raise NusantaraError("Bytecode rusak: berkas terpotong")

        def u8():
            nonlocal pos
            need(1)
            value = data[pos]
            pos += 1
            return value

        def u32():
            nonlocal pos
            need(4)
            value = struct.unpack_from("<I", data, pos)[0]
            pos += 4
            return value

        def i32():
            nonlocal pos
            need(4)
            value = struct.unpack_from("<i", data, pos)[0]
            pos += 4
            return value

        def text():
            nonlocal pos
            length = u32()
            need(length)
            value = data[pos:pos + length].decode("utf-8")
            pos += length
            return value

        need(4)
        if data[:4] != b"NUS1":
            raise NusantaraError("Bytecode rusak: bukan berkas .nbc Nusantara")
        pos = 4
        constants = []
        for _ in range(u32()):
            kind = u8()
            if kind == 0:
                need(8)
                constants.append(struct.unpack_from("<d", data, pos)[0])
                pos += 8
            elif kind == 1:
                constants.append(text())
            elif kind == 2:
                constants.append(bool(u8()))
            elif kind == 3:
                constants.append(None)
            else:
                raise NusantaraError(f"Bytecode rusak: jenis konstanta {kind}")
        functions = []
        for _ in range(u32()):
            name = text()
            params = [text() for _ in range(u32())]
            entry = u32()
            functions.append(_Function(name, params, entry))
        code = []
        for _ in range(u32()):
            code.append((u8(), i32()))
        return constants, functions, code

    def call(self, nama, args=None):
        """Panggil fungsi Nusantara berdasarkan nama; kembalikan nilainya."""
        func = self._by_name.get(nama)
        if func is None:
            raise NusantaraError(f"Fungsi '{nama}' tidak ditemukan")
        return self._run(func, list(args or []))

    def _make_frame(self, func, args, stack_base, induk=None,
                    hasil_objek=None):
        if func.name == "__awal":
            # Lingkup lokal __awal adalah variabel global itu sendiri.
            locals_ = self.globals
        else:
            locals_ = {}
            for i, param in enumerate(func.params):
                locals_[param] = args[i] if i < len(args) else None
        return _Frame(func, locals_, stack_base, induk, hasil_objek)

    def _frame_closure(self, closure, args, stack_base, hasil_objek=None):
        if closure.terikat is not None:
            args = [closure.terikat] + list(args)
        induk = [closure.locals] + list(closure.induk)
        return self._make_frame(self.functions[closure.func], args,
                                stack_base, induk, hasil_objek)

    def _run(self, func, args):
        stack = []
        frames = [self._make_frame(func, args, 0)]
        constants = self.constants
        code = self.code
        # Penangkap coba aktif: (indeks bingkai, alamat handler,
        # panjang tumpukan saat TRY_BEGIN). Puncak = terdalam.
        penangkap = []

        def lempar_nilai(nilai):
            """Unwind ke handler terdalam; True bila tertangkap."""
            if not penangkap:
                raise NusantaraError(_to_text(nilai))
            indeks_bingkai, alamat, panjang_tumpukan = penangkap.pop()
            del frames[indeks_bingkai + 1:]
            del stack[panjang_tumpukan:]
            stack.append(nilai)
            frames[-1].pc = alamat
            return True

        while frames:
            frame = frames[-1]
            if frame.pc < 0 or frame.pc >= len(code):
                raise NusantaraError("Bytecode rusak: alamat instruksi di luar jangkauan")
            opcode, operand = code[frame.pc]
            frame.pc += 1

            if opcode == 0:    # PUSH_CONST
                stack.append(constants[operand])
            elif opcode == 1:  # POP
                stack.pop()
            elif opcode == 2:  # DUP
                stack.append(stack[-1])
            elif opcode == 3:  # LOAD_VAR
                name = constants[operand]
                if name in frame.locals:
                    stack.append(frame.locals[name])
                else:
                    for lingkup in frame.induk:
                        if name in lingkup:
                            stack.append(lingkup[name])
                            break
                    else:
                        stack.append(self.globals.get(name))
            elif opcode == 4:  # STORE_VAR
                name = constants[operand]
                value = stack.pop()
                if name in frame.locals:
                    frame.locals[name] = value
                else:
                    for lingkup in frame.induk:
                        if name in lingkup:
                            lingkup[name] = value
                            break
                    else:
                        if name in self.globals:
                            self.globals[name] = value
                        else:
                            frame.locals[name] = value
            elif opcode == 5:  # DECLARE_VAR
                frame.locals[constants[operand]] = stack.pop()
            elif opcode == 6:  # ADD
                b, a = stack.pop(), stack.pop()
                if isinstance(a, str) or isinstance(b, str):
                    stack.append(_to_text(a) + _to_text(b))
                else:
                    stack.append(_to_number(a) + _to_number(b))
            elif opcode == 7:  # SUB
                b, a = stack.pop(), stack.pop()
                stack.append(_to_number(a) - _to_number(b))
            elif opcode == 8:  # MUL
                b, a = stack.pop(), stack.pop()
                stack.append(_to_number(a) * _to_number(b))
            elif opcode == 9:  # DIV
                b, a = stack.pop(), stack.pop()
                b = _to_number(b)
                if b == 0:
                    lempar_nilai("pembagian dengan nol")
                else:
                    stack.append(_to_number(a) / b)
            elif opcode == 10:  # MOD
                b, a = stack.pop(), stack.pop()
                b = _to_number(b)
                if b == 0:
                    lempar_nilai("modulo dengan nol")
                else:
                    stack.append(math.fmod(_to_number(a), b))
            elif opcode == 11:  # NEG
                stack.append(-_to_number(stack.pop()))
            elif opcode == 12:  # NOT
                stack.append(not _truthy(stack.pop()))
            elif opcode == 13:  # EQ
                b, a = stack.pop(), stack.pop()
                stack.append(_equals(a, b))
            elif opcode == 14:  # NE
                b, a = stack.pop(), stack.pop()
                stack.append(not _equals(a, b))
            elif opcode in (15, 16, 17, 18):  # LT LE GT GE
                b, a = stack.pop(), stack.pop()
                op_name = {15: "LT", 16: "LE", 17: "GT", 18: "GE"}[opcode]
                stack.append(_compare(op_name, a, b))
            elif opcode == 19:  # JUMP
                frame.pc = operand
            elif opcode == 20:  # JUMP_IF_FALSE
                if not _truthy(stack.pop()):
                    frame.pc = operand
            elif opcode == 21:  # JUMP_IF_TRUE
                if _truthy(stack.pop()):
                    frame.pc = operand
            elif opcode == 22:  # CALL_FUNC
                argc = operand & 0xFF
                callee = self.functions[operand >> 8]
                call_args = stack[len(stack) - argc:] if argc else []
                if argc:
                    del stack[len(stack) - argc:]
                frames.append(self._make_frame(callee, list(call_args), len(stack)))
            elif opcode == 23:  # CALL_BUILTIN
                argc = operand & 0xFF
                name = constants[operand >> 8]
                call_args = stack[len(stack) - argc:] if argc else []
                if argc:
                    del stack[len(stack) - argc:]
                stack.append(_builtin(name, list(call_args), self))
            elif opcode == 24:  # RETURN
                # Handler coba milik bingkai ini dibuang; kembali di
                # dalam coba tidak boleh tertangkap handler-nya sendiri.
                while penangkap and penangkap[-1][0] == len(frames) - 1:
                    penangkap.pop()
                value = stack.pop() if len(stack) > frame.stack_base else None
                if frame.hasil_objek is not None:
                    value = frame.hasil_objek
                del stack[frame.stack_base:]
                frames.pop()
                if not frames:
                    return value
                stack.append(value)
            elif opcode == 25:  # BUILD_LIST
                if operand:
                    items = stack[len(stack) - operand:]
                    del stack[len(stack) - operand:]
                    stack.append(list(items))
                else:
                    stack.append([])
            elif opcode == 26:  # INDEX
                index = stack.pop()
                container = stack.pop()
                stack.append(_index(container, index))
            elif opcode == 27:  # STORE_INDEX
                value = stack.pop()
                index = stack.pop()
                container = stack.pop()
                if isinstance(container, list):
                    i = int(_to_number(index))
                    if 0 <= i < len(container):
                        container[i] = value
                elif isinstance(container, dict) and isinstance(index, str):
                    container[index] = value
                elif isinstance(container, _Objek) and isinstance(index, str):
                    container.bidang[index] = value
                stack.append(value)
            elif opcode == 28:  # CALL_HOST
                argc = operand & 0xFF
                name = constants[operand >> 8]
                call_args = stack[len(stack) - argc:] if argc else []
                if argc:
                    del stack[len(stack) - argc:]
                host = self.host_functions.get(name)
                if host is None:
                    stack.append(0.0)
                else:
                    result = host(*call_args)
                    stack.append(0.0 if result is None else result)
            elif opcode == 29:  # BUILD_DICT
                hasil = {}
                if operand:
                    items = stack[len(stack) - 2 * operand:]
                    del stack[len(stack) - 2 * operand:]
                    for i in range(operand):
                        hasil[_to_text(items[2 * i])] = items[2 * i + 1]
                stack.append(hasil)
            elif opcode == 30:  # GET_ATTR
                stack.append(_ambil_atribut(stack.pop(), constants[operand]))
            elif opcode == 31:  # SET_ATTR
                value = stack.pop()
                objek = stack.pop()
                if isinstance(objek, _Objek):
                    objek.bidang[constants[operand]] = value
                elif isinstance(objek, dict):
                    objek[constants[operand]] = value
                stack.append(value)
            elif opcode == 32:  # MAKE_CLOSURE
                stack.append(_Closure(operand, frame.locals,
                                      list(frame.induk)))
            elif opcode == 33:  # CALL_VALUE
                argc = operand
                call_args = stack[len(stack) - argc:] if argc else []
                if argc:
                    del stack[len(stack) - argc:]
                callee = stack.pop()
                if isinstance(callee, _Closure):
                    frames.append(self._frame_closure(
                        callee, list(call_args), len(stack)))
                elif isinstance(callee, _Kelas):
                    objek = _Objek(callee)
                    rantai = []
                    k = callee
                    while k is not None:
                        rantai.append(k)
                        k = k.induk
                    for k in reversed(rantai):
                        for nama_bidang, bawaan in k.bidang.items():
                            objek.bidang[nama_bidang] = _salin_dalam(bawaan)
                    buat = _cari_metode(callee, "buat")
                    if isinstance(buat, _Closure):
                        terikat = _Closure(buat.func, buat.locals,
                                           buat.induk, terikat=objek)
                        frames.append(self._frame_closure(
                            terikat, list(call_args), len(stack),
                            hasil_objek=objek))
                    else:
                        stack.append(objek)
                else:
                    stack.append(None)
            elif opcode == 34:  # BUILD_CLASS
                bidang = stack.pop()
                metode = stack.pop()
                induk = stack.pop()
                nama = stack.pop()
                stack.append(_Kelas(_to_text(nama), induk,
                                    metode if isinstance(metode, dict) else {},
                                    bidang if isinstance(bidang, dict) else {}))
            elif opcode == 35:  # TRY_BEGIN
                penangkap.append((len(frames) - 1, operand, len(stack)))
            elif opcode == 36:  # TRY_END
                if penangkap and penangkap[-1][0] == len(frames) - 1:
                    penangkap.pop()
            elif opcode == 37:  # THROW
                lempar_nilai(stack.pop() if stack else None)
            else:
                raise NusantaraError(f"Bytecode rusak: opcode {opcode} tidak dikenal")
        return None


# ---------------------------------------------------------------------------
# Alat bantu: pemeriksa kode dan pemformat kode
# ---------------------------------------------------------------------------

# Fungsi tuan rumah runtime Android (lihat SPESIFIKASI.md); panggilan
# lain yang tidak dikenal pemeriksa anggap kemungkinan salah ketik.
HOST_NAMES = {
    "layar_lebar", "layar_tinggi", "gambar_latar", "gambar_kotak",
    "gambar_kotak_bulat", "gambar_teks", "atur_eq", "atur_eq_channel",
    "atur_crossover_channel", "atur_low_mid_high", "atur_mixer",
    "atur_kompresor", "atur_bass_panjang", "atur_potong_frekuensi",
    "atur_gema", "atur_info_preset", "eq_global_nyalakan",
    "eq_global_matikan", "eq_global_status", "ciri_suara",
    "spektrum_teks", "catat_tombol", "catat_kolom", "catat_kolom_teks",
    "catat_status", "baca_teks", "simpan_teks", "waktu_ms",
    # host v3 (PlaMedia dsb.)
    "folder_aplikasi", "folder_luar", "minta_izin", "kamera_foto",
    "kamera_buka", "kamera_jepret", "kamera_tutup",
    "pilih_berkas",
    "sensor_baca", "lokasi_terakhir", "bluetooth_status",
    "bluetooth_daftar", "bluetooth_kirim", "kerja_latar",
    "kerja_latar_selesai", "foto_info", "foto_olah", "audio_info",
    "audio_potong", "audio_volume", "video_info", "video_potong",
    "video_gabung", "video_tulisan", "video_efek",
    "video_ekspor_bingkai",
    # host internet v3 (Android: HttpURLConnection di runtime;
    # CLI Python: urllib di _host_internet bawah)
    "internet_ambil", "internet_kirim", "internet_unduh",
    "internet_unggah",
    # host basis data v3 (Android: SQLite runtime; CLI: sqlite3)
    "basis_data_jalankan", "basis_data_tanya",
    # host toko (runtime/jalur_toko.h; CLI: tiruan aman di
    # _host_toko agar logika aplikasi bisa diuji di komputer)
    "toko_versi_terpasang", "toko_nama_versi", "toko_abi",
    "toko_buka", "toko_lepas", "toko_pasang", "toko_status",
    "toko_unduh", "toko_unduh_status", "toko_unduh_batal",
    "toko_notifikasi", "toko_notifikasi_hapus",
    "toko_jadwal_periksa",
}


class _Pemeriksa:
    def __init__(self, peta):
        self.peta = peta
        self.temuan = []          # dict berkas/baris/tingkat/pesan
        self.globals = set()
        self.top_functions = {}   # nama -> jumlah parameter
        self.classes = {}         # nama -> (bidang set, metode dict)
        self.scopes = []          # list dict nama -> arity atau None
        self.in_function = 0
        self.in_method = 0

    def lapor(self, line, pesan, tingkat="kesalahan"):
        berkas, baris = (self.peta[line - 1]
                         if line and 1 <= line <= len(self.peta)
                         else ("<sumber>", line or 0))
        self.temuan.append({"berkas": berkas, "baris": baris,
                            "tingkat": tingkat, "pesan": pesan})

    def dikenal(self, name):
        return (name in self.globals or name in self.top_functions
                or name in self.classes
                or any(name in s for s in self.scopes))

    def arity(self, name):
        for scope in reversed(self.scopes):
            if name in scope:
                return scope[name]
        return self.top_functions.get(name)

    def declare(self, name, line, arity=None):
        if self.scopes and name in self.scopes[-1]:
            self.lapor(line, f"'{name}' dibuat dua kali di lingkup yang sama",
                       "peringatan")
        if self.scopes:
            self.scopes[-1][name] = arity

    def check_program(self, items):
        for it in items:
            if it[0] == "fungsi":
                if it[1] in self.top_functions:
                    self.lapor(it[4], f"fungsi '{it[1]}' dibuat lebih dari sekali")
                if it[1] in BUILTIN_NAMES:
                    self.lapor(it[4], f"nama fungsi '{it[1]}' bentrok dengan "
                                      "fungsi bawaan")
                self.top_functions[it[1]] = len(it[2])
                if len(set(it[2])) != len(it[2]):
                    self.lapor(it[4], f"parameter fungsi '{it[1]}' ada yang sama")
            elif it[0] in ("isi", "kelas"):
                if it[1] in self.globals or it[1] in self.classes:
                    self.lapor(it[-1], f"'{it[1]}' dibuat lebih dari sekali",
                               "peringatan")
                if it[0] == "isi":
                    self.globals.add(it[1])
                else:
                    fields = {m[1] for m in it[3] if m[0] == "isi"}
                    methods = {m[1]: len(m[2]) for m in it[3]
                               if m[0] == "fungsi"}
                    self.classes[it[1]] = (fields, methods)
        self.scopes = [{}]
        for it in items:
            if it[0] == "fungsi":
                self.check_function(it)
            else:
                self.check_stmt(it)
        self.scopes = []
        return self.temuan

    def check_function(self, node, method=False):
        _, _name, params, body, _line = node
        self.scopes.append({p: None for p in params})
        if method:
            self.scopes[-1]["ini"] = None
            self.in_method += 1
        self.in_function += 1
        self.check_block(body, new_scope=False)
        self.in_function -= 1
        if method:
            self.in_method -= 1
        self.scopes.pop()

    def check_block(self, stmts, new_scope=True):
        if new_scope:
            self.scopes.append({})
        sudah_kembali = False
        for stmt in stmts:
            if sudah_kembali:
                self.lapor(stmt[-1], "pernyataan sesudah 'kembali' "
                                     "tidak akan pernah dijalankan",
                           "peringatan")
                sudah_kembali = False
            self.check_stmt(stmt)
            if stmt[0] in ("kembali", "lempar"):
                sudah_kembali = True
        if new_scope:
            self.scopes.pop()

    def check_stmt(self, stmt):
        kind = stmt[0]
        if kind == "isi":
            _, name, value, line = stmt
            if value is not None:
                self.check_expr(value)
            if self.in_function or self.scopes != [{}]:
                self.declare(name, line)
        elif kind == "fungsi":
            self.declare(stmt[1], stmt[4], len(stmt[2]))
            self.check_function(stmt)
        elif kind == "kelas":
            _, name, parent, members, line = stmt
            if parent is not None and parent not in self.classes \
                    and not self.dikenal(parent):
                self.lapor(line, f"kelas induk '{parent}' tidak dikenal")
            if self.in_function:
                self.declare(name, line)
            fields = [m[1] for m in members if m[0] == "isi"]
            methods = [m[1] for m in members if m[0] == "fungsi"]
            for nama in fields:
                if fields.count(nama) > 1:
                    self.lapor(line, f"bidang '{nama}' dibuat dua kali "
                                     f"di kelas {name}")
                    break
            for nama in methods:
                if methods.count(nama) > 1:
                    self.lapor(line, f"metode '{nama}' dibuat dua kali "
                                     f"di kelas {name}")
                    break
            for m in members:
                if m[0] == "isi":
                    if m[2] is not None:
                        self.check_expr(m[2])
                else:
                    self.check_function(m, method=True)
        elif kind == "tugas":
            _, target, value, line = stmt
            self.check_expr(value)
            if target[0] == "var":
                if not self.dikenal(target[1]):
                    self.lapor(line, f"variabel '{target[1]}' diisi sebelum "
                                     "dibuat dengan 'isi'", "peringatan")
            else:
                self.check_expr(target)
        elif kind == "ekspr":
            self.check_expr(stmt[1])
        elif kind == "blok":
            self.check_block(stmt[1])
        elif kind == "jika":
            self.check_expr(stmt[1])
            self.check_block(stmt[2])
            if stmt[3] is not None:
                self.check_block(stmt[3])
        elif kind == "selama":
            self.check_expr(stmt[1])
            self.check_block(stmt[2])
        elif kind == "untuk":
            self.check_expr(stmt[2])
            self.scopes.append({stmt[1]: None})
            self.check_block(stmt[3])
            self.scopes.pop()
        elif kind == "coba":
            self.check_block(stmt[1])
            self.scopes.append({stmt[2]: None})
            self.check_block(stmt[3])
            self.scopes.pop()
        elif kind == "lempar":
            self.check_expr(stmt[1])
        elif kind == "kembali":
            if not self.in_function:
                self.lapor(stmt[2], "'kembali' hanya boleh di dalam fungsi")
            if stmt[1] is not None:
                self.check_expr(stmt[1])

    def check_expr(self, expr):
        kind = expr[0]
        if kind == "var":
            name, line = expr[1], expr[2]
            if name == "ini" and not self.in_method:
                self.lapor(line, "'ini' hanya boleh dipakai di dalam metode kelas")
            elif not self.dikenal(name):
                self.lapor(line, f"variabel '{name}' tidak dikenal "
                                 "(belum dibuat dengan 'isi'?)")
        elif kind == "panggil":
            _, name, args, line = expr
            for arg in args:
                self.check_expr(arg)
            arity = self.arity(name)
            if arity is not None and arity != len(args):
                self.lapor(line, f"fungsi '{name}' menerima {arity} "
                                 f"argumen, dipanggil dengan {len(args)}")
            elif arity is None and name not in BUILTIN_NAMES \
                    and name not in HOST_NAMES and name not in self.classes \
                    and not self.dikenal(name):
                self.lapor(line, f"fungsi '{name}' tidak dikenal "
                                 "(salah ketik, atau fungsi tuan rumah?)",
                           "peringatan")
        elif kind == "panggil_nilai":
            self.check_expr(expr[1])
            for arg in expr[2]:
                self.check_expr(arg)
        elif kind == "fungsi":
            self.check_function(expr)
        elif kind in ("daftar",):
            for item in expr[1]:
                self.check_expr(item)
        elif kind == "kamus":
            seen = set()
            for key, value in expr[1]:
                if key in seen:
                    self.lapor(expr[2], f"kunci kamus '{key}' ditulis dua kali",
                               "peringatan")
                seen.add(key)
                self.check_expr(value)
        elif kind == "titik":
            self.check_expr(expr[1])
        elif kind == "indeks":
            self.check_expr(expr[1])
            self.check_expr(expr[2])
        elif kind in ("neg", "bukan"):
            self.check_expr(expr[1])
        elif kind in ("bin", "dan", "atau"):
            self.check_expr(expr[2] if kind == "bin" else expr[1])
            self.check_expr(expr[3] if kind == "bin" else expr[2])
        # angka/teks/benar/salah/kosong: tidak ada yang diperiksa


def periksa_source(sumber, basis=None, nama_berkas=None):
    """Periksa kode tanpa menjalankannya.

    Kembali daftar temuan dict {berkas, baris, tingkat, pesan};
    tingkat "kesalahan" atau "peringatan".
    """
    try:
        sumber_gabung, peta = gabung_modul_peta(sumber, basis, nama_berkas)
    except NusantaraError as exc:
        return [{"berkas": exc.berkas or nama_berkas or "<sumber>",
                 "baris": exc.baris or 0, "tingkat": "kesalahan",
                 "pesan": exc.pesan}]
    try:
        items = _Parser(_lex(sumber_gabung)).parse_program()
    except NusantaraError as exc:
        exc = _petakan_galat(exc, peta)
        return [{"berkas": exc.berkas or nama_berkas or "<sumber>",
                 "baris": exc.baris or 0, "tingkat": "kesalahan",
                 "pesan": exc.pesan}]
    return _Pemeriksa(peta).check_program(items)


# -- pemformat ---------------------------------------------------------------

_PRIORITAS = {"atau": 1, "dan": 2, "==": 3, "!=": 3, "<": 4, "<=": 4,
              ">": 4, ">=": 4, "+": 5, "-": 5, "*": 6, "/": 6, "%": 6}


def _format_teks(value):
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') \
        .replace("\n", "\\n").replace("\t", "\\t") + '"'


def _format_expr(expr, induk=0):
    kind = expr[0]
    if kind == "angka":
        v = expr[1]
        return str(int(v)) if float(v).is_integer() else repr(v)
    if kind == "teks":
        return _format_teks(expr[1])
    if kind in ("benar", "salah", "kosong"):
        return kind
    if kind == "var":
        return expr[1]
    if kind == "daftar":
        return "[" + ", ".join(_format_expr(i) for i in expr[1]) + "]"
    if kind == "kamus":
        return "{" + ", ".join(
            f"{_format_teks(k)}: {_format_expr(v)}" for k, v in expr[1]) + "}"
    if kind == "fungsi":
        nama = f" {expr[1]}" if expr[1] else ""
        badan = _format_block(expr[3], 0)
        return f"fungsi{nama}({', '.join(expr[2])}) {badan}"
    if kind == "titik":
        return f"{_format_expr(expr[1], 8)}.{expr[2]}"
    if kind == "indeks":
        return f"{_format_expr(expr[1], 8)}[{_format_expr(expr[2])}]"
    if kind == "panggil":
        return f"{expr[1]}({', '.join(_format_expr(a) for a in expr[2])})"
    if kind == "panggil_nilai":
        return (f"{_format_expr(expr[1], 8)}"
                f"({', '.join(_format_expr(a) for a in expr[2])})")
    if kind == "neg":
        return "-" + _format_expr(expr[1], 7)
    if kind == "bukan":
        return "bukan " + _format_expr(expr[1], 7)
    if kind in ("bin", "dan", "atau"):
        op = expr[1] if kind == "bin" else kind
        kiri = expr[2] if kind == "bin" else expr[1]
        kanan = expr[3] if kind == "bin" else expr[2]
        p = _PRIORITAS[op]
        teks = f"{_format_expr(kiri, p)} {op} {_format_expr(kanan, p + 1)}"
        return f"({teks})" if p < induk else teks
    return "kosong"  # pragma: no cover


def _format_block(stmts, indent):
    if not stmts:
        return "{}"
    pad = "    " * (indent + 1)
    isi = "\n".join(pad + _format_stmt(stmt, indent + 1) for stmt in stmts)
    return "{\n" + isi + "\n" + "    " * indent + "}"


def _format_stmt(stmt, indent=0):
    kind = stmt[0]
    if kind == "isi":
        if stmt[2] is None:
            return f"isi {stmt[1]}"
        return f"isi {stmt[1]} = {_format_expr(stmt[2])}"
    if kind == "fungsi":
        return (f"fungsi {stmt[1]}({', '.join(stmt[2])}) "
                f"{_format_block(stmt[3], indent)}")
    if kind == "kelas":
        induk = f" turunan dari {stmt[2]}" if stmt[2] else ""
        if not stmt[3]:
            return f"kelas {stmt[1]}{induk} {{}}"
        pad = "    " * (indent + 1)
        isi = "\n".join(pad + _format_stmt(m, indent + 1) for m in stmt[3])
        return (f"kelas {stmt[1]}{induk} {{\n{isi}\n"
                + "    " * indent + "}")
    if kind == "tugas":
        return f"{_format_expr(stmt[1])} = {_format_expr(stmt[2])}"
    if kind == "ekspr":
        return _format_expr(stmt[1])
    if kind == "blok":
        return _format_block(stmt[1], indent)
    if kind == "jika":
        teks = f"jika {_format_expr(stmt[1])} {_format_block(stmt[2], indent)}"
        if stmt[3] is not None:
            if len(stmt[3]) == 1 and stmt[3][0][0] == "jika":
                teks += " kalau tidak " + _format_stmt(stmt[3][0], indent)
            else:
                teks += f" kalau tidak {_format_block(stmt[3], indent)}"
        return teks
    if kind == "selama":
        return f"selama {_format_expr(stmt[1])} {_format_block(stmt[2], indent)}"
    if kind == "untuk":
        return (f"untuk {stmt[1]} dalam {_format_expr(stmt[2])} "
                f"{_format_block(stmt[3], indent)}")
    if kind == "coba":
        return (f"coba {_format_block(stmt[1], indent)} "
                f"tangkap {stmt[2]} {_format_block(stmt[3], indent)}")
    if kind == "lempar":
        return f"lempar {_format_expr(stmt[1])}"
    if kind == "kembali":
        return "kembali" + (f" {_format_expr(stmt[1])}"
                             if stmt[1] is not None else "")
    return ""  # pragma: no cover


def format_source(sumber, basis=None, nama_berkas=None):
    """Rapikan kode Nusantara: indentasi 4 spasi, spasi operator rata.

    Komentar tidak dipertahankan (pemformat bekerja dari pohon sintaks).
    Modul `masukkan` tidak digabungkan; format per berkas.
    """
    masukkan = []

    def simpan(cocok):
        masukkan.append(cocok.group(0).strip())
        return f"isi __masukkan_{len(masukkan) - 1}"

    sumber = re.sub(r'^\s*masukkan\s+"[^"]+"\s*$', simpan, sumber,
                    flags=re.MULTILINE)
    try:
        items = _Parser(_lex(sumber)).parse_program()
    except NusantaraError as exc:
        if nama_berkas and not exc.berkas:
            raise NusantaraError(exc.pesan, baris=exc.baris,
                                 berkas=nama_berkas) from None
        raise
    hasil = "\n\n".join(_format_stmt(it) for it in items) + "\n"
    for i, baris in enumerate(masukkan):
        hasil = hasil.replace(f"isi __masukkan_{i}", baris)
    return hasil



# ---------------------------------------------------------------------------
# Host internet untuk CLI (urllib pustaka standar)
# Di Android fungsi yang sama disediakan runtime lewat
# HttpURLConnection; di sini CLI run/run-bytecode menyediakannya.
# Gagal (jaringan, status HTTP, skema bukan http/https, isi melebihi
# batas) mengembalikan teks kosong / 0, tidak pernah crash.
# ---------------------------------------------------------------------------

_INTERNET_BATAS = 10_000_000  # byte maksimum satu balasan
_INTERNET_TIMEOUT = 15        # detik


def _internet_baca(url, data=None, jenis_isi=None):
    """GET (data None) atau POST; kembali bytes atau None bila gagal."""
    import urllib.error
    import urllib.request

    if not isinstance(url, str) or not (
            url.startswith("http://") or url.startswith("https://")):
        return None
    permintaan = urllib.request.Request(
        url, data=data, method="POST" if data is not None else "GET",
        headers={"User-Agent": "Nusantara/3",
                 **({"Content-Type": jenis_isi} if jenis_isi else {})})
    try:
        with urllib.request.urlopen(
                permintaan, timeout=_INTERNET_TIMEOUT) as balasan:
            isi = balasan.read(_INTERNET_BATAS + 1)
    except (urllib.error.URLError, OSError, ValueError):
        return None
    if len(isi) > _INTERNET_BATAS:
        return None
    return isi


def _host_internet():
    """Dict fungsi host internet_* untuk VM CLI."""
    def internet_ambil(url):
        isi = _internet_baca(_to_text(url))
        return "" if isi is None else isi.decode("utf-8", "replace")

    def internet_kirim(url, teks):
        isi = _internet_baca(_to_text(url),
                             _to_text(teks).encode("utf-8"),
                             "text/plain; charset=utf-8")
        return "" if isi is None else isi.decode("utf-8", "replace")

    def internet_unduh(url, jalur):
        isi = _internet_baca(_to_text(url))
        if isi is None:
            return 0.0
        try:
            with open(_to_text(jalur), "wb") as fh:
                fh.write(isi)
        except OSError:
            return 0.0
        return 1.0

    def internet_unggah(url, jalur):
        try:
            with open(_to_text(jalur), "rb") as fh:
                data = fh.read(_INTERNET_BATAS + 1)
        except OSError:
            return ""
        if len(data) > _INTERNET_BATAS:
            return ""
        isi = _internet_baca(_to_text(url), data,
                             "application/octet-stream")
        return "" if isi is None else isi.decode("utf-8", "replace")

    return {"internet_ambil": internet_ambil,
            "internet_kirim": internet_kirim,
            "internet_unduh": internet_unduh,
            "internet_unggah": internet_unggah}


def _host_basis_data():
    """Dict fungsi host basis_data_* untuk VM CLI (sqlite3).

    basis_data_jalankan(jalur, sql) -> 1 berhasil / 0 gagal.
    basis_data_tanya(jalur, sql) -> teks: baris dipisah newline,
    kolom dipisah tab, kosong menjadi teks kosong; gagal -> "".
    Satu pernyataan SQL per panggilan.
    """
    def basis_data_jalankan(jalur, sql):
        import sqlite3
        try:
            sambungan = sqlite3.connect(_to_text(jalur))
            try:
                sambungan.execute(_to_text(sql))
                sambungan.commit()
            finally:
                sambungan.close()
            return 1.0
        except Exception:
            return 0.0

    def basis_data_tanya(jalur, sql):
        import sqlite3
        try:
            sambungan = sqlite3.connect(_to_text(jalur))
            try:
                baris_baris = sambungan.execute(_to_text(sql)).fetchall()
            finally:
                sambungan.close()
        except Exception:
            return ""
        hasil = []
        for baris in baris_baris:
            kolom = []
            for nilai in baris:
                if nilai is None:
                    kolom.append("")
                elif isinstance(nilai, bytes):
                    kolom.append(nilai.decode("utf-8", "replace"))
                elif isinstance(nilai, float):
                    kolom.append(_to_text(nilai))
                else:
                    kolom.append(str(nilai))
            hasil.append("\t".join(kolom))
        return "\n".join(hasil)

    return {"basis_data_jalankan": basis_data_jalankan,
            "basis_data_tanya": basis_data_tanya}


def _host_toko():
    """Tiruan host toko untuk CLI: tidak memasang apa pun.

    toko_versi_terpasang membaca lingkungan NUSANTARA_TOKO_TERpasang
    berbentuk "paket=versionCode;paket=versionCode" agar uji
    logika tombol Instal/Perbarui/Buka bisa dijalankan di
    komputer. Unduhan sungguhan memakai internet_unduh biasa
    dengan keadaan persen sederhana.
    """
    import os
    terpasang = {}
    for potong in os.environ.get(
            "NUSANTARA_TOKO_TERPASANG", "").split(";"):
        if "=" in potong:
            paket, versi = potong.split("=", 1)
            try:
                terpasang[paket.strip()] = float(versi)
            except ValueError:
                pass
    keadaan = {"status": "", "unduh": "diam"}

    def toko_versi_terpasang(paket):
        return terpasang.get(_to_text(paket), -1.0)

    def toko_nama_versi(paket):
        return ""

    def toko_abi():
        return os.environ.get("NUSANTARA_TOKO_ABI", "arm64-v8a")

    def toko_buka(paket):
        return 1.0 if _to_text(paket) in terpasang else 0.0

    def toko_lepas(paket, nama=""):
        keadaan["status"] = "Menghapus %s (tiruan CLI)" % (
            _to_text(nama) or _to_text(paket))
        return "status=ok;keadaan=menunggu_sistem"

    def toko_pasang(jalur, paket, nama="", versi_min=0):
        keadaan["status"] = "Memasang %s (tiruan CLI)" % (
            _to_text(nama) or _to_text(paket))
        return "status=ok;keadaan=memasang"

    def toko_status():
        return keadaan["status"]

    def toko_unduh(url, jalur):
        hasil = _host_internet()["internet_unduh"](url, jalur)
        keadaan["unduh"] = "selesai" if hasil else "gagal"
        return ("status=ok;keadaan=mengunduh" if hasil
                else "status=gagal;sebab=unduhan CLI gagal")

    def toko_unduh_status():
        return ("status=ok;keadaan=%s;persen=%d;byte=0;total=-1;"
                "kecepatan=0;sisa_detik=-1;sebab="
                % (keadaan["unduh"],
                   100 if keadaan["unduh"] == "selesai" else -1))

    def toko_unduh_batal():
        keadaan["unduh"] = "dibatalkan"
        return "status=ok;keadaan=membatalkan"

    return {
        "toko_versi_terpasang": toko_versi_terpasang,
        "toko_nama_versi": toko_nama_versi,
        "toko_abi": toko_abi,
        "toko_buka": toko_buka,
        "toko_lepas": toko_lepas,
        "toko_pasang": toko_pasang,
        "toko_status": toko_status,
        "toko_unduh": toko_unduh,
        "toko_unduh_status": toko_unduh_status,
        "toko_unduh_batal": toko_unduh_batal,
        "toko_notifikasi": lambda judul, isi="": 1.0,
        "toko_notifikasi_hapus": lambda: 1.0,
        "toko_jadwal_periksa": lambda: 1.0,
    }


def _host_cli():
    """Semua fungsi host yang disediakan CLI run/run-bytecode."""
    host = _host_internet()
    host.update(_host_basis_data())
    host.update(_host_toko())
    return host

# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def _read_source(path):
    with open(path, "r", encoding="utf-8") as fh:
        return fh.read()


def main(argv=None):
    argv = list(sys.argv[1:] if argv is None else argv)
    usage = ("Pemakaian:\n"
             "  nusantara.py compile masuk.nus keluar.nbc\n"
             "  nusantara.py run masuk.nus\n"
             "  nusantara.py run-bytecode masuk.nbc\n"
             "  nusantara.py format masuk.nus [--tulis]\n"
             "  nusantara.py periksa masuk.nus")
    if not argv:
        print(usage, file=sys.stderr)
        return 2
    command = argv[0]
    try:
        if command == "compile" and len(argv) == 3:
            bytecode = compile_source(
                _read_source(argv[1]),
                os.path.dirname(os.path.abspath(argv[1])), argv[1])
            with open(argv[2], "wb") as fh:
                fh.write(bytecode)
            return 0
        if command == "run" and len(argv) == 2:
            vm = VM(compile_source(
                _read_source(argv[1]),
                os.path.dirname(os.path.abspath(argv[1])), argv[1]),
                _host_cli())
            vm.call("utama")
            return 0
        if command == "run-bytecode" and len(argv) == 2:
            with open(argv[1], "rb") as fh:
                vm = VM(fh.read(), _host_cli())
            vm.call("utama")
            return 0
        if command == "format" and len(argv) in (2, 3):
            hasil = format_source(_read_source(argv[1]),
                                  nama_berkas=argv[1])
            if len(argv) == 3 and argv[2] == "--tulis":
                with open(argv[1], "w", encoding="utf-8") as fh:
                    fh.write(hasil)
            elif len(argv) == 2:
                sys.stdout.write(hasil)
            else:
                print(usage, file=sys.stderr)
                return 2
            return 0
        if command == "periksa" and len(argv) == 2:
            temuan = periksa_source(
                _read_source(argv[1]),
                os.path.dirname(os.path.abspath(argv[1])), argv[1])
            for t in temuan:
                print(f"{t['berkas']}: Baris {t['baris']}: "
                      f"{t['tingkat']}: {t['pesan']}")
            if not temuan:
                print(f"{argv[1]}: tidak ada temuan")
            return 1 if any(t["tingkat"] == "kesalahan" for t in temuan) else 0
        print(usage, file=sys.stderr)
        return 2
    except NusantaraError as exc:
        print(f"Kesalahan Nusantara: {exc}", file=sys.stderr)
        return 1
    except OSError as exc:
        print(f"Kesalahan berkas: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
