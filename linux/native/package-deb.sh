#!/usr/bin/env bash
set -euo pipefail

# Build, self-test, and package fcitx5-cangjie-plus as a Debian/Ubuntu/Mint .deb
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
DISTRO_TAG="${1:-ubuntu24.04}"
OUT_DIR="${2:-$REPO_ROOT/dist}"
VERSION="1.1.0"
ARCH="$(dpkg --print-architecture)"

WORK_DIR="$(mktemp -d -t cangjie-plus-deb-XXXXXX)"
trap 'rm -rf "$WORK_DIR"' EXIT

BUILD_DIR="$WORK_DIR/build"
STAGE_DIR="$WORK_DIR/pkg"

echo "[1/5] 編譯 fcitx5-cangjie-plus..."
cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr \
  -DCMAKE_INSTALL_LIBEXECDIR=lib/cangjie-plus
cmake --build "$BUILD_DIR" -j"$(nproc)"

echo "[2/5] 安裝至暫存打包目錄..."
DESTDIR="$STAGE_DIR" cmake --install "$BUILD_DIR"

ENGINE_BIN="$STAGE_DIR/usr/lib/cangjie-plus/cangjie-plus-engine"
SHARED_RIME="$STAGE_DIR/usr/share/cangjie-plus/rime"
TEST_USER_DIR="$WORK_DIR/test-user-rime"
TEST_SOCK="$WORK_DIR/test.sock"

echo "[3/5] 執行離線自測 (--self-test)..."
"$ENGINE_BIN" --self-test --shared-dir "$SHARED_RIME" --user-dir "$TEST_USER_DIR"

echo "[4/5] 執行 Unix Socket IPC 整合測試 (--check-socket)..."
"$ENGINE_BIN" --shared-dir "$SHARED_RIME" --user-dir "$TEST_USER_DIR" --socket "$TEST_SOCK" &
ENGINE_PID=$!
cleanup_engine() {
  if kill -0 "$ENGINE_PID" 2>/dev/null; then
    kill "$ENGINE_PID" 2>/dev/null || true
    wait "$ENGINE_PID" 2>/dev/null || true
  fi
}
trap 'cleanup_engine; rm -rf "$WORK_DIR"' EXIT

READY=0
for _ in $(seq 1 50); do
  if [[ -S "$TEST_SOCK" ]]; then
    if "$ENGINE_BIN" --check-socket --socket "$TEST_SOCK"; then
      READY=1
      break
    fi
  fi
  if ! kill -0 "$ENGINE_PID" 2>/dev/null; then
    echo "[錯誤] 背景引擎在 IPC 測試前已結束" >&2
    exit 1
  fi
  sleep 0.1
done
cleanup_engine
if [[ "$READY" -ne 1 ]]; then
  echo "[錯誤] Unix Socket IPC 測試逾時" >&2
  exit 1
fi

echo "[5/5] 產生 .deb 安裝包..."
mkdir -p "$STAGE_DIR/DEBIAN"

if dpkg -s librime1t64 >/dev/null 2>&1; then
  RIME_DEP="librime1t64"
else
  RIME_DEP="librime1"
fi

cat > "$STAGE_DIR/DEBIAN/control" <<EOF
Package: fcitx5-cangjie-plus
Version: ${VERSION}
Section: utils
Priority: optional
Architecture: ${ARCH}
Maintainer: Cangjie+ <https://github.com/RubberSoul1126/cangjie-plus-ime>
Depends: fcitx5, ${RIME_DEP}, librime-plugin-lua
Recommends: fcitx5-config-qt | fcitx5-configtool, pulseaudio-utils | pipewire-pulse, fonts-noto-cjk
Description: Cangjie+ standalone Fcitx5 input method (1.1)
 Standalone Traditional Chinese Cangjie 3+ input method addon for Fcitx5.
 Runs an isolated Rime engine process without interfering with fcitx5-rime,
 bundling 13K+ common characters, wildcard lookup (* / Z), Zhuyin reverse
 lookup, F4 extended charset / Taiwan conversational predictor, and a dark
 candidate theme.
EOF

cat > "$STAGE_DIR/DEBIAN/postinst" <<'EOF'
#!/usr/bin/env bash
set -e
# Stop any previously running cangjie-plus-engine daemon so the upgraded engine
# and refreshed dictionaries take effect immediately without logging out.
pkill -f '^cangjie-plus-engine' 2>/dev/null || pkill -f '/cangjie-plus-engine' 2>/dev/null || true
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
  gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor || true
fi
echo ""
echo "========================================"
echo "  倉頡+ (Cangjie+) Linux 1.1 安裝完成！"
echo "========================================"
echo "【下一步】"
echo "1. 請登出並重新登入桌面（或重新啟動 Fcitx5）。"
echo "2. 開啟「Fcitx5 設定 (fcitx5-configtool)」，從右側加入「倉頡+」。"
echo "3. 首次切換至「倉頡+」時將自動套用專屬深色配色（免下指令），按 F4 可即時調整字體大小、粗細、候選字數與 5 套主題配色。"
echo ""
EOF
chmod 0755 "$STAGE_DIR/DEBIAN/postinst"

cat > "$STAGE_DIR/DEBIAN/postrm" <<'EOF'
#!/usr/bin/env bash
set -e
pkill -f '^cangjie-plus-engine' 2>/dev/null || pkill -f '/cangjie-plus-engine' 2>/dev/null || true
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
  gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor || true
fi
EOF
chmod 0755 "$STAGE_DIR/DEBIAN/postrm"

mkdir -p "$OUT_DIR"
DEB_PATH="$OUT_DIR/fcitx5-cangjie-plus_1.1_${DISTRO_TAG}_${ARCH}.deb"
dpkg-deb --build --root-owner-group "$STAGE_DIR" "$DEB_PATH"
sha256sum "$DEB_PATH" | tee "${DEB_PATH}.sha256"
echo "Built: $DEB_PATH"
