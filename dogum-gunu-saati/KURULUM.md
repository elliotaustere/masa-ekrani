# Doğum Günü Saati: Adım Adım Kurulum

Bu cihaz arkadaşının masasında duracak. Her zaman saati ve tarihi gösterir. Sen telefonundan mesaj attığında mesaj, emojisiyle birlikte hemen ekranda belirir.

**Klasördeki dosyalar**
- `DogumGunuSaati/DogumGunuSaati.ino`: cihazın programı
- `User_Setup.h`: ekran ayar dosyası (5. adımda kullanacaksın)

---

## 1. Gerekenler
- ESP32-2432S028R ekran kartı (2,8 inç, "Cheap Yellow Display")
- **Veri aktarabilen** bir USB kablosu (sadece şarj eden kablo programlamada çalışmaz)
- Bilgisayar (Windows veya Mac)
- Sürekli açık durması için 5V bir telefon şarj adaptörü

## 2. Arduino IDE'yi kur
1. https://www.arduino.cc/en/software adresinden **Arduino IDE 2**'yi indir ve kur.
2. Windows'ta kart takılınca tanınmazsa **CH340 sürücüsünü** kur ("CH340 driver" diye arat).

## 3. ESP32 desteğini ekle
1. Arduino IDE'de **File > Preferences** (Dosya > Tercihler) menüsünü aç.
2. "Additional boards manager URLs" kutusuna şunu yapıştır:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. Sol menüden **Boards Manager**'ı aç, `esp32` ara, **"esp32 by Espressif Systems"** paketini kur.

## 4. Kütüphaneleri kur
Sol menüden **Library Manager**'ı aç ve sırayla şunları arayıp kur:

| Aranacak ad | Yazar |
|---|---|
| TFT_eSPI | Bodmer |
| U8g2_for_TFT_eSPI | Bodmer |
| XPT2046_Touchscreen | Paul Stoffregen |
| WiFiManager | tzapu |
| ArduinoJson | Benoit Blanchon |

## 5. Ekran ayar dosyasını değiştir (önemli)
TFT_eSPI kütüphanesi hangi ekranı kullandığını bu dosyadan öğrenir.
1. Bilgisayarında **Belgeler > Arduino > libraries > TFT_eSPI** klasörünü aç.
2. Oradaki `User_Setup.h` dosyasını, bu klasördeki `User_Setup.h` ile **değiştir** (üzerine yaz).

> Not: TFT_eSPI kütüphanesini ileride güncellersen bu dosya sıfırlanır, bu adımı tekrar yapman gerekir.

## 6. Kodu kişiselleştir
`DogumGunuSaati.ino` dosyasını Arduino IDE ile aç. En üstteki **KISISELLESTIRME** bölümünü düzenle:

```cpp
const char* NTFY_KANAL  = "BURAYA-GIZLI-KANAL-ADI"; // örn: "ayse-dogumgunu-k7x92q"
const char* GONDEREN    = "Bekir";
const int   DOGUM_AY    = 1;    // doğum günü ayı
const int   DOGUM_GUN   = 15;   // doğum günü günü
const char* ARKADAS_ADI = "Arkadaşım";
```

**Kanal adı hakkında:** Bu ad, mesajlarının gittiği "posta kutusu" gibidir. Adı bilen herkes o ekrana mesaj atabilir, bu yüzden tahmin edilemeyecek bir ad seç (harf, rakam ve tire kullan, Türkçe karakter kullanma). Bu adı kimseyle paylaşma.

Doğum günü tarihinde saatin üstünde "İyi ki doğdun [ad]!" yazısı çıkar.

## 7. Karta yükle
1. Kartı USB ile bilgisayara tak.
2. **Tools > Board** menüsünden **esp32 > ESP32 Dev Module**'ü seç.
3. **Tools > Port** menüsünden kartın bağlı olduğu portu seç (Windows'ta COM3 gibi, Mac'te `/dev/cu.usbserial...`).
4. **Tools > Partition Scheme** menüsünden **"Huge APP (3MB No OTA/1MB SPIFFS)"** seç. (Program büyük olduğu için bu gerekli.)
5. Sol üstteki **→ (Upload)** düğmesine bas. "Done uploading" yazınca bitti.

Yükleme "Connecting...." yazıp takılırsa: kartın arkasındaki **BOOT** düğmesine basılı tut, yükleme başlayınca bırak.

## 8. Wi-Fi kurulumu (ilk açılışta)
Wi-Fi şifresi koda yazılmaz. Böylece cihazı arkadaşının evinde de kolayca kurabilirsin.
1. Cihaz ilk açıldığında ekranda **"Wi-Fi kurulumu"** yazar ve **Dogum-Gunu-Saati** adında bir Wi-Fi ağı açar.
2. Telefonla bu ağa bağlan. Bir sayfa kendiliğinden açılır (açılmazsa tarayıcıda `192.168.4.1` adresine git).
3. **Configure WiFi**'ye bas, evin Wi-Fi ağını seç, şifresini yaz, **Save**'e bas.
4. Cihaz bağlanır ve saati göstermeye başlar. Bir dahaki açılışta kendiliğinden bağlanır.

