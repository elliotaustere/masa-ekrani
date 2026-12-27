/*
  KEDİLİ SAAT  (ESP32-2432S028R, "Cheap Yellow Display", 2.8")
  -----------------------------------------------------------
  GM 5 masa ekranındaki piksel saat ve kedili manzaranın doğum günü hediyesi sürümü.

  - Üstte piksel saat ve tarih, altta gün boyu değişen piksel manzara ve sanal kedi.
  - Kedi gezer, geceleri evinin önünde uyur, acıkınca balık, sevilmek isteyince kalp ister.
    Ekranda mama kabına dokununca yemek yer, sonra su içer. Kakaya dokununca temizlenir.
  - Geceleri yıldız kayar, bazıları yere düşer; dokununca patlar.
  - iPhone'dan (ntfy) gelen komutlar: kalp, kelebek, luck, günaydın, iyi geceler,
    yaz: ..., mektup: ..., yardım, güncelle. Diğer her yazı kedinin getirdiği mektup olur.
  - "güncelle" gelince yeni sürümü internetten kendisi indirir (kablo gerekmez).

  Gizli bilgiler koda yazılmaz: kanal adı, isim, doğum günü ve konum ilk kurulumda
  Wi-Fi sayfasından girilir ve cihazda saklanır.

  Derleme: Kart "ESP32 Dev Module", Partition Scheme "Minimal SPIFFS (1.9MB APP with OTA)".
*/

#include <WiFi.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <U8g2_for_TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <vector>
#include <time.h>
#include "sertifikalar.h"

#define SURUM 18
const char* GUNCELLEME_ADRESI = "https://elliotaustere.github.io/masa-ekrani/dogum-gunu-saati/firmware/KediSaat.bin";
const char* KURULUM_AGI = "Kedili-Saat";
#define SAAT_DILIMI "<+03>-3"

// Dokunmatik (CYD) pinleri ve ham değer aralığı
#define T_IRQ 36
#define T_MOSI 32
#define T_MISO 39
#define T_CLK 25
#define T_CS 33
#define ARKA_ISIK 21
// Kartın arkasındaki RGB LED (CYD): kırmızı 4, yeşil 16, mavi 17; LOW'da yanar
#define LED_K 4
#define LED_Y 16
#define LED_M 17
// Dokunma ayarı: ekranda x=20/300 ve y=20/220 noktalarındaki ham değerler (cihazda ayarlanıp saklanır)
int dkTakas = 0;                         // 1: ham x/y eksenleri yer değiştirmiş
float dkX0 = 419, dkX1 = 3481, dkY0 = 537, dkY1 = 3503;
bool dokunmaAyariIstendi = false;

TFT_eSPI tft;
U8g2_for_TFT_eSPI u8f;
// Dikkat: kütüphane her yazı tipi değişiminde "saydam yazı" ayarını sıfırlıyor ve harflerin arkasını
// siyaha boyuyordu (oyun ekranındaki siyah lekeler). Yazı tipi her zaman bununla seçilir.
static void yaziTipi(const uint8_t* f) { u8f.setFont(f); u8f.setFontMode(1); }
SPIClass dokunSPI(VSPI);
XPT2046_Touchscreen dokun(T_CS);   // IRQ kullanmadan sürekli okur (daha güvenilir)
Preferences ayar;   // ana görev (core 1)
Preferences agAyar; // ağ görevi (core 0)

// Cihazda saklanan kişisel ayarlar
String kanal, isim, dogum, konum;
String apSifre;   // kurulum ağının şifresi: her cihazda rastgele üretilir, ekranda gösterilir

// ===================== RENK =====================
#define R(c) (uint16_t)((((c) >> 8) & 0xF800) | (((c) >> 5) & 0x07E0) | (((c) >> 3) & 0x001F))
static inline uint8_t r8(uint16_t c) { return ((c >> 11) & 31) * 255 / 31; }
static inline uint8_t g8(uint16_t c) { return ((c >> 5) & 63) * 255 / 63; }
static inline uint8_t b8(uint16_t c) { return (c & 31) * 255 / 31; }
static inline uint16_t rgb565(int r, int g, int b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }

const uint16_t BG = R(0x111318), YAZI = R(0xe9e6df), VURGU = R(0xf2b544), SOLUK = R(0x8b8f9a), CERCEVE = R(0x2a2e39);

// ===================== PİKSEL TUVAL =====================
// Mantıksal tuval 106 x 80 piksel, ekrana 3 kat büyütülerek basılır.
const int FW = 106, FH = 80, OLCEK = 3;
static uint16_t fb[FH][FW];
int W = FW, H = 48;               // o an çizilen alanın boyu (sahne 106x48, kaplama 106x80)
const int SAHNE_Y = 96;           // sahnenin ekrandaki üst kenarı
const int AGAC_X = 17, EV_X = 72;
uint32_t kare = 0;                 // sahne kare sayacı  // sakura gövdesi ve kulübenin sahnedeki yeri

static float rastgeleF() { return (esp_random() & 0xFFFFFF) / 16777216.0f; }
static float rastgele(int n) { double v = sin(n * 127.1) * 43758.5453; return (float)(v - floor(v)); }

static void p(uint16_t renk, float fx, float fy, int w = 1, int h = 1) {
  int x = (int)lroundf(fx), y = (int)lroundf(fy);
  if (w <= 0 || h <= 0) return;
  int x2 = min(W, x + w), y2 = min(H, y + h);
  x = max(0, x); y = max(0, y);
  for (int yy = y; yy < y2; yy++) for (int xx = x; xx < x2; xx++) fb[yy][xx] = renk;
}
// Yarı saydam boyama (globalAlpha)
static void pSaydam(uint16_t renk, float a, int x, int y, int w, int h) {
  int x2 = min(W, x + w), y2 = min(H, y + h);
  int rr = r8(renk), gg = g8(renk), bb = b8(renk);
  for (int yy = max(0, y); yy < y2; yy++) for (int xx = max(0, x); xx < x2; xx++) {
    uint16_t c = fb[yy][xx];
    fb[yy][xx] = rgb565(r8(c) + (rr - r8(c)) * a, g8(c) + (gg - g8(c)) * a, b8(c) + (bb - b8(c)) * a);
  }
}
static void tuvalTemizle(uint16_t renk) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) fb[y][x] = renk; }

// Tuvalin ilk "satir" satırını, ekranda y0'dan başlayarak 3 kat büyütüp basar
bool seritBindir = false;   // sahne basılırken tarih şeridini üstüne yaz
uint16_t seritRenk[4];
static uint8_t serit[32][320];
static void tuvalBas(int satir, int y0) {
  static uint16_t bant[FW * OLCEK * OLCEK];
  tft.setSwapBytes(true);
  for (int y = 0; y < satir; y++) {
    uint16_t* s = bant;
    for (int x = 0; x < FW; x++) { uint16_t c = fb[y][x]; *s++ = c; *s++ = c; *s++ = c; }
    for (int k = 1; k < OLCEK; k++) memcpy(bant + FW * OLCEK * k, bant, FW * OLCEK * 2);
    if (seritBindir) for (int k = 0; k < OLCEK; k++) {
      int sy = y0 + y * OLCEK + k - 64;
      if (sy < 0 || sy >= 32) continue;
      uint16_t* r = bant + FW * OLCEK * k;
      for (int x = 0; x < FW * OLCEK; x++) { uint8_t v = serit[sy][x + 1]; if (v) r[x] = seritRenk[v]; }
    }
    tft.pushImage(1, y0 + y * OLCEK, FW * OLCEK, OLCEK, bant);
  }
  tft.setSwapBytes(false);
}

// ===================== PİKSEL SAAT =====================
const char* RAKAM[10][7] = {
  {"01110","10001","10011","10101","11001","10001","01110"},
  {"00100","01100","00100","00100","00100","00100","01110"},
  {"01110","10001","00001","00010","00100","01000","11111"},
  {"11110","00001","00001","01110","00001","00001","11110"},
  {"00010","00110","01010","10010","11111","00010","00010"},
  {"11111","10000","11110","00001","00001","10001","01110"},
  {"00110","01000","10000","11110","10001","10001","01110"},
  {"11111","00001","00010","00100","01000","01000","01000"},
  {"01110","10001","10001","01110","10001","10001","01110"},
  {"01110","10001","10001","01111","00001","00010","01100"}};
const int SAAT_OLCEK = 9, SAAT_X = (320 - 25 * SAAT_OLCEK) / 2, SAAT_Y = 4;
const char* AYLAR[] = {"Ocak","Şubat","Mart","Nisan","Mayıs","Haziran","Temmuz","Ağustos","Eylül","Ekim","Kasım","Aralık"};
const char* GUNLER[] = {"Pazar","Pazartesi","Salı","Çarşamba","Perşembe","Cuma","Cumartesi"};

int cizilenDakika = -1, cizilenGun = -1;
bool cizilenNokta = false;

static bool saatHazir() { return time(nullptr) > 1700000000; }
static struct tm simdi() { time_t n = time(nullptr); struct tm t; localtime_r(&n, &t); return t; }

// Saat doğrudan gökyüzüne yazılır (24.12): rakamlar sahne tuvaline çizilir,
// tarih yazısı ise ekranın 64-96 arasındaki şeridine bir kez hazırlanıp her karede üstüne bindirilir.
const uint16_t SAAT_YAZI = R(0x5a3a4a), SAAT_VURGU = R(0xe0428f), SAAT_SOLUK = R(0x9a7a88);   // oyun tahtası renkleri
const int SERIT_Y = 64, SERIT_H = 32;
// serit[][]: 0 boş, 1 yazı, 2 vurgu, 3 gölge (tuvalBas'ın yanında tanımlı)
const int SAAT_LX = 16, SAAT_LY = 1;
static uint16_t ustRenk(int ekranY) {
  float t = ekranY / 96.0f;
  return rgb565(0xff, 0xf6 + (0xe6 - 0xf6) * t, 0xea + (0xee - 0xea) * t);
}

// Şeride iki renkli yazı hazırlar (gölgeli). sat1/sat2 ayrı satır; sat1 iki parçalı olabilir (a + vurgulu b).
static void seritHazirla(const String& a, const String& b, const String& alt, const uint8_t* font, const uint8_t* altFont) {
  TFT_eSprite sp(&tft);
  sp.setColorDepth(8);
  if (!sp.createSprite(320, SERIT_H)) { memset(serit, 0, sizeof serit); return; }
  sp.fillSprite(TFT_BLACK);
  u8f.begin(sp); u8f.setFontMode(1);
  auto yaz = [&](int x, int y, const String& m, uint16_t renk) {
    u8f.setForegroundColor(TFT_BLUE); u8f.drawUTF8(x + 1, y + 1, m.c_str());
    u8f.setForegroundColor(renk); u8f.drawUTF8(x, y, m.c_str());
  };
  yaziTipi(font);
  int w1 = u8f.getUTF8Width(a.c_str()), w2 = u8f.getUTF8Width(b.c_str());
  int x = (320 - w1 - w2) / 2, y = alt.length() ? 14 : 24;
  yaz(x, y, a, TFT_WHITE); if (b.length()) yaz(x + w1, y, b, TFT_RED);
  if (alt.length()) { yaziTipi(altFont); yaz((320 - u8f.getUTF8Width(alt.c_str())) / 2, 29, alt, TFT_WHITE); }
  for (int yy = 0; yy < SERIT_H; yy++) for (int xx = 0; xx < 320; xx++) {
    uint16_t c = sp.readPixel(xx, yy);
    bool kr = c & 0x8000, kg = c & 0x0400, kb = c & 0x0010;   // 8 bitlik tuvalde renkler yuvarlanır, bileşenlere bak
    serit[yy][xx] = (kr && kg) ? 1 : kr ? 2 : kb ? 3 : 0;
  }
  sp.deleteSprite();
  u8f.begin(tft);
}

static void ustKisimCiz(bool tamami) {
  static int sonGun = -1, sonDurum = -1;
  if (!saatHazir()) {
    int durum = WiFi.status() == WL_CONNECTED ? 1 : 0;
    if (tamami || durum != sonDurum) {
      sonDurum = durum; sonGun = -1;
      seritHazirla(durum ? "Saat ayarlanıyor..." : "İnternet bekleniyor...", "", durum ? "" : "Wi-Fi değiştiyse: ekrana basılı tutup fişe tak",
                   u8g2_font_helvR14_te, u8g2_font_helvR08_te);
    }
    return;
  }
  struct tm t = simdi();
  if (tamami || t.tm_mday != sonGun) {
    sonGun = t.tm_mday; sonDurum = -1;
    seritHazirla(String(t.tm_mday) + " " + AYLAR[t.tm_mon] + " " + String(t.tm_year + 1900) + "  ", GUNLER[t.tm_wday], "", u8g2_font_helvR14_te, nullptr);
  }
}

// Saat rakamları gökyüzünün üstüne (beyaz, koyu gölgeli)
static void saatRakamlari(uint16_t golge) {
  if (!saatHazir()) return;
  struct tm t = simdi();
  int rak[4] = {t.tm_hour / 10, t.tm_hour % 10, t.tm_min / 10, t.tm_min % 10};
  int konum[4] = {0, 6, 14, 20};
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < 4; i++)
      for (int y = 0; y < 7; y++) for (int k = 0; k < 5; k++)
        if (RAKAM[rak[i]][y][k] == '1') {
          if (pass == 0) p(golge, SAAT_LX + (konum[i] + k) * 3 + 1, SAAT_LY + y * 3 + 1, 3, 3);
          else p(R(0xffffff), SAAT_LX + (konum[i] + k) * 3, SAAT_LY + y * 3, 3, 3);
        }
  if (t.tm_sec % 2 == 0) { p(golge, SAAT_LX + 37, SAAT_LY + 7, 3, 3); p(golge, SAAT_LX + 37, SAAT_LY + 13, 3, 3);
                           p(R(0xffd75e), SAAT_LX + 36, SAAT_LY + 6, 3, 3); p(R(0xffd75e), SAAT_LX + 36, SAAT_LY + 12, 3, 3); }
}

// ===================== AY, EVRE, HAVA =====================
static float ayEvresi() {
  double gun = (time(nullptr) - 947182440.0) / 86400.0;
  double e = fmod(gun / 29.530588853, 1.0); return (float)(e < 0 ? e + 1 : e);
}
static void ayCiz(int x0, int y0) {
  float ev = ayEvresi(), Rr = 4;
  for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
    float nx = (x + 0.5f - Rr) / Rr, ny = (y + 0.5f - Rr) / Rr;
    if (nx * nx + ny * ny > 1) continue;
    float yg = sqrtf(1 - ny * ny); bool aydinlik;
    if (ev < 0.5f) aydinlik = nx > yg * cosf(2 * PI * ev);
    else aydinlik = nx < yg * cosf(2 * PI * (ev - 0.5f));
    p(aydinlik ? R(0xf4f1d0) : R(0x262b4e), x0 + x, y0 + y);
  }
  if (ev > 0.4f && ev < 0.6f) { p(R(0xd8d3a8), x0 + 2, y0 + 3); p(R(0xd8d3a8), x0 + 5, y0 + 5); }
}

enum EvreAd { GECE, SAFAK, GUNDUZ, AKSAM };
struct Evre { EvreAd ad; uint16_t ust, alt, dag1, dag2, cim, toprak; };
static Evre evre(float h) {
  if (h < 5.5f || h >= 20.5f) return {GECE, R(0x0b1030), R(0x1d2452), R(0x1a1f3d), R(0x121630), R(0x1f3a2c), R(0x2a2320)};
  if (h < 7.5f) return {SAFAK, R(0x3b3f7a), R(0xf29e6d), R(0x5a4a6e), R(0x3d3552), R(0x3f6b3a), R(0x5a3f2e)};
  if (h < 17.5f) return {GUNDUZ, R(0x4aa3df), R(0xa8dcf5), R(0x7d9bb8), R(0x5c7d96), R(0x5fae4b), R(0x7a5234)};
  return {AKSAM, R(0x3a2a5e), R(0xe46a5b), R(0x6b3f5e), R(0x4a2e48), R(0x4a6e3a), R(0x5e3b2b)};
}

// Hava durumu (open-meteo, ücretsiz). Ağ görevi doldurur.
volatile int havaKod = -1;
volatile float havaSicaklik = NAN;
volatile time_t havaZaman = 0;
enum Hava { H_YOK, H_ACIK, H_BULUT, H_KAPALI, H_SIS, H_YAGMUR, H_KAR, H_FIRTINA };
static Hava havaTuru() {
  if (havaKod < 0 || time(nullptr) - havaZaman > 6 * 3600) return H_YOK;
  int k = havaKod;
  if (k == 0 || k == 1) return H_ACIK;
  if (k == 2) return H_BULUT;
  if (k == 3) return H_KAPALI;
  if (k == 45 || k == 48) return H_SIS;
  if ((k >= 51 && k <= 67) || (k >= 80 && k <= 82)) return H_YAGMUR;
  if ((k >= 71 && k <= 77) || k == 85 || k == 86) return H_KAR;
  if (k >= 95) return H_FIRTINA;
  return H_BULUT;
}

