/*
  DOGUM GUNU SAATI  (surum 2)
  ---------------------------
  ESP32-2432S028R (Cheap Yellow Display, 2.8") icin kisisellestirilebilir masaustu ekran.

  Ekranlar (ekrana dokununca sirayla degisir):
    1) SAAT      : buyuk saat, tarih, secilen tema ve arka plan deseni
    2) FOTOGRAF  : yuklenen kedi fotograflari, kosede kucuk saat
    3) LISTE     : Bekir'in mesajlari ve/veya kendi notlari

  - Bekir telefondan ntfy ile mesaj gonderir, mesaj emojisiyle hemen ekranda acilir.
  - Arkadasin, ayni Wi-Fi'deyken telefonundan http://saat.local adresini acar:
      * kedi fotografi yukler,
      * kendine not / hatirlatici ekler (saati gelince ekranda acilir),
      * hangi mesajlarin gorunecegini secer (Bekir'in / kendi notlari / ikisi),
      * gorunumu secer: renk temasi, saat fontu, yazi fontu, arka plan deseni.

  Gerekli kutuphaneler (Arduino IDE > Kutuphane Yoneticisi):
    TFT_eSPI (Bodmer), U8g2_for_TFT_eSPI (Bodmer), XPT2046_Touchscreen (Paul Stoffregen),
    WiFiManager (tzapu), ArduinoJson (Benoit Blanchon)
  Tools > Partition Scheme: "Huge APP (3MB No OTA/1MB SPIFFS)"
*/

#include <WiFi.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <U8g2_for_TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <vector>
#include <time.h>
#include "foto_sayfa.h"

// ======================= KISISELLESTIRME =======================
// 1) Gizli kanal adi: sadece senin bilecegin, tahmin edilemez bir ad sec.
const char* NTFY_KANAL     = "BURAYA-GIZLI-KANAL-ADI";
// 2) Mesajlarda gorunecek gonderen adi
const char* GONDEREN       = "Bekir";
// 3) Arkadasinin dogum gunu (ay, gun) ve adi
const int   DOGUM_AY       = 1;
const int   DOGUM_GUN      = 15;
const char* ARKADAS_ADI    = "Arkadaşım";
// 4) Gece modu: bu saatler arasinda ekran kisik olur
const int   GECE_BASLA     = 23;
const int   GECE_BITIS     = 7;
const int   PARLAK_GUNDUZ  = 255;
const int   PARLAK_GECE    = 25;
// 5) Telefondan acilacak adres: http://<AD>.local
const char* CIHAZ_ADI      = "saat";
// Kurulum sirasinda ekranin actigi Wi-Fi aginin adi
const char* KURULUM_AGI    = "Dogum-Gunu-Saati";
// ===============================================================

#define SAAT_DILIMI "<+03>-3"
#define XPT2046_IRQ  36
#define XPT2046_MOSI 32
#define XPT2046_MISO 39
#define XPT2046_CLK  25
#define XPT2046_CS   33
#define ARKA_ISIK    21

const int FOTO_W = 320, FOTO_H = 240;
const size_t FOTO_BOYUT = FOTO_W * FOTO_H * 2;
const int MAKS_FOTO = 4;
const int MAKS_MESAJ = 15;
const int MAKS_NOT = 25;

TFT_eSPI tft;
U8g2_for_TFT_eSPI u8f;
SPIClass dokunSPI(VSPI);
XPT2046_Touchscreen dokun(XPT2046_CS, XPT2046_IRQ);
Preferences ayarlar;
WebServer sunucu(80);

// ---------------------------------------------------------------
// GORUNUM KUTUPHANESI
// ---------------------------------------------------------------
static uint16_t rgb(uint32_t c) {
  return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
}

struct Tema {
  const char* ad;
  uint32_t arka, desen, saat, tarih, vurgu, bant, bantYazi;
};
const Tema TEMALAR[] = {
  {"Pembe Rüya",  0xFCE4EC, 0xF8BBD0, 0xAD1457, 0x6D3B52, 0xF06292, 0xF8BBD0, 0x3B1D2B},
  {"Lila",        0xEDE7F6, 0xD1C4E9, 0x5E35B1, 0x4A3A6A, 0x9575CD, 0xD1C4E9, 0x2E1F4A},
  {"Mint",        0xE0F2F1, 0xB2DFDB, 0x00796B, 0x2F4F4A, 0xF06292, 0xB2DFDB, 0x16332F},
  {"Bulut",       0xFFFFFF, 0xECEFF1, 0x37474F, 0x607D8B, 0xF48FB1, 0xECEFF1, 0x263238},
  {"Gece",        0x120A1E, 0x2A1840, 0xFFFFFF, 0xCDB4E6, 0xF06292, 0x2A1840, 0xFFFFFF},
  {"Gün Batımı",  0x3E1F47, 0x5C2A58, 0xFFD3A5, 0xFFB199, 0xFF7F7F, 0x5C2A58, 0xFFE8D6},
  {"Yılbaşı",     0x0F3B2E, 0x1B5E45, 0xFFFFFF, 0xF4D58D, 0xE53935, 0x1B5E45, 0xFFFFFF},
  {"Cozy Kahve",  0x3E2C23, 0x5A4034, 0xFBE9D7, 0xE0C3A5, 0xE8A87C, 0x5A4034, 0xFBE9D7},
};
const int TEMA_SAYISI = sizeof(TEMALAR) / sizeof(TEMALAR[0]);

struct SaatFontu { const char* ad; const uint8_t* font; };
const SaatFontu SAAT_FONTLARI[] = {
  {"Modern",   u8g2_font_logisoso62_tn},
  {"Yuvarlak", u8g2_font_fub49_tn},
  {"Klasik",   u8g2_font_osb41_tn},
  {"Daktilo",  u8g2_font_inb53_mn},
  {"Dijital",  u8g2_font_7Segments_26x42_mn},
};
const int SAAT_FONT_SAYISI = sizeof(SAAT_FONTLARI) / sizeof(SAAT_FONTLARI[0]);

// Yazi fontlari: buyukten kucuge 5 kalin + 3 normal boy. Hepsi Turkce harf destekler.
struct YaziFontu { const char* ad; const uint8_t* b[5]; const uint8_t* r[3]; };
const YaziFontu YAZI_FONTLARI[] = {
  {"Sade",   {u8g2_font_helvB24_te, u8g2_font_helvB18_te, u8g2_font_helvB14_te, u8g2_font_helvB12_te, u8g2_font_helvB10_te},
             {u8g2_font_helvR14_te, u8g2_font_helvR10_te, u8g2_font_helvR08_te}},
  {"Klasik", {u8g2_font_ncenB24_te, u8g2_font_ncenB18_te, u8g2_font_ncenB14_te, u8g2_font_ncenB12_te, u8g2_font_ncenB10_te},
             {u8g2_font_ncenR14_te, u8g2_font_ncenR10_te, u8g2_font_ncenR08_te}},
  {"Retro",  {u8g2_font_t0_22b_te, u8g2_font_t0_18b_te, u8g2_font_t0_16b_te, u8g2_font_t0_14b_te, u8g2_font_t0_12b_te},
             {u8g2_font_t0_16_te, u8g2_font_t0_12_te, u8g2_font_t0_11_te}},
};
const int YAZI_FONT_SAYISI = sizeof(YAZI_FONTLARI) / sizeof(YAZI_FONTLARI[0]);

enum Desen { D_DUZ, D_KALP, D_YILDIZ, D_PATI, D_KELEBEK, D_PUANTIYE, D_CICEK, D_KAR, D_CAM, D_KAHVE, D_SAYI };
const char* DESEN_ADLARI[] = {"Düz", "Kalpler", "Yıldızlar", "Pati izleri", "Kelebekler",
                              "Puantiye", "Çiçekler", "Kar taneleri", "Çam ağaçları", "Kahve ve kalp"};

int secTema = 0, secSaatFont = 0, secYaziFont = 0, secDesen = D_KALP;
int gosterModu = 0;   // 0: ikisi, 1: sadece Bekir'in mesajlari, 2: sadece kendi notlarim
int anaEkran = 0;     // 0: saat, 1: fotograf

