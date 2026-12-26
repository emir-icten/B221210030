/* producer.c - Uretici is parcacigi: her sure_ms'de bir tamsayi uretir */
#include "buffer.h"
#include "common/utils.h"

void *uretici_calis(void *arg)
{
    IsParcacigi *t = arg;
    Tampon *b = &S.tampon[t->cikti];
    int sira = 0;
    while (!atomic_load(&S.dur)) {
        uyku_ms(t->sure_ms);
        /* Deger, ureten is parcacigini da belli eder: P3'un 7. ogesi gibi */
        int deger = (t->no + 1) * 1000000 + ++sira;
        if (tampon_ekle(t, b, deger) == 0) { t->uretilen++; t->islem++; }
        else if (!atomic_load(&S.dur)) t->dusen++;     /* kurban secildi */
    }
    return NULL;
}
