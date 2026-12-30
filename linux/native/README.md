# 倉頡+（Cangjie+）Linux 1.1 Beta

專為 Linux Fcitx5 打造的獨立繁體倉頡輸入法外掛（`fcitx5-cangjie-plus`），在輸入法清單中直接顯示為獨立的 **「倉頡+」**（藍色 `倉` 圖示），安裝即用且不干擾系統其他輸入法設定。

## 安裝方式（Ubuntu 24.04 / Linux Mint 22.x / Debian 12）

1. 依你的系統下載對應的 `.deb` 安裝包：
   - **Linux Mint 22.x / Ubuntu 24.04**：`fcitx5-cangjie-plus_1.1-beta_ubuntu24.04_amd64.deb`
   - **Debian 12**：`fcitx5-cangjie-plus_1.1-beta_debian12_amd64.deb`
2. 雙擊 `.deb` 檔安裝，或在終端機執行：
   ```bash
   sudo apt install ./fcitx5-cangjie-plus_1.1-beta_*.deb
   ```
3. **登出並重新登入桌面**（或右鍵系統匣 Fcitx5 → 重新啟動）。
4. 開啟 **Fcitx5 設定**（`fcitx5-configtool`），在右側輸入法清單搜尋並加入 **「倉頡+」** 即可開始打字。
   - 首次啟用時會自動備份原本的 `classicui.conf` 並套用預設的「靛灰杏橘」深色圓角主題與柔彩字根著色，不需手動下指令。

## `F4` 一層式設定選單

按 **`F4`** 開啟設定選單，所有選項調整後即時生效並永久記憶於 `~/.local/share/cangjie-plus/settings.ini`，調完統一按 **`Esc`**（或再按一次 `F4`）關閉：

1. **字庫模式**：常用 ⇄ 擴充
2. **聯想詞**：關閉 ⇄ 開啟（預設關閉）
3. **候選字數**：`5 / 6 / 7 / 8 / 9` 字（支援 `←` / `→` 調整）
4. **字體大小**：`14 / 15 / 16 / 18 / 20` pt（預設 **15 pt**，即時套用）
5. **字體粗細**：標準 / 粗體（預設 **粗體**，即時套用）
6. **主題配色**：5 套「中文字恆定白＋左側細亮條＋柔彩字根」深色主題（預設 **靛灰杏橘**，可切換 琥珀天藍 / 琥珀鼠尾草 / 海軍陶土橘 / 松石香檳金，即時套用）
7. **繁簡輸出**：繁體 ⇄ 簡體

## 主要功能與快速鍵

- **常用字表與補字**：13,149 常用漢字（含台灣／日／韓 81 個生活與人名補字）。
- **微軟倉頡空白鍵習慣**：獨碼自動上字、多候選空白鍵上首字、錯碼自動清除並播放提示音。
- **完整字根與補全提示**：候選區以 `［字根］` 與 `+ 字根` 區分著色顯示，上字後即時回顯字根。
- **萬用字元查詢**：組字中輸入 `*` 或 `z` 查字（例如 `yr*bn` / `yrzbn`），教育部常用字優先排序。
- **注音反查倉頡字根**：單按 `` ~ ``（`` ` `` 鍵）輸入注音反查字根；未選聲調前以 `Shift + 1~5`、`Tab` 鎖定或小鍵盤選字，選完聲調後直接 `1~5` 或滑鼠點選。

## 移除方式

```bash
sudo apt remove fcitx5-cangjie-plus
```

（使用者資料保留於 `~/.local/share/cangjie-plus/`，原本的 Fcitx5 主題備份於 `~/.config/fcitx5/conf/classicui.conf.cangjie-plus.bak`。）

## 其他發行版（Fedora / Arch 等）從原始碼安裝

安裝建置相依套件（`cmake`、`g++`、`pkg-config`、`fcitx5` 開發標頭檔、`librime` 開發標頭檔與 `librime-lua`）後，於專案根目錄執行：

```bash
bash linux/native/build-and-install.sh
```
