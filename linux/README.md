# 倉頡三代 13K — Linux Fcitx5 / Rime v1.06（測試版）

這是一套基於 Rime（中州韻）的繁體倉頡三代輸入方案，沿用傳統微軟倉頡三代的主要操作習慣。Linux 版本由已可使用的 Windows v1.06 設定移植，適合先在 Linux Mint／Ubuntu 上試用。

## 功能

- 繁體倉頡三代 13K 字碼表。
- 支援 `*` 和 `Z` 萬用字查詢（依方案設定及 Lua 處理）。
- 空白鍵、Enter、重碼選字依此版本的自訂 Lua 規則處理。
- 每頁五個候選，並提供倉頡字根提示。
- 五碼不自動上字。
- 輸入無效倉頡碼時，透過 Linux 的 `paplay` 播放警示聲。
- 停用 Rime 內部的 Shift、Caps Lock 英文模式切換，避免與 Fcitx5 的切換鍵互相干擾。

**本測試版暫不包含上字後關聯詞預測。** 警示聲使用 Linux 音效檔，不依賴 Windows DLL。候選視窗字體、大小、直式／橫式排列與主題，請在自己的 Fcitx5 中調整；本 ZIP 不附個人外觀設定。

## 1. 安裝必要套件

Linux Mint／Ubuntu 使用者開啟終端機，執行：

```bash
sudo apt update
sudo apt install fcitx5 fcitx5-rime fcitx5-config-qt librime-plugin-lua \
  pulseaudio-utils sound-theme-freedesktop unzip
```

其中 `pulseaudio-utils` 提供 `paplay`，`sound-theme-freedesktop` 提供錯碼警示音效檔。即使系統使用 PipeWire，只要其 PulseAudio 相容服務可用，通常也能透過 `paplay` 播放。

其他 Linux 發行版請安裝對應的 Fcitx5、Fcitx5 Rime、librime Lua、`paplay` 和 Freedesktop 音效主題；套件名稱可能不同。

## 2. 安裝倉頡三代設定

1. 若先前已使用 Rime，請**先備份**現有 `~/.local/share/fcitx5/rime/` 中的自訂設定，尤其是 `default.custom.yaml`。本套件的 `default.custom.yaml` 只列出 `cangjie` 方案，直接覆蓋會改變原本的方案清單。
2. 將 `Cangjie3_13K_Linux_v1.06.zip` 下載至電腦，切換終端機到 ZIP 所在目錄。
3. 執行：

```bash
mkdir -p ~/.local/share/fcitx5/rime
unzip Cangjie3_13K_Linux_v1.06.zip -d ~/.local/share/fcitx5/rime/
```

如有同名檔案，請先比對或備份再決定是否覆蓋；不要直接強制覆蓋原有設定。

解壓後，`cangjie.schema.yaml`、`cangjie.custom.yaml`、兩份字典與 `lua/` 應直接位於 `~/.local/share/fcitx5/rime/` 下，**不要多包一層資料夾**。

## 3. 啟用並重新部署

1. 在終端機執行 `fcitx5-configtool`。
2. 進入「輸入法」，把「中州韻（Rime）」加入左側目前使用的輸入法清單（若已加入則不用重複操作）。
3. 在系統匣找到 Fcitx5 小企鵝圖示，開啟 Rime 的選單，選擇「重新部署」。也可在切換至 Rime 後，於文字輸入框按 `F4` 查看方案選單。
4. 部署完成後，切換到「傳統倉頡」方案（設定識別碼是 `cangjie`）。

若 Fcitx5 沒有出現在文字輸入框中，請先確認 Linux 系統已選用 Fcitx5 作為輸入法框架；必要時登出再登入。

## 4. 建議測試項目

1. 一般倉頡：輸入 `a`，應能找到「日」。
2. 重碼：確認空白鍵、Enter 的操作符合自己的使用習慣。
3. 萬用字：分別測試 `*` 與 `Z` 的查字功能。
4. 五碼：確認輸入滿五碼時不會自動送出候選字。
5. 候選提示：檢查候選字的倉頡字根顯示。
6. 錯碼警示：輸入沒有對應字的倉頡碼，確認清除無效碼時會發出提示聲。
7. 中英切換：測試原有的 Fcitx5 切換鍵，確認正常切到英文鍵盤、再切回倉頡。

若沒有錯碼聲，可先在終端機測試：

```bash
paplay /usr/share/sounds/freedesktop/stereo/dialog-error.oga
```

這裡應能直接聽到音效；不必額外開啟 Linux 的「系統事件音效」。

## 5. 自行調整候選視窗外觀（可選）

執行 `fcitx5-configtool` →「附加元件」→「經典使用者介面（Classic User Interface）」→ ⚙️ 設定。

可勾選「Vertical Candidate List（直式候選清單）」並調整 Font（字型與大小）。這些設定與倉頡字庫無關，各人可依自己的螢幕調整。

## 常見問題

- **找不到「傳統倉頡」：** 確認 `default.custom.yaml` 已包含 `schema_list` 裡的 `cangjie`，並重新部署 Rime。
- **一般倉頡可用，萬用字沒反應：** 確認已安裝 `librime-plugin-lua`，且 `lua/` 目錄、`cj_13k_star_index.tsv` 等檔案完整。必要時檢查 Rime 設定是否載入 Lua 模組。
- **候選視窗太小／排列不習慣：** 請調整 Fcitx5「經典使用者介面」，無須修改 Rime 的字典或 Lua。
- **錯碼時沒有聲音：** 確認已安裝 `pulseaudio-utils`、`sound-theme-freedesktop`，並測試上述 `paplay` 指令。不同 Linux 發行版可能需要調整音效檔路徑。
- **打字時突然變成 `A`（Rime 英文模式）：** 本版已在 `cangjie.custom.yaml` 停用 Rime 自己的 Shift、Caps Lock 切換，Fcitx5 的全域快捷鍵仍由個人自行設定。必要時仍可按 `Ctrl + Shift + 2` 切回 Rime 中文模式。
- **選單裡有「羅馬拼音模式」：** 這是 Fcitx5-Rime 內建的 Latin（直接輸入英文）模式，不代表另外安裝了一套拼音字庫。
- **原本的 Rime 方案不見了：** 本套件的 `default.custom.yaml` 指定單一方案。若原先有其他方案，請從備份合併 `schema_list`，不要直接以本檔覆蓋全部方案設定。

## 包含的主要檔案

```text
cangjie.schema.yaml
cangjie.custom.yaml
cangjie.dict.yaml
cangjie_trad13053.dict.yaml
default.custom.yaml
lua/cj_committed_roots.lua
lua/cj_13k_star.lua
lua/cj_13k_star_key.lua
lua/ms_cangjie_space.lua
lua/cj_input_roots.lua
lua/cj_13k_star_index.tsv
lua/cj_error_beep_linux.lua
README.md
```

這份 ZIP 只提供 Rime 輸入方案檔案，不含 Linux 系統程式、已編譯快取、使用者詞庫或個人輸入紀錄，也不含 Windows 專用 DLL。
