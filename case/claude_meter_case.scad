// =====================================================================
//  Claude Meter 外殼 v4（重畫版，含外接配件擴充埠）
//  迷你 CRT 電視造型｜ESP32 DevKit V1 30-pin + 1.8" ST7735 藍板 8 pin
//
//  零件（全部免支撐）：
//    body   前殼      正面朝下列印
//    back   背板      外側朝下列印（ESP32 和 8 pin 擴充埠都裝在背板上）
//    button 按鈕帽    凸緣朝下列印
//    sled   開關滑座  平放列印
//
//  輸出 STL：openscad -D 'part="body"' -o body.stl claude_meter_case.scad
//            （part = body / back / button / sled / all / assembly）
//
//  座標（重要）：Z = 深度，0 是正面、往後增加；Y 往上；
//  從「正面」看時 +X 在你的左手邊（USB 孔那一側）。
// =====================================================================

part = "assembly";   // body | back | button | sled | all | assembly

$fn = 48;
eps = 0.01;

// ---------------- 外形 ----------------
W0 = 72.4;   // 正面寬
H0 = 54.4;   // 正面高
D  = 34.0;   // 深度（直接焊線版；舊版用杜邦線是 44）
taper = 2.0; // 前大後小，每邊縮 2 mm
R  = 6.0;    // 外圓角
cham = 2.0;  // 正面倒角
wall = 2.2;  // 側壁
front_t = 2.0;  // 前面板厚
back_t  = 2.0;  // 背板厚
fit = 0.25;     // 背板單邊間隙

// 正面在 z 處的外尺寸
function Wz(z) = W0 - 2*taper*z/D;
function Hz(z) = H0 - 2*taper*z/D;

// ---------------- 螢幕（1.8" ST7735 藍板 8 pin）----------------
tft_pcb   = [56.0, 34.0];   // 板子外形（長邊沿 X）
tft_thick = 4.2;            // 玻璃＋PCB 總厚（定位框高度）
view      = [35.04, 28.03]; // 可視區 160×128 px
view_pad  = 0.8;            // 窗口每邊多開
view_off  = 3.5;            // 可視區中心相對 PCB 中心、往排針那側的偏移（請用實物量！）
win_c     = [0, 0];         // 螢幕窗口在正面的中心
// 排針在從正面看的「右手邊」= -X，所以 PCB 中心往 +X 偏
tft_c     = [win_c[0] + view_off, win_c[1]];

// ---------------- ESP32 DevKit V1（裝在背板上）----------------
esp      = [51.5, 28.3, 1.6];
esp_c    = [4.4, -1.0];     // PCB 中心（X, Y）；+X 端是 Type-C。接頭要能從後方開口塞進去，別再往 +X 移
esp_gap  = 10.0;         // 背板內面到 PCB（排針面）的距離：排針塑膠 2.5＋針 6＋焊點。把排針剪短或拆掉可以再縮
pillar_x = [-12, 19];    // 兩根支柱的 X（只碰 PCB 中間沒有零件的那條）
pillar_sz = [5, 12];

// ---------------- 擴充埠（背板，1×8 一般 2.54 mm 排母，內側腳直接焊線）----------------
hdr_n     = 8;
pitch     = 2.54;
hdr_c     = [0, -19.0];   // 背板上（從背面看）的中心
hdr_h     = 8.5;          // 排母塑膠高度
hdr_fit   = 0.15;         // 排母孔單邊間隙（太鬆就改小）
hdr_lip   = 0.5;          // 外側擋邊
// 從背面看由左到右：
hdr_labels = ["3V3","GND","SCL","SDA","26","27","33","34"];

// ---------------- 頂部按鈕 ----------------
btn_z    = 21;     // 離正面
btn_d    = 7.0;    // 按鈕帽桿徑
btn_clr  = 0.4;
btn_flange = [10.0, 1.0];  // 凸緣直徑、厚
btn_protrude = 1.4;
sw_h     = 5.0;    // 6×6×5 輕觸開關總高
sled_w   = 14;
sled_t   = 2.0;
sled_z   = [12, D - back_t - 0.3];

