/* main.c - Sistemi kurar, is parcaciklarini baslatir, sureyi bekler, raporlar.
 * Kullanim: ./prodcons <config> [log dosyasi] [-v] */
#include "buffer.h"
#include "common/utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>            /* Windows'ta 1 ms zamanlayici cozunurlugu icin */
#endif

Sistem S;
pthread_mutex_t durum_kilidi = PTHREAD_MUTEX_INITIALIZER;

/* Olcumleri yazar; ogelerin korunumu bozuksa 0 dondurur */
static int ozet(double ms, double cpu)
{
    long cikan = 0, islem = 0, dusen = 0, geri = 0;
    double kilit = 0, tampon = 0, kalis = 0, sn = ms / 1000;
    long tum_cikan = 0; int dogru = 1;
    printf("\n%-6s %9s %9s %12s %13s\n", "IP", "uretilen", "tuketilen", "kilit(ms)", "tampon(ms)");
    for (int i = 0; i < S.ip_say; i++) {
        IsParcacigi *t = &S.ip[i];
        printf("%-6s %9ld %9ld %12.1f %13.1f\n", t->ad, t->uretilen, t->tuketilen, t->kilit_ms, t->tampon_ms);
        if (t->cikti < 0) cikan += t->tuketilen;       /* sistemden cikan ogeler */
        islem += t->islem; dusen += t->dusen; geri += t->geri_alma;
        kilit += t->kilit_ms; tampon += t->tampon_ms;
    }
    for (int i = 0; i < S.tampon_say; i++) {
        Tampon *b = &S.tampon[i];
        long long kalan = 0;
        int adet = atomic_load(&b->adet);
        for (int k = 0; k < adet; k++) kalan += b->dizi[(b->bas + k) % b->kapasite].deger;
        /* Yaris durumu olsaydi adetler ya da deger toplamlari tutmazdi */
        int ok = b->eklenen == b->cikan + adet && b->eklenen_toplam == b->cikan_toplam + kalan;
        dogru &= ok;
        kalis += b->kalis_ms; tum_cikan += b->cikan;
        printf("Tampon %s[%d]: eklenen=%ld cikan=%ld kalan=%d cekisme=%ld -> %s\n", b->ad, b->kapasite,
               b->eklenen, b->cikan, adet, b->cekisme, ok ? "TUTARLI" : "TUTARSIZ!");
    }
    printf("\nsure_sn=%.2f\nverim_oge_sn=%.2f\nislem_sn=%.2f\n", sn, cikan / sn, islem / sn);
    printf("ort_bekleme_ms=%.3f\nort_tamponda_kalis_ms=%.3f\n", islem ? (kilit + tampon) / islem : 0,
           tum_cikan ? kalis / tum_cikan : 0);
    printf("kilit_bloke_ms=%.1f\ntampon_bloke_ms=%.1f\n", kilit, tampon);
    printf("bloke_orani_yuzde=%.2f\ncpu_yuzde=%.2f\n", 100 * (kilit + tampon) / (ms * S.ip_say), 100 * cpu / ms);
    printf("kilitlenme=%ld\nkilitlenme_dk=%.2f\ngeri_alma=%ld\ndusen=%ld\ndogruluk=%s\n",
           S.kilitlenme, S.kilitlenme / (sn / 60), geri, dusen, dogru ? "BASARILI" : "HATALI");
    return dogru;
}

int main(int argc, char **argv)
{
    const char *log = "prodcons.log"; int ayrinti = 0;
    pthread_t dedektor;
    if (argc < 2) { fprintf(stderr, "Kullanim: %s <config> [log] [-v]\n", argv[0]); return 1; }
    for (int i = 2; i < argc; i++)
        if (!strcmp(argv[i], "-v")) ayrinti = 1; else log = argv[i];
    if (config_oku(argv[1])) return 1;
    if (log_ac(log, ayrinti)) { perror(log); return 1; }
    for (int i = 0; i < S.tampon_say; i++)
        if (tampon_kur(&S.tampon[i])) { fprintf(stderr, "Tampon kurulamadi\n"); return 1; }
#ifdef _WIN32
    timeBeginPeriod(1);
#endif
    log_duyur("Basladi: %d is parcacigi, %d tampon, %d sn%s", S.ip_say, S.tampon_say, S.sure_sn,
              S.ic_ice ? " (yapay kilitlenme modu)" : "");
    double bas = simdi_ms(), cpu = cpu_ms();
    for (int i = 0; i < S.ip_say; i++)
        if (pthread_create(&S.ip[i].kimlik, NULL, S.ip[i].girdi < 0 ? uretici_calis : tuketici_calis, &S.ip[i])) {
            fprintf(stderr, "Is parcacigi olusturulamadi\n"); return 1;
        }
    if (pthread_create(&dedektor, NULL, dedektor_calis, NULL)) { fprintf(stderr, "Dedektor baslamadi\n"); return 1; }
    uyku_ms(S.sure_sn * 1000);
    atomic_store(&S.dur, 1);          /* bekleyenler en gec bir dilim sonra uyanir */
    double ms = simdi_ms() - bas; cpu = cpu_ms() - cpu;
    for (int i = 0; i < S.ip_say; i++) pthread_join(S.ip[i].kimlik, NULL);
    pthread_join(dedektor, NULL);
    log_duyur("Tum is parcaciklari sonlandi");
    int dogru = ozet(ms, cpu);
    for (int i = 0; i < S.tampon_say; i++) tampon_yik(&S.tampon[i]);
    log_kapat();
    return dogru ? 0 : 2;
}
