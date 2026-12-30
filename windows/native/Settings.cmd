@echo off
chcp 65001 >nul
set "INI=%LOCALAPPDATA%\CangjiePlus\settings.ini"
if not exist "%LOCALAPPDATA%\CangjiePlus" mkdir "%LOCALAPPDATA%\CangjiePlus"
if not exist "%INI%" (
  "%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -Command "$content = @('; 倉頡+ Windows 1.1 Beta 設定檔', '; 可直接按 F4 在選單內即時調整，或手動編輯此檔存檔即生效', '[ui]', '; 候選窗字型名稱（例：Microsoft JhengHei UI、Microsoft YaHei、Noto Sans TC）', 'font_face=Microsoft JhengHei UI', '; 字體大小（pt，範圍 10 ~ 36，預設 15）', 'font_size=15', '; 字重（400=標準、700=粗體）', 'font_weight=700', '; 每次顯示最多候選字數（範圍 5 ~ 9）', 'page_size=5', '; 主題配色（indigo-apricot / amber-sky / amber-sage / navy-terracotta / teal-champagne）', 'theme=indigo-apricot', '; 模式偏好（0=關 / 1=開，永久記憶）', 'extended_charset=0', 'prediction=0', 'simplification=0') -join [Environment]::NewLine; [System.IO.File]::WriteAllText($env:INI, $content + [Environment]::NewLine, [System.Text.UTF8Encoding]::new($true))"
)
start "" notepad.exe "%INI%"
