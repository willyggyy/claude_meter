@echo off
chcp 65001 >nul
cd /d "%~dp0"
echo 調整螢幕畫質：改完存檔，螢幕 2 秒內就會變（start_meter.bat 要開著）
echo.
echo   brightness        亮度 1~100（%%）
echo   sleep_brightness  吉祥物睡著時的亮度 0~100（0 = 關掉背光）
echo   saturation   飽和度，100 = 原色，130~170 比較鮮艷
echo   contrast     對比，100 = 原本，110~130 比較清楚
echo   panel_gamma  面板內建 Gamma 曲線：0 = 預設，1~4 輪流試試看哪個好看
echo   pure_black   true = 背景純黑（對比最好），false = 原本的深灰
echo   page3_layout 第 3 頁版面："original"、"A"、"B"、"C1"、"C2"
echo.
set "CFG=%APPDATA%\ClaudeMeter\display.json"
if not exist "%CFG%" set "CFG=%~dp0display.json"
start "" notepad "%CFG%"
