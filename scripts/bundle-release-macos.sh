#!/bin/bash
set -euo pipefail

# macOS counterpart of bundle-release.sh: builds dows and bundles libs + headers.
# Libraries that dows needs are built from sources by build-deps-macos.sh and bundled as well.

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="$PROJECT_DIR/build/macos-release"
DEPS="$PROJECT_DIR/build/macos-deps/prefix"
BUNDLE="$PROJECT_DIR/dows-release"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-12.0}"

"$PROJECT_DIR/scripts/build-deps-macos.sh"

cmake -S "$PROJECT_DIR" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DCMAKE_MAKE_PROGRAM=/usr/bin/make \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$MACOSX_DEPLOYMENT_TARGET"
cmake --build "$BUILD" -j"${JOBS:-$(sysctl -n hw.ncpu)}"

rm -rf "$BUNDLE"
mkdir -p "$BUNDLE/lib" "$BUNDLE/Fonts" "$BUNDLE/include" "$BUNDLE/idl" "$BUNDLE/cmake" "$BUNDLE/deps/lib"

cp "$BUILD/lib/"*.dylib "$BUILD/lib/"*.res "$BUNDLE/lib/"
find "$BUILD/lib" -name '*.rgs' -exec cp {} "$BUNDLE/lib/" \;
cp "$PROJECT_DIR/SDL_GameControllerDB/gamecontrollerdb.txt" "$BUNDLE/lib/"

# freetype and MoltenVK are opened with dlopen, others are linked
for name in libpng16.16 libfreetype.6 libjpeg.8 libtiff.6 libMoltenVK; do
    cp -L "$DEPS/lib/$name.dylib" "$BUNDLE/lib/$name.dylib"
done

# headers and libraries that plugins are built with
cp -R "$DEPS/include" "$BUNDLE/deps/include"
cp -R "$DEPS/lib/"*.dylib "$BUNDLE/deps/lib/"

# have to be distributed with the libraries
mkdir "$BUNDLE/licenses"
for lib in libpng freetype jpeg-turbo tiff MoltenVK; do
    for file in "$PROJECT_DIR/build/macos-deps/src/$lib"-*/LICENSE*; do
        [ ! -f "$file" ] || cp "$file" "$BUNDLE/licenses/$lib-$(basename "$file")"
    done
done
cp "$PROJECT_DIR/build/macos-deps/src/freetype"-*/docs/FTL.TXT "$BUNDLE/licenses/freetype-FTL.TXT"
cp "$PROJECT_DIR/SDL/LICENSE.txt" "$BUNDLE/licenses/SDL-LICENSE.txt"

for lib in "$BUNDLE/lib/"*.dylib; do
    otool -l "$lib" | awk '$1 == "path" { print $2 }' | while read -r rpath; do
        [ "$rpath" = "@loader_path" ] || install_name_tool -delete_rpath "$rpath" "$lib" 2>/dev/null
    done
    otool -l "$lib" | grep -q 'path @loader_path ' || install_name_tool -add_rpath @loader_path "$lib" 2>/dev/null
    codesign --force --sign - "$lib" 2>/dev/null
done

cp "$BUILD/wrc" "$BUILD/src/atl/libatl.a" "$PROJECT_DIR/win.yaml" "$BUNDLE/"
cp "$BUILD/Fonts/"*.ttf "$BUNDLE/Fonts/"
cp "$PROJECT_DIR/cmake/dows.cmake" "$BUNDLE/cmake/"

(cd "$PROJECT_DIR/include" && find . \( -name '*.h' -o -name '*.rh' \) -print0 | cpio -0pdm --quiet "$BUNDLE/include")
(cd "$PROJECT_DIR/idl" && find . -name '*.h' ! -path './wine/*' ! -path './rpcrt4/*' -print0 | cpio -0pdm --quiet "$BUNDLE/idl")
mkdir -p "$BUNDLE/include/SDL3"
cp "$PROJECT_DIR/SDL/include/SDL3/"*.h "$BUNDLE/include/SDL3/"

if otool -L "$BUNDLE/lib/"*.dylib | grep -E '^[[:space:]]+(/opt/|/usr/local/|/Users/)'; then
    echo "error: libraries outside of the bundle are still referenced" >&2
    exit 1
fi
echo "Bundled to $BUNDLE"