// Küçük 3x5 rakamlar (sıcaklık)
const char* KUCUK_KARAKTER = "0123456789-°";
const char* KUCUK[] = {"111101101101111","010110010010111","111001111100111","111001111001111","101101111001001",
  "111100111001111","111100111101111","111001010010010","111101111101111","111101111001111","000000111000000","010101010000000"};
static void kucukYazi(const String& metin, int x, int y) {
  int i = 0;
  for (int k = 0; k < (int)metin.length(); k++) {
    char c = metin[k]; int g = -1;
    if (c >= '0' && c <= '9') g = c - '0'; else if (c == '-') g = 10;
    else if ((uint8_t)c == 0xC2) continue; else if ((uint8_t)c == 0xB0) g = 11;
    if (g >= 0) for (int j = 0; j < 15; j++) if (KUCUK[g][j] == '1') {
      int px = x + i * 4 + (j % 3), py = y + j / 3;
      p(R(0x1b1e26), px + 1, py + 1); p(R(0xffffff), px, py);
    }
    i++;
  }
}

// ===================== KALICI DURUM =====================
struct Mektup { String metin; time_t zaman; };
std::vector<Mektup> mektuplar;
std::vector<float> kakalar, dusenYildizlar;
int yemekGunu = 0, sevgiGunu = 0, sevgiSayisi = 0, dogumGosterildi = 0;
time_t sonSevgi = 0, sonKaka = 0;

static int bugun() { struct tm t = simdi(); return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday; }

static String listeYaz(const std::vector<float>& v) { String s; for (float f : v) { if (s.length()) s += ","; s += String(f, 3); } return s; }
static void listeOku(const String& s, std::vector<float>& v) {
  v.clear(); int bas = 0;
  while (bas < (int)s.length()) { int v2 = s.indexOf(',', bas); if (v2 < 0) v2 = s.length(); v.push_back(s.substring(bas, v2).toFloat()); bas = v2 + 1; }
}
static void kediKaydet() {
  ayar.putInt("yemek", yemekGunu); ayar.putInt("sevgiG", sevgiGunu); ayar.putInt("sevgiS", sevgiSayisi);
  ayar.putLong64("sonSevgi", sonSevgi); ayar.putLong64("sonKaka", sonKaka);
  ayar.putString("kakalar", listeYaz(kakalar));
}
static void yildizKaydet() { ayar.putString("yildizlar", listeYaz(dusenYildizlar)); }
static void mektupKaydet() {
  JsonDocument d; JsonArray a = d.to<JsonArray>();
  for (auto& m : mektuplar) { JsonObject o = a.add<JsonObject>(); o["m"] = m.metin; o["z"] = (long long)m.zaman; }
  String s; serializeJson(d, s); ayar.putString("mektuplar", s);
}
static void durumYukle() {
  yemekGunu = ayar.getInt("yemek", 0); sevgiGunu = ayar.getInt("sevgiG", 0); sevgiSayisi = ayar.getInt("sevgiS", 0);
  sonSevgi = ayar.getLong64("sonSevgi", 0); sonKaka = ayar.getLong64("sonKaka", 0);
  dogumGosterildi = ayar.getInt("dogumG", 0);
  listeOku(ayar.getString("kakalar", ""), kakalar);
  listeOku(ayar.getString("yildizlar", ""), dusenYildizlar);
  JsonDocument d;
  if (!deserializeJson(d, ayar.getString("mektuplar", "[]")))
    for (JsonObject o : d.as<JsonArray>()) mektuplar.push_back({String((const char*)(o["m"] | "")), (time_t)(o["z"] | 0LL)});
}

// ===================== SANAL KEDİ =====================
static uint16_t kediRenk(char ch) {
  switch (ch) {
    case 'b': return R(0xe8954a); case 'd': return R(0xc46a2a); case 'w': return R(0xfff1df);
    case 'e': return R(0x1b1e26); case 'n': return R(0xff8fa3); case 'i': return R(0xffb3c1); case 'k': return R(0xf5f0e6);
    case 'h': return R(0xffffff); case 'c': return R(0xffa3b8);
  }
  return 0;
}
// Kedi yüzü "B · Parlak gözlü" (seçilen): yuvarlak kafa, parıltılı iri gözler, pembe yanaklar
const int KEDI_SATIR = 10;
const char* KEDI_GOVDE[KEDI_SATIR] = {
  "..........b.....b..", ".........bib...bib.", "b........bbbbbbbbb.", "b........bhebbbhebb", ".b.......beebbbeebb",
  ".b......kbcbwnwbcbk", ".b.bbbbbbbbbwwwbbb.", "..bbdbbdbbbbbbbbb..", "..bbbdbbdbbbwwwb...", "..bbbbbbbbbbbbbb..."};
const char* KEDI_BACAK[2][2] = {{"...b.b.....b.b.....", "...w.w.....w.w....."}, {"..b...b...b...b....", "..w...w...w...w...."}};
const char* KEDI_UYUR[6] = {"....b...b.....", "...bbbbbb.....", "..bbkbbkbbbbb.", ".bbbbnbbbdbbbb", "bbbbbbbbbbdbbb", ".bbbbbbbbbbbb."};

static void spriteSatir(const char* sat, int x, int y, bool ayna, bool gozKapali = false) {
  int n = strlen(sat);
  for (int c = 0; c < n; c++) {
    char ch = sat[ayna ? n - 1 - c : c];
    if (gozKapali && (ch == 'e' || ch == 'h')) ch = 'b';   // göz kapalı: üst sıra kürk olur
    if (ch != '.') p(kediRenk(ch), x + c, y);
  }
}

static void balon(int x, int y, bool kalpMi) {
  p(R(0xffffff), x, y, 9, 7); p(R(0xffffff), x + 1, y - 1, 7, 1); p(R(0xffffff), x + 1, y + 7, 7, 1);
  p(R(0xffffff), x + 2, y + 8);
  if (kalpMi) {
    uint16_t k = R(0xe8334a);
    p(k, x + 2, y + 2, 2, 1); p(k, x + 5, y + 2, 2, 1); p(k, x + 2, y + 3, 5, 1); p(k, x + 3, y + 4, 3, 1); p(k, x + 4, y + 5);
  } else {
    uint16_t b = R(0x4fa3d9);
    p(b, x + 2, y + 3, 4, 2); p(b, x + 6, y + 2); p(b, x + 6, y + 5); p(b, x + 7, y + 3, 1, 2); p(R(0x1b1e26), x + 3, y + 3);
  }
}

enum KediHal { K_GEZ, K_MEKTUP, K_YEMEGE, K_YIYOR, K_SUYA, K_ICIYOR, K_SEVILIYOR };
float kediX = 20; int kediYon = 1; KediHal kediHal = K_GEZ; unsigned long kediHalBitis = 0;
struct Parca { float x, y, vx, vy; int o; uint16_t r; };
std::vector<Parca> kalpler, pirilti, patlamalar;

struct Kutu { int x, y, w, h, i; };
const int DOKUNMA_PAYI = 4;   // küçük hedeflere her yönden 4 piksel (ekranda 12 px) pay
static bool icinde(const Kutu& v, int x, int y) {
  const int m = DOKUNMA_PAYI;
  return v.w > 0 && x >= v.x - m && x <= v.x + v.w + m && y >= v.y - m && y <= v.y + v.h + m;
}
Kutu vKap{0}, vKedi{0}, vMektup{0};
std::vector<Kutu> vKakalar, vYildizlar;

static bool acMi() { return yemekGunu != bugun(); }
static int sevgiSay() { return sevgiGunu == bugun() ? sevgiSayisi : 0; }
static bool ilgiIstiyorMu() { return sevgiSay() < 3 && time(nullptr) - sonSevgi > 2.5 * 3600; }

// ===================== KEÇİ MİSAFİR =====================
// Beyaz keçi (arkadaşı) günde 2-3 kez kediye uğrar; doğum gününde mutlaka gelir, şapkasıyla.
const char* KECI[9] = {
  "............h.h.", "...........h.h..", "..........pwwww.", "...........wwew.", "..w........wwwwn",
  ".wwwwwwwwwwwwww.", ".wwwwwwwwwwww.g.", ".wswwwwwwwwsw.g.", ".wwwwwwwwwwww..."};
const char* KECI_BACAK[2][2] = {{"..w.w.....w.w...", "..k.k.....k.k..."}, {".w...w...w...w..", ".k...k...k...k.."}};
static uint16_t keciRenk(char c) {
  switch (c) {
    case 'w': return R(0xfafafa); case 's': return R(0xdcdcdc); case 'h': return R(0xb8a080); case 'p': return R(0xffb3c1);
    case 'e': return R(0x1b1e26); case 'n': return R(0xff8fa3); case 'g': return R(0xcfcfcf); case 'k': return R(0x5a4a40);
  }
  return 0;
}
enum KeciHal { KC_YOK, KC_GELIYOR, KC_DURUYOR, KC_GIDIYOR };
KeciHal keciHal = KC_YOK;
float keciX = 0; unsigned long keciBitis = 0; bool keciSapka = false;
int keciGunu = 0, keciSayisi = 0;
Kutu vKeci{0};
volatile bool keciIstendi = false;

static void keciCagir(bool sapka) {
  if (keciHal != KC_YOK) return;
  keciHal = KC_GELIYOR; keciX = FW + 2; keciSapka = sapka;
  if (keciGunu != bugun()) { keciGunu = bugun(); keciSayisi = 0; }
  keciSayisi++; ayar.putInt("keciG", keciGunu); ayar.putInt("keciS", keciSayisi);
}

// Dakikada bir: 09:00-21:59 arası günde 2-3 ziyaret olacak şekilde rastgele
static void keciZamanla(bool dogumGunu) {
  static int sonDakika = -1;
  if (!saatHazir()) return;
  struct tm t = simdi();
  if (t.tm_min == sonDakika) return;
  sonDakika = t.tm_min;
  if (keciGunu != bugun()) { keciGunu = bugun(); keciSayisi = 0; }
  if (t.tm_hour < 9 || t.tm_hour > 21) return;
  int hedef = dogumGunu ? 4 : (rastgele(bugun()) < 0.5f ? 2 : 3);
  if (keciSayisi >= hedef) return;
  if (dogumGunu && keciSayisi == 0) { keciCagir(true); return; }
  int kalanDakika = (21 - t.tm_hour) * 60 + (60 - t.tm_min);
  if (rastgeleF() < (float)(hedef - keciSayisi) / max(30, kalanDakika)) keciCagir(dogumGunu);
}

static void keciCiz(int zemin, int kediGx) {
  vKeci = {0, 0, 0, 0, 0};
  if (keciIstendi) { keciIstendi = false; keciCagir(false); }
  if (keciHal == KC_YOK) return;
  float hedef = min((float)EV_X - 6, max(30.0f, (float)kediGx + 22));
  if (keciHal == KC_GELIYOR) { keciX -= 0.5f; if (keciX <= hedef) { keciX = hedef; keciHal = KC_DURUYOR; keciBitis = millis() + 30000; } }
  else if (keciHal == KC_DURUYOR) {
    if (millis() > keciBitis) keciHal = KC_GIDIYOR;
    if (kare % 24 == 0) kalpler.push_back({(float)lroundf(keciX - 4 + rastgeleF() * 4), (float)zemin - 16, 0, 0, 18, 0});
  } else if (keciHal == KC_GIDIYOR) { keciX += 0.5f; if (keciX > FW + 2) { keciHal = KC_YOK; return; } }
  int x = lroundf(keciX), y = zemin - 11;
  bool yuruyor = keciHal != KC_DURUYOR;
  bool sagaBakar = keciHal == KC_GIDIYOR;     // gelirken sola (kediye) bakar
  for (int r = 0; r < 9; r++) {
    const char* sat = KECI[r]; int n = strlen(sat);
    for (int c = 0; c < n; c++) { char ch = sat[sagaBakar ? c : n - 1 - c]; if (ch != '.') p(keciRenk(ch), x + c, y + r); }
  }
  int b = yuruyor ? (kare / 2) % 2 : 0;
  for (int r = 0; r < 2; r++) {
    const char* sat = KECI_BACAK[b][r]; int n = strlen(sat);
    for (int c = 0; c < n; c++) { char ch = sat[sagaBakar ? c : n - 1 - c]; if (ch != '.') p(keciRenk(ch), x + c, y + 9 + r); }
  }
  if (keciSapka) {   // doğum günü şapkası
    int hx = sagaBakar ? x + 12 : x + 2;
    p(R(0xff7eb6), hx, y - 1, 3, 1); p(R(0xff7eb6), hx + 1, y - 3, 1, 2); p(R(0xffd75e), hx + 1, y - 4);
  }
  vKeci = {x - 2, y - 4, 20, 16, 0};
}

