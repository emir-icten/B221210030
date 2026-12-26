# Çoklu İş Parçacıklı Üretici–Tüketici Sistemi ve Kilitlenme Tespiti

- Derleme: `make` (gcc, pthread). Windows'ta w64devkit/MinGW-w64 ile de derlenir.
- Örnek çalıştırma: `make run` ya da `./prodcons configs/ornek.conf output/ornek.log -v` (`-v`: tüm logu ekrana basar)
- 5 deney (her biri 60 sn): `make deneyler`

`src/`: main (kurulum, metrikler), config (ayrıştırıcı), buffer (sınırlı tampon ve izlenen kilit), producer, consumer, deadlock (bekleme grafiği dedektörü), common/utils (zaman, log).
`configs/`: yapılandırmalar. `output/`: terminal çıktıları (.txt) ve olay loglarından kesitler (.log).
Ek yapılandırma satırı: `deadlock:1` → boru hattı tüketicileri kilitleri iç içe ve zıt sırada alır (Deney 3).
