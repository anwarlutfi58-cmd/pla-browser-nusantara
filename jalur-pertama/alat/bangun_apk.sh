#!/bin/sh
# Membangun APK PlaEqualizer tanpa Java/XML/aapt2/Gradle.
# OpenSSL hanya dipakai membuat kunci + sertifikat tanda tangan.
#
# Contoh:
#   ./bangun_apk.sh --so-arm64 ../runtime/libnusantara-arm64.so \
#       --so-armv7 ../runtime/libnusantara-armv7.so \
#       --nbc ../aplikasi/equalizer.nbc \
#       --nus ../aplikasi/equalizer.nus \
#       --out ../dist/EqualizerNusantara.apk
set -eu
DIR="$(cd "$(dirname "$0")" && pwd)"

mkdir -p "$DIR/kunci"
if [ ! -f "$DIR/kunci/kunci.pem" ] || [ ! -f "$DIR/kunci/sertifikat.pem" ]; then
    echo "Membuat kunci + sertifikat tanda tangan (sekali saja)..."
    openssl req -x509 -newkey rsa:2048 -nodes -days 10000 \
        -keyout "$DIR/kunci/kunci.pem" -out "$DIR/kunci/sertifikat.pem" \
        -subj "/CN=Nusantara/O=Nusantara/C=ID" 2>/dev/null
    chmod 600 "$DIR/kunci/kunci.pem"
fi

exec python3 "$DIR/kemas_apk.py" \
    --kunci "$DIR/kunci/kunci.pem" \
    --sertifikat "$DIR/kunci/sertifikat.pem" \
    "$@"