#define T (TEMALAR[secTema])
#define YF (YAZI_FONTLARI[secYaziFont])

// ---------------------------------------------------------------
// Veri
// ---------------------------------------------------------------
enum Ikon { IK_YOK, IK_KALP, IK_PASTA, IK_GULEN, IK_YILDIZ, IK_CICEK, IK_PARTI,
            IK_GUNES, IK_AY, IK_KAHVE, IK_HEDIYE, IK_OPUCUK, IK_UZGUN, IK_KEDI, IK_KELEBEK, IK_AGAC, IK_KAR };

struct Kayit {          // Bekir'in mesaji ya da arkadasin notu
  uint32_t id = 0;
  String baslik;
  String metin;
  int ikon = IK_YOK;
  time_t zaman = 0;     // olusturma zamani
  time_t hatirlat = 0;  // sadece notlar: hatirlatma zamani (0 = yok)
  bool bitti = false;   // hatirlatma gosterildi mi
};

std::vector<Kayit> mesajlar;   // en yenisi basta
std::vector<Kayit> notlar;     // en yenisi basta
String sonNtfyId;

enum Ekran { E_SAAT, E_FOTO, E_LISTE, E_POPUP };
Ekran ekran = E_SAAT, popupOncesi = E_SAAT;
Kayit popupKayit;
bool popupHatirlatma = false;
bool yeniMesajIsareti = false;

bool tamCiz = true;
int sonDakika = -1, sonSaniye = -1;
int sonParlaklik = -1;
unsigned long sonSorgu = 0, sonDokunma = 0, sonEtkilesim = 0, sonFotoDegisim = 0;
int fotoSira = 0;
const unsigned long SORGU_ARALIGI = 15000;

// ---------------------------------------------------------------
// UTF-8 ve emoji
// ---------------------------------------------------------------
static uint32_t utf8Oku(const String& s, int& i) {
  uint8_t c = s[i];
  uint32_t cp; int ek;
  if (c < 0x80)          { cp = c;        ek = 0; }
  else if (c >> 5 == 6)  { cp = c & 0x1F; ek = 1; }
  else if (c >> 4 == 14) { cp = c & 0x0F; ek = 2; }
  else if (c >> 3 == 30) { cp = c & 0x07; ek = 3; }
  else { i++; return 0xFFFD; }
  i++;
  for (int k = 0; k < ek && i < (int)s.length(); k++, i++) cp = (cp << 6) | (s[i] & 0x3F);
  return cp;
}

static int emojiIkonu(uint32_t cp) {
  switch (cp) {
    case 0x2764: case 0x1F496: case 0x1F495: case 0x1F497: case 0x1F493: case 0x1F49E:
    case 0x1F498: case 0x1F49D: case 0x1F9E1: case 0x1F49B: case 0x1F49A: case 0x1F499:
    case 0x1F49C: case 0x1F60D: case 0x1F970: case 0x1F48C: case 0x1FA77: case 0x1F90D:
      return IK_KALP;
    case 0x1F382: case 0x1F370: case 0x1F9C1: case 0x1F56F: return IK_PASTA;
    case 0x1F60A: case 0x1F642: case 0x1F600: case 0x1F601: case 0x1F603: case 0x1F604:
    case 0x1F602: case 0x1F923: case 0x1F917: case 0x263A: case 0x1F60E: case 0x1F44D:
    case 0x1F609: case 0x1F606: case 0x1F92D: return IK_GULEN;
    case 0x2B50: case 0x1F31F: case 0x2728: case 0x1F4AB: case 0x1F320: return IK_YILDIZ;
    case 0x1F339: case 0x1F338: case 0x1F490: case 0x1F337: case 0x1F33A: case 0x1F33B:
    case 0x1F33C: case 0x1F940: return IK_CICEK;
    case 0x1F389: case 0x1F38A: case 0x1F973: case 0x1F388: return IK_PARTI;
    case 0x2600: case 0x1F31E: case 0x1F305: case 0x1F304: case 0x26C5: return IK_GUNES;
    case 0x1F319: case 0x1F31B: case 0x1F31C: case 0x1F634: case 0x1F4A4: case 0x1F303: return IK_AY;
    case 0x2615: case 0x1F375: case 0x1F9CB: case 0x1F36A: return IK_KAHVE;
    case 0x1F381: case 0x1F380: return IK_HEDIYE;
    case 0x1F618: case 0x1F617: case 0x1F619: case 0x1F61A: case 0x1F48B: return IK_OPUCUK;
    case 0x1F622: case 0x1F62D: case 0x1F614: case 0x1F97A: case 0x1F61E: return IK_UZGUN;
    case 0x1F431: case 0x1F408: case 0x1F638: case 0x1F63A: case 0x1F63B: case 0x1F43E: return IK_KEDI;
    case 0x1F98B: return IK_KELEBEK;
    case 0x1F384: case 0x1F385: case 0x1F936: return IK_AGAC;
    case 0x2744: case 0x26C4: case 0x2603: return IK_KAR;
  }
  return IK_YOK;
}

static int etiketIkonu(const String& t) {
  if (t == "heart" || t == "hearts" || t == "love" || t == "heart_eyes") return IK_KALP;
  if (t == "birthday" || t == "cake") return IK_PASTA;
  if (t == "smile" || t == "smiley" || t == "blush" || t == "joy" || t == "+1") return IK_GULEN;
  if (t == "star" || t == "star2" || t == "sparkles") return IK_YILDIZ;
  if (t == "rose" || t == "tulip" || t == "cherry_blossom" || t == "bouquet") return IK_CICEK;
  if (t == "tada" || t == "partying_face" || t == "confetti_ball") return IK_PARTI;
  if (t == "sunny" || t == "sun" || t == "sun_with_face") return IK_GUNES;
  if (t == "crescent_moon" || t == "moon" || t == "sleeping" || t == "zzz") return IK_AY;
  if (t == "coffee" || t == "tea") return IK_KAHVE;
  if (t == "gift") return IK_HEDIYE;
  if (t == "kissing_heart" || t == "kiss") return IK_OPUCUK;
  if (t == "cry" || t == "sob" || t == "pensive") return IK_UZGUN;
  if (t == "cat" || t == "cat2" || t == "smiley_cat" || t == "paw_prints") return IK_KEDI;
  if (t == "butterfly") return IK_KELEBEK;
  if (t == "christmas_tree" || t == "santa") return IK_AGAC;
  if (t == "snowflake" || t == "snowman") return IK_KAR;
  return IK_YOK;
}

// Fontun gosteremedigi karakterleri temizler, ilk taninan emojiyi ikon olarak dondurur.
static String metniTemizle(const String& girdi, int& ikon) {
  String cikti;
  int i = 0;
  while (i < (int)girdi.length()) {
    int bas = i;
    uint32_t cp = utf8Oku(girdi, i);
    if (cp == '\r') continue;
    if (cp <= 0x17F) {
      for (int k = bas; k < i; k++) cikti += girdi[k];
    } else if (cp == 0x2019 || cp == 0x2018) {
      cikti += '\'';
    } else if (cp == 0x201C || cp == 0x201D) {
      cikti += '"';
    } else {
      int e = emojiIkonu(cp);
      if (e != IK_YOK && ikon == IK_YOK) ikon = e;
    }
  }
  cikti.trim();
  while (cikti.indexOf("  ") >= 0) cikti.replace("  ", " ");
  return cikti;
}

// ---------------------------------------------------------------
// Ikon cizimleri
// ---------------------------------------------------------------
static void kalpCiz(int cx, int cy, int r, uint16_t renk) {
  int k = r / 2;
  tft.fillCircle(cx - k, cy - k / 2, k + 1, renk);
  tft.fillCircle(cx + k, cy - k / 2, k + 1, renk);
  tft.fillTriangle(cx - r - 1, cy - k / 4, cx + r + 1, cy - k / 4, cx, cy + r, renk);
}

