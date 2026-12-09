// =====================================================================
//  Claude Meter 外殼 v5：斜面桌上型
//  ESP32 DevKit V1 30-pin（Type-C）＋ 1.8" ST7735 藍板 8 pin
//
//  零件（全部免支撐）：
//    body   主殼   正面朝下列印
//    back   背蓋   外側朝下列印（ESP32、擴充埠、按鈕開關都裝在背蓋上）
//    button 按鈕帽 凸緣朝下列印
//
//  組裝方式：背蓋上緣兩個卡扣卡進主殼，底部兩顆 M3 沉頭螺絲由下往上鎖，
//  螺絲頭被後面兩個腳墊蓋住，外面看不到任何螺絲。
//
//  輸出 STL：openscad -D 'part="body"' -o body.stl claude_meter_case_v5.scad
//            part = body / back / button / all / assembly / exploded / section
//
//  座標：X 往右（從正面看）、Y 往後（深度）、Z 往上，桌面是 z = 0，
//        正面最下緣在原點，正面往後仰 tilt 度。
// =====================================================================

part = "assembly";

$fn = 56;
eps = 0.01;

// ---------------- 外形 ----------------
W    = 76;     // 寬
H    = 56;     // 高
D    = 44;     // 底部深度（頂部深度 = D - H*tan(tilt)）
tilt = 15;     // 正面往後仰的角度（螢幕仰角）
R    = 6;      // 前後方向四條長邊的圓角
kf   = 1.4;    // 正面一圈 45° 倒角
kr   = 0.6;    // 背面一圈倒角
wall = 2.2;    // 壁厚（側、頂、底、正面）

Lf   = H / cos(tilt);    // 正面斜面長度
Hin  = H - wall;         // 內部頂面高度

// ---------------- 背蓋 ----------------
bt   = 2.2;    // 背蓋厚
fit  = 0.25;   // 背蓋單邊間隙
rec  = 0.4;    // 背蓋比主殼後緣內縮，留一圈陰影線
cov_y = D - rec;          // 背蓋外表面的 Y
cov_in = cov_y - bt;      // 背蓋內表面的 Y

// ---------------- 螢幕（1.8" ST7735 藍板 8 pin）----------------
tft_pcb   = [56.0, 34.0];   // 板子外形（長邊沿 X）
tft_thick = 4.2;            // 玻璃＋PCB 總厚
view      = [35.04, 28.03]; // 可視區 160×128 px
view_pad  = 0.8;            // 窗口每邊多開
view_off  = 3.5;            // 可視區中心相對 PCB 中心往排針那側（從正面看右邊）的偏移，請用實物量
win_v     = 30.5;           // 窗口中心沿斜面離正面下緣的距離
win_ch    = 1.2;            // 窗口外緣 45° 斜邊
latch_on  = true;           // 螢幕卡勾（上下各兩個）；不想用就改 false、改用泡棉膠
latch_bite = 0.5;           // 卡勾咬住 PCB 的量
latch_t   = 0.9;            // 卡勾臂厚（PETG 可以 1.0）

// ---------------- 狀態燈（GPIO25）----------------
led_on   = true;
led_v    = 7.5;    // 沿斜面離下緣
led_skin = 0.4;    // 正面留一層薄皮讓燈透出來（淺色線材效果最好）；改 0 就是開孔
led_ap   = 2.2;    // 透光孔徑

// ---------------- ESP32（裝在背蓋上，零件面朝前、排針朝背蓋）----------------
esp      = [51.5, 28.3, 1.6];
esp_gap  = 10.0;         // 背蓋內面到 PCB 的距離（排針塑膠 2.5＋針 6＋焊點）
esp_z    = 28.5;         // PCB 中心高度
esp_x    = -(W/2 - wall - 1.0) + esp[0]/2;   // USB 端離左側內壁 1 mm（有些板子的插座會凸出板邊）
usb_plug = [12.4, 6.8];  // Type-C 插頭膠頭（寬、厚）
usb_clr  = 0.3;
usb_y    = cov_in - esp_gap - esp[2] - 1.6;  // 插座中心