// ---------------- 其他開孔 ----------------
usb_plug  = [12.4, 6.8];     // Type-C 插頭外殼（膠頭）寬、厚；你的線比較胖就改大
usb_clr   = 0.3;             // 單邊間隙
usb_r     = 2.6;             // 孔的圓角
led_on    = true;            // 正面右下 3 mm LED 孔
led_pos   = [-28, -20.5];
led_d     = 3.2;

// ---------------- 螺絲（M3 沉頭自攻 ×4）----------------
post_xy  = [28.0, 19.0];
post_r   = 3.3;
post_len = 12;
pilot_d  = 2.6;
m3_d     = 3.4;
m3_head  = 6.4;

// ---------------- 腳（仰角）----------------
foot_x   = 23;     // 腳的位置（離中心）
foot_w   = 8;      // 腳和機身接觸的寬度
foot_splay = 3;    // 腳尖往外張開多少
foot_drop  = 8;    // 前腳比機身底部低多少
tilt     = 13;     // 放桌上往上仰的角度

// ---------------- 外觀細節 ----------------
grille_on = true;  // 正面左側喇叭格柵
knobs_on  = true;  // 正面右側兩個旋鈕刻線
side_ribs = true;  // 側邊散熱紋
deco_d    = 0.6;   // 刻線深度

// =====================================================================
module rrect(w, h, r) { offset(r) square([w - 2*r, h - 2*r], center = true); }
module slab(w, h, r, z) { translate([0,0,z]) linear_extrude(eps) rrect(w, h, r); }

// 外形實體
module outer() {
    hull() {
        slab(W0 - 2*cham, H0 - 2*cham, R - cham, 0);
        slab(Wz(cham), Hz(cham), R, cham);
        slab(Wz(D), Hz(D), R, D - eps);
    }
}
// 內腔
module cavity() {
    hull() {
        slab(Wz(front_t) - 2*wall, Hz(front_t) - 2*wall, R - wall, front_t);
        slab(Wz(D+1) - 2*wall, Hz(D+1) - 2*wall, R - wall, D + 1);
    }
}
function inner_y_top(z) = Hz(z)/2 - wall;

// 螺絲柱：角落實心、前端 45° 收斜（正面朝下列印免支撐）
module posts() {
    for (sx = [-1, 1], sy = [-1, 1])
        intersection() {
            outer();
            difference() {
                hull() {
                    translate([sx*post_xy[0], sy*post_xy[1], D - back_t - post_len])
                        cylinder(r = post_r, h = post_len);
                    translate([sx*(post_xy[0] + 8), sy*(post_xy[1] + 8), D - back_t - post_len - 22])
                        cube([1, 1, 1], center = true);
                    translate([sx*(post_xy[0] + 8), sy*(post_xy[1] + 8), D - back_t - 0.5])
                        cube([1, 1, 1], center = true);
                }
                translate([sx*post_xy[0], sy*post_xy[1], D - back_t - post_len - 1])
                    cylinder(d = pilot_d, h = post_len + 2);
            }
        }
}

// 開關滑座導軌（掛在頂板下，前端 45° 收斜；滑槽沿 Z，從後面推進去）
cap_y      = inner_y_top(btn_z + btn_flange[0]/2) - btn_flange[1];  // 按鈕帽凸緣底面（頂板往後微斜，取凸緣後緣）
sled_top_y = cap_y - sw_h;                                         // 滑座上表面
module rails() {
    s_in = sled_w/2 + 0.3;
    y0 = sled_top_y - sled_t - 1.6;      // 導軌底
    hgt = H0/2 - y0;
    for (sx = [-1, 1]) scale([sx, 1, 1])
        intersection() {
            outer();
            difference() {
                hull() {
                    translate([s_in - 1.2, y0, sled_z[0] - 1]) cube([3.8, hgt, D - back_t - sled_z[0] + 1]);
                    translate([s_in - 1.2, H0/2, sled_z[0] - 1 - hgt]) cube([3.8, eps, eps]);
                }
                translate([s_in - 1.2 - 1, sled_top_y - sled_t - 0.15, 0]) cube([1 + 1.2 + 1.0, sled_t + 0.3, D + 1]);
            }
        }
}

