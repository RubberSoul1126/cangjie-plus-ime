@echo off
chcp 65001 >nul
setlocal
set "PKG_ROOT=%~dp0"
set "PS_SCRIPT=%PKG_ROOT%Source\install.ps1"

if not exist "%PS_SCRIPT%" goto :not_extracted
if not exist "%PKG_ROOT%Rime\cangjie.schema.yaml" goto :not_extracted

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%PS_SCRIPT%" -PackageRoot "%PKG_ROOT%." %*
exit /b %ERRORLEVEL%

:not_extracted
powershell.exe -NoProfile -Command "[Console]::OutputEncoding=[System.Text.Encoding]::UTF8; Write-Host ''; Write-Host '[ERROR] 找不到完整的安裝檔案！' -ForegroundColor Red; Write-Host '請先將 ZIP 壓縮檔「全部解壓縮」到資料夾後，再執行資料夾內的 install.bat。' -ForegroundColor Yellow; Write-Host ''"
pause
exit /b 1
