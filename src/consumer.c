/* consumer.c - Tuketici is parcacigi; ciktisi varsa boru hatti gibi uretir */
#include "buffer.h"
#include "common/utils.h"

/* Guvenli aktarim: ayni anda yalnizca BIR kilit tutulur (tut-ve-bekle yoktur) */
static void guvenli_adim(IsParcacigi *t, Tampon *g, Tampon *c)
{
    int deger;
    if (tampon_cikar(t, g, &deger)) return;
    t->tuketilen++; t->islem++;
    uyku_ms(t->sure_ms);                               /* hesaplama benzetimi */
    if (!c) return;
    if (tampon_ekle(t, c, deger) == 0) { t->uretilen++; t->islem++; }
    else if (!atomic_load(&S.dur)) t->dusen++;
}

/* Bilerek hatali aktarim (deadlock:1): girdi kilidi birakilmadan cikti kilidi
 * istenir. A>C>B ile B>C>A birlikte calisinca kilitler zit sirada alinir. */
static void ic_ice_adim(IsParcacigi *t, Tampon *g, Tampon *c)
{
    if (kilit_al(t, g)) return;
    if (kosul_bekle(t, g, VERI_BEKLIYOR)) { kilit_birak(t, g); return; }
    uyku_ms(t->sure_ms);                               /* kilit tutularak isleme */
    if (kilit_al(t, c)) {                              /* kurban ya da durdurma  */
        if (!atomic_load(&S.dur)) {
            t->geri_alma++;                            /* oge hala girdide, kayip yok */
            log_yaz("KURTAR %s geri cekildi, %s kilidini birakiyor", t->ad, g->ad);
        }
        kilit_birak(t, g);
        uyku_ms(t->sure_ms);
        return;
    }
    if (!tampon_dolu(c)) {
        int deger = ham_cikar(g);
        ham_ekle(c, deger);
        t->tuketilen++; t->uretilen++; t->islem += 2;
        log_yaz("TUKET  %s, %s tamponundan %d aldi", t->ad, g->ad, deger);
        log_yaz("URET   %s, %s tamponuna %d ekledi", t->ad, c->ad, deger);
        kilit_birak(t, c);
        kilit_birak(t, g);
    } else {                                           /* yer yok: girdiyi birakip bekle */
        kilit_birak(t, g);
        kosul_bekle(t, c, YER_BEKLIYOR);
        kilit_birak(t, c);
    }
}

void *tuketici_calis(void *arg)
{
    IsParcacigi *t = arg;
    Tampon *g = &S.tampon[t->girdi];
    Tampon *c = t->cikti >= 0 ? &S.tampon[t->cikti] : NULL;
    while (!atomic_load(&S.dur)) {
        if (S.ic_ice && c) ic_ice_adim(t, g, c);
        else guvenli_adim(t, g, c);
    }
    return NULL;
}
