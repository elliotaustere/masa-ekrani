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
Ekranda **Wi-Fi kurulumu** yazar. Altında kurulum ağının adı (**Kedili-Saat**) ve **8 haneli şifresi** görünür. Şifre her cihazda farklıdır, sadece ekranda yazar.

### iPhone hotspot'una bağlayacaksan
iPhone, hotspot açıkken başka bir Wi-Fi ağına bağlanamaz. Bu yüzden kurulumu **bilgisayardan** yap:
1. iPhone'da **Ayarlar > Genel > Hakkında > Ad** kısmından telefonun adını Türkçe harf ve kesme işareti olmadan sade bir ada çevir, örneğin `KediTel`. Hotspot'un adı bu olur.
2. **Ayarlar > Kişisel Erişim Noktası**'nı aç. **Uyumluluğu Artır** seçeneğini de aç, çünkü ekran sadece 2,4 GHz ağı görür. Şifreyi not et. Bu ekranı açık bırak.
3. Bilgisayarı Wi-Fi'den **Kedili-Saat** ağına bağla, şifre olarak ekrandaki 8 haneli sayıyı yaz.
4. Kurulum sayfası kendiliğinden açılmazsa tarayıcıda `192.168.4.1` adresine git.
5. **Configure WiFi**'ye bas. Listede `KediTel` görünüyorsa seç, görünmüyorsa adını elle yaz. Altına hotspot şifresini yaz.

### Ev Wi-Fi'sine bağlayacaksan
Telefonu ya da bilgisayarı **Kedili-Saat** ağına ekrandaki şifreyle bağla, **Configure WiFi**'ye bas, ağı seç ve şifresini yaz.

### Aynı sayfadaki diğer kutular
- **Posta kutusu (ntfy kanal adı):** Yeni ve gizli bir ad uydur, örneğin `kedi-saat-x7k2p9`. GM 5'inkinden **farklı** olsun. Harf, rakam ve tire kullan.
- **Arkadaşının adı:** Doğum gününde ekranda yazar.
- **Doğum günü:** `GG.AA` şeklinde, örneğin `15.01`.
- **Hava durumu konumu:** İstanbul için olduğu gibi bırak. Başka şehirse Google Haritalar'dan enlem ve boylamı `40.18,29.06` gibi yaz.

**Save**'e bas. Saat bağlanır, kedi gezmeye başlar.

## Güvenlik
- Wi-Fi şifren sadece cihazda saklanır. Program onu hiçbir yere göndermez, GitHub'da da yok.
- Saat bağlandığı sitelerin (ntfy, GitHub, hava durumu) gerçek olduğunu sertifikayla doğrular. Sahte bir siteden güncelleme ya da mesaj almaz.
- Kanal adını bilen herkes ekrana yazabilir. Adı kimseyle paylaşma, çok özel şeyler yazma.
- GitHub hesabında iki adımlı doğrulamanın açık olması önemli, çünkü güncellemeler oradan gelir.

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
| `dokunma` | Dokunma ayar ekranını açar (üç pembe artıya sırayla bas) |
| `ışık` | Arkadaki ışık kırmızı, pembe, mavi yanıp söner (deneme) |
| `keçi` ya da 🐐 | Beyaz keçi kediye misafir gelir |
| `oyun` | Koç ve Keçi (tic tac toe) başlar, ilk hamle senin |
| `1` … `9` | Oyunda koçunu o kareye koyar (üst sıra 1 2 3, orta 4 5 6, alt 7 8 9) |
| `oyun kapat` | Oyunu kapatır |
| `doğum: 04.01` | Doğum günü tarihini değiştirir |
| `isim: Gigimi` | Doğum günü yazısındaki adı değiştirir |

Kalp, kelebek ve yazılar dokunana kadar ekranda kalır.

