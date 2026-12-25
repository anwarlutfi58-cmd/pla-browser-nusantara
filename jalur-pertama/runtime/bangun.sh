#!/bin/bash
# Membangun runtime Nusantara untuk Android tanpa NDK, tanpa Java,
# tanpa XML: clang + ld.lld, -nostdlib, stub .so buatan sendiri
# (SONAME libc.so/libdl.so/liblog.so/libandroid.so/libm.so) agar
# DT_NEEDED benar; simbol diselesaikan bionic saat runtime.
#
# Hasil:
#   runtime/build/arm64-v8a/libnusantara.so
#   runtime/build/armeabi-v7a/libnusantara.so
#   runtime/build/x86_64/libnusantara.so
# Pakai "./bangun.sh uji" untuk sekalian membangun & menjalankan
# uji host Linux (ASAN/UBSAN).
set -euo pipefail
cd "$(dirname "$0")"
ROOT="$PWD"
BUILD="$ROOT/build"
mkdir -p "$BUILD/arm64-v8a" "$BUILD/armeabi-v7a"

bangun_abi() {
    local abi="$1" target="$2"
    shift 2
    local stub="$BUILD/stub-$abi"
    mkdir -p "$stub" "$BUILD/$abi"
    for lib in libc libdl liblog libandroid libm; do
        clang -target "$target" "$@" -shared -nostdlib \
            -Wl,-soname,"$lib.so" -x c /dev/null -o "$stub/$lib.so"
    done
    # v37: DSP Murni dilepas atas keputusan bos; dsp.c/gema.c
    # tetap di proyek sebagai kode sumber, tidak dihubungkan
    # ke APK. --gc-sections membuang jalur tangkap yang sudah
    # tidak dirujuk dari android_main.c.
    clang -target "$target" "$@" -shared -nostdlib -fPIC -O2 \
        -Wall -Wextra -Wno-unused-parameter \
        -ffunction-sections -fdata-sections \
        -o "$BUILD/$abi/libnusantara.so" \
        vm.c android_main.c \
        -L"$stub" -Wl,--no-as-needed -Wl,--gc-sections \
        -lc -ldl -llog -landroid -lm \
        -Wl,-soname,libnusantara.so \
        -Wl,--allow-shlib-undefined
    echo "== $abi =="
    readelf -h "$BUILD/$abi/libnusantara.so" | grep -E "Class|Machine"
    readelf -d "$BUILD/$abi/libnusantara.so" | grep NEEDED
    for simbol in ANativeActivity_onCreate JNI_OnLoad \
        Java_id_pla_equalizer_MainActivity_nativeMulai \
        Java_id_pla_equalizer_LayananEq_nativeEqLayananMulai \
        Java_id_pla_equalizer_PendengarSentuh_nativeSentuh \
        Java_id_pla_equalizer_PendengarKlik_nativeKlik \
        Java_id_pla_equalizer_PendengarSinkron_nativeSinkron; do
        [ "$(readelf -W --dyn-syms "$BUILD/$abi/libnusantara.so" \
            | grep -c "$simbol")" -ge 1 ] || {
                echo "GAGAL: $simbol tidak diekspor ($abi)" >&2
                exit 1
            }
    done
    ls -lh "$BUILD/$abi/libnusantara.so"
}

bangun_abi arm64-v8a aarch64-linux-android
bangun_abi armeabi-v7a armv7a-linux-androideabi \
    -march=armv7-a -mfloat-abi=softfp
# x86_64 untuk emulator/perangkat langka (v14): clang setempat
# mendukung target ini dengan stub .so yang sama.
bangun_abi x86_64 x86_64-linux-android

if [ "${1:-}" = "uji" ]; then
    echo "== uji host Linux (ASAN/UBSAN) =="
    gcc -std=c99 -Wall -Wextra -g \
        -fsanitize=address,undefined \
        -o "$BUILD/uji_host" vm.c uji_host.c -lm
    echo "== uji DSP murni host Linux (ASAN/UBSAN) =="
    gcc -std=c99 -Wall -Wextra -Werror -O2 -g \
        -fsanitize=address,undefined \
        -o "$BUILD/uji_dsp" dsp.c gema.c uji_dsp.c -lm
    "$BUILD/uji_dsp"
    echo "== uji parameter Seketika (berkas sendiri) =="
    gcc -std=c99 -Wall -Wextra -Werror -O2 -g \
        -fsanitize=address,undefined \
        -o "$BUILD/uji_parameter" uji_parameter.c -lm
    "$BUILD/uji_parameter"
    echo "== uji jalur mulai host (JNIEnv tiruan, ASAN/UBSAN) =="
    gcc -std=c99 -Wall -Wextra -g \
        -fsanitize=address,undefined \
        -ffunction-sections -fdata-sections \
        -o "$BUILD/uji_mulai" vm.c android_main.c uji_mulai.c \
        -Wl,--gc-sections \
        -lm -lpthread
    ASAN_OPTIONS=detect_leaks=0 "$BUILD/uji_mulai" ../dist/equalizer.nbc
    echo "== uji indeks JNI terhadap jni.h resmi =="
    JNI_H=""
    for calon in "${JAVA_HOME:-}/include" \
        "$HOME/workspace/server-hp-apk/.tools/jdk/include" \
        "$HOME"/tools/jdk-*/include /usr/lib/jvm/*/include; do
        if [ -f "$calon/jni.h" ]; then JNI_H="$calon"; break; fi
    done
    if [ -n "$JNI_H" ]; then
        gcc -std=c99 -Wall -Wextra -Werror -I"$JNI_H" \
            -I"$JNI_H/linux" -I"$JNI_H/darwin" \
            -o "$BUILD/uji_indeks_jni" uji_indeks_jni.c
        "$BUILD/uji_indeks_jni"
    else
        echo "jni.h tidak ditemukan, uji indeks JNI dilewati"
    fi
    python3 ../uji/buat_nbc_uji.py /tmp/nusantara-uji.nbc
    "$BUILD/uji_host" /tmp/nusantara-uji.nbc
    echo "== uji contoh bahasa v2/v3 di VM C =="
    for contoh in ../contoh/kelas.nus ../contoh/closure.nus ../contoh/kamus.nus ../contoh/kesalahan.nus ../contoh/pustaka.nus ../contoh/keamanan-json.nus; do
        python3 ../kompiler/nusantara.py compile "$contoh" /tmp/nusantara-contoh.nbc
        "$BUILD/uji_host" /tmp/nusantara-contoh.nbc
    done
    if [ -f ../kompiler/nusantara.py ]; then
        python3 ../kompiler/nusantara.py compile \
            ../aplikasi/equalizer.nus /tmp/nusantara-equalizer.nbc
        "$BUILD/uji_host" /tmp/nusantara-equalizer.nbc gambar \
            sentuh 150 250 0 sentuh 70 700 1 sentuh 660 250 0 \
            | grep -E "ATUR_EQ|EQ_GLOBAL|Global|RINGKASAN"
    fi
fi
echo "Selesai."
