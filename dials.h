// =====================================================================
//  第 1 頁（總覽）錶盤主題 — 設定網頁「錶盤主題」切換，存在 ESP32 裡（S.dial）
//    0 經典    原本的大數字＋長條
//    1 指針    240° 儀表，指針有彈簧阻尼（會微微過衝再停住）
//    2 圓環    同心雙環：外圈 5 小時、內圈每週
//    3 像素    8-bit RPG 對話框＋方塊血條
//    4 復古 VU 米色錶面、黑指針、超過 85% 亮紅色 PEAK 燈
//    5 極簡    超大 7 段數字＋一條細線
//  上半部（標題列到 y=100）每個主題自己畫，下面「EATING」那條所有主題共用
//  右上角（x 104~160、y 16~67）留給吉祥物，主題不要畫進去
//
//  這個檔案只用到 spr 的基本畫圖（drawPixel / readPixel / fillRect…），
//  tools/dial_sim 可以在電腦上編譯同一份程式產生預覽圖，不用燒進 ESP32
// =====================================================================
#pragma once

static const int DIAL_N = 6;

// ---------------- 彈簧：讓指針、圓環平滑地跑到新數值 ----------------
// x'' = k (目標 - x) - c x'；c < 2√k 會過衝（像真的指針），c ≈ 2√k 剛好不過衝
struct Spring { float x = 0, v = 0; uint32_t t = 0; };
Spring sp5, spW;
float springTo(Spring &s, float target, float k, float c) {
  uint32_t now = millis();
  float dt = s.t ? (now - s.t) / 1000.0f : 0;
  s.t = now;
  if (dt > 0.25f) { s.x = target; s.v = 0; return s.x; }   // 很久沒畫這一頁（在別頁）：直接到位
  for (int n = 0; n < 4; n++) {                            // 分 4 小步積分，k 大也不會發散
    float h = dt / 4;
    s.v += (k * (target - s.x) - c * s.v) * h;
    s.x += s.v * h;
  }
  return s.x;
}
// 換主題時呼叫：數值從 0 掃上來，馬上看得到動畫
void dialKick() { sp5 = Spring(); spW = Spring(); sp5.t = spW.t = millis(); }

// ---------------- 抗鋸齒小工具（邊緣跟底下已經畫好的顏色混合） ----------------
static inline void blendPx(int x, int y, uint16_t c, float a) {
  if (a <= 0.04f || x < 0 || y < 0 || x >= 160 || y >= 128) return;
  if (a >= 0.96f) { spr.drawPixel(x, y, c); return; }
  spr.drawPixel(x, y, mix565(c, spr.readPixel(x, y), (uint32_t)(a * 32 + 0.5f)));
}
// 快速 atan2（誤差 < 0.1°），回傳度數 -180~180
static float fastAtan2Deg(float y, float x) {
  float ax = fabsf(x), ay = fabsf(y);
  float mn = fminf(ax, ay), mx = fmaxf(ax, ay) + 1e-9f;
  float a = mn / mx, s = a * a;
  float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ay > ax) r = 1.57079637f - r;
  if (x < 0) r = 3.14159274f - r;
  if (y < 0) r = -r;
  return r * 57.2957795f;
}
// 角度一律「從 12 點鐘方向、順時針」算（度）
static inline float polX(float cx, float r, float deg) { return cx + r * sinf(deg * 0.0174532925f); }
static inline float polY(float cy, float r, float deg) { return cy - r * cosf(deg * 0.0174532925f); }

