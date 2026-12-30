@echo off
chcp 65001 >nul
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0payload\install.ps1" -Action Install
echo.
echo 按任意鍵關閉視窗...
pause >nul