static void sanalKedi(const Evre& e, Hava hv, int zemin, int ag, int ev) {
  time_t simdiT = time(nullptr);
  unsigned long ms = millis();
  if (sonKaka == 0) { sonKaka = simdiT; kediKaydet(); }
  while (saatHazir() && simdiT - sonKaka > 4 * 3600) {
    sonKaka += 4 * 3600;
    if (kakalar.size() < 4) kakalar.push_back(0.1f + rastgeleF() * 0.75f);
    kediKaydet();
  }
  int solSinir = 4, sagSinir = EV_X - 20;

  // Mama kabı
  int kx0 = ag + 21, ky0 = zemin - 3;
  p(R(0x2f7fb5), kx0, ky0, 7, 1); p(R(0x4fc3f7), kx0, ky0 + 1, 7, 2);
  if (!acMi()) { p(R(0xa0522d), kx0 + 1, ky0 - 1, 5, 1); p(R(0xc97b4a), kx0 + 2, ky0 - 1); p(R(0xc97b4a), kx0 + 4, ky0 - 1); }
  vKap = {kx0 - 3, ky0 - 5, 13, 11, 0};
  // Su kabı
  int sx0 = kx0 + 10, sy0 = zemin - 3;
  p(R(0x8a94a6), sx0, sy0, 7, 1); p(R(0xc7cfdb), sx0, sy0 + 1, 7, 2);
  p(R(0x5ab4f0), sx0 + 1, sy0, 5, 1);
  p(R(0xd8f1ff), sx0 + 1 + (kare / 6) % 5, sy0);

  // Kakalar
  vKakalar.clear();
  for (size_t i = 0; i < kakalar.size(); i++) {
    int x = (int)lroundf(solSinir + kakalar[i] * (sagSinir - solSinir)), y = zemin - 3;
    p(R(0x6b3f1f), x + 1, y, 2, 1); p(R(0x6b3f1f), x, y + 1, 4, 1); p(R(0x6b3f1f), x - 1, y + 2, 6, 1); p(R(0x8b5a2b), x + 1, y + 1);
    if ((kare + i * 5) % 16 < 8) { p(R(0x9aa3ad), x, y - 2); p(R(0x9aa3ad), x + 3, y - 3); }
    else { p(R(0x9aa3ad), x + 1, y - 3); p(R(0x9aa3ad), x + 2, y - 2); }
    vKakalar.push_back({x - 4, y - 5, 12, 11, (int)i});
  }

  bool uyku = e.ad == GECE || hv == H_YAGMUR || hv == H_FIRTINA || hv == H_KAR;
  if (kediHal != K_GEZ && kediHal != K_MEKTUP && kediHal != K_YIYOR && kediHal != K_YEMEGE && kediHal != K_SUYA && ms > kediHalBitis) kediHal = K_GEZ;
  if (!mektuplar.empty() && kediHal == K_GEZ) kediHal = K_MEKTUP;
  if (mektuplar.empty() && kediHal == K_MEKTUP) kediHal = K_GEZ;
  int gx, gy, w, h, mektupHedef = (int)lroundf(W * 0.42f);
  if (kediHal == K_MEKTUP) {
    if (fabsf(kediX - mektupHedef) > 1) { kediYon = mektupHedef > kediX ? 1 : -1; kediX += kediYon * 0.8f; }
    else { kediX = mektupHedef; kediYon = 1; }
  }
  if (kediHal == K_YEMEGE) {
    int hedef = kx0 - 12;
    kediYon = hedef > kediX ? 1 : -1; kediX += kediYon * 1.5f;
    if (fabsf(kediX - hedef) < 2) { kediX = hedef; kediYon = 1; kediHal = K_YIYOR; kediHalBitis = ms + 7000; }
  }
  if (kediHal == K_YIYOR && ms > kediHalBitis) { kediHal = K_SUYA; kediHalBitis = ms + 20000; }
  if (kediHal == K_SUYA) {
    int sHedef = sx0 - 12;
    kediYon = sHedef > kediX ? 1 : -1; kediX += kediYon * 0.6f;
    if (fabsf(kediX - sHedef) < 1) { kediX = sHedef; kediYon = 1; kediHal = K_ICIYOR; kediHalBitis = ms + 5000; }
  }
  int uykuYeri = ev - 18;
  if (uyku && kediHal == K_GEZ && fabsf(kediX - uykuYeri) > 1) {
    kediYon = uykuYeri > kediX ? 1 : -1; kediX += kediYon * 0.6f;
    if (fabsf(kediX - uykuYeri) <= 1) kediX = uykuYeri;
  }
  if (uyku && kediHal == K_GEZ && kediX == uykuYeri) {
    gx = (int)lroundf(kediX) + 2; gy = zemin - 6; w = 14; h = 6;
    for (int r = 0; r < 6; r++) spriteSatir(KEDI_UYUR[r], gx, gy + r, false);
    int z = (kare / 8) % 3;
    p(R(0xffffff), gx + 11 + z, gy - 3 - z * 2, 2, 1); p(R(0xffffff), gx + 12 + z, gy - 2 - z * 2); p(R(0xffffff), gx + 11 + z, gy - 1 - z * 2, 2, 1);
  } else {
    if (kediHal == K_GEZ && !uyku) {
      kediX += kediYon * 0.5f;
      if (kediX > sagSinir) kediYon = -1;
      if (kediX < solSinir) kediYon = 1;
    }
    gx = (int)lroundf(kediX); w = 19; h = KEDI_SATIR + 2; gy = zemin - h;
    bool duruyor = kediHal == K_YIYOR || kediHal == K_ICIYOR || kediHal == K_SEVILIYOR || (kediHal == K_MEKTUP && kediX == mektupHedef);
    int bacak = duruyor ? 0 : (kare / 2) % 2;
    bool gozKapali = kediHal == K_SEVILIYOR || (kediHal == K_YIYOR && kare % 4 < 2);
    bool ayna = kediYon < 0;
    for (int r = 0; r < KEDI_SATIR; r++) spriteSatir(KEDI_GOVDE[r], gx, gy + r, ayna, r == 3 && gozKapali);
    for (int r = 0; r < 2; r++) spriteSatir(KEDI_BACAK[bacak][r], gx, gy + KEDI_SATIR + r, ayna);
    if (kediHal == K_YIYOR && kare % 6 == 0) pirilti.push_back({(float)gx + 18, (float)gy + 8, 0, 0, 4, 0});
    if (kediHal == K_ICIYOR && kare % 4 == 0) p(R(0x9fdcff), gx + 19, gy + 10);
  }
  vKedi = {gx - 3, gy - 4, w + 6, h + 7, 0};

  // Ağzındaki zarf
  vMektup = {0, 0, 0, 0, 0};
  if (kediHal == K_MEKTUP) {
    bool vardi = kediX == mektupHedef;
    int zx = kediYon < 0 ? gx - 5 : gx + 14, zy = gy + 6 + (!vardi && kare % 4 < 2 ? 1 : 0);
    if (vardi && kare % 12 < 6) p(R(0xffd75e), zx - 1, zy - 1, 11, 8);
    p(R(0x7a5a3a), zx, zy, 9, 6); p(R(0xf6e7c8), zx + 1, zy + 1, 7, 4);
    uint16_t c = R(0xc9a46a);
    p(c, zx + 1, zy + 1); p(c, zx + 2, zy + 2); p(c, zx + 3, zy + 3); p(c, zx + 7, zy + 1); p(c, zx + 6, zy + 2); p(c, zx + 5, zy + 3);
    p(R(0xe8334a), zx + 4, zy + 3);
    if (vardi && kare % 10 == 0) pirilti.push_back({(float)zx + (int)(rastgeleF() * 9), (float)zy - 2, 0, 0, 5, 0});
    if (mektuplar.size() > 1) kucukYazi(String(min(9, (int)mektuplar.size())), zx + 10, zy - 4);
    vMektup = {zx - 4, zy - 4, 17, 14, 0};
  }

  // İstek balonu
  bool ac = acMi(), ilgi = ilgiIstiyorMu();
  if ((ac || ilgi) && kediHal == K_GEZ && mektuplar.empty()) {
    bool kalpMi = ac && ilgi ? ((kare / 16) % 2 == 1) : ilgi;
    int bx = gx + (w > 14 ? (kediYon < 0 ? 0 : 9) : 6), by = gy - 11 + (kare % 16 < 8 ? 0 : 1);
    balon(bx, max(1, by), kalpMi);
  }

  keciCiz(zemin, gx);

  // Uçuşan kalpler ve pırıltılar
  for (auto it = kalpler.begin(); it != kalpler.end();) { if (it->o-- <= 0) it = kalpler.erase(it); else ++it; }
  for (auto& k : kalpler) {
    int y = (int)lroundf(k.y - (20 - k.o) * 0.5f); uint16_t c = R(0xe8334a);
    p(c, k.x, y); p(c, k.x + 2, y); p(c, k.x, y + 1, 3, 1); p(c, k.x + 1, y + 2);
  }
  for (auto it = pirilti.begin(); it != pirilti.end();) { if (it->o-- <= 0) it = pirilti.erase(it); else ++it; }
  for (auto& k : pirilti) {
    p(R(0xfff3a0), k.x, k.y);
    if (k.o > 1) { uint16_t c = R(0xffd75e); p(c, k.x - 1, k.y); p(c, k.x + 1, k.y); p(c, k.x, k.y - 1); p(c, k.x, k.y + 1); }
  }
}

// ===================== YILDIZ KAYMASI =====================
struct Kayma { bool var; uint32_t bas; float x, y; int yon; bool dus; };
Kayma kayma = {false};
unsigned long sonrakiKayma = 20000;

static void dusenYildizCiz(int zemin) {
  vYildizlar.clear();
  for (size_t i = 0; i < dusenYildizlar.size(); i++) {
    int x = (int)lroundf(dusenYildizlar[i] * W), y = zemin - 5; bool par = (kare + i * 3) % 12 < 6;
    uint16_t a = R(0xffd75e), b = R(0xfff3b0);
    p(par ? b : a, x + 2, y); p(a, x, y + 2, 5, 1); p(a, x + 1, y + 1, 3, 3);
    p(a, x + 1, y + 4); p(a, x + 3, y + 4); p(b, x + 2, y + 2);
    if (par) { uint16_t c = R(0xfff8d6); p(c, x + 2, y - 2); p(c, x - 2, y + 2); p(c, x + 6, y + 2); }
    vYildizlar.push_back({x - 4, y - 5, 13, 12, (int)i});
  }
  for (auto it = patlamalar.begin(); it != patlamalar.end();) { if (it->o-- <= 0) it = patlamalar.erase(it); else ++it; }
  for (auto& k : patlamalar) { k.x += k.vx; k.y += k.vy; k.vy += 0.15f; p(k.r, k.x, k.y); }
}
static void yildizPatlat(int i) {
  float x = dusenYildizlar[i] * W, y = H - 12;
  uint16_t renk[] = {R(0xffd75e), R(0xfff3b0), R(0xff8fa3), R(0x8ad8ff), R(0xb28dff), R(0xffffff)};
  for (int j = 0; j < 28; j++) {
    float a = rastgeleF() * PI * 2, h = 0.6f + rastgeleF() * 1.6f;
    patlamalar.push_back({x + 2, y + 2, cosf(a) * h, sinf(a) * h - 1, 10 + (int)(rastgeleF() * 8), renk[j % 6]});
  }
  dusenYildizlar.erase(dusenYildizlar.begin() + i); yildizKaydet();
}
static void yildizKaymasi(const Evre& e, bool kapali, int zemin) {
  bool gece = e.ad == GECE || e.ad == AKSAM;
  if (!kayma.var && gece && !kapali && millis() >= sonrakiKayma) {
    kayma = {true, kare, (float)floorf(W * (0.3f + rastgeleF() * 0.45f)), 1 + floorf(rastgeleF() * zemin * 0.25f), rastgeleF() < 0.5f ? -1 : 1, rastgeleF() < 0.4f};
    if (kayma.dus) kayma.x = floorf(W * (0.15f + rastgeleF() * 0.7f));
    sonrakiKayma = millis() + (unsigned long)((8 + rastgeleF() * 4) * 60 * 1000);
  }
  if (!kayma.var) return;
  int t = kare - kayma.bas;
  float hx = kayma.x - kayma.yon * t * (kayma.dus ? 1 : 2), hy = kayma.y + t * (kayma.dus ? 1.5f : 1);
  if (kayma.dus && (hy >= zemin - 3 || hx < 3 || hx > W - 6)) {
    float fx = max(3.0f, min((float)W - 6, hx)) / W;
    if (dusenYildizlar.size() < 6) { dusenYildizlar.push_back(fx); yildizKaydet(); }
    for (int j = 0; j < 6; j++) pirilti.push_back({fx * W - 2 + rastgeleF() * 6, zemin - 6 + rastgeleF() * 4, 0, 0, 5, 0});
    kayma.var = false; return;
  }
  if (!kayma.dus && t > 16) { kayma.var = false; return; }
  uint16_t iz[] = {R(0xffffff), R(0xe6ecff), R(0xb7c0ff), R(0x8a8ff0), R(0x5a5fb0)};
  for (int i = 4; i >= 0; i--) p(iz[i], hx + kayma.yon * i * 2, hy - i, 2, 1);
  p(R(0xffffff), hx, hy - 1); p(R(0xffffff), hx, hy + 1);
}

// ===================== SAKURA AĞACI =====================
const int8_t TACLAR[9][3] = {{-9, -21, 5}, {-3, -25, 6}, {5, -24, 6}, {12, -20, 5}, {-13, -16, 4}, {16, -15, 4}, {1, -19, 5}, {-6, -14, 3}, {9, -14, 3}};
struct Yaprak { float x, y, vx, f; uint16_t r; };
std::vector<Yaprak> yapraklar;

static void dal(uint16_t c, int x0, int y0, float dx, float dy, int n) { for (int i = 0; i < n; i++) p(c, x0 + lroundf(dx * i), y0 + lroundf(dy * i), 2, 1); }

static void sakuraCiz(const Evre& e, int zemin) {
  // Ağaç büyütüldü (24.12): taç saatin sol alt köşesine azıcık değer
  const float S = 1.75f;
  bool gece = e.ad == GECE || e.ad == AKSAM;
  const int AG = AGAC_X;
  uint16_t gov = gece ? R(0x3a2418) : R(0x5a3424), gov2 = gece ? R(0x2a1a12) : R(0x432618);
  int govH = lroundf(14 * S);
  for (int y = 0; y < govH; y++) { int x = AG - 1 + lroundf(sinf(y * 0.22f) * 1.2f); p(gov, x, zemin - 1 - y, 4, 1); p(gov2, x, zemin - 1 - y); }
  p(gov, AG - 3, zemin - 1, 8, 1); p(gov, AG - 2, zemin - 2, 6, 1); p(gov2, AG - 4, zemin - 1);
  auto dalS = [&](float x0, float y0, float dx, float dy, int n) { for (int i = 0; i < lroundf(n * S); i++) p(gov, AG + lroundf(x0 * S + dx * i), zemin - lroundf(y0 * S) + lroundf(dy * i), 2, 2); };
  dalS(0, 12, -1, -0.6f, 9); dalS(1, 13, 1, -0.55f, 10); dalS(0.5f, 14, 0.2f, -1, 8);
  dalS(-5, 15, -1.2f, 0.2f, 6); dalS(8, 17, 1.2f, 0.35f, 6);
  uint16_t c1 = gece ? R(0x8a4a6e) : R(0xf7a8c8), c2 = gece ? R(0xa85a85) : R(0xffc6dc), c3 = gece ? R(0x6a3555) : R(0xe07aa6), c4 = gece ? R(0xc78aa8) : R(0xfff0f6);
  for (int i = 0; i < 9; i++) {
    int cx = AG + lroundf(TACLAR[i][0] * S), cy = zemin + lroundf(TACLAR[i][1] * S), r = lroundf(TACLAR[i][2] * S);
    for (int y = -r; y <= r; y++) for (int x = -r - 1; x <= r + 1; x++) {
      float d = (float)(x * x) / ((r + 1) * (r + 1)) + (float)(y * y) / (r * r);
      if (d > 1) continue;
      float n = rastgele(i * 97 + x * 13 + y * 7 + 500);
      if (d > 0.8f && n < 0.45f) continue;
      p(y > r * 0.3f ? (n < 0.5f ? c3 : c1) : (n < 0.3f ? c2 : c1), cx + x, cy + y);
    }
    p(c4, cx - 2, cy - r + 2); p(c4, cx - 1, cy - r + 2); if (r > 6) { p(c4, cx + 3, cy - r + 3); p(c4, cx + 3, cy - r + 4); }
  }
  for (int i = 0; i < 20; i++) p(i % 3 ? c1 : c2, AG - 22 + (int)(rastgele(i + 40) * 60), zemin + (i % 2));   // yerde biriken yapraklar
  // süzülerek düşen yapraklar
  if (yapraklar.size() < 12 && rastgeleF() < 0.22f) {
    int t = (int)(rastgeleF() * 9) % 9;
    uint16_t renk[] = {R(0xf7a8c8), R(0xffc6dc), R(0xffe0ec)};
    yapraklar.push_back({AG + TACLAR[t][0] * S + (rastgeleF() * 2 - 1) * TACLAR[t][2] * S, zemin + TACLAR[t][1] * S + rastgeleF() * TACLAR[t][2] * S,
                         0.15f + rastgeleF() * 0.25f, rastgeleF() * 6, renk[(int)(rastgeleF() * 3) % 3]});
  }
  for (int i = (int)yapraklar.size() - 1; i >= 0; i--) {
    Yaprak& y = yapraklar[i];
    y.y += 0.22f; y.x += y.vx + sinf((kare + y.f * 10) / 6) * 0.25f;
    if (y.y >= zemin || y.x > W) { yapraklar.erase(yapraklar.begin() + i); continue; }
    p(gece ? c1 : y.r, y.x, y.y);
    if ((int)((kare + y.f * 10) / 5) % 2 == 0) p(gece ? c1 : y.r, y.x + 1, y.y);
  }
}

// ===================== TEK KATLI KULÜBE =====================
struct Pencere { int8_t dx, dy; const char* const* m; uint8_t h, w; };
const char* const KEMER[] = {"01110", "11111", "11111", "11111", "11111"};
const char* const YUVARLAK[] = {"0110", "1111", "1111", "0110"};
const char* const KUCUK_P[] = {"0110", "1111", "1111", "1111"};
const Pencere PENCERELER[3] = {{10, -19, YUVARLAK, 4, 4}, {2, -10, KEMER, 5, 5}, {17, -9, KUCUK_P, 4, 4}};
bool pencereIsik[3] = {false, true, false};
struct Golge { bool var; int i; float x, v; } golge = {false};

static bool camMi(const Pencere& w, int x, int y) { return y >= 0 && y < w.h && x >= 0 && x < w.w && w.m[y][x] == '1'; }