// ---------------- 擴充埠（背蓋，1×8 排母）----------------
hdr_n   = 8;
pitch   = 2.54;
hdr_z   = 8.0;
hdr_h   = 8.5;
hdr_fit = 0.15;
hdr_lip = 0.5;
// 從背面看由左到右
hdr_labels = ["3V3","GND","SCL","SDA","26","27","33","34"];

// ---------------- 頂部按鈕 ----------------
btn_y    = 31;     // 按鈕中心的 Y
btn_d    = 8.0;
btn_clr  = 0.3;
btn_fl   = [11.0, 1.0];   // 凸緣直徑、厚
btn_up   = 1.2;           // 露出頂面多高
sw_h     = 5.0;           // 6×6×5 輕觸開關總高
sw_gap   = 0.2;           // 按鈕凸緣和開關頭的間隙
sw_base  = Hin - btn_fl[1] - sw_gap - sw_h;
hold_fl  = 2.4;           // 開關座底板厚

// ---------------- 卡扣（背蓋上緣）----------------
snap_x   = 24;
snap_w   = 6;
snap_L   = 11;     // 臂長
snap_t   = 1.6;    // 臂厚
snap_h   = 0.8;    // 倒鉤高
snap_y   = cov_in - snap_L;   // 臂前端的 Y

// ---------------- 底部螺絲＋腳墊 ----------------
scr_x    = 27.5;     // 螺絲座要避開背蓋下緣的圓角
scr_y    = cov_in - 4;
foot_d   = 10.5;   // 3M 透明腳墊（直徑 10 mm 左右）
foot_rec = 0.4;
feet     = [[-scr_x, 9], [scr_x, 9], [-scr_x, scr_y], [scr_x, scr_y]];
m3_d     = 3.4;
m3_head  = 6.2;
pilot_d  = 2.6;

// ---------------- 外觀細節 ----------------
seam_on  = true;    // 側面／頂／底一圈分模線
seam_y   = D - 5;   // 分模線位置（離背面 5 mm）
seam_w   = 0.6;
seam_d   = 0.4;
btn_seat = [13, 0.5];   // 按鈕外圈沉台：直徑、深度
usb_pocket = 0.6;       // Type-C 孔外圍的淺凹槽深度（0 = 不要）
logo_on  = true;        // 背蓋上方的小字
logo_txt = "claude meter";
vent_ch  = 0.5;         // 散熱槽外緣倒角
btn_dish = 0.4;         // 按鈕頂面內凹深度（指腹貼合）；0 = 平面
pry_on   = true;        // 背面下緣中間一個小缺口，拆背蓋時插指甲或硬幣
bottom_txt = "claude meter  v5";   // 底部刻字；"" = 不要

// ---------------- 散熱 ----------------
vent_bottom = true;   // 底部進氣
vent_back   = true;   // 背蓋出氣

// =====================================================================
module rrect(w, h, r) { offset(r) square([w - 2*r, h - 2*r], center = true); }

// 正面斜面座標：u 沿 X，v 沿斜面往上，w 往機身內
module ff(u = 0, v = 0, w = 0) {
    rotate([-(90 + tilt), 0, 0]) translate([u, -v, w]) children();
}
// 背面座標：背蓋外表面為 z=0，往內為 +z；(x, y) = (世界 X, 世界 Z)
module bf() { translate([0, cov_y, 0]) rotate([90, 0, 0]) children(); }

module profile2d(d = D) { polygon([[0, 0], [d, 0], [d, H], [H*tan(tilt), H]]); }
module along_x(w) { rotate([90, 0, 90]) linear_extrude(w, center = true) children(); }
module along_y(y0, y1) { translate([0, y1, 0]) rotate([90, 0, 0]) linear_extrude(y1 - y0) children(); }

module face_outline(o) {   // 正面外形（斜面座標）往外 offset o
    offset(delta = o) translate([0, -Lf/2]) scale([1, 1/cos(tilt)]) rrect(W, H, R, $fn = 64);   // $fn 和外形不同，避免面重合
}

