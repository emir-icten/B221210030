/* utils.c - Zaman, uyku ve is parcacigi guvenli loglama */
#include "utils.h"
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>

static FILE *log_dosyasi;
static int ekrana_yaz;
static double baslangic;
/* Log satirlarinin birbirine karismasini onleyen kilit */
static pthread_mutex_t log_kilidi = PTHREAD_MUTEX_INITIALIZER;

double simdi_ms(void)
{
    struct timespec z;
    clock_gettime(CLOCK_MONOTONIC, &z);
    return z.tv_sec * 1000.0 + z.tv_nsec / 1e6;
}

double cpu_ms(void)
{
    struct timespec z;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &z);
    return z.tv_sec * 1000.0 + z.tv_nsec / 1e6;
}

void uyku_ms(int ms)
{
    /* sleep() saniye cozunurlugundedir; ms icin ayni ailedeki nanosleep kullanilir */
    struct timespec z = { ms / 1000, (long)(ms % 1000) * 1000000L };
    while (nanosleep(&z, &z) == -1 && errno == EINTR) { }
}

struct timespec mutlak_zaman(int ms)
{
    struct timespec z;
    clock_gettime(CLOCK_REALTIME, &z);
    z.tv_sec += ms / 1000;
    z.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (z.tv_nsec >= 1000000000L) { z.tv_sec++; z.tv_nsec -= 1000000000L; }
    return z;
}

int log_ac(const char *yol, int ekrana)
{
    log_dosyasi = fopen(yol, "w");
    if (!log_dosyasi) return -1;
    ekrana_yaz = ekrana;
    baslangic = simdi_ms();
    return 0;
}

/* Ortak yazma islevi: satiri zaman damgasiyla kritik bolge icinde yazar */
static void yaz(int ekran, const char *bicim, va_list arg)
{
    char satir[1024];
    vsnprintf(satir, sizeof satir, bicim, arg);
    pthread_mutex_lock(&log_kilidi);
    double t = simdi_ms() - baslangic;
    if (log_dosyasi) fprintf(log_dosyasi, "[%10.3f ms] %s\n", t, satir);
    if (ekran) { printf("[%10.3f ms] %s\n", t, satir); fflush(stdout); }
    pthread_mutex_unlock(&log_kilidi);
}

void log_yaz(const char *bicim, ...)
{
    va_list a; va_start(a, bicim); yaz(ekrana_yaz, bicim, a); va_end(a);
}

void log_duyur(const char *bicim, ...)
{
    va_list a; va_start(a, bicim); yaz(1, bicim, a); va_end(a);
}

void log_kapat(void)
{
    if (log_dosyasi) fclose(log_dosyasi);
    log_dosyasi = NULL;
}