// TFT 四角定位框
module tft_guides() {
    gx = tft_pcb[0] + 0.4; gy = tft_pcb[1] + 0.4; t = 1.2; L = 7;
    translate([tft_c[0], tft_c[1], front_t - eps])
        for (sx = [-1, 1], sy = [-1, 1])
            translate([sx*gx/2, sy*gy/2, 0]) scale([sx, sy, 1]) {
                translate([0, -L, 0]) cube([t, L + t, tft_thick]);
                translate([-L, 0, 0]) cube([L + t, t, tft_thick]);
            }
}

// 復古斜腳：前腳長、後腳短（放桌上往上仰 tilt 度），腳尖往外張
// 後腳前緣做成 ≥45° 斜面，正面朝下列印不用支撐
yb = function(z) -Hz(z)/2;
y_ff = -H0/2 - foot_drop;                       // 前腳尖底
z_ft = 2.5; z_bt = D - 5;                       // 前／後腳尖的 Z
y_bf = y_ff + (z_bt - z_ft) * tan(tilt);        // 後腳尖底
module leg(sx, back) {
    tip_r = 2.2;
    tx = sx*(foot_x + foot_splay);
    if (!back) hull() {
        translate([sx*foot_x - foot_w/2, yb(0) + 2, 0]) cube([foot_w, 1, 9]);
        translate([tx, y_ff + tip_r, 0]) cylinder(r = tip_r, h = 5);
    } else {
        zb0 = D - 11; zb1 = D - 2.5;
        yblk = yb(zb0) - 0.05;                    // 後腳上端和機身底面同高
        zt0 = zb0 + (yblk - y_bf) + 0.8;          // 前緣斜面 > 45°
        hull() {
            translate([sx*foot_x - foot_w/2, yblk, zb0]) cube([foot_w, 2, zb1 - zb0]);
            translate([tx, y_bf + tip_r, zt0]) cylinder(r = tip_r, h = zb1 - zt0);
        }
    }
}
module feet() { for (sx = [-1, 1], bk = [false, true]) leg(sx, bk); }

// 水滴形孔（水平軸的孔，正面朝下列印時頂端 45° 免支撐）
module teardrop_y(d, h) {   // 軸沿 Y
    rotate([-90, 0, 0]) linear_extrude(h)
        hull() { circle(d = d); rotate(180) translate([0, d/2*sqrt(2) - 0.01]) square(0.02, center = true); }
}

