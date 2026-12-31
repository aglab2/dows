#!/bin/bash
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEPS="$PROJECT_DIR/build/macos-deps"
PREFIX="$DEPS/prefix"
CMAKE="${CMAKE:-cmake}"
JOBS="${JOBS:-$(sysctl -n hw.ncpu)}"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-12.0}"

CMAKE="$(command -v "$CMAKE")" || { echo "error: cmake is not found" >&2; exit 1; }
# nothing from Homebrew or MacPorts may be picked up by the builds
export PATH="/usr/bin:/bin:/usr/sbin:/sbin"
unset CPATH LIBRARY_PATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH PKG_CONFIG_PATH CFLAGS CXXFLAGS CPPFLAGS LDFLAGS

KEY="$(shasum -a 256 "$PROJECT_DIR/scripts/build-deps-macos.sh" | cut -d ' ' -f 1)"
if [ "$(cat "$DEPS/key" 2>/dev/null || true)" != "$KEY" ]; then
    rm -rf "$DEPS/src" "$DEPS/obj" "$DEPS/stamp" "$PREFIX"
    mkdir -p "$DEPS"
    echo "$KEY" >"$DEPS/key"
fi

mkdir -p "$DEPS/download" "$DEPS/src" "$DEPS/obj" "$DEPS/stamp" "$PREFIX"

fetch() {
    local name="$1" version="$2" sha="$3" url="$4"
    local archive="$DEPS/download/$name-$version.tar"
    STAMP="$DEPS/stamp/$name-$version-$MACOSX_DEPLOYMENT_TARGET"
    SRC="$DEPS/src/$name-$version"
    OBJ="$DEPS/obj/$name-$version-$MACOSX_DEPLOYMENT_TARGET"
    [ ! -e "$STAMP" ] || return 1

    echo "=== $name $version"
    if [ ! -f "$archive" ]; then
        curl -fL --retry 3 --proto '=https' --proto-redir '=https' -o "$archive.part" "$url"
        mv "$archive.part" "$archive"
    fi
    if ! echo "$sha  $archive" | shasum -a 256 -c - >/dev/null; then
        echo "error: wrong checksum of $archive" >&2
        exit 1
    fi
    rm -rf "$SRC" "$OBJ"
    mkdir -p "$SRC" "$OBJ"
    tar -xf "$archive" -C "$SRC" --strip-components 1
}

cmake_build() {
    "$CMAKE" -S "$SRC" -B "$OBJ" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_MAKE_PROGRAM=/usr/bin/make \
        -DCMAKE_INSTALL_PREFIX="$PREFIX" \
        -DCMAKE_INSTALL_LIBDIR=lib \
        -DCMAKE_INSTALL_NAME_DIR=@rpath \
        -DCMAKE_PLATFORM_NO_VERSIONED_SONAME=ON \
        -DCMAKE_PREFIX_PATH="$PREFIX" \
        -DCMAKE_IGNORE_PREFIX_PATH="/opt/homebrew;/usr/local;/opt/local" \
        -DCMAKE_FIND_FRAMEWORK=LAST \
        -DCMAKE_OSX_ARCHITECTURES=arm64 \
        -DCMAKE_OSX_DEPLOYMENT_TARGET="$MACOSX_DEPLOYMENT_TARGET" \
        "$@"
    "$CMAKE" --build "$OBJ" -j"$JOBS"
    "$CMAKE" --install "$OBJ" >/dev/null
}

# the bison of Xcode is too old for wrc
if fetch bison 3.8.2 9bba0214ccf7f1079c5d59210045227bcf619519840ebfa80cd3849cff5a5bf2 \
    https://ftp.gnu.org/gnu/bison/bison-3.8.2.tar.xz; then
    (cd "$OBJ" && "$SRC/configure" --prefix="$PREFIX" --disable-nls --disable-dependency-tracking \
        && make -j"$JOBS" && make install) >"$OBJ.log" 2>&1 || { tail -40 "$OBJ.log" >&2; exit 1; }
    touch "$STAMP"
fi

if fetch libpng 1.6.59 d80dd2a38a37f803cb9b6ac7b14bd6e74ddc3b654780a8380bdf93523fdb4389 \
    https://downloads.sourceforge.net/project/libpng/libpng16/1.6.59/libpng-1.6.59.tar.xz; then
    cmake_build -DPNG_STATIC=OFF -DPNG_TESTS=OFF -DPNG_TOOLS=OFF -DPNG_FRAMEWORK=OFF
    touch "$STAMP"
fi

if fetch freetype 2.15.0 93cd47eb719c325107f2d3cf087d06299e944c3b48a40b55537302304dea1dd5 \
    https://downloads.sourceforge.net/project/freetype/freetype2/2.15.0/freetype-2.15.0.tar.xz; then
    cmake_build -DBUILD_SHARED_LIBS=ON -DFT_REQUIRE_PNG=ON -DFT_REQUIRE_ZLIB=ON \
        -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON
    touch "$STAMP"
fi

if fetch jpeg-turbo 3.2.2 6d47c2b56790451c118a7a5d6a905c7a0f0ca51ba7adeaf5321f576d95ed385a \
    https://github.com/libjpeg-turbo/libjpeg-turbo/releases/download/3.2.2/libjpeg-turbo-3.2.2.tar.gz; then
    cmake_build -DENABLE_STATIC=OFF -DWITH_JPEG8=ON -DWITH_TURBOJPEG=OFF
    touch "$STAMP"
fi

if fetch tiff 4.7.2 672bd7d10aee4606171afb864f3570b83340f6a33e2c186dc0512f7145ffdf6a \
    https://download.osgeo.org/libtiff/tiff-4.7.2.tar.gz; then
    cmake_build -DBUILD_SHARED_LIBS=ON -Dtiff-tools=OFF -Dtiff-tests=OFF -Dtiff-contrib=OFF -Dtiff-docs=OFF \
        -Dtiff-opengl=OFF -Dtiff-cxx=OFF -Dlzma=OFF -Dzstd=OFF -Dwebp=OFF -Djbig=OFF -Dlerc=OFF -Dlibdeflate=OFF
    touch "$STAMP"
fi

if fetch MoltenVK 1.4.2 6864db532f1dbbdb621a8d0ec13f24edae318fd9269dd3dd0cdff791334bb1cb \
    https://github.com/KhronosGroup/MoltenVK/archive/refs/tags/v1.4.2.tar.gz; then
    (
        mkdir -p "$DEPS/tools"
        ln -sf "$CMAKE" "$DEPS/tools/cmake"
        export PATH="$DEPS/tools:$PATH"
        cd "$SRC"
        ./fetchDependencies --macos
        xcodebuild build -quiet -project MoltenVKPackaging.xcodeproj \
            -scheme "MoltenVK Package (macOS only)" -configuration Release \
            ARCHS=arm64 ONLY_ACTIVE_ARCH=NO MACOSX_DEPLOYMENT_TARGET="$MACOSX_DEPLOYMENT_TARGET"
    ) >"$OBJ.log" 2>&1 || { tail -60 "$OBJ.log" >&2; exit 1; }
    cp "$SRC/Package/Release/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib" "$PREFIX/lib/"
    install_name_tool -id @rpath/libMoltenVK.dylib "$PREFIX/lib/libMoltenVK.dylib"
    codesign --force --sign - "$PREFIX/lib/libMoltenVK.dylib"
    touch "$STAMP"
fi

echo "Dependencies are in $PREFIX"
