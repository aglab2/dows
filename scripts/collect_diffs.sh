#!/bin/sh
# Collect raw diffs of dows/src/<lib> against pristine wine sources, one folder per library.
# Usage: scripts/collect_diffs.sh [outdir]   (default: diff)
# Output: <outdir>/<lib>/vs-<base>.diff  (diff -ru wine -> dows; "Only in" lines mark added/removed files)
cd "$(dirname "$0")/.." || exit 1
OUT=${1:-diff}
BASES="wine-12.0-rc1:12.0-rc1 wine-12.0-rc3:12.0-rc3"

rm -rf "$OUT"
for d in src/*/; do
    lib=$(basename "$d")
    wlib=${lib#_}
    for b in $BASES; do
        dir=${b%%:*}; tag=${b##*:}
        w=$dir/dlls/$wlib
        [ -d "$w" ] || continue
        mkdir -p "$OUT/$lib"
        diff -ru --exclude=tests "$w" "src/$lib" > "$OUT/$lib/vs-$tag.diff"
    done
done
find "$OUT" -name '*.diff' -empty -delete
find "$OUT" -type d -empty -delete
wc -l "$OUT"/*/*.diff