module body() {
    difference() {
        union() {
            difference() { union() { outer(); feet(); } cavity(); }
            intersection() { outer(); union() { tft_guides(); rails(); } }
            posts();
        }
        // 螢幕窗口（往外 45° 斜邊）
        translate([win_c[0], win_c[1], -eps]) hull() {
            linear_extrude(eps) rrect(view[0] + 2*view_pad + 2*1.2, view[1] + 2*view_pad + 2*1.2, 1.6);
            translate([0, 0, 1.2]) linear_extrude(front_t) rrect(view[0] + 2*view_pad, view[1] + 2*view_pad, 0.5);
        }
        // 螢幕外圈飾線（0.8 mm 寬、0.6 mm 深）
        translate([win_c[0], win_c[1], -eps]) linear_extrude(0.6)
            difference() {
                rrect(view[0] + 2*view_pad + 2*1.2 + 2*3.0 + 1.6, view[1] + 2*view_pad + 2*1.2 + 2*3.0 + 1.6, 3.2);
                rrect(view[0] + 2*view_pad + 2*1.2 + 2*3.0,       view[1] + 2*view_pad + 2*1.2 + 2*3.0,       2.4);
            }
        // 頂部按鈕孔
        translate([0, inner_y_top(btn_z) - 1, btn_z]) teardrop_y(btn_d + btn_clr, 10);
        // USB 孔（+X 側）
        // Type-C 孔（+X 側）：貼合插頭膠頭的圓角長孔，外緣 0.6 mm 斜角
        usb_z = D - back_t - esp_gap - esp[2] - 1.6;
        uw = usb_plug[0] + 2*usb_clr; uh = usb_plug[1] + 2*usb_clr;
        translate([Wz(usb_z)/2 - wall - 3, esp_c[1], usb_z]) rotate([0, 90, 0]) rotate(90)
            linear_extrude(10) rrect(uw, uh, usb_r);
        translate([Wz(usb_z)/2 - 0.6, esp_c[1], usb_z]) rotate([0, 90, 0]) rotate(90)
            linear_extrude(2, scale = 1) offset(delta = 0.6) rrect(uw, uh, usb_r);
        // 正面左側（+X）喇叭格柵
        if (grille_on) for (i = [-3 : 3])
            translate([28.4, i*2.4 - 0.5, -eps]) linear_extrude(deco_d) rrect(7.2, 1.0, 0.45);
        // 正面右側（-X）兩個旋鈕刻線
        if (knobs_on) for (ky = [8, -3])
            translate([-28.4, ky, -eps]) linear_extrude(deco_d) difference() { circle(d = 6.6); circle(d = 5.0); }
        if (knobs_on) for (ky = [8, -3])
            translate([-28.4, ky, -eps]) linear_extrude(deco_d) rotate(ky > 0 ? 50 : -30) translate([0, 1.2]) square([0.7, 2.0], center = true);
        // LED 外圈
        if (led_on) translate([led_pos[0], led_pos[1], -eps]) linear_extrude(deco_d) difference() { circle(d = led_d + 3.0); circle(d = led_d + 1.6); }
        // 側邊散熱紋（沿深度方向，列印時是直線，不用支撐）
        if (side_ribs) for (sx = [-1, 1], gy = [10.5, 13.5, 16.5]) hull() {
            for (z = [9, D - 7]) translate([sx*(Wz(z)/2 - deco_d/2), gy, z]) cube([deco_d*2, 1.0, eps], center = true);
        }
        // LED 孔
        if (led_on) translate([led_pos[0], led_pos[1], -1]) cylinder(d = led_d, h = front_t + 2);
    }
}

// ---------------- 背板 ----------------
plate_w = Wz(D) - 2*wall - 2*fit;
plate_h = Hz(D) - 2*wall - 2*fit;
// 背板座標：外側在 z=0、往內（往正面）為 +z；從背面看 X 方向和整機相反
module back() {
    hw = hdr_n*pitch + 2*hdr_fit; hh = pitch + 2*hdr_fit;
    difference() {
        union() {
            linear_extrude(back_t) rrect(plate_w, plate_h, R - wall - fit);
            // 排母座
            translate([hdr_c[0], hdr_c[1], 0]) linear_extrude(hdr_h - 1.5)
                offset(1.2) square([hw, hh], center = true);
            // ESP32 支柱（頂面貼泡棉雙面膠）
            for (px = pillar_x)
                translate([esp_c[0] + px - pillar_sz[0]/2, esp_c[1] - pillar_sz[1]/2, 0])
                    cube([pillar_sz[0], pillar_sz[1], esp_gap - 1.0]);
            // ESP32 左右擋塊（防止插 USB 時滑動）
            for (sy = [-1, 1])
                translate([esp_c[0] - esp[0]/2 - 0.3 - 2, esp_c[1] + sy*12.3 - 1.5, 0]) cube([2, 3, esp_gap + esp[2] + 1]);
        }
        // 排母孔：內側整個開、外側留擋邊
        translate([hdr_c[0], hdr_c[1], hdr_lip]) linear_extrude(20) square([hw, hh], center = true);
        translate([hdr_c[0], hdr_c[1], -1]) linear_extrude(5)
            square([hw - 2*hdr_lip, hh - 2*hdr_lip], center = true);
        // 腳位標示（刻在外側，從背面看正的）
        for (i = [0 : hdr_n - 1]) {
            x = hdr_c[0] - (hdr_n - 1)*pitch/2 + i*pitch;
            translate([x, hdr_c[1] + pitch/2 + 1.6 + 0.8, -eps])
                linear_extrude(0.6) rotate(90)
                    text(hdr_labels[i], size = 2.0, font = "Liberation Sans:style=Bold", valign = "center");
        }
        // pin 1 三角記號
        translate([hdr_c[0] - (hdr_n - 1)*pitch/2 - pitch/2 - 2.6 - 1.2, hdr_c[1], -eps]) 
            linear_extrude(0.6) polygon([[0, 1.6], [0, -1.6], [2.4, 0]]);
        // 散熱槽
        for (y = [12.5, 15.5, 18.5])
            translate([0, y, -1]) linear_extrude(back_t + 2) offset(0.8) square([30, 0.01], center = true);
        // 沉頭螺絲孔
        for (sx = [-1, 1], sy = [-1, 1])
            translate([sx*post_xy[0], sy*post_xy[1], 0]) {
                translate([0, 0, -1]) cylinder(d = m3_d, h = back_t + 2);
                translate([0, 0, -eps]) cylinder(d1 = m3_head, d2 = m3_d, h = (m3_head - m3_d)/2);
            }
    }
}

