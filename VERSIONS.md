# 倉頡三繁體版 13K 版本管理

Windows 與 Android 共用一個 Git 儲存庫，以平台標籤和發佈目錄分別保存穩定版本。
各平台可以獨立更新。版本號相同時，代表沿用相同的倉頡功能基準，平台設定與封裝方式依各自目錄保存。

## 平台版本

| 平台 | 版本與狀態 | Git 標籤 | 來源與還原位置 |
| --- | --- | --- | --- |
| Windows | v1.5.1，解除聯想總數上限，完整備份版 | `windows/v1.5.1` | 根目錄 Windows 來源及 `releases/v1.5.1-windows-full/Rime/`、完整 ZIP |
| Windows | v1.05，使用者確認跨視窗同步可用，完整備份版 | `windows/v1.05` | 根目錄 Windows 來源及 `releases/v1.05-windows-full/Rime/`、完整 ZIP |
| Windows | v1.04.1，先前穩定基準 | `windows/v1.04.1`，既有 `v1.04.1` 也保留 | 提交 `a02ccdc` 的根目錄設定、字庫、`lua/`、`sounds/` |
| Android | v1.04.1 Import1，使用者確認匯入成功並可使用 | `android/v1.04.1-import1` | `releases/v1.04.1-android-import1/package/` 及對應 Import1 ZIP |

Android 方案內容的版本識別仍是 `1.04.1-android-test1`。
成功使用的 Import1 ZIP 及其內部檔案保留原樣，平台標籤記錄其實測狀態。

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

## Windows v1.5.1 完整備份

版本號採用使用者指定的 1.5.1。
封裝為 `releases/Traditional_Cangjie3_13K_Windows_v1.5.1_Full.zip`。
將 predictor/max_candidates 從 5 改為 0，顯示詞庫全部可用聯想。
例如「我」有九筆，每頁五個。一般倉頡候選每頁五字，Windows 初始聯想關閉。
封裝包含完整方案、13K 字庫、Lua、聲音、繁中聯想詞庫及重新部署所需的基礎資料。
原本的 windows/v1.05 標籤與完整封裝可供取回上一個穩定版本。