// 楔形線（兩端圓頭，粗細可以不一樣）：a 端半徑 ar、b 端半徑 br
void aaWedge(float ax, float ay, float bx, float by, float ar, float br, uint16_t col) {
  uint16_t c = E(col);
  int x0 = (int)floorf(fminf(ax - ar, bx - br)) - 1, x1 = (int)ceilf(fmaxf(ax + ar, bx + br)) + 1;
  int y0 = (int)floorf(fminf(ay - ar, by - br)) - 1, y1 = (int)ceilf(fmaxf(ay + ar, by + br)) + 1;
  float bax = bx - ax, bay = by - ay, L2 = bax * bax + bay * bay + 1e-6f, dr = ar - br;
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float px = x - ax, py = y - ay;
      float h = fmaxf(0, fminf(1, (px * bax + py * bay) / L2));
      float dx = px - bax * h, dy = py - bay * h;
      blendPx(x, y, c, ar + 0.5f - (sqrtf(dx * dx + dy * dy) + h * dr));
    }
}
void aaDisc(float cx, float cy, float r, uint16_t col) { aaWedge(cx, cy, cx, cy, r, r, col); }

// 圓弧：中心半徑 rm、半寬 hw，從 a0 度到 a1 度（a1 > a0，可以超過 360）；round = 兩端圓頭
void aaArc(int cx, int cy, float rm, float hw, float a0, float a1, uint16_t col, bool round = true) {
  if (a1 <= a0) return;
  uint16_t c = E(col);
  bool full = a1 - a0 >= 359.9f;
  float span = a1 - a0;
  float e0x = polX(cx, rm, a0), e0y = polY(cy, rm, a0), e1x = polX(cx, rm, a1), e1y = polY(cy, rm, a1);
  float ro = rm + hw + 1, ri = fmaxf(0, rm - hw - 1);
  int R = (int)ceilf(ro);
  for (int dy = -R; dy <= R; dy++)
    for (int dx = -R; dx <= R; dx++) {
      float d2 = dx * dx + dy * dy;
      if (d2 > ro * ro || d2 < ri * ri) continue;              // 不在環上：跳過（省下 atan）
      float r = sqrtf(d2), d;
      float rel = fastAtan2Deg((float)dx, (float)-dy) - a0;
      rel -= 360.0f * floorf(rel / 360.0f);                    // 0~360
      if (full || rel <= span) d = fabsf(r - rm) - hw;
      else if (round) {
        float x = cx + dx, y = cy + dy;
        float d0 = sqrtf((x - e0x) * (x - e0x) + (y - e0y) * (y - e0y));
        float d1 = sqrtf((x - e1x) * (x - e1x) + (y - e1y) * (y - e1y));
        d = fminf(d0, d1) - hw;
      } else continue;
      blendPx(cx + dx, cy + dy, c, 0.5f - d);
    }
}

// ---------------- 共用的小區塊 ----------------
// 5 小時區間還剩多久：「1h23m」「45m」
void resetShort(char *b, size_t n) {
  uint32_t now = nowEpoch();
  if (!D.apiOk || !now || D.r5 <= now) { strlcpy(b, "--", n); return; }
  uint32_t s = D.r5 - now;
  if (s >= 3600) snprintf(b, n, "%luh%02lum", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60));
  else snprintf(b, n, "%lum", (unsigned long)(s / 60 + 1));
}
static inline float val5() { return D.apiOk ? constrain(D.u5, 0.0f, 100.0f) : 0; }
static inline float valW() { return D.apiOk ? constrain(D.uw, 0.0f, 100.0f) : 0; }

// 小時鐘圖示（7×7）：代表「重設倒數」
void clockIcon(int x, int y, uint16_t col) {
  aaArc(x + 3, y + 3, 3.2f, 0.55f, 0, 360, col);
  spr.drawFastVLine(x + 3, y + 1, 3, E(col));
  spr.drawFastHLine(x + 4, y + 3, 2, E(col));
}
// 吉祥物下面的小欄（x 106~156、y 70~98）：每週用量＋5 小時重設倒數
void dialSide() {
  char b[16];
  const int x = 106, R = 156;
  text("WEEK", x, 70, 1, GRAY);
  pctStr(D.uw, b, sizeof b);
  text(b, R, 70, 1, D.apiOk ? lvl(D.uw) : DIM, TR_DATUM);
  bar(x, 80, R - x, 4, D.uw, lvl(D.uw));
  clockIcon(x, 89, GRAY);
  resetShort(b, sizeof b);
  text(b, R, 89, 1, LIGHT, TR_DATUM);
}

