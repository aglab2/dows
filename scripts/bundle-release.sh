#!/bin/bash
set -euo pipefail

# DOWS Release Bundling Script
# Builds project in Release and ASAN setups, then bundles all libs + headers

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_DIR/build"
BUILD_RELEASE="$BUILD_DIR/release"
BUILD_ASAN="$BUILD_DIR/asan"
BUNDLE_DIR="$PROJECT_DIR/dows-release"
VERSION="$(date +%Y%m%d)"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

log_info()  { echo -e "${GREEN}[INFO]${NC}  $1"; }
log_warn()  { echo -e "${YELLOW}[WARN]${NC}  $1"; }
log_error() { echo -e "${RED}[ERROR]${NC} $1"; }
log_section() { echo -e "\n${BLUE}=== $1 ===${NC}"; }

build_config() {
    local build_dir="$1"
    local config_name="$2"
    local asan_cflags="${3:-}"
    local asan_cxxflags="${4:-}"
    local asan_ldflags="${5:-}"

    # Configure if needed (incremental: only reconfigure when necessary)
    if [ ! -f "$build_dir/CMakeCache.txt" ]; then
        log_info "Configuring $config_name build..."
        cmake -S "$PROJECT_DIR" -B "$build_dir" \
            -DCMAKE_BUILD_TYPE="Release" \
            -DCMAKE_C_FLAGS="$asan_cflags" \
            -DCMAKE_CXX_FLAGS="$asan_cxxflags" \
            -DCMAKE_EXE_LINKER_FLAGS="$asan_ldflags" \
            -DCMAKE_SHARED_LINKER_FLAGS="$asan_ldflags"
    else
        log_info "Reusing existing $config_name build configuration (incremental)..."
    fi

    # Build (cmake --build is already incremental)
    log_info "Building $config_name with make -j$(nproc)..."
    local start_time=$(date +%s)
    if ! cmake --build "$build_dir" -j$(nproc) 2>&1; then
        log_error "$config_name build FAILED. Check errors above."
        exit 1
    fi
    local end_time=$(date +%s)
    local build_time=$((end_time - start_time))
    log_info "$config_name build complete. (took ${build_time}s)"
}

# Step 1: Prepare build directories (keep existing builds unless --clean)
log_section "Preparing build directories"
mkdir -p "$BUILD_DIR"

# Step 2: Build Release configuration
log_section "Build 1: Release"
build_config "$BUILD_RELEASE" "Release" "" "" ""

# Step 3: Build ASAN configuration (separate directory)
log_section "Build 2: Release + ASAN"
build_config "$BUILD_ASAN" "Release+ASAN" \
    "-fsanitize=address -fno-omit-frame-pointer" \
    "-fsanitize=address -fno-omit-frame-pointer" \
    "-fsanitize=address"

# Step 4: Create bundle directory structure
log_section "Creating bundle at $BUNDLE_DIR"
rm -rf "$BUNDLE_DIR"
mkdir -p "$BUNDLE_DIR/lib"
mkdir -p "$BUNDLE_DIR/asan"
mkdir -p "$BUNDLE_DIR/include"
mkdir -p "$BUNDLE_DIR/idl"

