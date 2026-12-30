@echo off
chcp 65001 >nul
set "INI=%LOCALAPPDATA%\CangjiePlus\settings.ini"
if not exist "%LOCALAPPDATA%\CangjiePlus" mkdir "%LOCALAPPDATA%\CangjiePlus"
if not exist "%INI%" (
  "%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -Command "$content = @('; 倉頡+ Windows 1.1 Beta 設定檔', '; 修改並儲存後即時生效（字型／大小／字重於下一個字生效；候選字數會自動更新並重載）', '[ui]', '; 候選窗字型名稱（例：Microsoft JhengHei UI、Microsoft YaHei、Noto Sans TC、MingLiU、DFKai-SB）', 'font_face=Microsoft JhengHei UI', '; 字體大小（pt，範圍 10 ~ 36）', 'font_size=16', '; 字重（400=一般、500=中等、600=半粗、700=粗體）', 'font_weight=700', '; 每次顯示最多候選字數（範圍 5 ~ 9）', 'page_size=5') -join [Environment]::NewLine; [System.IO.File]::WriteAllText($env:INI, $content + [Environment]::NewLine, [System.Text.UTF8Encoding]::new($true))"
)
start "" notepad.exe "%INI%"
