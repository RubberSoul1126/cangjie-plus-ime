# 版本與平台對照

## 目前來源

| 平台 | 版本 | 來源 | 狀態 |
| --- | --- | --- | --- |
| Windows | v1.1.1 | `windows/native/`、`windows/rime/` 與 `shared/` | 獨立 x64 Windows TSF 輸入法，台灣繁體詞頻重碼排序、Direct2D／DirectWrite 深色候選窗（預設 15pt 粗體＋5 套「白字＋左側細亮條＋柔彩字根」配色，預設靛灰杏橘）、`［字根］` 與 `+ 字根` 提示、上字後字根回顯雙色與失焦／4 秒自動收起、一層式 7 項 `F4` 選單、`settings.ini` 即時熱重載，並修正 LINE PC（Qt）重複送鍵問題 |
| Linux | v1.1 | `linux/native/`、`linux/rime/` 與 `shared/` | 獨立 Fcitx5 外掛（`fcitx5-cangjie-plus`，不共用 `fcitx5-rime`），同步台灣繁體詞頻重碼排序、補齊 `essay.txt` 注音反查詞頻、上字後字根回顯雙色、一層式 7 項 `F4` 選單與 5 套深色主題（首次自動套用免下指令），提供 Ubuntu 24.04／Linux Mint 22.x 與 Debian 12 `.deb` |
| Android | v1.1 | `android/apk/`、`android/` 與 `shared/` | 單一獨立安裝 APK（`io.github.rubbersoul1126.cangjieplus`，內嵌 `librime`＋`essay.txt`＋完整倉頡+ 資料免匯入），統一深炭鍵盤＋5 套短名柔彩深色主題、上方 `［字根］` 雙色顯示、2 排倉頡+ 快捷選單（含每排 5～8 字與 5 套配色一鍵輪切）、聯想預設開啟 |

三平台共用已定稿的字庫（含台灣繁體詞頻重碼排序）、萬用碼索引與台灣繁體口語聯想詞庫（Windows／Android 採 `predict.db`，Linux 採純 Lua 載入同源 TSV）。
平台 Lua 分別處理各自的候選顯示、錯碼提示、開關保存及按鍵行為。

2026-12-31 Windows 熱修升級為 v1.1.1（標籤 `v1.1.1`，Linux 與 Android 沿用 v1.1）：
- **Windows (`windows/native/tip.cpp`)**：對齊小狼毫 `WeaselTSF` 的 `OnTestKeyDown`／`OnKeyDown` 狀態旗標去重機制（不再比對 `LPARAM/flags`），修正 LINE PC 等 Qt／IMM32 橋接應用程式每打一個字根就重複輸入兩次的問題。

2026-12-31 三平台同步升級為 v1.1 正式版（標籤 `v1.1`）：
- **共用字表（三平台同步）**：依台灣繁體語料（小麥注音＋台灣繁體字幕詞頻，零簡體語料偏差）優化 35 組重碼排序（如 `頻 顪 顏 → 頻 顏 顪`、`砍 歌 → 歌 砍`、`欠 久 → 久 欠`、`己 已 → 已 己`、`暉 暈 → 暈 暉`、`忝 懲 → 懲 忝`、`砅 泵 → 泵 砅`），維持固定順序不亂跳。
- **Windows (`windows/native/`)**：上字後字根回顯視窗升級為「白字＋柔彩 `［字根］`」雙色繪製（Direct2D 與 GDI 同步支援），版號定案為 `v1.1`（`CangjiePlus_Windows_v1.1_x64.zip`）。
- **Linux (`linux/native/`)**：補齊 `essay.txt` 修正獨立引擎注音反查常用字排序；上字後字根回顯同步改為「白字＋柔彩 `［字根］`」雙色顯示；`.deb` 套件版號升至 `1.1.0`（可直接覆蓋升級 `1.1.0~beta`）。
- **Android (`android/apk/`)**：首度推出單一獨立安裝 APK（`CangjiePlus_Android_v1.1_arm64.apk`，長期正式金鑰簽名），內嵌 `librime`、`essay.txt`、OpenCC 與首次免匯入自動初始化；實作統一深炭鍵盤＋5 套短名柔彩深色主題（預設靛灰杏橘）、上方 `［字根］` 雙色顯示、2 排倉頡+ 快捷選單（含每排 5～8 字與 5 套配色原地輪切），並隱藏外掛管理與上游更新檢查。