// 下面「EATING」那條（所有主題共用）
void overviewFooter() {
  char b[40];
  spr.fillRect(0, 103, 160, 25, S.black ? 0 : E(FOOT));
  if (D.np && D.p[0].rate) {
    text("EATING", 6, 107, 1, TEAL);
    clipTo(D.p[0].name, b, 17);
    text(b, 6, 117, 1, WHITE_);
    fmtK(D.p[0].rate, b, sizeof b);
    text(b, 154, 105, 2, WHITE_, TR_DATUM);
    text("tok/min", 154, 120, 1, GRAY, TR_DATUM);
  } else if (D.ce > 0) {
    text("EATING", 6, 107, 1, TEAL);
    text("Claude App / Web", 6, 117, 1, WHITE_);
    snprintf(b, sizeof b, "+%d.%d%%", D.ce / 10, D.ce % 10);
    text(b, 154, 105, 2, WHITE_, TR_DATUM);
    text("in 5 min", 154, 120, 1, GRAY, TR_DATUM);
  } else {
    text("IDLE - nothing running", 6, 112, 1, DIM);
  }
}

// ---------------- 0：經典（原本的版面） ----------------
void dialClassic() {
  char b[40];
  text("5H SESSION", 6, 19, 1, GRAY);
  if (D.apiOk) snprintf(b, sizeof b, "%d%%", (int)(D.u5 + 0.5f));
  else strcpy(b, "--%");
  text(b, 5, 29, 4, D.apiOk ? lvl(D.u5) : DIM);
  uint32_t now = nowEpoch();
  if (D.apiOk && D.r5 > now && now) {
    uint32_t left = D.r5 - now;
    snprintf(b, sizeof b, "RESET %luh%02lum", (unsigned long)(left / 3600), (unsigned long)(left / 60 % 60));
    text(b, 6, 57, 1, LIGHT);
  } else if (!D.apiOk) text("NO USAGE DATA", 6, 57, 1, DIM);
  bar(6, 68, 148, 6, D.u5, lvl(D.u5));
  text("WEEKLY", 6, 79, 1, GRAY);
  snprintf(b, sizeof b, "%d%%", (int)(D.uw + 0.5f));
  text(D.apiOk ? b : "--", 154, 79, 1, lvl(D.uw), TR_DATUM);
  bar(6, 89, 148, 5, D.uw, lvl(D.uw));
}

// ---------------- 1：指針儀表（240°） ----------------
void dialNeedle() {
  char b[12];
  const int cx = 52, cy = 58;
  const float R = 40;
  float v = springTo(sp5, val5(), 70, 7);                 // 阻尼比約 0.4：會過衝一點再停
  auto ang = [](float p) { return -120 + 2.4f * constrain(p, -2.0f, 102.0f); };
  // 三段色帶：暗的底，指針走過的部分亮起來
  static const float Z0[3] = {0, 60, 85}, Z1[3] = {60, 85, 100};
  const uint16_t ZC[3] = {GREEN, AMBER, RED};
  uint16_t bg = S.black ? 0 : BG;
  for (int i = 0; i < 3; i++) {                           // 每段只畫一次：亮的部分＋暗的部分
    float hi = fminf(Z1[i], fmaxf(Z0[i], v));
    if (hi > Z0[i]) aaArc(cx, cy, R - 2.5f, 2.5f, ang(Z0[i]), ang(hi), ZC[i], false);
    if (hi < Z1[i]) aaArc(cx, cy, R - 2.5f, 2.5f, ang(hi), ang(Z1[i]), mix565(ZC[i], bg, 9), false);
  }
  // 刻度：每 10% 一格，0／50／100 長一點
  for (int p = 0; p <= 100; p += 10) {
    float a = ang(p), r0 = (p % 50) ? R - 10 : R - 13;
    aaWedge(polX(cx, r0, a), polY(cy, r0, a), polX(cx, R - 7, a), polY(cy, R - 7, a), 0.5f, 0.5f, p % 50 ? DIM : LIGHT);
  }
  text("5H", cx, cy - 21, 1, GRAY, TC_DATUM);
  // 指針：尾巴短短一截，前端細
  float a = ang(v);
  aaWedge(polX(cx, -7, a), polY(cy, -7, a), polX(cx, R - 6, a), polY(cy, R - 6, a), 1.8f, 0.6f, WHITE_);
  aaDisc(cx, cy, 4.5f, ORANGE);
  aaDisc(cx, cy, 1.5f, HEADINK);
  // 數字
  pctStr(D.u5, b, sizeof b);
  text(b, cx, cy + 27, 4, D.apiOk ? lvl(D.u5) : DIM, MC_DATUM);
  dialSide();
}

