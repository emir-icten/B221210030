/* system.h - Tum modullerin paylastigi veri yapilari */
#ifndef SYSTEM_H
#define SYSTEM_H
#include <pthread.h>
#include <stdatomic.h>

#define MAKS_TAMPON 16
#define MAKS_IP     64      /* en fazla is parcacigi */
#define AD_UZ       16

/* Bir is parcaciginin neyi bekledigi */
typedef enum { BEKLEME_YOK, KILIT_BEKLIYOR, YER_BEKLIYOR, VERI_BEKLIYOR } Bekleme;

typedef struct { int deger; double giris; } Oge;   /* giris: tampona eklenme ani */

/* Sinirli tampon (dairesel dizi) */
typedef struct {
    char ad[AD_UZ];
    int kapasite;
    Oge *dizi;
    int bas, son;
    atomic_int adet;                 /* dedektor kilitsiz okuyabilsin diye atomik */
    pthread_mutex_t kilit;           /* karsilikli dislama                        */
    pthread_cond_t dolu_degil, bos_degil;
    int sahip;                       /* kilidi tutan is parcacigi, yoksa -1       */
    /* istatistik ve dogruluk denetimi (kilit altinda guncellenir) */
    long eklenen, cikan, cekisme;
    long long eklenen_toplam, cikan_toplam;
    double kalis_ms;                 /* ogelerin tamponda bekledigi toplam sure   */
} Tampon;

typedef struct {
    char ad[AD_UZ];
    int no;
    int girdi, cikti;                /* tampon indisi, yoksa -1 */
    int sure_ms;
    pthread_t kimlik;
    /* dedektorun okudugu durum: durum_kilidi ile korunur */
    Bekleme bekleme;
    int beklenen;                    /* beklenen tamponun indisi */
    long bekleme_no;                 /* her yeni beklemede artar */
    double bekleme_bas;
    int uyarildi;
    atomic_int kurban;               /* 1: dedektor beklemeyi iptal ettirdi */
    /* yalnizca sahibi olan is parcacigi yazar */
    long uretilen, tuketilen, dusen, geri_alma, islem;
    double kilit_ms, tampon_ms;
} IsParcacigi;

typedef struct {
    Tampon tampon[MAKS_TAMPON];  int tampon_say;
    IsParcacigi ip[MAKS_IP];     int ip_say;
    int sure_sn;
    int ic_ice;                  /* deadlock:1 -> kilitler ic ice, zit sirada alinir */
    atomic_int dur;
    long kilitlenme;             /* tespit edilen kilitlenme sayisi */
} Sistem;

extern Sistem S;
extern pthread_mutex_t durum_kilidi;

int   config_oku(const char *yol);           /* config.c   */
void *uretici_calis(void *arg);              /* producer.c */
void *tuketici_calis(void *arg);             /* consumer.c */
void *dedektor_calis(void *arg);             /* deadlock.c */
#endif