2026-12-30 Windows 與 Linux 獨立版定案為 v1.1-beta（標籤 `v1.1-beta`）：
- **Windows (`windows/native/`)**：獨立原生 x64 Windows TSF 輸入法，採雙進程架構（`CangjiePlusTip.dll` + `CangjiePlusEngine.exe`），完整整合 13,149 常用字＋81 生活人名補字、微軟倉頡空白鍵與錯碼提示音、萬用字元 `*`/`z`、注音反查字根、`［字根］` 全形方括號與 `+ 字根` 即時補全提示；Direct2D／DirectWrite 候選窗支援預設 15pt 粗體與 5 套「白字＋左側細亮條＋柔彩字根」深色主題（預設靛灰杏橘）；`F4` 一層式 7 項選單全部永久記憶於 `settings.ini` 並統一按 `Esc` 關閉。
- **Linux (`linux/native/`)**：獨立原生 Fcitx5 外掛（`fcitx5-cangjie-plus`），同樣採雙進程架構（`cangjieplus.so` + 獨立 `cangjie-plus-engine`），不依賴也不干擾 `fcitx5-rime`；同步一層式 7 項 `F4` 選單、5 套深色圓角主題（首次啟用自動套用免下指令）、柔彩字根著色、隱藏重複頂端組字列與 `settings.ini` 即時重載，提供 Ubuntu 24.04／Linux Mint 22.x 與 Debian 12 `.deb` 安裝包（GitHub Actions 自動建置並通過離線／IPC／實裝驗證）。

2026-12-25 Android 正式版升級為 v1.08（還原標籤 `android/v1.08`）：
- 統一手機輸入法顯示名稱與 Rime 方案名稱為「倉頡+」（`external/data/inputmethod/rime.conf` 與 `cangjie.schema.yaml`）。
- 同步 `shared/cangjie_tw_supplement.dict.yaml`（81 個台灣／日韓常見人名與生活補字，常用層合計 13,149 字，並同步收錄至萬用碼索引）與擴充字庫（`shared/lua/cj_extended.lua`＋`cj3_extended.tsv`，可於 Rime 選單切換「常用 ⇄ 擴充」，支援萬用碼與上方字根預覽／回顯）。
- `TextKeyboardLayout.json` 調整：主鍵盤保留 `,` 鍵長按表情符號選單、右下 `.` 鍵改為全形 `SymbolKey` `。`（並於 Lua 支援組字、萬用碼與聯想待機時直接上字並輸出全形 `。`）；第二層 `?123` 移除 `，`／`。` 並於空白鍵右側加入 `注` 鍵；新增第三層 5 列台灣標準注音反查虛擬鍵盤（`__layer__:zhuyin`）。
- 新增獨立自足 `cj_zhuyin.schema.yaml`／`cj_zhuyin.dict.yaml` 與 `android/rime/lua/cj_android_zhuyin.lua`：透過 Unicode 注音鍵碼直接觸發反查（與倉頡完全分離、不卡模式且可連查多字），上方提示列顯示 `〔注音〕 ㄨㄛˇ  我〔竹手戈〕`（擴充字標註 `（擴）`），橫向 8 格候選列維持純中文字，點選上字後保留字根回顯並可接續聯想。
- 三平台說明文件全面統一為 `windows/README.md`、`linux/README.md` 與 `android/README.md`（並移除舊版 `.txt` 說明檔），同步更新根目錄 `README.md`、`tools/package_release.py` 與 `tools/check_prediction.py`，已通過獨立引擎驗證與使用者手機實測驗收。

2026-12-25 Linux 正式版升級為 v1.08（還原標籤 `linux/v1.08`）：
- 同步 `cangjie_tw_supplement.dict.yaml`（常用層合計 13,149 字）與 F4 擴充字庫（`cj_extended.lua`＋`cj3_extended.tsv`，支援萬用碼與字根回顯）。
- 新增獨立自足的 `cj_zhuyin.schema.yaml`／`cj_zhuyin.dict.yaml`（相容 Rime 1.10.0、無額外相依套件且不覆寫既有 `bopomofo`）與 `cj_zhuyin_lookup.lua` 注音反查字根（融合版 `⇧1–⇧5` ↔ `1–5`）。
- 新增純 Lua 聯想模組 `cj_predict_linux.lua` 與同源台灣繁體口語詞庫 `cj_predict_tw.tsv`（4,549 字頭／78,127 條詞，免編譯 `librime-predict`，預設關閉，可於 `F4` 設定選單開關）。
- 更新 `linux/install.sh` 檔案清單、`linux/README.md` 與 `tools/package_release.py --platform linux` 封裝支援，並通過 Rime 引擎整合驗證與 `tools/check_linux_installer.sh` 隔離安裝檢查。