// ---------------- 按鈕帽 ----------------
module button() {
    stem = wall + btn_protrude;
    cylinder(d = btn_flange[0], h = btn_flange[1]);
    translate([0, 0, btn_flange[1] - eps]) cylinder(d = btn_d, h = stem - 0.6);
    translate([0, 0, btn_flange[1] + stem - 0.6 - eps]) cylinder(d1 = btn_d, d2 = btn_d - 1.2, h = 0.6);
}

// ---------------- 開關滑座 ----------------
module sled() {
    L = sled_z[1] - sled_z[0];
    sw_at = btn_z - sled_z[0];
    difference() {
        translate([-sled_w/2, 0, 0]) cube([sled_w, L, sled_t]);
        // 6×6 開關座（下沉 0.8）
        translate([-3.15, sw_at - 3.15, sled_t - 0.8]) cube([6.3, 6.3, 1]);
        // 開關腳穿孔
        for (sx = [-1, 1]) translate([sx*3.25 - 0.8, sw_at - 3.6, -1]) cube([1.6, 7.2, sled_t + 2]);
    }
}

// ---------------- 組合預覽 ----------------
show_parts = true;
module assembly() {
    color("Ivory") body();
    color("Tan") translate([0, 0, D]) mirror([0, 0, 1]) back();
    color("Peru") translate([0, cap_y, btn_z]) rotate([-90, 0, 0]) button();
    color("SandyBrown") translate([0, sled_top_y - sled_t, sled_z[0]]) mirror([0, 1, 0]) rotate([90, 0, 0]) sled();
    if (show_parts) {
        color("RoyalBlue") translate([tft_c[0] - tft_pcb[0]/2, tft_c[1] - tft_pcb[1]/2, front_t]) cube([tft_pcb[0], tft_pcb[1], tft_thick]);
        color("SeaGreen") translate([esp_c[0] - esp[0]/2, esp_c[1] - esp[1]/2, D - back_t - esp_gap - esp[2]]) cube(esp);
        color("DimGray") translate([esp_c[0] - esp[0]/2 + 0.5, esp_c[1] - 9, D - back_t - esp_gap - esp[2] - 3.2]) cube([25.5, 18, 3.2]);
        color("Black") translate([hdr_c[0] - hdr_n*pitch/2, hdr_c[1] - pitch/2, D - hdr_h - hdr_lip]) cube([hdr_n*pitch, pitch, hdr_h]);
    }
}

// ---------------- 列印擺放 ----------------
if (part == "body")   body();
if (part == "back")   back();
if (part == "button") button();
if (part == "sled")   sled();
if (part == "assembly") assembly();
if (part == "all") {
    body();
    translate([W0 + 8, 0, 0]) back();
    translate([-W0/2 - 14, 30, 0]) button();
    translate([-W0/2 - 24, -20, 0]) sled();
}
