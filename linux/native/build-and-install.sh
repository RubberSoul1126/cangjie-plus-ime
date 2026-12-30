#!/usr/bin/env bash
set -euo pipefail

# Build, self-test, and install fcitx5-cangjie-plus directly from source (Fedora / Arch / Debian / Ubuntu / Mint)
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="${PREFIX:-/usr}"
LIBEXECDIR="${LIBEXECDIR:-lib/cangjie-plus}"

WORK_DIR="$(mktemp -d -t cangjie-plus-src-XXXXXX)"
trap 'rm -rf "$WORK_DIR"' EXIT

echo "[1/4] 編譯 fcitx5-cangjie-plus..."
cmake -S "$SCRIPT_DIR" -B "$WORK_DIR/build" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" \
  -DCMAKE_INSTALL_LIBEXECDIR="$LIBEXECDIR"
cmake --build "$WORK_DIR/build" -j"$(nproc)"

echo "[2/4] 暫存並執行引擎自測..."
DESTDIR="$WORK_DIR/stage" cmake --install "$WORK_DIR/build"
"$WORK_DIR/stage$PREFIX/$LIBEXECDIR/cangjie-plus-engine" \
  --self-test \
  --shared-dir "$WORK_DIR/stage$PREFIX/share/cangjie-plus/rime" \
  --user-dir "$WORK_DIR/test-user"

echo "[3/4] 安裝至系統 ($PREFIX)（將請求 sudo 權限）..."
sudo cmake --install "$WORK_DIR/build"
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
  sudo gtk-update-icon-cache -q -t -f "$PREFIX/share/icons/hicolor" || true
fi

echo "[4/4] 安裝完成！"
echo "請登出並重新登入桌面，開啟 Fcitx5 設定加入「倉頡+」。"
echo "如要套用專屬深色主題，可執行：bash $PREFIX/share/cangjie-plus/apply-theme.sh"
