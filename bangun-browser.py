#!/usr/bin/env python3
"""Bangun PlaBrowser Nusantara bertanda tangan kunci PLA resmi.

Kunci master di brankas lokal ~/workspace/pla-game-signing/
(kunci.p12 + sandi.properties). Skrip ini membaca sandi di
dalam prosesnya sendiri, mengubah p12 menjadi PEM sementara
di folder terbatas, mengemas APK, lalu menghapus PEM.
Nilai sandi/kunci tidak pernah dicetak, dicatat, atau
dimasukkan ke repo.
"""
import hashlib
import os
import subprocess
import sys
import tempfile

AKAR = os.path.dirname(os.path.abspath(__file__))
BRANKAS = os.path.expanduser("~/workspace/pla-game-signing")
SIDIK_RESmi = ("3C:F4:FF:F1:73:AF:5E:17:D9:F3:18:F3:B8:71:E0:56:"
               "22:7B:A1:CA:BA:54:3F:EF:25:E7:A3:51:E1:13:C2:8F")


def baca_sandi():
    if os.environ.get("PLA_KEYSTORE_PASSWORD"):
        return os.environ["PLA_KEYSTORE_PASSWORD"]
    isi = {}
    with open(os.path.join(BRANKAS, "sandi.properties"),
              encoding="utf-8") as f:
        for baris in f:
            baris = baris.strip()
            if not baris or baris.startswith("#"):
                continue
            for pemisah in ("=", ":"):
                if pemisah in baris:
                    kunci, nilai = baris.split(pemisah, 1)
                    isi[kunci.strip().lower()] = nilai.strip()
                    break
    sandi = None
    for kunci, nilai in isi.items():
        if "pass" in kunci or "sandi" in kunci:
            sandi = nilai
            break
    if not sandi:
        raise SystemExit("sandi kunci tidak ditemukan di brankas")
    return sandi


def jalankan(perintah, env=None):
    hasil = subprocess.run(perintah, env=env,
                           capture_output=True, text=True)
    if hasil.returncode != 0:
        # Jangan cetak perintah/env (bisa memuat sandi).
        raise SystemExit("perintah gagal: %s\n%s"
                         % (perintah[0], hasil.stderr[-500:]))
    return hasil.stdout


def main():
    versi_code = int(sys.argv[1]) if len(sys.argv) > 1 else 1
    versi_nama = sys.argv[2] if len(sys.argv) > 2 else "0.1-uji"
    sandi = baca_sandi()
    env = dict(os.environ)
    env["PLA_SANDI_SEMENTARA"] = sandi
    with tempfile.TemporaryDirectory(
            prefix="pla-kunci-", dir="/tmp") as folder:
        os.chmod(folder, 0o700)
        kunci_pem = os.path.join(folder, "kunci.pem")
        sertifikat_pem = os.path.join(folder, "sertifikat.pem")
        p12 = os.path.join(BRANKAS, "kunci.p12")
        if os.environ.get("PLA_KEYSTORE_BASE64"):
            import base64
            p12 = os.path.join(folder, "kunci.p12")
            with open(p12, "wb") as f:
                f.write(base64.b64decode(
                    os.environ["PLA_KEYSTORE_BASE64"]))
        jalankan(["openssl", "pkcs12", "-legacy", "-in", p12,
                  "-passin", "env:PLA_SANDI_SEMENTARA",
                  "-nocerts", "-nodes", "-out", kunci_pem], env)
        jalankan(["openssl", "pkcs12", "-legacy", "-in", p12,
                  "-passin", "env:PLA_SANDI_SEMENTARA",
                  "-clcerts", "-nokeys",
                  "-out", sertifikat_pem], env)
        # Sidik jari sertifikat harus kunci PLA resmi.
        der_jalur = os.path.join(folder, "sertifikat.der")
        jalankan(["openssl", "x509", "-in", sertifikat_pem,
                  "-outform", "DER", "-out", der_jalur], env)
        with open(der_jalur, "rb") as f:
            sidik = hashlib.sha256(f.read()).hexdigest().upper()
        sidik_kolon = ":".join(
            sidik[i:i + 2] for i in range(0, len(sidik), 2))
        if sidik_kolon != SIDIK_RESmi:
            raise SystemExit(
                "sidik jari sertifikat bukan kunci PLA resmi, "
                "APK tidak dibangun")
        print("Sidik jari sertifikat cocok kunci PLA resmi.")
        runtime = os.path.join(AKAR, "jalur-pertama", "runtime",
                               "build")
        keluar = os.path.join(AKAR, "dist", "PlaBrowser.apk")
        hasil = jalankan([
            sys.executable,
            os.path.join(AKAR, "jalur-pertama", "alat",
                         "kemas_apk.py"),
            "--so-arm64",
            os.path.join(runtime, "arm64-v8a", "libnusantara.so"),
            "--so-armv7",
            os.path.join(runtime, "armeabi-v7a",
                         "libnusantara.so"),
            "--so-x86-64",
            os.path.join(runtime, "x86_64", "libnusantara.so"),
            "--nbc", os.path.join(AKAR, "dist", "browser.nbc"),
            "--nus", os.path.join(AKAR, "browser.nus"),
            "--dex",
            os.path.join(AKAR, "dist", "classes-browser.dex"),
            "--package", "id.pla.browser",
            "--label", "PlaBrowser",
            "--version-code", str(versi_code),
            "--version-name", versi_nama,
            "--mode-browser",
            "--kunci", kunci_pem,
            "--sertifikat", sertifikat_pem,
            "--out", keluar,
        ], env)
        print(hasil.strip())
    print("APK uji selesai: dist/PlaBrowser.apk")
    return 0


if __name__ == "__main__":
    sys.exit(main())