static void evCiz(const Evre& e, int zemin) {
  bool gece = e.ad == GECE, aksam = e.ad == AKSAM;
  const int EV = EV_X;
  // pencere ışıkları: arada bir biri yanar ya da söner, ışıklı pencerenin önünden karartı geçer
  if (kare % 40 == 0) pencereIsik[(int)(rastgeleF() * 3) % 3] = rastgeleF() < (gece || aksam ? 0.75f : 0.45f);
  if (!golge.var && rastgeleF() < 0.02f) {
    int adaylar[3], n = 0;
    for (int i = 0; i < 3; i++) if (pencereIsik[i]) adaylar[n++] = i;
    if (n) golge = {true, adaylar[(int)(rastgeleF() * n) % n], -3, 0.25f + rastgeleF() * 0.15f};
  }
  if (golge.var) { golge.x += golge.v; if (golge.x > 6) golge.var = false; }

  uint16_t duvar = gece ? R(0x9a7f78) : R(0xf8dcc8), duvarG = gece ? R(0x7d6560) : R(0xe8c3aa), ahsap = gece ? R(0x4a3026) : R(0x8a5a3c);
  uint16_t cati = gece ? R(0x7a3a44) : R(0xd0687a), catiK = gece ? R(0x5a2832) : R(0xa84a5e), catiA = gece ? R(0x9a5260) : R(0xe88a9a);
  p(duvar, EV, zemin - 12, 24, 12);
  for (int y = zemin - 12; y < zemin; y++) if (y % 4 == 0) for (int x = EV + 1; x < EV + 23; x += 6) p(duvarG, x + (y % 8 ? 3 : 0), y, 2, 1);
  p(ahsap, EV, zemin - 12, 1, 12); p(ahsap, EV + 23, zemin - 12, 1, 12);
  for (int r = 0; r < 12; r++) {
    int w = 30 - r * 2 - (r > 8 ? r - 8 : 0), x = EV - 3 + r + (r > 8 ? (r - 8) / 2 : 0);
    if (w <= 0) continue;
    p(r % 2 ? catiK : cati, x, zemin - 13 - r, w, 1);
    if (r % 2 == 0) for (int k = x + (r % 4 ? 1 : 2); k < x + w - 1; k += 3) p(catiA, k, zemin - 13 - r);
  }
  p(catiK, EV - 3, zemin - 12, 30, 1);
  p(gece ? R(0x5a4a4a) : R(0x9a7060), EV + 18, zemin - 25, 3, 7); p(gece ? R(0x3a2e2e) : R(0x6a4a40), EV + 17, zemin - 26, 5, 1);
  for (int i = 0; i < 3; i++) {
    float t = fmodf(kare / 3.0f + i * 8, 24);
    p(gece ? R(0x8a8aa0) : R(0xf0eaea), EV + 19 + lroundf(sinf(t / 4) * 1.5f + t / 6), zemin - 28 - (int)(t / 2));
  }
  for (int i = 0; i < 3; i++) {
    const Pencere& w = PENCERELER[i];
    int px = EV + w.dx, py = zemin + w.dy;
    bool acik = pencereIsik[i];
    uint16_t cam = acik ? R(0xffcf6e) : (gece ? R(0x24305e) : R(0x9fd2ee));
    uint16_t cerceve = gece ? R(0xf0e0d0) : R(0xffffff);
    for (int y = -1; y <= w.h; y++) for (int x = -1; x <= w.w; x++)
      if (!camMi(w, x, y) && (camMi(w, x + 1, y) || camMi(w, x - 1, y) || camMi(w, x, y + 1) || camMi(w, x, y - 1))) p(cerceve, px + x, py + y);
    for (int y = 0; y < w.h; y++) for (int x = 0; x < w.w; x++) if (camMi(w, x, y)) {
      uint16_t c = cam;
      if (acik && (x == 0 || x == w.w - 1) && y > 0 && i > 0) c = R(0xf28aa8);   // pembe perde
      if (!acik && !gece && x == 1 && y == 1) c = R(0xe0f4ff);
      p(c, px + x, py + y);
    }
    if (acik) p(R(0xfff0b8), px + w.w / 2, py + 1);
    if (golge.var && golge.i == i) {
      int gx = lroundf(golge.x);
      for (int dx = 0; dx < 2; dx++) for (int y = 1; y < w.h; y++) if (camMi(w, gx + dx, y) && !(dx == 0 && y == 1)) p(R(0x5a3a46), px + gx + dx, py + y);
    }
  }
  p(ahsap, EV + 1, zemin - 4, 7, 2);
  const uint32_t cicek[4] = {0xff6f91, 0xffd75e, 0xff8fc4, 0xffffff};
  for (int i = 0; i < 4; i++) { p(R(0x4f9a4a), EV + 1 + i * 2, zemin - 5); p(R(cicek[i]), EV + 1 + i * 2, zemin - 6); }
  uint16_t kapi = gece ? R(0x3e5a48) : R(0x6aa07e);
  p(kapi, EV + 10, zemin - 8, 5, 8); p(kapi, EV + 11, zemin - 9, 3, 1);
  p(gece ? R(0x2e4436) : R(0x528a66), EV + 12, zemin - 7, 1, 7); p(R(0xffd75e), EV + 13, zemin - 4);
  p(gece ? R(0xc8b8a8) : R(0xb89a88), EV + 9, zemin, 7, 1);
  bool fener = gece || aksam;
  p(R(0x3a2a26), EV + 15, zemin - 9, 2, 1); p(fener ? R(0xffd75e) : R(0xcfc2b0), EV + 15, zemin - 8, 2, 2);
  if (fener && kare % 20 < 17) p(R(0xfff3b0), EV + 15, zemin - 8);
  uint16_t cali = gece ? R(0x2e5a3a) : R(0x5fae5b);
  p(cali, EV - 3, zemin - 3, 4, 3); p(gece ? R(0x3e6e4a) : R(0x7cc96f), EV - 2, zemin - 4, 2, 1);
  p(R(0xff8fc4), EV - 2, zemin - 3); p(R(0xffd75e), EV, zemin - 2);
  p(cali, EV + 22, zemin - 3, 4, 3); p(R(0xff6f91), EV + 23, zemin - 3);
}

// Sahnede sağ üstte küçük # simgesi (arkadaşı buradan oyun başlatır)
Kutu vOyun{0};
bool oyunBildirim = false;   // oyun ekranı kapalıyken koç oynadı: # köşesinde kırmızı nokta
static void oyunSimgesi() {
  int x = W - 12, y = 1; uint16_t c = R(0xff7eb6);
  p(c, x + 2, y, 1, 7); p(c, x + 4, y, 1, 7); p(c, x, y + 2, 7, 1); p(c, x, y + 4, 7, 1);
  if (oyunBildirim) p(R(0xe8334a), x + 7, y - 1, 3, 3);   // kırmızı bildirim noktası
  vOyun = {x - 4, 0, W - x + 4, 12, 0};   // köşeye kadar geniş dokunma alanı
}

// ===================== MANZARA =====================
static void sahneCiz() {
  kare++;
  W = FW; H = FH;
  struct tm s = simdi();
  float h = s.tm_hour + s.tm_min / 60.0f;
  Evre e = evre(h);
  int zemin = H - 7;

  for (int y = 0; y < zemin; y++) {
    float t = (float)y / zemin;
    p(t < 0.4f ? e.ust : e.alt, 0, y, W, 1);
    if (t >= 0.4f && t <= 0.6f) for (int d = (y % 2); d < W; d += 2) p(e.ust, d, y);
  }
  Hava hv = havaTuru();
  bool kapali = hv == H_KAPALI || hv == H_YAGMUR || hv == H_KAR || hv == H_FIRTINA || hv == H_SIS;
  if (kapali) pSaydam(e.ad == GECE ? R(0x202436) : R(0x7d8794), 0.45f, 0, 0, W, zemin);

  if ((e.ad == GECE || e.ad == AKSAM) && !kapali) {
    for (int i = 0; i < 40; i++) {
      int yx = (int)floorf(rastgele(i) * W), yy = (int)floorf(rastgele(i + 99) * zemin * 0.5f);
      bool parla = (kare + i * 7) % 40 < 3;
      p(parla ? R(0xffffff) : R(0x9aa3d6), yx, yy);
      if (parla) { uint16_t c = R(0x9aa3d6); p(c, yx - 1, yy); p(c, yx + 1, yy); p(c, yx, yy - 1); p(c, yx, yy + 1); }
    }
  }
  yildizKaymasi(e, kapali, zemin);

  float gunesT = (h - 6) / 13;
  if (!kapali) {
    if (gunesT >= 0 && gunesT <= 1) {
      int gx = (int)lroundf(4 + gunesT * (W - 12)), gy = (int)lroundf(zemin - 8 - sinf(PI * gunesT) * 30);
      p(R(0xffd75e), gx + 1, gy, 4, 6); p(R(0xffd75e), gx, gy + 1, 6, 4); p(R(0xfff3b0), gx + 1, gy + 1, 2, 2);
    } else {
      float ayT = fmodf(h + 24 - 19, 24) / 11;
      float m = min(1.0f, ayT);
      int ax = (int)lroundf(4 + m * (W - 12)), ay = (int)lroundf(zemin - 8 - sinf(PI * m) * 30);
      ayCiz(ax - 1, ay - 1);
    }
  }

  int bulutSay = hv == H_ACIK ? 1 : hv == H_BULUT ? 5 : kapali ? 7 : 3;
  if (e.ad != GECE || hv == H_BULUT || kapali) {
    for (int b = 0; b < bulutSay; b++) {
      int bx = (int)lroundf(fmodf(kare * (0.15f + (b % 3) * 0.05f) + b * 37, W + 30)) - 15, by = 24 + (b * 5) % 16;
      uint16_t bulut = kapali ? (e.ad == GECE ? R(0x3a3f55) : R(0xa3abb5)) : e.ad == GECE ? R(0x4a5070) : e.ad == GUNDUZ ? R(0xffffff) : R(0xf6c3a8);
      p(bulut, bx, by + 2, 14, 3); p(bulut, bx + 3, by, 6, 3); p(bulut, bx + 8, by + 1, 4, 2);
    }
  }


  for (int dx = 0; dx < W; dx++) {
    int d1 = (int)lroundf(14 + sinf(dx * 0.11f) * 5 + sinf(dx * 0.037f + 1) * 4);
    p(e.dag1, dx, zemin - d1, 1, d1);
    int d2 = (int)lroundf(6 + sinf(dx * 0.07f + 2) * 3 + sinf(dx * 0.19f) * 1.5f);
    p(e.dag2, dx, zemin - d2, 1, d2);
  }
  p(e.cim, 0, zemin, W, 2);
  p(e.toprak, 0, zemin + 2, W, H - zemin - 2);
  for (int tx = 0; tx < W; tx += 5) p(e.cim, tx + (tx % 3), zemin + 2);

  int ag = AGAC_X;
  sakuraCiz(e, zemin);
  int ev = EV_X;
  evCiz(e, zemin);

  // Saat doğrudan gökyüzüne; ağaç köşesine değerse rakamlar üstte kalır
  uint16_t golge = rgb565(r8(e.ust) * 0.4f, g8(e.ust) * 0.4f, b8(e.ust) * 0.45f);
  saatRakamlari(golge);
  seritRenk[1] = R(0xffffff); seritRenk[2] = R(0xffd75e); seritRenk[3] = golge;

  dusenYildizCiz(zemin);
  sanalKedi(e, hv, zemin, ag, ev);

  if (hv == H_YAGMUR || hv == H_FIRTINA) {
    for (int ri = 0; ri < W * 0.6f; ri++) {
      int ryy = (int)fmodf(rastgele(ri + 300) * H + kare * 2.5f, zemin + 2);
      int rxx = (int)fmodf(rastgele(ri + 500) * W - ryy * 0.3f + W, W);
      p(R(0x9cc7f0), rxx, ryy, 1, 2);
    }
    if (hv == H_FIRTINA && kare % 70 < 2) pSaydam(R(0xffffff), 0.6f, 0, 0, W, H);
  } else if (hv == H_KAR) {
    for (int si = 0; si < W * 0.4f; si++) {
      int syy = (int)fmodf(rastgele(si + 700) * H + kare * 0.6f, zemin);
      int sxx = (int)fmodf(rastgele(si + 900) * W + sinf((kare + si * 9) / 10.0f) * 2 + W, W);
      p(R(0xffffff), sxx, syy);
    }
  } else if (hv == H_SIS) {
    for (int fb2 = 0; fb2 < 4; fb2++) pSaydam(R(0xd8dde3), 0.35f, 0, zemin - 4 - fb2 * 7 + (int)lroundf(sinf((kare + fb2 * 30) / 25.0f)), W, 3);
  }
  if (!isnan(havaSicaklik) && havaTuru() != H_YOK) kucukYazi(String((int)lroundf(havaSicaklik)) + "°", 2, 2);
  // Wi-Fi yoksa sağ üstte küçük kırmızı nokta
  oyunSimgesi();
  if (WiFi.status() != WL_CONNECTED) p(R(0xe0685a), W - 3, 1, 2, 2);
}

// ===================== KAPLAMALAR (kalp, kelebek, piksel yazı, mektup) =====================
enum Kaplama { KP_YOK, KP_KALP, KP_KELEBEK, KP_YAZI, KP_MEKTUP, KP_OYUN };
Kaplama kaplama = KP_YOK;
uint32_t kpKare = 0;
unsigned long kpBaslangic = 0;
const uint16_t KP_ARKA = R(0x0b0d12);

// --- Kalp ---
const char* KALP[11] = {"..ooo...ooo..", ".orrro.orrro.", "orhhrrorrrrro", "orhrrrrrrrrro", "orrrrrrrrrrdo",
  ".orrrrrrrrdo.", "..orrrrrrdo..", "...orrrrdo...", "....orrdo....", ".....odo.....", "......o......"};
static void kalpCiz() {
  tuvalTemizle(KP_ARKA);
  int faz = kpKare % 10;
  int s = (faz == 1 || faz == 3) ? 6 : 5;
  int x0 = (FW - 13 * s) / 2, y0 = (FH - 11 * s) / 2;
  for (int y = 0; y < 11; y++) for (int x = 0; x < 13; x++) {
    char c = KALP[y][x]; uint16_t r;
    if (c == 'o') r = R(0x3a0d16); else if (c == 'r') r = R(0xe8334a); else if (c == 'h') r = R(0xffb3bd); else if (c == 'd') r = R(0xa8192e); else continue;
    p(r, x0 + x * s, y0 + y * s, s, s);
  }
}

// --- Kelebek ---
const char* KANAT[13] = {"........", "........", ".oooo...", "opllpo..", "oplwlpo.", "opllmppo", ".oppppmo",
  "..oooooo", "..ompppo", ".omplpo.", ".oplpo..", "..ooo...", "........"};
struct Isilti { int x, y, o; };
std::vector<Isilti> isiltilar;
static void kelebekCiz() {
  tuvalTemizle(KP_ARKA);
  const int S = 3, KW = 29, KH = 21;
  int bx = (FW - KW * S) / 2 + (int)lroundf(sinf(kpKare / 9.0f) * 3), by = (FH - KH * S) / 2;
  bool parla = kpKare % 2 == 0;
  float cirp[] = {1, 0.75f, 0.4f, 0.75f};
  float c = cirp[kpKare % 4];
  int ox = 14, oy = 4 + (kpKare % 8 < 4 ? 0 : 1);
  for (int y = 0; y < 13; y++) for (int x = 0; x < 8; x++) {
    char ch = KANAT[y][x]; uint16_t r;
    if (ch == 'o') r = R(0x7a1f5c); else if (ch == 'p') r = R(0xff7eb6); else if (ch == 'm') r = R(0xe0428f);
    else if (ch == 'l') r = parla ? R(0xffd1e8) : R(0xffb3d9); else if (ch == 'w') r = parla ? R(0xffffff) : R(0xfff0f8); else continue;
    int d = max(1, (int)lroundf((8 - x) * c));
    p(r, bx + (ox - d) * S, by + (oy + y) * S, S, S);
    p(r, bx + (ox + d) * S, by + (oy + y) * S, S, S);
  }
  uint16_t g = R(0x3b1d3a);
  p(g, bx + ox * S, by + (oy + 3) * S, S, 9 * S);
  p(g, bx + (ox - 1) * S, by + (oy + 1) * S, S, S); p(g, bx + (ox + 1) * S, by + (oy + 1) * S, S, S);
  p(g, bx + (ox - 2) * S, by + oy * S, S, S); p(g, bx + (ox + 2) * S, by + oy * S, S, S);
  p(R(0xff7eb6), bx + (ox - 2) * S, by + (oy - 1) * S, S, S); p(R(0xff7eb6), bx + (ox + 2) * S, by + (oy - 1) * S, S, S);
  if (kpKare % 3 == 0) isiltilar.push_back({3 + (int)(rastgeleF() * (FW - 6)), 2 + (int)(rastgeleF() * (FH - 4)), 6});
  for (auto it = isiltilar.begin(); it != isiltilar.end();) { if (it->o-- <= 0) it = isiltilar.erase(it); else ++it; }
  for (auto& i : isiltilar) {
    p(i.o > 3 ? R(0xffffff) : R(0xffb3d9), i.x, i.y);
    if (i.o > 2) { uint16_t r = R(0xff9ccc); p(r, i.x - 1, i.y); p(r, i.x + 1, i.y); p(r, i.x, i.y - 1); p(r, i.x, i.y + 1); }
  }
}

// --- Piksel yazı ---
struct Harf { const char* k; const char* g[7]; };
const Harf HARFLER[] = {
  {"A",{".111.","1...1","1...1","11111","1...1","1...1","1...1"}}, {"B",{"1111.","1...1","1...1","1111.","1...1","1...1","1111."}},
  {"C",{".1111","1....","1....","1....","1....","1....",".1111"}}, {"D",{"1111.","1...1","1...1","1...1","1...1","1...1","1111."}},
  {"E",{"11111","1....","1....","1111.","1....","1....","11111"}}, {"F",{"11111","1....","1....","1111.","1....","1....","1...."}},
  {"G",{".1111","1....","1....","1.111","1...1","1...1",".1111"}}, {"H",{"1...1","1...1","1...1","11111","1...1","1...1","1...1"}},
  {"I",{".111.","..1..","..1..","..1..","..1..","..1..",".111."}}, {"J",{"..111","...1.","...1.","...1.","...1.","1..1.",".11.."}},
  {"K",{"1...1","1..1.","1.1..","11...","1.1..","1..1.","1...1"}}, {"L",{"1....","1....","1....","1....","1....","1....","11111"}},
  {"M",{"1...1","11.11","1.1.1","1.1.1","1...1","1...1","1...1"}}, {"N",{"1...1","11..1","1.1.1","1..11","1...1","1...1","1...1"}},
  {"O",{".111.","1...1","1...1","1...1","1...1","1...1",".111."}}, {"P",{"1111.","1...1","1...1","1111.","1....","1....","1...."}},
  {"Q",{".111.","1...1","1...1","1...1","1.1.1","1..1.",".11.1"}}, {"R",{"1111.","1...1","1...1","1111.","1.1..","1..1.","1...1"}},
  {"S",{".1111","1....","1....",".111.","....1","....1","1111."}}, {"T",{"11111","..1..","..1..","..1..","..1..","..1..","..1.."}},
  {"U",{"1...1","1...1","1...1","1...1","1...1","1...1",".111."}}, {"V",{"1...1","1...1","1...1","1...1","1...1",".1.1.","..1.."}},
  {"W",{"1...1","1...1","1...1","1.1.1","1.1.1","1.1.1",".1.1."}}, {"X",{"1...1","1...1",".1.1.","..1..",".1.1.","1...1","1...1"}},
  {"Y",{"1...1","1...1",".1.1.","..1..","..1..","..1..","..1.."}}, {"Z",{"11111","....1","...1.","..1..",".1...","1....","11111"}},
  {"!",{"..1..","..1..","..1..","..1..","..1..",".....","..1.."}}, {"?",{".111.","1...1","....1","..11.","..1..",".....","..1.."}},
  {".",{".....",".....",".....",".....",".....",".....","..1.."}}, {",",{".....",".....",".....",".....",".....","..1..",".1..."}},
  {"'",{"..1..","..1..",".....",".....",".....",".....","....."}}, {":",{".....","..1..",".....",".....",".....","..1..","....."}},
  {"-",{".....",".....",".....",".111.",".....",".....","....."}}, {"<",{"...1.","..1..",".1...","1....",".1...","..1..","...1."}},
};
struct YaziTema { uint16_t renk[4]; uint16_t golge, isilti; };
const YaziTema YT_SANS = {{R(0xfff3a0), R(0xffd75e), R(0x7fd17f), R(0x3fae5a)}, R(0x1d3b24), R(0xfff3a0)};
const YaziTema YT_SABAH = {{R(0xfff3b0), R(0xffd75e), R(0xffb347), R(0xff8a3d)}, R(0x5a2a10), R(0xffffff)};
const YaziTema YT_GECE = {{R(0xe6e9ff), R(0xb7c0ff), R(0x8a8ff0), R(0x6a5acd)}, R(0x141a3a), R(0xffffff)};
const YaziTema YT_PEMBE = {{R(0xffe0f0), R(0xffb3d9), R(0xff7eb6), R(0xe0428f)}, R(0x4a1036), R(0xffffff)};
const YaziTema* yaziTema = &YT_PEMBE;
std::vector<String> yaziSatirlar;   // her satır: büyük harfli, Türkçe harfler korunmuş UTF-8

