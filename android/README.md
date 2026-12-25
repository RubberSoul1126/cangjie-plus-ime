# 倉頡+ Android v1.08 安裝與使用說明

適用於支援自訂鍵盤（`TextKeyboardLayout.json`）的 **Fcitx5 Android FX** 與 Rime 外掛（已測試環境：Fcitx5 Android FX `0.1.3-436-g45ff6b22-release`、Rime 1.17.0）。本包可用於首次安裝或從舊版更新，手機輸入法顯示名稱為 **倉頡+**。

## 一、安裝與更新

首次安裝時，請先在手機下載並安裝以下兩個 APK，並在 Android 系統設定中啟用小企鵝鍵盤。若已有個人小企鵝設定，建議先在「進階 → 匯出使用者資料」備份。

- **Fcitx5 Android FX 主程式（arm64）**：[點此下載 APK](https://github.com/dhangonge/fcitx5-android-fx-continued/releases/download/0.1.3-Vega-2/org.fcitx.fcitx5.android-0.1.3-Vega-2-0-g3bb9fff8-arm64-v8a-release.apk)
- **Rime 外掛（arm64）**：[點此下載 APK](https://github.com/dhangonge/fcitx5-android-fx-continued/releases/download/0.1.3-Vega-2/org.fcitx.fcitx5.android.plugin.rime-0.1.3-Vega-2-0-g3bb9fff8-arm64-v8a-release.apk)

1. 將 `CangjiePlus_Android_v1.08.zip` 放到手機（**不需要解壓縮**）。
2. 開啟小企鵝，進入 **「進階 → 匯入使用者資料」**，選取 `CangjiePlus_Android_v1.08.zip`。
3. 依畫面提示重新啟動小企鵝，接著執行 Rime 的 **「部署 / Deploy」**。
4. 切換至 **「倉頡+」**，確認鍵盤顯示倉頡字根即可開始使用（按地球鍵可切至英文 `keyboard-us`）。

## 二、虛擬鍵盤與功能速查

| 位置／操作            | 功能說明                                                                   |
| ---------------- | ---------------------------------------------------------------------- |
| 倉頡主鍵盤            | 顯示倉頡字根，26 鍵下滑副字元對齊數字與常用標點；保留左下 `,`逗點鍵，長按進入表情符號選單，右下顯示全形 `。` 句點鍵        |
| `Z` 或 `*`（組字中）   | 萬用字元查字（例：`yzn`、`yr*bn` 查「贏」），依常用字優先，並於上方顯示第一候選字的完整字根                   |
| 左下 `?123`        | 切換至 4 列符號層虛擬鍵盤；按`更多` -> 進另一層符號面板，按`倉`鍵 ->回倉頡鍵盤，按`注`鍵 ->進入注音反查字根模式的注音鍵盤 |
| `?123` → **`注`** | 進入**注音反查字根鍵盤**（空白鍵＝一聲），可連續反查多字；點左下 `倉` 或 `?123` 離開返回                   |
| Rime 設定選單        | 可隨時切換「常用／擴充字庫」與「開啟／關閉聯想」（首次使用聯想預設開啟，每頁 8 格）                            |

### 注音反查字根與字根提示說明

- **注音反查（按`?123`進入符號鍵盤，再按鍵盤右下方`注`鍵，進入注音反查字根）**：直接點選注音符號即可反查倉頡字根，未按聲調前即會列出候選字，補聲調可縮小範圍（聲調鍵可直接互切不需先刪）。上方提示列即時顯示注音與倉頡字根（如 `〔注音〕 ㄨㄛˇ  我〔竹手戈〕`，擴充字庫字標註 `（擴）`），下方橫向 8 格候選列維持乾淨純中文字，點選即上字並保留字根回顯。
- **即時與上字後字根提示**：一般倉頡組字時，上方提示列顯示輸入碼與目前候選字完整字根（如 `hqi 我〔竹手戈〕`），點選上字後字根會留在上方方便記憶，同時若開啟聯想會在下方接續顯示台灣繁體口語聯想詞。
- **聯想防誤送**：聯想待機時按空白、退格、Enter、數字、標點、全形 `。` 或地球鍵切英文，都會自動取消聯想而不誤送候選字。

## 三、手機驗收清單（可選）

1. 確認鍵盤空白鍵與輸入法選單顯示為 **倉頡+**，主鍵盤右下角顯示全形 `。`。
2. 輸入 `hqi`，確認上方顯示 `hqi 我〔竹手戈〕`，點選「我」後字根保留並帶出聯想（們、的、們的、是…）。
3. 測試常用人名補字（如 `ysg`「堃」、`grgr`「喆」、`djmo`「榢」）與萬用碼（`yzn`、`yr*bn`「贏」）。
4. 點左下 `?123` → 右下 **`注`** 進入 5 列注音反查鍵盤，打 `ㄨㄛˇ` 確認上方顯示 `〔注音〕 ㄨㄛˇ  我〔竹手戈〕`，點選上字後字根回顯正常；按左下 `倉` 返回倉頡主鍵盤。
5. 單獨按 `。` 以及打 `hqi` 後直接按 `。`，確認均輸出全形 `。`（`我。`）。
6. 從 Rime 選單切到「擴充」，測試擴充字庫（如 `wmgi`「国」、`hhlmo`「䠷」與萬用碼 `hhl*o`）。

## 四、還原與封裝內容

如需還原前版，重新匯入前版 Android 封裝包並重啟部署即可（前版 Git 還原標籤為 `android/v1.07.1`）。

<details>
<summary>主要檔案清單</summary>

- `README.md`：本說明文件
- `metadata.json`：匯入包中繼資料
- `external/config/TextKeyboardLayout.json`：倉頡主鍵盤（`default`）、符號數字層（`__layer__:sym`）與 5 列注音反查鍵盤（`__layer__:zhuyin`）
- `external/config/conf/rime.conf`、`external/config/profile`：輸入法清單（`rime`／`keyboard-us`）與切換防誤送設定（`SwitchInputMethodBehavior=Clear`）
- `external/data/inputmethod/rime.conf`：手機輸入法顯示名稱「倉頡+」
- `external/fonts/fontset.json`、`shared_prefs/org.fcitx.fcitx5.android_preferences.xml`：字級、鍵距、高度、直屏 8 格候選列與外觀偏好
- `external/data/rime/`：倉頡+ 方案、13,149 常用與名人補字表、獨立自足注音反查資料（`cj_zhuyin.*`）、台灣繁體口語聯想詞庫（`predict.db`）與 Lua 模組（`cj_input_roots.lua`、`cj_android_zhuyin.lua`、`cj_extended.lua`、`cj3_extended.tsv`、`cj_13k_star*`、`ms_cangjie_space.lua`）
- `third_party/tw-predict/`：聯想詞庫來源與授權說明
- `SHA256SUMS.txt`：本包所有檔案之 SHA-256 雜湊清冊

</details>