module outer() {
    intersection() {
        along_y(-1, D) translate([0, H/2]) rrect(W, H, R);
        along_x(W + 2) profile2d();
        // 正面倒角
        ff() hull() {
            translate([0, 0, -eps]) linear_extrude(eps) face_outline(-kf);
            translate([0, 0, 60]) linear_extrude(eps) face_outline(60 - kf);
        }
        // 背面倒角
        hull() {
            translate([0, D + eps, 0]) rotate([90, 0, 0]) linear_extrude(eps) translate([0, H/2]) offset(delta = -kr) rrect(W, H, R, $fn = 64);
            translate([0, D - 200, 0]) rotate([90, 0, 0]) linear_extrude(eps) translate([0, H/2]) offset(delta = 200 - kr) rrect(W, H, R, $fn = 64);
        }
    }
}
module cavity() {
    intersection() {
        along_y(-5, D + 5) translate([0, H/2]) rrect(W - 2*wall, H - 2*wall, R - wall);
        along_x(W) offset(delta = -wall) profile2d(D + 20);
    }
    // 背面開口內緣 0.4 倒角，背蓋比較好放
    hull() {
        translate([0, D - 0.6, 0]) rotate([90, 0, 0]) linear_extrude(eps) translate([0, H/2]) rrect(W - 2*wall, H - 2*wall, R - wall);
        translate([0, D + eps, 0]) rotate([90, 0, 0]) linear_extrude(eps) translate([0, H/2]) offset(delta = 0.6) rrect(W - 2*wall, H - 2*wall, R - wall);
    }
}

// ---------------- 主殼內部結構 ----------------
module tft_guides() {
    gx = tft_pcb[0] + 0.4; gy = tft_pcb[1] + 0.4; t = 1.2; L = 6;
    ff(view_off, win_v, wall - eps) {
        for (sx = [-1, 1], sy = [-1, 1])
            translate([sx*gx/2, sy*gy/2, 0]) scale([sx, sy, 1]) {
                translate([0, -L, 0]) cube([t, L + t, tft_thick]);
                translate([-L, 0, 0]) cube([L + t, t, tft_thick]);
            }
        // 卡勾：臂在 PCB 長邊外側，倒鉤往內咬住 PCB 背面
        if (latch_on) for (sy = [-1, 1], lx = [-14, 14]) scale([1, sy, 1])
            translate([lx, gy/2, 0]) {
                translate([-2.5, 0, 0]) cube([5, latch_t, tft_thick + 0.9]);
                // 倒鉤：下面平（咬 PCB），上面斜（裝螢幕時推開）
                translate([-2.5, 0, tft_thick + 0.1]) rotate([90, 0, 90]) linear_extrude(5)
                    polygon([[eps, 0], [-latch_bite - 0.2, 0], [eps, 0.8]]);
            }
    }
}
module led_sleeve() {
    if (led_on) ff(0, led_v, wall - eps) difference() {
        cylinder(d = 5.8, h = 6);
        translate([0, 0, -1]) cylinder(d = 3.2, h = 8);
    }
}
// 卡扣的擋條（掛在頂板下面，三角斷面）
module snap_ribs() {
    // 擋條前面是 45° 斜面，和倒鉤後面平行、留 0.15 mm
    c = snap_y + snap_h - 0.2 + 0.15;     // 斜面 y + (z - Hin) = c
    for (sx = [-1, 1]) translate([sx*snap_x, 0, 0])
        along_x(snap_w + 2) polygon([[c - 0.6, Hin + 0.6], [c + snap_h, Hin - snap_h], [c + 2*snap_h + 1.2, Hin + 0.6]]);
}

