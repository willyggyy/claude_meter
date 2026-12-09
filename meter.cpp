// =====================================================================
//  Claude 用量顯示器韌體 — ESP32 + 1.8" ST7735 (160x128 橫放)
//  資料由電腦上的 claude_meter.py 送過來：USB 有線，或 WiFi（ESP32 連筆電的行動熱點）
//
//  開機選單：短按頂部按鈕切換「USB / WiFi」，8 秒後自動用預設值
//  頂部按鈕：短按換頁（總覽 → 現在誰在吃 → 重置倒數 → 系統）
//  第 3 頁有 5 種版面：設定網頁「第 3 頁版面」切換（USB 模式改 display.json 的 page3_layout）
//            長按 1.5 秒：畫面旋轉 180°（會記住）
//  設定網頁：WiFi 模式下用瀏覽器開 http://claude-meter.local（連不上 WiFi 時連 ESP32 的設定熱點）
//  吉祥物：預設小橘狐；在設定網頁每個動作的欄位放 GIF 就換成你的（存在 ESP32 裡，USB 模式也會用）
//          每個狀態最多 3 段：主動作為主，換頁時輪到下一段花樣（設定網頁可改）
//  第一次燒錄：電腦端 ClaudeMeter App「第一次燒錄（USB）」直接燒完整韌體，不用 Arduino IDE（v1.18 起）
//  韌體更新：之後在設定網頁最下面上傳 .bin，不用插線燒（Partition Scheme 要選有 OTA 的，例如 Default 4MB with spiffs）
//  其他：換頁轉場特效、用量到 100% 跳 GAME OVER、吉祥物上下左右位置、字型風格（都在設定網頁）
//  第 1 頁錶盤主題：經典、指針、圓環、像素、復古 VU、極簡大字（設定網頁「錶盤主題」，程式在 dials.h）
//  第 4 頁：系統資訊（記憶體、運行時間、韌體版本、GAME OVER 次數、累計 token）
//  螢幕變暗（吉祥物睡著）時：輕按一下按鈕先亮起來，不會換頁
//  背光：BL 接 GPIO19，吉祥物睡著（閒置 5 分鐘）時自動調暗
// =====================================================================
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <Preferences.h>
#include <time.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include "fox_sprites.h"
#include <LittleFS.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>
#include "fonts_gen.h"
#define FW_VERSION "v1.25"   // 小更新 +1；大改版才進 v2
// App 的「第一次燒錄」從 .bin 裡找這串字來認版本（開機時也會印出來，所以不會被編譯器拿掉）
static const char FW_TAG[] = "CLAUDEMETER_FW=" FW_VERSION;

// ---------------- 可調整的設定 ----------------
static const int PIN_BTN = 32;            // 頂部按鈕，另一腳接 GND
static const int PIN_LED = 25;            // 狀態 LED（串 220Ω 到 GND），沒接也沒關係
static const int PIN_BL  = 19;            // 螢幕背光 BL → GPIO19（PWM 調亮度）
static const int MX = 124, MY = 19;       // 小橘狐睡覺時 z 的參考位置
// 吉祥物可以畫的區域：本體在右上角，頭上和左邊的特效可以延伸到這個範圍
static const int AREA_X0 = 104, AREA_X1 = 160, AREA_Y0 = 16, AREA_Y1 = 67;
static const uint32_t LINK_TIMEOUT = 15000;   // 這麼久沒收到資料，就當作電腦離線
static const uint16_t DATA_PORT = 47800;      // WiFi 模式：電腦連這個 port 送資料
static const char *HOSTNAME = "claude-meter"; // http://claude-meter.local

// ---------------- 所有可調的設定（設定網頁可以即時改，存在 ESP32 裡） ----------------
struct Settings {
  uint16_t ver = 8;
  // 亮度、畫質
  int16_t bri = 100, sbr = 15, sat = 130, con = 110, gam = 0;
  bool black = true;
  // 吉祥物
  int16_t zoom = 125, cx = 132;          // 大小 %、本體中心 x
  bool varOnSwitch = true;               // 花樣只在換頁時換
  int16_t varChance = 30;                // 不是換頁才換時：每輪換花樣的機率 %
  // 行為
  int16_t worryPct = 80;
  uint8_t worryPages = 0b001;            // 第 1 頁 = bit0、第 2 頁 = bit1、第 3 頁 = bit2
  int16_t sleepMin = 5;                  // 閒置幾分鐘睡覺
  uint8_t rot = 1;
  // 連線
  uint8_t mode = 0;                      // 0 = USB 有線、1 = WiFi
  char ssid[33] = "";
  char pass[65] = "";
  char apPass[9] = "";                   // 設定熱點密碼（第一次開機隨機產生，顯示在螢幕上）
  int32_t tz = 8 * 3600;                 // 時區（電腦會送來；電腦沒開時時鐘也照用）
  // ---- 第 4 版新增（新欄位一律加在最後面，舊版存的設定才讀得回來）----
  uint8_t p3 = 3;                        // 第 3 頁版面：0 原本、1 A 倒數、2 B 圓環、3 C1 上下兩條、4 C2 兩張卡
  // ---- 第 5 版新增 ----
  int16_t oy = 0;                        // 吉祥物上下位移（像素，正 = 往下）
  uint8_t trans = 1;                     // 換頁轉場（見 TR_NAME）
  int16_t tms = 320;                     // 轉場時間（毫秒）
  bool gameOver = true;                  // 用量到 100% 跳 GAME OVER
  // ---- 第 6 版新增 ----
  uint8_t fst = 0;                       // 字型風格（見 FS_NAME）
  uint8_t fsc = 0;                       // 字型套用範圍：0 只換大數字、1 全部文字
  int16_t wakeSec = 30;                  // 暗屏時輕按按鈕，亮多久（秒）
  int8_t gox[6][3] = {};                 // 每段自訂動作各自的位置微調（像素）：左右
  int8_t goy[6][3] = {};                 //                                    上下
  // ---- 第 7 版新增 ----
  int8_t gzs[6][3] = {};                 // 每段自訂動作各自的大小：100% + 10% × 這個數（-5 ~ +10 → 50% ~ 200%）
  // ---- 第 8 版新增 ----
  uint8_t dial = 0;                      // 第 1 頁錶盤主題：0 經典、1 指針、2 圓環、3 像素、4 復古 VU、5 極簡（見 dials.h）
} S;
static const int P3_N = 5;
// 轉場：0 無、1 推移、2 往上推、3 滑入覆蓋、4 淡入淡出、5 百葉窗、6 像素溶解、7 圓形展開、8 CRT 關機、9 隨機
static const int TR_N = 10;
static const int FS_N = 6;      // 字型：0 預設、1 像素風、2 7 段 LCD、3 打字機、4 圓潤、5 科幻
static const int NPAGES_MAX = 6; // 總覽、誰在吃、重置倒數、系統、排行榜（電腦端打開才出現）、電腦效能（有送才出現）
int nPages();