# Step 5: Copy libraries and .res files (from Release build)
log_info "Copying libraries and .res files..."
shopt -s nullglob
libs=("$BUILD_RELEASE/lib/"*.so)
lib_count=${#libs[@]}

if [ "$lib_count" -eq 0 ]; then
    log_warn "No shared libraries found in $BUILD_RELEASE/lib/"
    log_warn "Build may have failed. Check build output above."
else
    for lib in "${libs[@]}"; do
        cp "$lib" "$BUNDLE_DIR/lib/"
    done
    log_info "  Copied $lib_count shared libraries"
fi

# libSDL3.so has SONAME libSDL3.so (see cmake/sdl.cmake), so no .so.0 symlink is needed
sdl="$BUILD_RELEASE/lib/libSDL3.so"
if [ -e "$sdl" ]; then
    cp -a "$sdl" "$BUNDLE_DIR/lib/"
    log_info "  Bundled $(basename "$sdl") (SDL3 runtime)"
fi

cp "$PROJECT_DIR/SDL_GameControllerDB/gamecontrollerdb.txt" "$BUNDLE_DIR/lib/"

# Copy .res files (search build/release, buildx, and build/asan)
res_count=0
shopt -s nullglob
declare -A copied_res
for search_dir in "$BUILD_RELEASE/lib"; do
    shopt -s nullglob
    for res in "$search_dir/"*.res; do
        basename_res=$(basename "$res")
        # Skip playground.res - copied with executable
        if [[ "$basename_res" == "playground.res" ]]; then
            continue
        fi
        # Skip if already copied
        if [ -n "${copied_res[$basename_res]:-}" ]; then
            continue
        fi
        if [ -f "$res" ]; then
            cp "$res" "$BUNDLE_DIR/lib/"
            copied_res["$basename_res"]=1
            res_count=$((res_count + 1))
        fi
    done
done
if [ "$res_count" -gt 0 ]; then
    log_info "  Copied $res_count .res files"
fi

# Copy .rgs registry scripts (read by dows next to the dll when it is loaded)
rgs_count=0
for rgs in "$BUILD_RELEASE/lib/"*.rgs; do
    cp "$rgs" "$BUNDLE_DIR/lib/"
    rgs_count=$((rgs_count + 1))
done
if [ "$rgs_count" -gt 0 ]; then
    log_info "  Copied $rgs_count .rgs files"
fi

# Step 6: Copy executables and .res files
log_info "Copying executables..."
exe_count=0
for exe in playground wrc; do
    # Find executable in any build dir
    exe_path=""
    for search_dir in "$BUILD_RELEASE"; do
        if [ -f "$search_dir/$exe" ]; then
            exe_path="$search_dir/$exe"
            break
        fi
    done
    if [ -n "$exe_path" ]; then
        cp "$exe_path" "$BUNDLE_DIR/"
        chmod +x "$BUNDLE_DIR/$exe"
        exe_count=$((exe_count + 1))
    fi
    # Copy matching .res file from any build dir
    for search_dir in "$BUILD_RELEASE"; do
        if [ -f "$search_dir/$exe.res" ]; then
            cp "$search_dir/$exe.res" "$BUNDLE_DIR/"
            break
        fi
    done
done
log_info "  Copied $exe_count executables"

# Step 7: Copy Fonts directory
if [ -d "$BUILD_RELEASE/Fonts" ]; then
    log_info "Copying Fonts..."
    # install_fonts() (src/dows/config.c) only installs *.ttf, skip the rest
    mkdir -p "$BUNDLE_DIR/Fonts"
    cp "$BUILD_RELEASE/Fonts"/*.ttf "$BUNDLE_DIR/Fonts/"
fi

cp -r "$BUILD_RELEASE/src/atl/libatl.a" "$BUNDLE_DIR/"

# Step 8: Copy win.yaml
if [ -f "$PROJECT_DIR/win.yaml" ]; then
    log_info "Copying win.yaml..."
    cp "$PROJECT_DIR/win.yaml" "$BUNDLE_DIR/"
fi

# CMake helpers shared by everything built with this SDK
mkdir -p "$BUNDLE_DIR/cmake"
cp "$PROJECT_DIR/cmake/dows.cmake" "$BUNDLE_DIR/cmake/"

# Step 9: Copy include headers
log_info "Copying include headers..."
cd "$PROJECT_DIR/include"
find . \( -name "*.h" -o -name "*.rh" \) -type f | while read -r header; do
    dest_dir="$BUNDLE_DIR/include/$(dirname "$header")"
    mkdir -p "$dest_dir"
    cp "$header" "$BUNDLE_DIR/include/$header"
done
include_count=$(find "$BUNDLE_DIR/include" \( -name "*.h" -o -name "*.rh" \) | wc -l)
log_info "  Copied $include_count header files"

# SDL3 public headers, matching the bundled libSDL3.so (used as <SDL3/SDL.h>)
log_info "Copying SDL3 headers..."
mkdir -p "$BUNDLE_DIR/include/SDL3"
cp "$PROJECT_DIR/SDL/include/SDL3/"*.h "$BUNDLE_DIR/include/SDL3/"

# Step 10: Copy IDL headers (excluding wine/ and rpcrt4/ subdirs)
log_info "Copying IDL headers..."
cd "$PROJECT_DIR/idl"
find . -name "*.h" -type f ! -path "./wine/*" ! -path "./rpcrt4/*" | while read -r header; do
    dest_dir="$BUNDLE_DIR/idl/$(dirname "$header")"
    mkdir -p "$dest_dir"
    cp "$header" "$BUNDLE_DIR/idl/$header"
done
idl_count=$(find "$BUNDLE_DIR/idl" -name "*.h" | wc -l)
log_info "  Copied $idl_count IDL header files"

# Step 11: Copy ASAN libraries
log_section "Copying ASAN libraries"
shopt -s nullglob
asan_libs=("$BUILD_ASAN/lib/"*.so)
asan_count=${#asan_libs[@]}

if [ "$asan_count" -eq 0 ]; then
    log_warn "No ASAN shared libraries found in $BUILD_ASAN/lib/"
else
    for lib in "${asan_libs[@]}"; do
        cp "$lib" "$BUNDLE_DIR/asan/"
    done
    log_info "  Copied $asan_count ASAN shared libraries"
fi

# Copy .res files from ASAN build
asan_res_count=0
shopt -s nullglob
for res in "$BUILD_ASAN/lib/"*.res "$BUILD_ASAN/"*.res; do
    basename_res=$(basename "$res")
    if [ -f "$res" ]; then
        cp "$res" "$BUNDLE_DIR/asan/"
        asan_res_count=$((asan_res_count + 1))
    fi
done
if [ "$asan_res_count" -gt 0 ]; then
    log_info "  Copied $asan_res_count .res files"
fi

# Copy .rgs registry scripts from ASAN build
for rgs in "$BUILD_ASAN/lib/"*.rgs; do
    cp "$rgs" "$BUNDLE_DIR/asan/"
done

log_section "Bundle complete!"
echo "  Location: $BUNDLE_DIR"
echo "  Libraries: $lib_count .so files + $asan_count ASAN .so files"
echo "  Headers: $include_count include + $idl_count IDL"
echo "  Executables: $exe_count (playground, wrc)"
