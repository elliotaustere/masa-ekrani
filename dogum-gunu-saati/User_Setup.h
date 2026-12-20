// ESP32-2432S028R (Cheap Yellow Display) icin TFT_eSPI ayarlari.
// Bu dosyayi Arduino/libraries/TFT_eSPI/User_Setup.h dosyasinin yerine kopyala.

#define USER_SETUP_INFO "CYD_ESP32-2432S028R"

#define ILI9341_2_DRIVER

#define TFT_WIDTH  240
#define TFT_HEIGHT 320

#define TFT_BL   21
#define TFT_BACKLIGHT_ON HIGH

#define TFT_MISO 12
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST  -1

#define USE_HSPI_PORT

#define LOAD_GLCD

#define SPI_FREQUENCY       55000000
#define SPI_READ_FREQUENCY  20000000
#define SPI_TOUCH_FREQUENCY  2500000