// ---------------- 顏色 ----------------
constexpr uint16_t C(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
const uint16_t BG = C(11, 13, 16), ORANGE = C(217, 119, 87), HEADINK = C(26, 15, 10);
const uint16_t GRAY = C(139, 147, 161), LIGHT = C(201, 206, 214), WHITE_ = C(230, 232, 235);
const uint16_t DIM = C(93, 101, 114), TRACK = C(31, 36, 44), FOOT = C(22, 26, 32);
const uint16_t TEAL = C(94, 200, 184), TEALDK = C(20, 48, 46), TEALBAR = C(59, 143, 132);
const uint16_t TEALFILL = C(32, 96, 88);    // 走勢圖底下的填色（要夠亮，純黑背景上才看得到）
const uint16_t GREEN = C(61, 220, 132), AMBER = C(255, 176, 32), RED = C(255, 77, 77);
uint16_t lvl(float p) { return p < 60 ? GREEN : p < 85 ? AMBER : RED; }

// ---------------- 畫質：把一個 RGB565 顏色加飽和度、加對比 ----------------
uint16_t E(uint16_t c) {
  if (c == 0xF81F) return c;
  int r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
  int y = (r * 77 + g * 150 + b * 29) >> 8;                       // 亮度
  r = y + (r - y) * S.sat / 100; g = y + (g - y) * S.sat / 100; b = y + (b - y) * S.sat / 100;
  r = 128 + (r - 128) * S.con / 100; g = 128 + (g - 128) * S.con / 100; b = 128 + (b - 128) * S.con / 100;
  r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

TFT_eSPI tft;
TFT_eSprite spr(&tft);
Preferences prefs;
WebServer web(80);
DNSServer dns;
WiFiServer dataSrv(DATA_PORT);
WiFiClient dataCli;
bool wifiMode = false, apOn = false, mdnsOn = false;
uint32_t wifiLostAt = 0;
// WiFi 連線品質（v1.21）：訊號強度、斷線次數、最後一次斷線原因
uint16_t wifiDrops = 0;              // 連上之後又斷掉幾次（開機後累計）
uint8_t wifiWhy = 0;                 // 最後一次斷線原因（ESP-IDF wifi_err_reason_t，0 = 沒有）
uint32_t wifiUpAt = 0;               // 這次連上的時間（millis）
int rssiAvg = 0;                     // 平滑過的訊號強度（dBm，0 = 還沒量）
uint8_t wifiTries = 0;               // 連續重試次數：決定下一次多久後再試
bool wifiOk() { return wifiMode && WiFi.status() == WL_CONNECTED; }
// 訊號格數：-1 沒連上、0~3 格（-60 dBm 以上滿格；手機的格數大約也是這樣切）
int wifiBars() {
  if (!wifiOk()) return -1;
  int r = rssiAvg ? rssiAvg : WiFi.RSSI();
  return r >= -60 ? 3 : r >= -70 ? 2 : r >= -80 ? 1 : 0;
}
const char *wifiQuality() {
  static const char *Q[] = {"BAD", "WEAK", "OK", "GOOD"};
  int b = wifiBars();
  return b < 0 ? "OFF" : Q[b];
}
// 斷線原因：螢幕只有英文字型，用短的英文；網頁另外翻成中文
const char *wifiWhyShort(uint8_t r) {
  switch (r) {
    case 0: return "";
    case 2: case 15: case 202: case 204: return "wrong password?";
    case 201: return "network not found";
    case 200: case 4: return "signal lost";
    case 3: return "router dropped us";
    case 203: return "router refused";
    default: return "disconnected";
  }
}

// 訊息同時送到 USB 和 WiFi 上的電腦（start_meter.bat 視窗會顯示 [ESP32] 開頭）
void logf(const char *fmt, ...) {
  char b[200];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof b, fmt, ap);
  va_end(ap);
  Serial.print(b);
  if (dataCli && dataCli.connected()) dataCli.print(b);
}

// ---------------- 資料 ----------------
struct Proj { char name[32]; char model[12]; uint32_t rate; };
struct Data {
  bool have = false, apiOk = false;
  float u5 = 0, uw = 0;
  uint32_t r5 = 0, rw = 0, today = 0;
  int32_t tz = 8 * 3600;
  uint32_t at = 0;     // 這筆資料的時間（epoch），電腦離線時顯示「最後更新」
  Proj p[3];
  uint8_t np = 0;
  int ce = 0;          // 桌面 App / 網頁版：最近 5 分鐘 5 小時用量增加多少（0.1% 為單位）
  uint64_t lt = 0;     // 累計 token（電腦算的：這台電腦上 Claude Code 所有紀錄）
};
Data D;
uint32_t lastMsg = 0, lastActive = 0;
int fps = 0;
static const uint32_t FRAME_MS = 15;
uint32_t epochAt = 0, epochMs = 0;
uint32_t nowEpoch() {
  if (epochAt) return epochAt + (millis() - epochMs) / 1000;
  time_t t = time(nullptr);                       // WiFi 模式：電腦沒送時間時用網路校時
  return t > 1700000000 ? (uint32_t)t : 0;
}

static const int HN = 48;
uint32_t hist[HN];
uint32_t lastHist = 0;

int page = 0;
uint32_t hopAt = 0;
uint32_t switchCount = 0;   // 換頁次數：決定這次要播哪一段花樣
#include "pc_stats.h"       // 第 5 頁：電腦效能

// ---------------- 排行榜（多台顯示器連動）----------------
// 電腦端（pc/leaderboard.py）在同一個網路裡跟其他 ClaudeMeter 交換用量、排好名次，每 2 秒送一行：
//   L s=<0 5小時|1 每週|2 今日token> n=<總人數> r=名次,名字,5h%,週%,今日token,旗標;...   旗標 bit0 = 自己、bit1 = 正在用
//   L n=0   電腦端關掉排行榜：第 5 頁藏起來
struct LbRow { uint8_t rank; char name[10]; int8_t u5, uw; uint32_t td; uint8_t fl; };
static const int LB_ROWS = 5;
LbRow LB[LB_ROWS];
uint8_t lbRows = 0, lbN = 0, lbSort = 0;
uint32_t lbAt = 0;
bool lbOn() { return lbRows && lbN && millis() - lbAt < 30000; }   // 30 秒沒收到（電腦關了）就收起來
// 第 5、6 頁只有電腦端有送資料才出現；按鈕換頁、頁首點點、設定網頁都看這裡
bool pageOn(int p) { return p >= 0 && (p < 4 || (p == 4 && lbOn()) || (p == PC_PAGE && pcFresh())); }
int nPages() { int n = 0; for (int p = 0; p < NPAGES_MAX; p++) n += pageOn(p); return n; }
int pageMask() { int m = 0; for (int p = 0; p < NPAGES_MAX; p++) if (pageOn(p)) m |= 1 << p; return m; }
int nextPage(int p) { for (int i = 1; i <= NPAGES_MAX; i++) { int n = (p + i) % NPAGES_MAX; if (pageOn(n)) return n; } return 0; }
void parseLbLine(char *s) {
  uint8_t n = 0, srt = 0, rows = 0;
  LbRow tmp[LB_ROWS];
  char *save = nullptr;
  for (char *tok = strtok_r(s + 2, " ", &save); tok; tok = strtok_r(nullptr, " ", &save)) {
    char *eq = strchr(tok, '=');
    if (!eq) continue;
    *eq = 0;
    char *v = eq + 1;
    if (!strcmp(tok, "n")) n = constrain(atoi(v), 0, 255);
    else if (!strcmp(tok, "s")) srt = constrain(atoi(v), 0, 2);
    else if (!strcmp(tok, "r")) {
      char *s2 = nullptr;
      for (char *item = strtok_r(v, ";", &s2); item && rows < LB_ROWS; item = strtok_r(nullptr, ";", &s2)) {
        char *f[6] = {};
        char *s3 = nullptr;
        int k = 0;
        for (char *x = strtok_r(item, ",", &s3); x && k < 6; x = strtok_r(nullptr, ",", &s3)) f[k++] = x;
        if (k < 6) continue;
        LbRow &R = tmp[rows++];
        R.rank = constrain(atoi(f[0]), 1, 255);
        strlcpy(R.name, f[1], sizeof R.name);
        R.u5 = constrain(atoi(f[2]), -1, 100);
        R.uw = constrain(atoi(f[3]), -1, 100);
        R.td = strtoul(f[4], nullptr, 10);
        R.fl = atoi(f[5]);
      }
    }
  }
  memcpy(LB, tmp, sizeof(LbRow) * rows);
  lbRows = rows; lbN = n; lbSort = srt; lbAt = millis();
}

// ---------------- 序列埠協定 ----------------
// 每行一筆：U t=<epoch> tz=<秒> ok=1 u5=42.7 r5=<epoch> uw=18 rw=<epoch> td=<今日token> p=名稱,模型,每分鐘;名稱,模型,每分鐘
void triggerGameOver(uint8_t which, bool count = true);
void noteLifetime(uint64_t lt);
void drawOta(int pct, const char *msg);
void parseLine(char *s) {
  if (s[0] != 'U' || s[1] != ' ') return;
  Data n = D;
  n.np = 0;
  char *save = nullptr;
  for (char *tok = strtok_r(s + 2, " ", &save); tok; tok = strtok_r(nullptr, " ", &save)) {
    char *eq = strchr(tok, '=');
    if (!eq) continue;
    *eq = 0;
    const char *k = tok;
    char *v = eq + 1;
    if (!strcmp(k, "t")) { epochAt = strtoul(v, nullptr, 10); epochMs = millis(); n.at = epochAt; }
    else if (!strcmp(k, "tz")) n.tz = atol(v);
    else if (!strcmp(k, "ok")) n.apiOk = v[0] == '1';
    else if (!strcmp(k, "u5")) n.u5 = atof(v);
    else if (!strcmp(k, "r5")) n.r5 = strtoul(v, nullptr, 10);
    else if (!strcmp(k, "uw")) n.uw = atof(v);
    else if (!strcmp(k, "rw")) n.rw = strtoul(v, nullptr, 10);
    else if (!strcmp(k, "td")) n.today = strtoul(v, nullptr, 10);
    else if (!strcmp(k, "ce")) n.ce = atoi(v);
    else if (!strcmp(k, "lt")) n.lt = strtoull(v, nullptr, 10);
    else if (!strcmp(k, "p")) {
      char *s2 = nullptr;
      for (char *item = strtok_r(v, ";", &s2); item && n.np < 3; item = strtok_r(nullptr, ";", &s2)) {
        char *s3 = nullptr;
        char *a = strtok_r(item, ",", &s3);
        char *b = strtok_r(nullptr, ",", &s3);
        char *c = strtok_r(nullptr, ",", &s3);
        if (!a) continue;
        Proj &P = n.p[n.np++];
        strlcpy(P.name, a, sizeof(P.name));
        strlcpy(P.model, b ? b : "", sizeof(P.model));
        P.rate = c ? strtoul(c, nullptr, 10) : 0;
      }
    }
  }
  n.have = true;
  if (n.tz != S.tz) { S.tz = n.tz; }
  D = n;
  lastMsg = millis();
  // 用量剛好衝到 100%：跳一次 GAME OVER（掉下來再衝上去會再跳）
  static bool over5 = false, overW = false;
  if (D.apiOk) {
    bool a = D.u5 >= 99.95f, b = D.uw >= 99.95f;
    if (S.gameOver && a && !over5) triggerGameOver(1);
    else if (S.gameOver && b && !overW) triggerGameOver(2);
    over5 = a; overW = b;
  }
  if ((D.np && D.p[0].rate) || D.ce > 0) lastActive = millis();
  if (D.lt) noteLifetime(D.lt);
}

void parseColorLine(char *s);
void blSetup();
void parseLbLine(char *s);
void handleLine(char *l) {
  if (l[0] == 'C' && l[1] == ' ') parseColorLine(l);
  else if (l[0] == 'S' && l[1] == ' ') parsePcLine(l);
  else if (l[0] == 'L' && l[1] == ' ') parseLbLine(l);
  else parseLine(l);
}
struct LineBuf { char b[512]; size_t n = 0; };
LineBuf serBuf, netBuf;
void feed(LineBuf &L, char c) {
  if (c == '\n') { L.b[L.n] = 0; handleLine(L.b); L.n = 0; }
  else if (c != '\r' && L.n < sizeof(L.b) - 1) L.b[L.n++] = c;
}
// USB 線：除了 U / C，還有電腦 App 的請求（R / B / E，見下面「USB 線」那段）
bool rpcLine(char *l);
void rpcChunk(int id, const uint8_t *b, size_t n);
extern size_t rpcRawNeed;
extern int rpcRawId;
void readSerial() {
  static uint8_t raw[1024];
  static size_t got = 0;
  while (Serial.available()) {
    int c = Serial.read();
    if (rpcRawNeed) {                                   // 正在收一塊上傳的資料（二進位，不是一行一行）
      raw[got++] = (uint8_t)c;
      if (got >= rpcRawNeed) { size_t n = got; got = 0; rpcRawNeed = 0; rpcChunk(rpcRawId, raw, n); }
      continue;
    }
    if (c == '\n') {
      serBuf.b[serBuf.n] = 0;
      if (!rpcLine(serBuf.b)) handleLine(serBuf.b);
      serBuf.n = 0;
    } else if (c != '\r' && serBuf.n < sizeof(serBuf.b) - 1) serBuf.b[serBuf.n++] = (char)c;
  }
}
void readNet() {
  if (!wifiMode) return;
  if (!dataCli || !dataCli.connected()) {
    WiFiClient c = dataSrv.available();
    if (c) {
      dataCli = c;
      netBuf.n = 0;
      dataCli.print("HELLO claude-meter\n");
      logf("[wifi] 電腦已連線：%s\n", dataCli.remoteIP().toString().c_str());
    }
  }
  while (dataCli && dataCli.connected() && dataCli.available()) feed(netBuf, (char)dataCli.read());
}

bool linked() { return D.have && millis() - lastMsg < LINK_TIMEOUT; }
void saveSettings() { prefs.putBytes("cfg", &S, sizeof(S)); }
bool setKey(const char *k, int v);
void applySettings(const Settings &old);

// ---------------- 按鈕 ----------------
uint32_t wakeUntil = 0;          // 暗屏時按一下：亮到這個時間
bool screenDim();
void handleButton() {
  static bool stable = HIGH, lastRaw = HIGH, longDone = false;
  static uint32_t tChange = 0, tDown = 0;
  uint32_t m = millis();
  bool raw = digitalRead(PIN_BTN);
  if (raw != lastRaw) { lastRaw = raw; tChange = m; }
  if (m - tChange > 25 && raw != stable) {
    stable = raw;
    if (stable == LOW) { tDown = m; longDone = false; }
    else if (!longDone) {
      if (screenDim()) wakeUntil = m + S.wakeSec * 1000UL;            // 暗著：這一下只把螢幕叫醒，不換頁
      else {
        page = nextPage(page); hopAt = m ? m : 1; switchCount++;
        if (wakeUntil && (int32_t)(wakeUntil - m) > 0) wakeUntil = m + S.wakeSec * 1000UL;   // 醒著時操作：延長
      }
    }
  }
  if (stable == LOW && !longDone && m - tDown > 1500) {
    longDone = true;
    S.rot = (S.rot == 1) ? 3 : 1;
    tft.setRotation(S.rot);
    saveSettings();
  }
}

// ---------------- 吉祥物 ----------------
enum St { S_IDLE, S_WORK, S_WORRY, S_SLEEP, S_LOOK, S_DOWN };
static const int NST = 6;
static const char *ST_NAME[NST] = {"idle", "work", "worry", "sleep", "look", "down"};

// ---- 自訂吉祥物：在設定網頁上傳 GIF（瀏覽器先轉好），存在 ESP32 的快閃記憶體（LittleFS）/m/<狀態>_<1~3>.cms ----
// CMS1 格式：'CMS1' w h 格數 版本 | ax ay 本體寬 本體高 | 每格毫秒 u16×N | 每格資料位置 u32×N | RLE 資料
//   RLE：位元組 t，t≥0x80 = 透明 (t&0x7F)+1 個；否則 t+1 個同色，後面接 RGB565（小端）
static const int MAXCF = 24;                       // 每段最多幾格
static const size_t MAX_CLIP_BYTES = 96 * 1024;
struct SlotInfo { bool ok; uint8_t w, h, n, ax, ay, bw, bh; uint16_t ms[MAXCF]; uint32_t size; };
SlotInfo slots[NST][3];
SlotInfo trialInfo;
int custBase = 200;   // 自訂角色共用的放大倍率 ×100：依最大的本體決定，所有動作一樣大
int custUp = 0;       // 本體底部以上最高幾格（含頭上的特效），用來決定本體要不要往下挪
int custBH = 16;
bool fsOk = false;

String slotPath(int st, int v) {                    // v = 3：試播中的那一段（還沒按儲存）
  if (v == 3) return "/m/trial.cms";
  return String("/m/") + ST_NAME[st] + "_" + (v + 1) + ".cms";
}
// 試播：網頁選了新 GIF 先放在 /m/trial.cms，螢幕一直播它；按「儲存」才換進欄位，「取消」就丟掉
bool trialOn = false;
int trialSt = 0, trialV = 0;
int8_t trialX = 0, trialY = 0, trialZ = 0;
uint32_t trialUntil = 0;
static const uint32_t TRIAL_MS = 10 * 60000UL;          // 忘了按儲存或取消：10 分鐘後自動結束
bool parseSlot(String n, int &st, int &v) {      // "work_2.cms" → work, 第 2 段
  int dot = n.lastIndexOf('.');
  if (dot >= 0) n = n.substring(0, dot);
  int us = n.lastIndexOf('_');
  if (us < 0) return false;
  String b = n.substring(0, us);
  v = n.substring(us + 1).toInt() - 1;
  if (v < 0 || v > 2) return false;
  for (st = 0; st < NST; st++) if (b == ST_NAME[st]) return true;
  return false;
}
bool parseHeader(const uint8_t *b, size_t len, size_t total, SlotInfo &si) {
  if (len < 12 || memcmp(b, "CMS1", 4)) return false;
  si.w = b[4]; si.h = b[5]; si.n = b[6]; si.ax = b[8]; si.ay = b[9]; si.bw = b[10]; si.bh = b[11];
  if (!si.w || !si.h || si.w > 96 || si.h > 96 || !si.n || si.n > MAXCF) return false;
  size_t hdr = 12 + 6 * si.n;
  if (len < hdr || total <= hdr) return false;
  for (int k = 0; k < si.n; k++) {
    si.ms[k] = b[12 + 2 * k] | b[13 + 2 * k] << 8;
    const uint8_t *o = b + 12 + 2 * si.n + 4 * k;
    uint32_t off = o[0] | o[1] << 8 | o[2] << 16 | (uint32_t)o[3] << 24;
    if (hdr + off >= total) return false;
  }
  return true;
}
// 目前在播的自訂片段整段讀進記憶體（只留一段，省 RAM）
uint8_t *clipBuf = nullptr;
size_t clipLen = 0;
int clipSt = -1, clipV = -1;
void freeClip() { free(clipBuf); clipBuf = nullptr; clipLen = 0; clipSt = clipV = -1; }
const uint8_t *loadClip(int st, int v) {
  if (st == clipSt && v == clipV && clipBuf) return clipBuf;
  freeClip();
  File f = LittleFS.open(slotPath(st, v), "r");
  if (!f) return nullptr;
  size_t L = f.size();
  uint8_t *b = L <= MAX_CLIP_BYTES ? (uint8_t *)malloc(L) : nullptr;
  if (b && f.read(b, L) == L) { clipBuf = b; clipLen = L; clipSt = st; clipV = v; }
  else free(b);
  f.close();
  return clipBuf;
}
uint8_t animGen = 0;                                // 片段表有變（上傳/刪除）就 +1，播放器會重新開始
// 所有自訂動作共用一個基本倍率（依最大的本體決定，大家一樣大），試播中的也算進去
void computeScale() {
  int mbw = 0, mbh = 0, up = 0;
  for (int st = 0; st < NST; st++)
    for (int v = 0; v < 4; v++) {
      const SlotInfo &si = v == 3 ? trialInfo : slots[st][v];
      if (v == 3 && (!trialOn || st != trialSt)) continue;
      if (!si.ok) continue;
      mbw = max(mbw, (int)si.bw); mbh = max(mbh, (int)si.bh); up = max(up, (int)si.ay);
    }
  // 跟以前 sprite2h.py 一樣：本體 20 格以內放大 2 倍，更大的就縮到大約 40 像素高
  custBase = (mbw * 2 <= 40 && mbh * 2 <= 40) ? 200 : max(30, 4000 / max(1, max(mbw, mbh)));
  custUp = up;
  custBH = mbh ? mbh : 16;
}
void indexClips() {
  freeClip();
  int cnt = 0;
  for (int st = 0; st < NST; st++)
    for (int v = 0; v < 3; v++) {
      SlotInfo &si = slots[st][v];
      si.ok = false;
      if (!fsOk) continue;
      File f = LittleFS.open(slotPath(st, v), "r");
      if (!f) continue;
      static uint8_t hb[12 + 6 * MAXCF];
      size_t L = f.read(hb, sizeof hb), total = f.size();
      f.close();
      if (total > MAX_CLIP_BYTES || !parseHeader(hb, L, total, si)) continue;
      si.size = total;
      si.ok = true;
      cnt++;
    }
  computeScale();
  animGen++;
  logf("[mascot] 自訂動作 %d 段（倍率 %d%%）\n", cnt, custBase);
}

// 一段動作：fox = 內建小橘狐（程式裡的陣列），否則是自訂片段第 v 段
struct ClipRef { const uint16_t *raw; int8_t v; uint8_t w, h, ax, ay, n; uint16_t ms; const uint16_t *msList; };
struct Anim { ClipRef c[3]; uint8_t n; int st; bool fox; };

Anim foxAnim(St s) {
  const SpriteClip *cl; int n;
  switch (s) {
    case S_WORK:  cl = fox_work_clips;  n = sizeof fox_work_clips / sizeof *fox_work_clips; break;
    case S_WORRY: cl = fox_worry_clips; n = sizeof fox_worry_clips / sizeof *fox_worry_clips; break;
    case S_SLEEP: cl = fox_sleep_clips; n = sizeof fox_sleep_clips / sizeof *fox_sleep_clips; break;
    case S_LOOK:  cl = fox_look_clips;  n = sizeof fox_look_clips / sizeof *fox_look_clips; break;
    case S_DOWN:  cl = fox_down_clips;  n = sizeof fox_down_clips / sizeof *fox_down_clips; break;
    default:      cl = fox_idle_clips;  n = sizeof fox_idle_clips / sizeof *fox_idle_clips; break;
  }
  Anim a{};
  a.st = s; a.fox = true; a.n = min(n, 3);
  for (int i = 0; i < a.n; i++) a.c[i] = ClipRef{cl[i].data, -1, FOX_W, FOX_H, 8, 16, cl[i].frames, cl[i].ms, nullptr};
  return a;
}
// 這個狀態有上傳自己的動作就用自己的（第 1 段是主動作，第 2、3 段是花樣），一段都沒有就用小橘狐
Anim pickAnim(St s) {
  Anim a{};
  a.st = s;
  for (int v = 0; v < 3; v++) {
    const SlotInfo &si = slots[s][v];
    if (si.ok) a.c[a.n++] = ClipRef{nullptr, (int8_t)v, si.w, si.h, si.ax, si.ay, si.n, 0, si.ms};
  }
  return a.n ? a : foxAnim(s);
}

St mascotState() {
  bool on = linked();
  // 5 小時或每週用到 100%：除了第 3 頁（重置倒數），全部倒地
  if (on && D.apiOk && (D.u5 >= 99.95f || D.uw >= 99.95f) && page != 2) return S_DOWN;
  bool eating = on && ((D.np && D.p[0].rate > 0) || D.ce > 0);   // 本機專案在跑，或 App / 網頁版用量在上升
  float lv = max(D.u5, D.uw);
  if (!on || (!eating && lastActive && millis() - lastActive > (uint32_t)S.sleepMin * 60000UL)) return S_SLEEP;
  if (D.apiOk && lv >= S.worryPct && (S.worryPages >> page & 1)) return S_WORRY;
  if (page == 1) return eating ? S_WORK : S_IDLE;
  if (page == 2) return S_LOOK;
  return eating ? S_WORK : S_IDLE;               // 第 1、4 頁
}
// 螢幕現在是暗的嗎（吉祥物睡著且睡覺亮度比較低，而且沒被按鈕叫醒）
bool screenDim() {
  if (wakeUntil && (int32_t)(wakeUntil - millis()) > 0) return false;
  wakeUntil = 0;
  return mascotState() == S_SLEEP && S.sbr < S.bri;
}
// 在網頁上傳或調整某一段動作後，螢幕直接播那一段幾秒，馬上看得到效果
int forceSt = -1, forceV = 0;
uint32_t forceUntil = 0;
void previewSlot(int st, int v) { forceSt = st; forceV = v; forceUntil = millis() + 6000; }

static inline int fdiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }   // 往下取整的除法（負數也正確）

// 依序吐出一格裡的每個像素（內建陣列直接讀；自訂片段一邊解壓縮一邊讀）
struct PixSrc {
  const uint16_t *raw = nullptr;
  const uint8_t *p = nullptr, *end = nullptr;
  uint16_t run = 0, col = 0xF81F;
  inline uint16_t next() {
    if (raw) return pgm_read_word(raw++);
    if (!run) {
      if (p >= end) return 0xF81F;
      uint8_t t = *p++;
      if (t & 0x80) { run = (t & 0x7F) + 1; col = 0xF81F; }
      else {
        if (p + 2 > end) { p = end; return 0xF81F; }
        run = t + 1; col = p[0] | p[1] << 8; p += 2;
      }
    }
    run--;
    return col;
  }
};

// 播放器：記住目前播哪一段、第幾格、這格從什麼時候開始
int curKey = -1;
uint8_t curClip = 0, curFrame = 0, curGen = 0;
uint32_t frameStart = 0;

