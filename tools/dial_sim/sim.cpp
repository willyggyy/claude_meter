// 錶盤主題模擬器：在電腦上編譯 dials.h（跟韌體同一份程式），輸出 160x128 的畫面
// 用法看 render.py；需要 Arduino 的 TFT_eSPI 函式庫裡的字型檔（不放進存放庫）
//   g++ -O2 -std=c++17 -I <TFT_eSPI 資料夾> sim.cpp -o sim
//   ./sim <主題 0~5> <u5> <uw> <輸出.ppm> [毫秒數：從換主題開始過了多久] [black 0/1]
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
using std::min; using std::max;

#define PROGMEM
#define pgm_read_byte(a) (*(const uint8_t *)(a))
#define pgm_read_word(a) (*(const uint16_t *)(a))
#define pgm_read_dword(a) (*(const uintptr_t *)(a))
#include "Fonts/glcdfont.c"
#include "Fonts/Font16.c"
#include "Fonts/Font32rle.c"
#include "../../fox_sprites.h"

template <class T, class L, class H> T constrain(T v, L lo, H hi) { return v < (T)lo ? (T)lo : v > (T)hi ? (T)hi : v; }

static uint32_t simMs = 1000;
uint32_t millis() { return simMs; }

enum { TL_DATUM = 0, TC_DATUM = 1, TR_DATUM = 2, MC_DATUM = 4 };

// ---- 假的 TFT_eSprite：只做 dials.h 用到的 ----
struct FakeSprite {
  uint16_t buf[160 * 128];
  uint16_t tc = 0xFFFF; uint8_t datum = 0, size = 1;
  void drawPixel(int x, int y, uint16_t c) { if (x >= 0 && y >= 0 && x < 160 && y < 128) buf[y * 160 + x] = c; }
  uint16_t readPixel(int x, int y) { return (x >= 0 && y >= 0 && x < 160 && y < 128) ? buf[y * 160 + x] : 0; }
  void fillSprite(uint16_t c) { for (auto &p : buf) p = c; }
  void fillRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) drawPixel(x + i, y + j, c); }
  void drawFastHLine(int x, int y, int w, uint16_t c) { fillRect(x, y, w, 1, c); }
  void drawFastVLine(int x, int y, int h, uint16_t c) { fillRect(x, y, 1, h, c); }
  // 跟 TFT_eSPI 一樣的圓角矩形（fillCircleHelper 的寫法）
  void fillCircleHelper(int x0, int y0, int r, int corners, int delta, uint16_t color) {
    int f = 1 - r, ddF_x = 1, ddF_y = -r - r, y = 0;
    delta++;
    while (y < r) {
      if (f >= 0) {
        if (corners & 0x1) drawFastHLine(x0 - y, y0 + r, y + y + delta, color);
        if (corners & 0x2) drawFastHLine(x0 - y, y0 - r, y + y + delta, color);
        r--; ddF_y += 2; f += ddF_y;
      }
      y++; ddF_x += 2; f += ddF_x;
      if (corners & 0x1) drawFastHLine(x0 - r, y0 + y, r + r + delta, color);
      if (corners & 0x2) drawFastHLine(x0 - r, y0 - y, r + r + delta, color);
    }
  }
  void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c) {
    fillRect(x, y + r, w, h - r - r, c);
    fillCircleHelper(x + r, y + h - r - 1, r, 1, w - r - r - 1, c);
    fillCircleHelper(x + r, y + r, r, 2, w - r - r - 1, c);
  }
  void fillCircle(int x, int y, int r, uint16_t c) { drawFastHLine(x - r, y, 2 * r + 1, c); fillCircleHelper(x, y, r, 3, 0, c); }
  void drawCircle(int x0, int y0, int r, uint16_t c) {
    int f = 1 - r, ddF_y = -2 * r, ddF_x = 1, xs = -1, xe = 0, len = 0;
    bool first = true;
    do {
      while (f < 0) { ++xe; f += (ddF_x += 2); }
      f += (ddF_y += 2);
      if (xe - xs > 1) {
        if (first) { len = 2 * (xe - xs) - 1; drawFastHLine(x0 - xe, y0 + r, len, c); drawFastHLine(x0 - xe, y0 - r, len, c); drawFastVLine(x0 + r, y0 - xe, len, c); drawFastVLine(x0 - r, y0 - xe, len, c); first = false; }
        else { len = xe - xs++; drawFastHLine(x0 - xe, y0 + r, len, c); drawFastHLine(x0 - xe, y0 - r, len, c); drawFastHLine(x0 + xs, y0 - r, len, c); drawFastHLine(x0 + xs, y0 + r, len, c); drawFastVLine(x0 + r, y0 + xs, len, c); drawFastVLine(x0 + r, y0 - xe, len, c); drawFastVLine(x0 - r, y0 - xe, len, c); drawFastVLine(x0 - r, y0 + xs, len, c); }
        while (xe > xs) xs = xe;
      }
      r--;
    } while (xe < --r);
  }
  void setTextDatum(uint8_t d) { datum = d; }
  void setTextColor(uint16_t c) { tc = c; }
  void setTextSize(uint8_t s) { size = s ? s : 1; }
  int textWidth(const char *s, int font) {
    int w = 0;
    for (; *s; s++) {
      uint8_t ch = *s;
      if (font == 1) w += 6;
      else if (ch >= 32 && ch < 128) w += font == 2 ? widtbl_f16[ch - 32] : widtbl_f32[ch - 32];
    }
    return w * size;
  }
  int fontHeight(int font) { return (font == 1 ? 8 : font == 2 ? 16 : 26) * size; }
  int drawChar(uint8_t ch, int x, int y, int font) {
    if (font == 1) {
      for (int i = 0; i < 5; i++) {
        uint8_t line = font5x7_col(ch, i);
        for (int j = 0; j < 8; j++, line >>= 1) if (line & 1) fillRect(x + i * size, y + j * size, size, size, tc);
      }
      return 6 * size;
    }
    if (ch < 32 || ch > 127) return 0;
    ch -= 32;
    if (font == 2) {
      int width = widtbl_f16[ch], w = (width + 6) / 8;
      const uint8_t *p = chrtbl_f16[ch];
      for (int i = 0; i < 16; i++)
        for (int k = 0; k < w; k++) {
          uint8_t line = p[w * i + k];
          for (int b = 0; b < 8; b++) if (line & (0x80 >> b)) fillRect(x + (k * 8 + b) * size, y + i * size, size, size, tc);
        }
      return width * size;
    }
    int width = widtbl_f32[ch], n = width * 26, pc = 0;
    const uint8_t *p = chrtbl_f32[ch];
    while (pc < n) {
      uint8_t line = *p++;
      bool on = line & 0x80;
      int len = (line & 0x7F) + 1;
      for (int k = 0; k < len && pc < n; k++, pc++)
        if (on) fillRect(x + (pc % width) * size, y + (pc / width) * size, size, size, tc);
    }
    return width * size;
  }
  static uint8_t font5x7_col(uint8_t ch, int i) { return font[ch * 5 + i]; }
  void drawString(const char *s, int x, int y, int fnt) {
    int w = textWidth(s, fnt), h = fontHeight(fnt);
    if (datum == TC_DATUM) x -= w / 2;
    else if (datum == TR_DATUM) x -= w;
    else if (datum == MC_DATUM) { x -= w / 2; y -= h / 2; }
    for (; *s; s++) x += drawChar((uint8_t)*s, x, y, fnt);
  }
} spr;

