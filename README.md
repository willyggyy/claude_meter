# Claude Meter

用 ESP32 + 1.8 吋 TFT 做的桌上小螢幕，即時顯示 Claude 的用量（5 小時、每週）、哪個專案正在吃 token、重置倒數，還有一隻像素風小橘狐（可以換成自己的 GIF）。電腦端的 **ClaudeMeter.exe** 負責讀用量，透過 USB 線或 WiFi 送給顯示器。

目前版本：**v1.20**（韌體和 App 同一個版本號）

---

## 快速開始（不用裝 Arduino IDE）

1. **照接線表接好**（見下面），用 USB 線把 ESP32 插到電腦。
2. 到 [Releases](../../releases) 下載 **ClaudeMeter.exe**，雙擊打開。
   第一次開啟如果 Windows 跳出「已保護您的電腦」，按「其他資訊」→「仍要執行」。
3. 在 App 視窗裡找到 **「更新韌體」**：
   - 序列埠選「自動」（會自己找 CP2102 / CH340 的板子）
   - 韌體來源選「內附」（跟 App 同一版）、「GitHub 最新版」，或自己選 .bin（_full 或只有程式的都可以）
   - 按 **⚡ 更新韌體**
4. 燒完顯示器會自己重開機，之後就會開始顯示用量。以後要更新也是按同一顆按鈕。

### 一顆按鈕，App 自己選方法

| 狀況 | App 用的方法 |
|---|---|
| 顯示器連得上（WiFi 或 USB），分割表有 OTA 空間 | **OTA**：只傳程式部分，不用進燒錄模式，WiFi 連著連線都不用插 |
| 新的板子、舊的分割表（例如 Huge APP）、顯示器沒回應，或 OTA 失敗 | **USB 線完整燒錄**（bootloader＋分割表＋程式，用打包在 App 裡的 esptool） |
| 勾「一律用 USB 線完整燒錄」或「全部清除再燒」 | 直接 USB 完整燒錄 |

選 _full.bin 也能走 OTA（App 會從裡面取出程式部分）。顯示器自己的網頁（瀏覽器開 claude-meter.local）因為沒辦法碰 USB，還是只有 OTA 上傳。

### 偵測不到板子？