// ---------------- 2：同心圓環 ----------------
void dialRings() {
  char b[12];
  const int cx = 41, cy = 59;
  float v5 = springTo(sp5, val5(), 40, 11);                // 接近臨界阻尼：順順地停
  float vw = springTo(spW, valW(), 40, 11);
  uint16_t bg = S.black ? 0 : BG;
  uint16_t c5 = D.apiOk ? lvl(D.u5) : DIM, cw = D.apiOk ? lvl(D.uw) : DIM;
  // 底下的暗環只畫還沒走到的那一段（省一半計算），亮的那段圓頭蓋在上面
  float a5 = 3.6f * constrain(v5, 0.0f, 100.0f), aw = 3.6f * constrain(vw, 0.0f, 100.0f);
  aaArc(cx, cy, 34, 4, a5 > 1 ? a5 : 0, 360, mix565(c5, bg, 6), a5 <= 1);
  aaArc(cx, cy, 24, 3, aw > 1 ? aw : 0, 360, mix565(cw, bg, 6), aw <= 1);
  if (a5 > 1) aaArc(cx, cy, 34, 4, 0, a5, c5);
  if (aw > 1) aaArc(cx, cy, 24, 3, 0, aw, cw);
  if (D.apiOk) snprintf(b, sizeof b, "%d", (int)(D.u5 + 0.5f));
  else strlcpy(b, "--", sizeof b);
  text(b, cx, cy - 3, strlen(b) > 2 ? 2 : 4, WHITE_, MC_DATUM);
  text("% 5H", cx, cy + 11, 1, GRAY, TC_DATUM);
  dialSide();
}

