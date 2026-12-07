# 錶盤模擬器

在電腦上編譯 `dials.h`（跟韌體同一份程式），不用燒錄就能看到第 1 頁每個錶盤主題長怎樣、指針怎麼動。
改 `dials.h` 的版面或顏色時，先在這裡看效果再燒進 ESP32。

```
pip install pillow
python tools/dial_sim/render.py --tft "C:/Users/你/Documents/Arduino/libraries/TFT_eSPI"
```

- 需要 `g++`（Windows 裝 MSYS2 或 MinGW-w64；Linux / macOS 內建）
- `--tft` 指到 Arduino 函式庫裡的 TFT_eSPI 資料夾：字型檔用它的，畫出來的字跟螢幕上一模一樣（字型不放進存放庫）
- 輸出在 `tools/dial_sim/preview/`：
  - `dial_themes.png`：6 個主題（用量 73%／每週 41%）
  - `dial_themes_92.png`：用量很高的樣子（紅色、PEAK 燈）
  - `dial_sweep.gif`：換主題後指針從 0 掃上來（彈簧阻尼）
- `--u5 92 --uw 88` 可以換用量；`u5` 給負數 = 沒有用量資料

`sim.cpp` 裡有一個假的 `TFT_eSprite`（只做 `dials.h` 用到的畫圖功能）和跟 `meter.cpp` 一樣的顏色、`text()`、`bar()`。
小橘狐畫在右上角，位置算法跟韌體一樣。
