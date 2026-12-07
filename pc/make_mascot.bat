@echo off
chcp 65001 >nul
cd /d "%~dp0"
title 換吉祥物
echo 吉祥物現在改成在「設定網頁」換，不用再重新燒錄：
echo.
echo   1. 開機選 WiFi（沒設定過 WiFi 的話，手機或電腦連 ESP32 的設定熱點）
echo   2. 瀏覽器打開 http://claude-meter.local （熱點模式是 http://192.168.4.1）
echo   3. 在「吉祥物動作」把 GIF 拖進對應的欄位：待機、工作中、緊張、睡覺、東張西望
echo      每個動作有 3 格：主動作、花樣 2、花樣 3
echo.
echo 換好的圖存在 ESP32 裡，之後用 USB 模式也會用。
echo 等一下會幫你打開設定網頁和 mascot_images 資料夾（裡面是你之前放的圖）。
echo.
pause
start "" http://claude-meter.local
if exist mascot_images start "" explorer mascot_images
