/* Program uji VM Nusantara di Linux biasa.
 * Pakai: uji_host berkas.nbc [gambar] [sentuh x y jenis]
 * Fungsi host Android ditiru dan dicatat ringkasannya.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vm.h"

static int hitung_latar, hitung_kotak, hitung_teks, hitung_eq;
static int eq_menyala;
static int dsp_menyala;

static void cetak_stdout(void *userdata, const char *teks) {
    (void)userdata;
    fputs(teks, stdout);
}

static NusValue host_tiruan(NusVM *vm, void *userdata, const char *nama,
                            NusValue *args, int argc) {
    int i;
    (void)vm; (void)userdata;
    if (strcmp(nama, "layar_lebar") == 0) return nus_angka(1080);
    if (strcmp(nama, "layar_tinggi") == 0) return nus_angka(2400);
    if (strcmp(nama, "gambar_latar") == 0) { hitung_latar++; return nus_kosong(); }
    if (strcmp(nama, "gambar_kotak") == 0) { hitung_kotak++; return nus_kosong(); }
    if (strcmp(nama, "gambar_teks") == 0) {
        hitung_teks++;
        if (argc >= 4 && nus_ke_teks(args[3]))
            printf("TEKS: %s\n", nus_ke_teks(args[3]));
        return nus_kosong();
    }
    if (strcmp(nama, "atur_eq") == 0) {
        hitung_eq++;
        printf("ATUR_EQ jumlah=%d nilai=[", argc >= 1 ? (int)nus_ke_angka(args[0]) : 0);
        if (argc >= 3) {
            int n = nus_daftar_panjang(args[2]);
            for (i = 0; i < n; i++)
                printf("%s%d", i ? "," : "",
                       (int)nus_ke_angka(nus_daftar_ambil(args[2], i)));
        }
        printf("] frekuensi=[");
        if (argc >= 2) {
            int n = nus_daftar_panjang(args[1]);
            for (i = 0; i < n; i++)
                printf("%s%.0f", i ? "," : "",
                       nus_ke_angka(nus_daftar_ambil(args[1], i)));
        }
        printf("]\n");
        return nus_kosong();
    }
    if (strcmp(nama, "eq_global_nyalakan") == 0) {
        eq_menyala = 1;
        printf("EQ_GLOBAL dinyalakan (tiruan)\n");
        return nus_angka(1);
    }
    if (strcmp(nama, "eq_global_matikan") == 0) {
        eq_menyala = 0;
        printf("EQ_GLOBAL dimatikan (tiruan)\n");
        return nus_kosong();
    }
    if (strcmp(nama, "eq_global_status") == 0) return nus_angka(eq_menyala);
    if (strcmp(nama, "dsp_murni_nyalakan") == 0) {
        dsp_menyala = 1;
        printf("DSP_MURNI dinyalakan (tiruan)\n");
        return nus_angka(1);
    }
    if (strcmp(nama, "dsp_murni_matikan") == 0) {
        dsp_menyala = 0;
        printf("DSP_MURNI dimatikan (tiruan)\n");
        return nus_kosong();
    }
    if (strcmp(nama, "dsp_murni_status") == 0) return nus_angka(dsp_menyala);
    if (strcmp(nama, "waktu_ms") == 0) return nus_angka(0);
    return nus_angka(0); /* host tak terdaftar -> 0.0 */
}

int main(int argc, char **argv) {
    FILE *f;
    long ukuran;
    unsigned char *data;
    NusVM *vm;
    char errbuf[200];
    int i, ok = 1;

    if (argc < 2) {
        fprintf(stderr, "pakai: %s berkas.nbc [gambar] [sentuh x y jenis]\n",
                argv[0]);
        return 2;
    }
    f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    fseek(f, 0, SEEK_END);
    ukuran = ftell(f);
    fseek(f, 0, SEEK_SET);
    data = (unsigned char *)malloc(ukuran > 0 ? (size_t)ukuran : 1);
    if (fread(data, 1, (size_t)ukuran, f) != (size_t)ukuran) {
        fprintf(stderr, "gagal membaca %s\n", argv[1]);
        fclose(f); free(data);
        return 2;
    }
    fclose(f);

    vm = nus_vm_buat();
    nus_vm_host(vm, host_tiruan, NULL);
    nus_vm_cetak_callback(vm, cetak_stdout, NULL);
    if (!nus_vm_muat(vm, data, (unsigned int)ukuran, errbuf, sizeof(errbuf))) {
        fprintf(stderr, "muat gagal: %s\n", errbuf);
        free(data);
        nus_vm_hancurkan(vm);
        return 1;
    }
    free(data);

    if (nus_vm_ada_fungsi(vm, "utama"))
        ok = nus_vm_panggil(vm, "utama", NULL, 0, NULL) && ok;

    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "gambar") == 0) {
            ok = nus_vm_panggil(vm, "gambar", NULL, 0, NULL) && ok;
        } else if (strcmp(argv[i], "sentuh") == 0 && i + 3 < argc) {
            NusValue args[3];
            args[0] = nus_angka(atof(argv[i + 1]));
            args[1] = nus_angka(atof(argv[i + 2]));
            args[2] = nus_angka(atof(argv[i + 3]));
            ok = nus_vm_panggil(vm, "sentuh", args, 3, NULL) && ok;
            ok = nus_vm_panggil(vm, "gambar", NULL, 0, NULL) && ok;
            i += 3;
        }
    }
    if (!ok) fprintf(stderr, "galat VM: %s\n", nus_vm_galat(vm));
    printf("RINGKASAN latar=%d kotak=%d teks=%d atur_eq=%d\n",
           hitung_latar, hitung_kotak, hitung_teks, hitung_eq);
    nus_vm_hancurkan(vm);
    return ok ? 0 : 1;
}