// ---------------- 3：像素風（8-bit RPG 對話框） ----------------
void pxText(const char *s, int x, int y, int size, uint16_t col, uint8_t datum = TL_DATUM) {
  spr.setTextDatum(datum);
  spr.setTextColor(E(col));
  spr.setTextSize(size);
  spr.drawString(s, x, y, 1);
  spr.setTextSize(1);
}
// 方塊條：n 格，每格 w×h、間隔 1；沒滿的那格也亮，剩不到 25% 整條閃（低血量警告）
void pxBlocks(int x, int y, int n, int w, int h, float p, uint16_t col) {
  int lit = (int)ceilf(p * n / 100.0f - 0.05f);
  bool show = p >= 25 || (millis() / 300) % 2;
  for (int i = 0; i < n; i++) {
    int bx = x + i * (w + 1);
    if (i < lit && show) {
      spr.fillRect(bx, y, w, h, E(col));
      spr.drawFastHLine(bx, y, w, E(mix565(WHITE_, col, 12)));        // 上緣亮一點：有立體感
      spr.drawFastHLine(bx, y + h - 1, w, E(mix565(0, col, 12)));
    } else {
      for (int yy = 0; yy < h; yy++)                                   // 空格：棋盤格網點
        for (int xx = (yy & 1); xx < w; xx += 2) spr.drawPixel(bx + xx, y + yy, E(C(40, 46, 80)));
    }
  }
}
void dialPixel() {
  char b[12];
  const int x0 = 3, y0 = 18, x1 = 101, y1 = 99;
  const uint16_t WIN = C(18, 22, 64), EDGE = C(230, 232, 235);
  // 對話框：缺角的白框 + 深藍底
  spr.fillRect(x0 + 2, y0 + 2, x1 - x0 - 3, y1 - y0 - 3, E(WIN));
  spr.fillRect(x0 + 2, y0, x1 - x0 - 3, 2, E(EDGE));
  spr.fillRect(x0 + 2, y1 - 1, x1 - x0 - 3, 2, E(EDGE));
  spr.fillRect(x0, y0 + 2, 2, y1 - y0 - 3, E(EDGE));
  spr.fillRect(x1 - 1, y0 + 2, 2, y1 - y0 - 3, E(EDGE));
  spr.drawPixel(x0 + 2, y0 + 2, E(EDGE)); spr.drawPixel(x1 - 2, y0 + 2, E(EDGE));
  spr.drawPixel(x0 + 2, y1 - 2, E(EDGE)); spr.drawPixel(x1 - 2, y1 - 2, E(EDGE));
  pxText("5H SESSION", 9, 24, 1, C(150, 160, 230));
  if (D.apiOk) snprintf(b, sizeof b, "%d%%", (int)(D.u5 + 0.5f));
  else strlcpy(b, "--%", sizeof b);
  pxText(b, 9, 35, 3, D.apiOk ? lvl(D.u5) : DIM);
  pxText("HP", 9, 65, 1, WHITE_);
  pxBlocks(23, 63, 8, 8, 10, D.apiOk ? 100 - val5() : 0, lvl(D.u5));   // 血條 = 還剩多少
  pxText("WK", 9, 82, 1, WHITE_);
  pxBlocks(23, 82, 8, 8, 7, D.apiOk ? 100 - valW() : 0, lvl(D.uw));
  // 右邊：重設倒數用大一號的像素字
  text("RESET", 106, 70, 1, GRAY);
  resetShort(b, sizeof b);
  pxText(b, 156, 81, strlen(b) > 4 ? 1 : 2, LIGHT, TR_DATUM);
  pctStr(D.uw, b, sizeof b);
  text("WK", 106, 92, 1, GRAY);
  text(b, 156, 92, 1, D.apiOk ? lvl(D.uw) : DIM, TR_DATUM);
}

// ---------------- 4：復古 VU 表 ----------------
void dialVU() {
  char b[12];
  const int x0 = 3, y0 = 18, w = 98, h = 82;
  const uint16_t FACE = C(238, 226, 196), INK = C(48, 36, 28), FRAME = C(70, 52, 40), RIM = C(196, 178, 140);
  const int cx = 52, cy = 110;                              // 轉軸在錶面下面（被下緣蓋住）
  const float R = 60, A = 36;
  float v = springTo(sp5, val5(), 110, 6);                  // 阻尼比約 0.3：VU 表那種甩一下
  auto ang = [&](float p) { return -A + 2 * A * constrain(p, -3.0f, 103.0f) / 100; };
  spr.fillRoundRect(x0, y0, w, h, 6, E(FRAME));
  spr.fillRoundRect(x0 + 3, y0 + 3, w - 6, h - 6, 4, E(FACE));
  // 刻度弧：0~85 黑細線，85~100 紅色粗帶
  aaArc(cx, cy, R, 0.6f, ang(0), ang(85), INK, false);
  aaArc(cx, cy, R + 1.5f, 2.2f, ang(85), ang(100), RED, false);
  for (int p = 0; p <= 100; p += 10) {
    float a = ang(p);
    float r1 = R + ((p % 50) ? 4 : 7);
    aaWedge(polX(cx, R, a), polY(cy, R, a), polX(cx, r1, a), polY(cy, r1, a), 0.5f, 0.5f, p >= 90 ? RED : INK);
  }
  static const int LB[3] = {0, 50, 100};
  for (int i = 0; i < 3; i++) {
    snprintf(b, sizeof b, "%d", LB[i]);
    float a = ang(LB[i]);
    text(b, (int)polX(cx, R + 12, a), (int)polY(cy, R + 12, a) - 2, 1, LB[i] == 100 ? RED : INK, MC_DATUM);
  }
  text("5H %", cx, 71, 2, INK, MC_DATUM);
  // PEAK 燈：超過 85% 亮紅燈
  bool peak = D.apiOk && D.u5 >= 85;
  aaDisc(x0 + 11, y0 + 11, 3.5f, peak ? RED : RIM);
  if (peak) aaDisc(x0 + 10, y0 + 10, 1.2f, C(255, 200, 200));
  text("PEAK", x0 + 18, y0 + 8, 1, peak ? RED : RIM);
  // 指針（細黑線），再蓋下面的遮罩把轉軸藏起來
  float a = ang(v);
  aaWedge(polX(cx, 16, a), polY(cy, 16, a), polX(cx, R + 6, a), polY(cy, R + 6, a), 0.9f, 0.5f, INK);
  spr.fillRect(x0 + 3, y0 + h - 18, w - 6, 15, E(FRAME));
  pctStr(D.u5, b, sizeof b);
  text(b, cx, y0 + h - 10, 2, FACE, MC_DATUM);
  dialSide();
}

