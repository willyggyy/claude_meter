@echo off
chcp 65001 >nul
title 登入 Claude Code（讓用量顯示器讀得到用量）
where claude >nul 2>nul
if errorlevel 1 if not exist "%USERPROFILE%\.local\bin\claude.exe" (
  echo 這台電腦還沒有 Claude Code 命令列版。
  echo 桌面端 App 的登入是另外存的，用量顯示器讀不到，所以需要裝命令列版登入一次。
  echo.
  echo 按任意鍵用官方指令安裝（不用系統管理員權限），或直接關掉視窗取消。
  pause >nul
  powershell -NoProfile -ExecutionPolicy Bypass -Command "irm https://claude.ai/install.ps1 | iex"
  echo.
)
set "CLAUDE_EXE=claude"
where claude >nul 2>nul
if errorlevel 1 set "CLAUDE_EXE=%USERPROFILE%\.local\bin\claude.exe"
echo 接下來會打開瀏覽器，用你平常的 Claude 帳號登入並按授權。
echo.
"%CLAUDE_EXE%" auth login
echo.
"%CLAUDE_EXE%" auth status --text
echo.
echo 完成後雙擊 diagnose_meter.bat 確認，再重新開 start_meter.bat。
pause
