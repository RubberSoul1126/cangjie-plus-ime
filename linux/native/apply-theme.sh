#!/usr/bin/env bash
set -euo pipefail

# 套用「倉頡+ 深色」Fcitx5 候選窗主題，並自動讀取 ~/.local/share/cangjie-plus/settings.ini 的字型／大小／字重
CONF_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/fcitx5/conf"
CONF_FILE="$CONF_DIR/classicui.conf"
INI_FILE="${XDG_DATA_HOME:-$HOME/.local/share}/cangjie-plus/settings.ini"
mkdir -p "$CONF_DIR"

if [[ -f "$CONF_FILE" ]]; then
  BACKUP="${CONF_FILE}.bak.$(date +%Y%m%d-%H%M%S)"
  cp -a "$CONF_FILE" "$BACKUP"
  echo "[備份] 已備份原本設定至：$BACKUP"
fi

python3 - "$CONF_FILE" "$INI_FILE" <<'PY'
import pathlib, sys

conf_path = pathlib.Path(sys.argv[1])
ini_path = pathlib.Path(sys.argv[2])

font_face = "Noto Sans CJK TC"
font_size = 15
font_weight = 700

if ini_path.exists():
    for raw in ini_path.read_text(encoding="utf-8-sig").splitlines():
        t = raw.strip()
        if not t or t.startswith((";", "#", "[")) or "=" not in t:
            continue
        k, v = (x.strip() for x in t.split("=", 1))
        if not v:
            continue
        if k == "font_face":
            font_face = v
        elif k == "font_size":
            try:
                font_size = max(10, min(36, int(v)))
            except ValueError:
                pass
        elif k == "font_weight":
            try:
                font_weight = max(100, min(900, int(v)))
            except ValueError:
                pass

weight_word = " Bold" if font_weight >= 600 else ""
font_spec = f"{font_face}{weight_word} {font_size}"

lines = conf_path.read_text(encoding="utf-8").splitlines() if conf_path.exists() else []
updates = {
    "Vertical Candidate List": "True",
    "Theme": "cangjie-plus-indigo",
    "DarkTheme": "cangjie-plus-indigo",
    "UseDarkTheme": "True",
    "Font": font_spec,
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
conf_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(f"[套用] 字型設定：{font_spec}")
PY

echo "[完成] 已套用「倉頡+ 深色」直式候選窗主題。"
echo "請從系統匣右鍵 Fcitx5 → 重新啟動，或重新登入桌面即可生效。"
