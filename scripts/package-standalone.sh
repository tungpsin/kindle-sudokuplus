#!/bin/sh
# Builds the standalone (no KUAL) KindleSudokuPlus package.
#
#   sh scripts/package-standalone.sh [app-binary]
#
# Produces:
#   dist/kindlesudokuplus              the single file to copy to the Kindle
#   dist/kindlesudokuplus.sh           launcher for volumes that refuse exec
#   dist/kindlesudokuplus-documents.zip  the folder bundle (alternative layout)
#
# The app has no embedded assets, so a single file is enough to play.
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="${1:-$ROOT/builddir_kindlehf/kindlesudokuplus}"
OUT="$ROOT/dist"
STAGE="$OUT/.stage"
EXT="$STAGE/kindlesudokuplus"

rm -rf "$OUT" "$STAGE"
mkdir -p "$OUT"
mkdir -p "$EXT/bin" "$EXT/data"

# Single file deliverable: copy it and run it.
cp "$BIN" "$OUT/kindlesudokuplus"
chmod +x "$OUT/kindlesudokuplus"
cp "$ROOT/extension/kindlesudokuplus/kindlesudokuplus.sh" "$OUT/kindlesudokuplus.sh"
chmod +x "$OUT/kindlesudokuplus.sh"

# Folder bundle for people who prefer a normal directory.
cp "$ROOT/extension/kindlesudokuplus/start.sh" "$EXT/start.sh"
cp "$BIN" "$EXT/bin/kindlesudokuplus"
cp "$ROOT/LICENSE" "$ROOT/THIRD_PARTY_NOTICES" "$EXT/" 2>/dev/null || true

chmod +x "$EXT/start.sh" "$EXT/bin/kindlesudokuplus" 2>/dev/null || true

cat > "$EXT/README-INSTALL.txt" <<'TXT'
KindleSudokuPlus - standalone install (no KUAL required)

Option A - single file
  Copy the file "kindlesudokuplus" anywhere on the Kindle, for example into
  /mnt/us/Documents, and run it:

      /mnt/us/Documents/kindlesudokuplus

  If you see "Permission denied" the filesystem dropped the executable bit or
  refuses to execute files. Either start it through the dynamic loader:

      /lib/ld-linux-armhf.so.3 /mnt/us/Documents/kindlesudokuplus

  or run the helper script placed next to it:

      sh /mnt/us/Documents/kindlesudokuplus.sh

Option B - folder
  Copy the kindlesudokuplus folder into /mnt/us/Documents and run:

      sh /mnt/us/Documents/kindlesudokuplus/start.sh

Game data:
  Save game:   kindlesudokuplus.sdr/data/save.json
  Statistics:  kindlesudokuplus.sdr/data/stats.json
  Settings:    kindlesudokuplus.sdr/data/settings.txt
  App log:     kindlesudokuplus.sdr/data/kindlesudokuplus.log
TXT

( cd "$STAGE" && zip -r "$OUT/kindlesudokuplus-documents.zip" kindlesudokuplus >/dev/null )
rm -rf "$STAGE"
echo "Created: $OUT/kindlesudokuplus + kindlesudokuplus.sh (single file)"
echo "Created: $OUT/kindlesudokuplus-documents.zip"