// UTF-8 metni harf listesine çevirir (her harf ayrı String)
static std::vector<String> harfler(const String& s) {
  std::vector<String> v; int i = 0;
  while (i < (int)s.length()) {
    uint8_t c = s[i]; int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 4;
    v.push_back(s.substring(i, min((int)s.length(), i + n))); i += n;
  }
  return v;
}
static String buyukHarf(const String& s) {
  String o;
  for (auto& h : harfler(s)) {
    if (h == "i") o += "İ"; else if (h == "ı") o += "I"; else if (h == "ç") o += "Ç"; else if (h == "ş") o += "Ş";
    else if (h == "ğ") o += "Ğ"; else if (h == "ö") o += "Ö"; else if (h == "ü") o += "Ü";
    else if (h.length() == 1) { String t = h; t.toUpperCase(); o += t; } else o += h;
  }
  return o;
}
static void pikselYazi(const String& metin, const YaziTema* tema) {
  yaziTema = tema;
  yaziSatirlar.clear();
  String s; int sUzun = 0;
  String m = buyukHarf(metin) + " ";
  String kelime; int kUzun = 0;
  for (auto& h : harfler(m)) {
    if (h == " ") {
      if (!kelime.length()) continue;
      if (!s.length()) { s = kelime; sUzun = kUzun; }
      else if (sUzun + 1 + kUzun <= 16) { s += " " + kelime; sUzun += 1 + kUzun; }
      else { yaziSatirlar.push_back(s); s = kelime; sUzun = kUzun; }
      kelime = ""; kUzun = 0;
    } else { kelime += h; kUzun++; }
  }
  if (s.length()) yaziSatirlar.push_back(s);
  while (yaziSatirlar.size() > 4) yaziSatirlar.pop_back();
  isiltilar.clear();
  kaplama = KP_YAZI; kpKare = 0; kpBaslangic = millis();
}
static const Harf* harfBul(const String& k) {
  for (auto& h : HARFLER) if (k == h.k) return &h;
  return nullptr;
}
static void yaziCiz() {
  tuvalTemizle(KP_ARKA);
  const int SH = 12;
  int Hy = yaziSatirlar.size() * SH;
  int ust = (FH - Hy) / 2 + 2;
  struct Nokta { int x, y; uint16_t r; };
  std::vector<Nokta> nk;
  int sayac = 0;
  for (size_t si = 0; si < yaziSatirlar.size(); si++) {
    auto hl = harfler(yaziSatirlar[si]);
    int bas = (FW - ((int)hl.size() * 6 - 1)) / 2;
    for (size_t i = 0; i < hl.size(); i++, sayac++) {
      if (sayac > kpKare / 1.5f) goto bitti;
      String ch = hl[i]; char isr = 0;
      if (ch == "Ç") { ch = "C"; isr = 'c'; } else if (ch == "Ş") { ch = "S"; isr = 'c'; } else if (ch == "Ğ") { ch = "G"; isr = 'b'; }
      else if (ch == "İ") { ch = "I"; isr = 'n'; } else if (ch == "Ö") { ch = "O"; isr = 'u'; } else if (ch == "Ü") { ch = "U"; isr = 'u'; }
      const char* const* g = nullptr;
      if (ch.length() == 1 && ch[0] >= '0' && ch[0] <= '9') g = RAKAM[ch[0] - '0'];
      else { const Harf* hh = harfBul(ch); if (hh) g = hh->g; }
      if (!g) continue;
      int x0 = bas + i * 6, y0 = ust + si * SH + (int)lroundf(sinf((kpKare + sayac * 3) / 4.0f));
      for (int y = 0; y < 7; y++) for (int x = 0; x < 5; x++)
        if (g[y][x] == '1') nk.push_back({x0 + x, y0 + y, yaziTema->renk[min(3, y / 2)]});
      uint16_t r0 = yaziTema->renk[0];
      if (isr == 'n') nk.push_back({x0 + 2, y0 - 2, r0});
      if (isr == 'u') { nk.push_back({x0 + 1, y0 - 2, r0}); nk.push_back({x0 + 3, y0 - 2, r0}); }
      if (isr == 'b') { nk.push_back({x0 + 1, y0 - 3, r0}); nk.push_back({x0 + 3, y0 - 3, r0}); nk.push_back({x0 + 2, y0 - 2, r0}); }
      if (isr == 'c') nk.push_back({x0 + 2, y0 + 7, yaziTema->renk[3]});
    }
  }
bitti:
  for (auto& n : nk) p(yaziTema->golge, n.x + 1, n.y + 1);
  for (auto& n : nk) p(n.r, n.x, n.y);
  if (kpKare % 2 == 0) isiltilar.push_back({(int)(rastgeleF() * FW), (int)(rastgeleF() * FH), 5});
  for (auto it = isiltilar.begin(); it != isiltilar.end();) { if (it->o-- <= 0) it = isiltilar.erase(it); else ++it; }
  for (auto& i : isiltilar) {
    p(yaziTema->isilti, i.x, i.y);
    if (i.o > 2) { uint16_t r = yaziTema->renk[1]; p(r, i.x - 1, i.y); p(r, i.x + 1, i.y); p(r, i.x, i.y - 1); p(r, i.x, i.y + 1); }
  }
}

// --- Mektup: zarf büyür, kapak açılır, kâğıt çıkar ve yazı harf harf yazılır ---
int mektupFaz = 0;           // 0 zarf, 1 kapak açılıyor, 2 kâğıt
float kapakAcilma = 0;
std::vector<String> mkSatirlar;
const uint8_t* mkFont = u8g2_font_helvR12_te;
int mkHarf = 0, mkSatir = 0, mkSatirHarf = 0, mkX = 0;
static String fontsuzTemizle(const String& s) {     // fontun çizemediği karakterleri (emoji) atar
  String o; int i = 0;
  while (i < (int)s.length()) {
    uint8_t c = s[i]; int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 4;
    uint32_t cp = c < 0x80 ? c : n == 2 ? ((c & 0x1F) << 6) | (s[i + 1] & 0x3F) : 0xFFFF;
    if (cp == '\r') { i += n; continue; }
    if (cp <= 0x17F) o += s.substring(i, i + n);
    i += n;
  }
  o.trim(); return o;
}
static void zarfCiz(float acilma) {
  tuvalTemizle(KP_ARKA);
  const int Wz = 32, Hz = 26, ust = 8, S = 2;
  int ox = (FW - Wz * S) / 2, oy = (FH - Hz * S) / 2;
  auto n = [&](uint16_t r, int x, int y, int w = 1, int h = 1) { p(r, ox + x * S, oy + y * S, w * S, h * S); };
  if (acilma > 0) {
    int tepe = (int)lroundf(ust - acilma * 8);
    for (int y = tepe; y <= ust; y++) {
      int gen = (int)lroundf((float)(y - tepe) / max(1, ust - tepe) * 15);
      n(R(0xe8d4ad), 16 - gen, y, gen * 2, 1);
    }
    n(R(0x7a5a3a), 15, tepe, 2, 1);
  }
  n(R(0x7a5a3a), 0, ust, Wz, Hz - ust); n(R(0xf6e7c8), 1, ust + 1, Wz - 2, Hz - ust - 2);
  for (int i = 0; i < 15; i++) { n(R(0xc9a46a), 1 + i, Hz - 2 - (int)lroundf(i * 0.55f)); n(R(0xc9a46a), Wz - 2 - i, Hz - 2 - (int)lroundf(i * 0.55f)); }
  if (acilma == 0) {
    for (int j = 0; j < 15; j++) { n(R(0xb8935c), 1 + j, ust + 1 + (int)lroundf(j * 0.6f)); n(R(0xb8935c), Wz - 2 - j, ust + 1 + (int)lroundf(j * 0.6f)); }
    n(R(0xe8334a), 14, ust + 8, 4, 2); n(R(0xe8334a), 13, ust + 9, 6, 2); n(R(0xe8334a), 14, ust + 11, 4, 1); n(R(0xff8fa3), 14, ust + 8);
  }
}
static bool satirlaraBol(const String& metin, const uint8_t* font, int genislik, int enCokSatir, std::vector<String>& out) {
  out.clear(); yaziTipi(font);
  int bas = 0; String m = metin + "\n";
  for (int i = 0; i < (int)m.length(); i++) {
    if (m[i] != '\n') continue;
    String paragraf = m.substring(bas, i); bas = i + 1;
    String satir, kelime; paragraf += " ";
    for (int j = 0; j < (int)paragraf.length(); j++) {
      char c = paragraf[j];
      if (c == ' ') {
        String deneme = satir.length() ? satir + " " + kelime : kelime;
        if (u8f.getUTF8Width(deneme.c_str()) > genislik && satir.length()) { out.push_back(satir); satir = kelime; }
        else satir = deneme;
        kelime = "";
      } else kelime += c;
    }
    out.push_back(satir);
  }
  return (int)out.size() <= enCokSatir;
}
static void mektupAc() {
  if (mektuplar.empty() || kaplama != KP_YOK) return;
  kaplama = KP_MEKTUP; mektupFaz = 0; kapakAcilma = 0; kpKare = 0; kpBaslangic = millis();
  String metin = fontsuzTemizle(mektuplar[0].metin);
  if (!metin.length()) metin = "<3";
  const uint8_t* fontlar[] = {u8g2_font_helvR14_te, u8g2_font_helvR12_te, u8g2_font_helvR10_te, u8g2_font_helvR08_te};
  int satirSay[] = {8, 9, 11, 14};
  for (int f = 0; f < 4; f++) {
    mkFont = fontlar[f];
    if (satirlaraBol(metin, mkFont, 256, satirSay[f], mkSatirlar)) break;
    if (f == 3) mkSatirlar.resize(satirSay[3]);
  }
  mkHarf = 0; mkSatir = 0; mkSatirHarf = 0; mkX = 0;
}
static void kagitCiz() {
  tft.fillScreen(KP_ARKA);
  tft.fillRoundRect(16, 10, 288, 220, 6, R(0xf6e7c8));
  tft.drawRoundRect(16, 10, 288, 220, 6, R(0xc9a46a));
  struct tm t; localtime_r(&mektuplar[0].zaman, &t);
  char b[40]; snprintf(b, sizeof(b), "%d %s %02d:%02d", t.tm_mday, AYLAR[t.tm_mon], t.tm_hour, t.tm_min);
  u8f.setFontMode(1); yaziTipi(u8g2_font_helvR08_te); u8f.setForegroundColor(R(0x8a6a44));
  u8f.drawUTF8(296 - u8f.getUTF8Width(b), 26, b);
  u8f.setForegroundColor(R(0xe8334a)); u8f.drawUTF8(30, 220, "Kapatmak için dokun");
}
// Kâğıda bir harf daha yazar; bittiyse false döner
static bool mektupHarfYaz() {
  if (mkSatir >= (int)mkSatirlar.size()) return false;
  yaziTipi(mkFont); u8f.setForegroundColor(R(0x3b2a1a)); u8f.setFontMode(1);
  int satirH = u8f.getFontAscent() - u8f.getFontDescent() + 5;
  auto hl = harfler(mkSatirlar[mkSatir]);
  if (mkSatirHarf >= (int)hl.size()) { mkSatir++; mkSatirHarf = 0; mkX = 0; return mkSatir < (int)mkSatirlar.size(); }
  int y = 40 + u8f.getFontAscent() + mkSatir * satirH;
  u8f.drawUTF8(32 + mkX, y, hl[mkSatirHarf].c_str());
  mkX += u8f.getUTF8Width(hl[mkSatirHarf].c_str());
  mkSatirHarf++;
  return true;
}

// ===================== AĞ GÖREVİ (core 0) =====================
// Her bağlantıda sunucunun sertifikası güvenilir kök listesine göre doğrulanır.
static void guvenli(WiFiClientSecure& c) { c.setCACertBundle(SERTIFIKA_PAKETI, sizeof(SERTIFIKA_PAKETI)); }
struct Gelen { String id, metin, baslik; time_t zaman; };
std::vector<Gelen> gelenKutusu;
SemaphoreHandle_t kilit;
volatile bool guncellemeIstendi = false;
volatile int guncellemeSonuc = 0;   // 0 yok, 1 güncel, 2 hata

// Oyun durumunu Mercansu'nun sayfasına bildirmek için (ana görev doldurur, ağ görevi gönderir)
String oyunYayini;            // ntfy JSON gövdesi
volatile bool oyunYayinVar = false;
volatile uint32_t oyunYayinSayisi = 0;

// Saatin durumunu Mercansu'nun takip sayfasına (kanal-durum) bildirmek için.
// Yalnızca cihazın durumu gider: sürüm, ekranda ne olduğu, son işlenen mesajın kimliği, son açılışın nedeni.
// Dokunma, konum ya da Wi-Fi bilgisi bilerek gönderilmez.
String sonIslenen;                       // son işlenen mesajın ntfy kimliği ('kilit' ile korunur)
volatile bool durumYayinVar = false;     // hemen gönder (mesaj işlendi ya da güncelleme olmadı)
volatile bool guncellemeOlmadi = false;
unsigned long sonDurumYayini = 0;        // yalnız ağ görevi kullanır

static void gelenSatir(const String& satir, String& sonId) {
  if (satir.length() < 5 || satir[0] != '{') return;
  JsonDocument d;
  if (deserializeJson(d, satir)) return;
  if (String((const char*)(d["event"] | "")) != "message") return;
  Gelen g{(const char*)(d["id"] | ""), (const char*)(d["message"] | ""), (const char*)(d["title"] | ""), (time_t)(d["time"] | 0)};
  sonId = g.id;
  xSemaphoreTake(kilit, portMAX_DELAY); gelenKutusu.push_back(g); xSemaphoreGive(kilit);
  agAyar.putString("ntfyId", sonId);
}

// ntfy'a açık bağlantı: mesaj gelir gelmez düşer. 8 sn'de bir yeni TLS bağlantısı kurmaktan
// daha az internet ve işlemci harcar (sunucu yalnızca 45 sn'de bir küçük bir "hâlâ buradayım" yollar).
// İstek gelirse (güncelleme, oyun, hava) bağlantıyı kapatıp döner. Bağlanamazsa false döner.
static bool ntfyDinle(String& sonId, unsigned long hepsiBitis) {
  WiFiClientSecure c; guvenli(c);
  c.setTimeout(10);
  if (!c.connect("ntfy.sh", 443)) return false;
  c.print("GET /" + kanal + "/json?since=" + (sonId.length() ? sonId : String("12h")) + " HTTP/1.0\r\nHost: ntfy.sh\r\nUser-Agent: KediSaat\r\n\r\n");
  String satir; bool baslik = true, ilk = true;
  unsigned long sonVeri = millis();
  while (c.connected() || c.available()) {
    while (c.available()) {
      char ch = c.read(); sonVeri = millis();
      if (ch == '\r') continue;
      if (ch != '\n') { if (satir.length() < 8000) satir += ch; continue; }
      if (baslik) {
        if (ilk) { ilk = false; if (satir.indexOf(" 200") < 0) { c.stop(); return false; } }
        if (!satir.length()) baslik = false;
      } else gelenSatir(satir, sonId);
      satir = "";
    }
    if (guncellemeIstendi || oyunYayinVar || durumYayinVar || millis() > hepsiBitis || WiFi.status() != WL_CONNECTED) break;
    if (millis() - sonVeri > 100000) break;   // 45 sn'lik işaret gelmediyse bağlantı ölmüştür
    vTaskDelay(pdMS_TO_TICKS(100));
  }
  c.stop();
  return !baslik;
}

static void oyunGonder() {
  String govde;
  xSemaphoreTake(kilit, portMAX_DELAY); govde = oyunYayini; oyunYayinVar = false; xSemaphoreGive(kilit);
  WiFiClientSecure c; guvenli(c);
  HTTPClient http; http.setTimeout(10000);
  if (!http.begin(c, "https://ntfy.sh/")) return;
  http.addHeader("Content-Type", "application/json");
  http.POST(govde);
  http.end();
  sonDurumYayini = millis();   // oyun yayını da "buradayım" demektir; oyun sürerken ayrıca durum gönderilmez
}

