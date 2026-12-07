@echo off
chcp 65001 >nul
cd /d "%~dp0"
title 登入診斷
python claude_meter.py --diagnose
echo.
echo 把上面這段文字複製給 Claude 看就好（裡面不會有你的 token）。
pause
