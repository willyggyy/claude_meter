@echo off
chcp 65001 >nul
cd /d "%~dp0"
rem 有打包好的 ClaudeMeter.exe 就用它（沒有黑色視窗，縮在右下角）
if exist ClaudeMeter.exe (
  start "" ClaudeMeter.exe
  exit /b
)
title Claude 用量顯示器
where python >nul 2>nul
if errorlevel 1 (
  echo 找不到 Python。請到 Microsoft Store 搜尋 Python 3.12 安裝，裝好後再點一次這個檔案。
  pause
  exit /b
)
python -m pip install --quiet --disable-pip-version-check pyserial
echo.
echo 提示：雙擊 build_app.bat 可以做成 ClaudeMeter.exe，之後就不會有這個黑色視窗。
echo 記得先關掉 Arduino IDE 的序列埠監控視窗，關掉這個視窗就會停止。
echo.
python claude_meter.py %*
pause
