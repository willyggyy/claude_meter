@echo off
chcp 65001 >nul
cd /d "%~dp0"
title Claude 用量顯示器（假資料測試）
where python >nul 2>nul
if errorlevel 1 (
  echo 找不到 Python。請到 Microsoft Store 搜尋 Python 3.12 安裝，裝好後再點一次這個檔案。
  pause
  exit /b
)
python -m pip install --quiet --disable-pip-version-check pyserial
echo.
echo 記得先關掉 Arduino IDE 的序列埠監控視窗，關掉這個視窗就會停止。
echo.
python claude_meter.py --demo %*
pause
