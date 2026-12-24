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

#define SURUM 7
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
// Dokunma ayarı: ekranda x=20/300 ve y=20/220 noktalarındaki ham değerler (cihazda ayarlanıp saklanır)
int dkTakas = 0;                         // 1: ham x/y eksenleri yer değiştirmiş
float dkX0 = 419, dkX1 = 3481, dkY0 = 537, dkY1 = 3503;
bool dokunmaAyariIstendi = false;

TFT_eSPI tft;
U8g2_for_TFT_eSPI u8f;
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
static void tuvalBas(int satir, int y0) {
  static uint16_t serit[FW * OLCEK * OLCEK];
  tft.setSwapBytes(true);
  for (int y = 0; y < satir; y++) {
    uint16_t* s = serit;
    for (int x = 0; x < FW; x++) { uint16_t c = fb[y][x]; *s++ = c; *s++ = c; *s++ = c; }
    memcpy(serit + FW * OLCEK, serit, FW * OLCEK * 2);
    memcpy(serit + FW * OLCEK * 2, serit, FW * OLCEK * 2);
    tft.pushImage(1, y0 + y * OLCEK, FW * OLCEK, OLCEK, serit);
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

static void ustKisimCiz(bool tamami) {
  struct tm t = simdi();
  if (!saatHazir()) {
    // Kartta pilli saat yok: internet gelene kadar yanlış saat göstermek yerine bekleme yazısı
    static int sonDurum = -1;
    int durum = WiFi.status() == WL_CONNECTED ? 1 : 0;
    if (tamami || durum != sonDurum) {
      sonDurum = durum;
      tft.fillRect(0, 0, 320, SAHNE_Y, BG);
      u8f.setFontMode(1);
      u8f.setFont(u8g2_font_helvR14_te); u8f.setForegroundColor(SOLUK);
      const char* s = durum ? "Saat ayarlanıyor..." : "İnternet bekleniyor...";
      u8f.drawUTF8((320 - u8f.getUTF8Width(s)) / 2, 45, s);
      if (!durum) {
        u8f.setFont(u8g2_font_helvR10_te);
        const char* s2 = "Wi-Fi değiştiyse: ekrana basılı tutup fişe tak";
        u8f.drawUTF8((320 - u8f.getUTF8Width(s2)) / 2, 72, s2);
      }
    }
    return;
  }
  bool nokta = t.tm_sec % 2 == 0;
  if (tamami || t.tm_min != cizilenDakika) {
    tft.fillRect(0, 0, 320, SAHNE_Y, BG);
    int rak[4] = {t.tm_hour / 10, t.tm_hour % 10, t.tm_min / 10, t.tm_min % 10};
    int konum[4] = {0, 6, 14, 20};
    for (int i = 0; i < 4; i++)
      for (int y = 0; y < 7; y++) for (int k = 0; k < 5; k++)
        if (RAKAM[rak[i]][y][k] == '1')
          tft.fillRect(SAAT_X + (konum[i] + k) * SAAT_OLCEK, SAAT_Y + y * SAAT_OLCEK, SAAT_OLCEK, SAAT_OLCEK, YAZI);
    String tarih = String(t.tm_mday) + " " + AYLAR[t.tm_mon] + " " + String(t.tm_year + 1900) + "  ";
    String gun = GUNLER[t.tm_wday];
    u8f.setFontMode(1);
    u8f.setFont(u8g2_font_helvR14_te);
    int w1 = u8f.getUTF8Width(tarih.c_str()), w2 = u8f.getUTF8Width(gun.c_str());
    int x = (320 - w1 - w2) / 2;
    u8f.setForegroundColor(YAZI); u8f.drawUTF8(x, 88, tarih.c_str());
    u8f.setForegroundColor(VURGU); u8f.drawUTF8(x + w1, 88, gun.c_str());
    cizilenDakika = t.tm_min;
    cizilenNokta = !nokta;
  }
  if (nokta != cizilenNokta) {
    uint16_t c = nokta ? VURGU : BG;
    tft.fillRect(SAAT_X + 12 * SAAT_OLCEK, SAAT_Y + 2 * SAAT_OLCEK, SAAT_OLCEK, SAAT_OLCEK, c);
    tft.fillRect(SAAT_X + 12 * SAAT_OLCEK, SAAT_Y + 4 * SAAT_OLCEK, SAAT_OLCEK, SAAT_OLCEK, c);
    cizilenNokta = nokta;
  }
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
  }
  return 0;
}
const char* KEDI_GOVDE[9] = {
  "..........b.....b.", "..........bi...ib.", "b.........bbbbbbb.", "b.........bebbbeb.", ".b......kkbwwnwwbk",
  ".b.bbbbbbkbbwwwbbk", "..bbdbbdbbbbbbbb..", "..bbbdbbdbbbwwwb..", "..bbbbbbbbbbbbbb.."};
const char* KEDI_BACAK[2][2] = {{"...b.b.....b.b....", "...w.w.....w.w...."}, {"..b...b...b...b...", "..w...w...w...w..."}};
const char* KEDI_UYUR[6] = {"....b...b.....", "...bbbbbb.....", "..bbkbbkbbbbb.", ".bbbbnbbbdbbbb", "bbbbbbbbbbdbbb", ".bbbbbbbbbbbb."};

static void spriteSatir(const char* sat, int x, int y, bool ayna, bool gozKapali = false) {
  int n = strlen(sat);
  for (int c = 0; c < n; c++) {
    char ch = sat[ayna ? n - 1 - c : c];
    if (gozKapali && ch == 'e') ch = 'k';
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
uint32_t kare = 0;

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

static void sanalKedi(const Evre& e, Hava hv, int zemin, int ag, int ev) {
  time_t simdiT = time(nullptr);
  unsigned long ms = millis();
  if (sonKaka == 0) { sonKaka = simdiT; kediKaydet(); }
  while (saatHazir() && simdiT - sonKaka > 4 * 3600) {
    sonKaka += 4 * 3600;
    if (kakalar.size() < 4) kakalar.push_back(0.1f + rastgeleF() * 0.75f);
    kediKaydet();
  }
  int solSinir = 4, sagSinir = (int)lroundf(W * 0.72f) - 20;

  // Mama kabı
  int kx0 = ag + 9, ky0 = zemin - 3;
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
    gx = (int)lroundf(kediX); w = 18; h = 11; gy = zemin - h;
    bool duruyor = kediHal == K_YIYOR || kediHal == K_ICIYOR || kediHal == K_SEVILIYOR || (kediHal == K_MEKTUP && kediX == mektupHedef);
    int bacak = duruyor ? 0 : (kare / 2) % 2;
    bool gozKapali = kediHal == K_SEVILIYOR || (kediHal == K_YIYOR && kare % 4 < 2);
    bool ayna = kediYon < 0;
    for (int r = 0; r < 9; r++) spriteSatir(KEDI_GOVDE[r], gx, gy + r, ayna, r == 3 && gozKapali);
    for (int r = 0; r < 2; r++) spriteSatir(KEDI_BACAK[bacak][r], gx, gy + 9 + r, ayna);
    if (kediHal == K_YIYOR && kare % 6 == 0) pirilti.push_back({(float)gx + 17, (float)gy + 7, 0, 0, 4, 0});
    if (kediHal == K_ICIYOR && kare % 4 == 0) p(R(0x9fdcff), gx + 18, gy + 9);
  }
  vKedi = {gx - 3, gy - 4, w + 6, h + 7, 0};

  // Ağzındaki zarf
  vMektup = {0, 0, 0, 0, 0};
  if (kediHal == K_MEKTUP) {
    bool vardi = kediX == mektupHedef;
    int zx = kediYon < 0 ? gx - 5 : gx + 13, zy = gy + 5 + (!vardi && kare % 4 < 2 ? 1 : 0);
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

// ===================== MANZARA =====================
static void sahneCiz() {
  kare++;
  W = FW; H = 48;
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
      int gx = (int)lroundf(4 + gunesT * (W - 12)), gy = (int)lroundf(zemin - 8 - sinf(PI * gunesT) * (zemin - 14));
      p(R(0xffd75e), gx + 1, gy, 4, 6); p(R(0xffd75e), gx, gy + 1, 6, 4); p(R(0xfff3b0), gx + 1, gy + 1, 2, 2);
    } else {
      float ayT = fmodf(h + 24 - 19, 24) / 11;
      float m = min(1.0f, ayT);
      int ax = (int)lroundf(4 + m * (W - 12)), ay = (int)lroundf(zemin - 8 - sinf(PI * m) * (zemin - 14));
      ayCiz(ax - 1, ay - 1);
    }
  }

  int bulutSay = hv == H_ACIK ? 1 : hv == H_BULUT ? 5 : kapali ? 7 : 3;
  if (e.ad != GECE || hv == H_BULUT || kapali) {
    for (int b = 0; b < bulutSay; b++) {
      int bx = (int)lroundf(fmodf(kare * (0.15f + (b % 3) * 0.05f) + b * 37, W + 30)) - 15, by = 3 + (b * 5) % 18;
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

  int ag = (int)lroundf(W * 0.18f);
  p(R(0x6b4423), ag, zemin - 6, 2, 6);
  uint16_t yaprak = e.ad == GECE ? R(0x1f4a33) : R(0x3e8f45);
  p(yaprak, ag - 4, zemin - 13, 10, 6); p(yaprak, ag - 2, zemin - 15, 6, 10);
  p(e.ad == GECE ? R(0x2b5e40) : R(0x58b45d), ag - 2, zemin - 13, 2, 2);

  int ev = (int)lroundf(W * 0.72f);
  p(R(0xc9b79c), ev, zemin - 9, 14, 9);
  for (int r = 0; r < 5; r++) p(R(0xa8473b), ev - 1 + r, zemin - 10 - r, 16 - r * 2, 1);
  p(R(0x5a3a28), ev + 2, zemin - 6, 3, 6);
  bool isikYanik = e.ad == GECE || e.ad == AKSAM;
  p(isikYanik ? R(0xffd75e) : R(0x7fb6d9), ev + 8, zemin - 7, 4, 3);
  if (isikYanik) p(R(0xfff3b0), ev + 8, zemin - 7);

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
  if (WiFi.status() != WL_CONNECTED) p(R(0xe0685a), W - 3, 1, 2, 2);
}

// ===================== KAPLAMALAR (kalp, kelebek, piksel yazı, mektup) =====================
enum Kaplama { KP_YOK, KP_KALP, KP_KELEBEK, KP_YAZI, KP_MEKTUP };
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
  out.clear(); u8f.setFont(font);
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
  u8f.setFontMode(1); u8f.setFont(u8g2_font_helvR08_te); u8f.setForegroundColor(R(0x8a6a44));
  u8f.drawUTF8(296 - u8f.getUTF8Width(b), 26, b);
  u8f.setForegroundColor(R(0xe8334a)); u8f.drawUTF8(30, 220, "Kapatmak için dokun");
}
// Kâğıda bir harf daha yazar; bittiyse false döner
static bool mektupHarfYaz() {
  if (mkSatir >= (int)mkSatirlar.size()) return false;
  u8f.setFont(mkFont); u8f.setForegroundColor(R(0x3b2a1a)); u8f.setFontMode(1);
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
      WiFiClientSecure c; guvenli(c);
      httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
      httpUpdate.rebootOnUpdate(false);
      t_httpUpdate_return r = httpUpdate.update(c, GUNCELLEME_ADRESI);
      if (r == HTTP_UPDATE_OK) { agAyar.putInt("yeniSurum", 1); delay(500); ESP.restart(); }
      guncellemeSonuc = r == HTTP_UPDATE_NO_UPDATES ? 1 : 2;
      guncellemeIstendi = false;
    }
    if (kanal.length() && (sonNtfy == 0 || millis() - sonNtfy > 8000)) { sonNtfy = millis(); ntfySorgula(sonId); }
    if (sonHava == 0 || millis() - sonHava > 30UL * 60 * 1000) { sonHava = millis(); havaSorgula(); }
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

static void mesajIsle(const Gelen& g) {
  String t = g.metin; t.trim();
  if (!t.length()) return;
  bool taze = !g.zaman || time(nullptr) - g.zaman < 120;
  String k = kucuk(t), kalan;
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
  u8f.setFontMode(1); u8f.setFont(font); u8f.setForegroundColor(renk);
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
  int x = (sx - 1) / OLCEK, y = (sy - SAHNE_Y) / OLCEK;
  for (auto& v : vYildizlar) if (icinde(v, x, y)) { yildizPatlat(v.i); return; }
  for (auto& v : vKakalar) if (icinde(v, x, y)) {
    kakalar.erase(kakalar.begin() + v.i); kediKaydet();
    for (int j = 0; j < 5; j++) pirilti.push_back({v.x + 2 + rastgeleF() * 8, v.y + 2 + rastgeleF() * 6, 0, 0, 6, 0});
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
    u8f.setFont(f); u8f.setForegroundColor(c); u8f.drawUTF8((320 - u8f.getUTF8Width(s)) / 2, y, s);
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
  tft.init(); tft.setRotation(1); tft.fillScreen(BG);
  u8f.begin(tft);
  dokunSPI.begin(T_CLK, T_MISO, T_MOSI, T_CS);
  dokun.begin(dokunSPI); dokun.setRotation(1);

  ayar.begin("kedisaat", false);
  agAyar.begin("kedisaat2", false);
  kanal = ayar.getString("kanal", ""); isim = ayar.getString("isim", "");
  dogum = ayar.getString("dogum", ""); konum = ayar.getString("konum", "41.01,28.98");
  durumYukle();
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
  for (int r = 0; r < 9; r++) spriteSatir(KEDI_GOVDE[r], 44, 30 + r, false);
  for (int r = 0; r < 2; r++) spriteSatir(KEDI_BACAK[0][r], 44, 39 + r, false);
  tuvalBas(FH, 0);
  u8f.setFontMode(1); u8f.setFont(u8g2_font_helvR12_te); u8f.setForegroundColor(SOLUK);
  String s = "Wi-Fi'ye bağlanıyor...  (sürüm " + String(SURUM) + ")";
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
  xTaskCreatePinnedToCore(agGorevi, "ag", 12288, nullptr, 1, nullptr, 0);

  if (!ayar.isKey("dkX0")) dokunmaAyari();   // ilk açılışta bir kez dokunma ayarı

  tft.fillScreen(BG);
  tft.drawRect(0, SAHNE_Y - 1, 320, 240 - SAHNE_Y + 1, CERCEVE);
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
  tft.drawRect(0, SAHNE_Y - 1, 320, 240 - SAHNE_Y + 1, CERCEVE);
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
  for (auto& g : yeni) mesajIsle(g);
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
    if (sonParlaklik != 255) { analogWrite(ARKA_ISIK, 255); sonParlaklik = 255; }
    else if (kaplama == KP_MEKTUP) {
      if (mektupFaz == 2) { mektuplar.erase(mektuplar.begin()); mektupKaydet(); anaEkranaDon(); }
    } else if (kaplama != KP_YOK) {
      anaEkranaDon();
    } else if (dy >= SAHNE_Y) {
      sahneDokun(dx, dy);
    } else if (!mektuplar.empty()) {
      mektupAc();
    }
  }
  basiliydi = basili;

  // Çizim
  if (kaplama == KP_YOK) {
    ustKisimCiz(false);
    if (ms - sonKare >= 125) { sonKare = ms; sahneCiz(); tuvalBas(48, SAHNE_Y); }
    static unsigned long sonKonumKayit = 0;
    if (ms - sonKonumKayit > 60000) { sonKonumKayit = ms; ayar.putFloat("kediX", kediX); }
  } else if (kaplama == KP_MEKTUP) {
    unsigned long g = ms - kpBaslangic;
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
  } else if (ms - sonKare >= 100) {
    sonKare = ms; kpKare++;
    W = FW; H = FH;
    if (kaplama == KP_KALP) kalpCiz();
    else if (kaplama == KP_KELEBEK) kelebekCiz();
    else if (kaplama == KP_YAZI) yaziCiz();
    tuvalBas(FH, 0);
  }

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