void drawMascot() {
  uint32_t now = millis();
  St s = mascotState();
  if (trialOn && (int32_t)(now - trialUntil) > 0) { trialOn = false; LittleFS.remove("/m/trial.cms"); freeClip(); computeScale(); }
  bool forced = forceUntil && (int32_t)(forceUntil - now) > 0;
  if (forced) s = (St)forceSt;
  else forceUntil = 0;
  Anim a;
  if (trialOn) {                                        // 試播：一直播網頁剛選的那一段
    forced = true; s = (St)trialSt; forceV = 3;
    const SlotInfo &si = trialInfo;
    a = Anim{};
    a.st = s; a.n = 1;
    a.c[0] = ClipRef{nullptr, 3, si.w, si.h, si.ax, si.ay, si.n, 0, si.ms};
  } else {
    a = pickAnim(s);
    if (forced && !a.fox)                               // 預覽：只播指定的那一段
      for (int i = 0; i < a.n; i++) if (a.c[i].v == forceV) { a.c[0] = a.c[i]; a.n = 1; break; }
  }
  uint32_t defPer = s == S_WORK ? 160 : s == S_WORRY ? 120 : s == S_LOOK ? 600 : s == S_DOWN ? 200 : 380;
  int key = a.st * 2 + (a.fox ? 0 : 1) + (forced ? 100 + forceV * 10 : 0);
  bool restart = key != curKey || curGen != animGen;
  if (S.varOnSwitch) {
    // 每換一次頁就輪到下一段；停在同一頁就一直重播這一段
    uint8_t want = a.n ? switchCount % a.n : 0;
    if (restart || want != curClip) { curClip = want; restart = true; }
  } else if (restart) curClip = 0;                    // 換狀態或換頁：從主動作開始
  if (curClip >= a.n) { curClip = 0; restart = true; }
  if (restart) { curKey = key; curGen = animGen; curFrame = 0; frameStart = now; }
  auto dur = [&](const ClipRef &c, int f) -> uint32_t {
    uint16_t m = c.msList ? c.msList[f] : c.ms;
    return m ? m : defPer;
  };
  if (now - frameStart > 10000) frameStart = now;    // 很久沒畫（例如在更新韌體）就不要追
  for (int guard = 0; guard < 64 && now - frameStart >= dur(a.c[curClip], curFrame); guard++) {
    frameStart += dur(a.c[curClip], curFrame);
    if (++curFrame >= a.c[curClip].n) {                // 播完一輪
      curFrame = 0;
      if (!S.varOnSwitch) {
        if (curClip != 0) curClip = 0;                 // 花樣播完回到主動作
        else if (a.n > 1 && (int)random(100) < S.varChance) curClip = 1 + random(a.n - 1);
      }
    }
  }
  const ClipRef *cp = &a.c[curClip];
  uint8_t fi = curFrame;
  const uint8_t *cb = nullptr;
  Anim fb;
  if (!a.fox && !(cb = loadClip(a.st, cp->v))) {      // 讀不到（記憶體不夠之類）：先用小橘狐頂著
    fb = foxAnim(s);
    a.fox = true;
    cp = &fb.c[0];
    fi = curFrame % cp->n;
  }
  const ClipRef &c = *cp;
  {  // 換動作時回報給電腦（start_meter.bat 視窗會顯示 [ESP32] 開頭的訊息）
    // 跟上一行一樣就不送；就算一直切換也最多每秒 5 行（寫序列埠會卡住畫面，也會把電腦的記錄洗爆）
    static const char *SN[] = {"idle 待機", "work 工作中", "worry 緊張", "sleep 睡覺", "look 東張西望", "down 倒地"};
    static char last[96] = "";
    static uint32_t lastT = 0;
    char msg[96];
    snprintf(msg, sizeof msg, "[mascot] page%d  %s  %s%s  片段%d/%d（%d 格）", page + 1, SN[s], a.fox ? "小橘狐" : "自訂圖",
             c.v == 3 ? "（試播）" : "", curClip + 1, a.n, c.n);
    if (strcmp(msg, last) && now - lastT >= 200) {
      strlcpy(last, msg, sizeof last);
      lastT = now;
      logf("%s\n", msg);
    }
  }
  PixSrc src;
  if (a.fox) src.raw = c.raw + (size_t)fi * c.w * c.h;
  else {
    const uint8_t *o = cb + 12 + 2 * c.n + 4 * fi;
    uint32_t off = o[0] | o[1] << 8 | o[2] << 16 | (uint32_t)o[3] << 24;
    src.p = cb + 12 + 6 * c.n + off;
    src.end = cb + clipLen;
  }
  // 放大倍率 e = 基本倍率 × 設定的大小 %；用整數算每一格的起點，格子大小會自動分配（例如 2.5 倍 = 2、3、2、3…）
  // 每段自己的大小（設定網頁 ＋／－，以 10% 為一格）
  int slotPct = a.fox ? 100 : 100 + 10 * (c.v == 3 ? trialZ : S.gzs[a.st][c.v]);
  const int e100 = a.fox ? 2 * S.zoom : custBase * S.zoom / 100 * slotPct / 100;   // 倍率 × 100
  const int bh = a.fox ? 16 : custBH;
  // 可以畫的區域：預設右上角；第 3 頁會依版面調整
  int ay0 = AREA_Y0, ay1 = AREA_Y1;
  bool bottomAlign = false;
  if (page == 2 && D.have) {
    if (S.p3 == 2) { ay0 = 58; ay1 = 99; bottomAlign = true; }   // B 圓環：右下，站在底部資訊列上面
    else if (S.p3 == 3) ay1 = 61;                                // C1：不要壓到分隔線
    else if (S.p3 == 4) ay1 = 64;                                // C2：不要壓到卡片
  }
  int by = a.fox ? 51 : constrain(AREA_Y0 + (custUp * e100 + 99) / 100, 51, 66);   // 頭上有特效：本體往下挪
  if (bottomAlign) by = ay1 - 1;
  int need = ay0 + (bh * e100 + 99) / 100;                      // 本體放大後，頭頂不要撞到頁首
  if (by < need) by = need;
  if (by > ay1 - 1) by = ay1 - 1;
  // 位置（設定網頁）：整體上下 + 這一段自己的上下左右微調；可畫範圍跟著移
  // 往下太多會壓到文字，往上會被頁首切掉
  int dx = a.fox ? 0 : (c.v == 3 ? trialX : S.gox[a.st][c.v]);
  int dy = S.oy + (a.fox ? 0 : (c.v == 3 ? trialY : S.goy[a.st][c.v]));
  int cx = S.cx + dx;
  by += dy;
  ay0 = max(15, ay0 + min(0, dy));
  ay1 = min(128, ay1 + max(0, dy));
  int ax0 = max(0, AREA_X0 + min(0, dx));
  int hop = (hopAt && now - hopAt < 360) ? 4 : 0;
  for (int j = 0; j < c.h; j++) {
    int Y0 = by + fdiv((j - c.ay) * e100, 100) - hop;
    int Y1 = by + fdiv((j + 1 - c.ay) * e100, 100) - hop;
    bool rowOk = Y0 >= ay0 && Y1 <= ay1 && Y1 > Y0;
    for (int i = 0; i < c.w; i++) {
      uint16_t col = src.next();                       // 每個像素都要讀（解壓縮要照順序）
      if (!rowOk || col == 0xF81F) continue;
      int X0 = cx + fdiv((i - c.ax) * e100, 100);
      int X1 = cx + fdiv((i + 1 - c.ax) * e100, 100);
      if (X0 < ax0 || X1 > AREA_X1 || X1 <= X0) continue;
      spr.fillRect(X0, Y0, X1 - X0, Y1 - Y0, E(col));
    }
  }
  if (s == S_SLEEP && a.fox) {   // 小橘狐睡覺時頭上冒 z（自訂角色用它自己的特效）
    spr.setTextDatum(TL_DATUM);
    spr.setTextColor(E(GRAY));
    spr.drawString((now / 700) % 2 ? "z" : "Z", cx + 13, max(ay0, by - (bh * e100) / 100 - 2), 1);
  }
}

