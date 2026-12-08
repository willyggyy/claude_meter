# 更新紀錄

版本號：`v主.次`，小更新次版號 +1，大改版才進 v2；韌體和電腦端 App 同一個版本號。

## v1.18

### OTA 整合：一顆「更新韌體」按鈕
- App 設定頁只留一個入口「更新韌體」，App 自己選方法：
  - 顯示器連得上（WiFi 或 USB）而且分割表有 OTA 空間 → 用 **OTA** 只傳程式部分
  - 新的板子、舊的分割表、顯示器沒回應或 OTA 失敗 → 自動改用 **USB 線完整燒錄**
- 兩種 .bin 都收：`_full.bin` 走 OTA 時會自動取出程式部分
- 可以勾「一律用 USB 線完整燒錄」或「全部清除再燒」直接走 USB
- App 裡原本最下面的「韌體更新」卡片收起來（顯示器自己的網頁還是保留 OTA 上傳）

### USB 第一次燒錄（不用 Arduino IDE）
- 新增 `pc/flasher.py`：esptool 5.7.0 打包進 `ClaudeMeter.exe`，燒 bootloader @0x1000、分割表 @0x8000、程式 @0x10000，otadata 清成 0xFF
- 預設保留 NVS（WiFi、亮度等設定和自訂 GIF）；勾「全部清除再燒」才整顆清
- 韌體來源：exe 內附 / GitHub Releases 最新版 / 自己選檔案
- 自動找 CP2102 / CH340 序列埠；Windows 上偵測驅動沒裝好（裝置管理員 code 28），提供下載驅動和打開裝置管理員的按鈕
- 錯誤訊息翻成要怎麼做（按住 BOOT 鍵、換能傳資料的線、關掉序列埠監控）
- 燒錄時背景程式先放開 USB 序列埠，燒完自動接回
- 已在實機（ESP32 DevKit + CP2102）燒錄成功

### 開發者
- 「編譯並更新韌體」移到「開發者選項」；編譯時多輸出 `_full.bin`
- 韌體加版本標記 `CLAUDEMETER_FW=v1.18`（開機時印出，App 用它認 .bin 的版本）
- `build_app.bat`：打包 esptool 和內附韌體，打包完跑 `ClaudeMeter.exe --selftest`
- GitHub Actions：編譯韌體（esp32 2.0.17＋TFT_eSPI 2.5.43）、檢查版本號一致、用假的 ESP32 測燒錄、在 Windows 打包 exe 並實際啟動；推 `v*` tag 自動發布 Release
- `firmware_config/User_Setup.h`：TFT_eSPI 腳位設定放進存放庫
- 新增 README、`tests/`（假的 ESP32 燒錄測試）
- 修正 `meter.cpp` 開頭過時的註解（開機選單 8 秒、4 頁）
- v1.18 韌體 1,106,121 bytes，佔 1.2 MB 程式分割區 84%

## v1.17
- 存放庫的起點（之前的版本沒有放上 GitHub）
