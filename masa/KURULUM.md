# GM 5 Masaüstü Asistanı: Kurulum

## Uygulama ile (önerilen)
1. `Masa.apk`'yı platform-tools klasörüne koy, telefon bağlıyken: `adb install -r Masa.apk`
2. Telefonda Home düğmesine bas, **Masa** > **Her zaman (Always)**.
3. Ekranda **Düzenle > Posta kutusu**'na kanal adını yaz, **Kaydet**.

Uygulama arayüzü https://elliotaustere.github.io/masa-ekrani/masa/ adresinden yükler. Depodaki `masa/index.html` değişince ekran 6 saat içinde kendini günceller. Hemen güncellemek için iPhone'dan `güncelle` gönder. İnternet yoksa uygulamanın içindeki kopya açılır.

## Eski yöntem (Chrome ile)

Ekran: piksel yazılı büyük saat, tarih ve gün, günün saatine göre değişen hareketli piksel manzara (gündüz güneş ve gezen kedi, akşam gün batımı, gece ay, yıldızlar ve uyuyan kedi), yapılacaklar listesi ve notların. Her şey senin yazdığın `masaustu.html` arayüzünde, Google uygulaması yok. Notlar ve işler telefonun içinde saklanır, internete gitmez.

## 1. Dosyayı telefona at
1. `masaustu.html` dosyasını indir ve bilgisayarındaki `platform-tools` klasörüne koy.
2. Telefonda **Ayarlar > Sistem > Geliştirici seçenekleri > USB hata ayıklama**'yı aç.
3. Telefonu USB ile bilgisayara bağla. Telefonda "USB hata ayıklamaya izin verilsin mi?" çıkarsa **Her zaman izin ver**'i işaretle, **Tamam**'a bas.
4. `platform-tools` klasöründe adres çubuğuna `cmd` yaz, Enter'a bas. Açılan pencereye sırayla yaz:

```
adb devices
adb push masaustu.html /sdcard/Download/masaustu.html
```

İlk komut bir seri numarası ve yanında `device` göstermeli. İkincisi `1 file pushed` demeli.

## 2. Telefonda aç (PC'den)
Telefon USB'yi "Dosya aktarımı" modunda bağlıyken aynı pencereye sırayla yaz:

```
adb shell pm grant com.android.chrome android.permission.READ_EXTERNAL_STORAGE
adb shell am force-stop com.android.chrome
adb shell am start -n com.android.chrome/com.google.android.apps.chrome.Main -d "file:///storage/emulated/0/Download/masaustu.html"
```

Sonra telefonda Chrome menüsünden (sağ üstte üç nokta) **Ana ekrana ekle**'yi seç. Telefonu yan çevir ve **Tam ekran**'a dokun.

> `adb devices` listesi boşsa: telefonda bildirimi aşağı çekip USB modunu **Dosya aktarımı** yap; olmazsa Aygıt Yöneticisi'nde ünlemli aygıta Google USB sürücüsünü **Android ADB Interface** olarak kur.

## 3. Masaüstü cihazı gibi çalışsın
- **Geliştirici seçenekleri > Şarjdayken uyanık kal**: açık. Ekran hiç kapanmaz.
- **Ayarlar > Ekran > Otomatik döndürme**: açık (yatay kullanım için).
- Telefonu standa koy, şarj kablosu hep takılı kalsın.
- 23:00 ile 07:00 arasında ekran kendiliğinden kısılır. **Gece modu** düğmesiyle elle de açıp kapatabilirsin.

## Kullanım
- **Yapılacaklar:** kutuya yaz, **+**'ya bas. İşin üstüne dokununca tamamlandı olur. **×** siler. **Bitenleri sil** tamamlananları temizler.
- **Notlar:** kutuya yaz, **+**'ya bas. En yeni not en üstte, tarihiyle durur.

## Güncelleme
Arayüzü değiştirdiğimizde yeni `masaustu.html` dosyasını 1. adımdaki `adb push` komutuyla tekrar at ve sayfayı yenile. Notların ve işlerin silinmez.

## iPhone'dan not ve iş gönderme
Ekran, gizli bir "posta kutusu" kanalını dinler: **KANAL-ADIN**. Bu adı bilen herkes ekrana yazabilir, kimseyle paylaşma.

**iPhone Kestirmesi (Shortcuts uygulaması):**
1. **Shortcuts** > sağ üstte **+**.
2. **Ask for Input** eylemini ekle.
3. **Get Contents of URL** eylemini ekle. URL kısmında mavi **Provided Input** varsa sil, yerine `https://ntfy.sh/` yaz.
4. Oka (**>**) bas: **Method: POST**, **Request Body: JSON**.
5. **Add new field > Text**: Key `topic`, değer `KANAL-ADIN`.
6. **Add new field > Text**: Key `message`, değer olarak klavyenin üstündeki mavi **Ask for Input** baloncuğu.
7. Key'ler küçük harfle olmalı (iPhone ilk harfi büyütebilir). Adını **Masaya Ekle** yap, **Done**.

**Kurallar:**
- `iş: Süt al` gibi **iş:** ile başlarsan Yapılacaklar'a eklenir.
- Diğer her şey Notlar'a 📱 işaretiyle eklenir.
- Ekran kapalıyken (ör. Wi-Fi kopukken) gönderdiklerin, son 12 saat içindeyse ekran açılınca gelir.

**Kısayollar:** Kestirmeyi ana ekrana eklemek için kestirmede **Share > Add to Home Screen**. "Hey Siri, Masaya Ekle" demek de çalışır.

## Piksel kalp
- Ekranda **❤** düğmesine basınca ortada piksel bir kalp çıkar, 2 saniye atar ve kaybolur.
- iPhone'dan **Masaya Ekle** kestirmesiyle sadece `kalp` yazıp gönderirsen de aynı kalp masada atar. Bu not olarak kaydedilmez.
- Tek dokunuşluk ayrı kestirme: **Masaya Ekle**'ye basılı tut > **Duplicate**. Kopyada **Ask for Input** eylemini sil, `message` satırının değerine `kalp` yaz, adını **Kalp Gönder** yap.
