# 倉頡三繁體版 13K 歷史交接紀錄

本檔保存 2026-11-16 目錄整理前的交接內容。
其中的 releases/ 與根目錄來源路徑屬於當時的工作目錄，可由對應 Git 歷史取回。
目前使用的來源、封裝位置與提交狀態見 VERSIONS.md。

Windows 與 Android 共用一個 Git 儲存庫，以平台標籤和發佈目錄分別保存穩定版本。
各平台可以獨立更新。版本號相同時，代表沿用相同的倉頡功能基準，平台設定與封裝方式依各自目錄保存。

## 平台版本

| 平台 | 版本與狀態 | Git 標籤 | 來源與還原位置 |
| --- | --- | --- | --- |
| Windows | v1.05.1，已成功使用版本之版號修正 | 待提交，既有標籤為 `windows/v1.5.1` | 根目錄 Windows 來源及 `releases/v1.05.1-windows-full/Rime/`、完整 ZIP |
| Windows | v1.05，使用者確認跨視窗同步可用，完整備份版 | `windows/v1.05` | 根目錄 Windows 來源及 `releases/v1.05-windows-full/Rime/`、完整 ZIP |
| Windows | v1.04.1，先前穩定基準 | `windows/v1.04.1`，既有 `v1.04.1` 也保留 | 提交 `a02ccdc` 的根目錄設定、字庫、`lua/`、`sounds/` |
| Android | v1.05.1，已成功使用的正式匯入版之版號修正 | 待提交，既有標籤為 `android/v1.5.1` | `releases/v1.05.1-android-import/package/` 及對應 Import ZIP |
| Android | v1.04.1 Import1，使用者確認匯入成功並可使用 | `android/v1.04.1-import1` | `releases/v1.04.1-android-import1/package/` 及對應 Import1 ZIP |

舊版 Android v1.04.1 Import1 的方案版本識別為 `1.04.1-android-test1`。
其成功使用的 Import1 ZIP 與平台標籤記錄當時的實測狀態。

## Android 成功匯入包

檔案為 `releases/Traditional_Cangjie3_13K_Android_v1.04.1_Import1.zip`。
此穩定安裝包以個別指定方式納入 Git，方便直接取回當時成功使用的檔案。

SHA256 為 `9823066b756a1b68b46ebbb4d1fdd5d3f5492ce9c57c72b70744e0bec62abf89`。

ZIP 根目錄有 `metadata.json` 和 `external/data/rime/`。
透過小企鵝「進階 → 匯入使用者資料」安裝，再執行 Rime 部署。
Android 以原生 speller 處理錯碼清除，提示音採靜音。

早期 `releases/v1.04.1-android-test1/` 是手動複製封裝，使用者遭遇 Android 儲存目錄限制，已停止採用該安裝方式。

## 後續更新方式

1. 功能調整先以測試版保存，列明適用平台。
2. 共用的字庫、萬用碼索引與 Lua 若有修改，分別檢查兩個平台的需要。
3. 使用者確認某平台可用後，提交該平台版本，再建立 `windows/版本` 或 `android/版本` 標籤。
4. 每次發佈使用新目錄及新檔名，保留先前穩定包。
5. 發佈目錄包含該平台的確切檔案。平台標籤所在提交也可能保有另一平台的舊版，因此還原時依照上表選取來源位置。

Android 發佈內容獨立保存在平台目錄中，後續 Windows 根目錄改動會在重新封裝 Android 時另外套用。
Windows 的錯碼聲音 DLL 與小狼毫外觀設定各由 Windows 版本管理。

## Windows v1.05 完整備份

