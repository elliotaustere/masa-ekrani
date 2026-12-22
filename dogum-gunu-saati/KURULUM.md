# Kedili Saat: Kurulum

GM 5'teki piksel saat ve kedili manzaranın 2,8 inçlik ESP32 ekran (ESP32-2432S028R) sürümü. Arkadaşın hiçbir şey yazmaz. Sen iPhone'dan mesaj, kalp, kelebek gibi komutlar gönderirsin. Yeni sürüm hazır olunca da iPhone'dan `güncelle` yazarsın.

## 1. Programı ekrana yükle (bir kez, bilgisayardan)
1. Bilgisayarda **Chrome** ya da **Edge** ile şu adresi aç:
   **https://elliotaustere.github.io/masa-ekrani/dogum-gunu-saati/yukle/**
2. Ekranı **veri aktarabilen** bir USB kablosuyla bilgisayara tak.
3. **Saate yükle**'ye bas, listeden kartı seç (USB-SERIAL CH340 gibi bir ad), **Bağlan** de.
4. **Install**'a bas, "Erase" sorulursa işaretle. 1-2 dakika bekle.

Listede kart yoksa: Windows'ta "CH340 driver" arayıp sürücüyü kur ya da başka bir kablo dene.

## 2. Wi-Fi ve ayarlar (ekranın ilk açılışında)
1. Ekranda **Wi-Fi kurulumu** yazar. Telefonla **Kedili-Saat** adlı Wi-Fi ağına bağlan.
2. Açılan sayfada **Configure WiFi**'ye bas, evin Wi-Fi ağını seç, şifresini yaz.
3. Aynı sayfanın altındaki kutuları doldur:
   - **Posta kutusu (ntfy kanal adı):** Yeni ve gizli bir ad uydur, örneğin `kedi-saat-x7k2p9`. GM 5'inkinden **farklı** olsun. Harf, rakam ve tire kullan.
   - **Arkadaşının adı:** Doğum gününde ekranda yazar.
   - **Doğum günü:** `GG.AA` şeklinde, örneğin `15.01`.
   - **Hava durumu konumu:** İstanbul için olduğu gibi bırak. Başka şehirse Google Haritalar'dan enlem ve boylamı `40.18,29.06` gibi yaz.
4. **Save**'e bas. Saat bağlanır, kedi gezmeye başlar.

## 3. iPhone kestirmesi
GM 5 için kurduğun **Masaya Ekle** kestirmesinin kopyasını yap:
1. **Kestirmeler** uygulamasında **Masaya Ekle**'ye basılı tut, **Çoğalt (Duplicate)** de.
2. Kopyada `topic` satırının değerini 2. adımda uydurduğun yeni kanal adıyla değiştir.
3. Adını **Kedi Saate Gönder** yap.

## 4. Gönderebileceklerin

| Yazdığın | Ekranda olan |
|---|---|
| `kalp` | Ekranda atan piksel kalp |
| `kelebek` | Kanat çırpan pembe kelebek |
| `luck`, `günaydın`, `iyi geceler` | Piksel yazı |
| `yaz: Seni seviyorum` | İstediğin piksel yazı |
| `mektup: ...` ya da herhangi bir yazı | Kedi zarfı ağzında getirir, dokununca mektup açılır |
| `yardım` | Bu liste kedinin getirdiği mektupla gelir |
| `güncelle` | Saat en yeni sürümü internetten indirir |

Kalp, kelebek ve yazılar dokunana kadar ekranda kalır.

## Ekranda kendiliğinden olanlar
- Gündüz güneş, akşam gün batımı, gece ay (gerçek evresiyle) ve yıldızlar. Hava durumuna göre bulut, yağmur, kar.
- Kedi gezer, geceleri evinin önünde uyur. Acıkınca balık, sevilmek isteyince kalp balonu çıkarır.
- **Mama kabına** dokununca yemek yer, sonra su içer. **Kediye** dokununca sevilir. **Kakaya** dokununca temizlenir.
- Geceleri yıldız kayar, bazıları yere düşer. Yere düşen yıldıza dokununca patlar.
- Doğum gününde sabah "İYİ Kİ DOĞDUN" yazısı ve kedinin getirdiği bir mektup.
- 23:00 ile 07:00 arası ekran kısılır.

## Hediyeyi verirken (başka eve taşıma)
Ekranı fişe takarken parmağınla ekrana **basılı tut**. Wi-Fi ayarı sıfırlanır ve kurulum ekranı açılır. Arkadaşının Wi-Fi'sini seçmen yeterli, kanal adı ve diğer bilgiler hatırlanır.

## Sorun giderme
- **Dokunduğun yer kaçık algılanıyorsa** ya da **görüntü ters/bembeyazsa** Claude'a yaz, ayarı düzeltip `güncelle` ile gönderir.
- **Mesaj gelmiyorsa:** Kestirmedeki kanal adı ile kurulumda yazdığın ad birebir aynı mı bak. Sağ üstte kırmızı nokta varsa saat internete bağlı değil.
- **`güncelle` sonrası "GÜNCELLEME OLMADI" yazıyorsa** internet bağlantısını kontrol et, biraz sonra tekrar dene.

---
Teknik not: Kod `KediSaat/KediSaat.ino`, derlenmiş sürüm `firmware/`. Derleme `derle.sh` ile (Partition: Minimal SPIFFS, OTA'lı). Gizli bilgiler depoda yok, cihazda saklanır.