module body() {
    difference() {
        union() {
            difference() { outer(); cavity(); }
            intersection() { outer(); union() { tft_guides(); led_sleeve(); snap_ribs(); } }
        }
        // 螢幕窗口＋45° 斜邊
        ff(0, win_v, -1) hull() {   // 從面外 1 mm 開始切，避免和正面共面
            linear_extrude(eps) rrect(view[0] + 2*view_pad + 2*(win_ch + 1), view[1] + 2*view_pad + 2*(win_ch + 1), 1.0 + win_ch + 1);
            translate([0, 0, win_ch + 1]) linear_extrude(wall) rrect(view[0] + 2*view_pad, view[1] + 2*view_pad, 1.0);
        }
        // 狀態燈透光孔
        if (led_on) ff(0, led_v, led_skin) cylinder(d = led_ap, h = wall + 1);
        // Type-C 孔（左側），外緣 0.6 倒角
        uw = usb_plug[0] + 2*usb_clr; uh = usb_plug[1] + 2*usb_clr;
        translate([-W/2 - 1, usb_y, esp_z]) rotate([0, 90, 0]) linear_extrude(wall + 4) rrect(uw, uh, uh/2 - 0.4);
        // 孔外圍一圈淺凹槽（凹槽邊 45°），孔口再倒 0.5
        if (usb_pocket > 0) hull() {
            translate([-W/2 - 1, usb_y, esp_z]) rotate([0, 90, 0]) linear_extrude(eps) offset(delta = 3.2 + 1 + usb_pocket) rrect(uw, uh, uh/2 - 0.4);
            translate([-W/2 - 1, usb_y, esp_z]) rotate([0, 90, 0]) linear_extrude(1 + usb_pocket) offset(delta = 3.2) rrect(uw, uh, uh/2 - 0.4);
        }
        hull() {
            translate([-W/2 + usb_pocket - 0.5, usb_y, esp_z]) rotate([0, 90, 0]) linear_extrude(eps) offset(delta = 1.0) rrect(uw, uh, uh/2 - 0.4);
            translate([-W/2 + usb_pocket + 0.5, usb_y, esp_z]) rotate([0, 90, 0]) linear_extrude(eps) rrect(uw, uh, uh/2 - 0.4);
        }
        // 頂部按鈕孔＋外緣倒角
        translate([0, btn_y, Hin - 1]) cylinder(d = btn_d + 2*btn_clr, h = wall + 2);
        translate([0, btn_y, H - btn_seat[1]]) cylinder(d = btn_seat[0], h = 1);
        translate([0, btn_y, H - btn_seat[1]]) cylinder(d1 = btn_seat[0], d2 = btn_seat[0] + 2*(btn_seat[1] + 0.6), h = btn_seat[1] + 0.6);
        translate([0, btn_y, H - btn_seat[1] - 0.4]) cylinder(d1 = btn_d + 2*btn_clr, d2 = btn_d + 2*btn_clr + 1.2, h = 0.6);
        // 分模線
        if (seam_on) along_y(seam_y - seam_w/2, seam_y + seam_w/2) difference() {
            square([W + 10, 3*H], center = true);
            translate([0, H/2]) offset(delta = -seam_d) rrect(W, H, R, $fn = 64);
        }
        // 底部進氣槽
        if (vent_bottom) for (i = [-3 : 3])
            translate([i*4, 22, -1]) {
                linear_extrude(wall + 2) rrect(1.8, 14, 0.89);
                hull() { linear_extrude(eps) offset(delta = 1 + vent_ch) rrect(1.8, 14, 0.89); translate([0, 0, 1 + vent_ch]) linear_extrude(eps) rrect(1.8, 14, 0.89); }
            }
        // 拆背蓋用的小缺口（只看得到背面下緣中間一小段）
        if (pry_on) translate([-5, D - 1.4, wall - 0.9]) cube([10, 3, 1.2]);
        // 底部刻字（把機器往後躺就是正的）
        if (len(bottom_txt) > 0) translate([0, 33, -1]) linear_extrude(1 + 0.4) mirror([0, 1, 0])
            text(bottom_txt, size = 2.2, font = "Liberation Sans", halign = "center", valign = "center", spacing = 1.15);
        // 腳墊凹位＋底部螺絲（沉頭）
        for (f = feet) translate([f[0], f[1], -eps]) cylinder(d = foot_d, h = foot_rec);
        for (sx = [-1, 1]) translate([sx*scr_x, scr_y, 0]) {
            translate([0, 0, -1]) cylinder(d = m3_d, h = wall + 2);
            translate([0, 0, foot_rec - eps]) cylinder(d1 = m3_head, d2 = m3_d, h = (m3_head - m3_d)/2);
        }
    }
}