2026-12-25 Windows 正式版定為 v1.08（還原標籤 `windows/v1.08`）：
- 新增 `shared/lua/cj_zhuyin_lookup.lua` 與官方 `bopomofo`/`terra_pinyin` 注音反查：中文模式下單按 `~` 鍵（`Esc` 下方）顯示空白標籤的 `〔反查倉頡字根〕`（連按兩下輸出 `` ` ``）；未輸入聲調前即時顯示已打的注音符號與候選字根，編號動態切換為 `⇧1–⇧5`（支援 `Shift+1–5`、小鍵盤 `1–5`、`Enter` 或 `↓`/`Tab` 鎖定選字）；輸入聲調（空白為一聲）或鎖定後自動切換回 `1–5` 選字與 `-`/`=` 翻頁，並顯示常用層與擴充字庫（標註 `（擴）`）的完整倉頡字根；移除不再使用的 `luna_pinyin`。
- 新增 `shared/cangjie_tw_supplement.dict.yaml`（台灣／韓星／日星常用姓名與生活補字，含 `堃`、`喆`、`榢`、`珉`、`柾`、`堺`、`咲` 等，排在原 13K 順序之後並同步收錄至萬用碼索引，常用層合計 13,149 字）。
- 新增可於 `F4` 設定選單切換的擴充字庫（`shared/lua/cj_extended.lua`＋`cj3_extended.tsv`），常用模式零載入，擴充模式同時支援一般拆字、萬用碼（維持教育部常用字優先）與字根回顯。
- `windows/rime/lua/ms_cangjie_space.lua` 新增 `Ctrl+Space` 組字中上字並切英文支援（搭配將 Windows 系統熱鍵移開）。
- 移除舊版 `kenspc` 詞庫（`predict-zht.db` 與 `third_party/rime-predict-zh/`），Windows 與 Android 統一共用 `shared/predict.db`（小麥注音 70% ＋ OpenSubtitles 台灣繁體字幕 30%）。
- 新增 Windows 一鍵安裝腳本（`windows/install.bat` 與 `windows/install.ps1`）：雙擊 `install.bat` 自動偵測小狼毫（未安裝時可透過 `winget` 一鍵安裝 `Rime.Weasel` 或開啟下載頁）、備份既有 `%APPDATA%\Rime`、安全退出服務、複製覆寫、清理舊檔並自動重啟完成部署。
- 重寫 Windows 安裝說明（現統一為 `windows/README.md`）並同步更新根目錄 `README.md`，改為一鍵安裝優先、手動安裝備案、常用按鍵速查表與常見問題說明。
- 已於小狼毫 0.18.0（Rime 1.18.0）通過 471 項引擎整合驗證、10 項融合版注音反查測試及使用者實機驗收。

2026-12-25 Windows 正式版定為 v1.07.1，方案顯示名稱更新為「倉頡+」，並將 `tools/cj_error_sound.c` 與 `windows/rime/sounds/cj_error_sound.dll` 改為 `InitOnceExecuteOnce` 首次解析並快取 `cj_error.wav` 路徑，延續 v1.07 Caps Lock 處理與 471 項引擎檢查，還原標籤為 `windows/v1.07.1`。

2026-12-20 Android 正式版定為 v1.07.1，承接使用者已在手機實測成功的 v1.07.1 Test1 Import。
聯想詞庫以小麥注音詞彙為範圍，搭配 OpenSubtitles 台灣繁體字幕統計調整排序，收錄 4,549 個開頭字與 78,127 筆後續詞。
更新詞頻去重處理及聯想測試預期結果，保留每頁 8 字候選、倉頡字根鍵盤與原有 Lua 行為。
加入 `external/data/inputmethod/rime.conf`，將輸入法顯示名稱設為「倉頡三」。
正式版移除 Test1 標記，匯入包格式與已驗收測試包相同，還原標籤為 `android/v1.07.1`。

Linux v1.07.1 為倉頡+ 的 GitHub 發行版。方案顯示名稱改為「倉頡+」，加強 HOME 檢查、備份完成確認、還原帳號保護與逐檔替換。使用者已在 Linux 實機驗收，包內附簡明安裝說明。

2026-12-20 Linux 正式版定為 v1.07，承接使用者已實測成功的 Test3。
新增 `cj_caps_lock.lua`，同時處理大寫鍵碼與 Caps Lock 旗標，保留組字及反白候選。
使用 `KeyEvent(string)` 相容 Rime 1.10.0 搭配的 librime-lua 20230917，Rime 內部 Shift／Caps Lock 仍為 `noop`。
使用者已在 Linux Mint 的 Fcitx5-Rime 5.1.4／Rime 1.10.0 環境確認成功。
Windows Rime 1.17.0 搭配舊建構介面限制通過 72 項按鍵檢查，隔離安裝／還原檢查通過 15 項。
安全安裝流程一併納入，朋友原先 Openbox 凍結的根因與原環境修復結果仍待驗證。

2026-12-20 Windows 正式版定為 v1.07，承接已實測成功的 v1.06.2 Test1。
新增 `cj_caps_lock.lua`，中文模式保留組字與反白候選，將 Caps Lock 狀態下的字母及選字按鍵正規化。
使用者確認 Caps Lock 燈號正常切換、倉頡拆字正常，重新開機後 Options+ 通知恢復正常。
471 項引擎檢查已通過，包含重碼、萬用碼、標點、大寫字根、英文模式及 Shift 確認選字。

2026-12-01 Linux 安裝流程準備 v1.06.2 Test1，保留 `rime/` 與 `fcitx5/rime.conf` 的 v1.06.1 內容。
舊安裝程序確實會結束／重啟 Fcitx5、自動要求部署及安裝套件；Openbox 凍結的唯一根因尚未確定。
修正版改為只查詢依賴、預先備份將更新的檔案、保留既有 Rime 方案清單及 Fcitx5 設定，
檔案完成後提示正常登出／登入再手動啟用及部署。不呼叫服務控制命令或套件管理員進行修改。
當時製作 `dist/Traditional_Cangjie3_13K_Linux_v1.06.2_Test1.zip`，安全安裝流程現隨 Linux v1.07 提交；Openbox 原環境驗證仍待完成。
Windows Git Bash 下的語法、基本靜態掃描及 15 項隔離檔案安裝／還原檢查已通過，
可用 `bash tools/check_linux_installer.sh` 重跑；此結果不代表 Openbox 凍結已修復。

2026-12-14 Android 正式版升級為 v1.07：
- `android/rime/predict.db`（來源與 TSV 置於 `third_party/tw-predict/`）：以小麥注音（McBopomofo `phrase.occ`）為主、新酷音（`libchewing-data` `tsi.csv`）補齊缺字與常用詞，對數標準化融合（4,932 開頭字、93,319 條台灣繁體聯想），取代原本僅 54,381 條且缺口語詞的 `kenspc` 詞庫。
- `android/rime/cangjie.schema.yaml` 與 `android/shared_prefs/org.fcitx.fcitx5.android_preferences.xml`：`menu/page_size` 與直屏候選格數（`expanded_candidate_grid_span_count_portrait`）均升為 `8`，擴大手機單頁聯想詞可視數量。
- `android/fcitx/config/TextKeyboardLayout.json`：主鍵盤 26 顆倉頡鍵保留 `main` 英文碼與 `displayText` 倉頡字根，副字元 `alt` 全部對齊官方預設數字（`1–0`）與常用標點（`@ * + - = / # ( ) ' : " ? ! ~ \`），讓鍵面顯示、下滑輸入與長按彈出完全一致。
- `tools/package_release.py` 支援 Android 優先採用 `android/rime/predict.db` 並附帶 `third_party/tw-predict/` 授權與來源（Windows v1.06.1 不受影響）。
- 電腦端獨立 Rime 引擎驗證通過 163 項檢查，使用者已於手機實測確認定版 v1.07。

