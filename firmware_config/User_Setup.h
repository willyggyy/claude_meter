// Claude Meter 用的 TFT_eSPI 設定：取代 Arduino/libraries/TFT_eSPI/User_Setup.h
// （只有自己用 Arduino IDE 編譯才需要；用 App「第一次燒錄」或 GitHub Releases 的 .bin 不用管這個檔）
#define USER_SETUP_INFO "claude-meter ST7735"

#define ST7735_DRIVER
#define TFT_WIDTH  128
#define TFT_HEIGHT 160

// 紅色 1.8 吋板常見幾種面板。顏色反了、邊緣有雜點或畫面偏移，就換下一個：
//   ST7735_BLACKTAB → ST7735_GREENTAB → ST7735_GREENTAB2 → ST7735_REDTAB
#define ST7735_BLACKTAB

#define TFT_MOSI 23
#define TFT_SCLK 18
#define TFT_CS    5
#define TFT_DC    2
#define TFT_RST   4

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4

#define SPI_FREQUENCY       27000000
#define SPI_READ_FREQUENCY  20000000
