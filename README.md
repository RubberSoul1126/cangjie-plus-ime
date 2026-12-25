# 倉頡+ 輸入法

**Cangjie+ Input Method**

倉頡+ 是一套繁體倉頡輸入法，以開源輸入法引擎 Rime 打造，針對 Windows（小狼毫）、Linux（Fcitx5）與 Android（Fcitx5 FX）提供各自的設定與安裝包。

倉頡+ 輸入法保留微軟倉頡三代的拆字習慣，再補上傳統倉頡輸入缺乏的現代升級——預設採用 13,149 字（原 13,068 繁體字搭配台灣與日韓常見人名補字）、排除異體與生僻字的字碼表，大幅減少重碼選字的困擾，需要冷門字時也能透過設定選單切換擴充字庫；支援 `Z`／`*` 萬用字元與常用字優先排序，搭配完整字根提示與注音反查，並提供全形標點與字根聯想詞功能，讓倉頡打得快、不怕忘碼、也能跨平台延續同樣的習慣。

## 主要特色

- **繁體常用字表，排除異體與生僻字干擾（支援切換擴充字庫）**\
  預設收錄 13,149 個以繁體為主的常用漢字與常見人名／生活補字，並固定候選順序。排除大量冷門的異體字與生僻字後，打倉頡拆字時不會再跳出一排生僻字，日常輸入更俐落；需要打冷門人名或生僻字時，可在 Windows／Linux 按 `F4`、或在 Android 從 Rime 設定選單切換至擴充字庫（常用字仍優先排在前列，同樣支援萬用碼）。

- **`Z` 和 `*` 都能當萬用字元**\
  只要記得首碼與尾碼，就能用一個萬用字元代替中間忘記的一段字根。前後多記得幾碼，也可以照原順序補上，縮小搜尋範圍。例如「贏」可用 `yzn`、`yrzn` 或 `y*bn` 找到。