static void durumGonder() {
  durumYayinVar = false; sonDurumYayini = millis();
  const char* ekran = kaplama == KP_KALP ? "kalp" : kaplama == KP_KELEBEK ? "kelebek" : kaplama == KP_YAZI ? "yazi" :
                      kaplama == KP_OYUN ? "oyun" : "kedi";   // mektubun açık olduğu bilerek bildirilmez
  esp_reset_reason_t n = esp_reset_reason();
  int neden = n == ESP_RST_PANIC ? 1 : n == ESP_RST_INT_WDT || n == ESP_RST_TASK_WDT || n == ESP_RST_WDT ? 2 : n == ESP_RST_BROWNOUT ? 3 : 0;
  String sonMesaj;
  xSemaphoreTake(kilit, portMAX_DELAY); sonMesaj = sonIslenen; xSemaphoreGive(kilit);
  JsonDocument d;
  d["topic"] = kanal + "-durum"; d["title"] = "Kedili Saat"; d["message"] = "Saat çevrimiçi, sürüm " + String(SURUM); d["priority"] = 1;
  JsonArray tg = d["tags"].to<JsonArray>();
  tg.add(String("v-") + SURUM); tg.add(String("e-") + ekran); tg.add(String("b-") + neden); tg.add(String("g-") + (guncellemeOlmadi ? 2 : 0));
  if (sonMesaj.length()) tg.add("m-" + sonMesaj);
  String govde; serializeJson(d, govde);
  WiFiClientSecure c; guvenli(c);
  HTTPClient http; http.setTimeout(10000);
  if (!http.begin(c, "https://ntfy.sh/")) return;
  http.addHeader("Content-Type", "application/json");
  http.POST(govde);
  http.end();
}

static void ntfySorgula(String& sonId) {
  WiFiClientSecure c; guvenli(c);
  HTTPClient http; http.setTimeout(10000);
  String url = "https://ntfy.sh/" + kanal + "/json?poll=1&since=" + (sonId.length() ? sonId : String("12h"));
  if (!http.begin(c, url)) return;
  if (http.GET() != 200) { http.end(); return; }
  String govde = http.getString(); http.end();
  int bas = 0;
  while (bas < (int)govde.length()) {
    int son = govde.indexOf('\n', bas); if (son < 0) son = govde.length();
    String satir = govde.substring(bas, son); bas = son + 1;
    if (satir.length() < 5) continue;
    JsonDocument d;
    if (deserializeJson(d, satir)) continue;
    if (String((const char*)(d["event"] | "")) != "message") continue;
    Gelen g{(const char*)(d["id"] | ""), (const char*)(d["message"] | ""), (const char*)(d["title"] | ""), (time_t)(d["time"] | 0)};
    sonId = g.id;
    xSemaphoreTake(kilit, portMAX_DELAY); gelenKutusu.push_back(g); xSemaphoreGive(kilit);
  }
  agAyar.putString("ntfyId", sonId);
}

static void havaSorgula() {
  int virgul = konum.indexOf(',');
  if (virgul < 0) return;
  WiFiClientSecure c; guvenli(c);
  HTTPClient http; http.setTimeout(10000);
  String url = "https://api.open-meteo.com/v1/forecast?latitude=" + konum.substring(0, virgul) + "&longitude=" + konum.substring(virgul + 1) + "&current_weather=true";
  if (!http.begin(c, url)) return;
  if (http.GET() == 200) {
    JsonDocument d;
    if (!deserializeJson(d, http.getString())) {
      havaKod = d["current_weather"]["weathercode"] | -1;
      havaSicaklik = d["current_weather"]["temperature"] | NAN;
      havaZaman = time(nullptr);
    }
  }
  http.end();
}

