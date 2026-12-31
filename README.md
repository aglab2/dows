# dows

dows is a set of Wine libraries compiled natively for Linux (x64) and macOS (ARM64). It lets Windows programs be built from source as native programs.
The goal is to allow using Linux/macOS native libraries mixed with Win32 UI code.

3 major design choices were made to handle this:

1) No dll loader. Native libraries are used, hence no embedded resources. Customer loader is used instead.
2) No wineserver. It is bundled directly in the binary which means no IPC/APC but much cheaper calls to server API.
3) UTF-32 are used instead of UTF-16 to use native libc string functions.

# How to build

Fetch the submodules first:

```
git submodule update --init --recursive
```

The result of a build is the `dows-release` folder: libraries, headers, fonts and CMake helpers that programs are built with.

## Linux

Docker is needed.

```
docker build -t dows .
docker run --rm -u $(id -u):$(id -g) -v "$PWD":/workspace dows bash scripts/bundle-release.sh
```

## macOS

The full Xcode and [CMake](https://cmake.org/download/) 3.24 or later are needed.

```
./scripts/bundle-release-macos.sh
```

The first build also downloads and builds the dependencies, which takes several minutes. They are built again when `scripts/build-deps-macos.sh` changes.
