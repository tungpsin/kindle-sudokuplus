#!/bin/sh
# Builds the KUAL package.
#
#   sh scripts/package-kual.sh [app-binary]
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="${1:-$ROOT/builddir_kindlehf/kindlesudokuplus}"
OUT="$ROOT/dist"
STAGE="$OUT/.stage"
EXT="$STAGE/kindlesudokuplus"

rm -rf "$STAGE"
mkdir -p "$OUT"
mkdir -p "$EXT/bin" "$EXT/data"
cp "$ROOT/extension/kindlesudokuplus/config.xml" "$EXT/config.xml"
cp "$ROOT/extension/kindlesudokuplus/menu.json" "$EXT/menu.json"
cp "$ROOT/extension/kindlesudokuplus/start.sh" "$EXT/start.sh"
cp "$ROOT/extension/kindlesudokuplus/bin/start.sh" "$EXT/bin/start.sh"
cp "$BIN" "$EXT/bin/kindlesudokuplus"
cp "$ROOT/LICENSE" "$ROOT/THIRD_PARTY_NOTICES" "$EXT/" 2>/dev/null || true
chmod +x "$EXT/bin/start.sh" "$EXT/bin/kindlesudokuplus"

cat > "$EXT/README-INSTALL.txt" <<'TXT'
Copy this entire kindlesudokuplus folder to:

  /mnt/us/extensions/kindlesudokuplus

Then open KUAL and launch KindleSudokuPlus.

Game data:
  Save game:  /mnt/us/extensions/kindlesudokuplus/data/save.json
  Statistics: /mnt/us/extensions/kindlesudokuplus/data/stats.json
  Settings:   /mnt/us/extensions/kindlesudokuplus/data/settings.txt
TXT

( cd "$STAGE" && zip -r "$OUT/kindlesudokuplus-kual.zip" kindlesudokuplus >/dev/null )
rm -rf "$STAGE"
echo "Created: $OUT/kindlesudokuplus-kual.zip"