static void agGorevi(void*) {
  String sonId = agAyar.getString("ntfyId", "");
  unsigned long sonNtfy = 0, sonHava = 0;
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      static unsigned long sonDeneme = 0;
      if (millis() - sonDeneme > 20000) { sonDeneme = millis(); WiFi.disconnect(false); WiFi.begin(); }   // 20 sn'de bir yeniden dene
      vTaskDelay(pdMS_TO_TICKS(1000)); continue;
    }
    // Sertifika doğrulaması için saatin ayarlı olması gerekir
    if (!saatHazir()) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
    if (guncellemeIstendi) {
      guncellemeOlmadi = false;
      WiFiClientSecure c; guvenli(c);
      httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
      httpUpdate.rebootOnUpdate(false);
      // Adrese her seferinde farklı bir ek koy: GitHub Pages önbelleği (10 dk) eski dosyayı vermesin
      t_httpUpdate_return r = httpUpdate.update(c, String(GUNCELLEME_ADRESI) + "?t=" + String((uint32_t)time(nullptr)));
      if (r == HTTP_UPDATE_OK) { agAyar.putInt("yeniSurum", 1); delay(500); ESP.restart(); }
      guncellemeOlmadi = r != HTTP_UPDATE_NO_UPDATES;
      guncellemeSonuc = guncellemeOlmadi ? 2 : 1;
      durumYayinVar = true;
      guncellemeIstendi = false;
    }
    if (oyunYayinVar) oyunGonder();
    // Durum: açılışta, mesajdan sonra ve yaklaşık 15 dk'da bir. Düzenli olan, dinleme bağlantısı zaten
    // yenilenirken (en geç 15 dk) gider; bu yüzden açık bağlantıyı kesmez, mesajları ve oyunu geciktirmez.
    if (kanal.length() && (durumYayinVar || sonDurumYayini == 0 || millis() - sonDurumYayini > 14UL * 60 * 1000)) durumGonder();
    if (sonHava == 0 || millis() - sonHava > 30UL * 60 * 1000) { sonHava = millis(); havaSorgula(); }
    if (kanal.length()) {
      // Açık bağlantıyla dinle (en geç hava zamanı gelince ya da 15 dk sonra yeniden bağlanır)
      unsigned long bitis = min(sonHava + 30UL * 60 * 1000, millis() + 15UL * 60 * 1000);
      unsigned long bas = millis();
      bool ok = ntfyDinle(sonId, bitis);
      bool istek = guncellemeIstendi || oyunYayinVar || durumYayinVar;
      // Oyun durumu gönderilecekse bağlantı yarıda kesilmiş olabilir; bu bir hata değil, beklemeden devam.
      // (Eskiden bu durumda 8 sn bekleniyordu: oyundaki gecikmenin nedeni buydu.)
      if ((!ok || millis() - bas < 3000) && !istek) {
        // Açık bağlantı olmadı: eski usul tek seferlik sorgu, sonra biraz bekle
        if (millis() - sonNtfy > 8000) { sonNtfy = millis(); ntfySorgula(sonId); }
        vTaskDelay(pdMS_TO_TICKS(8000));
      }
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

// ===================== KOMUTLAR =====================
const char* YARDIM =
  "Gönderebileceklerin:\n\n"
  "mektup: ...  kedi mektup getirir\n"
  "(başka her yazı da mektup olur)\n"
  "kalp · kelebek  animasyon\n"
  "luck · günaydın · iyi geceler\n"
  "yaz: ...  istediğin piksel yazı\n"
  "güncelle  yeni sürümü yükler\n"
  "dokunma  dokunma ayar ekranı\n"
  "oyun · 1-9  tic tac toe (sen koç)\n"
  "keçi  keçiyi çağırır\n"
  "ışık  arkadaki ışığı dener\n"
  "doğum: 04.01 · isim: ...  ayarlar\n"
  "yardım  bu liste";

static void mektupGeldi(const String& metin, time_t zaman) {
  mektuplar.push_back({metin, zaman ? zaman : time(nullptr)});
  while (mektuplar.size() > 10) mektuplar.erase(mektuplar.begin());
  mektupKaydet();
  if (kediHal != K_MEKTUP) { kediX = -18; kediYon = 1; kediHal = K_MEKTUP; }
}

static String kucuk(const String& s) {
  String o;
  for (auto& h : harfler(s)) {
    if (h == "İ") o += "i"; else if (h == "I") o += "ı"; else if (h == "Ç") o += "ç"; else if (h == "Ş") o += "ş";
    else if (h == "Ğ") o += "ğ"; else if (h == "Ö") o += "ö"; else if (h == "Ü") o += "ü";
    else if (h.length() == 1) { String t = h; t.toLowerCase(); o += t; } else o += h;
  }
  return o;
}
static bool basliyor(const String& s, const char* onek, String& kalan) {
  String k = kucuk(s);
  int n = strlen(onek);
  if (!k.startsWith(onek)) return false;
  int i = n; while (i < (int)s.length() && s[i] == ' ') i++;
  if (i >= (int)s.length() || s[i] != ':') return false;
  kalan = s.substring(i + 1); kalan.trim();
  return true;
}
static void kaplamaAc(Kaplama k) {
  kaplama = k; kpKare = 0; kpBaslangic = millis(); isiltilar.clear();
}

// ===================== TIC TAC TOE: turuncu koç (Mercansu) - beyaz keçi (arkadaşı) =====================
// Mercansu iPhone'undaki sayfadan ya da kestirmeden "oyun" ve 1-9 gönderir (telefon tuş takımı: üst sıra 1 2 3).
// Arkadaşı sahnedeki küçük # simgesine dokunarak başlatır, kareye dokunarak oynar.
const int KOC = 1, KECI_TAS = 2;
int8_t tahta[9];
bool oyunVar = false, oyunDegisti = false;
int oyunSira = KOC, oyunSonuc = 0;   // sonuç: 0 sürüyor, 1 koç, 2 keçi, 3 berabere
int8_t kazananCizgi[3] = {-1, -1, -1};
unsigned long oyunSonHamle = 0;
uint32_t oyunNo = 0;
static void anaEkranaDon();

// Taşlar (seçilen: koç A, keçi A) — karşıya bakan kafalar, 16 piksel
const char* KOC_KAFA[13] = {
  "....oooooooo....", "...oLLLLLLLLo...", "..oLLFLLLLFLLo..", ".ooLLLLLLLLLLoo.", "oYYoFFFFFFFFoYYo", "YyyoFheFFheFoyyY", "YyYoFeeFFeeFoYyY", "oYYoFFFFFFFFoYYo", ".ooFkFFFFFFkFoo.", "...oFFLLLLFFo...", "...oFLLnnLLFo...", "....oLLLLLLo....", ".....oooooo....."};
const char* KECI_KAFA[15] = {
  "..oo........oo..", "..oyo......oyo..", "...oyooooooyo...", "oooowwwwwwwwoooo", "oppswwwwwwwwsppo", "..oowhewwhewoo..", "...oweewweewo...", "...owwwwwwwwo...", "...owkwwwwkwo...", "....owwsswwo....", "....owwnnwwo....", ".....owwwwo.....", "......oggo......", "......oggo......", ".......oo......."};
static uint16_t tasRenk(char c, int tas) {
  switch (c) {
    case 'o': return tas == KOC ? R(0x6a3a22) : R(0x7a7080);
    case 'F': return R(0xe8954a); case 'd': return R(0xc46a2a); case 'L': return R(0xf6b57a); case 'y': return R(0xd9b48a);
    case 'Y': return R(0xa07850); case 'w': return R(0xfafafa); case 's': return R(0xe2e2e8); case 'c': return R(0xfff1df);
    case 'e': return R(0x1b1e26); case 'h': return R(0xffffff); case 'n': return R(0xff8fa3); case 'k': return R(0xffa3b8);
    case 'p': return R(0xffb3c1); case 'g': return R(0xd0d0d8);
  }
  return 0;
}
static void tasCiz(int tas, int x, int y) {
  const char** sp = tas == KOC ? KOC_KAFA : KECI_KAFA;
  int n = tas == KOC ? 13 : 15;
  for (int r = 0; r < n; r++) for (int c = 0; sp[r][c]; c++) if (sp[r][c] != '.') p(tasRenk(sp[r][c], tas), x + c, y + r);
}

static int oyunKazanan() {
  static const int8_t C[8][3] = {{0,1,2},{3,4,5},{6,7,8},{0,3,6},{1,4,7},{2,5,8},{0,4,8},{2,4,6}};
  for (auto& c : C) if (tahta[c[0]] && tahta[c[0]] == tahta[c[1]] && tahta[c[1]] == tahta[c[2]]) {
    for (int i = 0; i < 3; i++) kazananCizgi[i] = c[i];
    return tahta[c[0]];
  }
  for (int i = 0; i < 9; i++) if (!tahta[i]) return 0;
  return 3;
}

// Mercansu'nun sayfasına (kanal-oyun) durumu yollar: tahta, sıra, sonuç. Mesaj, ntfy uygulamasında bildirim olarak da okunur.
static void oyunYayinla() {
  if (!kanal.length()) return;
  char t[10]; for (int i = 0; i < 9; i++) t[i] = tahta[i] == KOC ? 'K' : tahta[i] == KECI_TAS ? 'G' : '.'; t[9] = 0;
  String metin;
  if (!oyunVar && oyunSonuc == 0) metin = "Oyun kapandı";
  else if (oyunSonuc == KOC) metin = "Koç kazandı! 🐏🎉";
  else if (oyunSonuc == KECI_TAS) metin = "Keçi kazandı! 🐐🎉";
  else if (oyunSonuc == 3) metin = "Berabere 🤝";
  else metin = oyunSira == KOC ? "Sıra sende (koç) 🐏" : "Keçi düşünüyor 🐐";
  JsonDocument d;
  d["topic"] = kanal + "-oyun"; d["title"] = "Kedili Saat oyunu"; d["message"] = metin;
  JsonArray tg = d["tags"].to<JsonArray>();
  tg.add(String("t-") + t); tg.add(String("s-") + oyunSira); tg.add(String("r-") + oyunSonuc); tg.add(String("a-") + (oyunVar ? 1 : 0)); tg.add(String("n-") + oyunNo);
  if (sonIslenen.length()) tg.add("m-" + sonIslenen);   // takip sayfası: bu mesaja kadar hepsi ulaştı (yalnız ana görev yazar)
  String govde; serializeJson(d, govde);
  xSemaphoreTake(kilit, portMAX_DELAY); oyunYayini = govde; oyunYayinVar = true; oyunYayinSayisi = oyunYayinSayisi + 1; xSemaphoreGive(kilit);
}

// Oyun hafızada saklanır: Kapat'a basınca, 30 dk sonra kendiliğinden kapanınca ya da fişten çekilince kaldığı yerden devam eder
static void oyunKaydet() {
  ayar.putBytes("oyunT", tahta, 9);
  ayar.putInt("oyunA", oyunVar); ayar.putInt("oyunS", oyunSira); ayar.putInt("oyunR", oyunSonuc);
  ayar.putUInt("oyunN", oyunNo); ayar.putInt("oyunB", oyunBildirim);
}
static void oyunYukle() {
  if (ayar.getBytes("oyunT", tahta, 9) != 9) { memset(tahta, 0, sizeof tahta); return; }
  oyunVar = ayar.getInt("oyunA", 0); oyunSira = ayar.getInt("oyunS", KOC); oyunSonuc = ayar.getInt("oyunR", 0);
  oyunNo = ayar.getUInt("oyunN", 0); oyunBildirim = ayar.getInt("oyunB", 0);
  if (oyunSonuc) oyunKazanan();   // kazanan çizgiyi yeniden bul
}
static void oyunAc() {   // kayıtlı oyunu ekrana getirir
  if (oyunBildirim) { oyunBildirim = false; oyunKaydet(); }
  kaplamaAc(KP_OYUN); oyunDegisti = true; oyunSonHamle = millis();
}
static void oyunGizle() {   // oyun silinmez, yalnızca ekrandan kalkar
  if (kaplama == KP_OYUN) anaEkranaDon();
}
static void oyunBaslat(int ilk) {
  memset(tahta, 0, sizeof tahta);
  oyunVar = true; oyunSira = ilk; oyunSonuc = 0; kazananCizgi[0] = -1; oyunNo++;
  oyunSonHamle = millis(); oyunDegisti = true;
  if (ilk == KECI_TAS || kaplama == KP_OYUN) { oyunBildirim = false; kaplamaAc(KP_OYUN); }
  else oyunBildirim = true;   // Mercansu başlattı: ekran kapalıysa # üstünde kırmızı nokta
  oyunKaydet();
  oyunYayinla();
}
static void oyunKapat() {   // oyunu bitirir (yalnızca Mercansu'nun "oyun kapat" komutu)
  oyunVar = false; oyunSonuc = 0; oyunBildirim = false; oyunKaydet(); oyunYayinla();
  if (kaplama == KP_OYUN) anaEkranaDon();
}
static void hamle(int tas, int kare9) {
  if (!oyunVar || oyunSonuc || oyunSira != tas || kare9 < 0 || kare9 > 8 || tahta[kare9]) return;
  tahta[kare9] = tas; oyunSonHamle = millis();
  oyunSonuc = oyunKazanan();
  if (!oyunSonuc) oyunSira = tas == KOC ? KECI_TAS : KOC;
  if (kaplama != KP_OYUN && tas == KOC) oyunBildirim = true;   // ekran kapalıyken koç oynadı
  oyunDegisti = true;
  oyunKaydet();
  oyunYayinla();
}

// Tahta solda: 3 x 22 mantıksal piksel kare (ekranda 66 px), sağda yazılar
const int TAHTA_X = 4, TAHTA_Y = 5, KARE_B = 22;
#ifndef PANEL_STIL
#define PANEL_STIL 0
#endif
static void oyunCiz() {
  W = FW; H = FH;
  for (int y = 0; y < H; y++) p(ustRenk(y * 3 * 96 / 240 + 1), 0, y, W, 1);
  uint16_t cizgi = R(0xd0687a);
  for (int i = 1; i < 3; i++) { p(cizgi, TAHTA_X + i * KARE_B - 1, TAHTA_Y, 2, KARE_B * 3); p(cizgi, TAHTA_X, TAHTA_Y + i * KARE_B - 1, KARE_B * 3, 2); }
  for (int i = 0; i < 9; i++) {
    int x = TAHTA_X + (i % 3) * KARE_B, y = TAHTA_Y + (i / 3) * KARE_B;
    bool kaz = oyunSonuc && oyunSonuc != 3 && (i == kazananCizgi[0] || i == kazananCizgi[1] || i == kazananCizgi[2]);
    if (kaz) p(R(0xffe08a), x + 2, y + 2, KARE_B - 4, KARE_B - 4);
    if (tahta[i]) tasCiz(tahta[i], x + 3, y + (tahta[i] == KOC ? 4 : 3));
    // boş karelerin sayıları aşağıda, tuval basıldıktan sonra düz yazıyla çizilir
  }
  tuvalBas(FH, 0);
  // Boş karelerde tek renk (koyu mürdüm), aynı boyda düz rakam: Mercansu hangi sayıyı yollayacağını görsün
  yaziTipi(u8g2_font_helvB12_te); u8f.setForegroundColor(R(0x4a2a3a));
  for (int i = 0; i < 9; i++) if (!tahta[i]) {
    char r[2] = {(char)('1' + i), 0};
    int cx = 1 + (TAHTA_X + (i % 3) * KARE_B) * OLCEK + KARE_B * OLCEK / 2, cy = (TAHTA_Y + (i / 3) * KARE_B) * OLCEK + KARE_B * OLCEK / 2;
    u8f.drawUTF8(cx - u8f.getUTF8Width(r) / 2, cy + 6, r);
  }
  // Sağ panel (stil Mercansu'nun seçimine göre)
  int px = 3 * KARE_B * 3 + TAHTA_X * 3 + 8, pw = 318 - px;   // 218..318
  uint16_t kart, yazi, vurgu, soluk; bool kartVar = true;
  switch (PANEL_STIL) {
    case 0: kart = R(0xffffff); yazi = R(0x4a2a3a); vurgu = R(0xd0306e); soluk = R(0x6a4a5a); break;            // A beyaz kart
    case 1: kartVar = false; kart = 0; yazi = R(0x4a2a3a); vurgu = R(0xd0306e); soluk = R(0x6a4a5a); break;     // B kartsız
    case 2: kart = R(0x5a2a48); yazi = R(0xffffff); vurgu = R(0xffb3d9); soluk = R(0xf0d0e0); break;            // C mürdüm kart
    default: kart = R(0xffd6e8); yazi = R(0x5a1a3a); vurgu = R(0xc0105a); soluk = R(0x7a4a60); break;           // D pembe kart
  }
  if (kartVar) tft.fillRoundRect(px, 12, pw - 2, 150, 10, kart);
  auto ortala = [&](const char* m, int y, uint16_t renk) {
    if (!*m) return;
    const uint8_t* fontlar[] = {u8g2_font_helvB14_te, u8g2_font_helvB12_te, u8g2_font_helvB10_te};
    for (auto f : fontlar) { yaziTipi(f); if (u8f.getUTF8Width(m) <= pw - 12) break; }
    u8f.setForegroundColor(renk);
    u8f.drawUTF8(px + (pw - 2 - u8f.getUTF8Width(m)) / 2, y, m);
  };
  const char* s1; const char* s2;
  if (oyunSonuc == KOC) { s1 = "Koç"; s2 = "kazandı!"; }
  else if (oyunSonuc == KECI_TAS) { s1 = "Sen"; s2 = "kazandın!"; }
  else if (oyunSonuc == 3) { s1 = "Berabere"; s2 = ""; }
  else if (oyunSira == KECI_TAS) { s1 = "Sıra"; s2 = "sende!"; }
  else { s1 = "Koç"; s2 = "oynuyor"; }
  uint16_t c1 = oyunSira == KECI_TAS && !oyunSonuc ? vurgu : yazi;
  ortala(s1, 50, c1); ortala(s2, 74, c1);
  ortala(oyunSonuc ? "Dokun:" : "Sen keçisin", 118, soluk);
  ortala(oyunSonuc ? "yeni oyun" : "", 140, soluk);
  tft.fillRoundRect(px, 190, pw - 2, 40, 10, R(0xd0687a));
  yaziTipi(u8g2_font_helvB12_te); u8f.setForegroundColor(R(0xffffff));
  u8f.drawUTF8(px + (pw - 2 - u8f.getUTF8Width("Kapat")) / 2, 216, "Kapat");
}

static void oyunDokun(int sx, int sy) {
  int px = 3 * KARE_B * 3 + TAHTA_X * 3 + 8;
  if (sx >= px - 4 && sy >= 184) { oyunGizle(); return; }   // Kapat: oyun saklanır
  if (oyunSonuc) { oyunBaslat(KECI_TAS); return; }
  int x = (sx - 1) / OLCEK - TAHTA_X, y = sy / OLCEK - TAHTA_Y;
  if (x < 0 || y < 0 || x >= KARE_B * 3 || y >= KARE_B * 3) return;
  hamle(KECI_TAS, (y / KARE_B) * 3 + x / KARE_B);
}



// ===================== BİLDİRİM IŞIĞI =====================
// Bir şey gelince arkadaki LED yumuşakça "nefes alır"; dokununca söner.
// Kalp: kırmızı, kelebek: pembe, diğer mesajlar (mektup, yazı, oyun...): mavi. "ışık" üçünü sırayla dener.
// İleride renkli kabloyla bir WS2812B şerit eklenirse yalnızca ledYak() değişir.
enum LedRenk { LED_YOK, LED_KIRMIZI, LED_PEMBE, LED_MAVI, LED_DENEME };
LedRenk ledBildirim = LED_YOK;
static void ledYak(uint8_t r, uint8_t g, uint8_t b) {
  analogWrite(LED_K, 255 - r); analogWrite(LED_Y, 255 - g); analogWrite(LED_M, 255 - b);
}
static void ledGuncelle(bool gece) {
  static unsigned long son = 0;
  static bool sonuk = false;
  if (!ledBildirim) { if (!sonuk) { ledYak(0, 0, 0); sonuk = true; } return; }
  if (millis() - son < 25) return;
  son = millis(); sonuk = false;
  float f = (1 - cosf(2 * PI * (millis() % 3200) / 3200.0f)) / 2;   // 3,2 sn'lik nefes
  float m = (gece ? 0.3f : 1.0f) * f;
  LedRenk r = ledBildirim == LED_DENEME ? (LedRenk)(LED_KIRMIZI + (millis() / 3200) % 3) : ledBildirim;
  if (r == LED_KIRMIZI) ledYak(255 * m, 0, 0);
  else if (r == LED_PEMBE) ledYak(255 * m, 18 * m, 70 * m);
  else ledYak(0, 40 * m, 255 * m);
}

static void mesajIsle(const Gelen& g) {
  String t = g.metin; t.trim();
  if (!t.length()) return;
  bool taze = !g.zaman || time(nullptr) - g.zaman < 120;
  String k = kucuk(t), kalan;
  if (k == "ışık" || k == "isik" || k == "işık" || k == "led") { if (taze) ledBildirim = LED_DENEME; return; }
  if (k == "durum") return;   // takip sayfası sorar; cevap her mesajdan sonra zaten gönderilir
  if (taze && k != "güncelle" && k != "guncelle" && k != "yenile" && k != "dokunma") {   // her yeni mesajda ışık
    bool kalp = k == "kalp" || t == "❤️" || t == "❤" || t == "<3" || t == "💖" || t == "💕";
    bool kelebek = k == "kelebek" || t == "🦋";
    ledBildirim = kalp ? LED_KIRMIZI : kelebek ? LED_PEMBE : LED_MAVI;
  }
  if (k == "güncelle" || k == "guncelle" || k == "yenile") {
    if (taze) { pikselYazi("GÜNCELLENİYOR...", &YT_GECE); guncellemeIstendi = true; }
    return;
  }
  if (k == "yardım" || k == "yardim" || k == "komutlar") { if (time(nullptr) - g.zaman < 600) mektupGeldi(YARDIM, time(nullptr)); return; }
  if (basliyor(t, "mektup", kalan)) { mektupGeldi(kalan, g.zaman); return; }
  if (k == "luck" || k == "good luck" || k == "iyi şanslar" || k == "luck!") { if (taze) pikselYazi("GOOD LUCK!", &YT_SANS); return; }
  if (k == "günaydın" || k == "gunaydin" || k == "günaydın!") { if (taze) pikselYazi("GÜNAYDIN!", &YT_SABAH); return; }
  if (k == "iyi geceler" || k == "iyi geceler!") { if (taze) pikselYazi("İYİ GECELER!", &YT_GECE); return; }
  if (basliyor(t, "yaz", kalan)) { if (taze) pikselYazi(kalan.substring(0, 60), &YT_PEMBE); return; }
  if (k == "oyun kapat" || k == "oyunu kapat") { if (oyunVar) oyunKapat(); return; }
  if (k == "oyun" || k == "oyun başlat" || k == "yeni oyun") { if (time(nullptr) - g.zaman < 600) oyunBaslat(KOC); return; }
  if (k.length() == 1 && k[0] >= '1' && k[0] <= '9') { if (time(nullptr) - g.zaman < 600) hamle(KOC, k[0] - '1'); return; }   // oyun hamlesi, mektup olmaz
  if (k == "keçi" || k == "keci" || t == "🐐") { if (taze) keciIstendi = true; return; }
  if (basliyor(t, "doğum", kalan) || basliyor(t, "dogum", kalan)) {
    kalan.replace("/", "."); kalan.replace("-", ".");
    int nokta = kalan.indexOf('.'), gun = kalan.toInt(), ay = nokta > 0 ? kalan.substring(nokta + 1).toInt() : 0;
    if (gun >= 1 && gun <= 31 && ay >= 1 && ay <= 12) {
      char b[6]; snprintf(b, sizeof b, "%02d.%02d", gun, ay); dogum = b; ayar.putString("dogum", dogum);
      dogumGosterildi = 0; ayar.putInt("dogumG", 0);
      pikselYazi("DOĞUM GÜNÜ " + dogum, &YT_PEMBE);
    }
    return;
  }
  if (basliyor(t, "isim", kalan) || basliyor(t, "ad", kalan)) {
    isim = kalan.substring(0, 20); ayar.putString("isim", isim);
    pikselYazi("MERHABA " + isim + "!", &YT_PEMBE);
    return;
  }
  if (k == "dokunma" || k == "dokunma ayarı" || k == "dokunma ayari" || k == "ayar") { if (taze) dokunmaAyariIstendi = true; return; }
  if (k == "kelebek" || t == "🦋") { if (taze) kaplamaAc(KP_KELEBEK); return; }
  if (k == "kalp" || t == "❤️" || t == "❤" || t == "<3" || t == "💖" || t == "💕") { if (taze) kaplamaAc(KP_KALP); return; }
  // İleride: arkadaşının kestirmesinden "foto:" ve "not:" (yer ayrıldı)
  mektupGeldi(t, g.zaman);
}

// ===================== DOKUNMA =====================
static void hamdanEkrana(int rx, int ry, int& x, int& y) {
  float a = dkTakas ? ry : rx, b = dkTakas ? rx : ry;
  x = constrain((int)lroundf(20 + (a - dkX0) * 280.0f / (dkX1 - dkX0)), 0, 319);
  y = constrain((int)lroundf(20 + (b - dkY0) * 200.0f / (dkY1 - dkY0)), 0, 239);
}

static bool dokunmaOku(int& x, int& y) {
  if (!dokun.touched()) return false;
  TS_Point pt = dokun.getPoint();
  hamdanEkrana(pt.x, pt.y, x, y);
  return true;
}

static void dokunmaYukle() {
  if (!ayar.isKey("dkX0")) return;
  dkTakas = ayar.getInt("dkTakas", 0);
  dkX0 = ayar.getFloat("dkX0", dkX0); dkX1 = ayar.getFloat("dkX1", dkX1);
  dkY0 = ayar.getFloat("dkY0", dkY0); dkY1 = ayar.getFloat("dkY1", dkY1);
}

static void ayarYazi(const char* s, int y, uint16_t renk, const uint8_t* font = u8g2_font_helvB12_te) {
  u8f.setFontMode(1); yaziTipi(font); u8f.setForegroundColor(renk);
  u8f.drawUTF8((320 - u8f.getUTF8Width(s)) / 2, y, s);
}

// Bir hedefe basılmasını bekler, basılı kaldığı sürece ham değerlerin ortalamasını alır
static bool hedefOku(int hx, int hy, int& rx, int& ry, unsigned long bekle, int deneme = 0) {
  tft.fillRect(0, 0, 320, 240, BG);
  ayarYazi("Dokunma ayarı", 100, R(0xffb3d9));
  ayarYazi("Pembe artının ortasına bas", 125, SOLUK, u8g2_font_helvR12_te);
  uint16_t pembe = R(0xff7eb6);
  tft.drawFastHLine(hx - 12, hy, 25, pembe); tft.drawFastVLine(hx, hy - 12, 25, pembe);
  tft.drawCircle(hx, hy, 6, pembe);
  unsigned long bas = millis();
  while (dokun.touched()) { if (millis() - bas > 5000) return false; delay(10); }   // önceki basış bitsin (takılırsa vazgeç)
  unsigned long sonGoster = 0;
  pinMode(T_IRQ, INPUT);
  while (!dokun.touched()) {
    if (millis() - bas > bekle) return false;
    if (millis() - sonGoster > 300) {          // teşhis: dokunma yongasının ham değerleri
      sonGoster = millis();
      TS_Point p = dokun.getPoint();
      char t[64]; snprintf(t, sizeof t, "ham x:%d y:%d z:%d  irq:%d  (%lu sn)", p.x, p.y, p.z, digitalRead(T_IRQ), (bekle - (millis() - bas)) / 1000);
      tft.fillRect(0, 200, 320, 16, BG);
      ayarYazi(t, 212, R(0x5a5f6b), u8g2_font_helvR08_te);
    }
    delay(10);
  }
  long sx = 0, sy = 0; int n = 0;
  delay(60);
  unsigned long basma = millis();
  while (dokun.touched() && millis() - basma < 5000) {
    TS_Point p = dokun.getPoint();
    if (n < 40) { sx += p.x; sy += p.y; n++; }
    delay(15);
  }
  if (n == 0) return deneme < 3 && hedefOku(hx, hy, rx, ry, bekle, deneme + 1);
  rx = sx / n; ry = sy / n;
  tft.fillCircle(hx, hy, 6, R(0x7bd88f));
  delay(300);
  return true;
}

static void dokunmaAyari(int deneme = 0) {
  int ax, ay, bx, by, cx, cy;   // sol üst, sağ üst, sol alt
  bool ok = hedefOku(20, 20, ax, ay, 30000);
  if (ok) ok = hedefOku(300, 20, bx, by, 30000) && hedefOku(20, 220, cx, cy, 30000);
  if (!ok) {   // dokunma yoksa saat kilitlenmez: eski ayarla devam eder
    tft.fillRect(0, 0, 320, 240, BG);
    ayarYazi("Dokunma algılanmadı", 110, R(0xe0685a));
    ayarYazi("Eski ayar kullanılıyor", 135, SOLUK, u8g2_font_helvR12_te);
    delay(4000);
    return;
  }
  // Sol üst -> sağ üst yönünde hangi ham eksen daha çok değişti? O ekranın x eksenidir.
  int takas = abs(by - ay) > abs(bx - ax) ? 1 : 0;
  float x0 = takas ? ay : ax, x1 = takas ? by : bx;
  float y0 = takas ? ax : ay, y1 = takas ? cx : cy;
  if (fabsf(x1 - x0) < 300 || fabsf(y1 - y0) < 300) {
    tft.fillRect(0, 0, 320, 240, BG);
    ayarYazi("Ayar olmadı, tekrar dene", 120, R(0xe0685a));
    delay(2500);
    if (deneme < 2) dokunmaAyari(deneme + 1);
    return;
  }
  dkTakas = takas; dkX0 = x0; dkX1 = x1; dkY0 = y0; dkY1 = y1;
  ayar.putInt("dkTakas", dkTakas);
  ayar.putFloat("dkX0", dkX0); ayar.putFloat("dkX1", dkX1); ayar.putFloat("dkY0", dkY0); ayar.putFloat("dkY1", dkY1);
  // Deneme: dokunduğun yerde nokta çıkar
  tft.fillRect(0, 0, 320, 240, BG);
  ayarYazi("Tamam! Şimdi dene:", 100, R(0x7bd88f));
  ayarYazi("dokunduğun yerde nokta çıkmalı", 125, SOLUK, u8g2_font_helvR12_te);
  unsigned long bas = millis();
  while (millis() - bas < 10000) {
    int x, y;
    if (dokunmaOku(x, y)) tft.fillCircle(x, y, 3, R(0xff7eb6));
    delay(15);
  }
}

static void sahneDokun(int sx, int sy) {
  int x = (sx - 1) / OLCEK, y = sy / OLCEK;
  if (icinde(vOyun, x, y)) { if (oyunVar && !oyunSonuc) oyunAc(); else if (oyunVar && oyunBildirim) oyunAc(); else oyunBaslat(KECI_TAS); return; }
  if (y < 21) { if (!mektuplar.empty()) mektupAc(); return; }   // saatin olduğu üst kısım: mektup varsa açar
  for (auto& v : vYildizlar) if (icinde(v, x, y)) { yildizPatlat(v.i); return; }
  for (auto& v : vKakalar) if (icinde(v, x, y)) {
    kakalar.erase(kakalar.begin() + v.i); kediKaydet();
    for (int j = 0; j < 5; j++) pirilti.push_back({v.x + 2 + rastgeleF() * 8, v.y + 2 + rastgeleF() * 6, 0, 0, 6, 0});
    return;
  }
  if (icinde(vKeci, x, y)) {
    for (int k = 0; k < 4; k++) kalpler.push_back({(float)lroundf(vKeci.x + 4 + rastgeleF() * 10), (float)vKeci.y + 4, 0, 0, 14 + k * 3, 0});
    return;
  }
  if (icinde(vKap, x, y)) {
    if (acMi()) { yemekGunu = bugun(); kediKaydet(); kediHal = K_YEMEGE; kediHalBitis = millis() + 20000; }
    return;
  }
  if (!mektuplar.empty() && (icinde(vMektup, x, y) || icinde(vKedi, x, y))) { mektupAc(); return; }
  if (icinde(vKedi, x, y)) {
    if (sevgiGunu != bugun()) { sevgiGunu = bugun(); sevgiSayisi = 0; }
    sevgiSayisi++; sonSevgi = time(nullptr); kediKaydet();
    if (kediHal == K_GEZ) { kediHal = K_SEVILIYOR; kediHalBitis = millis() + 3000; }
    for (int k = 0; k < 4; k++) kalpler.push_back({(float)lroundf(vKedi.x + 5 + rastgeleF() * 12), (float)vKedi.y + 4, 0, 0, 14 + k * 3, 0});
  }
}

// ===================== KURULUM =====================
static void kurulumEkrani(WiFiManager* wmp) {
  tft.fillScreen(BG);
  u8f.setFontMode(1);
  auto orta = [](const char* s, int y, const uint8_t* f, uint16_t c) {
    yaziTipi(f); u8f.setForegroundColor(c); u8f.drawUTF8((320 - u8f.getUTF8Width(s)) / 2, y, s);
  };
  orta("Wi-Fi kurulumu", 36, u8g2_font_helvB18_te, VURGU);
  orta("1) Telefon ya da bilgisayarla bağlan:", 70, u8g2_font_helvR12_te, YAZI);
  orta(KURULUM_AGI, 96, u8g2_font_helvB14_te, R(0xff8fc7));
  String s = "Şifre: " + apSifre;
  orta(s.c_str(), 124, u8g2_font_helvB18_te, R(0xff8fc7));
  orta("2) Açılan sayfada \"Configure WiFi\" seç,", 160, u8g2_font_helvR12_te, YAZI);
  orta("ağı ve şifresini yaz, \"Save\"e bas.", 182, u8g2_font_helvR12_te, YAZI);
  orta("Sayfa açılmazsa tarayıcıda: 192.168.4.1", 206, u8g2_font_helvR10_te, SOLUK);
  // Daha önce bir ağ denendiyse neden bağlanamadığını göster (şifre gösterilmez)
  String ag = wmp->getWiFiSSID(true);
  if (ag.length()) {
    uint8_t d = wmp->getLastConxResult();
    String neden = d == WL_NO_SSID_AVAIL ? "ağ bulunamadı (2,4 GHz açık mı?)" :
                   d == WL_CONNECT_FAILED ? "şifre yanlış olabilir" :
                   d == WL_CONNECTION_LOST ? "bağlantı koptu" : "yanıt yok (" + String(d) + ")";
    String m = "\"" + ag + "\": " + neden;
    orta(m.c_str(), 230, u8g2_font_helvB10_te, R(0xe0685a));
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(ARKA_ISIK, OUTPUT); analogWrite(ARKA_ISIK, 255);
  pinMode(LED_K, OUTPUT); pinMode(LED_Y, OUTPUT); pinMode(LED_M, OUTPUT); ledYak(0, 0, 0);
  tft.init(); tft.setRotation(1); tft.fillScreen(BG);
  u8f.begin(tft);
  dokunSPI.begin(T_CLK, T_MISO, T_MOSI, T_CS);
  dokun.begin(dokunSPI); dokun.setRotation(1);

  ayar.begin("kedisaat", false);
  agAyar.begin("kedisaat2", false);
  kanal = ayar.getString("kanal", ""); isim = ayar.getString("isim", "Gigimi");
  dogum = ayar.getString("dogum", ""); konum = ayar.getString("konum", "41.01,28.98");
  durumYukle();
  keciGunu = ayar.getInt("keciG", 0); keciSayisi = ayar.getInt("keciS", 0);
  oyunYukle();
  dokunmaYukle();
  kediX = ayar.getFloat("kediX", 20);
  apSifre = ayar.getString("apSifre", "");
  if (apSifre.length() != 8) {
    apSifre = "";
    for (int i = 0; i < 8; i++) apSifre += char('0' + esp_random() % 10);
    ayar.putString("apSifre", apSifre);
  }

  // Açılış: kedi ve sürüm
  W = FW; H = FH; tuvalTemizle(BG);
  for (int r = 0; r < KEDI_SATIR; r++) spriteSatir(KEDI_GOVDE[r], 44, 30 + r, false);
  for (int r = 0; r < 2; r++) spriteSatir(KEDI_BACAK[0][r], 44, 30 + KEDI_SATIR + r, false);
  tuvalBas(FH, 0);
  u8f.setFontMode(1); yaziTipi(u8g2_font_helvR12_te); u8f.setForegroundColor(SOLUK);
  String s = "Wi-Fi'ye bağlanıyor...  (sürüm " + String(SURUM) + ")";
  esp_reset_reason_t neden = esp_reset_reason();   // beklenmedik yeniden başlamayı göster (teşhis için)
  const char* nedenYazi = neden == ESP_RST_PANIC ? "hata" : neden == ESP_RST_INT_WDT || neden == ESP_RST_TASK_WDT || neden == ESP_RST_WDT ? "donma" :
                          neden == ESP_RST_BROWNOUT ? "elektrik düştü" : nullptr;
  if (nedenYazi) s += String("  · yeniden başladı: ") + nedenYazi;
  u8f.drawUTF8((320 - u8f.getUTF8Width(s.c_str())) / 2, 180, s.c_str());

  WiFiManager wm;
  delay(300);
  bool sifirla = dokun.touched();
  if (sifirla) { wm.resetSettings(); }   // açılışta ekrana basılı tutarsan Wi-Fi ayarı sıfırlanır
  WiFiManagerParameter pKanal("kanal", "Posta kutusu (ntfy kanal adı)", kanal.c_str(), 64);
  WiFiManagerParameter pIsim("isim", "Arkadaşının adı", isim.c_str(), 32);
  WiFiManagerParameter pDogum("dogum", "Doğum günü (GG.AA, örn 15.01)", dogum.c_str(), 6);
  WiFiManagerParameter pKonum("konum", "Hava durumu konumu (enlem,boylam)", konum.c_str(), 24);
  wm.addParameter(&pKanal); wm.addParameter(&pIsim); wm.addParameter(&pDogum); wm.addParameter(&pKonum);
  wm.setSaveParamsCallback([&]() {
    kanal = pKanal.getValue(); isim = pIsim.getValue(); dogum = pDogum.getValue(); konum = pKonum.getValue();
    kanal.trim(); isim.trim(); dogum.trim(); konum.trim();
    ayar.putString("kanal", kanal); ayar.putString("isim", isim); ayar.putString("dogum", dogum); ayar.putString("konum", konum);
  });
  wm.setAPCallback(kurulumEkrani);
  wm.setConfigPortalTimeout(0);
  wm.setConnectTimeout(30);        // her denemede 30 sn bekle (hotspot geç uyanabiliyor)
  wm.setConnectRetries(3);
  wm.setWiFiAutoReconnect(false);  // kurulum ağı açıkken arka planda ağ aramasın (kurulum ağını bozuyor)
  wm.setCleanConnect(true);
  wm.setTitle("Kedili Saat");
  WiFi.mode(WIFI_STA);
  if (!sifirla && wm.getWiFiIsSaved()) {
    // Kayıtlı ağ var: beklemeden kedili sahneyi aç, ağ arka planda aranır (hotspot kapalıysa da saat çalışır)
    WiFi.setAutoReconnect(true);
    WiFi.begin();
  } else {
    wm.autoConnect(KURULUM_AGI, apSifre.c_str());   // kayıtlı ağ yoksa kurulum ekranı
  }
  WiFi.setAutoReconnect(true);     // bağlandıktan sonra kopunca kendisi yeniden bağlansın
  // Kurulum sayfası kaydettiyse değerleri al
  if (String(pKanal.getValue()).length() && !kanal.length()) { kanal = pKanal.getValue(); ayar.putString("kanal", kanal); }

  configTzTime(SAAT_DILIMI, "pool.ntp.org", "time.google.com", "time.cloudflare.com");

  kilit = xSemaphoreCreateMutex();
  sonIslenen = agAyar.getString("ntfyId", "");
  xTaskCreatePinnedToCore(agGorevi, "ag", 12288, nullptr, 1, nullptr, 0);

  // Dokunma ayarı açılışta kendiliğinden açılmaz (açılışı 30 sn bekletiyordu); iPhone'dan "dokunma" ile açılır.

  tft.fillScreen(BG);
  ustKisimCiz(true);

  if (agAyar.getInt("yeniSurum", 0)) {
    agAyar.putInt("yeniSurum", 0);
    pikselYazi("YENİ SÜRÜM " + String(SURUM) + " YÜKLENDİ!", &YT_SANS);
  } else if (!kanal.length()) {
    pikselYazi("POSTA KUTUSU YOK", &YT_PEMBE);
  }
}

static void anaEkranaDon() {
  kaplama = KP_YOK;
  tft.fillScreen(BG);
  ustKisimCiz(true);
}

int sonParlaklik = 255;
unsigned long sonDokunma = 0, sonKare = 0;
bool basiliydi = false;

void loop() {
  unsigned long ms = millis();

  // Gelen mesajlar
  std::vector<Gelen> yeni;
  xSemaphoreTake(kilit, portMAX_DELAY); yeni.swap(gelenKutusu); xSemaphoreGive(kilit);
  static unsigned long durumZamani = 0;
  uint32_t oncekiYayin = oyunYayinSayisi;
  for (auto& g : yeni) {
    xSemaphoreTake(kilit, portMAX_DELAY); sonIslenen = g.id; xSemaphoreGive(kilit);
    mesajIsle(g);
  }
  // "Ulaştı" bilgisi: arka arkaya gelen mesajlar için tek yayın. Oyun hamlesinde bunu oyun yayını zaten taşır.
  if (!yeni.empty() && oyunYayinSayisi == oncekiYayin) durumZamani = (millis() + 2500) | 1;
  if (durumZamani && (long)(millis() - durumZamani) >= 0) { durumZamani = 0; durumYayinVar = true; }
  if (guncellemeSonuc) {
    pikselYazi(guncellemeSonuc == 1 ? "ZATEN EN YENİ SÜRÜM" : "GÜNCELLEME OLMADI", &YT_PEMBE);
    guncellemeSonuc = 0;
  }

  if (dokunmaAyariIstendi) {
    dokunmaAyariIstendi = false;
    analogWrite(ARKA_ISIK, 255); sonParlaklik = 255;
    dokunmaAyari(); anaEkranaDon(); basiliydi = true;
    return;
  }

  // Keçi misafir (doğum gününde mutlaka)
  if (saatHazir()) {
    struct tm t = simdi();
    bool dg = dogum.length() >= 4 && t.tm_mday == dogum.substring(0, 2).toInt() && t.tm_mon + 1 == dogum.substring(3, 5).toInt();
    keciZamanla(dg);
  }

  // Doğum günü: sabah 8'den sonra bir kez
  if (saatHazir() && dogum.length() >= 4 && kaplama == KP_YOK) {
    struct tm t = simdi();
    int gun = dogum.substring(0, 2).toInt(), ay = dogum.substring(3, 5).toInt();
    if (t.tm_mday == gun && t.tm_mon + 1 == ay && t.tm_hour >= 8 && dogumGosterildi != bugun()) {
      dogumGosterildi = bugun(); ayar.putInt("dogumG", dogumGosterildi);
      pikselYazi("İYİ Kİ DOĞDUN" + String(isim.length() ? " " + isim : "") + "!", &YT_PEMBE);
      mektupGeldi("İyi ki doğdun" + String(isim.length() ? " " + isim : "") + "! 🎂", time(nullptr));
    }
  }

  // Dokunma (basılınca bir kez)
  int dx, dy;
  bool basili = dokunmaOku(dx, dy);
  if (basili && !basiliydi && ms - sonDokunma > 250) {
    sonDokunma = ms;
    ledBildirim = LED_YOK;   // dokununca bildirim ışığı söner
    if (sonParlaklik != 255) { analogWrite(ARKA_ISIK, 255); sonParlaklik = 255; }   // gece kısıksa parlar, dokunuş yine işlenir
    if (kaplama == KP_MEKTUP) {
      if (mektupFaz == 2) { mektuplar.erase(mektuplar.begin()); mektupKaydet(); anaEkranaDon(); }
    } else if (kaplama == KP_OYUN) {
      oyunDokun(dx, dy);
    } else if (kaplama != KP_YOK) {
      anaEkranaDon();
    } else {
      sahneDokun(dx, dy);
    }
  }
  basiliydi = basili;

  // Çizim
  if (kaplama == KP_YOK) {
    ustKisimCiz(false);
    if (ms - sonKare >= 125) { sonKare = ms; sahneCiz(); seritBindir = true; tuvalBas(FH, 0); seritBindir = false; }
    static unsigned long sonKonumKayit = 0;
    if (ms - sonKonumKayit > 60000) { sonKonumKayit = ms; ayar.putFloat("kediX", kediX); }
  } else if (kaplama == KP_MEKTUP) {
    unsigned long g = millis() - kpBaslangic;
    if (mektupFaz == 0) {
      if (kpKare == 0) { W = FW; H = FH; zarfCiz(0); tuvalBas(FH, 0); kpKare = 1; }
      if (g > 1100) mektupFaz = 1;
    } else if (mektupFaz == 1) {
      if (ms - sonKare >= 70) {
        sonKare = ms; kapakAcilma = min(1.0f, kapakAcilma + 0.1f);
        W = FW; H = FH; zarfCiz(kapakAcilma); tuvalBas(FH, 0);
        if (kapakAcilma >= 1 && g > 2000) { mektupFaz = 2; kagitCiz(); }
      }
    } else if (ms - sonKare >= 45) {
      sonKare = ms; mektupHarfYaz();
    }
  } else if (kaplama == KP_OYUN) {
    if (oyunDegisti) { oyunDegisti = false; oyunCiz(); }
    // 30 dk hamle yoksa kapanır. Dikkat: 'ms' döngü başında alındı, oyun bu turda başladıysa ondan büyük olur;
    // bu yüzden taze millis() ile bakılır (eskiden oyun açılır açılmaz kapanıyordu).
    if (millis() - oyunSonHamle > 30UL * 60 * 1000) oyunGizle();   // oyun silinmez
  } else if (ms - sonKare >= 100) {
    sonKare = ms; kpKare++;
    W = FW; H = FH;
    if (kaplama == KP_KALP) kalpCiz();
    else if (kaplama == KP_KELEBEK) kelebekCiz();
    else if (kaplama == KP_YAZI) yaziCiz();
    tuvalBas(FH, 0);
  }

  { struct tm lt = simdi(); ledGuncelle(saatHazir() && (lt.tm_hour >= 23 || lt.tm_hour < 7)); }

  // Gece 23:00 - 07:00 ekran kısılır (dokununca 1 dakika parlar)
  static unsigned long sonParlakKontrol = 0;
  if (ms - sonParlakKontrol > 5000 && saatHazir()) {
    sonParlakKontrol = ms;
    struct tm t = simdi();
    bool gece = t.tm_hour >= 23 || t.tm_hour < 7;
    int hedef = (gece && kaplama == KP_YOK && ms - sonDokunma > 60000) ? 90 : 255;
    if (hedef != sonParlaklik) { analogWrite(ARKA_ISIK, hedef); sonParlaklik = hedef; }
  }
  delay(5);
}