完整封裝為 `releases/Traditional_Cangjie3_13K_Windows_v1.05_Full.zip`。
其中 `Rime/` 包含主字庫、方案設定、所有使用中的 Lua、聲音、繁中聯想詞庫，
以及從目前小狼毫資料目錄取得的標點、拼音反查、筆畫與 OpenCC 基礎資料。
`Source/` 保存提示音 C 原始碼及整合驗證程式，`third_party/` 保存外部來源與授權紀錄。
此版的預設聯想關閉，跨視窗同步使用者選擇，F4 每頁九項、倉頡候選每頁五字。
已從空的獨立使用者資料目錄執行部署與整合驗證。
在已安裝小狼毫與所需 Rime 元件的電腦，可將 `Rime/` 的內容複製到使用者資料目錄後重新部署。

## Windows v1.05.1 完整備份

2026-11-16 依使用者確認，將原先的 `1.5.1` 修正為 `1.05.1`，延續 v1.05 的編號格式。
封裝為 `releases/Traditional_Cangjie3_13K_Windows_v1.05.1_Full.zip`。
將 predictor/max_candidates 從 5 改為 0，顯示詞庫全部可用聯想。
例如「我」有九筆，每頁五個。一般倉頡候選每頁五字，Windows 初始聯想關閉。
使用者於 2026-11-15 確認此版實測成功，當時版號為 v1.5.1。
功能的原始提交為 `6f364ce`，既有還原標籤為 `windows/v1.5.1`。
版號修正待提交後建立 `windows/v1.05.1`。
封裝包含完整方案、13K 字庫、Lua、聲音、繁中聯想詞庫及重新部署所需的基礎資料。
原本的 windows/v1.05 標籤與完整封裝可供取回上一個穩定版本。

## Android v1.05.1 正式匯入版

封裝為 `releases/Traditional_Cangjie3_13K_Android_v1.05.1_Import.zip`。
使用者已確認 Import3 在手機測試成功，本版將其方案版本與封裝識別更新為 1.05.1。
手機顯示名稱為「倉頡三」，開啟 legacy_mode 使用完整繁中詞庫，聯想採全部可用候選。
Rime 候選每頁五個。匯入、重啟及部署步驟見封裝內的安裝說明。

實測成功的原始封裝為 `releases/Traditional_Cangjie3_13K_Android_v1.05_Import3_Test.zip`，
同時納入此版 Git 提交，供比對手機實測內容。
其 SHA256 為 `a55a5d852f142ee7ffe412b74ac6ef7e4952964becc40491335b2206f09150a0`。

## Android v1.05.2-test1 字根提示測試

封裝為 `releases/Traditional_Cangjie3_13K_Android_v1.05.2_Test1_Import.zip`。
來源為 `releases/v1.05.2-android-root-preview-test1/package/`。
候選字的完整字根移到即時組字區，確認單字後保留字根提示，直到下一次輸入。
以已部署的 `cangjie.reverse.bin` 查詢原有 13K 字庫，涵蓋完整碼、補全及萬用碼候選。
聯想關閉時使用零長度、空候選分段顯示提示，下一次按鍵先清除提示分段。
此版已完成 148 項電腦端獨立 Rime 驗證，使用者初步手機試用回報良好。
測試版識別為 `1.05.2-test1`，待使用者持續試用確認後再提交。
已成功使用的前版之既有還原標籤為 `android/v1.5.1`。

## Android v1.05 繁中聯想測試歷程

封裝為 `releases/Traditional_Cangjie3_13K_Android_v1.05_Import1_Test.zip`。
沿用已成功匯入的 metadata 及 external/data/rime 結構，包含完整倉頡方案與繁中聯想詞庫。
首次使用預設開啟聯想，既有開關選擇優先，Rime 候選每頁五字。
手機工具列及 Rime 方案選單的聯想開關，另外保存於執行時產生的 `cj_prediction_state.yaml`。
程式沿用 Windows v1.05 的候選提交、標點及英文切換處理，Android 使用原生 speller。
測試初期完成電腦端獨立 Rime 引擎驗證及匯入結構核對。
後續 Import3 已通過使用者手機實測，整理為 Android v1.05.1 正式版。