2026-12-13 Android 正式版升級為 v1.06.1：
- `android/rime/lua/cj_input_roots.lua`：聯想開啟且無組字碼時，按空白鍵、退格鍵、Enter、數字 0–9、Keypad 與標點鍵皆先取消聯想再放行原按鍵；接收 `?123` 巨集送出的 `F12` 訊號僅清除純聯想／字根回顯而不干擾組字中狀態。
- `android/fcitx/config/conf/rime.conf`：新增 `SwitchInputMethodBehavior=Clear`，修正按地球鍵切英文誤送聯想字。
- `android/fcitx/config/TextKeyboardLayout.json`：保留原本倉三 4 列主鍵盤，左下角 `?123` 改由 `MacroKey` 切換至新增的 4 列符號數字層（`__layer__:sym`，全走 Rime 按鍵鏈避免 FX 內建符號面板 `commitAndReset()` 誤送聯想首字），並保留「更多」進原符號面板與「倉」返回主鍵盤。
- 整合手機實調字級（`android/fcitx/fonts/fontset.json`）與鍵距／高度／外觀偏好（`android/shared_prefs/org.fcitx.fcitx5.android_preferences.xml`），由 `tools/package_release.py` 一併封裝。
- 電腦端獨立 Rime 引擎驗證通過 163 項檢查，使用者已於手機實測調整並確認定版 v1.06.1。

