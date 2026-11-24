#!/usr/bin/env bash
# 倉頡三代 13K - Linux Fcitx5 / Rime v1.06.1 一鍵安裝與更新腳本
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC_RIME="$SCRIPT_DIR/rime"
SRC_CONF="$SCRIPT_DIR/fcitx5/rime.conf"

RIME_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/fcitx5/rime"
FCITX_CONF_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/fcitx5/conf"

if [[ ! -d "$SRC_RIME" || ! -f "$SRC_CONF" ]]; then
  echo "錯誤：找不到 rime/ 或 fcitx5/rime.conf，請先完整解壓 ZIP 後再執行本腳本。" >&2
  exit 1
fi

echo "=== 倉頡三代 13K (Linux v1.06.1) 安裝／更新 ==="

# 1. 檢查並自動安裝缺少的必要套件（Ubuntu / Linux Mint 使用 apt-get）
missing=()
command -v fcitx5 >/dev/null 2>&1 || missing+=("fcitx5")
if [[ ! -f /usr/share/fcitx5/addon/rime.conf ]]; then
  missing+=("fcitx5-rime")
fi
command -v fcitx5-configtool >/dev/null 2>&1 || missing+=("fcitx5-config-qt")
if ! find /usr/lib /usr/lib64 -name 'librime-lua.so*' -print -quit 2>/dev/null | grep -q .; then
  missing+=("librime-plugin-lua")
fi
command -v paplay >/dev/null 2>&1 || missing+=("pulseaudio-utils")
if [[ ! -f /usr/share/sounds/freedesktop/stereo/dialog-error.oga ]]; then
  missing+=("sound-theme-freedesktop")
fi

if (( ${#missing[@]} > 0 )); then
  echo "[0/3] 偵測到尚未安裝以下項目：${missing[*]}"
  if command -v apt-get >/dev/null 2>&1; then
    echo "      將透過 apt-get 自動安裝（可能需要輸入系統密碼）..."
    if [[ "$(id -u)" -ne 0 ]] && command -v sudo >/dev/null 2>&1; then
      sudo apt-get update
      sudo apt-get install -y "${missing[@]}"
    else
      apt-get update
      apt-get install -y "${missing[@]}"
    fi
    echo
  else
    echo "      目前系統未使用 apt-get，請自行安裝對應的 Fcitx5、Rime、Lua、paplay 與 Freedesktop 音效主題。"
    echo
  fi
fi

# 2. 複製倉頡方案、字庫與 Lua
mkdir -p "$RIME_DIR/lua"
cp -f "$SRC_RIME/cangjie.schema.yaml" \
      "$SRC_RIME/cangjie.custom.yaml" \
      "$SRC_RIME/cangjie.dict.yaml" \
      "$SRC_RIME/cangjie_trad13053.dict.yaml" \
      "$RIME_DIR/"
cp -f "$SRC_RIME/lua/"* "$RIME_DIR/lua/"
# 移除 v1.06 舊版不再使用的濾鏡，避免殘留
rm -f "$RIME_DIR/lua/cj_input_roots.lua"
echo "[1/3] 已更新倉頡方案與 Lua 到：$RIME_DIR"

# 保護既有的其他 Rime 方案設定
TARGET_DEFAULT="$RIME_DIR/default.custom.yaml"
if [[ ! -f "$TARGET_DEFAULT" ]]; then
  cp -f "$SRC_RIME/default.custom.yaml" "$TARGET_DEFAULT"
  echo "      已建立 default.custom.yaml（啟用 cangjie 方案）。"
elif cmp -s "$SRC_RIME/default.custom.yaml" "$TARGET_DEFAULT"; then
  echo "      default.custom.yaml 已是倉頡設定，維持不變。"
elif grep -Eq 'schema:[[:space:]]*cangjie\b' "$TARGET_DEFAULT"; then
  echo "      保留您原本的 default.custom.yaml（已包含 cangjie 方案）。"
else
  echo "[注意] 偵測到您已有其他 Rime 方案設定，未覆蓋：$TARGET_DEFAULT"
  echo "       請手動在 schema_list 加入：- schema: cangjie"
fi

# 3. 寫入 Fcitx5 中州韻設定（先暫停執行中的 Fcitx5，避免記憶體覆寫）
WAS_RUNNING=0
if pgrep -x fcitx5 >/dev/null 2>&1; then
  WAS_RUNNING=1
  if command -v fcitx5-remote >/dev/null 2>&1; then
    fcitx5-remote -e >/dev/null 2>&1 || true
    for _ in 1 2 3 4 5 6; do
      pgrep -x fcitx5 >/dev/null 2>&1 || break
      sleep 0.3
    done
  fi
fi

mkdir -p "$FCITX_CONF_DIR"
cp -f "$SRC_CONF" "$FCITX_CONF_DIR/rime.conf"
echo "[2/3] 已套用 Fcitx5 中州韻設定到：$FCITX_CONF_DIR/rime.conf"

# 4. 重啟 Fcitx5 並嘗試自動觸發 Rime 重新部署
if (( WAS_RUNNING == 1 )) && [[ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]]; then
  if ! pgrep -x fcitx5 >/dev/null 2>&1; then
    nohup fcitx5 -d >/dev/null 2>&1 </dev/null &
    sleep 1.5
  fi
  if command -v dbus-send >/dev/null 2>&1; then
    dbus-send --session --dest=org.fcitx.Fcitx5 /rime org.fcitx.Fcitx.Rime1.Deploy >/dev/null 2>&1 || true
  fi
  echo "[3/3] 已重新啟動 Fcitx5 並送出 Rime 重新部署請求。"
else
  echo "[3/3] 檔案已就緒。請於桌面啟動 Fcitx5 後，執行「Rime → 重新部署」。"
fi

echo
echo "安裝完成！"
echo "若首次安裝，請在 fcitx5-configtool 把「中州韻（Rime）」加入輸入法清單。"
echo "若切換後未立即看到新版效果，請點系統匣 Fcitx5 圖示 → Rime → 重新部署（Deploy）。"