Import1 的手機實測已確認萬用碼、中文提示、候選預覽可用，聯想也會出現。
使用者回報「我」得到「來、己、在」，與封裝詞庫的內容不同，候選列亦有寬度不足情況。
後續依手機版本對應原始碼確認，該版本的 LevelDB 聯想模組預設使用學習資料庫，
前兩版缺少 legacy_mode，指定的靜態繁中詞庫因而未套用。

Import2 將 Android 的完整設定直接放入 cangjie.schema.yaml，空白 custom 會替換 Import1 patch。
聯想資料沿用相同的繁中二進位內容，以標準名稱 predict.db 安裝。
依使用者要求，方案顯示名稱縮短為「倉頡三」，內部版本為 1.05-android-import2-test。
短名稱封裝為 `releases/Traditional_Cangjie3_13K_Android_v1.05_Import2_ShortName_Test.zip`。
手機選項的操作說明改用小企鵝鍵盤工具列「更多」觸控入口。
使用者確認 Import2 的聯想內容差異仍存在。

## Android 實際環境與 Import3 修正

使用者截圖提供的環境為 POCO X6 Pro 5G，Android 16，
HyperOS 3.0.301.0.WNLTWXM.C11。
小企鵝為 0.1.3-436-g45ff6b22-release，Rime 外掛為 0.1.3-436-g45ff6b22。
完整提交為 45ff6b222f40648be3ec66ff997d0dd138b3a505，截圖建構時間為 2026-09-09 17:40:10。
來源的 FX flavor 使用 org.fcitx.fcitx5.android.fx，匯入器接受標準套件名稱的封裝。

該提交的授權清單列出 fxliang/librime-predict-leveldb 0c30981，
Rime 核心清單為 1.17.0-1d0df6e。CMake 的 Rime_VERSION 仍寫 1.12.0，
環境判斷須核對實際元件清單。

已核對 0c30981 的 README、predict_engine.cc/.h 及 predictor.cc。
legacy_mode 預設 false，使用 predictor/predictdb 指定的 predict.userdb。
legacy_mode=true 才從 predictor/db 載入靜態詞庫，並使用最近一次提交查詢。
這是前兩版指定 DB 未反映在聯想內容的設定缺漏。

Import3 加入 predictor/legacy_mode: true，沿用完整繁中 predict.db。
使用者希望手機能提供更多聯想，max_candidates 設為 0，採全部可用聯想。
例如「我」列出九筆，原有字根顯示 filter 沿用已使用的版本。
方案名稱為「倉頡三」，Rime 候選每頁五字，使用者已確認手機測試成功。
曾準備的文字詞料 Lua 轉換器草案已在本次查明原生相容模式後移除。

來源

- https://github.com/fcitx5-android/fcitx5-android/blob/45ff6b222f40648be3ec66ff997d0dd138b3a505/plugin/rime/licenses/libraries/librime-predict-leveldb.json
- https://github.com/fxliang/librime-predict-leveldb/blob/0c30981/README.md
- https://github.com/fxliang/librime-predict-leveldb/blob/0c30981/src/predict_engine.cc
- https://github.com/fxliang/librime-predict-leveldb/blob/0c30981/src/predict_engine.h

## 2026-11-16 版號格式修正

使用者確認沿用 `v1.05.1`、`v1.05.2` 的編號格式。
Windows 與 Android 原先標示 `v1.5.1` 的正式版統一整理為 `v1.05.1`。
本次 Android 字根提示測試版修正為 `v1.05.2 Test1`。
對應方案版本欄位、封裝名稱、說明及檔案雜湊一併更新。

| 舊識別 | 正式使用的識別 |
| --- | --- |
| `windows/v1.5.1` | `windows/v1.05.1`，待提交後建立 |
| `android/v1.5.1` | `android/v1.05.1`，待提交後建立 |
| Android `v1.5.2 Test1` | `android/v1.05.2-test1`，待試用確認後提交 |

原標籤與原封裝保存當時的歷史紀錄，後續發佈採用補零後的版號。
使用者要求 Windows 保留版號統一的調整，Android v1.05.2 Test1 持續試用後再做 Git commit。