static void yildizCiz(int cx, int cy, int r, uint16_t renk) {
  float dis[5][2], ic[5][2];
  for (int i = 0; i < 5; i++) {
    float a1 = -PI / 2 + i * 2 * PI / 5, a2 = a1 + PI / 5;
    dis[i][0] = cx + r * cos(a1);        dis[i][1] = cy + r * sin(a1);
    ic[i][0]  = cx + r * 0.42 * cos(a2); ic[i][1]  = cy + r * 0.42 * sin(a2);
  }
  for (int i = 0; i < 5; i++) {
    int j = (i + 4) % 5;
    tft.fillTriangle(dis[i][0], dis[i][1], ic[i][0], ic[i][1], ic[j][0], ic[j][1], renk);
    tft.fillTriangle(cx, cy, ic[i][0], ic[i][1], ic[j][0], ic[j][1], renk);
  }
}

static void patiCiz(int x, int y, int r, uint16_t c) {
  tft.fillEllipse(x, y, r, r * 85 / 100, c);
  int k = max(2, r * 38 / 100);
  tft.fillCircle(x - r * 105 / 100, y - r * 105 / 100, k, c);
  tft.fillCircle(x - r * 38 / 100, y - r * 150 / 100, k, c);
  tft.fillCircle(x + r * 38 / 100, y - r * 150 / 100, k, c);
  tft.fillCircle(x + r * 105 / 100, y - r * 105 / 100, k, c);
}

static void kelebekCiz(int x, int y, int r, uint16_t c1, uint16_t c2) {
  tft.fillEllipse(x - r * 6 / 10, y - r * 4 / 10, r * 6 / 10, r * 5 / 10, c1);
  tft.fillEllipse(x + r * 6 / 10, y - r * 4 / 10, r * 6 / 10, r * 5 / 10, c1);
  tft.fillEllipse(x - r * 5 / 10, y + r * 4 / 10, r * 4 / 10, r * 35 / 100, c1);
  tft.fillEllipse(x + r * 5 / 10, y + r * 4 / 10, r * 4 / 10, r * 35 / 100, c1);
  if (r > 8) {
    tft.fillCircle(x - r * 6 / 10, y - r * 4 / 10, r / 5, c2);
    tft.fillCircle(x + r * 6 / 10, y - r * 4 / 10, r / 5, c2);
    tft.fillRoundRect(x - max(1, r / 10), y - r * 6 / 10, max(2, r / 5), r * 12 / 10, 2, 0x5145);
  }
}

static void agacCiz(int x, int y, int r, uint16_t c) {
  tft.fillTriangle(x, y - r, x - r * 6 / 10, y, x + r * 6 / 10, y, c);
  tft.fillTriangle(x, y - r * 5 / 10, x - r * 8 / 10, y + r * 6 / 10, x + r * 8 / 10, y + r * 6 / 10, c);
  tft.fillRect(x - max(1, r / 8), y + r * 6 / 10, max(2, r / 4), r / 3, c);
}

static void karCiz(int x, int y, int r, uint16_t c) {
  for (int a = 0; a < 180; a += 60) {
    float rad = a * PI / 180;
    int dx = r * cos(rad), dy = r * sin(rad);
    tft.drawLine(x - dx, y - dy, x + dx, y + dy, c);
    if (r > 8) tft.drawLine(x - dx + 1, y - dy, x + dx + 1, y + dy, c);
  }
  tft.fillCircle(x, y, max(1, r / 5), c);
}

static void kahveCiz(int cx, int cy, int r, uint16_t fincan, uint16_t buhar) {
  tft.fillRoundRect(cx - r * 2 / 3, cy - r / 4, r * 4 / 3, r, max(2, r / 4), fincan);
  tft.drawCircle(cx + r * 2 / 3 + 1, cy + r / 5, max(2, r / 4), fincan);
  for (int k = -1; k <= 1; k += 2)
    for (int y = 0; y < r / 2; y++)
      tft.drawPixel(cx + k * r / 4 + 2 * sin(y / 2.0), cy - r / 3 - y, buhar);
}

static void yuzCiz(int cx, int cy, int r, int tip) {
  tft.fillCircle(cx, cy, r, 0xFEA0);
  int gx = r / 3, gy = r / 4, gr = max(2, r / 8);
  if (tip == 1) {
    tft.fillCircle(cx - gx, cy - gy, gr, TFT_BLACK);
    tft.fillRect(cx + gx - gr, cy - gy - 1, gr * 2, 3, TFT_BLACK);
    tft.fillCircle(cx + 2, cy + r / 3, max(2, r / 7), TFT_BLACK);
    kalpCiz(cx + r * 3 / 4, cy + r / 2, r / 4, TFT_RED);
    return;
  }
  tft.fillCircle(cx - gx, cy - gy, gr, TFT_BLACK);
  tft.fillCircle(cx + gx, cy - gy, gr, TFT_BLACK);
  for (int t = 0; t < 3; t++)
    for (int a = 20; a <= 160; a += 4) {
      float rad = a * PI / 180; int rr = r * 6 / 10 - t;
      if (tip == 0) tft.drawPixel(cx + rr * cos(rad), cy + rr * sin(rad) * 0.8, TFT_BLACK);
      else          tft.drawPixel(cx + rr * cos(rad), cy + r * 0.75 - rr * sin(rad) * 0.6, TFT_BLACK);
    }
  if (tip == 0) {
    tft.fillCircle(cx - r * 6 / 10, cy + r / 6, r / 7, 0xFC18);
    tft.fillCircle(cx + r * 6 / 10, cy + r / 6, r / 7, 0xFC18);
  } else {
    tft.fillCircle(cx - gx, cy - gy + gr * 3, gr, 0x5D9F);
  }
}

static void kediCiz(int cx, int cy, int r, uint16_t renk) {
  tft.fillTriangle(cx - r, cy - r / 6, cx - r * 7 / 10, cy - r * 11 / 10, cx - r / 4, cy - r * 6 / 10, renk);
  tft.fillTriangle(cx + r, cy - r / 6, cx + r * 7 / 10, cy - r * 11 / 10, cx + r / 4, cy - r * 6 / 10, renk);
  tft.fillCircle(cx, cy, r * 9 / 10, renk);
  tft.fillTriangle(cx - r * 8 / 10, cy - r / 3, cx - r * 65 / 100, cy - r * 9 / 10, cx - r * 35 / 100, cy - r * 6 / 10, 0xFC18);
  tft.fillTriangle(cx + r * 8 / 10, cy - r / 3, cx + r * 65 / 100, cy - r * 9 / 10, cx + r * 35 / 100, cy - r * 6 / 10, 0xFC18);
  int g = max(2, r / 7);
  tft.fillEllipse(cx - r / 3, cy - r / 8, g, g * 3 / 2, TFT_BLACK);
  tft.fillEllipse(cx + r / 3, cy - r / 8, g, g * 3 / 2, TFT_BLACK);
  tft.fillTriangle(cx - g, cy + r / 6, cx + g, cy + r / 6, cx, cy + r / 6 + g, 0xF8B2);
  for (int k = -1; k <= 1; k += 2) {
    tft.drawLine(cx + k * r / 4, cy + r / 4, cx + k * r * 11 / 10, cy + r / 6, 0x7BEF);
    tft.drawLine(cx + k * r / 4, cy + r / 3, cx + k * r * 11 / 10, cy + r * 4 / 10, 0x7BEF);
  }
}

