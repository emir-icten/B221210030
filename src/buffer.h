/* buffer.h - Izlenen kilit ve sinirli tampon islemleri */
#ifndef BUFFER_H
#define BUFFER_H
#include "system.h"

int  tampon_kur(Tampon *b);
void tampon_yik(Tampon *b);
int  tampon_dolu(Tampon *b);
int  tampon_bos(Tampon *b);
/* Asagidakiler 0: basarili, -1: program duruyor ya da is parcacigi kurban secildi */
int  kilit_al(IsParcacigi *t, Tampon *b);
void kilit_birak(IsParcacigi *t, Tampon *b);
int  kosul_bekle(IsParcacigi *t, Tampon *b, Bekleme tur);
int  tampon_ekle(IsParcacigi *t, Tampon *b, int deger);
int  tampon_cikar(IsParcacigi *t, Tampon *b, int *deger);
/* Kilit zaten cagiranda iken kullanilan ham islemler */
void ham_ekle(Tampon *b, int deger);
int  ham_cikar(Tampon *b);
#endif
