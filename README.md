# Masa ekranı

İki cihazın kodları:

- **`masa/`** GM 5 telefonundan yapılmış masaüstü ekranı: piksel saat, hareketli manzara, yapılacaklar, notlar, atan kalp, iPhone'dan mesaj (ntfy).
  - `masa/index.html` arayüzün kendisi. GitHub Pages'te yayınlanır, uygulama buradan yükler.
  - `masa/uygulama/` Android uygulaması (APK) kaynak kodu. Telefon açılınca ekranı tam ekran başlatır.
- **`dogum-gunu-saati/`** Kedili Saat: GM 5 ekranının ESP32-2432S028R sürümü (doğum günü hediyesi).
  - `KediSaat/` Arduino kodu, `firmware/` derlenmiş sürüm (cihaz `güncelle` ile buradan indirir).
  - `yukle/` tarayıcıdan ilk yükleme sayfası.

Gizli bilgiler (ntfy kanal adı, imza anahtarı) depoda yok, cihazlarda saklanır.
