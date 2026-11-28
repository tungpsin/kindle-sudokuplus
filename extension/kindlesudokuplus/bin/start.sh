#!/bin/sh
# KUAL entry point: delegates to the launcher in the parent directory.
HERE="$(cd "$(dirname "$0")" && pwd)"
exec sh "$HERE/../start.sh"