// ---- 跟 meter.cpp 一樣的設定、資料、顏色和小工具（只留預覽要用的） ----
struct Settings { int16_t sat = 130, con = 110; bool black = true; uint8_t fst = 0, dial = 0; } S;
struct Proj { char name[32]; char model[12]; uint32_t rate; };
struct Data {
  bool have = true, apiOk = true;
  float u5 = 0, uw = 0;
  uint32_t r5 = 0, rw = 0, today = 0, at = 0;
  Proj p[3];
  uint8_t np = 0;
  int ce = 0;
} D;
const uint32_t NOW = 1765000000;
uint32_t nowEpoch() { return NOW; }
int page = 0;
const int NPAGES = 4;

constexpr uint16_t C(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
const uint16_t BG = C(11, 13, 16), ORANGE = C(217, 119, 87), HEADINK = C(26, 15, 10);
const uint16_t GRAY = C(139, 147, 161), LIGHT = C(201, 206, 214), WHITE_ = C(230, 232, 235);
const uint16_t DIM = C(93, 101, 114), TRACK = C(31, 36, 44), FOOT = C(22, 26, 32);
const uint16_t TEAL = C(94, 200, 184);
const uint16_t GREEN = C(61, 220, 132), AMBER = C(255, 176, 32), RED = C(255, 77, 77);
uint16_t lvl(float p) { return p < 60 ? GREEN : p < 85 ? AMBER : RED; }
uint16_t E(uint16_t c) {
  if (c == 0xF81F) return c;
  int r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
  int y = (r * 77 + g * 150 + b * 29) >> 8;
  r = y + (r - y) * S.sat / 100; g = y + (g - y) * S.sat / 100; b = y + (b - y) * S.sat / 100;
  r = 128 + (r - 128) * S.con / 100; g = 128 + (g - 128) * S.con / 100; b = 128 + (b - 128) * S.con / 100;
  r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static inline uint16_t mix565(uint16_t a, uint16_t b, uint32_t al) {
  uint32_t fa = (a | ((uint32_t)a << 16)) & 0x07E0F81F, fb = (b | ((uint32_t)b << 16)) & 0x07E0F81F;
  uint32_t r = ((fa * al + fb * (32 - al)) >> 5) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}
void text(const char *s, int x, int y, uint8_t font, uint16_t col, uint8_t datum = TL_DATUM) {
  spr.setTextDatum(datum); spr.setTextColor(E(col)); spr.drawString(s, x, y, font);
}
int textW(const char *s, uint8_t font) { return spr.textWidth(s, font); }
void fmtK(uint32_t n, char *out, size_t sz) {
  if (n >= 1000000) snprintf(out, sz, "%.2fM", n / 1e6);
  else if (n >= 1000) snprintf(out, sz, "%.1fk", n / 1e3);
  else snprintf(out, sz, "%lu", (unsigned long)n);
}
void clipTo(const char *src, char *dst, size_t maxChars) {
  size_t L = strlen(src);
  if (L <= maxChars) { strcpy(dst, src); return; }
  memcpy(dst, src, maxChars - 1); dst[maxChars - 1] = '~'; dst[maxChars] = 0;
}
void bar(int x, int y, int w, int h, float p, uint16_t col) {
  if (p < 0) p = 0;
  if (p > 100) p = 100;
  spr.fillRoundRect(x, y, w, h, h / 2, E(TRACK));
  int fw = max(h, (int)(w * p / 100.0f));
  spr.fillRoundRect(x, y, fw, h, h / 2, E(col));
}
void header(const char *title) {
  spr.fillRect(0, 0, 160, 15, E(ORANGE));
  spr.setTextDatum(TL_DATUM);
  spr.setTextColor(E(HEADINK));
  spr.drawString(title, 5, 4, 1);
  const int dot0 = 154 - (NPAGES - 1) * 7;
  for (int i = 0; i < NPAGES; i++) {
    if (i == page) spr.fillCircle(dot0 + i * 7, 7, 2, E(HEADINK));
    else spr.drawCircle(dot0 + i * 7, 7, 2, E(C(160, 90, 66)));
  }
}
void pctStr(float p, char *b, size_t n) {
  if (D.apiOk) snprintf(b, n, "%d%%", (int)(p + 0.5f));
  else strlcpy(b, "--", n);
}

#include "../../dials.h"

// 小橘狐（待機第 1 格），位置算法跟 drawMascot 一樣（大小 125%、x=132）
static inline int fdiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
void drawFox(int frame) {
  const uint16_t *raw = &fox_idle_f[frame % 4][0];
  const int e100 = 250, cx = 132, by = 51;
  for (int j = 0; j < 16; j++)
    for (int i = 0; i < 16; i++) {
      uint16_t col = raw[j * 16 + i];
      if (col == 0xF81F) continue;
      int X0 = cx + fdiv((i - 8) * e100, 100), X1 = cx + fdiv((i + 1 - 8) * e100, 100);
      int Y0 = by + fdiv((j - 16) * e100, 100), Y1 = by + fdiv((j + 1 - 16) * e100, 100);
      spr.fillRect(X0, Y0, X1 - X0, Y1 - Y0, E(col));
    }
}

int main(int argc, char **argv) {
  if (argc < 5) { fprintf(stderr, "用法：sim 主題 u5 uw out.ppm [ms] [black] [frames]\n"); return 1; }
  S.dial = atoi(argv[1]);
  float u5 = atof(argv[2]), uw = atof(argv[3]);
  int ms = argc > 5 ? atoi(argv[5]) : 3000;
  S.black = argc > 6 ? atoi(argv[6]) != 0 : true;
  int frames = argc > 7 ? atoi(argv[7]) : 1;          // >1：輸出一串畫面（每格 33 ms），檔名加 _000
  D.apiOk = u5 >= 0;
  D.u5 = u5; D.uw = uw;
  D.r5 = NOW + 1 * 3600 + 23 * 60; D.rw = NOW + 3 * 86400;
  D.np = 1; strcpy(D.p[0].name, "claude_meter"); strcpy(D.p[0].model, "opus"); D.p[0].rate = 3200;
  // 從換主題那一刻開始模擬：每 15 ms 畫一張（跟韌體一樣），彈簧才會一步一步走
  dialKick();
  int step = 15, next = ms, idx = 0;
  for (int t = 0; idx < frames; t += step) {
    simMs += step;
    spr.fillSprite(S.black ? 0 : E(BG));
    pageOverview();
    drawFox((t / 380) % 4);
    if (t >= next && idx < frames) {
      char fn[512];
      if (frames > 1) { snprintf(fn, sizeof fn, "%s_%03d.ppm", argv[4], idx); } else snprintf(fn, sizeof fn, "%s", argv[4]);
      FILE *f = fopen(fn, "wb");
      fprintf(f, "P6 160 128 255\n");
      for (uint16_t c : spr.buf) {
        uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 31) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
      }
      fclose(f);
      idx++; next += 33;
    }
  }
  return 0;
}