2026-11-24 Linux 正式版升級為 v1.06.1，改為一鍵簡化安裝結構（`linux/install.sh`、`linux/fcitx5/rime.conf`、`linux/rime/`）。
搭配 Fcitx5-Rime 的 `PreeditMode="Commit preview"`、`InputState=All`、`PreeditCursorPositionAtBeginning=True` 與 `Commit when deactivate=True`，
編輯器游標處直接預覽第一順位中文字；`cangjie.custom.yaml` 將 `translator/preedit_format` 精簡為純中文倉頡字根並移除重複的 `cj_input_roots`，
使候選窗頂端僅顯示目前輸入字根，補全字根、萬用碼及上字後字根提示維持不變。
Rime 內部 `Shift_L`、`Shift_R` 與 `Caps_Lock` 均維持 `noop`，由 Fcitx5 統一管理中英文切換。

2026-11-24 先前已將 Linux v1.06 基準版納入 `linux/` 並標記 `linux/v1.06`。
因 Linux 上由 Fcitx5 統一管理中英文輸入法切換，使用者實測確認組字可直接正常出字、沒有 Windows 的問題，
因此 Linux 與 Android 相同，不套用 Windows v1.06.1 的 `commit_text` 修改。

2026-11-24 Windows v1.06.1 僅在倉頡方案內將左右 Shift 設為 `commit_text`，
確認目前反白候選後切換英文。保留其餘切換鍵行為及 Windows 系統熱鍵設定。
以獨立 Rime 引擎驗證尚未按空白鍵、重碼等待、第二候選、萬用碼、ZX 符號、
聯想／字根提示清除、切回中文及 Shift+8，共通過 379 項檢查。
使用者已回報 Test1 實測成功，確認以 v1.06.1 作為 Windows 正式版並提交。

Windows 保留一般候選旁的中文輸入字根提示與錯碼聲音。
Windows v1.06 在上字後利用原候選窗顯示一行完整字根，例如 我〔竹手戈〕。
這一行的選字標籤暫設空白，開始下一次輸入時恢復正常標籤。
倉頡方案的編號格式改為 %s，一般候選顯示 1、2、3 等數字，數字鍵可正常選字。
字型、字級及位置由小狼毫原候選窗處理。
有聯想候選時，顯示原聯想候選列。單行字根提示出現在沒有聯想候選時。
2026-11-16 使用者決定結束獨立字根小窗開發，Test6 回到原候選窗方案。
Test7 將倉頡方案的浮動通知限定為方案、全半形、簡繁、字集、標點與聯想開關。
中英狀態由系統列顯示，按 Shift 時游標旁的中／A 浮動通知一併停用。
使用者已回報 Test7 的 Google Docs 中英圖示問題恢復正常，並確認以此版本發佈 Windows v1.06。
Android v1.06 將目前候選的完整字根移到即時組字區，確認單字後回顯該字的字根。
字根鍵盤取自使用者 2026-11-16 的手機匯出，輸入法清單預設為 `rime`，並啟用英文 `keyboard-us`。
字級與鍵盤高度由手機現有設定提供，正式包集中提供方案、字根鍵盤與輸入法清單。
兩平台一般候選每頁五字，聯想顯示全部可用結果。

## 編號格式