- **萬用碼優先顯示常用字**\
  以教育部的 4,808 個常用字為優先，再參考字頻排序。Windows 和 Linux 會隨輸入即時更新候選字，首頁五個位置優先顯示最常用的符合結果，減少翻頁找字。 [教育部常用字表](https://language.moe.gov.tw/material/info?m=9fe3ff5a-5a8c-4817-9e60-6337dd55a509)

- **找字、選字時都能看完整字根（三平台皆支援注音反查）**\
  萬用碼候選會提示完整拆法，確認單字後也能回顯字根，方便邊打邊記。Windows 與 Linux 支援單按 `` ~ ``（`Esc` 下方）進入注音反查字根：未按聲調前即時顯示注音與 `⇧1–⇧5` 候選（可用 `Shift+1–5`、`Enter` 或 `↓`/`Tab` 搶先選字），輸入聲調後自動切換成 `1–5` 選字，並標註擴充字庫字根。Android 則內建 5 列注音反查虛擬鍵盤（點 `?123` → `注` 進入），將即時注音與完整字根顯示在候選列上方的提示區，讓橫向候選列留出更多空間，點選上字後同樣會回顯字根。

- **選字、錯碼與中英切換更順手**\
  桌面版可用空白鍵或 Enter 確認候選，接著按逗號或句號也能上字並再輸出標點。打錯碼時會清除錯碼並播放柔和短提示音。組字中按左右 Shift會先確認目前的中文字，再切到英文。

- **標點直接用鍵盤選**\
  按鍵盤上的標點鍵，可輸入或選擇對應的全形符號。在 Windows 和 Linux 上，**單按 `Z` 就能開啟常用標點選單**。

- **手機也能用字根鍵盤與台灣口語聯想詞**\
  Android 版提供倉頡字根鍵盤和台灣繁體口語下一詞聯想，Windows 與 Linux 版也可透過 `F4` 設定選單隨時開關同一套口語聯想詞庫。

## 常用按鍵速查（Windows／Linux）

| 按鍵                    | 功能說明                                                          |
| --------------------- | ------------------------------------------------------------- |
| `Z` 或 `*`（組字中）        | 萬用字元查字（例：`yzn`、`yr*bn` 查「贏」），依常用字優先並顯示字根                      |
| 單按 `Z`                | 開啟常用全形標點選單（亦保留 `ZX` 符號碼）                                      |
| 單按 `` ~ ``鍵（`Esc` 下方） | 進入注音反查字根功能（未按聲調 `⇧1–⇧5`、按聲調或 `↓`/`Tab` 轉 `1–5`；連按兩下出 `` ` ``） |
| `F4`                  | 開啟設定選單：可切換「常用／擴充字庫」與「關閉／開啟聯想」                                 |
| 左右 `Shift`（Windows）  | 組字中先確認目前反白字，再切換中英文（Linux 由 Fcitx5 管理切換）                              |

## 下載與安裝

請前往 [Releases 下載頁](https://github.com/RubberSoul1126/cangjie-plus-ime/releases)，依你使用的裝置下載對應的安裝壓縮檔（ZIP）。

| 系統平台 | 最新版本 | 下載檔名 | 完整安裝說明 |
| --- | --- | --- | --- |
| Windows（小狼毫） | v1.08 | `CangjiePlus_Windows_v1.08.zip` | [Windows 說明](docs/windows-install.txt) |
| Linux（Fcitx5） | v1.08 | `CangjiePlus_Linux_v1.08.zip` | [Linux 說明](linux/README.md) |
| Android（小企鵝 FX） | v1.08 | `CangjiePlus_Android_v1.08.zip` | [Android 說明](docs/android-install.txt) |

### Windows 安裝方式
解壓 `CangjiePlus_Windows_v1.08.zip` 後，雙擊資料夾內的 **`install.bat`** 即可自動完成安裝與部署。
- 尚未安裝小狼毫時，腳本會提示透過 Windows 內建 `winget` 一鍵安裝，或幫你開啟 [小狼毫下載頁](https://github.com/rime/weasel/releases)。
- 若電腦已有舊版或個人 Rime 設定，覆寫前會自動備份。
- 首次執行若跳出 Windows SmartScreen 藍框提示，點選「其他資訊 → 仍要執行」即可；手動安裝與 `Ctrl+Space` 設定見 [Windows 說明](docs/windows-install.txt)。

### Linux 安裝方式
解壓 `CangjiePlus_Linux_v1.08.zip` 後，在該資料夾開啟終端機，以一般使用者執行 `bash install.sh`（不要加 `sudo`）。
- 腳本會自動檢查 Fcitx5／Rime／Lua 所需套件、備份將更新的檔案，並保留你原本的 Fcitx5 設定。
- **首次安裝**：登出再重新登入，加入「中州韻（Rime）」後重新部署並選擇「倉頡+」。
- **從舊版更新**：直接切到 Rime，從系統匣點「Rime → 重新部署」即可。詳細步驟見 [Linux 說明](linux/README.md)。

### Android 安裝方式
請先在手機安裝支援自訂鍵盤的 Fcitx5 Android FX 與 Rime 外掛（已有小企鵝設定時請先匯出備份）。
- 開啟 App 的 **「進階 → 匯入使用者資料」**，直接選擇下載好的 `CangjiePlus_Android_v1.08.zip`（不用解壓）。
- 依提示重啟並部署 Rime 後，切換選擇「倉頡+」即可使用（內含倉頡字根鍵盤、全形 `。` 鍵、符號數字層、5 列注音反查鍵盤、擴充字庫與台灣口語聯想詞）。詳細步驟見 [Android 說明](docs/android-install.txt)。


## 已測試環境

| 平台 | 已測試的組合 |
| --- | --- |
| Windows | x64 小狼毫 0.18.0，Rime 1.18.0 |
| Linux | Linux Mint 22.3、Cinnamon／X11、Fcitx5-Rime 5.1.4、Rime 1.10.0 |
| Android | Fcitx5 Android FX `0.1.3-436-g45ff6b22-release`，Rime 1.17.0 |

Linux 安裝腳本依 Mint／Ubuntu 的套件管理方式檢查相依套件。手動安裝與其他桌面環境的注意事項見 [Linux 說明](linux/README.md)。

## 版本紀錄與資料來源

- 各平台的變更與 Git 還原標籤見 [版本紀錄](docs/VERSIONS.md)。
- 13K 基礎字表轉自 `cj3-13053.txt`，現有檔頭記錄的來源為「倉頡平台 2022／倉頡之友」[字表來源註記](shared/cangjie_trad13053.dict.yaml#L1-L5)；常用人名／生活補字與擴充字庫取自 `Arthurmcarthur/Cangjie3-Plus`（`cj3-30000.txt`）。
- 三平台共用同一套台灣繁體口語聯想詞庫（小麥注音詞彙搭配 OpenSubtitles 台灣繁體字幕詞頻統計）。 [聯想詞庫來源](third_party/tw-predict/SOURCE.txt)
- 三平台附帶的部署與注音反查基礎資料另有來源與授權說明。 [部署資料來源](third_party/weasel-data/Weasel_DATA_SOURCE.txt) · [隨附授權](third_party/weasel-data/Weasel_LICENSE.txt)

<details>
<summary>原始碼與打包</summary>

`shared/` 放共用字表與萬用碼，平台設定分別在 `windows/rime/`、`android/` 和 `linux/`。

在專案根目錄以 Python 3 執行下列指令，可將各平台的 ZIP 寫入 `dist/`。

```text
python tools/package_release.py --platform windows
python tools/package_release.py --platform linux
python tools/package_release.py --platform android
```

Linux 安裝包以 `linux/` 目錄內的安裝腳本、設定與方案檔組成。各平台發行包內附 `SHA256SUMS.txt`。

引擎與安裝檢查見 [Rime 驗證工具](tools/check_prediction.py) 與 [Linux 安裝檢查](tools/check_linux_installer.sh)。

</details>
