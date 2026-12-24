#!/usr/bin/env bash
# Isolated installer checks: never use the real user's Fcitx5 directories.
set -Eeuo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TEMP_BASE="$(cd "${TMPDIR:-/tmp}" && pwd -P)"
TEST_ROOT="$(mktemp -d "$TEMP_BASE/rime-installer-test.XXXXXX")"
cleanup() {
  [[ "$TEST_ROOT" == "$TEMP_BASE"/rime-installer-test.* ]] || return 1
  rm -rf -- "$TEST_ROOT"
}
trap cleanup EXIT
export REAL_CP
REAL_CP="$(command -v cp)"
export FORBIDDEN_LOG="$TEST_ROOT/forbidden.log"
mkdir -p "$TEST_ROOT/bin"
cat > "$TEST_ROOT/bin/dpkg-query" <<'DPKG'
#!/usr/bin/env bash
if [[ "${!#}" == "${MOCK_MISSING_PACKAGE:-}" ]]; then exit 1; fi
printf 'install ok installed'
DPKG
cat > "$TEST_ROOT/bin/cp" <<'COPY'
#!/usr/bin/env bash
last=${!#}
if [[ "${MOCK_FAIL_WRITE:-0}" == 1 && "$2" == */cangjie.dict.yaml && "$last" == */.cangjie3-tmp.* ]]; then
  printf 'partial file\n' > "$last"
  echo 'simulated write failure' >&2
  exit 73
fi
if [[ "${MOCK_FAIL_BACKUP:-0}" == 1 && "$last" == */files/* ]]; then
  echo 'simulated backup failure' >&2
  exit 74
fi
exec "$REAL_CP" "$@"
COPY
for name in fcitx5 fcitx5-remote fcitx5-configtool pgrep pkill killall nohup dbus-send gdbus qdbus busctl systemctl sudo apt apt-get; do
  cat > "$TEST_ROOT/bin/$name" <<'FORBIDDEN'
#!/usr/bin/env bash
printf '%s %s\n' "$0" "$*" >> "$FORBIDDEN_LOG"
exit 98
FORBIDDEN
done
chmod +x "$TEST_ROOT/bin/"*
export PATH="$TEST_ROOT/bin:$PATH"
PASS_COUNT=0
pass() { PASS_COUNT=$((PASS_COUNT + 1)); printf 'PASS %s\n' "$1"; }
new_case() {
  CASE_DIR="$TEST_ROOT/$1"
  mkdir -p "$CASE_DIR"
  "$REAL_CP" -R "$REPO/linux" "$CASE_DIR/package"
  export HOME="$CASE_DIR/home folder"
  export XDG_DATA_HOME="$HOME/data folder"
  export XDG_CONFIG_HOME="$HOME/config folder"
  export XDG_STATE_HOME="$HOME/state folder"
  mkdir -p "$HOME"
  unset MOCK_MISSING_PACKAGE MOCK_FAIL_WRITE MOCK_FAIL_BACKUP
  RIME_TARGET="$XDG_DATA_HOME/fcitx5/rime"
  CONF_TARGET="$XDG_CONFIG_HOME/fcitx5/conf"
}
run_install() { bash "$CASE_DIR/package/install.sh" > "$CASE_DIR/install.log" 2>&1; }
backup_path() { find "$XDG_STATE_HOME/cangjie3-installer" -name restore.sh -print; }
check_absent() { [[ ! -e "$1" ]] || { printf 'Unexpected file: %s\n' "$1" >&2; exit 1; }; }

bash -n "$REPO/linux/install.sh"
bash -n "${BASH_SOURCE[0]}"
pass 'Bash syntax'
if grep -nE '^[[:space:]]*(sudo|apt|apt-get|fcitx5|fcitx5-remote|pgrep|pkill|killall|nohup|dbus-send|gdbus|qdbus|busctl|systemctl|kill)[[:space:]]' "$REPO/linux/install.sh"; then
  echo 'Unexpected service/package command' >&2
  exit 1
fi
pass 'Static scan: no executable service/package modification commands'

new_case fresh
run_install
cmp "$CASE_DIR/package/rime/cangjie.custom.yaml" "$RIME_TARGET/cangjie.custom.yaml"
cmp "$CASE_DIR/package/rime/lua/cj_caps_lock.lua" "$RIME_TARGET/lua/cj_caps_lock.lua"
cmp "$CASE_DIR/package/fcitx5/rime.conf" "$CONF_TARGET/rime.conf"
pass 'Fresh install copies the unchanged scheme and Commit preview template'
restore=$(backup_path)
[[ -f "$restore" ]]
bash -n "$restore"
# Exercise the root rejection in a copy without running the test as root.
sed 's/(( EUID == 0 ))/(( 0 == 0 ))/' "$restore" > "$CASE_DIR/restore-as-root.sh"
if bash "$CASE_DIR/restore-as-root.sh" --yes > "$CASE_DIR/root.log" 2>&1; then
  echo 'Expected root restore to be rejected' >&2
  exit 1
fi
grep -q '不要使用 sudo' "$CASE_DIR/root.log"
cmp "$CASE_DIR/package/rime/cangjie.custom.yaml" "$RIME_TARGET/cangjie.custom.yaml"
pass 'Restore rejects root before modifying files (simulated EUID)'
bash "$restore" --yes > "$CASE_DIR/restore.log"
check_absent "$RIME_TARGET/cangjie.custom.yaml"
check_absent "$RIME_TARGET/default.custom.yaml"
check_absent "$RIME_TARGET/lua/cj_caps_lock.lua"
check_absent "$CONF_TARGET/rime.conf"
pass 'Fresh-install rollback removes newly installed files'

new_case existing
mkdir -p "$RIME_TARGET/lua" "$CONF_TARGET" "$XDG_CONFIG_HOME/fcitx5/table"
printf 'old schema\n' > "$RIME_TARGET/cangjie.schema.yaml"
printf 'old Lua\n' > "$RIME_TARGET/lua/ms_cangjie_space.lua"
printf 'patch:\n  schema_list:\n    - schema: other\n' > "$RIME_TARGET/default.custom.yaml"
printf 'PreeditMode=No\nUnrelatedSetting=keep\n' > "$CONF_TARGET/rime.conf"
printf 'original builtin Cangjie\n' > "$XDG_CONFIG_HOME/fcitx5/table/cangjie.conf"
printf 'original profile\n' > "$XDG_CONFIG_HOME/fcitx5/profile"
printf 'original main configuration\n' > "$XDG_CONFIG_HOME/fcitx5/config"
printf 'unused old filter\n' > "$RIME_TARGET/lua/cj_input_roots.lua"
run_install
[[ "$(cat "$CONF_TARGET/rime.conf")" == $'PreeditMode=No\nUnrelatedSetting=keep' ]]
[[ "$(cat "$RIME_TARGET/default.custom.yaml")" == $'patch:\n  schema_list:\n    - schema: other' ]]
pass 'Existing rime.conf and default.custom.yaml are preserved byte-for-byte'
[[ "$(cat "$XDG_CONFIG_HOME/fcitx5/profile")" == 'original profile' ]]
[[ "$(cat "$XDG_CONFIG_HOME/fcitx5/config")" == 'original main configuration' ]]
[[ "$(cat "$XDG_CONFIG_HOME/fcitx5/table/cangjie.conf")" == 'original builtin Cangjie' ]]
[[ "$(cat "$RIME_TARGET/lua/cj_input_roots.lua")" == 'unused old filter' ]]
pass 'Original input-method list, builtin Cangjie, main config and old filter survive'
restore=$(backup_path)
[[ "$(cat "$(dirname "$restore")/files/rime/cangjie.schema.yaml")" == 'old schema' ]]
[[ "$(cat "$(dirname "$restore")/files/rime/lua/ms_cangjie_space.lua")" == 'old Lua' ]]
pass 'Changed existing scheme and Lua are backed up before replacement'
run_install
[[ "$(backup_path)" == "$restore" ]]
pass 'Repeated installation does not overwrite settings or create another backup'
bash "$restore" --yes > "$CASE_DIR/restore.log"
[[ "$(cat "$RIME_TARGET/cangjie.schema.yaml")" == 'old schema' ]]
[[ "$(cat "$RIME_TARGET/lua/ms_cangjie_space.lua")" == 'old Lua' ]]
check_absent "$RIME_TARGET/cangjie.dict.yaml"
[[ "$(cat "$CONF_TARGET/rime.conf")" == $'PreeditMode=No\nUnrelatedSetting=keep' ]]
pass 'Update rollback restores previous files and keeps unrelated settings'

new_case missing-dependency
export MOCK_MISSING_PACKAGE=librime-plugin-lua
if run_install; then echo 'Expected a missing-package failure' >&2; exit 1; fi
grep -q 'librime-plugin-lua' "$CASE_DIR/install.log"
check_absent "$RIME_TARGET"
check_absent "$XDG_STATE_HOME"
pass 'Missing dependency stops before settings or backup writes; no package installation'

new_case invalid-home
for invalid_home in '' 'relative-home'; do
  if (export HOME="$invalid_home" MOCK_MISSING_PACKAGE=librime-plugin-lua; unset XDG_DATA_HOME; run_install); then
    echo 'Expected invalid HOME to be rejected' >&2
    exit 1
  fi
  grep -q 'HOME 未設定或不是絕對路徑' "$CASE_DIR/install.log"
done
if (unset HOME XDG_DATA_HOME; export MOCK_MISSING_PACKAGE=librime-plugin-lua; run_install); then
  echo 'Expected unset HOME to be rejected' >&2
  exit 1
fi
grep -q 'HOME 未設定或不是絕對路徑' "$CASE_DIR/install.log"
check_absent "$XDG_STATE_HOME"
pass 'Empty, relative and unset HOME fail before checking dependencies'

new_case missing-source
rm -- "$CASE_DIR/package/rime/lua/cj_13k_star.lua"
if run_install; then echo 'Expected a missing-source failure' >&2; exit 1; fi
check_absent "$RIME_TARGET"
check_absent "$XDG_STATE_HOME"
pass 'Incomplete package stops before writing user files'

new_case write-failure
mkdir -p "$RIME_TARGET"
printf 'old schema\n' > "$RIME_TARGET/cangjie.schema.yaml"
printf 'old dictionary config\n' > "$RIME_TARGET/cangjie.dict.yaml"
export MOCK_FAIL_WRITE=1
if run_install; then echo 'Expected a write failure' >&2; exit 1; fi
grep -q '複製方案檔案失敗' "$CASE_DIR/install.log"
if grep -q '\[4/4\]' "$CASE_DIR/install.log"; then echo 'False success message' >&2; exit 1; fi
[[ "$(cat "$RIME_TARGET/cangjie.dict.yaml")" == 'old dictionary config' ]]
[[ -z "$(find "$RIME_TARGET" -name '.cangjie3-tmp.*' -print)" ]]
pass 'Interrupted copy keeps the destination intact and removes the temporary file'
unset MOCK_FAIL_WRITE
restore=$(backup_path)
bash "$restore" --yes > "$CASE_DIR/restore.log"
[[ "$(cat "$RIME_TARGET/cangjie.schema.yaml")" == 'old schema' ]]
check_absent "$RIME_TARGET/cangjie.custom.yaml"
check_absent "$CONF_TARGET/rime.conf"
pass 'Partial copy failure reports its stage and can be rolled back'

new_case backup-failure
mkdir -p "$RIME_TARGET"
printf 'old schema\n' > "$RIME_TARGET/cangjie.schema.yaml"
export MOCK_FAIL_BACKUP=1
if run_install; then echo 'Expected a backup failure' >&2; exit 1; fi
[[ "$(cat "$RIME_TARGET/cangjie.schema.yaml")" == 'old schema' ]]
check_absent "$RIME_TARGET/cangjie.custom.yaml"
grep -q '備份尚未完成' "$CASE_DIR/install.log"
if grep -q '備份／還原指令' "$CASE_DIR/install.log" || [[ -n "$(backup_path)" ]]; then
  echo 'Incomplete backup published a restore script or command' >&2
  exit 1
fi
pass 'Backup failure prevents all destination writes and offers no restore command'

new_case invalid-target
mkdir -p "$RIME_TARGET/cangjie.custom.yaml"
printf 'old schema\n' > "$RIME_TARGET/cangjie.schema.yaml"
if run_install; then echo 'Expected an invalid-target failure' >&2; exit 1; fi
[[ "$(cat "$RIME_TARGET/cangjie.schema.yaml")" == 'old schema' ]]
check_absent "$XDG_STATE_HOME"
pass 'Invalid destination is rejected before any replacement'

check_absent "$FORBIDDEN_LOG"
pass 'No Fcitx5, D-Bus, process-control, sudo, apt or startup command was executed'
printf '\n%s checks passed (isolated Bash filesystem tests, not a Linux graphical session).\n' "$PASS_COUNT"