後續採用 `v1.05.1`、`v1.05.2` 格式。
2026-11-16 將原先標示 `1.5.1` 的版本整理為 `1.05.1`，
Android 原先標示 `1.5.2-test1` 的版本整理為 `1.05.2-test1`。
2026-11-16 使用者確認將 Android 正式版升為 v1.06 並提交，平台還原標籤採 `android/v1.06`。
2026-11-16 使用者確認將 Windows 正式版升為 v1.06，既有目錄整理隨此版提交，平台還原標籤採 `windows/v1.06`。
2026-11-24 Windows Shift 修正正式版為 v1.06.1，平台還原標籤採 `windows/v1.06.1`。
2026-11-24 Linux Fcitx5 基準版納入版本控管為 v1.06，平台還原標籤採 `linux/v1.06`。
2026-11-24 Linux Fcitx5 一鍵簡化安裝版（含提交預覽與純字根頂端列）定版為 v1.06.1，平台還原標籤採 `linux/v1.06.1`。
2026-12-13 Android 聯想防誤送與自訂符號數字層修正正式版定版為 v1.06.1，平台還原標籤採 `android/v1.06.1`。
2026-12-14 Android 台灣繁體聯想詞庫（小麥＋新酷音）、每頁 8 字候選與主鍵盤下滑副字元對齊正式版定版為 v1.07，平台還原標籤採 `android/v1.07`。

## 封裝位置

執行 `tools/package_release.py` 後，Windows 與 Android 當前封裝寫入 `dist/`；Linux 封裝收錄 `linux/` 內的安裝腳本、`fcitx5/rime.conf`、`rime/` 與 `README.md`。

- `CangjiePlus_Windows_v1.08.zip`
- `CangjiePlus_Linux_v1.08.zip`
- `CangjiePlus_Android_v1.08.zip`

`dist/Traditional_Cangjie3_13K_Android_v1.05.1_Import.zip` 保存前一個成功使用版本的版號修正包，供手機還原。
`dist/Traditional_Cangjie3_13K_Windows_v1.05.1_Full.zip` 保存 Windows 前一個成功使用版本，供完整還原。
`dist/Traditional_Cangjie3_13K_Linux_v1.06.zip` 保存 Linux 前一個扁平版備份。
產物目錄由 Git 排除，正式發佈時以 GitHub Releases 或另存備份保存 ZIP。
目前三平台正式封裝均包含 SHA256SUMS.txt。

## 已提交的還原點

| 平台 | 既有標籤 | 提交 | 標籤當時的來源路徑 |
| --- | --- | --- | --- |
| Android | `android/v1.08` | 本次 Android 正式版提交 | `android/`、`shared/` 與 `third_party/tw-predict/` |
| Linux | `linux/v1.08` | `16e581d` | `linux/` |
| Windows | `windows/v1.08` | `11f896d` | `windows/`、`shared/`、`third_party/` 與 `docs/` |
| Windows | `windows/v1.07.1` | `d095f5e` | `windows/` 與 `shared/` |
| Android | `android/v1.07.1` | `4d8b723` | `android/`、`shared/` 與 `third_party/tw-predict/` |
| Android | `android/v1.07` | `998a272` | `android/`、`shared/` 與 `third_party/tw-predict/` |
| Android | `android/v1.06.1` | `39b52d9` | `android/` 與 `shared/` |
| Linux | `linux/v1.07.1` | `1866f34` | `linux/` |
| Linux | `linux/v1.07` | `157dfb9` | `linux/` |
| Linux | `linux/v1.06.1` | `3f4fd19` | `linux/` |
| Linux | `linux/v1.06` | `71464c6` | `linux/` |
| Windows | `windows/v1.07` | `a2a7520` | `windows/` 與 `shared/` |
| Windows | `windows/v1.06.1` | `06db6fb` | `windows/` 與 `shared/` |
| Windows | `windows/v1.06` | `0a98bf2` | `windows/` 與 `shared/` |
| Android | `android/v1.06` | `39a800e` | `android/` 與 `shared/` |
| Windows | `windows/v1.5.1` | `6f364ce` | 根目錄及 `releases/v1.5.1-windows-full/` |
| Android | `android/v1.5.1` | `25d4441` | `releases/v1.5.1-android-import/package/` |
| Windows | `windows/v1.05` | `8b35769` | `releases/v1.05-windows-full/` |
| Android | `android/v1.04.1-import1` | `2390799` | `releases/v1.04.1-android-import1/package/` |

舊版來源快照與完整包已存在這些提交中。
詳細歷史、手機環境與聯想相容模式的查核過程見 HISTORY.md。
後續主要更新的功能需求見 TODO.md。
