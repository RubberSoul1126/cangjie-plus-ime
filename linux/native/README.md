# 倉頡+（Cangjie+）Linux 1.1 Beta 2（原生 Fcitx5 外掛版）

這是專為 Linux Fcitx5 打造的**獨立原生輸入法外掛**（`fcitx5-cangjie-plus`）。它在背景啟動獨立的 Rime 引擎程序，**不依賴 `fcitx5-rime`，也完全不與你原本的 Rime 設定共用或衝突**，在 Fcitx5 輸入法清單中直接顯示為獨立的 **「倉頡+」**（搭配藍色 `倉` 圖示）。

## 安裝方式（Ubuntu / Linux Mint / Debian）

1. 依你的系統下載對應的 `.deb` 安裝包（需 Debian 12 / Ubuntu 24.04 / Linux Mint 22 以上版本）：
   - **Linux Mint 22.x / Ubuntu 24.04**：`fcitx5-cangjie-plus_1.1-beta2_ubuntu24.04_amd64.deb`
   - **Debian 12**：`fcitx5-cangjie-plus_1.1-beta2_debian12_amd64.deb`
2. 雙擊 `.deb` 檔安裝，或在終端機執行：
   ```bash
   sudo apt install ./fcitx5-cangjie-plus_1.1-beta2_*.deb
   ```
   （`apt` 會自動補齊 `fcitx5`、`librime` 與 `librime-plugin-lua`，不需要安裝 `fcitx5-rime`。）
3. **登出並重新登入桌面**（讓系統切換並重載 Fcitx5 外掛）。
4. 開啟 **Fcitx5 設定**（`fcitx5-configtool`），在右側輸入法清單搜尋並加入 **「倉頡+」** 即可開始打字。

### 套用深色主題與 `settings.ini` 自訂設定

本套件內附對齊 Windows 1.1 Beta 2 風格的深色圓角主題，並於 `~/.local/share/cangjie-plus/settings.ini` 提供統一設定檔（支援 `font_face`、`font_size`、`font_weight`、`page_size`）：

- 修改 `page_size`（5～9）存檔後**即時生效**，不需重啟 Fcitx5。
- 首次套用深色主題（或修改字型／大小／粗細後），執行一行指令即可自動讀取 `settings.ini` 並套用（會先備份原本的 `classicui.conf`）：

```bash
bash /usr/share/cangjie-plus/apply-theme.sh
```

套用後從系統匣右鍵 Fcitx5 → **重新啟動** 即可看到效果。

## 主要功能與快速鍵

- **常用字表與補字**：13,149 常用漢字（含台灣／日／韓 81 個生活與人名補字）。
- **微軟倉頡空白鍵習慣**：獨碼自動上字、多候選空白鍵上首字、錯碼自動清除並播放提示音。
- **完整字根顯示**：候選區顯示完整字根，上字後即時回顯字根。
- **萬用字元查詢**：組字中輸入 `*` 或 `z` 查字（例如 `yr*bn` / `yrzbn`），教育部常用字優先排序。
- **注音反查倉頡字根**：單按 `` ~ ``（`` ` `` 鍵）輸入注音反查字根；未選聲調前以 `Shift + 1~5`、`Tab` 鎖定或小鍵盤選字，選完聲調後直接 `1~5` 或滑鼠點選。
- **擴充字庫與聯想詞**：按 **`F4`** 開啟方案選單，可切換擴充字庫與台灣口語聯想詞（**聯想詞預設關閉**）。

## 移除方式

```bash
sudo apt remove fcitx5-cangjie-plus
```

（使用者資料保留於 `~/.local/share/cangjie-plus/rime`，若不再需要可手動刪除。）

## 其他發行版（Fedora / Arch 等）從原始碼安裝

安裝建置相依套件（`cmake`、`g++`、`pkg-config`、`fcitx5` 開發標頭檔、`librime` 開發標頭檔與 `librime-lua`）後，於專案根目錄執行：

```bash
bash linux/native/build-and-install.sh
```
