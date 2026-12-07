// 第 5 頁：電腦效能（CPU / RAM / GPU 使用率和溫度）
// 資料是電腦端 App（pc/pcstats.py）每 2 秒送來的一行：
//   S cpu=23 ram=61 rmu=98 rmt=160 ct=58 gpu=40 gt=62 vu=3100 vt=8192 gn=RTX_4060
//   cpu/ram/gpu 使用率 %、rmu/rmt RAM 已用/總共（0.1 GB）、ct/gt CPU/GPU 溫度 °C、vu/vt 顯示記憶體 MB、gn 顯示卡名稱
// 沒送的項目顯示 --。舊版 App 不會送 S，或在 App 關掉電腦效能：這頁自動跳過，按鈕只在前 4 頁之間換。
// 這個檔案只被 meter.cpp include 一次（放在 page 變數後面），畫面用到的函式在 meter.cpp 後面才定義，所以先宣告。
#pragma once

static const int PC_PAGE = 4;                 // 第 5 頁（從 0 開始數）
static const uint32_t PC_STALE_MS = 10000;    // 超過 10 秒沒收到：當作電腦沒在送

struct PcStats {
  int16_t cpu = -1, ram = -1, gpu = -1, ct = -1, gt = -1;
  int32_t rmu = -1, rmt = -1, vu = -1, vt = -1;
  char gn[21] = "";
};
PcStats PC;
uint32_t pcAt = 0;                            // 最後一次收到的時間（millis）
static const int PC_HN = 48;
uint8_t pcHist[PC_HN];                        // CPU 使用率走勢（每筆 2 秒，大約 1.5 分鐘）

static long clampL(long x, long a, long b) { return x < a ? a : x > b ? b : x; }
bool pcFresh() { return pcAt && millis() - pcAt < PC_STALE_MS; }

void parsePcLine(char *s) {
  PcStats n;                                  // 每一行都是完整的一份，沒送的就是 -1
  char *save = nullptr;
  for (char *tok = strtok_r(s + 2, " ", &save); tok; tok = strtok_r(nullptr, " ", &save)) {
    char *eq = strchr(tok, '=');
    if (!eq) continue;
    *eq = 0;
    const char *k = tok, *v = eq + 1;
    long x = atol(v);
    if (!strcmp(k, "cpu")) n.cpu = clampL(x, 0, 100);
    else if (!strcmp(k, "ram")) n.ram = clampL(x, 0, 100);
    else if (!strcmp(k, "gpu")) n.gpu = clampL(x, 0, 100);
    else if (!strcmp(k, "ct")) n.ct = clampL(x, 0, 150);
    else if (!strcmp(k, "gt")) n.gt = clampL(x, 0, 150);
    else if (!strcmp(k, "rmu")) n.rmu = x;
    else if (!strcmp(k, "rmt")) n.rmt = x;
    else if (!strcmp(k, "vu")) n.vu = x;
    else if (!strcmp(k, "vt")) n.vt = x;
    else if (!strcmp(k, "gn")) {
      strlcpy(n.gn, v, sizeof(n.gn));
      for (char *c = n.gn; *c; c++) if (*c == '_') *c = ' ';
    }
  }
  PC = n;
  if (!pcFresh() || millis() - pcAt > 1500) {  // 走勢圖：最多 1.5 秒記一筆（USB 和 WiFi 同時送也不會記兩次）
    memmove(pcHist, pcHist + 1, PC_HN - 1);
    pcHist[PC_HN - 1] = n.cpu < 0 ? 0 : n.cpu;
  }
  pcAt = millis();
}

// 按鈕／轉場換到下一頁：電腦沒送效能資料就跳過第 5 頁
int nextPage(int p) {
  int n = (p + 1) % NPAGES;
  if (n == PC_PAGE && !pcFresh()) n = (n + 1) % NPAGES;
  return n;
}
// 頁首的點點要畫幾個
int pagesShown() { return (pcFresh() || page == PC_PAGE) ? NPAGES : NPAGES - 1; }

// ---- 畫面（下面這些在 meter.cpp 後面定義）----
void header(const char *title);
void text(const char *s, int x, int y, uint8_t font, uint16_t col, uint8_t datum);
void bar(int x, int y, int w, int h, float p, uint16_t col);