// ---------------- 小工具 ----------------
void fmtK(uint32_t n, char *out, size_t sz) {
  if (n >= 1000000) snprintf(out, sz, "%.2fM", n / 1e6);
  else if (n >= 1000) snprintf(out, sz, "%.1fk", n / 1e3);
  else snprintf(out, sz, "%lu", (unsigned long)n);
}
void clipTo(const char *src, char *dst, size_t maxChars) {
  size_t L = strlen(src);
  if (L <= maxChars) { strcpy(dst, src); return; }
  memcpy(dst, src, maxChars - 1);
  dst[maxChars - 1] = '~';
  dst[maxChars] = 0;
}
void bar(int x, int y, int w, int h, float p, uint16_t col) {
  if (p < 0) p = 0;
  if (p > 100) p = 100;
  spr.fillRoundRect(x, y, w, h, h / 2, E(TRACK));
  int fw = max(h, (int)(w * p / 100.0f));
  spr.fillRoundRect(x, y, fw, h, h / 2, E(col));
}
void header(const char *title) {
  bool stale = D.have && !linked();             // 電腦離線：標題改成最後更新時間
  spr.fillRect(0, 0, 160, 15, E(stale ? C(120, 120, 128) : ORANGE));
  spr.setTextDatum(TL_DATUM);
  spr.setTextColor(E(HEADINK));
  if (stale && D.at) {
    char b[24];
    time_t x = (time_t)D.at + S.tz;
    struct tm t;
    gmtime_r(&x, &t);
    snprintf(b, sizeof b, "PC OFF  LAST %02d:%02d", t.tm_hour, t.tm_min);
    spr.drawString(b, 5, 4, 1);
  } else spr.drawString(title, 5, 4, 1);
  // 右上角：頁數點點（頁數變多會自動往左長），WiFi 訊號圖示接在點點左邊
  const int np = nPages();
  const int dot0 = 154 - (np - 1) * 7;
  if (wifiMode) {                               // WiFi 訊號小圖示：實心格數 = 訊號強度；斷線時空心並閃爍
    int bars = wifiBars();
    int wx = dot0 - 7 - 8;
    bool blinkOff = bars < 0 && (millis() / 500) % 2;
    for (int k = 0; k < 3 && !blinkOff; k++) {
      int h = 2 + k * 2;
      if (k < bars) spr.fillRect(wx + k * 3, 11 - h, 2, h, E(HEADINK));
      else spr.drawRect(wx + k * 3, 11 - h, 2, h, E(C(160, 90, 66)));
    }
    if (bars == 0) spr.drawPixel(wx, 10, E(HEADINK));       // 0 格：留一個點表示「有連上但很弱」
  }
  for (int p = 0, i = 0; p < NPAGES_MAX; p++) {       // 只畫有出現的頁
    if (!pageOn(p)) continue;
    if (p == page) spr.fillCircle(dot0 + i * 7, 7, 2, E(HEADINK));
    else spr.drawCircle(dot0 + i * 7, 7, 2, E(C(160, 90, 66)));
    i++;
  }
}
void localTm(uint32_t ep, struct tm *t) {
  time_t x = (time_t)ep + S.tz;
  gmtime_r(&x, t);
}
const char *WD[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
const char *MO[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

// ---------------- 字型風格（設定網頁可換；不用改 TFT_eSPI 的設定檔） ----------------
// 0 預設（TFT_eSPI 內建）、1 像素風（內建小字放大）、2 7 段 LCD（直接畫線段）、3~5 抗鋸齒字（fonts_gen.h）
// 三種大小對應原本的字型 1（小）、2（中）、4（大）
static const uint8_t CLS_FONT[3] = {1, 2, 4};
static const uint8_t CLS_H[3] = {8, 16, 26};
static inline int fontClass(uint8_t font) { return font >= 4 ? 2 : font >= 2 ? 1 : 0; }
// 「數字」：有數字、而且數字不比英文字母少（例如 65%、1:43:58、2d 06h）
static bool numericText(const char *s) {
  int d = 0, l = 0;
  for (; *s; s++) { if (*s >= '0' && *s <= '9') d++; else if ((*s | 32) >= 'a' && (*s | 32) <= 'z') l++; }
  return l == 0 || d >= l;
}
static int styleFor(const char *s, uint8_t font) {
  if (!S.fst || S.fst >= FS_N) return 0;
  if (S.fsc == 0 && (font < 2 || !numericText(s))) return 0;    // 只換大數字
  if (font < 2 && (S.fst == 2 || S.fst == 5)) return 0;          // 7 段、科幻縮到 8 像素看不清楚：小字維持原本的
  if (S.fst == 2 && !numericText(s)) return 0;                   // 7 段沒有英文字：文字為主的維持原本的
  return S.fst;
}
static inline uint16_t mix565(uint16_t a, uint16_t b, uint32_t al) {      // al = 0~32，a 的比例
  uint32_t fa = (a | ((uint32_t)a << 16)) & 0x07E0F81F, fb = (b | ((uint32_t)b << 16)) & 0x07E0F81F;
  uint32_t r = ((fa * al + fb * (32 - al)) >> 5) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}
// ---- 7 段 LCD ----
static const uint8_t SEG7[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
static const uint8_t SG_H[3] = {7, 12, 19}, SG_W[3] = {5, 8, 12}, SG_T[3] = {1, 2, 3}, SG_PAD[3] = {0, 2, 3}, SG_GAP[3] = {1, 1, 3};
static int segAdv(char ch, int c) {
  if (ch >= '0' && ch <= '9') return SG_W[c] + SG_GAP[c];
  if (ch == '-') return SG_W[c] + SG_GAP[c];
  if (ch == ':' || ch == '.') return SG_T[c] + SG_GAP[c] * 2;
  if (ch == ' ') return SG_W[c] / 2 + SG_GAP[c];
  char b[2] = {ch, 0};
  return spr.textWidth(b, CLS_FONT[c]);
}
static void segDigit(int x, int top, int c, uint8_t mask, uint16_t on) {
  int w = SG_W[c], h = SG_H[c], t = SG_T[c];
  int mid = top + (h - t) / 2;
  struct R { int x, y, w, h; } r[7] = {
    {x + t, top, w - 2 * t, t},                    // a 上
    {x + w - t, top + t, t, mid - top - t},        // b 右上
    {x + w - t, mid + t, t, top + h - t - mid - t},// c 右下
    {x + t, top + h - t, w - 2 * t, t},            // d 下
    {x, mid + t, t, top + h - t - mid - t},        // e 左下
    {x, top + t, t, mid - top - t},                // f 左上
    {x + t, mid, w - 2 * t, t},                    // g 中
  };
  for (int k = 0; k < 7; k++) if (mask >> k & 1) spr.fillRect(r[k].x, r[k].y, r[k].w, r[k].h, on);
}
static void drawSeg(const char *s, int x, int y, int c, uint16_t col) {
  int top = y + SG_PAD[c];
  for (; *s; s++) {
    char ch = *s;
    if (ch >= '0' && ch <= '9') segDigit(x, top, c, SEG7[ch - '0'], col);
    else if (ch == '-') segDigit(x, top, c, 0x40, col);
    else if (ch == ':') {
      int t = SG_T[c];
      spr.fillRect(x + SG_GAP[c], top + SG_H[c] * 3 / 10, t, t, col);
      spr.fillRect(x + SG_GAP[c], top + SG_H[c] * 7 / 10 - t / 2, t, t, col);
    } else if (ch == '.') spr.fillRect(x + SG_GAP[c], top + SG_H[c] - SG_T[c], SG_T[c], SG_T[c], col);
    else if (ch != ' ') {                         // 英文字和符號：用原本的字
      char b[2] = {ch, 0};
      spr.setTextDatum(TL_DATUM);
      spr.setTextColor(col);
      spr.drawString(b, x, y, CLS_FONT[c]);
    }
    x += segAdv(ch, c);
  }
}
// ---- 抗鋸齒字 ----
static int aaWidth(const AFont *f, const char *s) {
  int w = 0;
  for (; *s; s++) {
    int i = (uint8_t)*s; if (i < AF_FIRST || i > AF_LAST) i = '?';
    w += pgm_read_byte(f->adv + i - AF_FIRST);
  }
  return w;
}
static void drawAA(const AFont *f, const char *s, int x, int y, uint16_t col) {
  for (; *s; s++) {
    int i = (uint8_t)*s; if (i < AF_FIRST || i > AF_LAST) i = '?';
    i -= AF_FIRST;
    int adv = pgm_read_byte(f->adv + i), xo = (int)pgm_read_byte(f->xo + i) - 128, bw = pgm_read_byte(f->bw + i);
    const uint8_t *p = f->bits + pgm_read_word(f->off + i);
    int bpr = (bw + 1) / 2;
    for (int r = 0; r < f->h; r++) {
      int py = y + r;
      if (py < 0 || py >= 128) continue;
      for (int k = 0; k < bw; k++) {
        uint8_t v = pgm_read_byte(p + r * bpr + k / 2);
        uint8_t a = (k & 1) ? (v & 15) : (v >> 4);
        if (!a) continue;
        int px = x + xo + k;
        if (px < 0 || px >= 160) continue;
        if (a == 15) spr.drawPixel(px, py, col);
        else spr.drawPixel(px, py, mix565(col, spr.readPixel(px, py), (a * 32 + 7) / 15));
      }
    }
    x += adv;
  }
}
static int styledWidth(int st, const char *s, int c) {
  if (st == 1) return strlen(s) * 6 * (c + 1);
  if (st == 2) { int w = 0; for (; *s; s++) w += segAdv(*s, c); return w; }
  return aaWidth(AF_TABLE[st - 3][c], s);
}
// 換了字型比原本寬太多：自動用小一號，版面才不會被撐爆
static int pickClass(int st, const char *s, uint8_t font) {
  int c = fontClass(font);
  int defW = spr.textWidth(s, font);
  while (c > 0 && styledWidth(st, s, c) > defW * 115 / 100 + 3) c--;
  return c;
}
int textW(const char *s, uint8_t font) {
  int st = styleFor(s, font);
  return st ? styledWidth(st, s, pickClass(st, s, font)) : spr.textWidth(s, font);
}
void text(const char *s, int x, int y, uint8_t font, uint16_t col, uint8_t datum = TL_DATUM) {
  int st = styleFor(s, font);
  if (!st) {
    spr.setTextDatum(datum);
    spr.setTextColor(E(col));
    spr.drawString(s, x, y, font);
    return;
  }
  int oc = fontClass(font), c = pickClass(st, s, font);
  int w = styledWidth(st, s, c);
  if (datum == TR_DATUM) x -= w;
  else if (datum == MC_DATUM) { x -= w / 2; y -= CLS_H[oc] / 2; }
  else if (datum == TC_DATUM) x -= w / 2;
  y += (CLS_H[oc] - CLS_H[c]) / 2;                // 用小一號時，上下置中
  uint16_t ec = E(col);
  if (st == 1) {
    spr.setTextDatum(TL_DATUM);
    spr.setTextColor(ec);
    spr.setTextSize(c + 1);
    spr.drawString(s, x, y + (c == 2 ? 1 : 0), 1);
    spr.setTextSize(1);
  } else if (st == 2) drawSeg(s, x, y, c, ec);
  else drawAA(AF_TABLE[st - 3][c], s, x, y, ec);
}

// ---------------- 三頁畫面 ----------------
// 第 1 頁（總覽）在 dials.h：有 6 種錶盤主題

void pageEating() {
  char b[40];
  header("NOW EATING");
  if (D.np && D.p[0].rate) {
    clipTo(D.p[0].name, b, 12);
    text(b, 6, 19, 2, WHITE_);
    if (D.np > 1) snprintf(b, sizeof b, "%s +%d more", D.p[0].model, D.np - 1);
    else snprintf(b, sizeof b, "%s", D.p[0].model);
    text(b, 6, 37, 1, GRAY);
    fmtK(D.p[0].rate, b, sizeof b);
    text(b, 6, 47, 4, TEAL);
    int w = textW(b, 4);
    text("tok/min", 6 + w + 4, 64, 1, GRAY);
  } else if (D.ce > 0) {
    text("App / Web", 6, 19, 2, WHITE_);
    text("Claude desktop/web", 6, 37, 1, GRAY);
    snprintf(b, sizeof b, "+%d.%d%%", D.ce / 10, D.ce % 10);
    text(b, 6, 47, 4, TEAL);
    int w = textW(b, 4);
    text("5h / 5min", 6 + w + 4, 64, 1, GRAY);
  } else {
    text("nobody is", 6, 22, 2, WHITE_);
    text("eating tokens", 6, 40, 2, WHITE_);
  }
  // 每分鐘 token 走勢（最近約 96 秒）：粗線 + 底下填滿，TN 面板上也看得清楚、不會斷
  const int gx = 6, gy = 76, gw = 148, gh = 24;
  const int base = gy + gh - 1;                 // 底線
  spr.drawFastHLine(gx, base, gw, E(TRACK));
  uint32_t mx = 1000;
  for (int i = 0; i < HN; i++) mx = max(mx, hist[i]);
  auto yOf = [&](uint32_t v) { return base - 1 - (int)((uint64_t)v * (gh - 3) / mx); };
  int px = gx, py = yOf(hist[0]);
  for (int i = 1; i < HN; i++) {
    int x = gx + i * (gw - 1) / (HN - 1);
    int y = yOf(hist[i]);
    // 兩點之間逐欄補：先填底下的面積，再畫 2 像素粗的線
    for (int xx = px; xx <= x; xx++) {
      int yy = (x == px) ? y : py + (y - py) * (xx - px) / (x - px);
      spr.drawFastVLine(xx, yy, base - yy, E(TEALFILL));
    }
    spr.drawLine(px, py, x, y, E(TEAL));
    spr.drawLine(px, py - 1, x, y - 1, E(TEAL));
    // 往上或往下跳很多時，補一條垂直粗線，避免看起來斷掉
    if (abs(y - py) > 2) {
      spr.drawFastVLine(x, min(py, y) - 1, abs(y - py) + 2, E(TEAL));
      spr.drawFastVLine(x - 1, min(py, y) - 1, abs(y - py) + 2, E(TEAL));
    }
    px = x; py = y;
  }
  if (D.np > 1) {
    for (int i = 1; i < D.np && i < 3; i++) {
      int y = 106 + (i - 1) * 11;
      clipTo(D.p[i].name, b, 13);
      text(b, 6, y, 1, LIGHT);
      bar(86, y + 2, 40, 4, D.p[0].rate ? 100.0f * D.p[i].rate / D.p[0].rate : 0, TEALBAR);
      fmtK(D.p[i].rate, b, sizeof b);
      text(b, 156, y, 1, GRAY, TR_DATUM);
    }
  } else {
    char k[16];
    fmtK(D.today, k, sizeof k);
    snprintf(b, sizeof b, "TODAY %s tok", k);
    text(b, 6, 110, 1, GRAY);
  }
}

// ---------------- 第 3 頁：重置倒數（5 種版面，設定網頁或 display.json 切換，不用重燒） ----------------
// 剩餘秒數 → 「1:43:58」
void fmtHMS(uint32_t s, char *b, size_t n) {
  snprintf(b, n, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
}
// 剩餘秒數 → 「2d 06h」「6h 12m」「12m 30s」
void fmtLeft(uint32_t s, char *b, size_t n) {
  if (s >= 86400) snprintf(b, n, "%lud %02luh", (unsigned long)(s / 86400), (unsigned long)(s / 3600 % 24));
  else if (s >= 3600) snprintf(b, n, "%luh %02lum", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60));
  else snprintf(b, n, "%lum %02lus", (unsigned long)(s / 60), (unsigned long)(s % 60));
}
// 大時鐘：時、冒號、分分開畫，冒號每秒閃一下，數字不會左右跳
void bigClock(uint32_t now, int x, int y, uint8_t font) {
  if (!now) { text("--:--", x, y, font, DIM); return; }
  struct tm t;
  localTm(now, &t);
  char b[8];
  snprintf(b, sizeof b, "%02d", t.tm_hour);
  text(b, x, y, font, WHITE_);
  x += textW(b, font);
  text(":", x, y, font, (t.tm_sec % 2) ? WHITE_ : DIM);
  x += textW(":", font);
  snprintf(b, sizeof b, "%02d", t.tm_min);
  text(b, x, y, font, WHITE_);
}
// 小時鐘「02:16」
void smallClock(uint32_t now, char *b, size_t n) {
  if (!now) { strlcpy(b, "--:--", n); return; }
  struct tm t;
  localTm(now, &t);
  snprintf(b, n, "%02d:%02d", t.tm_hour, t.tm_min);
}
void dateLine(uint32_t now, int x, int y) {
  if (!now) return;
  struct tm t;
  localTm(now, &t);
  char b[24];
  snprintf(b, sizeof b, "%s, %s %d", WD[t.tm_wday], MO[t.tm_mon], t.tm_mday);
  text(b, x, y, 1, DIM);
}
// 重置的時間點：「@04:00」「@TUE 09:00」
void atTime(uint32_t ep, bool withDay, char *b, size_t n) {
  struct tm t;
  localTm(ep, &t);
  if (withDay) snprintf(b, n, "@%s %02d:%02d", WD[t.tm_wday], t.tm_hour, t.tm_min);
  else snprintf(b, n, "@%02d:%02d", t.tm_hour, t.tm_min);
}
void pctStr(float p, char *b, size_t n) {
  if (D.apiOk) snprintf(b, n, "%d%%", (int)(p + 0.5f));
  else strlcpy(b, "--", n);
}
// 圓環：從 12 點鐘方向順時針畫 p%（0~100）
void ring(int cx, int cy, int ro, int ri, float p, uint16_t col) {
  uint16_t on = E(col), off = E(TRACK);
  float lim = p / 100.0f;
  for (int dy = -ro; dy <= ro; dy++)
    for (int dx = -ro; dx <= ro; dx++) {
      int d2 = dx * dx + dy * dy;
      if (d2 > ro * ro || d2 < ri * ri) continue;
      float f = atan2f((float)dx, (float)-dy) / 6.2831853f;   // 0 = 正上方，順時針增加
      if (f < 0) f += 1.0f;
      spr.drawPixel(cx + dx, cy + dy, f < lim ? on : off);
    }
}

// 共用：先把 5 小時、每週的剩餘時間算好
struct ResetInfo {
  uint32_t now = 0;
  bool h5 = false, wk = false;     // 有沒有資料
  uint32_t left5 = 0, leftW = 0;
};
ResetInfo resetInfo() {
  ResetInfo r;
  r.now = nowEpoch();
  r.h5 = D.apiOk && r.now && D.r5 > r.now;
  r.wk = D.apiOk && r.now && D.rw > r.now;
  if (r.h5) r.left5 = D.r5 - r.now;
  if (r.wk) r.leftW = D.rw - r.now;
  return r;
}

// 0：原本的版面
void pageReset0(const ResetInfo &r) {
  char b[40];
  text("5H RESETS IN", 6, 19, 1, GRAY);
  if (r.h5) { fmtHMS(r.left5, b, sizeof b); text(b, 5, 29, 4, lvl(D.u5)); }
  else text("--:--", 5, 29, 4, DIM);
  if (D.apiOk && D.rw) {
    struct tm t;
    localTm(D.rw, &t);
    snprintf(b, sizeof b, "WEEKLY %s %02d:%02d", WD[t.tm_wday], t.tm_hour, t.tm_min);
    text(b, 6, 60, 1, LIGHT);
  }
  bar(6, 71, 112, 4, D.uw, lvl(D.uw));
  bigClock(r.now, 6, 84, 4);
  dateLine(r.now, 6, 114);
}

// 1：A 倒數為主
void pageResetA(const ResetInfo &r) {
  char b[40];
  text("5H RESETS IN", 6, 20, 1, GRAY);
  if (r.h5) {
    snprintf(b, sizeof b, "%lu:%02lu", (unsigned long)(r.left5 / 3600), (unsigned long)(r.left5 / 60 % 60));
    text(b, 6, 30, 4, lvl(D.u5));
    int w = textW(b, 4);
    snprintf(b, sizeof b, ":%02lu", (unsigned long)(r.left5 % 60));
    text(b, 6 + w + 1, 40, 2, lvl(D.u5));                 // 秒數小一號，底部對齊
  } else text("--:--", 6, 30, 4, DIM);
  bar(6, 64, 96, 5, D.u5, lvl(D.u5));
  pctStr(D.u5, b, sizeof b);
  strlcat(b, " used", sizeof b);
  text(b, 6, 73, 1, DIM);
  spr.drawFastHLine(0, 90, 160, E(TRACK));
  text("WEEKLY", 6, 97, 1, GRAY);
  if (r.wk) { atTime(D.rw, true, b, sizeof b); text(b + 1, 6, 108, 1, LIGHT); }
  bar(66, 100, 48, 4, D.uw, lvl(D.uw));
  pctStr(D.uw, b, sizeof b);
  text(b, 154, 97, 1, lvl(D.uw), TR_DATUM);
  smallClock(r.now, b, sizeof b);
  text(b, 154, 110, 2, WHITE_, TR_DATUM);
}

// 2：B 圓環倒數（圓環 = 5 小時區間還剩多少）
void pageResetB(const ResetInfo &r) {
  char b[40];
  float p = r.h5 ? min(100.0f, r.left5 / 180.0f) : 0;     // 18000 秒 = 100%
  ring(40, 56, 29, 25, p, r.h5 ? lvl(D.u5) : DIM);
  if (r.h5) snprintf(b, sizeof b, "%lu:%02lu", (unsigned long)(r.left5 / 3600), (unsigned long)(r.left5 / 60 % 60));
  else strlcpy(b, "--:--", sizeof b);
  text(b, 40, 52, 2, WHITE_, MC_DATUM);
  text("LEFT", 40, 66, 1, GRAY, MC_DATUM);
  text("5H", 80, 22, 1, GRAY);
  text("resets", 80, 32, 1, DIM);
  if (r.h5) { atTime(D.r5, false, b, sizeof b); text(b + 1, 80, 42, 2, LIGHT); }
  spr.fillRect(0, 100, 160, 28, E(FOOT));
  snprintf(b, sizeof b, "WEEK ");
  pctStr(D.uw, b + 5, sizeof b - 5);
  text(b, 6, 104, 1, lvl(D.uw));
  if (r.wk) { atTime(D.rw, true, b, sizeof b); text(b + 1, 6, 115, 1, LIGHT); }
  smallClock(r.now, b, sizeof b);
  text(b, 154, 106, 2, WHITE_, TR_DATUM);
}

// 3：C1 時鐘 + 上下兩條
void pageResetC1(const ResetInfo &r) {
  char b[40];
  bigClock(r.now, 6, 20, 4);
  dateLine(r.now, 8, 50);
  spr.drawFastHLine(0, 62, 160, E(TRACK));
  // 5 小時
  text("5H", 6, 65, 1, GRAY);
  if (r.h5) { atTime(D.r5, false, b, sizeof b); text(b, 154, 65, 1, DIM, TR_DATUM); }
  if (r.h5) { fmtHMS(r.left5, b, sizeof b); text(b, 6, 73, 2, lvl(D.u5)); }
  else text("--:--:--", 6, 73, 2, DIM);
  pctStr(D.u5, b, sizeof b);
  text(b, 154, 76, 1, lvl(D.u5), TR_DATUM);
  bar(6, 89, 148, 4, D.u5, lvl(D.u5));
  spr.drawFastHLine(0, 96, 160, E(TRACK));
  // 每週
  text("WEEK", 6, 99, 1, GRAY);
  if (r.wk) { atTime(D.rw, true, b, sizeof b); text(b, 154, 99, 1, DIM, TR_DATUM); }
  if (r.wk) { fmtLeft(r.leftW, b, sizeof b); text(b, 6, 107, 2, lvl(D.uw)); }
  else text("--", 6, 107, 2, DIM);
  pctStr(D.uw, b, sizeof b);
  text(b, 154, 110, 1, lvl(D.uw), TR_DATUM);
  bar(6, 122, 148, 4, D.uw, lvl(D.uw));
}

// 4：C2 時鐘 + 左右兩張卡
void resetCard(int x, const char *label, bool have, const char *cd, const char *at, float pct) {
  char b[12];
  spr.fillRoundRect(x, 66, 74, 59, 5, E(FOOT));
  text(label, x + 5, 70, 1, GRAY);
  pctStr(pct, b, sizeof b);
  text(b, x + 69, 70, 1, lvl(pct), TR_DATUM);
  text(have ? cd : "--", x + 5, 80, 2, have ? lvl(pct) : DIM);
  bar(x + 5, 99, 64, 4, pct, lvl(pct));
  if (have) text(at, x + 5, 110, 1, DIM);
}
void pageResetC2(const ResetInfo &r) {
  char cd[20], at[20];
  bigClock(r.now, 6, 20, 4);
  dateLine(r.now, 8, 50);
  fmtHMS(r.left5, cd, sizeof cd);
  atTime(D.r5, false, at, sizeof at);
  resetCard(4, "5H", r.h5, cd, at, D.u5);
  fmtLeft(r.leftW, cd, sizeof cd);
  atTime(D.rw, true, at, sizeof at);
  resetCard(82, "WEEK", r.wk, cd, at, D.uw);
}

void pageReset() {
  header("RESET");
  ResetInfo r = resetInfo();
  switch (S.p3) {
    case 0: pageReset0(r); break;
    case 1: pageResetA(r); break;
    case 2: pageResetB(r); break;
    case 4: pageResetC2(r); break;
    default: pageResetC1(r); break;
  }
}

#include "dials.h"   // 第 1 頁錶盤主題（指針、圓環、像素風…）

String apName() {
  uint8_t m[6];
  WiFi.macAddress(m);
  char b[24];
  snprintf(b, sizeof b, "ClaudeMeter-%02X%02X", m[4], m[5]);
  return String(b);
}

// ---------------- 第 4 頁：系統 ----------------
uint32_t goCount = 0;            // GAME OVER 次數（存起來，重開機不會歸零；網頁測試按鈕不算）
uint64_t lifeTok = 0, lifeSaved = 0;
uint32_t lifeSavedAt = 0;
void noteLifetime(uint64_t lt) {
  lifeTok = lt;
  // 寫快閃記憶體有次數限制：多 10 萬 token 或隔 10 分鐘才存一次
  if (lt != lifeSaved && (lt - lifeSaved > 100000 || millis() - lifeSavedAt > 600000)) {
    prefs.putULong64("lt", lt);
    lifeSaved = lt; lifeSavedAt = millis();
  }
}
void fmtBig(uint64_t n, char *b, size_t sz) {          // 12.45M、1.20B
  if (n >= 1000000000ULL) snprintf(b, sz, "%.2fB", n / 1e9);
  else if (n >= 1000000ULL) snprintf(b, sz, "%.2fM", n / 1e6);
  else if (n >= 1000ULL) snprintf(b, sz, "%.1fk", n / 1e3);
  else snprintf(b, sz, "%u", (unsigned)n);
}
const char *fwDate() {                                  // "Dec  7 2026" → "12/07"
  static char b[8];
  static const char *M = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char *d = __DATE__;
  int mo = (strstr(M, String(d).substring(0, 3).c_str()) - M) / 3 + 1;
  snprintf(b, sizeof b, "%02d/%02d", mo, atoi(d + 4));
  return b;
}
void sysRow(int y, const char *k, const char *v, uint16_t col = LIGHT) {
  text(k, 6, y, 1, GRAY);
  text(v, 154, y, 1, col, TR_DATUM);
}
void pageSystem() {
  char b[40];
  header("SYSTEM");
  text("LIFETIME TOKENS", 6, 19, 1, GRAY);
  if (lifeTok) { fmtBig(lifeTok, b, sizeof b); text(b, 6, 30, 4, TEAL); }
  else text("--", 6, 30, 4, DIM);
  text("Claude Code, this PC", 6, 57, 1, DIM);
  spr.drawFastHLine(0, 68, 160, E(TRACK));
  uint64_t up = esp_timer_get_time() / 1000000ULL;
  snprintf(b, sizeof b, "%ud %02u:%02u:%02u", (unsigned)(up / 86400), (unsigned)(up / 3600 % 24), (unsigned)(up / 60 % 60), (unsigned)(up % 60));
  sysRow(72, "UPTIME", b);
  snprintf(b, sizeof b, "%u KB free", (unsigned)(ESP.getFreeHeap() / 1024));
  sysRow(83, "MEMORY", b);
  snprintf(b, sizeof b, "%u time%s", (unsigned)goCount, goCount == 1 ? "" : "s");
  sysRow(94, "GAME OVER", b, goCount ? RED : LIGHT);
  snprintf(b, sizeof b, "%s  %s", FW_VERSION, fwDate());
  sysRow(105, "FIRMWARE", b);
  if (wifiOk()) snprintf(b, sizeof b, "WiFi %ddBm %s", rssiAvg ? rssiAvg : (int)WiFi.RSSI(), wifiQuality());
  else snprintf(b, sizeof b, "%s", wifiMode ? "WiFi (reconnecting)" : "USB");
  sysRow(116, "LINK", b, linked() ? LIGHT : AMBER);
}

// 第 5 頁：排行榜（同一個網路裡的其他 ClaudeMeter）
static const char *LB_SORT[3] = {"5H", "WEEK", "TODAY"};
void lbValue(const LbRow &R, char *b, size_t n) {
  if (lbSort == 2) { fmtK(R.td, b, n); return; }
  int v = lbSort == 0 ? R.u5 : R.uw;
  if (v < 0) snprintf(b, n, "--"); else snprintf(b, n, "%d%%", v);
}
void pageLeaderboard() {
  char b[24];
  header("LEADERBOARD");
  int mine = -1;
  for (int i = 0; i < lbRows; i++) if (LB[i].fl & 1) mine = i;
  // 左上：我的名次（右上是吉祥物）
  text("MY RANK", 6, 19, 1, GRAY);
  uint8_t rk = mine >= 0 ? LB[mine].rank : 0;
  if (rk) snprintf(b, sizeof b, "#%u", rk); else strcpy(b, "#-");
  uint16_t rc = rk == 1 ? AMBER : rk == 2 ? LIGHT : rk == 3 ? C(205, 127, 50) : TEAL;
  text(b, 5, 29, 4, lbN > 1 ? rc : DIM);
  if (lbN > 1) snprintf(b, sizeof b, "of %u  by %s", lbN, LB_SORT[lbSort]);
  else snprintf(b, sizeof b, "looking for others");
  text(b, 6, 56, 1, lbN > 1 ? LIGHT : AMBER);
  // 下面：最多 5 列
  int maxv = 1;                                       // 今日 token 的長條：以第 1 名為滿
  for (int i = 0; i < lbRows; i++) if ((int)(LB[i].td / 1000) > maxv) maxv = LB[i].td / 1000;
  for (int i = 0; i < lbRows; i++) {
    const LbRow &R = LB[i];
    int y = 69 + i * 11;
    bool me = R.fl & 1;
    if (me) spr.fillRoundRect(2, y - 1, 156, 11, 3, E(TEALDK));
    uint16_t ink = me ? WHITE_ : LIGHT;
    snprintf(b, sizeof b, "%u", R.rank);
    text(b, 6, y + 1, 1, R.rank == 1 ? AMBER : GRAY);
    if (R.fl & 2) spr.fillCircle(19, y + 4, 1, E(GREEN));   // 正在用
    text(R.name, 23, y + 1, 1, ink);
    float p = lbSort == 2 ? R.td / 1000.0f * 100 / maxv : (lbSort == 0 ? R.u5 : R.uw);
    bar(80, y + 3, 44, 4, p < 0 ? 0 : p, lbSort == 2 ? TEALBAR : lvl(p));
    lbValue(R, b, sizeof b);
    text(b, 155, y + 1, 1, ink, TR_DATUM);
  }
}

void pageWaiting() {
  header("CLAUDE USAGE");
  if (!wifiMode) {
    text("WAITING", 6, 24, 2, WHITE_);
    text("FOR PC...", 6, 42, 2, WHITE_);
    text("On your computer run:", 6, 66, 1, GRAY);
    text("start_meter.bat", 6, 78, 1, TEAL);
    text("USB mode (reboot = menu)", 6, 100, 1, DIM);
    text("long-press: rotate", 6, 112, 1, DIM);
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {          // 還沒連上 WiFi：顯示設定熱點
    text("WIFI SETUP", 6, 19, 2, WHITE_);
    text("Connect phone/PC to:", 6, 40, 1, GRAY);
    text(apName().c_str(), 6, 51, 1, TEAL);
    String pw = String("PW  ") + S.apPass;
    text(pw.c_str(), 6, 62, 1, TEAL);
    text("then open 192.168.4.1", 6, 76, 1, LIGHT);
    if (S.ssid[0]) {
      char b[40];
      snprintf(b, sizeof b, "trying: %.18s", S.ssid);
      text(b, 6, 96, 1, AMBER);
      if (wifiWhy) {
        snprintf(b, sizeof b, "(%s)", wifiWhyShort(wifiWhy));
        text(b, 6, 108, 1, DIM);
      } else text("(turn on laptop hotspot)", 6, 108, 1, DIM);
    } else text("no WiFi saved yet", 6, 96, 1, AMBER);
    return;
  }
  char b[40];                                   // 連上 WiFi 了，等電腦送資料
  text("WAITING", 6, 22, 2, WHITE_);
  text("FOR PC...", 6, 40, 2, WHITE_);
  snprintf(b, sizeof b, "WiFi: %.12s %ddBm", S.ssid, rssiAvg ? rssiAvg : (int)WiFi.RSSI());
  text(b, 6, 62, 1, GRAY);
  snprintf(b, sizeof b, "IP %s", WiFi.localIP().toString().c_str());
  text(b, 6, 74, 1, LIGHT);
  text("claude-meter.local", 6, 90, 1, TEAL);
  text("run start_meter.bat", 6, 106, 1, DIM);
}

// ---------------- 開機選單：USB 或 WiFi ----------------
void bootMenu() {
  uint8_t sel = S.mode;
  uint32_t t0 = millis();
  bool stable = HIGH, lastRaw = HIGH;
  uint32_t tChange = 0;
  const uint32_t BOOT_MS = 8000;
  while (millis() - t0 < BOOT_MS) {
    bool raw = digitalRead(PIN_BTN);
    if (raw != lastRaw) { lastRaw = raw; tChange = millis(); }
    if (millis() - tChange > 25 && raw != stable) {
      stable = raw;
      if (stable == HIGH) { sel ^= 1; t0 = millis(); }   // 放開按鈕：切換，重新倒數
    }
    spr.fillSprite(S.black ? 0 : E(BG));
    spr.fillRect(0, 0, 160, 15, E(ORANGE));
    text("CONNECTION", 5, 4, 1, HEADINK);
    const char *opt[2] = {"USB cable", "WiFi"};
    for (int i = 0; i < 2; i++) {
      int y = 28 + i * 30;
      if (sel == i) spr.fillRoundRect(8, y - 4, 144, 24, 5, E(TEALFILL));
      spr.drawRoundRect(8, y - 4, 144, 24, 5, E(sel == i ? TEAL : TRACK));
      text(opt[i], 20, y, 2, sel == i ? WHITE_ : GRAY);
    }
    int left = (BOOT_MS - (millis() - t0) + 999) / 1000;
    char b[32];
    snprintf(b, sizeof b, "press: switch  OK in %d", left < 0 ? 0 : left);
    text(b, 8, 92, 1, LIGHT);
    bar(8, 106, 144, 4, (millis() - t0) * 100.0f / BOOT_MS, TEAL);
    spr.pushSprite(0, 0);
    delay(20);
  }
  if (sel != S.mode) { S.mode = sel; saveSettings(); }
}

// ---------------- WiFi ----------------
void startAP() {
  if (apOn) return;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(apName().c_str(), S.apPass);
  dns.start(53, "*", WiFi.softAPIP());          // 手機連上熱點會自動跳出設定頁
  apOn = true;
  logf("[wifi] 設定熱點 %s 已開啟\n", apName().c_str());
}
void stopAP() {
  if (!apOn) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apOn = false;
}
void wifiBegin() {
  if (S.ssid[0]) WiFi.begin(S.ssid, S.pass);
}
// 斷線事件：記下原因（自己呼叫 WiFi.disconnect() 重試造成的 8 號不算）
void onWifiDrop(WiFiEvent_t, WiFiEventInfo_t info) {
  uint8_t r = info.wifi_sta_disconnected.reason;
  if (r != 8) wifiWhy = r;
}
// 下一次重試要等多久：4 → 8 → 16 → 30 秒（路由器重開機時不會一直狂連，回來後最多 30 秒內接上）
uint32_t wifiRetryMs() { return wifiTries >= 3 ? 30000UL : 4000UL << wifiTries; }
void wifiLoop() {
  if (!wifiMode) return;
  static bool was = false;
  static uint32_t lastRssi = 0;
  bool now = WiFi.status() == WL_CONNECTED;
  if (now && millis() - lastRssi > 1000) {      // 每秒量一次訊號，平滑一下免得格數一直跳
    lastRssi = millis();
    int r = WiFi.RSSI();
    if (r < 0) rssiAvg = rssiAvg ? (rssiAvg * 3 + r) / 4 : r;
  }
  if (now && !was) {
    wifiTries = 0;
    wifiUpAt = millis();
    logf("[wifi] 已連上 %s，IP %s，訊號 %d dBm\n", S.ssid, WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
    if (!mdnsOn) { mdnsOn = MDNS.begin(HOSTNAME); if (mdnsOn) MDNS.addService("http", "tcp", 80); }
    configTime(0, 0, "pool.ntp.org", "time.google.com");   // 電腦沒開時時鐘也準
    stopAP();
    wifiLostAt = 0;
  }
  if (!now) {
    static uint32_t lastTry = 0;
    if (was) {                                                // 剛斷線
      wifiDrops++;
      rssiAvg = 0;
      logf("[wifi] 斷線（%s），自動重連中…\n", wifiWhyShort(wifiWhy));
      lastTry = millis();                                     // 系統會先自己重連一次，等一下再手動重試
    }
    if (was || !wifiLostAt) wifiLostAt = millis();
    if (millis() - wifiLostAt > 8000) startAP();             // 連不上：開設定熱點，同時繼續重試
    if (S.ssid[0] && millis() - lastTry > wifiRetryMs()) {
      lastTry = millis();
      if (wifiTries < 255) wifiTries++;
      WiFi.disconnect();
      wifiBegin();
    }
  }
  was = now;
  if (apOn) dns.processNextRequest();
  web.handleClient();
}

// ---------------- 設定網頁 ----------------
#include "web_page.h"
String jsonEsc(const char *s) {
  String o;
  for (; *s; s++) {
    if (*s == '"' || *s == '\\') { o += '\\'; o += *s; }
    else if ((uint8_t)*s < 0x20) o += ' ';
    else o += *s;
  }
  return o;
}
bool otaReady() { return esp_ota_get_next_update_partition(nullptr) != nullptr; }

// ================= API：設定網頁（WiFi）和電腦 App（USB 線）共用同一套 =================
#include <vector>
struct KV { String k, v; };
typedef std::vector<KV> Params;
String pget(const Params &p, const char *k) { for (auto &x : p) if (x.k == k) return x.v; return ""; }
String errJson(const String &e) { return String("{\"ok\":0,\"err\":\"") + jsonEsc(e.c_str()) + "\"}"; }
uint32_t rebootAt = 0;                 // 回應送出去之後才重開機

String jsonState() {
  static char b[1600];
  uint32_t age = D.have ? (millis() - lastMsg) / 1000 : 0;
  ResetInfo ri = resetInfo();          // 手機版網頁的「幾點重設」倒數用（剩幾秒，0 = 不知道）
  snprintf(b, sizeof b,
    "{\"bri\":%d,\"sbr\":%d,\"sat\":%d,\"con\":%d,\"gam\":%d,\"blk\":%d,\"zoom\":%d,\"cx\":%d,\"oy\":%d,"
    "\"vsw\":%d,\"vch\":%d,\"wpct\":%d,\"wpg\":%d,\"slp\":%d,\"rot\":%d,\"mode\":%d,\"page\":%d,\"p3\":%d,"
    "\"trans\":%d,\"tms\":%d,\"gov\":%d,\"fst\":%d,\"fsc\":%d,\"wake\":%d,\"dial\":%d,"
    "\"up\":%lu,\"goc\":%u,\"lt\":%llu,\"mheap\":%u,\"ver\":\"%s\",\"trial\":%d,"
    "\"ssid\":\"%s\",\"wifi\":%d,\"ip\":\"%s\",\"ap\":%d,\"apName\":\"%s\","
    "\"rssi\":%d,\"wdrop\":%u,\"wwhy\":%u,\"wup\":%lu,"
    "\"pc\":%d,\"age\":%lu,\"ok\":%d,\"u5\":%.1f,\"uw\":%.1f,\"proj\":\"%s\","
    "\"np\":%d,\"pgm\":%d,\"fps\":%d,\"heap\":%u,\"fsused\":%u,\"fstotal\":%u,\"ota\":%d,\"l5\":%lu,\"lw\":%lu,\"fw\":\"%s %s\"}",
    S.bri, S.sbr, S.sat, S.con, S.gam, S.black, S.zoom, S.cx, S.oy, S.varOnSwitch, S.varChance, S.worryPct, S.worryPages,
    S.sleepMin, S.rot, S.mode, page, S.p3, S.trans, S.tms, S.gameOver, S.fst, S.fsc, S.wakeSec, S.dial,
    (unsigned long)(esp_timer_get_time() / 1000000ULL), (unsigned)goCount, (unsigned long long)lifeTok, (unsigned)ESP.getMinFreeHeap(), FW_VERSION, trialOn ? 1 : 0,
    jsonEsc(S.ssid).c_str(), WiFi.status() == WL_CONNECTED,
    WiFi.localIP().toString().c_str(), apOn, apName().c_str(),
    wifiOk() ? (rssiAvg ? rssiAvg : (int)WiFi.RSSI()) : 0, (unsigned)wifiDrops, (unsigned)wifiWhy,
    (unsigned long)(wifiOk() ? (millis() - wifiUpAt) / 1000 : 0), linked(), (unsigned long)age, D.apiOk, D.u5, D.uw,
    D.np ? jsonEsc(D.p[0].name).c_str() : (D.ce > 0 ? "App / Web" : ""),
    nPages(), pageMask(), fps, (unsigned)ESP.getFreeHeap(), fsOk ? (unsigned)LittleFS.usedBytes() : 0, fsOk ? (unsigned)LittleFS.totalBytes() : 0,
    otaReady(), (unsigned long)ri.left5, (unsigned long)ri.leftW, __DATE__, __TIME__);
  return String(b);
}
// 排行榜：{"on":1,"n":4,"s":0,"age":2,"rows":[{"r":1,"name":"Alex","u5":72,"uw":61,"td":3400000,"me":0,"eat":1},...]}
String jsonLb() {
  String o = String("{\"on\":") + (lbOn() ? 1 : 0) + ",\"n\":" + lbN + ",\"s\":" + lbSort +
             ",\"age\":" + (lbAt ? (millis() - lbAt) / 1000 : 0) + ",\"rows\":[";
  for (int i = 0; i < lbRows; i++) {
    const LbRow &R = LB[i];
    char b[160];
    snprintf(b, sizeof b, "%s{\"r\":%u,\"name\":\"%s\",\"u5\":%d,\"uw\":%d,\"td\":%lu,\"me\":%d,\"eat\":%d}",
             i ? "," : "", R.rank, jsonEsc(R.name).c_str(), R.u5, R.uw, (unsigned long)R.td, R.fl & 1, (R.fl >> 1) & 1);
    o += b;
  }
  return o + "]}";
}
// 自訂吉祥物清單：{"slots":{"idle_1":{"n":6,"w":16,"h":24,"b":1674,"x":0,"y":0},...},"fsu":..,"fst":..}
String jsonClips() {
  String o = "{\"slots\":{";
  bool first = true;
  for (int st = 0; st < NST; st++)
    for (int v = 0; v < 3; v++) {
      const SlotInfo &si = slots[st][v];
      if (!si.ok) continue;
      if (!first) o += ",";
      first = false;
      o += "\"" + String(ST_NAME[st]) + "_" + (v + 1) + "\":{\"n\":" + si.n + ",\"w\":" + si.w + ",\"h\":" + si.h + ",\"b\":" + si.size +
           ",\"x\":" + String((int)S.gox[st][v]) + ",\"y\":" + String((int)S.goy[st][v]) +
           ",\"z\":" + String(100 + 10 * S.gzs[st][v]) + "}";
    }
  if (trialOn) o += String("},\"trial\":{\"slot\":\"") + ST_NAME[trialSt] + "_" + (trialV + 1) + "\",\"n\":" + trialInfo.n +
                    ",\"b\":" + trialInfo.size + ",\"x\":" + String((int)trialX) + ",\"y\":" + String((int)trialY) +
                    ",\"z\":" + String(100 + 10 * trialZ) + ",\"left\":" + String((trialUntil - millis()) / 1000) + "}";
  else o += "},\"trial\":null";
  o += ",\"fsu\":" + String(fsOk ? LittleFS.usedBytes() : 0) + ",\"fst\":" + String(fsOk ? LittleFS.totalBytes() : 0) + ",\"fs\":" + String((int)fsOk) + "}";
  return o;
}
String apiSet(const Params &p) {                       // /api/set?bri=80&sat=140
  Settings old = S;
  for (auto &x : p) setKey(x.k.c_str(), x.v.toInt());
  if (memcmp(&old, &S, sizeof S)) { applySettings(old); saveSettings(); }
  return jsonState();
}
String jsonScan() {
  bool tmp = !wifiMode;                                 // USB 模式 WiFi 是關的：暫時打開來掃
  if (tmp) { WiFi.mode(WIFI_STA); delay(100); }
  int n = WiFi.scanNetworks();
  String o = "[";
  for (int i = 0; i < n && i < 25; i++) {
    if (WiFi.SSID(i).length() == 0) continue;
    if (o.length() > 1) o += ",";
    o += "{\"ssid\":\"" + jsonEsc(WiFi.SSID(i).c_str()) + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
         ",\"lock\":" + String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? 1 : 0) + "}";
  }
  o += "]";
  WiFi.scanDelete();
  if (tmp) WiFi.mode(WIFI_OFF);
  return o;
}
uint32_t wifiApplyAt = 0;
String apiWifi(const Params &p) {                      // 存 WiFi 名稱和密碼；WiFi 模式下馬上去連
  strlcpy(S.ssid, pget(p, "ssid").c_str(), sizeof S.ssid);
  strlcpy(S.pass, pget(p, "pass").c_str(), sizeof S.pass);
  saveSettings();
  if (wifiMode) { wifiApplyAt = millis() + 200; return "{\"ok\":1}"; }
  return "{\"ok\":1,\"msg\":\"已儲存。現在是 USB 模式，下次開機在選單選 WiFi（或把下面「開機預設」改成 WiFi）就會連這個網路。\"}";
}
String apiClipDel(const Params &p) {
  int st, v;
  if (fsOk && parseSlot(pget(p, "slot"), st, v)) {
    freeClip(); LittleFS.remove(slotPath(st, v)); indexClips();
    S.gox[st][v] = S.goy[st][v] = S.gzs[st][v] = 0; saveSettings();
  }
  return jsonClips();
}
// ---- 上傳自訂動作：開始 → 一塊一塊寫 → 結束 ----
File upFile;
bool upOk = false, upTrial = false;
String upErr, upSlot;
size_t upSize = 0;
int upSt = 0, upV = 0;
bool clipBegin(const String &name, bool trial) {       // name：work_2 或 work_2.cms；trial = 先試播
  int st, v;
  upOk = false; upSize = 0; upTrial = trial;
  if (!fsOk) { upErr = "ESP32 的儲存空間沒有掛載成功"; return false; }
  if (!parseSlot(name, st, v)) { upErr = "欄位名稱不對"; return false; }
  upSt = st; upV = v;
  upSlot = slotPath(st, trial ? 3 : v);
  upFile = LittleFS.open("/m/up.tmp", "w");
  upOk = (bool)upFile;
  if (!upOk) upErr = "沒辦法寫入";
  return upOk;
}
bool clipWrite(const uint8_t *b, size_t n) {
  if (!upOk) return false;
  upSize += n;
  if (upSize > MAX_CLIP_BYTES) { upOk = false; upErr = "檔案太大（上限 96 KB）"; upFile.close(); LittleFS.remove("/m/up.tmp"); return false; }
  if (upFile.write(b, n) != n) { upOk = false; upErr = "空間不夠了，先刪掉幾段動作"; upFile.close(); LittleFS.remove("/m/up.tmp"); return false; }
  return true;
}
bool clipEnd() {
  if (!upOk) return false;
  upFile.close();
  File f = LittleFS.open("/m/up.tmp", "r");
  static uint8_t hb[12 + 6 * MAXCF];
  size_t L = f ? f.read(hb, sizeof hb) : 0, total = f ? f.size() : 0;
  if (f) f.close();
  SlotInfo si;
  if (!parseHeader(hb, L, total, si)) { upOk = false; upErr = "檔案格式不對"; LittleFS.remove("/m/up.tmp"); return false; }
  freeClip();
  LittleFS.remove(upSlot);
  LittleFS.rename("/m/up.tmp", upSlot);
  if (upTrial) {                                        // 試播：先不換進欄位，螢幕一直播它
    si.size = total; si.ok = true;
    trialInfo = si; trialOn = true; trialSt = upSt; trialV = upV;
    trialX = trialY = trialZ = 0;
    trialUntil = millis() + TRIAL_MS;
    computeScale();
    animGen++;
    logf("[mascot] 試播 %s_%d（%u bytes）：在網頁按儲存才會換上\n", ST_NAME[upSt], upV + 1, (unsigned)total);
    return true;
  }
  indexClips();
  S.gox[upSt][upV] = S.goy[upSt][upV] = S.gzs[upSt][upV] = 0;   // 新圖：位置、大小歸零，螢幕直接播給你看
  saveSettings(); previewSlot(upSt, upV);
  logf("[mascot] 已上傳 %s（%u bytes）\n", upSlot.c_str(), (unsigned)total);
  return true;
}
String apiTrial(const Params &p) {                     // /api/trial?do=save 或 do=cancel
  if (!trialOn) return errJson("沒有正在試播的動作");
  String d = pget(p, "do");
  int st = trialSt, v = trialV;
  if (d == "save") {
    freeClip();
    LittleFS.remove(slotPath(st, v));
    LittleFS.rename("/m/trial.cms", slotPath(st, v));
    S.gox[st][v] = trialX; S.goy[st][v] = trialY; S.gzs[st][v] = trialZ;
    trialOn = false;
    saveSettings();
    indexClips();
    previewSlot(st, v);
    logf("[mascot] 已換上 %s_%d\n", ST_NAME[st], v + 1);
  } else {
    trialOn = false;
    freeClip();
    LittleFS.remove("/m/trial.cms");
    computeScale();
    animGen++;
    logf("[mascot] 取消試播，維持原本的\n");
  }
  return jsonClips();
}
void clipAbort() {
  if (upFile) upFile.close();
  LittleFS.remove("/m/up.tmp");
  upOk = false; upErr = "上傳中斷";
}
// ---- 更新韌體（OTA）：上傳 Arduino IDE「匯出已編譯的二進位檔」產生的 .bin ----
bool otaOk = false;
String otaErr;
size_t otaSeen = 0, otaTotal = 0;
int otaPct = -1;
bool otaBegin(size_t total) {
  otaOk = true; otaErr = ""; otaSeen = 0; otaPct = -1; otaTotal = total;
  if (!otaReady()) { otaOk = false; otaErr = "目前的 Partition Scheme 沒有 OTA 空間，要先用 USB 燒一次（選 Default 4MB with spiffs）"; return false; }
  if (!Update.begin(otaTotal ? otaTotal : UPDATE_SIZE_UNKNOWN)) { otaOk = false; otaErr = String("空間不夠：") + Update.errorString(); return false; }
  logf("[ota] 開始更新韌體（%u bytes）\n", (unsigned)otaTotal);
  drawOta(0, "receiving...");
  return true;
}
bool otaWrite(const uint8_t *b, size_t n) {
  if (!otaOk) return false;
  // 第一塊檢查是不是 ESP32 的程式檔（不是 bootloader / partitions / merged）
  if (otaSeen == 0 && (n < 36 || b[0] != 0xE9 || b[32] != 0x32 || b[33] != 0x54 || b[34] != 0xCD || b[35] != 0xAB)) {
    otaOk = false; otaErr = "這不是韌體檔：要選 claude_meter.ino.bin"; Update.abort(); drawOta(0, "wrong file"); return false;
  }
  if (Update.write((uint8_t *)b, n) != n) { otaOk = false; otaErr = Update.errorString(); Update.abort(); return false; }
  otaSeen += n;
  int pct = otaTotal ? (int)(otaSeen * 100 / otaTotal) : 0;
  if (pct != otaPct) { otaPct = pct; drawOta(min(pct, 99), "receiving..."); }
  return true;
}
bool otaEnd() {
  if (!otaOk) return false;
  if (!Update.end(true)) { otaOk = false; otaErr = Update.errorString(); drawOta(otaPct, "failed"); return false; }
  logf("[ota] 更新完成，重新開機\n");
  drawOta(100, "done! rebooting...");
  rebootAt = millis() + 800;
  return true;
}
void otaAbort() { if (otaOk) { Update.abort(); drawOta(otaPct < 0 ? 0 : otaPct, "aborted"); } otaOk = false; otaErr = "上傳中斷"; }

// ---- 即時畫面：把螢幕現在這一張壓縮後傳給網頁（大部分是黑底，通常壓到 5～15 KB） ----
// 格式：'SCR1' 寬 高 旗標(1 = 顏色位元組顛倒) 0 | 位元組 t：t≥0x80 = 同一個顏色重複 (t&0x7F)+1 次（後面 2 位元組）
//                                              否則 = 接下來 t+1 個顏色照抄（每個 2 位元組）
#ifndef SPRITE_SWAPPED
#define SPRITE_SWAPPED 1                                 // TFT_eSPI 的 16 位元 sprite 顏色是位元組顛倒存的
#endif
uint8_t *screenGrab(size_t &len) {
  const uint16_t *px = (const uint16_t *)spr.getPointer();
  const int N = 160 * 128;
  len = 0;
  if (!px) return nullptr;
  uint8_t *o = (uint8_t *)malloc(8 + N * 2 + N / 128 + 8);
  if (!o) return nullptr;
  memcpy(o, "SCR1", 4); o[4] = 160; o[5] = 128; o[6] = SPRITE_SWAPPED; o[7] = 0;
  size_t p = 8;
  int i = 0;
  while (i < N) {
    int r = 1;
    while (i + r < N && r < 128 && px[i + r] == px[i]) r++;
    if (r >= 2) { o[p++] = 0x80 | (r - 1); o[p++] = px[i] & 255; o[p++] = px[i] >> 8; i += r; continue; }
    int st = i, n = 0;                                   // 照抄：一直到遇到重複的為止
    while (i < N && n < 128 && !(i + 1 < N && px[i + 1] == px[i])) { i++; n++; }
    if (n == 0) { i++; n = 1; }
    o[p++] = n - 1;
    for (int k = 0; k < n; k++) { o[p++] = px[st + k] & 255; o[p++] = px[st + k] >> 8; }
  }
  len = p;
  return o;
}

// ---------------- WiFi：設定網頁 ----------------
Params webParams() { Params p; for (int i = 0; i < web.args(); i++) p.push_back({web.argName(i), web.arg(i)}); return p; }
void sendJson(int code, const String &j) { web.sendHeader("Cache-Control", "no-store"); web.send(code, "application/json", j); }
// 防別的網站借你的瀏覽器操作顯示器（CSRF）、DNS rebinding：
// 網址只能是 IP、claude-meter 或 claude-meter.local；POST 若帶 Origin，要跟網址同一台
bool hostOk(const String &h) {
  int c = h.lastIndexOf(':');
  String n = c > 0 ? h.substring(0, c) : h;
  n.toLowerCase();
  if (n == HOSTNAME || n == String(HOSTNAME) + ".local") return true;
  if (!n.length()) return false;
  for (char ch : n) if (!isdigit((unsigned char)ch) && ch != '.') return false;
  return true;
}
bool reqOk() {
  String h = web.hostHeader();
  if (!hostOk(h)) return false;
  if (web.method() != HTTP_POST || !web.hasHeader("Origin")) return true;
  String o = web.header("Origin");
  int i = o.indexOf("://");
  return i > 0 && o.substring(i + 3).equalsIgnoreCase(h);
}
#define GUARD if (!reqOk()) { sendJson(403, errJson("forbidden")); return; }
void setupWeb() {
  static const char *hdrs[] = {"Origin"};
  web.collectHeaders(hdrs, 1);
  web.on("/", HTTP_GET, [] { web.send_P(200, "text/html; charset=utf-8", WEB_PAGE); });
  web.on("/api/state", HTTP_GET, [] { GUARD sendJson(200, jsonState()); });
  web.on("/api/set", HTTP_POST, [] { GUARD sendJson(200, apiSet(webParams())); });
  web.on("/api/scan", HTTP_GET, [] { GUARD sendJson(200, jsonScan()); });
  web.on("/api/wifi", HTTP_POST, [] { GUARD sendJson(200, apiWifi(webParams())); });
  web.on("/api/clips", HTTP_GET, [] { GUARD sendJson(200, jsonClips()); });
  web.on("/api/lb", HTTP_GET, [] { GUARD sendJson(200, jsonLb()); });
  web.on("/api/clip/del", HTTP_POST, [] { GUARD sendJson(200, apiClipDel(webParams())); });
  web.on("/api/clip", HTTP_POST, [] { GUARD if (upOk) sendJson(200, jsonClips()); else sendJson(400, errJson(upErr)); }, [] {
    HTTPUpload &u = web.upload();                        // multipart，檔名 = 欄位名稱，例如 work_2.cms
    if (u.status == UPLOAD_FILE_START) { if (reqOk()) clipBegin(u.filename, web.arg("trial") == "1"); else { upOk = false; upErr = "forbidden"; } }
    else if (u.status == UPLOAD_FILE_WRITE) clipWrite(u.buf, u.currentSize);
    else if (u.status == UPLOAD_FILE_END) clipEnd();
    else if (u.status == UPLOAD_FILE_ABORTED) clipAbort();
  });
  web.serveStatic("/m/", LittleFS, "/m/", "no-cache");
  web.on("/api/gameover", HTTP_POST, [] { GUARD triggerGameOver(1, false); sendJson(200, "{\"ok\":1}"); });
  web.on("/api/trial", HTTP_POST, [] { GUARD sendJson(200, apiTrial(webParams())); });
  web.on("/api/screen", HTTP_GET, [] { GUARD
    size_t n;
    uint8_t *b = screenGrab(n);
    if (!b) { sendJson(503, errJson("記憶體不夠")); return; }
    web.sendHeader("Cache-Control", "no-store");
    web.send_P(200, "application/octet-stream", (const char *)b, n);
    free(b);
  });
  web.on("/update", HTTP_POST, [] { GUARD
    web.sendHeader("Connection", "close");
    if (otaOk && !Update.hasError()) sendJson(200, "{\"ok\":1}"); else sendJson(400, errJson(otaErr));
  }, [] {
    HTTPUpload &u = web.upload();
    if (u.status == UPLOAD_FILE_START) { if (reqOk()) otaBegin(web.hasArg("size") ? (size_t)web.arg("size").toInt() : 0); else { otaOk = false; otaErr = "forbidden"; } }
    else if (u.status == UPLOAD_FILE_WRITE) otaWrite(u.buf, u.currentSize);
    else if (u.status == UPLOAD_FILE_END) otaEnd();
    else if (u.status == UPLOAD_FILE_ABORTED) otaAbort();
  });
  web.on("/api/reboot", HTTP_POST, [] { GUARD sendJson(200, "{\"ok\":1}"); rebootAt = millis() + 300; });
  web.onNotFound([] {                                        // 熱點模式：任何網址都導到設定頁
    if (apOn) { web.sendHeader("Location", "http://192.168.4.1/", true); web.send(302, "text/plain", ""); }
    else web.send(404, "text/plain", "not found");
  });
  web.begin();
}

// ---------------- USB 線：電腦 App 透過序列埠呼叫同一套 API ----------------
// 電腦 → ESP32：
//   R <編號> <GET|POST> <路徑?參數>            一般請求
//   R <編號> POST <路徑?參數> <總長度>          上傳（/api/clip?slot=work_2、/update?size=N），之後：
//   B <編號> <n>\n<n 個位元組>                  一塊資料（每塊 ≤ 1024，ESP32 回 K 才送下一塊）
//   E <編號>                                    上傳結束
// ESP32 → 電腦：
//   A <編號> <狀態碼> <長度>\n<內容>             回應（JSON 或檔案）
//   K <編號>                                    可以送下一塊了
String urlDecode(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '+') o += ' ';
    else if (c == '%' && i + 2 < s.length()) { o += (char)strtol(s.substring(i + 1, i + 3).c_str(), nullptr, 16); i += 2; }
    else o += c;
  }
  return o;
}
Params parseQuery(const String &q) {
  Params p;
  int i = 0;
  while (i < (int)q.length()) {
    int amp = q.indexOf('&', i);
    if (amp < 0) amp = q.length();
    String kv = q.substring(i, amp);
    int eq = kv.indexOf('=');
    if (kv.length()) p.push_back({urlDecode(eq < 0 ? kv : kv.substring(0, eq)), eq < 0 ? String("") : urlDecode(kv.substring(eq + 1))});
    i = amp + 1;
  }
  return p;
}
void rpcReply(int id, int code, const uint8_t *b, size_t n) {
  Serial.printf("A %d %d %u\n", id, code, (unsigned)n);
  if (n) Serial.write(b, n);
}
void rpcReply(int id, int code, const String &j) { rpcReply(id, code, (const uint8_t *)j.c_str(), j.length()); }
int rpcUpId = -1;
uint8_t rpcUpKind = 0;                 // 1 = 自訂動作、2 = 韌體
void rpcRequest(int id, const String &method, const String &url, long bodyLen) {
  int q = url.indexOf('?');
  String path = q < 0 ? url : url.substring(0, q);
  Params p = parseQuery(q < 0 ? String("") : url.substring(q + 1));
  if (bodyLen >= 0) {                                   // 上傳
    rpcUpId = id;
    if (path == "/api/clip") { rpcUpKind = 1; if (clipBegin(pget(p, "slot"), pget(p, "trial") == "1")) Serial.printf("K %d\n", id); else { rpcReply(id, 400, errJson(upErr)); rpcUpId = -1; } }
    else if (path == "/update") { rpcUpKind = 2; if (otaBegin(pget(p, "size").toInt())) Serial.printf("K %d\n", id); else { rpcReply(id, 400, errJson(otaErr)); rpcUpId = -1; } }
    else { rpcReply(id, 404, errJson("not found")); rpcUpId = -1; }
    return;
  }
  if (path == "/api/state") rpcReply(id, 200, jsonState());
  else if (path == "/api/set") rpcReply(id, 200, apiSet(p));
  else if (path == "/api/scan") rpcReply(id, 200, jsonScan());
  else if (path == "/api/wifi") rpcReply(id, 200, apiWifi(p));
  else if (path == "/api/clips") rpcReply(id, 200, jsonClips());
  else if (path == "/api/lb") rpcReply(id, 200, jsonLb());
  else if (path == "/api/clip/del") rpcReply(id, 200, apiClipDel(p));
  else if (path == "/api/gameover") { triggerGameOver(1, false); rpcReply(id, 200, String("{\"ok\":1}")); }
  else if (path == "/api/reboot") { rpcReply(id, 200, String("{\"ok\":1}")); rebootAt = millis() + 300; }
  else if (path == "/api/trial") rpcReply(id, 200, apiTrial(p));
  else if (path == "/api/screen") {
    size_t n;
    uint8_t *b = screenGrab(n);
    if (b) { rpcReply(id, 200, b, n); free(b); } else rpcReply(id, 503, errJson("記憶體不夠"));
  }
  else if (path.startsWith("/m/") && fsOk) {             // 下載自訂動作（網頁的預覽用）
    File f = LittleFS.open(path, "r");
    if (!f) { rpcReply(id, 404, errJson("not found")); return; }
    size_t n = f.size();
    Serial.printf("A %d 200 %u\n", id, (unsigned)n);
    uint8_t buf[512];
    size_t k;
    while ((k = f.read(buf, sizeof buf)) > 0) Serial.write(buf, k);
    f.close();
  } else rpcReply(id, 404, errJson("not found"));
}
void rpcChunk(int id, const uint8_t *b, size_t n) {
  if (id != rpcUpId) return;
  bool ok = rpcUpKind == 1 ? clipWrite(b, n) : otaWrite(b, n);
  if (ok) Serial.printf("K %d\n", id);
  else { rpcReply(id, 400, errJson(rpcUpKind == 1 ? upErr : otaErr)); rpcUpId = -1; }
}
void rpcEnd(int id) {
  if (id != rpcUpId) return;
  rpcUpId = -1;
  if (rpcUpKind == 1) { if (clipEnd()) rpcReply(id, 200, jsonClips()); else rpcReply(id, 400, errJson(upErr)); }
  else { if (otaEnd()) rpcReply(id, 200, String("{\"ok\":1}")); else rpcReply(id, 400, errJson(otaErr)); }
}
// 序列埠收到 R / B / E 開頭的行（其他的照舊：U 用量、C 設定）
size_t rpcRawNeed = 0;
int rpcRawId = -1;
bool rpcLine(char *l) {
  if (l[1] != ' ' || (l[0] != 'R' && l[0] != 'B' && l[0] != 'E' && l[0] != 'X')) return false;
  char *save = nullptr;
  strtok_r(l, " ", &save);
  int id = atoi(strtok_r(nullptr, " ", &save) ?: "-1");
  if (l[0] == 'R') {
    char *m = strtok_r(nullptr, " ", &save), *u = strtok_r(nullptr, " ", &save), *n = strtok_r(nullptr, " ", &save);
    if (m && u) rpcRequest(id, m, u, n ? atol(n) : -1);
  } else if (l[0] == 'B') {
    char *n = strtok_r(nullptr, " ", &save);
    rpcRawNeed = n ? constrain(atol(n), 0, 1024) : 0;
    rpcRawId = id;
  } else if (l[0] == 'E') rpcEnd(id);
  else if (l[0] == 'X' && id == rpcUpId) { rpcUpKind == 1 ? clipAbort() : otaAbort(); rpcUpId = -1; }
  return true;
}

// ---------------- 畫質設定：套用、儲存、讀取 ----------------
void applyPanelGamma() {
  // ST7735 內建 4 種 Gamma 曲線（GAMSET 0x26）：1、2、3、4；0 = 不動，用驅動程式預設
  static const uint8_t G[] = {0, 0x01, 0x02, 0x04, 0x08};
  if (S.gam >= 1 && S.gam <= 4) {
    tft.writecommand(0x26);
    tft.writedata(G[S.gam]);
  }
}
// 讀設定：沒有存過（或格式不同）就用預設值，並沿用舊版韌體存的亮度、畫質、旋轉
void loadSettings() {
  Settings def;
  size_t L = prefs.getBytesLength("cfg");
  if (L >= sizeof(uint16_t) && L <= sizeof(Settings)) {
    // 新欄位都加在最後面：舊版（第 3 版起）存的資料直接讀進前半段，後面的新欄位用預設值
    // → 更新韌體不會弄丟 WiFi 密碼、亮度這些設定
    S = def;
    prefs.getBytes("cfg", &S, L);
    if (S.ver < 3 || S.ver > def.ver) S = def;
    if (S.ver < 8) S.dial = def.dial;           // 第 8 版才有錶盤主題
    S.ver = def.ver;
    if (S.p3 >= P3_N) S.p3 = def.p3;
    if (S.fst >= FS_N) S.fst = 0;
    if (S.dial >= DIAL_N) S.dial = 0;
  } else {
    S = def;
    S.sat = prefs.getShort("sat", S.sat);
    S.con = prefs.getShort("con", S.con);
    S.gam = prefs.getUChar("gam", S.gam);
    S.black = prefs.getBool("blk", S.black);
    S.bri = prefs.getShort("bri", S.bri);
    S.sbr = prefs.getShort("sbr", S.sbr);
    S.rot = prefs.getUChar("rot", S.rot);
  }
  // 設定熱點密碼：8 個英數字（去掉 0 o 1 l i 這種容易看錯的）。舊版的 8 位純數字太好猜（幾分鐘就能暴力破解），換掉
  bool weak = strlen(S.apPass) != 8;
  if (!weak) { weak = true; for (int i = 0; i < 8; i++) if (!isdigit((unsigned char)S.apPass[i])) weak = false; }
  if (weak) {
    static const char A[] = "abcdefghjkmnpqrstuvwxyz23456789";
    for (int i = 0; i < 8; i++) S.apPass[i] = A[esp_random() % (sizeof A - 1)];
    S.apPass[8] = 0;
  }
  saveSettings();
}

// 設定改變後要做的事（Gamma、旋轉要直接下給螢幕）
void applySettings(const Settings &old) {
  if (S.rot != old.rot) tft.setRotation(S.rot);
  if (S.gam != old.gam) {
    if (S.gam == 0) { tft.init(); tft.setRotation(S.rot); blSetup(); }   // 換回預設曲線要重新初始化
    applyPanelGamma();
  }
}

// 設一個值（設定網頁和電腦端 display.json 共用）；回傳 true 代表認得這個名稱
bool setKey(const char *k, int v) {
  if (!strcmp(k, "sat") || !strcmp(k, "saturation")) S.sat = constrain(v, 0, 300);
  else if (!strcmp(k, "con") || !strcmp(k, "contrast")) S.con = constrain(v, 50, 200);
  else if (!strcmp(k, "gam")) S.gam = constrain(v, 0, 4);
  else if (!strcmp(k, "blk")) S.black = v != 0;
  else if (!strcmp(k, "bri")) S.bri = constrain(v, 1, 100);
  else if (!strcmp(k, "sbr")) S.sbr = constrain(v, 0, 100);
  else if (!strcmp(k, "zoom")) S.zoom = constrain(v, 80, 160);
  else if (!strcmp(k, "cx")) S.cx = constrain(v, 108, 152);
  else if (!strcmp(k, "oy")) S.oy = constrain(v, -24, 24);
  else if (!strcmp(k, "trans")) {              // 選了轉場就換一頁給你看
    S.trans = constrain(v, 0, TR_N - 1);
    if (S.trans && D.have) { page = nextPage(page); hopAt = millis() | 1; switchCount++; }
  }
  else if (!strcmp(k, "fst")) S.fst = constrain(v, 0, FS_N - 1);
  else if (!strcmp(k, "fsc")) S.fsc = v ? 1 : 0;
  else if (!strcmp(k, "wake")) S.wakeSec = constrain(v, 5, 600);
  else if (k[0] == 'g' && (k[1] == 'x' || k[1] == 'y' || k[1] == 'z') && k[2] == '_') {
    // gx_work_2=-5：那一段往左 5；gy 上下；gz_work_2=110：大小 110%；名稱是 trial 就是調試播中的那一段
    int8_t val = k[1] == 'z' ? (int8_t)constrain((v - 100) / 10, -5, 10) : (int8_t)constrain(v, -40, 40);
    if (!strcmp(k + 3, "trial")) {
      if (!trialOn) return false;
      (k[1] == 'x' ? trialX : k[1] == 'y' ? trialY : trialZ) = val;
      trialUntil = millis() + TRIAL_MS;
      return true;
    }
    int st, vv;
    if (!parseSlot(String(k + 3), st, vv)) return false;
    (k[1] == 'x' ? S.gox[st][vv] : k[1] == 'y' ? S.goy[st][vv] : S.gzs[st][vv]) = val;
    previewSlot(st, vv);
  }
  else if (!strcmp(k, "tms")) S.tms = constrain(v, 120, 1500);
  else if (!strcmp(k, "gov")) S.gameOver = v != 0;
  else if (!strcmp(k, "vsw")) S.varOnSwitch = v != 0;
  else if (!strcmp(k, "vch")) S.varChance = constrain(v, 0, 100);
  else if (!strcmp(k, "wpct")) S.worryPct = constrain(v, 0, 100);
  else if (!strcmp(k, "wpg")) S.worryPages = v & 63;
  else if (!strcmp(k, "slp")) S.sleepMin = constrain(v, 1, 120);
  else if (!strcmp(k, "rot")) S.rot = (v == 3) ? 3 : 1;
  else if (!strcmp(k, "mode")) S.mode = v ? 1 : 0;
  else if (!strcmp(k, "p3")) {                 // 換第 3 頁版面：有變才順便跳到第 3 頁，馬上看得到
    uint8_t n = constrain(v, 0, P3_N - 1);
    if (n != S.p3) { S.p3 = n; if (page != 2) { page = 2; hopAt = millis() | 1; switchCount++; } }
  }
  else if (!strcmp(k, "dial")) {               // 換錶盤主題：跳到第 1 頁，指針從 0 掃上來
    uint8_t n = constrain(v, 0, DIAL_N - 1);
    if (n != S.dial) { S.dial = n; dialKick(); if (page != 0) { page = 0; hopAt = millis() | 1; switchCount++; } }
  }
  else if (!strcmp(k, "page")) { page = pageOn(v) ? v : 0; hopAt = millis() | 1; switchCount++; return true; }
  else return false;
  return true;
}

// 電腦送來（display.json 改了才會送）：C sat=130 con=110 gam=0 blk=1 bri=100 sbr=15
void parseColorLine(char *s) {
  Settings old = S;
  char *save = nullptr;
  for (char *tok = strtok_r(s + 2, " ", &save); tok; tok = strtok_r(nullptr, " ", &save)) {
    char *eq = strchr(tok, '=');
    if (!eq) continue;
    *eq = 0;
    setKey(tok, atoi(eq + 1));
  }
  if (memcmp(&old, &S, sizeof S)) {
    applySettings(old);
    saveSettings();
    static const char *P3N[] = {"原本", "A", "B", "C1", "C2"};
    logf("[color] 亮度 %d%%  睡覺亮度 %d%%  飽和度 %d%%  對比 %d%%  面板Gamma %d  純黑背景 %s  第3頁版面 %s\n",
         S.bri, S.sbr, S.sat, S.con, S.gam, S.black ? "開" : "關", P3N[S.p3]);
  }
}

// ---------------- 狀態 LED ----------------
void updateLed() {
  if (!linked()) { digitalWrite(PIN_LED, LOW); return; }
  float lv = D.apiOk ? max(D.u5, D.uw) : 0;
  uint32_t m = millis();
  bool on = lv >= 85 ? (m / 150) % 2 : lv >= 60 ? (m / 600) % 2 : true;
  digitalWrite(PIN_LED, on ? HIGH : LOW);
}

// ---------------- 背光 PWM ----------------
void blSetup() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_BL, 5000, 8);
#else
  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
#endif
}
// 亮度 % 轉 PWM：用平方曲線，低亮度時調整比較細（人眼對暗部比較敏感）
uint8_t pctToDuty(int pct) {
  if (pct <= 0) return 0;
  int d = (pct * pct * 255 + 5000) / 10000;
  return d < 1 ? 1 : d > 255 ? 255 : d;
}
void blWrite(uint8_t v) {
  static int last = -1;
  if (v == last) return;
  last = v;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(PIN_BL, v);
#else
  ledcWrite(0, v);
#endif
}


