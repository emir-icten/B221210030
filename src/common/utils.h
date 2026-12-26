/* utils.h - Zaman, uyku ve loglama yardimcilari */
#ifndef UTILS_H
#define UTILS_H
#include <time.h>

double simdi_ms(void);                       /* monoton saat (ms)               */
double cpu_ms(void);                         /* surecin harcadigi CPU suresi    */
void uyku_ms(int ms);                        /* ms cinsinden sleep()            */
struct timespec mutlak_zaman(int ms);        /* su andan ms sonrasi (timedwait) */
int  log_ac(const char *yol, int ekrana);    /* 0: basarili                     */
void log_yaz(const char *bicim, ...);        /* is parcacigi guvenli log        */
void log_duyur(const char *bicim, ...);      /* loga ve her zaman ekrana yazar  */
void log_kapat(void);
#endif
