# 倉頡三代 13K — Linux Fcitx5 / Rime v1.07

使用者已在 Linux Mint、Fcitx5-Rime 5.1.4、Rime 1.10.0 與 librime-lua 20230917 環境實測確認 Caps Lock 修正成功，將 Test3 定為正式版 v1.07。

倉頡組字時按 Caps Lock 會保留目前字根及反白候選，大寫狀態的字母與選字按鍵經正規化後交給原有倉頡流程。Rime 內部左右 Shift／Caps Lock 設定維持 `noop`，中英文切換由 Fcitx5 管理。

按鍵建構採用新舊 Lua 外掛共用的 `KeyEvent(string)` 介面。已在 Windows Rime 1.17.0 的隔離資料目錄，以函式包裝限制為 2023 年介面，通過 72 項按鍵檢查，另通過 15 項隔離安裝／還原檢查。Linux Rime 1.10.0 的實機結果由使用者驗收。

介面依據見 [2023 年 librime-lua KeyEvent 原始碼](https://github.com/hchunhui/librime-lua/blob/a06b97396523c3424310435f8751b6a7f8ca4507/src/types.cc#L403)。

本版同時納入安全安裝流程，安裝完成後由使用者正常登出／登入再手動部署。朋友原先 Openbox 凍結的唯一根因尚未確定，原環境仍待驗證。

## 本版驗收重點

- Caps Lock 關閉與開啟時都能正常輸入 `hqi`、`su`、`yrzbn`／`yr*bn`。
- 輸入「試」的前四碼 `yrip`，按 Caps Lock，再按 `m`，確認最後一碼接回組字並可輸出「試」，文字欄沒有殘留大寫 M。
- 組字中誤按 Caps Lock 後，確認字根與反白候選保留，方向鍵及空白鍵／Enter 正常選字。
- 原有 Fcitx5 中英文切換及英文模式的大寫功能正常。
- 實體 Caps Lock／Num Lock 燈號依 Linux、XKB 與鍵盤實際行為驗收。

提交預覽、字根提示、字庫與排序、萬用碼、五碼等待確認及錯碼音效沿用原有流程。

## 為何修改安裝程序

已確認舊 v1.06.1 腳本會呼叫 `fcitx5-remote -e`、重新啟動 `fcitx5`，並透過 D-Bus 要求 Rime 部署；缺少套件時也會自動執行 `apt-get update/install`，直接覆蓋 `rime.conf`。

朋友曾在 Openbox 圖形工作階段安裝後遇到凍結，但缺少當時日誌及確切執行階段，目前無法把原因歸給套件安裝、Fcitx5 重啟、Rime 初始化或客製 Lua 中的某一項。

[Fcitx5 官方 Issue #1304](https://github.com/fcitx/fcitx5/issues/1304) 的維護者指出，Xlib 的 XIM 在輸入法重啟時可能因阻塞呼叫造成應用程式凍結。這是移除服務重啟的依據之一，仍不足以證明朋友的故障是同一原因。

## 安裝流程的行為

執行 `bash install.sh` 時只準備使用者檔案：

1. 檢查完整來源及 Mint／Ubuntu 的已安裝套件，顯示 `[1/4]`。
2. 建立寫入計畫，先備份所有將被更新的舊檔，顯示 `[2/4]`。
3. 複製列明的倉頡方案、字庫及 Lua，逐檔顯示 `[寫入]`，顯示 `[3/4]`。
4. 顯示 `[4/4]`，提示正常登出／重新登入後手動啟用及部署 Rime。

腳本不會結束、啟動、重啟或重新載入 Fcitx5，不會發送 D-Bus 部署要求，也不會執行套件安裝或更新。未使用 `pgrep` 判斷其他登入工作階段的程序。

既有設定的處理：

- **既有 `default.custom.yaml` 一律保留**。若未列出 `cangjie`，登入後自行合併 `schema_list`。
- **既有 `~/.config/fcitx5/conf/rime.conf` 一律保留**，不自動合併或覆蓋。首次安裝且該檔不存在時才建立範本。
- 不寫入 Fcitx5 的 `profile`、主設定、其他輸入法、主題、字型、快捷鍵或自動啟動設定，因此原本的 Fcitx5 內建倉頡仍可保留使用。
- 會更新本套件同名的 Rime 方案與 Lua；若您自行改過這些檔案，舊檔會先備份。
- 不刪除舊 `cj_input_roots.lua`；目前方案已不載入它。

## 1. 首次安裝或更新：先檢查套件

以要使用輸入法的桌面帳號執行，**不要加 `sudo` 執行本腳本**。套件解壓至獨立的新目錄，確認可見 `install.sh`、`rime/`、`fcitx5/`，再執行：

```bash
cd ~/cangjie-linux
set -o pipefail
bash install.sh 2>&1 | tee "$HOME/cangjie-install-$(date +%Y%m%d-%H%M%S).log"
```

如缺少以下任一套件，腳本會列出缺少清單並停止，此時尚未寫入 Rime 或 Fcitx5 設定：

- `fcitx5`、`fcitx5-rime`、`fcitx5-config-qt`
- `librime-plugin-lua`
- `pulseaudio-utils`、`sound-theme-freedesktop`（錯碼音效）

請先使用套件管理員檢視安裝計畫。只帶入實際缺少的套件，例如缺少 Rime 及 Lua：

```bash
sudo apt-get --simulate install --no-upgrade fcitx5-rime librime-plugin-lua
# 確認計畫後才自行執行：
sudo apt-get install --no-upgrade fcitx5-rime librime-plugin-lua
```

`--no-upgrade` 避免直接升級已安裝的指定套件，但新增套件仍可能調整相依套件及執行維護程序，請檢視實際計畫。腳本不會自動更新 apt 索引。若有安裝套件，先儲存工作、正常登出桌面再登入，之後重新執行 `bash install.sh` 準備檔案。

自動套件檢查使用 `dpkg-query`，適用 Mint／Ubuntu。其他發行版或自行編譯的環境，請確認對應依賴並使用下方手動方式。

## 2. 檔案完成後：登出／登入，再手動啟用及部署

1. 安裝輸出到 `[4/4]` 代表檔案已準備，不代表方案已部署。記下備份路徑。
2. 儲存工作，**正常登出整個圖形桌面並重新登入**；關閉終端機並不等於登出。不要用 `kill`、`fcitx5-remote -e` 或 `fcitx5 -r` 代替此步驟。
3. 讓原本的桌面／Openbox 啟動機制管理 Fcitx5。腳本不增加啟動項，也不應把重啟命令放進 `.bashrc`／`.zshrc`。
4. 執行 `fcitx5-configtool`，手動將「中州韻（Rime）」加入輸入法清單，保留原本可用的內建倉頡。
5. 若既有 Rime 的 `default.custom.yaml` 沒有 `cangjie`，合併加入 `schema_list`；不要刪除原有方案。
6. 在 Rime 設定介面確認下列 v1.06.1 選項（舊設定會保留，不會自動套用）：
   - 預編輯模式：**提交預覽（Commit preview）**。
   - 共享輸入狀態：**All**。
   - 勾選「將預編輯光標位置固定在預編輯的開頭」。
   - 勾選「取消啟用輸入法時提交目前文字」。
7. 切換至 Rime，由系統匣的 **Rime → 重新部署（Deploy）** 手動部署；完成後選擇「傳統倉頡（cangjie）」。

範本仍在 `fcitx5/rime.conf`。若執行中的 Fcitx5 在登出時寫回記憶體設定，首次建立的檔案可能被改寫，請登入後透過設定介面確認上述選項，避免為套用設定而強制重啟服務。

## 3. 備份與失敗還原

每次實際有檔案需要更新時，備份位於：

```text
${XDG_STATE_HOME:-$HOME/.local/state}/cangjie3-installer/<日期時間>-<隨機碼>/
  files/       被更新前的舊檔（如有）
  changes.txt  新增／更新的目標清單
  restore.sh   對應本次安裝的還原指令
```

所有舊檔先完成備份後才開始複製新檔。若備份失敗，安裝停止；若複製途中失敗，錯誤訊息會列出階段、行號及還原腳本路徑，不會宣稱安裝成功。

還原方式：

1. 儲存工作並登出圖形桌面。若桌面已凍結，可切換至文字主控台（例如 `Ctrl+Alt+F3`）登入；若原圖形工作階段仍在運作，先由該系統既有的復原方式結束它，不要直接在仍存活的工作階段重啟 Fcitx5。
2. 以安裝時的同一帳號執行輸出中列明的指令，例如：

   ```bash
   bash "$HOME/.local/state/cangjie3-installer/<實際備份目錄>/restore.sh"
   ```

3. 輸入 `RESTORE` 確認。它會還原被更新的舊檔並移除該次新增的檔案；原本不存在的目錄可能留空。不要依序執行多個備份的還原腳本，請選擇正確還原點。
4. 還原會覆蓋涉及檔案的後續修改，若安裝後曾再編輯它們，先另存。備份路徑及目標路徑記錄在腳本中，執行前可先開啟檢視，請保留備份原位置。
5. 重新登入桌面，先選回原本的 Fcitx5 內建倉頡。若仍要使用原有 Rime 方案，再自行手動部署；腳本不會處理已產生的 Rime `build/` 快取，也不會復原手動安裝的系統套件。

既有 Fcitx5 `profile` 與原倉頡設定未經腳本改動。若您在登入後手動加入了 Rime，還原腳本也不會刪改輸入法清單，可在設定介面自行移除 Rime。

## 4. 手動安裝（不執行腳本）

先自行確認依賴；儲存工作並登出圖形桌面，在文字主控台以原帳號操作。**先備份所有將覆蓋的檔案，並記錄哪些檔案是新建的，才能還原。**

- `rime/` 的方案、字庫及 `lua/` → `${XDG_DATA_HOME:-$HOME/.local/share}/fcitx5/rime/`。
- 保留既有 `default.custom.yaml`，只在沒有此檔時建立範本。
- 保留既有 `rime.conf`。若沒有此檔，可將 `fcitx5/rime.conf` 放入 `${XDG_CONFIG_HOME:-$HOME/.config}/fcitx5/conf/rime.conf`。
- 不刪除其他檔案，不覆寫整個 Fcitx5 目錄；複製內容時不要多包一層 `rime/`。

之後重新登入，依第 2 節使用設定介面確認提交預覽等選項，再手動部署。

## 5. 驗證與故障紀錄

開發端已在 Windows 的 Git Bash 5.2 執行 `bash -n`、基本靜態掃描，以及臨時家目錄內的 15 項檔案安裝／還原檢查，涵蓋缺少來源與依賴、保留既有設定、重複安裝、備份失敗及部分複製失敗。測試以替身攔截服務與套件命令，未操作真實 Fcitx5，亦未驗證 Linux 套件管理、音效或 Openbox／XIM 行為。

在專案根目錄可重跑 `bash tools/check_linux_installer.sh`（以一般使用者執行）。仍需以下實機驗收：

- 一般字 `hqi`、重碼 `su`、空白鍵／Enter、五碼 `yrbbn` 不自動上字。
- 萬用碼 `yrzbn`／`yr*bn`、`hz` 提示及 `zxab` 特殊符號。
- 游標中文提交預覽、候選窗純字根、上字後完整字根。
- Fcitx5 中英文切換與原內建倉頡仍可使用，Rime 內部 Shift／Caps Lock 維持停用。
- 錯碼清除音效；可單獨測試 `paplay /usr/share/sounds/freedesktop/stereo/dialog-error.oga`。

若再遇凍結，記下最後顯示的安裝階段、是否已登出／登入、是否已手動啟用或部署 Rime，以及桌面、Fcitx5／Rime／套件版本。保留安裝 log，並在恢復後比對 `journalctl --user -b`、`/var/log/apt/history.log` 及 `/var/log/dpkg.log`（系統有提供時）。未取得這些證據前，不把問題定性為 Rime 核心或客製 Lua 的故障。

候選窗字體、大小、直式／橫式排列及主題，仍由 Fcitx5 設定介面自行調整。