// ---------------- 換頁轉場特效 ----------------
// 做法：換頁那一刻把「上一張畫面」存起來（oldSpr），之後每一格照常畫新頁面，再依進度把兩張合成
TFT_eSprite oldSpr(&tft);
bool haveOld = false;
int shownPage = -1;
bool trOn = false;
uint32_t trStart = 0;
uint8_t trType = 0;
int8_t trDir = 1;
static const int SW = 160, SH = 128;

static inline uint16_t bswap(uint16_t v) { return (v >> 8) | (v << 8); }   // sprite 裡的顏色是位元組顛倒存的
static inline uint16_t blend565(uint16_t a, uint16_t b, uint32_t al) {      // al = 0~32，a 的比例
  uint32_t fa = (a | ((uint32_t)a << 16)) & 0x07E0F81F, fb = (b | ((uint32_t)b << 16)) & 0x07E0F81F;
  uint32_t r = ((fa * al + fb * (32 - al)) >> 5) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}
static inline uint32_t hash2(uint32_t x, uint32_t y) {
  uint32_t h = x * 374761393u + y * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
static float easeInOut(float t) { return t < 0.5f ? 4 * t * t * t : 1 - (-2 * t + 2) * (-2 * t + 2) * (-2 * t + 2) / 2; }

// CRT：把 src 縮成高 h、寬 w，置中畫到 dst（其他地方黑色）；h 很小時變成一條白線
static void crtSquash(uint16_t *dst, const uint16_t *src, int h, int w) {
  memset(dst, 0, SW * SH * 2);
  int top = (SH - h) / 2, left = (SW - w) / 2;
  for (int y = top; y < top + h; y++) {
    uint16_t *d = dst + y * SW;
    if (h <= 3) { for (int x = left; x < left + w; x++) d[x] = 0xFFFF; continue; }
    const uint16_t *r = src + ((y - top) * SH / h) * SW;
    for (int x = left; x < left + w; x++) d[x] = r[(x - left) * SW / w];
  }
}

void applyTransition(float t) {
  uint16_t *nb = (uint16_t *)spr.getPointer(), *ob = (uint16_t *)oldSpr.getPointer();
  if (!nb || !ob) return;
  float e = easeInOut(t);
  static uint16_t row[SW];
  switch (trType) {
    case 1: case 3: {                                  // 1 推移：新頁把舊頁推出去；3 滑入：新頁蓋過去，舊頁不動
      int off = (int)(e * SW + 0.5f);
      if (off <= 0 || off >= SW) break;
      for (int y = 0; y < SH; y++) {
        uint16_t *r = nb + y * SW, *o = ob + y * SW;
        memcpy(row, r, SW * 2);
        if (trDir > 0) {
          memcpy(r, trType == 1 ? o + off : o, (SW - off) * 2);
          memcpy(r + SW - off, row, off * 2);
        } else {
          memcpy(r, row + SW - off, off * 2);
          memcpy(r + off, trType == 1 ? o : o + off, (SW - off) * 2);
        }
      }
    } break;
    case 2: {                                          // 往上推（往回時往下）
      int off = (int)(e * SH + 0.5f);
      if (off <= 0 || off >= SH) break;
      if (trDir > 0) { memmove(nb + (SH - off) * SW, nb, off * SW * 2); memcpy(nb, ob + off * SW, (SH - off) * SW * 2); }
      else { memmove(nb, nb + (SH - off) * SW, off * SW * 2); memcpy(nb + off * SW, ob, (SH - off) * SW * 2); }
    } break;
    case 4: {                                          // 淡入淡出
      uint32_t al = (uint32_t)(t * 32);
      for (int i = 0; i < SW * SH; i++) nb[i] = bswap(blend565(bswap(nb[i]), bswap(ob[i]), al));
    } break;
    case 5: {                                          // 百葉窗：每 16 行一片，由上往下翻開
      int rev = (int)(e * 16);
      for (int y = 0; y < SH; y++) if ((y & 15) >= rev) memcpy(nb + y * SW, ob + y * SW, SW * 2);
    } break;
    case 6: {                                          // 像素溶解：2×2 一塊，隨機順序換成新畫面
      uint32_t lim = (uint32_t)(t * 256);
      for (int by = 0; by < SH; by += 2)
        for (int bx = 0; bx < SW; bx += 2) {
          if ((hash2(bx, by) & 255) < lim) continue;
          int i = by * SW + bx;
          nb[i] = ob[i]; nb[i + 1] = ob[i + 1]; nb[i + SW] = ob[i + SW]; nb[i + SW + 1] = ob[i + SW + 1];
        }
    } break;
    case 7: {                                          // 圓形展開：新畫面從中間的圓慢慢變大
      float r = e * 103.0f;                            // 103 ≈ 中心到角落的距離
      for (int y = 0; y < SH; y++) {
        float dy = y + 0.5f - SH / 2;
        uint16_t *d = nb + y * SW, *o = ob + y * SW;
        if (dy * dy >= r * r) { memcpy(d, o, SW * 2); continue; }
        int dx = (int)sqrtf(r * r - dy * dy);
        int x0 = max(0, SW / 2 - dx), x1 = min(SW, SW / 2 + dx);
        if (x0 > 0) memcpy(d, o, x0 * 2);
        if (x1 < SW) memcpy(d + x1, o + x1, (SW - x1) * 2);
      }
    } break;
    case 8: {                                          // CRT 關機：舊畫面縮成一條線消失，新畫面再從線展開
      float ph = t < 0.5f ? t * 2 : 1 - (t - 0.5f) * 2;   // 1 → 0 → 1
      if (t >= 0.5f) memcpy(ob, nb, SW * SH * 2);           // 後半段：拿新畫面來展開（舊的已經用不到）
      float q = 1 - ph;                                     // 0 = 正常，1 = 完全關掉
      int h = q < 0.7f ? max(2, (int)(SH * (1 - q / 0.7f))) : 2;
      int w = q < 0.7f ? SW : max(0, (int)(SW * (1 - (q - 0.7f) / 0.3f)));
      crtSquash(nb, ob, h, w);
    } break;
  }
}

// ---------------- GAME OVER（用量到 100% 時跳一下） ----------------
uint32_t goAt = 0;
uint8_t goWhich = 1;
void triggerGameOver(uint8_t which, bool count) {
  goAt = millis() | 1; goWhich = which;
  if (count) { goCount++; prefs.putUInt("goc", goCount); }
  logf("[game over] %s 用量到 100%%（第 %u 次）\n", which == 1 ? "5 小時" : "每週", (unsigned)goCount);
}
void drawGameOver(uint32_t m) {
  if (!goAt) return;
  const uint32_t T = 2600;
  uint32_t t = m - goAt;
  if (t >= T) { goAt = 0; return; }
  if (t < 60) { spr.fillSprite(E(WHITE_)); return; }            // 一開始全螢幕閃一下
  const int full = 58, cy = 66;
  int h;
  if (t < 260) { float x = (t - 60) / 200.0f; h = (int)(full * (1 + 2.7f * powf(x - 1, 3) + 1.7f * powf(x - 1, 2))); }   // 彈出來（會稍微超過再回來）
  else if (t > T - 260) h = max(2, (int)(full * (T - t) / 260.0f));                                                     // 最後縮成一條線
  else h = full;
  h = constrain(h, 2, 70);
  int top = cy - h / 2;
  spr.fillRect(0, top, SW, h, E(C(28, 0, 6)));
  for (int y = top + 1; y < top + h; y += 2) spr.drawFastHLine(0, y, SW, E(C(14, 0, 3)));   // 掃描線
  spr.fillRect(0, top, SW, 2, E(RED));
  spr.fillRect(0, top + h - 2, SW, 2, E(RED));
  if (h >= 40 && t <= T - 260) {
    int shake = t < 700 ? ((t / 45) % 2 ? 2 : -2) : 0;
    bool blink = t < 1400 && (t / 150) % 2;
    text("GAME OVER", 80 + shake, cy - 7, 4, blink ? WHITE_ : RED, MC_DATUM);
    text(goWhich == 1 ? "5H LIMIT REACHED" : "WEEKLY LIMIT REACHED", 80, cy + 16, 1, AMBER, MC_DATUM);
  }
}

// ---------------- 網頁更新韌體時的畫面 ----------------
// 更新中：主迴圈只畫這個畫面（USB 線是一塊一塊收，中間主迴圈還會跑，不擋住會跟正常頁面交替閃）
bool otaShow = false;
int otaShowPct = 0;
const char *otaShowMsg = "";
uint32_t otaShowUntil = 0;                 // 失敗時：顯示幾秒再回到正常畫面
void renderOta() {
  spr.fillSprite(0);
  spr.fillRect(0, 0, SW, 15, E(ORANGE));
  text("FIRMWARE UPDATE", 5, 4, 1, HEADINK);
  char b[16];
  snprintf(b, sizeof b, "%d%%", otaShowPct);
  text(b, 80, 52, 4, WHITE_, MC_DATUM);
  bar(10, 74, 140, 6, otaShowPct, TEAL);
  text(otaShowMsg, 80, 96, 1, LIGHT, MC_DATUM);
  text("don't unplug", 80, 110, 1, DIM, MC_DATUM);
}
void drawOta(int pct, const char *msg) {
  otaShow = true;
  otaShowPct = pct;
  otaShowMsg = msg;
  bool fail = !strcmp(msg, "failed") || !strcmp(msg, "wrong file") || !strcmp(msg, "aborted");
  otaShowUntil = fail ? millis() + 3000 : 0;
  renderOta();
  spr.pushSprite(0, 0);
}

// ---------------- 主程式 ----------------
void setup() {
  Serial.setRxBufferSize(4096);
  Serial.begin(115200);
  pinMode(PIN_BTN, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  prefs.begin("meter", false);
  loadSettings();
  goCount = prefs.getUInt("goc", 0);
  lifeTok = lifeSaved = prefs.getULong64("lt", 0);
  tft.init();
  tft.setRotation(S.rot);
  applyPanelGamma();
  // 背光 PWM 放在 tft.init() 之後，避免 GPIO19（SPI 預設 MISO）被 SPI 設定蓋掉
  blSetup();
  blWrite(pctToDuty(S.bri));
  tft.fillScreen(TFT_BLACK);
  spr.setColorDepth(16);
  spr.createSprite(160, 128);
  oldSpr.setColorDepth(16);
  haveOld = oldSpr.createSprite(160, 128) != nullptr;   // 轉場用（40 KB）；記憶體不夠就沒有轉場
  fsOk = LittleFS.begin(true);                           // 第一次用會自動格式化
  if (!fsOk) logf("[fs] LittleFS 掛載失敗：吉祥物只能用小橘狐\n");
  else LittleFS.mkdir("/m");
  indexClips();
  logf("[boot] %s\n", FW_TAG);
  bootMenu();
  wifiMode = S.mode == 1;
  if (wifiMode) {
    WiFi.persistent(false);
    WiFi.setHostname(HOSTNAME);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    WiFi.onEvent(onWifiDrop, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    if (S.ssid[0]) wifiBegin();
    else startAP();                             // 還沒設定過 WiFi：直接開設定熱點
    wifiLostAt = millis();
    dataSrv.begin();
    setupWeb();
  } else {
    WiFi.mode(WIFI_OFF);
  }
  logf("claude-meter ready (%s)\n", wifiMode ? "WiFi" : "USB");
}

void loop() {
  readSerial();
  if (rebootAt && (int32_t)(millis() - rebootAt) > 0) ESP.restart();
  if (wifiApplyAt && (int32_t)(millis() - wifiApplyAt) > 0) { wifiApplyAt = 0; wifiWhy = 0; wifiTries = 0; WiFi.disconnect(); wifiBegin(); wifiLostAt = millis(); }
  readNet();
  wifiLoop();
  handleButton();
  // 5 小時 / 每週區間的重設時間過了，舊的用量就不算了（電腦睡著沒送新資料時，不會一直卡在舊的 81%）
  if (D.apiOk) {
    uint32_t ne = nowEpoch();
    if (ne && D.r5 && ne >= D.r5) { D.u5 = 0; D.r5 = 0; }
    if (ne && D.rw && ne >= D.rw) { D.uw = 0; D.rw = 0; }
  }
  uint32_t m = millis();
  if (m - lastHist >= 2000) {
    lastHist = m;
    uint32_t total = 0;
    if (linked()) for (int i = 0; i < D.np; i++) total += D.p[i].rate;
    memmove(hist, hist + 1, sizeof(hist[0]) * (HN - 1));
    hist[HN - 1] = total;
  }
  static uint32_t lastDraw = 0, fpsT = 0;
  static int fpsN = 0;
  if (m - lastDraw >= FRAME_MS) {                        // 盡量快：大約 50~60 fps（SPI 送一張畫面要 12 ms）
    lastDraw = m;
    bool dataPage = D.have && !(wifiMode && apOn);
    if (dataPage && shownPage >= 0 && page != shownPage && S.trans && haveOld) {
      memcpy(oldSpr.getPointer(), spr.getPointer(), SW * SH * 2);   // spr 裡還是上一張畫面
      trOn = true;
      trStart = m;
      trDir = (page == nextPage(shownPage)) ? 1 : -1;   // 跳過沒出現的頁也算往前
      trType = S.trans == TR_N - 1 ? 1 + esp_random() % (TR_N - 2) : S.trans;
    }
    if (otaShow && otaShowUntil && (int32_t)(m - otaShowUntil) > 0) otaShow = false;   // 失敗訊息顯示完了
    if (otaShow) {                                       // 更新韌體中：只畫進度，不畫一般頁面（不然會閃）
      renderOta();
      spr.pushSprite(0, 0);
      blWrite(pctToDuty(S.bri));                         // 螢幕原本暗著也要看得到進度
      return;
    }
    if (!pageOn(page)) page = 0;                        // 排行榜／電腦效能收起來了（電腦端關掉或離線）：回第 1 頁
    shownPage = dataPage ? page : -1;
    spr.fillSprite(S.black ? 0 : E(BG));
    if (!dataPage) pageWaiting();                        // 沒資料，或 WiFi 連不上（要顯示設定熱點）
    else if (page == 0) pageOverview();
    else if (page == 1) pageEating();
    else if (page == 2) pageReset();
    else if (page == 3) pageSystem();
    else if (page == PC_PAGE) pagePcStats();
    else pageLeaderboard();
    drawMascot();
    if (trOn) {
      uint32_t dur = trType == 8 ? S.tms * 2 : S.tms;     // CRT 分兩段，給它兩倍時間
      float t = (m - trStart) / (float)dur;
      if (t >= 1 || !dataPage) trOn = false;
      else applyTransition(t);
    }
    drawGameOver(m);
    spr.pushSprite(0, 0);
    fpsN++;
    if (m - fpsT >= 1000) { fps = fpsN * 1000 / (m - fpsT); fpsN = 0; fpsT = m; }
  }
  updateLed();
  blWrite(pctToDuty(screenDim() ? S.sbr : S.bri));
}