| 狀況 | 怎麼辦 |
|---|---|
| App 顯示「偵測到 CP210x，但是驅動程式沒裝好（錯誤代碼 28）」 | 按「下載驅動」裝 [CP210x Universal Driver](https://www.silabs.com/developer-tools/usb-to-uart-bridge-vcp-drivers?tab=downloads)，拔掉 USB 再插回去，按「重新偵測」 |
| 完全沒有偵測到序列埠 | 先換一條 USB 線（很多線只能充電不能傳資料）；還是不行就裝驅動。板子上的 USB 晶片寫 CH340 的話裝 [CH340 驅動](https://www.wch-ic.com/downloads/CH341SER_EXE.html) |
| 「連不上 ESP32 的燒錄模式」 | 按住板子上的 **BOOT** 鍵，再按一次「開始燒錄」，看到進度開始跑再放開 |
| 「打不開序列埠」 | 關掉 Arduino IDE 的序列埠監控視窗（或其他占用 COM 埠的程式）再試 |

燒錄**預設會保留** WiFi、亮度等設定和自訂 GIF；只有勾「全部清除再燒」才會整顆清掉（燒完怪怪的才需要）。

---

## 硬體

| 項目 | 內容 |
|---|---|
| 主板 | ESP32 DevKit V1（30-pin），USB 晶片 CP2102 |
| 螢幕 | 1.8 吋 128×160 TFT，ST7735 |
| 按鈕 | 6×6×5 mm 輕觸開關（GPIO32 ↔ GND，不用電阻） |
| 狀態 LED（選配） | GPIO25 → 220Ω → LED → GND |

| TFT 腳位 | ESP32 |
|---|---|
| VCC | 3.3V |
| GND | GND |
| SCL / SCK | GPIO18 |
| SDA / MOSI | GPIO23 |
| CS | GPIO5 |
| DC / A0 | GPIO2 |
| RES / RST | GPIO4 |
| BL / LED | GPIO19（PWM 調亮度） |

腳位已經編進韌體裡，照表接就能用。

## 第 5 頁：電腦效能

按鈕換到第 5 頁會看到這台電腦的 CPU、RAM、GPU 使用率和溫度（每 2 秒更新），最下面是 CPU 最近 1.5 分鐘的走勢。
App 開著就會自動送，不用另外安裝任何東西；不想要可以在 App 設定「第 5 頁：電腦效能」按「關」，按鈕就只在前 4 頁換。

| 項目 | 怎麼讀的 | 讀不到時 |
|---|---|---|
| CPU / RAM 使用率 | Windows 內建 API（跟工作管理員一樣） | — |
| GPU 使用率 | Windows 效能計數器 `GPU Engine`（Intel / AMD / NVIDIA 都有） | 顯示 n/a |
| GPU 溫度、顯示記憶體 | NVIDIA 顯卡：驅動內附的 nvml.dll | Intel 內顯、AMD 沒有溫度 → 只顯示使用率 |
| CPU 溫度 | Windows「溫度區」計數器（ACPI，筆電大多有） | 桌機常常沒有或是固定值 → 用 LibreHardwareMonitor |

**想要準確的 CPU 溫度**：下載 [LibreHardwareMonitor](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor)，用系統管理員身分開，選單 Options → **Remote Web Server** 打勾（port 8085）。App 會自動發現並改用它的 CPU Package／GPU Core 溫度，關掉就回到內建的方式。

自己測電腦讀到什麼：在 pc 資料夾執行 `python pcstats.py`。溫度顏色：70°C 以下綠、85°C 以下黃、更高紅。

> 筆電有 NVIDIA 獨顯時，每 2 秒問一次 nvml 可能讓獨顯不容易進入省電。很在意續航可以在 App 把電腦效能關掉。

---

## 開發者

### 檔案

```
claude_meter.ino        空的（程式在 meter.cpp）
meter.cpp               韌體主程式
web_page.h              設定網頁（跟 pc/settings_page.html 內容相同）
pc_stats.h              第 5 頁：電腦效能（解析 S 那一行、畫面）
fox_sprites.h / fonts_gen.h   內建小橘狐、字型
firmware_config/User_Setup.h  TFT_eSPI 的腳位設定（自己編譯才需要）
pc/
  claude_meter_app.pyw  App：系統匣、設定視窗、本機伺服器、更新韌體（OTA／USB 自動選）
  claude_meter.py       背景程式：讀用量、USB / WiFi 連線
  pcstats.py            讀 CPU / RAM / GPU 使用率和溫度（ctypes，不用 psutil）
  flasher.py            更新韌體：先試 OTA，不行用 esptool USB 完整燒錄；找序列埠、檢查驅動、組合完整韌體、下載 Releases
  settings_page.html    App 裡的設定頁
  build_app.bat         打包 ClaudeMeter.exe（esptool 和內附韌體一起打包進去）
tests/                  用假的 ESP32 測燒錄流程
.github/workflows/build.yml   自動編譯韌體＋exe，推 tag 自動發布 Release
```

### 韌體檔案的種類

| 檔名 | 用途 |
|---|---|
| `claude_meter_vX.bin` | 只有程式，給 **OTA 更新**（顯示器網頁的「韌體更新」；App 的「更新韌體」兩種都收） |
| `claude_meter_vX_full.bin` | 完整韌體（bootloader @0x1000＋分割表 @0x8000＋程式 @0x10000，從位址 0 開始的合併檔），給 **USB 完整燒錄**。也可以用其他工具燒：`esptool --chip esp32 write-flash 0x0 claude_meter_vX_full.bin`（這樣會連設定一起清掉） |

分割表固定用 **Default 4MB with spiffs**（1.2 MB APP ×2 有 OTA、1.5 MB 給自訂 GIF）。

App 用 USB 完整燒錄時寫入 bootloader、分割表、程式，並把 otadata 清成 0xFF（開機從第一個程式分割區啟動，就算之前 OTA 過也一樣），NVS（設定）不動。

### 自己編譯韌體

- Arduino IDE 2，開發板套件 **esp32 by Espressif 2.0.17**（3.x 會有 `VSPI_HOST` 錯誤），開發板 ESP32 Dev Module，Partition Scheme「Default 4MB with spiffs」
- 函式庫 TFT_eSPI，用 `firmware_config/User_Setup.h` 取代函式庫裡的 `User_Setup.h`
- 或在 App 的 **開發者選項** 按「🔧 編譯並更新韌體」（用 Arduino IDE 內建的編譯器，輸出 `.bin`、`_full.bin` 和原始碼 zip 到 `firmware\`）

### 打包 App

雙擊 `pc\build_app.bat`（需要 Python 3.10 以上）。它會：

1. 安裝 pyinstaller、pystray、pillow、pyserial、pywebview、**esptool 5.7.0**
2. 把 `firmware\` 裡最新的 `_full.bin`（或 Arduino IDE 匯出的 build 資料夾）放進 exe 當「內附韌體」，版本跟 App 不一樣會提醒
3. 打包成單一 `ClaudeMeter.exe`，並跑 `ClaudeMeter.exe --selftest` 確認 exe 裡的 esptool 可以用

### 發布新版本

1. 改 `meter.cpp` 的 `FW_VERSION` 和 `pc/claude_meter_app.pyw` 的 `VERSION`（兩個要一樣；CI 會檢查）
2. 推到 main，Actions 會編譯韌體、跑燒錄測試、打包 exe（Artifacts 可以下載）
3. 推 tag（例如 `git tag v1.18 && git push origin v1.18`），自動建立 Release，附上 `ClaudeMeter.exe`、`claude_meter_vX.bin`、`claude_meter_vX_full.bin`

> App 的「GitHub 最新版」用的是不登入的 GitHub API，所以**存放庫要公開**別人才下載得到。存放庫是私人的時候，用「內附」或「選擇檔案」。要改成別的存放庫：在 `pc\app_settings.json` 加 `"fw_repo": "帳號/存放庫"`。

### 測試

```
python tests/test_flasher.py build/claude_meter.ino.bin build/claude_meter.ino.bootloader.bin build/claude_meter.ino.partitions.bin
```

`tests/fake_esp32.py` 模擬 ESP32 的 ROM 和燒錄 stub（走 TCP），檢查寫入的內容、otadata、NVS 保留和全部清除。
