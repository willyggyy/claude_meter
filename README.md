# Claude Meter

用 ESP32 + 1.8 吋 TFT 做的桌上小螢幕，即時顯示 Claude 的用量（5 小時、每週）、哪個專案正在吃 token、重置倒數，還有一隻像素風小橘狐（可以換成自己的 GIF）。電腦端的 **ClaudeMeter.exe** 負責讀用量，透過 USB 線或 WiFi 送給顯示器。

目前版本：**v1.21**（韌體和 App 同一個版本號）

---

## 快速開始（不用裝 Arduino IDE）

1. **照接線表接好**（見下面），用 USB 線把 ESP32 插到電腦。
2. 到 [Releases](../../releases) 下載 **ClaudeMeter.exe**，雙擊打開。放在哪裡都可以（下載、桌面、隨身碟），不用安裝也不用解壓縮；設定、快取和記錄都存在 `%APPDATA%\ClaudeMeter`，exe 搬家或換新版都不會掉設定。
   第一次開啟如果 Windows 跳出「已保護您的電腦」，按「其他資訊」→「仍要執行」。
3. 在 App 視窗裡找到 **「更新韌體」**：
   - 序列埠選「自動」（會自己找 CP2102 / CH340 的板子）
   - 韌體來源選「內附」（跟 App 同一版）、「GitHub 最新版」，或自己選 .bin（_full 或只有程式的都可以）
   - 按 **⚡ 更新韌體**
4. 燒完顯示器會自己重開機，之後就會開始顯示用量。以後要更新也是按同一顆按鈕。

### 以後怎麼更新

打開 App →「📶 連線與更新」→ **🔄 App 更新**：有新版就按「⬇️ 更新 App」，App 會從 GitHub Releases 下載新的 `ClaudeMeter.exe`、自己換掉再重開（設定和記錄都留著）。新的 exe 裡面附了同一版的韌體，接著在下面的 **⚡ 更新韌體** 按一下，顯示器也就是新版了。App 開著時每 12 小時會自己查一次，右下角小狐狸右鍵也有「檢查 App 新版」。

不用再裝 Python、也不用點 `build_app.bat`（那是改程式的人自己打包用的）。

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

## 用手機看用量、改設定

顯示器連上 WiFi 之後，手機連**同一個 WiFi**就能打開設定網頁：

1. 電腦上打開 App 的設定視窗，最上面「Claude 用量」卡片按 **📱 用手機打開**，用手機相機掃 QR code
2. 或手機瀏覽器直接打 `http://claude-meter.local`（部分 Android 不支援 `.local`，就用狀態表裡的 IP）
3. 加到主畫面（iPhone：Safari 分享 → 加入主畫面），之後就像一個 App

最上面是用量圓環（5 小時、每週）和「幾點重設」倒數，下面是全部的設定。右上角 **EN / 中文** 切換語言，會記住你的選擇（第一次打開跟著手機的語言）。

## 第 6 頁：電腦效能

按鈕換到第 6 頁會看到這台電腦的 CPU、RAM、GPU 使用率和溫度（每 2 秒更新），最下面是 CPU 最近 1.5 分鐘的走勢。
App 開著就會自動送，不用另外安裝任何東西；不想要可以在 App 設定「第 6 頁：電腦效能」按「關」，按鈕就會跳過這一頁。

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

## 筆電關機時也要更新：找一台一直開著的小電腦當「中繼」

顯示器本身不會登入你的 Claude 帳號，用量一定要由「有登入官方 Claude Code 的電腦」去問，再用 USB / WiFi 送過來。
筆電睡覺時，可以改由一台一直開著的小電腦（樹莓派、舊筆電、家裡的桌機都行）幫忙：

1. 顯示器開機選單選 **WiFi**，連上家裡的 WiFi
2. 小電腦（Linux / 樹莓派）裝官方 Claude Code 並登入：`curl -fsSL https://claude.ai/install.sh | bash`，然後執行 `claude` → `/login`
3. 把 `pc/claude_meter.py` 和 `pc/relay_setup.sh` 複製到小電腦同一個資料夾，執行 `bash relay_setup.sh`
4. 完成：開機自動執行，掛掉會自己重開；看狀態用 `journalctl --user -u claude-meter -f`

Windows 桌機的話，直接在那台開 ClaudeMeter.exe 就好。筆電和小電腦可以同時開，顯示器會收最新的那筆。

