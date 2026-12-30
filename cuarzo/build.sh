#!/bin/bash
# Builds WPE WebKit in a Fedora container (no need to install its dependencies) and installs it in
# <repo>/install, where it runs from: what's installed knows that path, so run this again after moving the repo.
#
#   cuarzo/build.sh            all: image, configure, build, install
#   JOBS=8 cuarzo/build.sh     fewer jobs (each may need about 2 GB of memory)
#
# The sources are WPE WebKit's release with the changes in cuarzo/patches already applied. They're kept there to apply them
# again (patch -p1) to a newer release. WebKit's options are in cuarzo/options, which Cuarzo's packages also use.
set -e
ROOT=$(realpath "$(dirname "$0")/..")
IMAGE=cz-webkit-build:f42-2 # Another tag when the Containerfile changes, so the image is built again
JOBS=${JOBS:-10}
SRC=/cz-webkit # In the container: always the same, so after moving the repo most of it isn't compiled again

podman image exists $IMAGE || podman build -t $IMAGE -f "$ROOT/cuarzo/Containerfile" "$ROOT/cuarzo"
mkdir -p "$ROOT/.ccache" "$ROOT/build" "$ROOT/install"

run() {
    podman run --rm --name cz-webkit-build --security-opt label=disable --pids-limit=-1 \
        -v "$ROOT:$SRC" -v "$ROOT/install:$ROOT/install" -w $SRC \
        -e CCACHE_DIR=$SRC/.ccache -e CCACHE_SLOPPINESS=pch_defines,time_macros -e CC=clang -e CXX=clang++ $IMAGE bash -ec "$1"
}

run "
if [ ! -f build/build.ninja ] || [ cuarzo/build.sh -nt build/build.ninja ] || [ cuarzo/options -nt build/build.ninja ] ||
   ! grep -qxF 'CMAKE_INSTALL_PREFIX:PATH=$ROOT/install' build/CMakeCache.txt; then
    cmake -S . -B build -G Ninja \
        \$(cat cuarzo/options) \
        -DCMAKE_INSTALL_PREFIX='$ROOT/install' -DCMAKE_INSTALL_LIBDIR=lib64 -DCMAKE_INSTALL_LIBEXECDIR=libexec \
        -DCMAKE_INSTALL_RPATH='$ROOT/install/lib64' \
        -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
        -DCMAKE_C_FLAGS=-fcf-protection=none -DCMAKE_CXX_FLAGS=-fcf-protection=none \
        -DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld
fi
nice ninja -C build -j$JOBS
"

# What's running would crash if its files were replaced
# (not grep's exit status: it's an error if any process can't be read, even if others matched)
if [ -n "$(grep -lsF "$ROOT/install/" /proc/[0-9]*/maps || true)" ]; then
    echo "WebKit is built, but not installed: it's in use. Close the apps that show web pages (Voyager, Mail) and run this again."
    exit 1
fi

run "
nice ninja -C build install

# Few distributions have librice: it goes with WebKit
cp -a --remove-destination /usr/lib64/librice-*.so* install/lib64/

# WebKit's headers include libsoup's: also installed, so apps are built without its development package
cp -r /usr/include/libsoup-3.0 install/include/
sed '/^Requires.private/d; s|^prefix=.*|prefix=$ROOT/install|; s|^libdir=.*|libdir=$ROOT/install/lib64|; s|^includedir=.*|includedir=$ROOT/install/include|' \
    /usr/lib64/pkgconfig/libsoup-3.0.pc > install/lib64/pkgconfig/libsoup-3.0.pc
ln -sf /usr/lib64/libsoup-3.0.so.0 install/lib64/libsoup-3.0.so
"