**Başka bir eve taşıdığında** (örneğin sende test ettikten sonra arkadaşına verirken): Cihazı fişe takarken ekrana **parmağınla basılı tut**. Wi-Fi ayarı sıfırlanır ve kurulum ekranı tekrar açılır.

Hediyeyi verirken bu 8. adımı arkadaşınla birlikte yapabilir ya da ona bu kısmı anlatabilirsin.

## 9. Telefondan mesaj gönderme
Mesajlar ücretsiz **ntfy** servisiyle gider. Üyelik gerekmez.

**En kolay yol (her telefonda çalışır):**
1. Telefonunun tarayıcısında **https://ntfy.sh/app** adresini aç.
2. **Subscribe to topic** (Konuya abone ol) de, 6. adımda seçtiğin **kanal adını** yaz.
3. Kanala girince alttaki kutuya mesajını yaz ve gönder. Birkaç saniye (en fazla 15 sn) içinde ekranda belirir.
4. Kolay erişim için bu sayfayı **Ana Ekrana Ekle** diyerek uygulama gibi kaydedebilirsin.

Android'de **ntfy** uygulamasını Play Store'dan da kurabilirsin. Kanala abone olduktan sonra kanalın içinden mesaj gönderebilirsin.

**Emojiler:** Mesajın içine emoji yazman yeterli, ekran onu kendi çizdiği büyük bir resme dönüştürür. Ekranın tanıdığı emojiler:

| Emoji | Ekranda | Arka plan |
|---|---|---|
| ❤️ 💖 💕 😍 🥰 | Kırmızı kalp | Bordo |
| 😘 💋 | Öpücük atan yüz | Bordo |
| 🎂 🍰 🧁 | Mumlu pasta | Mor |
| 🎉 🎊 🥳 🎈 | Parti konfetisi | Mor |
| 🎁 🎀 | Hediye kutusu | Mor |
| 😊 🙂 😀 😂 🤗 👍 | Gülen yüz | Mavi |
| ☀️ 🌞 | Güneş | Koyu |
| 🌙 😴 💤 | Ay ve yıldızlar | Koyu |
| ⭐ 🌟 ✨ | Yıldız | Koyu |
| 🌹 🌸 💐 🌷 | Çiçek | Yeşil |
| ☕ 🍵 | Kahve fincanı | Koyu |
| 😢 😭 🥺 | Ağlayan yüz | Koyu |

Tanınmayan emojiler görünmez, onun yerine zarf resmi çıkar. Türkçe karakterler (ç, ğ, ı, ö, ş, ü) sorunsuz görünür.

**Başlık eklemek istersen:** ntfy'da mesaj yazarken başlık (Title) alanını da doldurabilirsin. Boş bırakırsan "Bekir'den mesaj" yazar.

## Cihaz nasıl çalışıyor?
- **Normalde:** Büyük saat, tarih, günün selamı ("Günaydın", "İyi akşamlar"...) ve altta son mesajın kısa önizlemesi görünür.
- **Yeni mesaj gelince:** Ekran tam parlaklığa geçer, mesaj ekranı açılır ve arkadaşın dokunana kadar açık kalır. Dokununca saate döner.
- **Saat ekranına dokununca:** Son mesaj tekrar açılır (2 dakika sonra kendiliğinden saate döner).
- **Gece 23:00 ile 07:00 arası:** Ekran kısılır. Dokununca bir süreliğine parlar.
- **Elektrik giderse:** Son mesaj hafızada kalır.
- Sağ üstteki küçük nokta yeşilse internet bağlı, kırmızıysa değil.

## Sorun giderme
- **Ekran bembeyaz kalıyor:** 5. adımı (User_Setup.h) kontrol et. Hâlâ beyazsa Boards Manager'dan esp32 paketinin **3.0.7** sürümünü kur.
- **Görüntü ters:** Kodda `tft.setRotation(1);` satırını `tft.setRotation(3);` yap.
- **Dokunma yanlış yerde algılanıyor:** Sorun değil, ekranın her yerine dokunmak aynı işi yapıyor.
- **"text section exceeds available space" hatası:** 7. adımdaki Partition Scheme ayarını yap.
- **Mesaj gelmiyor:** Koddaki kanal adı ile telefondaki kanal adının birebir aynı olduğunu kontrol et (büyük/küçük harf dahil). Cihaz kapalıyken gönderilen mesajlar en fazla 12 saat bekler, cihaz o süre içinde açılırsa son mesaj gelir.