// ---------------- 5：極簡大字 ----------------
// 圓角 7 段數字：寬 w、高 h、筆畫 t
void bigSegDigit(int x, int y, int w, int h, int t, int d, uint16_t col) {
  static const uint8_t M[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  uint8_t m = d < 0 ? 0x40 : M[d % 10];                    // d < 0：畫一槓「-」
  uint16_t c = E(col);
  int hh = (h - t) / 2, r = t / 2;
  if (m & 0x01) spr.fillRoundRect(x, y, w, t, r, c);                       // a 上
  if (m & 0x02) spr.fillRoundRect(x + w - t, y, t, hh + t, r, c);          // b 右上
  if (m & 0x04) spr.fillRoundRect(x + w - t, y + hh, t, h - hh, r, c);     // c 右下
  if (m & 0x08) spr.fillRoundRect(x, y + h - t, w, t, r, c);               // d 下
  if (m & 0x10) spr.fillRoundRect(x, y + hh, t, h - hh, r, c);             // e 左下
  if (m & 0x20) spr.fillRoundRect(x, y, t, hh + t, r, c);                  // f 左上
  if (m & 0x40) spr.fillRoundRect(x, y + hh, w, t, r, c);                  // g 中
}
void dialMinimal() {
  char b[16];
  const int W = 26, H = 46, T = 6, G = 6, y = 20;
  int x = 6;
  if (D.apiOk) {
    int n = (int)(D.u5 + 0.5f);
    snprintf(b, sizeof b, "%d", n);
    for (char *p = b; *p; p++) { bigSegDigit(x, y, W, H, T, *p - '0', WHITE_); x += W + G; }
  } else {
    for (int i = 0; i < 2; i++) { bigSegDigit(x, y, W, H, T, -1, DIM); x += W + G; }
  }
  text("%", x - 2, y + H - 16, 2, GRAY);
  // 一條細線：走過的是 5 小時用量
  const int ly = 74;
  spr.drawFastHLine(6, ly, 148, E(TRACK));
  int fw = (int)(148 * val5() / 100 + 0.5f);
  if (fw > 0) spr.fillRect(6, ly - 1, fw, 3, E(D.apiOk ? lvl(D.u5) : DIM));
  text("5H", 6, 81, 1, GRAY);
  resetShort(b, sizeof b);
  char t[24];
  snprintf(t, sizeof t, "RESET %s", b);
  text(t, 154, 81, 1, LIGHT, TR_DATUM);
  text("WEEK", 6, 92, 1, GRAY);
  pctStr(D.uw, b, sizeof b);
  text(b, 154, 92, 1, D.apiOk ? lvl(D.uw) : DIM, TR_DATUM);
  bar(36, 94, 80, 3, D.uw, lvl(D.uw));
}

void pageOverview() {
  header("CLAUDE USAGE");
  switch (S.dial) {
    case 1: dialNeedle(); break;
    case 2: dialRings(); break;
    case 3: dialPixel(); break;
    case 4: dialVU(); break;
    case 5: dialMinimal(); break;
    default: dialClassic(); break;
  }
  overviewFooter();
}