// arka: ikonun cizildigi zemin rengi (ay ve gunes ikonlari icin gerekli)
static void ikonCiz(int ikon, int cx, int cy, int r, uint16_t arka) {
  switch (ikon) {
    case IK_KALP:   kalpCiz(cx, cy, r, TFT_RED); kalpCiz(cx - r / 3, cy - r / 3, r / 6, 0xFDF7); break;
    case IK_YILDIZ: yildizCiz(cx, cy, r, 0xFEA0); break;
    case IK_GULEN:  yuzCiz(cx, cy, r, 0); break;
    case IK_OPUCUK: yuzCiz(cx, cy, r, 1); break;
    case IK_UZGUN:  yuzCiz(cx, cy, r, 2); break;
    case IK_KEDI:   kediCiz(cx, cy, r, 0xFDB8); break;
    case IK_KELEBEK: kelebekCiz(cx, cy, r, 0xC5BE, 0xF8B2); break;
    case IK_AGAC: {
      agacCiz(cx, cy, r, 0x2D86);
      yildizCiz(cx, cy - r, max(3, r / 5), 0xFEA0);
      tft.fillCircle(cx - r / 4, cy - r / 6, max(2, r / 10), TFT_RED);
      tft.fillCircle(cx + r / 4, cy + r / 4, max(2, r / 10), 0xFEA0);
      break;
    }
    case IK_KAR: karCiz(cx, cy, r, 0xBF7F); break;
    case IK_KAHVE: kahveCiz(cx, cy, r, TFT_WHITE, 0xBDF7); break;
    case IK_PASTA: {
      int w = r * 2, h = r;
      tft.fillRoundRect(cx - r, cy - h / 4, w, h, max(2, r / 6), 0xFBB6);
      tft.fillRect(cx - r, cy - h / 4, w, h / 4, TFT_WHITE);
      for (int x = cx - r + 6; x < cx + r - 4; x += max(6, r / 3)) tft.fillCircle(x, cy, max(1, r / 10), 0xF800);
      for (int k = -1; k <= 1; k++) {
        int x = cx + k * r / 2;
        tft.fillRect(x - 1, cy - h / 4 - r / 2, max(2, r / 7), r / 2, 0x7DFF);
        tft.fillCircle(x, cy - h / 4 - r / 2 - max(2, r / 9), max(2, r / 9), 0xFD20);
      }
      break;
    }
    case IK_CICEK: {
      tft.fillRect(cx - 2, cy, 4, r, 0x2DA5);
      int p = r / 3;
      for (int a = 0; a < 360; a += 60) {
        float rad = a * PI / 180;
        tft.fillCircle(cx + p * 1.3 * cos(rad), cy - p + p * 1.3 * sin(rad), p, 0xF8B2);
      }
      tft.fillCircle(cx, cy - p, p * 0.8, 0xFEA0);
      break;
    }
    case IK_PARTI: {
      tft.fillTriangle(cx - r, cy + r, cx - r / 4, cy - r / 3, cx + r / 3, cy + r / 3, 0xFEA0);
      uint16_t renkler[] = {0xF800, 0x07E0, 0x001F, 0xFFE0, 0xF81F, 0x07FF};
      for (int i = 0; i < 14; i++)
        tft.fillRect(cx - r / 6 + (i * 37) % (r + r / 2), cy - r + (i * 53) % r, max(2, r / 7), max(2, r / 7), renkler[i % 6]);
      break;
    }
    case IK_GUNES: {
      for (int a = 0; a < 360; a += 30) {
        float rad = a * PI / 180;
        tft.drawWideLine(cx + r * 0.65 * cos(rad), cy + r * 0.65 * sin(rad),
                         cx + r * cos(rad), cy + r * sin(rad), max(2, r / 9), 0xFD20, arka);
      }
      tft.fillCircle(cx, cy, r / 2, 0xFEA0);
      break;
    }
    case IK_AY: {
      tft.fillCircle(cx, cy, r * 3 / 4, 0xFF9A);
      tft.fillCircle(cx + r / 3, cy - r / 4, r * 3 / 4 - 2, arka);
      yildizCiz(cx + r * 3 / 4, cy + r / 3, max(3, r / 5), TFT_WHITE);
      break;
    }
    case IK_HEDIYE: {
      tft.fillRect(cx - r * 3 / 4, cy - r / 4, r * 3 / 2, r, 0xF800);
      tft.fillRect(cx - r * 5 / 6, cy - r / 2, r * 5 / 3, r / 4, 0xF9A6);
      tft.fillRect(cx - max(2, r / 9), cy - r / 2, max(4, r / 4), r * 5 / 4, 0xFEA0);
      tft.fillCircle(cx - r / 4, cy - r / 2 - r / 6, r / 5, 0xFEA0);
      tft.fillCircle(cx + r / 4, cy - r / 2 - r / 6, r / 5, 0xFEA0);
      break;
    }
    default: { // zarf
      tft.fillRoundRect(cx - r, cy - r * 2 / 3, r * 2, r * 4 / 3, max(2, r / 6), TFT_WHITE);
      tft.drawLine(cx - r, cy - r * 2 / 3, cx, cy + r / 6, 0x8410);
      tft.drawLine(cx + r - 1, cy - r * 2 / 3, cx, cy + r / 6, 0x8410);
      kalpCiz(cx, cy + r / 3, max(3, r / 5), TFT_RED);
    }
  }
}

// ---------------------------------------------------------------
// Arka plan desenleri
// ---------------------------------------------------------------
static void desenCiz(int desen, uint16_t arka, uint16_t c) {
  tft.fillScreen(arka);
  if (desen == D_DUZ) return;
  if (desen == D_PUANTIYE) {
    for (int y = 10; y < 240; y += 24)
      for (int x = ((y / 24) % 2) * 12 + 10; x < 320; x += 24) tft.fillCircle(x, y, 3, c);
    return;
  }
  uint32_t tohum = 12345;   // her seferinde ayni dagilim
  auto rnd = [&](int n) { tohum = tohum * 1103515245 + 12345; return (int)((tohum >> 16) % n); };
  for (int gy = 0; gy < 6; gy++)
    for (int gx = 0; gx < 8; gx++) {
      int x = gx * 40 + 8 + rnd(24);
      int y = gy * 40 + 8 + rnd(24);
      int r = 5 + rnd(4);
      switch (desen) {
        case D_KALP:    kalpCiz(x, y, r, c); break;
        case D_YILDIZ:  yildizCiz(x, y, r + 1, c); break;
        case D_PATI:    patiCiz(x, y + 3, r - 1, c); break;
        case D_KELEBEK: kelebekCiz(x, y, r + 3, c, c); break;
        case D_CICEK:
          for (int a = 0; a < 360; a += 72) {
            float rad = a * PI / 180;
            tft.fillCircle(x + r * 0.7 * cos(rad), y + r * 0.7 * sin(rad), r / 2 + 1, c);
          }
          tft.fillCircle(x, y, 2, arka);
          break;
        case D_KAR:     karCiz(x, y, r + 1, c); break;
        case D_CAM:     agacCiz(x, y, r + 4, c); break;
        case D_KAHVE:
          if ((gx + gy) % 2) kahveCiz(x, y, r + 3, c, c);
          else kalpCiz(x, y, r - 1, c);
          break;
      }
    }
}

// ---------------------------------------------------------------
// Metin yardimcilari
// ---------------------------------------------------------------
static void ortaYaz(const String& s, int y, const uint8_t* font, uint16_t renk, int x0 = 0, int w = 320) {
  u8f.setFont(font);
  u8f.setForegroundColor(renk);
  int sw = u8f.getUTF8Width(s.c_str());
  u8f.drawUTF8(x0 + (w - sw) / 2, y, s.c_str());
}

static String kisalt(String s, int genislik) {
  s.replace("\n", " ");
  if (u8f.getUTF8Width(s.c_str()) <= genislik) return s;
  while (s.length()) {
    int n = s.length() - 1;
    while (n > 0 && (s[n] & 0xC0) == 0x80) n--;
    s.remove(n);
    if (u8f.getUTF8Width((s + "...").c_str()) <= genislik) return s + "...";
  }
  return s;
}

// Kelime kaydirmali yazdirma. Sigarsa true dondurur.
static bool kaydirarakYaz(const String& metin, int x, int y, int genislik, int maxY,
                          const uint8_t* font, uint16_t renk, bool ciz) {
  u8f.setFont(font);
  u8f.setForegroundColor(renk);
  int satirH = u8f.getFontAscent() - u8f.getFontDescent() + 4;
  String satir, kelime;
  int cy = y;
  String m = metin + " ";
  auto bas = [&](const String& s) {
    if (ciz) u8f.drawUTF8(x + (genislik - u8f.getUTF8Width(s.c_str())) / 2, cy, s.c_str());
  };
  for (int i = 0; i < (int)m.length(); i++) {
    char c = m[i];
    if (c == ' ' || c == '\n') {
      String deneme = satir.length() ? satir + " " + kelime : kelime;
      if (u8f.getUTF8Width(deneme.c_str()) > genislik && satir.length()) {
        if (cy > maxY) return false;
        bas(satir); cy += satirH; satir = kelime;
      } else {
        satir = deneme;
      }
      kelime = "";
      if (c == '\n') {
        if (cy > maxY) return false;
        bas(satir); cy += satirH; satir = "";
      }
    } else {
      kelime += c;
    }
  }
  if (satir.length()) {
    if (cy > maxY) return false;
    bas(satir);
  }
  return true;
}