## Koç ve Keçi oyunu
- Sen turuncu koçsun, arkadaşın beyaz keçi.
- iPhone'unda oyun sayfasını aç: `https://elliotaustere.github.io/masa-ekrani/dogum-gunu-saati/oyun/`. İlk açılışta posta kutusu (kanal) adını bir kez yaz, telefonda saklanır. Paylaş > Ana Ekrana Ekle ile uygulama gibi kullanabilirsin.
- Sayfada tahtayı canlı görürsün. Sıra sendeyken boş kareye dokununca **Kedi Saate Gönder** kestirmen kısa bir an açılıp hamleyi yollar, sonra sayfaya döner. (ntfy.sh, tarayıcıdan doğrudan mesaj göndermeye izin vermiyor, bu yüzden kestirme kullanılıyor.)
- Bunun için kestirmenin sayfadan gelen yazıyı alabilmesi gerekir: kestirmenin en başına **Girdi Al (Receive input)** eylemini koy, türü **Metin**, "Girdi yoksa" kısmını **Metin İste (Ask for Text)** yap. Sonra gönderilen mesajın yerine **Kestirme Girdisi**'ni seç. Böylece elle çalıştırınca yine yazı sorar, sayfadan çalışınca hamleyi kendisi yollar.
- Kestirmeden elle `oyun` ve `1`-`9` göndermek de olur.
- Arkadaşın sahnenin sağ üstündeki küçük pembe # simgesine dokunarak oyun başlatabilir, kareye dokunarak oynar.
- İstersen ntfy uygulamasında `KANALADI-oyun` kanalına abone ol. Keçi oynayınca telefonuna bildirim gelir.
- 30 dakika hamle olmazsa oyun kendiliğinden kapanır.

## Saati uzaktan takip (sürüm 16'dan itibaren)
- iPhone'unda aç: `https://elliotaustere.github.io/masa-ekrani/dogum-gunu-saati/takip/`. İlk açılışta kanal adını bir kez yaz.
- Saatin çevrimiçi olup olmadığını, yüklü ve yayımlanan sürümü, ekranda ne olduğunu ve gönderdiklerinin saate ulaşıp ulaşmadığını gösterir. **Güncelle** düğmesi `güncelle` mesajını kestirmenle yollar.
- Saat açılınca, mesaj alınca ve yaklaşık 15 dakikada bir haber verir. **Saate şimdi sor** (`durum` mesajı) hemen cevap ister.
- Saat; dokunmaları, mektubun okunup okunmadığını, konumu ve Wi-Fi adını bildirmez.

## Ekranda kendiliğinden olanlar
- Gündüz güneş, akşam gün batımı, gece ay (gerçek evresiyle) ve yıldızlar. Hava durumuna göre bulut, yağmur, kar.
- Pembe sakura ağacı yaprak döker. Kulübenin pencerelerinde ışıklar yanıp söner, arada pencereden bir karartı geçer.
- Bir şey gelince kartın arkasındaki ışık yumuşakça yanıp söner: kalpte kırmızı, kelebekte pembe, diğer mesajlarda mavi. Ekrana dokununca söner. Gece daha kısık yanar.
- Beyaz keçi günde 2-3 kez kediye uğrar, doğum gününde şapkasıyla mutlaka gelir. Ona dokununca kalpler çıkar.
- Kedi gezer, geceleri evinin önünde uyur. Acıkınca balık, sevilmek isteyince kalp balonu çıkarır.
- **Mama kabına** dokununca yemek yer, sonra su içer. **Kediye** dokununca sevilir. **Kakaya** dokununca temizlenir.
- Geceleri yıldız kayar, bazıları yere düşer. Yere düşen yıldıza dokununca patlar.
- Doğum gününde sabah "İYİ Kİ DOĞDUN" yazısı ve kedinin getirdiği bir mektup.
- 23:00 ile 07:00 arası ekran kısılır.

## Hediyeyi verirken (başka eve taşıma)
Ekranı fişe takarken parmağınla ekrana **basılı tut**. Wi-Fi ayarı sıfırlanır ve kurulum ekranı açılır. Arkadaşının Wi-Fi'sini seçmen yeterli (kurulum ağının şifresi yine ekranda yazar), kanal adı ve diğer bilgiler hatırlanır.

## Sorun giderme
- **Dokunduğun yer kaçık algılanıyorsa** iPhone'dan `dokunma` gönder ve ayarı yeniden yap. **Görüntü ters/bembeyazsa** ya da **görüntü ters/bembeyazsa** Claude'a yaz, ayarı düzeltip `güncelle` ile gönderir.
- **Mesaj gelmiyorsa:** Kestirmedeki kanal adı ile kurulumda yazdığın ad birebir aynı mı bak. Sağ üstte kırmızı nokta varsa saat internete bağlı değil.
- **`güncelle` sonrası "GÜNCELLEME OLMADI" yazıyorsa** internet bağlantısını kontrol et, biraz sonra tekrar dene.

---
Teknik not: Kod `KediSaat/KediSaat.ino`, derlenmiş sürüm `firmware/`. Derleme `derle.sh` ile (Partition: Minimal SPIFFS, OTA'lı). Gizli bilgiler depoda yok, cihazda saklanır.
