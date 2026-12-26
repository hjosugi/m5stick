#!/usr/bin/env bash
# Build an experimental Japanese-caption + apps image from a clean SDK snapshot.
# Run in ESP-IDF 6.0.3. No token, no device access, no changes to the checkout.
set -euo pipefail
umask 077
revision=09963075c537b223af5fca84a35e59fd831d0272
sdk=${1:?usage: bash build-muse.sh SDK_DIRECTORY sticks3|plus2|s3-206}
board=${2:?missing board}
case "$board" in
  sticks3|plus2|s3-206) ;;
  *) echo "unsupported board: $board" >&2; exit 2 ;;
esac
case "${MUSE_CALLS:-0}" in
  0) unset MUSE_CALLS ;;
  1) export MUSE_CALLS=1 ;;
  *) echo 'MUSE_CALLS must be 0 or 1' >&2; exit 2 ;;
esac
idf.py --version | grep -Fx 'ESP-IDF v6.0.3'
git -C "$sdk" cat-file -e "$revision^{commit}"
mkdir -p build
tree=$(mktemp -d "$PWD/build/muse-$board.XXXXXXXX")
echo "Working directory: $tree"
git -C "$sdk" archive "$revision" | tar -xf - -C "$tree"
cd "$tree/esp32"

# -Os exposes GCC's format-truncation warning for a host name up to 255 bytes
# long in a 48-byte message. Preserve the same bounded output without turning
# off warnings, signature checks, or either OTA slot.
python3 - <<'PY'
from pathlib import Path

def change(file, old, new):
    path = Path(file)
    text = path.read_text()
    if text.count(old) != 1:
        raise SystemExit(f"Unexpected SDK contents in {file}")
    path.write_text(text.replace(old, new))

change("sdkconfig.defaults", "CONFIG_COMPILER_OPTIMIZATION_PERF=y",
       "CONFIG_COMPILER_OPTIMIZATION_SIZE=y")
change("components/muse/muse_chat_session.cpp",
       """snprintf(err, err_cap, "Can't reach %s", s_host);""",
       """strlcpy(err, "Can't reach ", err_cap);
        strlcat(err, s_host, err_cap);""")
PY

export MUSE_SDK_TOKEN_FRAGMENT='' MUSE_APPS=1 MUSE_CJK=1
out=$(tools/muse/board.sh dir "$board")
tools/muse/board.sh build "$board"
for option in COMPILER_OPTIMIZATION_SIZE MUSE_CJK_FONT MUSE_WASM_APPS; do
  grep -Fx "CONFIG_$option=y" "$out/sdkconfig"
done
if [[ -n ${MUSE_CALLS:-} ]]; then
  grep -Fx 'CONFIG_MUSE_REALTIME_VOICE=y' "$out/sdkconfig"
fi
grep '^CONFIG_PARTITION_TABLE_CUSTOM_FILENAME=' "$out/sdkconfig"
wc -c "$out/muse-gadget.bin"