// ---------------------------------------------------------------
// Zaman yardimcilari
// ---------------------------------------------------------------
const char* AYLAR[]   = {"Ocak","Şubat","Mart","Nisan","Mayıs","Haziran","Temmuz",
                         "Ağustos","Eylül","Ekim","Kasım","Aralık"};
const char* AYLAR_K[] = {"Oca","Şub","Mar","Nis","May","Haz","Tem","Ağu","Eyl","Eki","Kas","Ara"};
const char* GUNLER[]  = {"Pazar","Pazartesi","Salı","Çarşamba","Perşembe","Cuma","Cumartesi"};

static bool saatHazir() { return time(nullptr) > 1700000000; }
static struct tm simdi() { time_t n = time(nullptr); struct tm t; localtime_r(&n, &t); return t; }

static String kisaTarih(time_t z) {
  struct tm t; localtime_r(&z, &t);
  char b[24]; snprintf(b, sizeof(b), "%d %s %02d:%02d", t.tm_mday, AYLAR_K[t.tm_mon], t.tm_hour, t.tm_min);
  return String(b);
}

static String selamlama(int saat) {
  if (saat >= 5 && saat < 12)  return "Günaydın";
  if (saat >= 12 && saat < 18) return "İyi günler";
  if (saat >= 18 && saat < 23) return "İyi akşamlar";
  return "İyi geceler";
}

// ---------------------------------------------------------------
// Kayit (dosya) islemleri
// ---------------------------------------------------------------
static void listeyiKaydet(const char* yol, const std::vector<Kayit>& v) {
  JsonDocument doc;
  JsonArray a = doc.to<JsonArray>();
  for (auto& k : v) {
    JsonObject o = a.add<JsonObject>();
    o["id"] = k.id; o["b"] = k.baslik; o["m"] = k.metin; o["i"] = k.ikon;
    o["z"] = (long long)k.zaman; o["h"] = (long long)k.hatirlat; o["x"] = k.bitti;
  }
  File f = LittleFS.open(yol, "w");
  if (f) { serializeJson(doc, f); f.close(); }
}

static void listeyiYukle(const char* yol, std::vector<Kayit>& v) {
  v.clear();
  File f = LittleFS.open(yol, "r");
  if (!f) return;
  JsonDocument doc;
  if (!deserializeJson(doc, f)) {
    for (JsonObject o : doc.as<JsonArray>()) {
      Kayit k;
      k.id = o["id"] | 0; k.baslik = (const char*)(o["b"] | ""); k.metin = (const char*)(o["m"] | "");
      k.ikon = o["i"] | 0; k.zaman = (time_t)(o["z"] | 0LL); k.hatirlat = (time_t)(o["h"] | 0LL);
      k.bitti = o["x"] | false;
      v.push_back(k);
    }
  }
  f.close();
}

static void gorunumuYukle() {
  secTema     = constrain(ayarlar.getInt("tema", 0), 0, TEMA_SAYISI - 1);
  secSaatFont = constrain(ayarlar.getInt("sfont", 0), 0, SAAT_FONT_SAYISI - 1);
  secYaziFont = constrain(ayarlar.getInt("yfont", 0), 0, YAZI_FONT_SAYISI - 1);
  secDesen    = constrain(ayarlar.getInt("desen", D_KALP), 0, D_SAYI - 1);
  gosterModu  = constrain(ayarlar.getInt("goster", 0), 0, 2);
  anaEkran    = constrain(ayarlar.getInt("ana", 0), 0, 1);
}

static String fotoYolu(int i) { return "/foto_" + String(i) + ".raw"; }
static int fotoSayisi() {
  int n = 0;
  for (int i = 0; i < MAKS_FOTO; i++) if (LittleFS.exists(fotoYolu(i))) n++;
  return n;
}

// ---------------------------------------------------------------
// Ekranlar
// ---------------------------------------------------------------
static bool dogumGunuMu(const struct tm& t) { return (t.tm_mon + 1 == DOGUM_AY) && (t.tm_mday == DOGUM_GUN); }

// Saat ekraninin altindaki bant: siradaki hatirlatma ya da son mesaj
static bool bantIcerigi(String& ust, String& alt, int& ikon) {
  time_t n = time(nullptr);
  if (gosterModu != 1) {
    const Kayit* en = nullptr;
    for (auto& k : notlar)
      if (k.hatirlat > n && !k.bitti && (!en || k.hatirlat < en->hatirlat)) en = &k;
    if (en) { ust = "Hatırlatma: " + kisaTarih(en->hatirlat); alt = en->metin; ikon = en->ikon; return true; }
  }
  if (gosterModu != 2 && mesajlar.size()) {
    ust = String(GONDEREN) + " yazdı:"; alt = mesajlar[0].metin; ikon = mesajlar[0].ikon; return true;
  }
  if (gosterModu == 2 && notlar.size()) {
    ust = "Notum:"; alt = notlar[0].metin; ikon = notlar[0].ikon; return true;
  }
  return false;
}

static void saatEkraniCiz() {
  uint16_t arka = rgb(T.arka);
  if (!saatHazir()) {
    if (tamCiz) {
      tft.fillScreen(arka);
      ortaYaz("Saat ayarlanıyor...", 125, YF.b[2], rgb(T.tarih));
      tamCiz = false;
    }
    return;
  }
  struct tm t = simdi();

  if (tamCiz || t.tm_min != sonDakika) {
    desenCiz(secDesen, arka, rgb(T.desen));
    u8f.setFontMode(1);

    if (dogumGunuMu(t)) {
      tft.fillRect(0, 0, 320, 34, rgb(T.vurgu));
      ortaYaz("İyi ki doğdun " + String(ARKADAS_ADI) + "!", 24, YF.b[2], TFT_WHITE);
      ikonCiz(IK_PASTA, 22, 18, 12, rgb(T.vurgu));
      ikonCiz(IK_PASTA, 298, 18, 12, rgb(T.vurgu));
    } else {
      ortaYaz(selamlama(t.tm_hour), 26, YF.r[0], rgb(T.tarih));
    }

    char buf[8];
    snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
    u8f.setFont(SAAT_FONTLARI[secSaatFont].font);
    int h = u8f.getFontAscent();
    ortaYaz(buf, 96 + h / 2, SAAT_FONTLARI[secSaatFont].font, rgb(T.saat));

    String tarih = String(t.tm_mday) + " " + AYLAR[t.tm_mon] + " " + String(t.tm_year + 1900) + ", " + GUNLER[t.tm_wday];
    ortaYaz(tarih, 162, YF.r[0], rgb(T.tarih));

    String ust, alt; int ikon = IK_YOK;
    if (bantIcerigi(ust, alt, ikon)) {
      uint16_t bant = rgb(T.bant), yazi = rgb(T.bantYazi);
      tft.fillRoundRect(8, 184, 304, 48, 10, bant);
      ikonCiz(ikon == IK_YOK ? -1 : ikon, 34, 208, 14, bant);
      u8f.setFont(YF.b[4]); u8f.setForegroundColor(yazi);
      u8f.drawUTF8(58, 202, ust.c_str());
      u8f.setFont(YF.r[1]);
      u8f.drawUTF8(58, 222, kisalt(alt, 245).c_str());
    }
    if (yeniMesajIsareti) kalpCiz(296, 20, 8, rgb(T.vurgu));
    tft.fillCircle(312, 8, 3, WiFi.status() == WL_CONNECTED ? 0x07E0 : 0xF800);

    sonDakika = t.tm_min;
    tamCiz = false;
    sonSaniye = -1;
  }

  if (t.tm_sec != sonSaniye) {
    int w = map(t.tm_sec, 0, 59, 0, 200);
    tft.fillRect(60, 172, 200, 3, rgb(T.desen));
    tft.fillRect(60, 172, w, 3, rgb(T.vurgu));
    sonSaniye = t.tm_sec;
  }
}