// ---------------- 背蓋 ----------------
cov_w = W - 2*wall - 2*fit;
cov_h = H - 2*wall - 2*fit;
module cov_outline(o = 0) { translate([0, H/2]) offset(delta = o) rrect(cov_w, cov_h, R - wall - fit); }

// 水平孔用的水滴形（尖端朝列印的上方 +z）
module teardrop_y(d, h) {   // 軸沿 +y
    rotate([-90, 0, 0]) linear_extrude(h) hull() {
        circle(d = d);
        translate([0, -d/2*sqrt(2) + 0.01]) square(0.02, center = true);
    }
}

module back() {
    hw = hdr_n*pitch + 2*hdr_fit; hh = pitch + 2*hdr_fit;
    hz = cov_y - btn_y;                     // 開關中心離背蓋外表面
    difference() {
        union() {
            hull() {
                linear_extrude(eps) cov_outline(-0.4);
                translate([0, 0, 0.4]) linear_extrude(bt - 0.4) cov_outline();
            }
            // 擴充埠排母座
            translate([0, hdr_z, 0]) linear_extrude(hdr_h - 1.5) offset(1.2) square([hw, hh], center = true);
            // ESP32 支柱（頂面貼 1 mm 泡棉膠）
            for (px = [-12, 19]) translate([esp_x + px, esp_z, 0])
                linear_extrude(bt + esp_gap - 1) square([5, 10], center = true);
            // ESP32 天線端擋塊（插 USB 時不會被推走）
            translate([esp_x + esp[0]/2 + 0.3, esp_z - 6, 0]) cube([2, 12, bt + esp_gap + esp[2] + 1]);
            // 開關座
            translate([-5.5, sw_base - hold_fl, 0]) cube([11, hold_fl + 2.5, hz + 3.2 + 1.6]);
            // 卡扣臂＋倒鉤
            for (sx = [-1, 1]) translate([sx*snap_x, 0, 0]) {
                ytop = Hin - snap_h - 0.2;
                translate([-snap_w/2, ytop - snap_t, 0]) cube([snap_w, snap_t, bt + snap_L]);
                translate([-snap_w/2, ytop, bt + snap_L]) rotate([90, 0, 90]) linear_extrude(snap_w)
                    polygon([[-eps, 0], [0, 0], [snap_h, -snap_h], [0, -2*snap_h], [-eps, -2*snap_h]]);
            }
            // 底部螺絲座
            for (sx = [-1, 1]) translate([sx*scr_x - 3.5, wall + 0.05, 0]) cube([7, 8, bt + 8]);
        }
        // 開關座：方槽（上方開口）＋開關腳長孔
        translate([-3.2, sw_base, hz - 3.2]) cube([6.4, 10, 6.4]);
        for (sx = [-1, 1]) translate([sx*3.25 - 0.7, sw_base - hold_fl - 1, hz - 3.7]) cube([1.4, hold_fl + 2, 7.4]);
        // 底部螺絲導孔（水平，水滴形）
        for (sx = [-1, 1]) translate([sx*scr_x, wall - 1, bt + 4]) teardrop_y(pilot_d, 8);
        // 排母孔：內側整個開、外側留擋邊
        translate([0, hdr_z, hdr_lip]) linear_extrude(20) square([hw, hh], center = true);
        translate([0, hdr_z, -1]) linear_extrude(5) square([hw - 2*hdr_lip, hh - 2*hdr_lip], center = true);
        // 腳位標示（刻在外側，從背面看是正的）
        for (i = [0 : hdr_n - 1]) {
            x = (hdr_n - 1)*pitch/2 - i*pitch;     // 從背面看的左邊 = +X
            translate([x, hdr_z + pitch/2 + 1.6 + 0.6, -eps]) linear_extrude(0.5) mirror([1, 0, 0]) rotate(90)
                text(hdr_labels[i], size = 1.9, font = "Liberation Sans:style=Bold", valign = "center");
        }
        translate([(hdr_n - 1)*pitch/2 + pitch/2 + 1.2 + 1.0, hdr_z, -eps]) linear_extrude(0.5)
            polygon([[2.4, 1.5], [2.4, -1.5], [0, 0]]);
        // 出氣槽
        if (vent_back) for (i = [-6 : 6]) translate([i*4, 39, -1]) {
            linear_extrude(bt + 2) rrect(1.8, 8, 0.89);
            hull() { linear_extrude(eps) offset(delta = 1 + vent_ch) rrect(1.8, 8, 0.89); translate([0, 0, 1 + vent_ch]) linear_extrude(eps) rrect(1.8, 8, 0.89); }
        }
        // 背蓋上方小字（從背面看是正的）
        if (logo_on) translate([0, 49.2, -eps]) linear_extrude(0.4) mirror([1, 0, 0])
            text(logo_txt, size = 2.6, font = "Liberation Sans", halign = "center", valign = "center", spacing = 1.15);
    }
}

