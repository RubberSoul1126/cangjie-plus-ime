#!/usr/bin/env bash
# 倉頡+ - Linux 安裝流程 v1.08（注音反查、擴充字庫、聯想詞庫與安全安裝）
set -Eeuo pipefail
umask 077

STAGE="檢查安裝來源"
BACKUP_DIR=""
on_error() {
  local status=$? line=$1
  trap - ERR
  printf '\n[錯誤] %s失敗（第 %s 行，狀態 %s）。\n' "$STAGE" "$line" "$status" >&2
  if [[ -n "$BACKUP_DIR" && -f "$BACKUP_DIR/restore.sh" ]]; then
    printf '備份／還原指令：bash %q\n' "$BACKUP_DIR/restore.sh" >&2
  elif [[ -n "$BACKUP_DIR" ]]; then
    printf '備份尚未完成，尚未修改目標檔案。備份目錄：%s\n' "$BACKUP_DIR" >&2
  fi
  printf '安裝已停止。請保留以上輸出；完成登出前不要重啟輸入法服務。\n' >&2
  exit "$status"
}
trap 'on_error "$LINENO"' ERR

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
SRC_RIME="$SCRIPT_DIR/rime"
SRC_CONF="$SCRIPT_DIR/fcitx5/rime.conf"

if (( $# != 0 )); then
  printf '用法：bash install.sh（以一般使用者執行，不加 sudo）。\n' >&2
  exit 1
fi
if (( EUID == 0 )); then
  printf '[錯誤] 請以桌面登入的一般使用者執行，不要使用 sudo。\n' >&2
  exit 1
fi
if [[ ${HOME:-} != /* ]]; then
  printf '[錯誤] HOME 未設定或不是絕對路徑。\n' >&2
  exit 1
fi

RIME_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/fcitx5/rime"
FCITX_CONF_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/fcitx5/conf"
STATE_DIR="${XDG_STATE_HOME:-$HOME/.local/state}/cangjie3-installer"

for directory in "$RIME_DIR" "$FCITX_CONF_DIR" "$STATE_DIR"; do
  if [[ "$directory" != /* ]]; then
    printf '[錯誤] HOME 與 XDG 目錄必須是絕對路徑：%s\n' "$directory" >&2
    exit 1
  fi
done

rime_files=(
  cangjie.schema.yaml cangjie.custom.yaml cangjie.dict.yaml
  cangjie_trad13053.dict.yaml cangjie_tw_supplement.dict.yaml
  cj_zhuyin.schema.yaml cj_zhuyin.dict.yaml default.custom.yaml
  lua/cj_caps_lock.lua lua/cj_predict_linux.lua lua/cj_predict_tw.tsv
  lua/cj_committed_roots.lua lua/cj_zhuyin_lookup.lua lua/cj_zhuyin_processor.lua lua/cj_zhuyin_translator.lua lua/cj_zhuyin_filter.lua
  lua/cj_13k_star.lua lua/cj_13k_star_key.lua lua/cj_13k_star_index.tsv
  lua/cj_extended.lua lua/cj3_extended.tsv
  lua/ms_cangjie_space.lua lua/cj_error_beep_linux.lua
)
for relative in "${rime_files[@]}"; do
  if [[ ! -f "$SRC_RIME/$relative" ]]; then
    printf '[錯誤] 缺少來源檔案：%s；請完整解壓安裝包。\n' "$relative" >&2
    exit 1
  fi
done
if [[ ! -f "$SRC_CONF" ]]; then
  printf '[錯誤] 缺少來源 fcitx5/rime.conf。\n' >&2
  exit 1
fi

echo '=== 倉頡+ 安裝流程 v1.08（方案 v1.08）==='
STAGE="檢查必要套件"
echo '[1/4] 檢查必要套件（僅查詢，不呼叫 sudo／apt、不更新套件清單）。'
packages=(fcitx5 fcitx5-rime fcitx5-config-qt librime-plugin-lua pulseaudio-utils sound-theme-freedesktop)
missing=()
if command -v dpkg-query >/dev/null 2>&1; then
  for package in "${packages[@]}"; do
    if [[ "$(dpkg-query -W -f='${Status}' "$package" 2>/dev/null || true)" != 'install ok installed' ]]; then
      missing+=("$package")
    fi
  done
else
  printf '[錯誤] 自動套件檢查適用於 Mint／Ubuntu；其他發行版請依 README 手動安裝。\n' >&2
  exit 1
fi
if (( ${#missing[@]} > 0 )); then
  printf '[缺少套件] %s\n' "${missing[*]}" >&2
  printf '尚未寫入任何使用者設定。請另行檢視套件管理員的安裝計畫，例如：\n' >&2
  printf '  sudo apt-get --simulate install --no-upgrade' >&2
  printf ' %q' "${missing[@]}" >&2
  printf '\n確認變更後自行安裝；若有套件變動，先登出／登入，再重跑本腳本。\n' >&2
  exit 1
fi

# 先建立完整寫入計畫；保留既有 default.custom.yaml 與 Fcitx5 rime.conf。
sources=()
targets=()
keys=()
plan_file() {
  local source=$1 target=$2 key=$3
  if [[ -L "$target" || ( -e "$target" && ! -f "$target" ) ]]; then
    printf '[錯誤] 目標不是一般檔案或為符號連結，停止寫入：%s\n' "$target" >&2
    return 1
  fi
  if [[ -f "$target" ]] && cmp -s "$source" "$target"; then
    return 0
  fi
  sources+=("$source")
  targets+=("$target")
  keys+=("$key")
}

STAGE="準備備份與寫入計畫"
echo '[2/4] 保留現有輸入法清單與 Fcitx5 設定，備份將更新的檔案。'
for directory in "$RIME_DIR" "$RIME_DIR/lua" "$FCITX_CONF_DIR"; do
  if [[ -L "$directory" || ( -e "$directory" && ! -d "$directory" ) ]]; then
    printf '[錯誤] 安裝目標目錄無效或為符號連結：%s\n' "$directory" >&2
    exit 1
  fi
done
for relative in "${rime_files[@]}"; do
  if [[ "$relative" == default.custom.yaml && ( -e "$RIME_DIR/$relative" || -L "$RIME_DIR/$relative" ) ]]; then
    printf '[保留] %s；請自行確認 schema_list 包含 cangjie。\n' "$RIME_DIR/$relative"
    continue
  fi
  plan_file "$SRC_RIME/$relative" "$RIME_DIR/$relative" "rime/$relative"
done
if [[ -e "$FCITX_CONF_DIR/rime.conf" || -L "$FCITX_CONF_DIR/rime.conf" ]]; then
  printf '[保留] %s；提交預覽等設定請登入後以設定介面確認。\n' "$FCITX_CONF_DIR/rime.conf"
else
  plan_file "$SRC_CONF" "$FCITX_CONF_DIR/rime.conf" 'fcitx5/rime.conf'
fi

if (( ${#targets[@]} > 0 )); then
  mkdir -p "$STATE_DIR"
  BACKUP_DIR="$(mktemp -d "$STATE_DIR/$(date +%Y%m%d-%H%M%S)-XXXXXX")"
  # 先備份所有舊檔，再寫入任何目標。還原腳本不啟停服務或觸發部署。
  restore_pending="$BACKUP_DIR/restore.pending"
  printf '#!/usr/bin/env bash\nset -euo pipefail\n' > "$restore_pending"
  cat >> "$restore_pending" <<'RESTORE_HEADER'
if (( EUID == 0 )); then
  printf '[錯誤] 請以安裝時的同一個一般使用者執行還原，不要使用 sudo。\n' >&2
  exit 1
fi
echo '還原將覆蓋本次安裝涉及的檔案，並移除本次新增的檔案。'
echo '請先關閉工作並登出圖形桌面，在文字主控台以原使用者執行。'
if [[ "${1:-}" != --yes ]]; then
  read -r -p '確定還原？輸入 RESTORE：' answer
  [[ "$answer" == RESTORE ]] || exit 1
fi
RESTORE_HEADER
  : > "$BACKUP_DIR/changes.txt"
  for i in "${!targets[@]}"; do
    target=${targets[$i]}
    if [[ -f "$target" ]]; then
      original="$BACKUP_DIR/files/${keys[$i]}"
      mkdir -p "$(dirname "$original")"
      cp -p -- "$target" "$original"
      printf 'cp -p -- %q %q\n' "$original" "$target" >> "$restore_pending"
      printf '更新\t%s\n' "$target" >> "$BACKUP_DIR/changes.txt"
    else
      printf 'rm -f -- %q\n' "$target" >> "$restore_pending"
      printf '新增\t%s\n' "$target" >> "$BACKUP_DIR/changes.txt"
    fi
  done
  printf "echo '已還原本次安裝的檔案；請重新登入，再手動部署 Rime（若仍使用）。'\n" >> "$restore_pending"
  bash -n "$restore_pending"
  mv -fT -- "$restore_pending" "$BACKUP_DIR/restore.sh"
  printf '備份與變更清單：%s\n' "$BACKUP_DIR"
fi

STAGE="複製方案檔案"
echo '[3/4] 複製方案與必要設定（不修改 Fcitx5 profile、主設定、內建倉頡及自動啟動設定）。'
temp_file=""
cleanup_temp_file() {
  if [[ -n "$temp_file" ]]; then
    rm -f -- "$temp_file"
  fi
}
trap cleanup_temp_file EXIT

for i in "${!targets[@]}"; do
  target=${targets[$i]}
  target_dir=$(dirname -- "$target")
  mkdir -p -- "$target_dir"
  printf '[寫入] %s\n' "$target"
  temp_file=$(mktemp -- "$target_dir/.cangjie3-tmp.XXXXXX")
  cp -- "${sources[$i]}" "$temp_file"
  if [[ -f "$target" ]]; then
    chmod --reference="$target" -- "$temp_file"
  fi
  mv -fT -- "$temp_file" "$target"
  temp_file=""
done
# 舊 cj_input_roots.lua 即使存在也保留；目前方案已不載入它。

STAGE="完成檔案準備"
echo '[4/4] 檔案準備完成；尚未啟用或部署 Rime。'
echo ''
echo '【首次安裝】'
echo '  1. 儲存工作，正常登出桌面並重新登入（不要在目前工作階段手動重啟 Fcitx5）。'
echo '  2. 登入後執行 fcitx5-configtool 加入「中州韻（Rime）」。'
echo '  3. 切換至 Rime，從系統匣選擇「Rime → 重新部署」，完成後選擇「倉頡+」。'
echo ''
echo '【從舊版倉頡+ 更新】'
echo '  直接切換至 Rime，從系統匣選擇「Rime → 重新部署」（或先登出再登入後重新部署）即可。'
echo ''
if [[ -n "$BACKUP_DIR" ]]; then
  printf '若需還原，先登出圖形桌面，再執行：bash %q\n' "$BACKUP_DIR/restore.sh"
else
  echo '本次沒有需要更新的檔案。'
fi
