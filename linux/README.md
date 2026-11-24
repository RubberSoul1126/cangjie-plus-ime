# 倉頡三代 13K — Linux Fcitx5 / Rime v1.06.1

這是一套基於 Rime（中州韻）的繁體倉頡三代輸入方案，沿用傳統微軟倉頡三代的主要操作習慣，適用於 Linux Mint／Ubuntu 等搭配 Fcitx5 的桌面環境。

## v1.06.1 更新重點

- **游標處直接預覽第一順位中文字**（搭配 Fcitx5-Rime「提交預覽」模式），與 Windows 小狼毫打字手感一致。
- **候選視窗頂端精簡為純倉頡字根**（例如 `卜田中女`），去掉英文鍵碼與重複字根提示；未打完的補全字根（如 `～女`）、萬用碼完整字根及上字後字根提示均完整保留。
- **一鍵安裝／更新腳本 `install.sh`**：在 Linux Mint／Ubuntu 上自動偵測並補裝缺少的必要套件（含錯碼音效 `pulseaudio-utils` 與 `sound-theme-freedesktop`），複製 Rime 方案並套用 `fcitx5/rime.conf`（提交預覽、共享輸入狀態、光標固定開頭、取消啟用輸入法時提交目前文字），不動您的 Fcitx5 主題、字型、直橫排與系統快捷鍵。
- **維持 Fcitx5 統一管中英文切換**：Rime 內部左右 Shift 與 Caps Lock 均保持 `noop`，避免快打時偶發切入 Rime 英文（羅馬拼音 `A`）模式。

## 功能

- 繁體倉頡三代 13K 字碼表。
- 支援 `*` 和 `Z` 萬用字查詢（依方案設定及 Lua 處理）。
- 空白鍵、Enter、重碼選字依此版本的自訂 Lua 規則處理。
- 每頁五個候選，候選窗頂端顯示目前輸入字根，上字後於原候選窗顯示完整字根提示。
- 五碼不自動上字。
- 輸入無效倉頡碼時，透過 Linux 的 `paplay` 播放警示聲。
- 切換出 Rime 輸入法時自動提交目前組字文字，不遺失正在打的字。

**本版暫不包含上字後關聯詞預測。** 警示聲使用 Linux 音效檔，不依賴 Windows DLL。候選視窗字體、大小、直式／橫式排列與主題，請在自己的 Fcitx5 中調整；本套件不覆蓋個人外觀設定。

## 1. 一鍵安裝或更新（推薦）

將 `Traditional_Cangjie3_13K_Linux_v1.06.1.zip` 放到 `~/下載`（或任意資料夾），在終端機執行：

```bash
unzip -o Traditional_Cangjie3_13K_Linux_v1.06.1.zip -d ~/cangjie-linux
cd ~/cangjie-linux
bash install.sh
```

`install.sh` 會自動執行以下動作（不論全新安裝或從 v1.06 升級皆可重複執行）：
1. 檢查必要套件（`fcitx5`、`fcitx5-rime`、`fcitx5-config-qt`、`librime-plugin-lua`、`pulseaudio-utils`、`sound-theme-freedesktop`）。
   - 在 Linux Mint／Ubuntu 上若有缺少（例如尚未安裝錯碼音效），會自動透過 `sudo apt-get install` 補裝（僅安裝缺少的項目，已全部裝妥則不會呼叫 `sudo`）。
   - 其他非 `apt` 發行版則顯示缺少清單，由使用者自行安裝對應套件。
2. 將 `rime/` 內的倉頡方案、字庫與 `lua/` 複製到 `~/.local/share/fcitx5/rime/`。
   - 若您原本已有自訂的 `default.custom.yaml` 且包含其他輸入方案，腳本**不會覆蓋**它。
3. 將 `fcitx5/rime.conf` 套用到 `~/.config/fcitx5/conf/rime.conf`（寫入前會安全暫停 Fcitx5 避免記憶體反蓋），並重新啟動 Fcitx5 與送出 Rime 重新部署請求。

安裝完成後可視需要刪除暫存解壓目錄 `~/cangjie-linux`。

## 2. 首次啟用與確認部署

1. 若為首次使用 Rime，執行 `fcitx5-configtool` →「輸入法」，將「中州韻（Rime）」加入左側目前使用的輸入法清單。
2. 若未立即看到新版效果，點選系統匣的 **Fcitx5 圖示** → **Rime** → **重新部署（Deploy）**。
3. 確認方案為「傳統倉頡（`cangjie`）」，即可開始使用。

## 3. 手動安裝方式（不執行腳本）

若偏好手動安裝，先確認已安裝必要套件（Linux Mint／Ubuntu）：

```bash
sudo apt update
sudo apt install fcitx5 fcitx5-rime fcitx5-config-qt librime-plugin-lua \
  pulseaudio-utils sound-theme-freedesktop unzip
```

再將檔案放至以下兩個位置，重啟 Fcitx5 並重新部署 Rime：

- `rime/*` → `~/.local/share/fcitx5/rime/`
- `fcitx5/rime.conf` → `~/.config/fcitx5/conf/rime.conf`（建議先關閉 Fcitx5 再寫入，或於 `fcitx5-configtool` → 中州韻 ⚙️ 設定中勾選：預編輯模式「提交預覽」、共享輸入狀態「All」、勾選「將預編輯光標位置固定在預編輯的開頭」及「取消啟用輸入法時提交目前文字」）

## 4. 自行調整候選視窗外觀（可選）

執行 `fcitx5-configtool` →「附加元件」→「經典使用者介面（Classic User Interface）」→ ⚙️ 設定。

可勾選「Vertical Candidate List（直式候選清單）」並調整字型與大小。這些設定與倉頡方案無關，安裝／更新腳本不會覆蓋。

## 常見問題

- **找不到「傳統倉頡」：** 確認 `~/.local/share/fcitx5/rime/default.custom.yaml` 的 `schema_list` 包含 `cangjie`，並重新部署 Rime。
- **一般倉頡可用，萬用字沒反應：** 確認已安裝 `librime-plugin-lua`，且 `lua/` 目錄與 `cj_13k_star_index.tsv` 完整。
- **錯碼時沒有聲音：** 確認已安裝 `pulseaudio-utils`、`sound-theme-freedesktop`，可在終端機測試：
  ```bash
  paplay /usr/share/sounds/freedesktop/stereo/dialog-error.oga
  ```
- **單按 Shift 不會切英文：** 這是本版刻意設計，中英文切換統一交由 Fcitx5 快捷鍵管理，避免與 Rime 內部的英文模式（`A`）衝突。

## 包含的檔案

```text
install.sh
README.md
fcitx5/rime.conf
rime/cangjie.schema.yaml
rime/cangjie.custom.yaml
rime/cangjie.dict.yaml
rime/cangjie_trad13053.dict.yaml
rime/default.custom.yaml
rime/lua/cj_committed_roots.lua
rime/lua/cj_13k_star.lua
rime/lua/cj_13k_star_key.lua
rime/lua/cj_13k_star_index.tsv
rime/lua/ms_cangjie_space.lua
rime/lua/cj_error_beep_linux.lua
```
