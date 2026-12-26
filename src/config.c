/* config.c - Yapilandirma dosyasi ayristiricisi
 * Desteklenen satirlar: A[22]  t:20  P1>A  A>C1  B>C3>A  P1:2  deadlock:1
 * Uc gecis yapilir (tampon, is parcacigi, sure); boylece satirlarin dosyadaki sirasi onemli olmaz. */
#include "system.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int tampon_bul(const char *ad)
{
    for (int i = 0; i < S.tampon_say; i++)
        if (!strcmp(S.tampon[i].ad, ad)) return i;
    return -1;
}

static IsParcacigi *ip_bul(const char *ad)
{
    for (int i = 0; i < S.ip_say; i++)
        if (!strcmp(S.ip[i].ad, ad)) return &S.ip[i];
    return NULL;
}

/* Yorumu ve tum bosluklari satirdan siler */
static void temizle(char *s)
{
    char *y = strstr(s, "//"), *h = s;
    if (y) *y = 0;
    for (; *s; s++) if (!isspace((unsigned char)*s)) *h++ = *s;
    *h = 0;
}

static int ip_ekle(const char *ad, int girdi, int cikti)
{
    if (S.ip_say == MAKS_IP || ip_bul(ad)) return -1;
    IsParcacigi *t = &S.ip[S.ip_say];
    strcpy(t->ad, ad);
    t->no = S.ip_say++;
    t->girdi = girdi; t->cikti = cikti; t->sure_ms = -1;
    return 0;
}

/* Tek satiri isler; hata varsa -1 */
static int satir_isle(const char *s, int gecis)
{
    char a[AD_UZ], b[AD_UZ], c[AD_UZ];
    int n, uz = 0;
    if (sscanf(s, "%15[A-Za-z0-9_][%d]%n", a, &n, &uz) == 2 && uz && !s[uz]) {
        if (gecis != 1) return 0;
        if (n <= 0 || n > 1000000 || S.tampon_say == MAKS_TAMPON || tampon_bul(a) >= 0) return -1;
        Tampon *t = &S.tampon[S.tampon_say++];
        strcpy(t->ad, a);
        t->kapasite = n;
        return 0;
    }
    if (gecis == 1) return 0;                /* diger satirlar sonraki gecislerde */
    uz = 0;
    if (sscanf(s, "%15[A-Za-z0-9_]:%d%n", a, &n, &uz) == 2 && uz && !s[uz]) {
        if (gecis != 3) return 0;
        if (n < 0) return -1;
        if (!strcmp(a, "t")) { S.sure_sn = n; return n > 0 ? 0 : -1; }
        if (!strcmp(a, "deadlock")) { S.ic_ice = n != 0; return 0; }
        IsParcacigi *t = ip_bul(a);
        if (!t) return -1;
        t->sure_ms = n;
        return 0;
    }
    uz = 0;
    if (sscanf(s, "%15[A-Za-z0-9_]>%15[A-Za-z0-9_]>%15[A-Za-z0-9_]%n", a, b, c, &uz) == 3 && !s[uz]) {
        int g = tampon_bul(a), k = tampon_bul(c);
        if (g < 0 || k < 0 || g == k || tampon_bul(b) >= 0) return -1;
        return gecis == 2 ? ip_ekle(b, g, k) : 0;
    }
    uz = 0;
    if (sscanf(s, "%15[A-Za-z0-9_]>%15[A-Za-z0-9_]%n", a, b, &uz) == 2 && uz && !s[uz]) {
        int g = tampon_bul(a), k = tampon_bul(b);
        if ((g < 0) == (k < 0)) return -1;   /* biri tampon, digeri is parcacigi olmali */
        if (gecis != 2) return 0;
        return g >= 0 ? ip_ekle(b, g, -1) : ip_ekle(a, -1, k);
    }
    return -1;
}

int config_oku(const char *yol)
{
    FILE *f = fopen(yol, "r");
    if (!f) { perror(yol); return -1; }
    /* 1: tamponlar, 2: is parcaciklari, 3: sureler */
    for (int gecis = 1; gecis <= 3; gecis++) {
        char s[256];
        rewind(f);
        for (int no = 1; fgets(s, sizeof s, f); no++) {
            temizle(s);
            if (*s && satir_isle(s, gecis)) {
                fprintf(stderr, "%s:%d: gecersiz satir: %s\n", yol, no, s);
                fclose(f);
                return -1;
            }
        }
    }
    fclose(f);
    if (!S.sure_sn || !S.tampon_say || S.ip_say < 3) {
        fprintf(stderr, "Hata: t, en az 1 tampon ve en az 3 is parcacigi gerekli\n");
        return -1;
    }
    for (int i = 0; i < S.ip_say; i++)
        if (S.ip[i].sure_ms < 0) {
            fprintf(stderr, "Hata: %s icin sure verilmemis\n", S.ip[i].ad);
            return -1;
        }
    return 0;
}