**為什麼不讓 ESP32 自己登入？** 技術上做得到（ESP32 跑 HTTPS 和 OAuth 都沒問題），但 Anthropic 的規定是 Claude 帳號的登入憑證只能給官方 App 使用，
第三方裝置不可以保存或代用（[Claude Code 法律與合規：Authentication and credential use](https://code.claude.com/docs/en/legal-and-compliance)），
違反的話帳號有被停用的風險；而且 Claude Code 的 refresh token 用一次就換新，顯示器拿去續期會讓電腦上的 Claude Code 被登出。所以改用「官方 Claude Code ＋ 中繼小電腦」這條路。

---

## 排行榜：跟室友的顯示器連動

同一個網路（同一個 WiFi、路由器或手機熱點）裡的 ClaudeMeter 可以互相比用量：

1. 每個人在自己的 App 打開「🏆 排行榜」卡片，取個暱稱，按「開」。
2. 顯示器多一頁 **LEADERBOARD**（第 5 頁），左上是你的名次，下面最多 5 列：名次、暱稱、長條、數字（綠點 = 正在用）。
3. 排名依據可以選 5 小時用量、每週用量或今天的 token（App 卡片裡改）。

- 預設關閉。打開後每 5 秒用 UDP 47820 廣播：暱稱、5 小時 %、每週 %、今天的 token、是不是正在用；**不送**專案名稱、對話或登入資料。
- **群組密語**：填一樣密語的人才看得到彼此（送出去的是雜湊），宿舍網路上的陌生人看不到。
- 顯示器的字型只有英數字：中文暱稱在 App／網頁照常顯示，螢幕上會變成 `P-編號`。
- Windows 第一次打開可能跳防火牆視窗：按「允許」（私人網路）。
- **跨網路**：朋友不在同一個網路（例如你在宿舍、他在家）也能比。在卡片打開「跨網路」，大家填**一樣的群組密語**。每 15 秒經過免費的公開 MQTT 中繼站（預設 `broker.emqx.io`，先試 TLS 8883，被擋就改 WebSocket over TLS 8084）交換；內容用密語加密＋驗證，中繼站只看得到亂碼，頻道名稱也是從密語算出來的雜湊。公開中繼站沒有保證一定在線，想更穩可以在 `leaderboard.json` 的 `"broker"` 換成自己架的 MQTT 伺服器（`pc/lb_internet.py`）。
- 學校、宿舍 WiFi 常擋裝置互連（AP 隔離）：在「手動填 IP」填室友電腦的 IP（卡片最下面有自己的 IP），還是不行就大家連同一支手機的熱點。
- 只用 `start_meter.bat` 的人：設定在 `%APPDATA%\ClaudeMeter\leaderboard.json`（Windows；其他系統在 `pc/` 旁邊）（`{"on": true, "name": "Willy", "group": "", "sort": "u5", "peers": []}`）。
- 做法是電腦端互相交換再送給顯示器（`L ...` 那一行），所以 USB 模式、WiFi 模式的顯示器都能用；舊韌體收到會直接忽略。

## 開發者

### 檔案

```
claude_meter.ino        空的（程式在 meter.cpp）
meter.cpp               韌體主程式
dials.h                 第 1 頁錶盤主題（經典／指針／圓環／像素風／復古 VU／極簡大字）
web_page.h              設定網頁（由 pc/settings_page.html 產生：改完跑 python tests/test_web_page_sync.py --fix）
pc_stats.h              第 6 頁：電腦效能（解析 S 那一行、畫面）
fox_sprites.h / fonts_gen.h   內建小橘狐、字型
firmware_config/User_Setup.h  TFT_eSPI 的腳位設定（自己編譯才需要）
pc/
  claude_meter_app.pyw  App：系統匣、設定視窗、本機伺服器、更新韌體（OTA／USB 自動選）
  claude_meter.py       背景程式：讀用量、USB / WiFi 連線
  statusline.py         從 Claude Code 狀態列拿 5 小時／每週用量（即時、不打用量 API）
  appdata.py            資料放哪裡：Windows 是 %APPDATA%\ClaudeMeter（舊版 exe 旁邊的設定會自動複製過來）
  leaderboard.py        排行榜：同一個網路的 ClaudeMeter 用 UDP 互相交換用量、排名次
  lb_internet.py        排行榜跨網路：只用內建模組的迷你 MQTT 用戶端（TLS / WebSocket）＋密語加密
  pcstats.py            讀 CPU / RAM / GPU 使用率和溫度（ctypes，不用 psutil）
  updater.py            App 自己更新：查 Releases、下載新的 exe、換掉自己再重開
  flasher.py            更新韌體：先試 OTA，不行用 esptool USB 完整燒錄；找序列埠、檢查驅動、組合完整韌體、下載 Releases
  settings_page.html    App 裡的設定頁
  build_app.bat         打包 ClaudeMeter.exe（esptool 和內附韌體一起打包進去）
  relay_setup.sh        樹莓派 / Linux 中繼：筆電關機時由它送用量（裝成 systemd 服務）
tests/                  用假的 ESP32 測燒錄流程
tools/dial_sim/         錶盤模擬器：在電腦上編譯 dials.h，輸出預覽 PNG／GIF（不用燒錄）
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
4. 大家的 App 會在 12 小時內在「App 更新」看到新版（比的是 tag 名稱和 App 的 `VERSION`，所以 tag 要跟 `VERSION` 一樣）

> App 的「GitHub 最新版」和「App 更新」用的是不登入的 GitHub API，所以**存放庫要公開**別人才下載得到。存放庫是私人的時候，韌體用「內附」或「選擇檔案」；App 更新可以在 `%APPDATA%\ClaudeMeter\app_settings.json` 加 `"gh_token": "..."`（GitHub 的 fine-grained token，只給這個存放庫的 Contents 讀取權限）。要改成別的存放庫：在 `%APPDATA%\ClaudeMeter\app_settings.json` 加 `"fw_repo": "帳號/存放庫"`。

### 測試

```
python tests/test_flasher.py build/claude_meter.ino.bin build/claude_meter.ino.bootloader.bin build/claude_meter.ino.partitions.bin
```

```
python tests/test_leaderboard.py
```

```
python tests/test_updater.py                               # App 自己更新：假的 GitHub 伺服器
python tests/test_updater_e2e.py pc/dist/ClaudeMeter.exe   # Windows：拿打包好的 exe 實際跑一次下載、換檔、重開
```

兩台「電腦」在本機用不同 UDP port 互相找到、排名、群組密語隔離、壞封包丟掉、送給顯示器的格式；跨網路用 `tests/fake_mqtt.py`（假的中繼站）測 TCP 和 WebSocket 兩種連法、加密、密語不同解不開。

`tests/fake_esp32.py` 模擬 ESP32 的 ROM 和燒錄 stub（走 TCP），檢查寫入的內容、otadata、NVS 保留和全部清除。