// Fotografi dosyadan parca parca ekrana bas
static bool fotoBas(int sira) {
  int bulunan = -1, say = 0;
  for (int i = 0; i < MAKS_FOTO; i++)
    if (LittleFS.exists(fotoYolu(i))) { if (say == sira) { bulunan = i; break; } say++; }
  if (bulunan < 0) return false;
  File f = LittleFS.open(fotoYolu(bulunan), "r");
  if (!f || f.size() != FOTO_BOYUT) { if (f) f.close(); return false; }
  static uint16_t parca[FOTO_W * 8];
  tft.setSwapBytes(true);
  for (int y = 0; y < FOTO_H; y += 8) {
    f.read((uint8_t*)parca, sizeof(parca));
    tft.pushImage(0, y, FOTO_W, 8, parca);
  }
  tft.setSwapBytes(false);
  f.close();
  return true;
}

static void fotoSaatiCiz() {
  if (!saatHazir()) return;
  struct tm t = simdi();
  char buf[8]; snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
  tft.fillRoundRect(220, 198, 92, 34, 12, rgb(T.bant));
  u8f.setFontMode(1);
  ortaYaz(buf, 223, YF.b[1], rgb(T.bantYazi), 220, 92);
}

static void fotoEkraniCiz() {
  int n = fotoSayisi();
  if (n == 0) {
    uint16_t arka = rgb(T.arka);
    desenCiz(D_PATI, arka, rgb(T.desen));
    u8f.setFontMode(1);
    ikonCiz(IK_KEDI, 160, 52, 30, arka);
    ortaYaz("Henüz fotoğraf yok", 112, YF.b[2], rgb(T.saat));
    ortaYaz("Telefonun bu Wi-Fi'deyken", 142, YF.r[1], rgb(T.tarih));
    ortaYaz("tarayıcıda şu adresi aç:", 160, YF.r[1], rgb(T.tarih));
    ortaYaz("http://" + String(CIHAZ_ADI) + ".local", 188, YF.b[3], rgb(T.vurgu));
    ortaYaz("ya da http://" + WiFi.localIP().toString(), 212, YF.r[1], rgb(T.tarih));
    return;
  }
  if (fotoSira >= n) fotoSira = 0;
  fotoBas(fotoSira);
  fotoSaatiCiz();
  sonFotoDegisim = millis();
}

// Notlar ve mesajlar listesi (en yeni 4 kayit)
static void listeEkraniCiz() {
  uint16_t arka = rgb(T.arka);
  desenCiz(secDesen, arka, rgb(T.desen));
  u8f.setFontMode(1);
  const char* baslik = gosterModu == 1 ? "Mesajlar" : gosterModu == 2 ? "Notlarım" : "Mesajlar ve notlar";
  ortaYaz(baslik, 24, YF.b[2], rgb(T.saat));

  struct Satir { const Kayit* k; bool notMu; };
  std::vector<Satir> v;
  if (gosterModu != 2) for (auto& k : mesajlar) v.push_back({&k, false});
  if (gosterModu != 1) for (auto& k : notlar)   v.push_back({&k, true});
  for (size_t i = 0; i < v.size(); i++)
    for (size_t j = i + 1; j < v.size(); j++)
      if (v[j].k->zaman > v[i].k->zaman) std::swap(v[i], v[j]);

  if (v.empty()) {
    ortaYaz("Henüz bir şey yok", 110, YF.r[0], rgb(T.tarih));
    ortaYaz("Not eklemek için: http://" + String(CIHAZ_ADI) + ".local", 140, YF.r[1], rgb(T.tarih));
    return;
  }
  uint16_t bant = rgb(T.bant), yazi = rgb(T.bantYazi);
  for (size_t i = 0; i < v.size() && i < 4; i++) {
    const Kayit* k = v[i].k;
    int y = 36 + i * 50;
    tft.fillRoundRect(8, y, 304, 46, 10, bant);
    ikonCiz(k->ikon == IK_YOK ? (v[i].notMu ? IK_YILDIZ : -1) : k->ikon, 32, y + 23, 13, bant);
    u8f.setFont(YF.b[4]); u8f.setForegroundColor(yazi);
    String ust;
    if (v[i].notMu) ust = k->hatirlat ? "Hatırlatma " + kisaTarih(k->hatirlat) : String("Notum");
    else ust = String(GONDEREN) + ", " + kisaTarih(k->zaman);
    u8f.drawUTF8(56, y + 18, ust.c_str());
    u8f.setFont(YF.r[1]);
    u8f.drawUTF8(56, y + 37, kisalt(k->metin, 248).c_str());
  }
}

static void popupCiz() {
  uint16_t arka;
  switch (popupKayit.ikon) {
    case IK_KALP: case IK_OPUCUK: arka = 0x3006; break;
    case IK_PASTA: case IK_PARTI: case IK_HEDIYE: arka = 0x400C; break;
    case IK_GUNES: case IK_GULEN: arka = 0x0A2C; break;
    case IK_CICEK: case IK_AGAC: arka = 0x0A42; break;
    case IK_AY: case IK_KAR: arka = 0x0006; break;
    case IK_KAHVE: arka = 0x3986; break;
    case IK_KEDI: case IK_KELEBEK: arka = 0x5010; break;
    default: arka = 0x18C6;
  }
  tft.fillScreen(arka);
  ikonCiz(popupKayit.ikon == IK_YOK ? (popupHatirlatma ? IK_YILDIZ : -1) : popupKayit.ikon, 160, 46, 34, arka);
  u8f.setFontMode(1);
  String baslik = popupHatirlatma ? String("Hatırlatma") :
                  (popupKayit.baslik.length() ? popupKayit.baslik : String(GONDEREN) + "'den mesaj");
  ortaYaz(baslik, 104, YF.b[3], 0xFE19);
  for (int f = 0; f < 5; f++) {
    if (kaydirarakYaz(popupKayit.metin, 10, 136, 300, 222, YF.b[f], TFT_WHITE, false) || f == 4) {
      kaydirarakYaz(popupKayit.metin, 10, 136, 300, 222, YF.b[f], TFT_WHITE, true);
      break;
    }
  }
  u8f.setFont(YF.r[2]); u8f.setForegroundColor(0xBDF7);
  time_t z = popupHatirlatma ? popupKayit.hatirlat : popupKayit.zaman;
  if (z > 0) u8f.drawUTF8(8, 236, kisaTarih(z).c_str());
  const char* ipucu = "Kapatmak için dokun";
  u8f.drawUTF8(312 - u8f.getUTF8Width(ipucu), 236, ipucu);
}

static void ekraniCiz() {
  tamCiz = true;
  switch (ekran) {
    case E_SAAT:  saatEkraniCiz(); break;
    case E_FOTO:  fotoEkraniCiz(); break;
    case E_LISTE: listeEkraniCiz(); break;
    case E_POPUP: popupCiz(); break;
  }
}

static void parlakYap() {
  if (sonParlaklik != PARLAK_GUNDUZ) { analogWrite(ARKA_ISIK, PARLAK_GUNDUZ); sonParlaklik = PARLAK_GUNDUZ; }
}

static void popupAc(const Kayit& k, bool hatirlatma) {
  if (ekran != E_POPUP) popupOncesi = ekran;
  popupKayit = k;
  popupHatirlatma = hatirlatma;
  ekran = E_POPUP;
  parlakYap();
  sonEtkilesim = millis();
  ekraniCiz();
}

// Dokununca: saat -> fotograflar (birden fazlaysa tek tek) -> liste -> saat
static void sonrakiEkran() {
  if (ekran == E_POPUP) { ekran = popupOncesi; ekraniCiz(); return; }
  if (ekran == E_SAAT) { ekran = E_FOTO; fotoSira = 0; yeniMesajIsareti = false; }
  else if (ekran == E_FOTO) {
    int n = fotoSayisi();
    if (n > 1 && fotoSira < n - 1) { fotoSira++; ekraniCiz(); return; }
    fotoSira = 0;
    ekran = E_LISTE;
  }
  else ekran = E_SAAT;
  ekraniCiz();
}

