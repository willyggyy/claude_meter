@echo off
chcp 65001 >nul
cd /d "%~dp0"
title 打包 ClaudeMeter.exe
where python >nul 2>nul
if errorlevel 1 (
  echo 找不到 Python。請到 Microsoft Store 搜尋 Python 3.12 安裝，裝好後再點一次這個檔案。
  pause
  exit /b
)
echo [1/5] 安裝打包需要的套件（第一次大約 1 分鐘）…
rem esptool 固定版本：App 的「第一次燒錄」是照這一版的介面寫的（flasher.py）
python -m pip install --quiet --disable-pip-version-check --upgrade pyinstaller pystray pillow pyserial pywebview esptool==5.7.0
if errorlevel 1 (
  echo 套件安裝失敗，檢查網路後再試一次。
  pause
  exit /b
)
echo [2/5] 產生小狐狸圖示…
python claude_meter_app.pyw --make-icon
echo [3/5] 準備內附的韌體（第一次燒錄用）…
python flasher.py --bundle .. firmware_bundle
echo [4/5] 打包成 ClaudeMeter.exe（大約 1 分鐘）…
python -m PyInstaller --noconfirm --clean --onefile --windowed --name ClaudeMeter --icon claude_meter.ico --hidden-import pystray._win32 --collect-data esptool --collect-submodules esptool --collect-submodules serial --add-data "settings_page.html;." --add-data "firmware_bundle;firmware" --log-level WARN claude_meter_app.pyw
if errorlevel 1 (
  echo 打包失敗，把上面的訊息貼給 Claude 看。
  pause
  exit /b
)
echo [5/5] 檢查 exe 裡的燒錄工具…
del /q dist\flash_selftest.txt 2>nul
start "" /wait dist\ClaudeMeter.exe --selftest
set "SELFTEST=沒有結果"
if exist dist\flash_selftest.txt set /p SELFTEST=<dist\flash_selftest.txt
echo   %SELFTEST%
echo %SELFTEST% | findstr /b "OK" >nul
if errorlevel 1 (
  echo exe 裡的 esptool 不能用：「第一次燒錄」會失敗。把上面的訊息貼給 Claude 看。
  pause
)
rem 舊的 ClaudeMeter 還開著的話先關掉，才換得掉 exe
taskkill /im ClaudeMeter.exe /f >nul 2>nul
timeout /t 1 >nul
copy /Y dist\ClaudeMeter.exe ClaudeMeter.exe >nul
rmdir /s /q build dist 2>nul
del /q ClaudeMeter.spec 2>nul
echo.
echo 完成！這個資料夾裡多了 ClaudeMeter.exe：
echo   - 雙擊打開：視窗裡就是顯示器的設定網頁（USB 線或 WiFi 都能用）＋電腦端狀態和記錄
echo   - 關掉視窗會縮到右下角（小狐狸圖示），右鍵可以結束
echo   - 預設開機自動啟動，可以在視窗的「設定」關掉
echo   - exe 要留在這個 pc 資料夾裡（設定和快取都放在旁邊）
echo   - 第一次開啟如果 Windows 跳出「已保護您的電腦」，按「其他資訊」→「仍要執行」
echo.
pause
start "" ClaudeMeter.exe
