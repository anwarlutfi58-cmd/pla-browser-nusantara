/* Uji indeks tabel JNI terhadap jni.h resmi (JDK/NDK).
 *
 * Runtime kita tidak memakai header NDK: semua panggilan JNI
 * dilakukan lewat indeks tabel JNINativeInterface yang ditulis
 * tangan di android_main.c. Satu indeks meleset = crash di HP
 * fisik yang tidak terlihat di host (harness tiruan memakai
 * indeks yang sama). Uji ini membandingkan setiap indeks yang
 * dipakai dengan offsetof() struktur resmi dari jni.h, jadi
 * kesalahan indeks tertangkap di sini, bukan di HP pengguna.
 *
 * Dibangun bangun.sh uji bila jni.h ditemukan (JAVA_HOME atau
 * JDK setempat); bila tidak ada, dilewati dengan pesan jelas.
 * Daftar di bawah harus sama dengan indeks yang benar-benar
 * dipakai android_main.c — dijaga uji/test_jni.py. */
#include <stddef.h>
#include <stdio.h>
#include <jni.h>

#define INDEKS(anggota) \
    ((int)(offsetof(struct JNINativeInterface_, anggota) / \
           sizeof(void *)))
#define INDEKS_VM(anggota) \
    ((int)(offsetof(struct JNIInvokeInterface_, anggota) / \
           sizeof(void *)))

static int gagal;

static void cek(const char *nama, int resmi, int kita) {
    if (resmi != kita) {
        printf("GAGAL indeks JNI %s: resmi %d, kita %d\n",
               nama, resmi, kita);
        gagal++;
    } else {
        printf("indeks JNI %-24s = %d benar\n", nama, kita);
    }
}

int main(void) {
    cek("FindClass", INDEKS(FindClass), 6);
    cek("ExceptionOccurred", INDEKS(ExceptionOccurred), 15);
    cek("ExceptionClear", INDEKS(ExceptionClear), 17);
    cek("NewGlobalRef", INDEKS(NewGlobalRef), 21);
    cek("DeleteGlobalRef", INDEKS(DeleteGlobalRef), 22);
    cek("DeleteLocalRef", INDEKS(DeleteLocalRef), 23);
    cek("NewObject", INDEKS(NewObject), 28);
    cek("GetObjectClass", INDEKS(GetObjectClass), 31);
    cek("GetMethodID", INDEKS(GetMethodID), 33);
    cek("CallObjectMethod", INDEKS(CallObjectMethod), 34);
    cek("CallBooleanMethod", INDEKS(CallBooleanMethod), 37);
    cek("CallShortMethod", INDEKS(CallShortMethod), 46);
    cek("CallIntMethod", INDEKS(CallIntMethod), 49);
    cek("CallFloatMethod", INDEKS(CallFloatMethod), 55);
    cek("CallVoidMethod", INDEKS(CallVoidMethod), 61);
    cek("GetStaticMethodID", INDEKS(GetStaticMethodID), 113);
    cek("CallStaticObjectMethod",
        INDEKS(CallStaticObjectMethod), 114);
    cek("CallStaticIntMethod", INDEKS(CallStaticIntMethod), 129);
    cek("GetStaticFieldID", INDEKS(GetStaticFieldID), 144);
    cek("GetStaticIntField", INDEKS(GetStaticIntField), 150);
    cek("NewStringUTF", INDEKS(NewStringUTF), 167);
    cek("GetStringUTFChars", INDEKS(GetStringUTFChars), 169);
    cek("ReleaseStringUTFChars",
        INDEKS(ReleaseStringUTFChars), 170);
    cek("GetArrayLength", INDEKS(GetArrayLength), 171);
    cek("NewObjectArray", INDEKS(NewObjectArray), 172);
    cek("GetObjectArrayElement",
        INDEKS(GetObjectArrayElement), 173);
    cek("SetObjectArrayElement",
        INDEKS(SetObjectArrayElement), 174);
    cek("NewByteArray", INDEKS(NewByteArray), 176);
    cek("GetByteArrayElements", INDEKS(GetByteArrayElements), 184);
    cek("ReleaseByteArrayElements",
        INDEKS(ReleaseByteArrayElements), 192);
    cek("RegisterNatives", INDEKS(RegisterNatives), 215);
    cek("GetJavaVM", INDEKS(GetJavaVM), 219);
    cek("GetDirectBufferAddress",
        INDEKS(GetDirectBufferAddress), 230);
    cek("VM AttachCurrentThread",
        INDEKS_VM(AttachCurrentThread), 4);
    cek("VM DetachCurrentThread",
        INDEKS_VM(DetachCurrentThread), 5);
    cek("VM GetEnv", INDEKS_VM(GetEnv), 6);
    if (gagal) {
        printf("UJI INDEKS JNI GAGAL: %d indeks salah\n", gagal);
        return 1;
    }
    printf("UJI INDEKS JNI LULUS\n");
    return 0;
}
