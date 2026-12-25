/* Uji host mesin browser Nusantara (ASAN/UBSAN). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef size_t nus_size_t;
#include "vm.h"
#include "jalur_browser.h"

static int gagal = 0;
static void periksa(const char *nama, int syarat) {
    printf("%s: %s\n", syarat ? "LULUS" : "GAGAL", nama);
    if (!syarat) gagal++;
}
int main(void) {
    const char *html =
        "<html><head><title>Contoh &amp; Uji</title>"
        "<style>.x{color:red}</style></head><body>"
        "<h1>Judul Utama</h1>"
        "<p>Halo <b>dunia</b>, ini paragraf pertama.</p>"
        "<p><a href=\"/halaman-dua\">Buka halaman dua</a> "
        "dan <a href=\"https://contoh.id/a?x=1&amp;y=2\">"
        "tautan luar</a></p>"
        "<ul><li>Butir satu</li><li>Butir dua</li></ul>"
        "<div class=\"adsbygoogle\">IKLAN HARUS HILANG</div>"
        "<script src=\"https://www.google-analytics.com/"
        "analytics.js\"></script>"
        "<form action=\"/cari\"><input name=\"q\" "
        "placeholder=\"Kata pencarian\">"
        "<input type=\"submit\" value=\"Cari\"></form>"
        "<button aria-label=\"Tombol khusus\">Tekan</button>"
        "<img src=\"gambar.png\" alt=\"Foto contoh\">"
        "<script>var nama='Bos'; var n=2+3*4;"
        "document.write('Halo '+nama+', hasil '+n);"
        "if(n>10){document.write('lebih dari sepuluh');}"
        "else{document.write('kecil');}</script>"
        "</body></html>";
    int diblokir = 0;
    char *hasil = br_urai_html(html, "https://contoh.id/awal/",
                               &diblokir);
    char url[2048];
    printf("--- hasil urai ---\n%s-------------------\n", hasil);
    periksa("judul halaman", !!strstr(hasil, "judul\tContoh & Uji"));
    periksa("judul1", !!strstr(hasil, "judul1\tJudul Utama"));
    periksa("paragraf", !!strstr(hasil,
            "paragraf\tHalo dunia, ini paragraf pertama."));
    periksa("tautan relatif jadi mutlak", !!strstr(hasil,
            "tautan\tBuka halaman dua\thttps://contoh.id/halaman-dua"));
    periksa("tautan entitas", !!strstr(hasil,
            "https://contoh.id/a?x=1&y=2"));
    periksa("butir", !!strstr(hasil, "butir\tButir satu"));
    periksa("iklan kelas diblokir",
            !strstr(hasil, "IKLAN HARUS HILANG") && diblokir >= 1);
    periksa("kolom pencarian", !!strstr(hasil,
            "kolom\tKata pencarian\thttps://contoh.id/cari|q|text"));
    periksa("tombol", !!strstr(hasil, "tombol\tTekan"));
    periksa("gambar alt", !!strstr(hasil, "gambar\tFoto contoh"));
    periksa("js document.write hitung", !!strstr(hasil,
            "js\tHalo Bos, hasil 14"));
    periksa("js if", !!strstr(hasil, "js\tlebih dari sepuluh"));
    periksa("style tidak bocor", !strstr(hasil, "color:red"));
    free(hasil);
    br_url_selesaikan("https://a.id/x/y/z.html", "../w.html",
                      url, sizeof(url));
    periksa("url ../", strcmp(url, "https://a.id/x/w.html") == 0);
    br_url_selesaikan("https://a.id/x/", "//b.id/p", url,
                      sizeof(url));
    periksa("url //", strcmp(url, "https://b.id/p") == 0);
    periksa("domain iklan", br_domain_iklan(
            "https://pagead2.googlesyndication.com/x"));
    printf(gagal ? "ADA GAGAL: %d\n" : "SEMUA LULUS\n", gagal);
    return gagal ? 1 : 0;
}
