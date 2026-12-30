# 倉頡+ 輸入法

**Cangjie+ Input Method**

倉頡+ 是一套專為繁體中文打造的現代倉頡輸入法，支援 **Windows**、**Linux** 與 **Android** 三平台。

它保留微軟倉頡三代的拆字習慣，再補上傳統倉頡缺乏的實用升級——預設採用 13,149 個常用漢字（搭配台灣與日韓常見人名生活補字）、排除異體與生僻字干擾，需要冷門字時也能隨時按 `F4` 切換擴充字庫；支援 `Z`／`*` 萬用字元與教育部常用字優先排序，搭配 `［字根］`／`+ 字根` 即時提示、注音反查字根、台灣口語聯想詞，以及內建 5 套深色圓角配色與即時外觀調整，裝好即可順手打字。

## 主要特色

- **繁體常用字表，排除異體與生僻字干擾**\
  預設收錄 13,149 個以繁體為主的常用漢字與常見人名／生活補字，固定候選順序，大幅減少重碼翻頁；遇到冷門生僻字時，可按 `F4` 切換擴充字庫，或直接用注音反查。

- **`Z` 和 `*` 都能當萬用字元，並依常用字優先排序**\
  只要記得首碼與尾碼，就能用 `Z` 或 `*` 代替中間忘記的字根（例如 `yzn`、`yrzn` 或 `yr*bn` 查「贏」）。候選順序以 [教育部常用字表](https://language.moe.gov.tw/material/info?m=9fe3ff5a-5a8c-4817-9e60-6337dd55a509) 4,808 字為優先，減少翻頁找字。

- **找字、選字、上字都有完整字根提示，忘碼可用注音反查**\
  候選區以全形方括號 `［字根］` 與 `+ 字根` 區分標示拆法，上字後即時回顯字根；忘記拆法時，三平台皆支援注音反查倉頡字根。

- **設定選單與 5 套深色配色（Windows／Linux）**\
  不需另開設定視窗，按 `F4` 就能原地即時調整字庫模式、聯想詞、每頁候選字數（5～9 字）、字體大小（預設 15pt）、標準／粗體、5 套「柔彩字根」配色（預設靛灰杏橘）與繁簡輸出。

- **微軟倉頡空白鍵、錯碼提示音與中英切換**\
  獨碼自動上字、多候選空白鍵上首字、錯碼自動清除並播放柔和提示音；Windows 版組字中按左右 `Shift` 會先確認目前中文字再切英文，亦可直接點擊工作列 `中`／`A` 圖示切換（Linux 版沿用 Fcitx5 切換熱鍵）。

- **手機也能用字根鍵盤與台灣口語聯想詞**\
  Android 版內建倉頡字根鍵盤、注音反查虛擬鍵盤與台灣繁體口語下一詞聯想；桌面版亦可透過 `F4` 隨時開關同一套口語聯想詞庫（預設關閉）。

## 常用按鍵速查（Windows／Linux）

| 按鍵                     | 功能說明                                                                      |
| ---------------------- | ------------------------------------------------------------------------- |
| `Z` 或 `*`（組字中）         | 萬用字元查字（例：`yzn`、`yr*bn` 查「贏」），依常用字優先並顯示 `［字根］`                             |
| 單按 `Z`                 | 開啟常用全形標點選單（亦保留 `ZX` 符號碼）                                                  |
| 單按 `` ~ `` 鍵（`Esc` 下方） | 進入注音反查字根（未按聲調 `⇧1–⇧5`，按聲調或 `↓`/`Tab` 轉 `1–5`；連按兩下出 `` ` ``）               |
| `F4`                   | 開啟倉頡+ 一層式設定選單：字庫、聯想詞、候選字數、字體大小、標準／粗體、5 套配色、繁簡輸出（方向鍵／數字／滑鼠即時調整，按 `Esc` 關閉） |
| 左右 `Shift`（Windows）    | 組字中先確認目前反白字，再切換中英文；亦可點擊工作列 `中`／`A` 圖示（Linux 沿用 Fcitx5 切換熱鍵）                         |

## 虛擬鍵盤與功能速查（Android）

| 位置／操作            | 功能說明                                                  |
| ---------------- | ----------------------------------------------------- |
| 倉頡主鍵盤            | 顯示倉頡字根，26 鍵下滑副字元對齊數字與常用標點；左下保留 `,`（長按進表情符號），右下為全形 `。` |
| `Z` 或 `*`（組字中）   | 萬用字元查字，依常用字優先，並於上方顯示第一候選字的完整字根                        |
| `?123` → **`注`** | 進入**注音反查字根鍵盤**（空白鍵＝一聲），可連續反查多字；點左下 `倉` 或 `?123` 返回    |
| 設定選單             | 可隨時切換「常用／擴充字庫」與「開啟／關閉聯想」（首次使用聯想預設開啟，每頁 8 格）           |

## 下載與安裝

請前往 [Releases 下載頁](https://github.com/RubberSoul1126/cangjie-plus-ime/releases)，依你使用的裝置下載對應的安裝包。

| 系統平台                            | 最新版本      | 下載檔名                                                 | 詳細說明                                   |
| ------------------------------- | --------- | ---------------------------------------------------- | -------------------------------------- |
| Windows（x64）                    | v1.1 Beta | `CangjiePlus_Windows_v1.1-beta_x64.zip`              | [Windows 說明](windows/native/README.md) |
| Linux（Ubuntu 24.04 / Mint 22.x） | v1.1 Beta | `fcitx5-cangjie-plus_1.1-beta_ubuntu24.04_amd64.deb` | [Linux 說明](linux/native/README.md)     |
| Linux（Debian 12）                | v1.1 Beta | `fcitx5-cangjie-plus_1.1-beta_debian12_amd64.deb`    | [Linux 說明](linux/native/README.md)     |
| Android（arm64）                  | v1.08     | `CangjiePlus_Android_v1.08.zip`                      | [Android 說明](android/README.md)        |

### Windows 安裝方式
1. 下載並完整解壓 `CangjiePlus_Windows_v1.1-beta_x64.zip`（請勿直接在壓縮檔內雙擊）。
2. 雙擊資料夾內的 **`Install.cmd`**，並在系統權限視窗點選「是」。
3. 安裝完成後，**登出並重新登入 Windows**。
4. 按 **`Win + 空白鍵`** 選擇 **「倉頡+」** 即可開始打字。
- 欲移除時，切回其他輸入法後雙擊 **`Remove.cmd`** 即可。詳細操作與 `settings.ini` 進階微調見 [Windows 說明](windows/native/README.md)。

### Linux 安裝方式
1. 依發行版下載對應的 `.deb` 安裝包（Ubuntu 24.04／Linux Mint 22.x 或 Debian 12），雙擊安裝或於終端機執行：
   ```bash
   sudo apt install ./fcitx5-cangjie-plus_1.1-beta_*.deb
   ```
2. **登出並重新登入桌面**（或右鍵系統匣 Fcitx5 → 重新啟動）。
3. 開啟 **Fcitx5 設定**（`fcitx5-configtool`），從右側加入 **「倉頡+」** 即可開始打字（首次啟用會自動套用預設深色配色，不需額外設定）。
- 其他發行版（Fedora／Arch 等）原始碼編譯與移除方式見 [Linux 說明](linux/native/README.md)。

### Android 安裝方式
請先在手機下載並安裝以下兩個 APK（已有設定時請先匯出備份）：
- **Fcitx5 Android FX 主程式（arm64）**：[點此下載 APK](https://github.com/dhangonge/fcitx5-android-fx-continued/releases/download/0.1.3-Vega-2/org.fcitx.fcitx5.android-0.1.3-Vega-2-0-g3bb9fff8-arm64-v8a-release.apk)
- **Rime 外掛（arm64）**：[點此下載 APK](https://github.com/dhangonge/fcitx5-android-fx-continued/releases/download/0.1.3-Vega-2/org.fcitx.fcitx5.android.plugin.rime-0.1.3-Vega-2-0-g3bb9fff8-arm64-v8a-release.apk)
- 開啟 App 的 **「進階 → 匯入使用者資料」**，直接選擇下載好的 `CangjiePlus_Android_v1.08.zip`（不用解壓）。
- 依提示重啟並部署後，切換選擇「倉頡+」即可使用。詳細步驟見 [Android 說明](android/README.md)。

## 已測試環境

| 平台      | 已測試的環境                                                          |
| ------- | --------------------------------------------------------------- |
| Windows | Windows 11 x64（v1.1 Beta）                                       |
| Linux   | Linux Mint 22.3（Cinnamon／X11）、Ubuntu 24.04、Debian 12（v1.1 Beta） |
| Android | Fcitx5 Android FX `0.1.3-Vega-2`（v1.08）                         |

## 版本紀錄、資料來源與開源授權

- 各平台的歷史變更與 Git 還原標籤見 [版本紀錄](docs/VERSIONS.md)。
- **核心引擎與介面授權**：
  - 本專案底層核心採用開源輸入法引擎 **Rime（中州韻 / `librime`）**（BSD 3-Clause License）。
  - Windows 版內附之 `rime.dll` 執行期組件與三平台隨附的基礎預設設定、標點與 OpenCC 資料取自開源專案 **小狼毫（Weasel）** 發行版，Windows TSF 原生介面實作亦參考其開源範例；發行包內均隨附完整授權條款（GPLv3 / BSD），詳見 [部署資料來源](third_party/weasel-data/Weasel_DATA_SOURCE.txt) 與 [隨附授權](third_party/weasel-data/Weasel_LICENSE.txt)。
  - Linux 版以獨立原生外掛架構整合於開源輸入法框架 **Fcitx5**（LGPL-2.1+），不共用也不干擾系統既有之 `fcitx5-rime` 設定。
- **字表與詞庫來源**：
  - 13K 基礎字表轉自 `cj3-13053.txt`，現有檔頭記錄的來源為「倉頡平台 2022／倉頡之友」[字表來源註記](shared/cangjie_trad13053.dict.yaml#L1-L5)；常用人名／生活補字與擴充字庫取自 `Arthurmcarthur/Cangjie3-Plus`（`cj3-30000.txt`）。
  - 三平台共用同一套台灣繁體口語聯想詞庫（小麥注音詞彙搭配 OpenSubtitles 台灣繁體字幕詞頻統計）。[聯想詞庫來源](third_party/tw-predict/SOURCE.txt)

<details>
<summary>原始碼與建置打包</summary>

`shared/` 放共用字表與萬用碼；Windows 與 Linux 原生程式位於 `windows/native/` 與 `linux/native/`，方案設定位於 `windows/rime/`、`linux/rime/` 與 `android/`。

```text
# Windows x64 原生版（需 Visual Studio C++ x64 工具與 Python 3）
python windows/native/build.py --rime-dll "C:\Program Files\Rime\weasel-0.18.0\rime.dll" --self-test

# Linux 原生 .deb（Ubuntu 24.04 / Debian 12）
bash linux/native/package-deb.sh ubuntu24.04 dist

# Android 匯入包
python tools/package_release.py --platform android
```

</details>
