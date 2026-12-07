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
echo [1/3] 安裝打包需要的套件（第一次大約 1 分鐘）…
python -m pip install --quiet --disable-pip-version-check --upgrade pyinstaller pystray pillow pyserial pywebview
if errorlevel 1 (
  echo 套件安裝失敗，檢查網路後再試一次。
  pause
  exit /b
)
echo [2/3] 產生小狐狸圖示…
python claude_meter_app.pyw --make-icon
echo [3/3] 打包成 ClaudeMeter.exe（大約 1 分鐘）…
python -m PyInstaller --noconfirm --clean --onefile --windowed --name ClaudeMeter --icon claude_meter.ico --hidden-import pystray._win32 --add-data "settings_page.html;." --log-level WARN claude_meter_app.pyw
if errorlevel 1 (
  echo 打包失敗，把上面的訊息貼給 Claude 看。
  pause
  exit /b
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