// ---------------------------------------------------------------
// ntfy.sh'den yeni mesaj sorgulama
// ---------------------------------------------------------------
static void mesajlariSorgula() {
  if (WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure istemci;
  istemci.setInsecure();
  HTTPClient http;
  http.setTimeout(8000);
  String since = sonNtfyId.length() ? sonNtfyId : "latest";
  String url = String("https://ntfy.sh/") + NTFY_KANAL + "/json?poll=1&since=" + since;
  if (!http.begin(istemci, url)) return;
  if (http.GET() != 200) { http.end(); return; }
  String govde = http.getString();
  http.end();

  bool yeniVar = false;
  int bas = 0;
  while (bas < (int)govde.length()) {
    int son = govde.indexOf('\n', bas);
    if (son < 0) son = govde.length();
    String satir = govde.substring(bas, son);
    bas = son + 1;
    if (satir.length() < 5) continue;
    JsonDocument doc;
    if (deserializeJson(doc, satir)) continue;
    if (String((const char*)(doc["event"] | "")) != "message") continue;

    sonNtfyId = (const char*)(doc["id"] | "");
    Kayit k;
    k.id = (uint32_t)esp_random();
    k.zaman = (time_t)(doc["time"] | 0);
    int ikon = IK_YOK;
    for (JsonVariant e : doc["tags"].as<JsonArray>()) {
      int x = etiketIkonu(String((const char*)(e | "")));
      if (x != IK_YOK) { ikon = x; break; }
    }
    k.baslik = metniTemizle(String((const char*)(doc["title"] | "")), ikon);
    k.metin  = metniTemizle(String((const char*)(doc["message"] | "")), ikon);
    if (k.metin.length() > 400) k.metin = k.metin.substring(0, 400);
    k.ikon = ikon;
    if (k.metin.length() == 0 && k.ikon == IK_YOK) continue;
    if (k.metin.length() == 0) k.metin = " ";
    mesajlar.insert(mesajlar.begin(), k);
    if ((int)mesajlar.size() > MAKS_MESAJ) mesajlar.pop_back();
    yeniVar = true;
  }
  if (sonNtfyId.length() && sonNtfyId != ayarlar.getString("ntfyid", "")) ayarlar.putString("ntfyid", sonNtfyId);
  if (yeniVar) {
    listeyiKaydet("/mesajlar.json", mesajlar);
    if (gosterModu == 2) { yeniMesajIsareti = true; if (ekran == E_SAAT) ekraniCiz(); }
    else popupAc(mesajlar[0], false);
  }
}

// ---------------------------------------------------------------
// Hatirlatmalar
// ---------------------------------------------------------------
static void hatirlatmalariKontrolEt() {
  if (!saatHazir() || gosterModu == 1) return;
  time_t n = time(nullptr);
  for (auto& k : notlar) {
    if (k.hatirlat > 0 && !k.bitti && n >= k.hatirlat) {
      k.bitti = true;
      listeyiKaydet("/notlar.json", notlar);
      popupAc(k, true);
      return;
    }
  }
}

// ---------------------------------------------------------------
// Telefondan acilan web sayfasi (http://saat.local)
// ---------------------------------------------------------------
File yukDosya;
String yukYol;
bool yukHata = false;

static void kayitlariJson(JsonArray a, const std::vector<Kayit>& v) {
  for (auto& k : v) {
    JsonObject o = a.add<JsonObject>();
    o["id"] = k.id; o["baslik"] = k.baslik; o["metin"] = k.metin;
    o["zaman"] = (long long)k.zaman; o["hatirlat"] = (long long)k.hatirlat; o["bitti"] = k.bitti;
  }
}

static void webKur() {
  sunucu.on("/", HTTP_GET, []() { sunucu.send_P(200, "text/html; charset=utf-8", FOTO_SAYFA); });

  // Tum veriler + secenek listeleri (telefon sayfasi bunlari gosterir)
  sunucu.on("/veri", HTTP_GET, []() {
    JsonDocument doc;
    doc["gonderen"] = GONDEREN;
    doc["tema"] = secTema; doc["sfont"] = secSaatFont; doc["yfont"] = secYaziFont;
    doc["desen"] = secDesen; doc["goster"] = gosterModu; doc["ana"] = anaEkran;
    JsonArray tl = doc["temalar"].to<JsonArray>();
    for (auto& t : TEMALAR) {
      JsonObject o = tl.add<JsonObject>();
      o["ad"] = t.ad; o["arka"] = t.arka; o["desen"] = t.desen; o["saat"] = t.saat;
      o["tarih"] = t.tarih; o["vurgu"] = t.vurgu; o["bant"] = t.bant; o["bantYazi"] = t.bantYazi;
    }
    JsonArray sf = doc["saatFontlari"].to<JsonArray>();
    for (auto& f : SAAT_FONTLARI) sf.add(f.ad);
    JsonArray yf = doc["yaziFontlari"].to<JsonArray>();
    for (auto& f : YAZI_FONTLARI) yf.add(f.ad);
    JsonArray ds = doc["desenler"].to<JsonArray>();
    for (auto d : DESEN_ADLARI) ds.add(d);
    kayitlariJson(doc["notlar"].to<JsonArray>(), notlar);
    kayitlariJson(doc["mesajlar"].to<JsonArray>(), mesajlar);
    JsonArray fl = doc["fotolar"].to<JsonArray>();
    for (int i = 0; i < MAKS_FOTO; i++) if (LittleFS.exists(fotoYolu(i))) fl.add(i);
    doc["maksFoto"] = MAKS_FOTO;
    doc["simdi"] = (long long)time(nullptr);
    String s; serializeJson(doc, s);
    sunucu.send(200, "application/json", s);
  });

  sunucu.on("/ayar", HTTP_POST, []() {
    auto al = [](const char* ad, int& hedef, int maks) {
      if (sunucu.hasArg(ad)) { hedef = constrain((int)sunucu.arg(ad).toInt(), 0, maks - 1); ayarlar.putInt(ad, hedef); }
    };
    al("tema", secTema, TEMA_SAYISI);
    al("sfont", secSaatFont, SAAT_FONT_SAYISI);
    al("yfont", secYaziFont, YAZI_FONT_SAYISI);
    al("desen", secDesen, D_SAYI);
    al("goster", gosterModu, 3);
    al("ana", anaEkran, 2);
    if (ekran != E_POPUP) {
      // gorunum degistiyse saati goster ki sonuc hemen gorulsun
      ekran = (sunucu.hasArg("ana") && anaEkran == 1) ? E_FOTO : E_SAAT;
      sonEtkilesim = millis();
      ekraniCiz();
    }
    sunucu.send(200, "text/plain", "ok");
  });

  sunucu.on("/not", HTTP_POST, []() {
    String metin = sunucu.arg("metin");
    if (!metin.length()) { sunucu.send(400, "text/plain", "Not boş olamaz"); return; }
    if ((int)notlar.size() >= MAKS_NOT) { sunucu.send(400, "text/plain", "En fazla " + String(MAKS_NOT) + " not olabilir, eskileri sil."); return; }
    Kayit k;
    int ikon = IK_YOK;
    k.metin = metniTemizle(metin.substring(0, 300), ikon);
    if (!k.metin.length()) k.metin = " ";
    k.ikon = ikon;
    k.id = (uint32_t)esp_random();
    k.zaman = time(nullptr);
    k.hatirlat = (time_t)sunucu.arg("hatirlat").toInt();
    notlar.insert(notlar.begin(), k);
    listeyiKaydet("/notlar.json", notlar);
    if (ekran == E_SAAT || ekran == E_LISTE) ekraniCiz();
    sunucu.send(200, "text/plain", "ok");
  });

  sunucu.on("/notsil", HTTP_POST, []() {
    uint32_t id = (uint32_t)strtoul(sunucu.arg("id").c_str(), nullptr, 10);
    bool mesaj = sunucu.arg("tur") == "mesaj";
    std::vector<Kayit>& v = mesaj ? mesajlar : notlar;
    for (size_t i = 0; i < v.size(); i++) if (v[i].id == id) { v.erase(v.begin() + i); break; }
    listeyiKaydet(mesaj ? "/mesajlar.json" : "/notlar.json", v);
    if (ekran == E_SAAT || ekran == E_LISTE) ekraniCiz();
    sunucu.send(200, "text/plain", "ok");
  });

  sunucu.on("/foto", HTTP_GET, []() {
    File f = LittleFS.open(fotoYolu(sunucu.arg("i").toInt()), "r");
    if (!f) { sunucu.send(404, "text/plain", "yok"); return; }
    sunucu.streamFile(f, "application/octet-stream");
    f.close();
  });

  sunucu.on("/sil", HTTP_POST, []() {
    LittleFS.remove(fotoYolu(sunucu.arg("i").toInt()));
    fotoSira = 0;
    if (ekran == E_FOTO) ekraniCiz();
    sunucu.send(200, "text/plain", "ok");
  });

  sunucu.on("/yukle", HTTP_POST,
    []() {
      if (yukHata) { sunucu.send(400, "text/plain", "Yer yok: en fazla " + String(MAKS_FOTO) + " fotoğraf olabilir, birini sil."); return; }
      sunucu.send(200, "text/plain", "ok");
      fotoSira = 0;
      int say = 0;
      for (int i = 0; i < MAKS_FOTO; i++) {
        if (fotoYolu(i) == yukYol) { fotoSira = say; break; }
        if (LittleFS.exists(fotoYolu(i))) say++;
      }
      if (ekran != E_POPUP) { ekran = E_FOTO; sonEtkilesim = millis(); ekraniCiz(); }
    },
    []() {
      HTTPUpload& u = sunucu.upload();
      if (u.status == UPLOAD_FILE_START) {
        yukHata = true; yukYol = "";
        for (int i = 0; i < MAKS_FOTO; i++)
          if (!LittleFS.exists(fotoYolu(i))) { yukYol = fotoYolu(i); break; }
        if (yukYol.length()) { yukDosya = LittleFS.open(yukYol, "w"); yukHata = !yukDosya; }
      } else if (u.status == UPLOAD_FILE_WRITE) {
        if (!yukHata) yukDosya.write(u.buf, u.currentSize);
      } else if (u.status == UPLOAD_FILE_END) {
        if (!yukHata) {
          yukDosya.close();
          if (u.totalSize != FOTO_BOYUT) { LittleFS.remove(yukYol); yukHata = true; }
        }
      } else if (u.status == UPLOAD_FILE_ABORTED) {
        if (!yukHata) { yukDosya.close(); LittleFS.remove(yukYol); }
        yukHata = true;
      }
    });

  sunucu.onNotFound([]() { sunucu.send(404, "text/plain", "Sayfa yok"); });
  sunucu.begin();
  MDNS.begin(CIHAZ_ADI);
  MDNS.addService("http", "tcp", 80);
}

// ---------------------------------------------------------------
// Parlaklik (gece modu)
// ---------------------------------------------------------------
static void parlaklikAyarla() {
  if (!saatHazir() || ekran == E_POPUP) return;
  if (millis() - sonEtkilesim < 60000) return;   // dokunduktan sonra 1 dk parlak kalsin
  struct tm t = simdi();
  bool gece = (GECE_BASLA > GECE_BITIS) ? (t.tm_hour >= GECE_BASLA || t.tm_hour < GECE_BITIS)
                                        : (t.tm_hour >= GECE_BASLA && t.tm_hour < GECE_BITIS);
  int p = gece ? PARLAK_GECE : PARLAK_GUNDUZ;
  if (p != sonParlaklik) { analogWrite(ARKA_ISIK, p); sonParlaklik = p; }
}

// ---------------------------------------------------------------
// Kurulum ekranlari
// ---------------------------------------------------------------
static void kurulumEkrani(WiFiManager*) {
  tft.fillScreen(0x0841);
  u8f.setFontMode(1);
  ortaYaz("Wi-Fi kurulumu", 40, u8g2_font_helvB18_te, 0xFB56);
  ortaYaz("1) Telefonunla şu Wi-Fi ağına bağlan:", 85, u8g2_font_helvR12_te, TFT_WHITE);
  ortaYaz(KURULUM_AGI, 115, u8g2_font_helvB14_te, 0xFEA0);
  ortaYaz("2) Açılan sayfada \"Configure WiFi\"", 150, u8g2_font_helvR12_te, TFT_WHITE);
  ortaYaz("seç, evinin Wi-Fi ağını ve", 172, u8g2_font_helvR12_te, TFT_WHITE);
  ortaYaz("şifresini gir, \"Save\"e bas.", 194, u8g2_font_helvR12_te, TFT_WHITE);
  ortaYaz("Sayfa açılmazsa tarayıcıda: 192.168.4.1", 226, u8g2_font_helvR10_te, 0xBDF7);
}

static void baglaniyorEkrani() {
  tft.fillScreen(0x0841);
  u8f.setFontMode(1);
  ikonCiz(IK_KEDI, 160, 80, 32, 0x0841);
  ortaYaz("Doğum Günü Saati", 150, u8g2_font_helvB18_te, TFT_WHITE);
  ortaYaz("Wi-Fi'ye bağlanıyor...", 185, u8g2_font_helvR12_te, 0xBDF7);
}

// ---------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  pinMode(ARKA_ISIK, OUTPUT);
  analogWrite(ARKA_ISIK, PARLAK_GUNDUZ);
  sonParlaklik = PARLAK_GUNDUZ;

  tft.init();
  tft.setRotation(1);          // yatay 320x240 (ters gorunurse 3 yap)
  u8f.begin(tft);

  dokunSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
  dokun.begin(dokunSPI);
  dokun.setRotation(1);

  LittleFS.begin(true);        // ilk acilista dosya alanini hazirlar
  ayarlar.begin("dgsaat", false);
  gorunumuYukle();
  sonNtfyId = ayarlar.getString("ntfyid", "");
  listeyiYukle("/mesajlar.json", mesajlar);
  listeyiYukle("/notlar.json", notlar);

  baglaniyorEkrani();

  WiFiManager wm;
  delay(300);
  if (dokun.touched()) {       // acilista ekrana basili tutarsan Wi-Fi ayari sifirlanir
    tft.fillScreen(0x0841);
    ortaYaz("Wi-Fi ayarları sıfırlandı", 120, u8g2_font_helvB14_te, 0xFB56);
    wm.resetSettings();
    delay(1500);
  }
  wm.setAPCallback(kurulumEkrani);
  wm.setConfigPortalTimeout(0);
  wm.setTitle("Doğum Günü Saati");
  wm.autoConnect(KURULUM_AGI);

  configTzTime(SAAT_DILIMI, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  webKur();

  ekran = anaEkran == 1 ? E_FOTO : E_SAAT;
  ekraniCiz();
}

void loop() {
  sunucu.handleClient();

  // Dokunma: bir sonraki ekrana gec
  if (dokun.touched() && millis() - sonDokunma > 600) {
    sonDokunma = millis();
    sonEtkilesim = millis();
    if (sonParlaklik != PARLAK_GUNDUZ) parlakYap();   // gece kisikken ilk dokunus sadece parlatir
    else sonrakiEkran();
  }

  // 2 dakika dokunulmazsa ana ekrana don (mesaj/hatirlatma acikken bekler)
  Ekran ana = anaEkran == 1 ? E_FOTO : E_SAAT;
  if (ekran != E_POPUP && ekran != ana && millis() - sonEtkilesim > 120000UL) {
    ekran = ana; fotoSira = 0; ekraniCiz();
  }

  if (ekran == E_SAAT) saatEkraniCiz();
  if (ekran == E_FOTO) {
    static int fotoDakika = -1;
    struct tm t = simdi();
    int n = fotoSayisi();
    // Ana ekran fotografsa 30 saniyede bir sonraki fotografa gec
    if (ekran == ana && n > 1 && millis() - sonFotoDegisim > 30000UL) { fotoSira = (fotoSira + 1) % n; fotoEkraniCiz(); }
    else if (n > 0 && t.tm_min != fotoDakika) fotoSaatiCiz();
    fotoDakika = t.tm_min;
  }

  if (millis() - sonSorgu > SORGU_ARALIGI || sonSorgu == 0) {
    sonSorgu = millis();
    if (WiFi.status() != WL_CONNECTED) WiFi.reconnect();
    mesajlariSorgula();
  }

  static unsigned long sonKontrol = 0;
  if (millis() - sonKontrol > 5000) {
    sonKontrol = millis();
    hatirlatmalariKontrolEt();
    parlaklikAyarla();
  }
  delay(10);
}