uint16_t tempLvl(int t) { return t < 70 ? GREEN : t < 85 ? AMBER : RED; }
void fmtTemp(int t, char *b, size_t n) { if (t < 0) strlcpy(b, "--C", n); else snprintf(b, n, "%dC", t); }
void fmtGB(int32_t tenths, char *b, size_t n) { snprintf(b, n, "%ld.%ld", (long)(tenths / 10), (long)(tenths % 10)); }

void pagePcStats() {
  char b[40], t[12];
  bool on = pcFresh();
  header("PC STATS");
  // CPU：大字（右上角留給吉祥物）
  text("CPU", 6, 19, 1, GRAY, TL_DATUM);
  if (on && PC.ct >= 0) { fmtTemp(PC.ct, t, sizeof t); text(t, 100, 19, 1, tempLvl(PC.ct), TR_DATUM); }
  if (on && PC.cpu >= 0) snprintf(b, sizeof b, "%d%%", PC.cpu);
  else strcpy(b, "--%");
  text(b, 5, 29, 4, on && PC.cpu >= 0 ? lvl(PC.cpu) : DIM, TL_DATUM);
  bar(6, 58, 94, 5, on ? PC.cpu : 0, lvl(PC.cpu));
  spr.drawFastHLine(0, 68, 160, E(TRACK));
  // RAM
  text("RAM", 6, 72, 1, GRAY, TL_DATUM);
  if (on && PC.ram >= 0) {
    if (PC.rmt > 0) {
      char u[12], tt[12];
      fmtGB(PC.rmu, u, sizeof u); fmtGB(PC.rmt, tt, sizeof tt);
      snprintf(b, sizeof b, "%s/%sG  %d%%", u, tt, PC.ram);
    } else snprintf(b, sizeof b, "%d%%", PC.ram);
    text(b, 154, 72, 1, LIGHT, TR_DATUM);
  } else text("--", 154, 72, 1, DIM, TR_DATUM);
  bar(6, 82, 148, 4, on ? PC.ram : 0, lvl(PC.ram));
  // GPU
  text("GPU", 6, 90, 1, GRAY, TL_DATUM);
  if (on && (PC.gpu >= 0 || PC.gt >= 0)) {          // 「45%  61C」：溫度偏高整串變黃／紅
    fmtTemp(PC.gt, t, sizeof t);
    if (PC.gpu >= 0) snprintf(b, sizeof b, PC.gt >= 0 ? "%d%%  %s" : "%d%%", PC.gpu, t);
    else strlcpy(b, t, sizeof b);
    text(b, 154, 90, 1, PC.gt >= 70 ? tempLvl(PC.gt) : LIGHT, TR_DATUM);
  } else text(on ? "n/a" : "--", 154, 90, 1, DIM, TR_DATUM);
  bar(6, 100, 148, 4, on && PC.gpu >= 0 ? PC.gpu : 0, lvl(PC.gpu));
  // 底下：顯示卡名稱＋顯示記憶體，或等待提示
  if (!on) {
    text(pcAt ? "PC stats stopped" : "waiting for PC stats", 6, 109, 1, AMBER, TL_DATUM);
    text(pcAt ? "off in ClaudeMeter app?" : "needs ClaudeMeter v1.21+", 6, 119, 1, DIM, TL_DATUM);
    return;
  }
  if (PC.vu >= 0) {
    if (PC.vt > 0) snprintf(b, sizeof b, "%ld.%ld/%ldG", (long)(PC.vu / 1024), (long)(PC.vu % 1024 * 10 / 1024), (long)((PC.vt + 512) / 1024));
    else snprintf(b, sizeof b, "%ld.%ldG", (long)(PC.vu / 1024), (long)(PC.vu % 1024 * 10 / 1024));
    text(b, 154, 108, 1, GRAY, TR_DATUM);
  }
  if (PC.gn[0]) {
    char nm[16];
    strlcpy(nm, PC.gn, PC.vu >= 0 ? 14 : sizeof nm);
    text(nm, 6, 108, 1, DIM, TL_DATUM);
  }
  // CPU 走勢：每筆 3 px 寬，最高 8 px
  for (int i = 0; i < PC_HN; i++) {
    int h = (pcHist[i] * 8 + 50) / 100;
    if (h) spr.fillRect(8 + i * 3, 127 - h, 2, h, E(TEALBAR));
  }
}