// ---------------- 按鈕帽 ----------------
module button() {
    stem = wall + btn_up;
    cylinder(d = btn_fl[0], h = btn_fl[1]);
    translate([0, 0, btn_fl[1] - eps]) cylinder(d = btn_d, h = stem - 0.6);
    top = btn_fl[1] + stem;
    difference() {
        translate([0, 0, top - 0.6 - eps]) cylinder(d1 = btn_d, d2 = btn_d - 1.2, h = 0.6);
        if (btn_dish > 0) {
            c = btn_d - 1.6;                                   // 內凹直徑
            r = (c*c/4 + btn_dish*btn_dish) / (2*btn_dish);
            translate([0, 0, top - btn_dish + r]) sphere(r = r, $fn = 96);
        }
    }
}

// ---------------- 零件示意（只在預覽出現）----------------
module parts_dummy() {
    color("#3D4B57") ff(view_off - tft_pcb[0]/2, win_v + tft_pcb[1]/2, wall) cube([tft_pcb[0], tft_pcb[1], tft_thick]);
    color("#4F7A63") translate([esp_x - esp[0]/2, cov_in - esp_gap - esp[2], esp_z - esp[1]/2]) cube([esp[0], esp[2], esp[1]]);
    color("#8C9399") translate([esp_x - esp[0]/2 - 0.5, usb_y - 1.6, esp_z - 4.5]) cube([7.5, 3.2, 9]);
    color("#5A6066") translate([-3, btn_y - 3, sw_base]) cube([6, 6, 3.5]);
    color("#2B2F33") translate([-hdr_n*pitch/2, cov_in - hdr_h + 1.5, hdr_z - pitch/2]) cube([hdr_n*pitch, hdr_h, pitch]);
}

// ---------------- 組合 ----------------
c_body   = "#E4E1DA";
c_back   = "#C9CCC8";
c_button = "#7E9C8E";

module assembly(ex = 0) {
    color(c_body) body();
    color(c_back) translate([0, ex, 0]) bf() back();
    color(c_button) translate([0, btn_y, Hin - btn_fl[1] + ex*0.6]) button();
    parts_dummy();
}

// ---------------- 輸出 ----------------
if (part == "body")   rotate([90 + tilt, 0, 0]) body();     // 正面貼平台
if (part == "back")   back();
if (part == "button") button();
if (part == "assembly") assembly();
if (part == "exploded") assembly(30);
if (part == "section") difference() { assembly(); translate([0, -50, -50]) cube([100, 200, 200]); }
if (part == "all") {
    rotate([90 + tilt, 0, 0]) body();
    translate([W + 6, -62, 0]) back();
    translate([W + 6, 12, 0]) button();
}
// 預覽用：世界座標的單一零件
if (part == "w_body") body();
if (part == "w_back") bf() back();
if (part == "w_button") translate([0, btn_y, Hin - btn_fl[1]]) button();
