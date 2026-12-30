#!/usr/bin/env bash
set -euo pipefail

# 套用「倉頡+ 深色」Fcitx5 候選窗主題（會先備份原本的 classicui.conf）
CONF_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/fcitx5/conf"
CONF_FILE="$CONF_DIR/classicui.conf"
mkdir -p "$CONF_DIR"

if [[ -f "$CONF_FILE" ]]; then
  BACKUP="${CONF_FILE}.bak.$(date +%Y%m%d-%H%M%S)"
  cp -a "$CONF_FILE" "$BACKUP"
  echo "[備份] 已備份原本設定至：$BACKUP"
fi

python3 - "$CONF_FILE" <<'PY'
import pathlib, sys

path = pathlib.Path(sys.argv[1])
lines = path.read_text(encoding="utf-8").splitlines() if path.exists() else []
updates = {
    "Vertical Candidate List": "True",
    "Theme": "cangjie-plus-dark",
    "DarkTheme": "cangjie-plus-dark",
    "UseDarkTheme": "True",
    "Font": "Noto Sans CJK TC Bold 14",
}
seen = set()
out = []
for line in lines:
    stripped = line.strip()
    if stripped and not stripped.startswith("#") and "=" in stripped:
        key = stripped.split("=", 1)[0].strip()
        if key in updates:
            out.append(f"{key}={updates[key]}")
            seen.add(key)
            continue
    out.append(line)
for k, v in updates.items():
    if k not in seen:
        out.append(f"{k}={v}")
path.write_text("\n".join(out) + "\n", encoding="utf-8")
PY

echo "[完成] 已套用「倉頡+ 深色」直式候選窗主題。"
echo "請從系統匣右鍵 Fcitx5 → 重新啟動，或重新登入桌面即可生效。"
