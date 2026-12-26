/* deadlock.c - Bekleme grafigi (wait-for graph) tabanli kilitlenme dedektoru.
 *
 * Indirgeme: calisan her is parcacigi "canli"dir. Bekleyen bir is parcacigi,
 * kendisini uyandirabilecek canli biri varsa canli sayilir:
 *   kilit bekleyen -> kilidin sahibi
 *   yer bekleyen   -> o tamponu tuketenlerden herhangi biri
 *   veri bekleyen  -> o tampona uretenlerden herhangi biri
 * Isaretleme bitince canli olmayanlar kilitlenmistir. */
#include "system.h"
#include "common/utils.h"
#include <stdio.h>
#include <string.h>

#define TARAMA_MS 50
#define UZUN_MS   1000

/* t'yi j uyandirabilir mi? (bekleme grafiginde t -> j kenari) */
static int kenar(const IsParcacigi *t, const IsParcacigi *j)
{
    const Tampon *b = &S.tampon[t->beklenen];
    if (t == j) return 0;
    if (t->bekleme == KILIT_BEKLIYOR) return b->sahip == j->no;
    if (t->bekleme == YER_BEKLIYOR)   return j->girdi == t->beklenen;
    return j->cikti == t->beklenen;
}

/* Beklemesi kendiliginden bitmek uzere olanlar da canlidir */
static int kendinden_canli(const IsParcacigi *t)
{
    Tampon *b = &S.tampon[t->beklenen];
    int adet = atomic_load(&b->adet);
    switch (t->bekleme) {
    case KILIT_BEKLIYOR: return b->sahip < 0;
    case YER_BEKLIYOR:   return adet < b->kapasite;
    case VERI_BEKLIYOR:  return adet > 0;
    default:             return 1;
    }
}

/* olu[] dizisini doldurur, kilitlenmis is parcacigi sayisini dondurur */
static int indirge(int olu[])
{
    int kalan = 0, degisti = 1;
    for (int i = 0; i < S.ip_say; i++) kalan += olu[i] = !kendinden_canli(&S.ip[i]);
    while (degisti) {
        degisti = 0;
        for (int i = 0; i < S.ip_say; i++)
            for (int j = 0; olu[i] && j < S.ip_say; j++)
                if (!olu[j] && kenar(&S.ip[i], &S.ip[j])) { olu[i] = 0; kalan--; degisti = 1; }
    }
    return kalan;
}

/* Kilitli kumede kenarlari izleyerek donguyu bulur; uzunlugunu dondurur */
static int dongu_bul(const int olu[], int bas, int yol[])
{
    int sira[MAKS_IP], n = 0, i = bas;
    memset(sira, -1, sizeof sira);
    while (i >= 0 && sira[i] < 0) {
        int sonraki = -1;
        sira[i] = n; yol[n++] = i;
        for (int j = 0; j < S.ip_say && sonraki < 0; j++)
            if (olu[j] && kenar(&S.ip[i], &S.ip[j])) sonraki = j;
        i = sonraki;
    }
    if (i < 0) return 0;
    memmove(yol, yol + sira[i], (size_t)(n - sira[i]) * sizeof *yol);
    return n - sira[i];
}

/* Kilitlenmeyi raporlar ve donguden bir kurban secer */
static void raporla(const int olu[], int adet)
{
    static const char *neden[] = { "", "kilidini", "tamponunda yer", "tamponunda veri" };
    int yol[MAKS_IP], n = 0, kurban = -1;
    char s[900] = ""; size_t u = 0;
    S.kilitlenme++;
    log_duyur("*** KILITLENME #%ld: %d is parcacigi bloke ***", S.kilitlenme, adet);
    for (int i = 0; i < S.ip_say; i++) {
        if (!olu[i]) continue;
        const IsParcacigi *t = &S.ip[i];
        const Tampon *b = &S.tampon[t->beklenen];
        log_yaz("       %s, %s %s bekliyor (sahibi: %s)", t->ad, b->ad, neden[t->bekleme],
                b->sahip >= 0 ? S.ip[b->sahip].ad : "yok");
        if (!n) n = dongu_bul(olu, i, yol);
    }
    for (int i = 0; i < n; i++) {
        const IsParcacigi *t = &S.ip[yol[i]];
        if (u < sizeof s - 64)
            u += (size_t)snprintf(s + u, sizeof s - u, "%s -[%s]-> ", t->ad, S.tampon[t->beklenen].ad);
        if (kurban < 0 && t->bekleme != VERI_BEKLIYOR) kurban = yol[i];
    }
    if (n) log_duyur("    Dongusel bekleme: %s%s", s, S.ip[yol[0]].ad);
    if (kurban >= 0) {
        log_duyur("    Kurtarma: %s kurban secildi, beklemesi iptal ediliyor", S.ip[kurban].ad);
        atomic_store(&S.ip[kurban].kurban, 1);
    }
}

void *dedektor_calis(void *arg)
{
    long onceki[MAKS_IP];            /* onceki taramada kilitli gorunenlerin bekleme no'su */
    (void)arg;
    memset(onceki, -1, sizeof onceki);
    while (!atomic_load(&S.dur)) {
        int olu[MAKS_IP];
        uyku_ms(TARAMA_MS);
        pthread_mutex_lock(&durum_kilidi);
        int adet = indirge(olu), kesin = adet > 0;
        /* Yanlis alarm onlemi: ayni beklemeler art arda iki taramada gorulmeli */
        for (int i = 0; i < S.ip_say; i++) {
            if (olu[i] && onceki[i] != S.ip[i].bekleme_no) kesin = 0;
            onceki[i] = olu[i] ? S.ip[i].bekleme_no : -1;
        }
        if (kesin) { raporla(olu, adet); memset(onceki, -1, sizeof onceki); }
        /* Kilitlenme olmasa da uzun suredir bloke olanlari bildir */
        for (int i = 0; i < S.ip_say; i++) {
            IsParcacigi *t = &S.ip[i];
            if (t->bekleme != BEKLEME_YOK && !t->uyarildi && simdi_ms() - t->bekleme_bas > UZUN_MS) {
                t->uyarildi = 1;
                log_yaz("BLOKE  %s, %s icin 1 sn'den uzun suredir bekliyor", t->ad, S.tampon[t->beklenen].ad);
            }
        }
        pthread_mutex_unlock(&durum_kilidi);
    }
    return NULL;
}
