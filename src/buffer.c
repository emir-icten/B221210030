/* buffer.c - Sinirli tampon ve dedektorun izleyebildigi kilit islemleri.
 * Her tamponu bir mutex ve iki kosul degiskeni korur (monitor yaklasimi). */
#include "buffer.h"
#include "common/utils.h"
#include <stdlib.h>

#define DILIM_MS 20      /* bekleyenlerin iptal bayragina bakma araligi */

int tampon_kur(Tampon *b)
{
    b->dizi = calloc((size_t)b->kapasite, sizeof *b->dizi);
    b->sahip = -1;
    if (!b->dizi) return -1;
    return pthread_mutex_init(&b->kilit, NULL) || pthread_cond_init(&b->dolu_degil, NULL)
        || pthread_cond_init(&b->bos_degil, NULL) ? -1 : 0;
}

void tampon_yik(Tampon *b)
{
    pthread_cond_destroy(&b->dolu_degil);
    pthread_cond_destroy(&b->bos_degil);
    pthread_mutex_destroy(&b->kilit);
    free(b->dizi);
}

int tampon_dolu(Tampon *b) { return atomic_load(&b->adet) == b->kapasite; }
int tampon_bos(Tampon *b)  { return atomic_load(&b->adet) == 0; }

static void sahip_yaz(Tampon *b, int no)
{
    pthread_mutex_lock(&durum_kilidi);
    b->sahip = no;
    pthread_mutex_unlock(&durum_kilidi);
}

/* Dedektore "su tamponu, su sebeple bekliyorum" bilgisini verir */
static double bekleme_basla(IsParcacigi *t, Tampon *b, Bekleme tur)
{
    double z = simdi_ms();
    pthread_mutex_lock(&durum_kilidi);
    atomic_store(&t->kurban, 0);
    t->beklenen = (int)(b - S.tampon);
    t->bekleme = tur;
    t->bekleme_no++;
    t->bekleme_bas = z;
    t->uyarildi = 0;
    if (tur != KILIT_BEKLIYOR) b->sahip = -1;   /* kosul beklemesi kilidi birakir */
    pthread_mutex_unlock(&durum_kilidi);
    return z;
}

static void bekleme_bitir(IsParcacigi *t, Tampon *b, int sahiplendi)
{
    pthread_mutex_lock(&durum_kilidi);
    t->bekleme = BEKLEME_YOK;
    if (sahiplendi) b->sahip = t->no;
    pthread_mutex_unlock(&durum_kilidi);
}

int kilit_al(IsParcacigi *t, Tampon *b)
{
    if (pthread_mutex_trylock(&b->kilit) != 0) {        /* cekisme var */
        double z = bekleme_basla(t, b, KILIT_BEKLIYOR);
        int alindi = 0;
        log_yaz("KILIT  %s, %s kilidini bekliyor", t->ad, b->ad);
        while (!alindi && !atomic_load(&S.dur) && !atomic_load(&t->kurban)) {
            struct timespec son = mutlak_zaman(DILIM_MS);
            alindi = pthread_mutex_timedlock(&b->kilit, &son) == 0;
        }
        bekleme_bitir(t, b, alindi);
        t->kilit_ms += simdi_ms() - z;
        if (!alindi) return -1;
        b->cekisme++;
    } else {
        sahip_yaz(b, t->no);
    }
    log_yaz("KILIT  %s, %s kilidini aldi", t->ad, b->ad);
    return 0;
}

void kilit_birak(IsParcacigi *t, Tampon *b)
{
    log_yaz("KILIT  %s, %s kilidini birakti", t->ad, b->ad);
    sahip_yaz(b, -1);
    pthread_mutex_unlock(&b->kilit);
}

int kosul_bekle(IsParcacigi *t, Tampon *b, Bekleme tur)
{
    int (*engel)(Tampon *) = tur == YER_BEKLIYOR ? tampon_dolu : tampon_bos;
    pthread_cond_t *kosul = tur == YER_BEKLIYOR ? &b->dolu_degil : &b->bos_degil;
    if (engel(b)) {
        log_yaz("BEKLE  %s, %s tamponu %s oldugu icin bekliyor", t->ad, b->ad,
                tur == YER_BEKLIYOR ? "dolu" : "bos");
        double z = bekleme_basla(t, b, tur);
        /* while: sahte uyanmalara karsi kosul yeniden denetlenir */
        while (engel(b) && !atomic_load(&S.dur) && !atomic_load(&t->kurban)) {
            struct timespec son = mutlak_zaman(DILIM_MS);
            pthread_cond_timedwait(kosul, &b->kilit, &son);
        }
        bekleme_bitir(t, b, 1);
        t->tampon_ms += simdi_ms() - z;
    }
    return engel(b) || atomic_load(&S.dur) ? -1 : 0;
}

void ham_ekle(Tampon *b, int deger)
{
    b->dizi[b->son] = (Oge){ deger, simdi_ms() };
    b->son = (b->son + 1) % b->kapasite;
    atomic_fetch_add(&b->adet, 1);
    b->eklenen++;
    b->eklenen_toplam += deger;
    pthread_cond_signal(&b->bos_degil);
}

int ham_cikar(Tampon *b)
{
    Oge o = b->dizi[b->bas];
    b->bas = (b->bas + 1) % b->kapasite;
    atomic_fetch_sub(&b->adet, 1);
    b->cikan++;
    b->cikan_toplam += o.deger;
    b->kalis_ms += simdi_ms() - o.giris;
    pthread_cond_signal(&b->dolu_degil);
    return o.deger;
}

int tampon_ekle(IsParcacigi *t, Tampon *b, int deger)
{
    if (kilit_al(t, b)) return -1;
    int s = kosul_bekle(t, b, YER_BEKLIYOR);
    if (!s) {
        ham_ekle(b, deger);
        log_yaz("URET   %s, %s tamponuna %d ekledi (%d/%d)", t->ad, b->ad, deger,
                atomic_load(&b->adet), b->kapasite);
    }
    kilit_birak(t, b);
    return s;
}

int tampon_cikar(IsParcacigi *t, Tampon *b, int *deger)
{
    if (kilit_al(t, b)) return -1;
    int s = kosul_bekle(t, b, VERI_BEKLIYOR);
    if (!s) {
        *deger = ham_cikar(b);
        log_yaz("TUKET  %s, %s tamponundan %d aldi (%d/%d)", t->ad, b->ad, *deger,
                atomic_load(&b->adet), b->kapasite);
    }
    kilit_birak(t, b);
    return s;
}
