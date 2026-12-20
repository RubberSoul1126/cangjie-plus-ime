# 倉頡三繁體版 13K

以 Rime 製作的繁體倉頡三輸入方案，提供 Windows 小狼毫、Android 小企鵝與 Linux Fcitx5 版本。
採用已定稿的 13K 字庫，支援 z／* 萬用碼、中文字根提示；Windows 與 Android 另含繁中聯想。

## 目前版本

| 平台 | 版本 | 狀態 |
| --- | --- | --- |
| Windows | v1.07 | 正式版，Caps Lock 誤按保留組字，大寫狀態可正常輸入倉頡與選字 |
| Android | v1.07 | 正式版，升級小麥＋新酷音台灣繁體聯想詞庫、每頁 8 字候選與主鍵盤數字／標點下滑對齊 |
| Linux | v1.06.1 | 正式版，一鍵安裝包，含提交預覽、頂端純字根顯示與 Fcitx5 統一中英切換 |

版本對照與 Git 還原標籤見 [版本紀錄](docs/VERSIONS.md)。
安裝步驟見 [Windows 說明](docs/windows-install.txt)、[Android 說明](docs/android-install.txt) 及 [Linux 說明](linux/README.md)。

## 修改程式的位置

| 目錄 | 內容 |
| --- | --- |
| `shared/` | 共用 13K 字庫、萬用碼搜尋與索引、繁中聯想詞庫 |
| `windows/rime/` | Windows 設定、平台 Lua、錯碼聲音 |
| `android/rime/` | Android 設定、平台 Lua、字根回顯 |
| `android/fcitx/` | 手機倉頡字根鍵盤（含符號數字層）、中英文清單、`rime.conf` 與字級設定 |
| `android/shared_prefs/` | 手機小企鵝鍵距、鍵盤高度與外觀偏好 |
| `android/metadata.json` | Android 匯入包的版本與套件標記 |
| `linux/` | Linux Fcitx5 / Rime 一鍵安裝腳本、`fcitx5/rime.conf`、倉頡方案與說明 |
| `tools/` | 打包、引擎驗證及聲音 DLL 原始碼 |
| `third_party/` | 外部資料、對應來源與授權 |
| `docs/` | 安裝、版本及歷史紀錄 |
| `dist/` | 打包產出的 ZIP |

`shared/` 與 Windows／Android 的 `rime/` 目錄由打包工具合併為可安裝的檔案結構。
`linux/` 為獨立一鍵安裝包來源（含 `install.sh`、`fcitx5/rime.conf` 與 `rime/`，無 Windows DLL、暫不啟用聯想詞）。
共用資料中的 `predict-zht.db` 在 Android 包內採用 `predict.db` 名稱。
Android 包內的 `external/config/` 提供倉頡字根鍵盤，輸入法清單預設使用 `rime` 並啟用 `keyboard-us`。
Windows 完整包另包含 `third_party/weasel-data/data/` 的部署相依資料。

## 打包

以 Python 3 執行下列指令。

```powershell
python tools/package_release.py --platform windows
python tools/package_release.py --platform android
```

產物會寫入 `dist/`，每個 ZIP 內包含檔案 SHA256 清單。
Windows 上字後的字根由 `windows/rime/lua/cj_committed_roots.lua` 放入原候選窗顯示。
方案內的版本欄位決定封裝檔名。Android 的 `metadata.json` 也需使用相同版號。
`dist/` 已由 Git 排除，正式封裝可於發佈時作為 GitHub Release 附件保存。

## 引擎驗證

將 ZIP 內的 Rime 內容解壓至獨立測試資料夾，再執行 `tools/check_prediction.py`。
Windows 引擎與 Android 手機分別驗證各自的輸入介面。

```powershell
python tools/check_prediction.py --user-dir C:\Temp\rime-test --install-dir "C:\Program Files\Rime\weasel-0.17.4" --initial-state on --all-predictions --root-preview
```

上例用於 Android 字根提示方案的電腦端引擎驗證。
Windows v1.07 使用 `--initial-state off --all-predictions --candidate-roots --shift-commit --caps-lock`。

## 後續功能

使用者決定留待下一次主要更新的功能記錄於 [後續功能](docs/TODO.md)。

## 資料來源

13K 字庫的來源註記位於 `shared/cangjie_trad13053.dict.yaml`。
聯想詞庫的來源、對應 TSV 與授權位於 `third_party/rime-predict-zh/`（Windows）與 `third_party/tw-predict/`（Android v1.07 小麥＋新酷音台灣繁體版）。
Windows 部署相依資料的來源與授權位於 `third_party/weasel-data/`。
