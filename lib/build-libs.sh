#!/bin/sh
# Builds static libraries of GIFLIB and libimagequant from source on macOS (or another Unix-like system),
# using the same versions and patch as the prebuilt Windows libraries (see build-libs.bat).
# Linking these into shadron-gif.dylib makes it independent of any libraries installed on the user's system.
#
# Usage: lib/build-libs.sh [output directory]   (default: build/libs)
# Environment variables (optional):
#   CC        - C compiler (default: cc)
#   ARCHFLAGS - target flags, e.g. "-arch x86_64 -arch arm64 -mmacosx-version-min=10.13" for universal libraries -
#               should match the ones used to build the extension
#
# Requires Git. The output directory receives libgif.a and libimagequant.a. Their headers are in the include directory.

set -eu

GIFLIB_VERSION=6.1.3
GIFLIB_REPO=https://git.code.sf.net/p/giflib/code
LIQ_VERSION=2.18.0
LIQ_REPO=https://github.com/ImageOptim/libimagequant.git

LIB_DIR=$(cd "$(dirname "$0")" && pwd)
OUT_DIR=${1:-"$LIB_DIR/../build/libs"}
CC=${CC:-cc}
ARCHFLAGS=${ARCHFLAGS:-}
CFLAGS="-O2 -DNDEBUG $ARCHFLAGS"

WORK_DIR=$(mktemp -d)
trap 'rm -rf "$WORK_DIR"' EXIT

echo "Downloading sources"
git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$GIFLIB_VERSION" "$GIFLIB_REPO" "$WORK_DIR/giflib"
git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$LIQ_VERSION" "$LIQ_REPO" "$WORK_DIR/libimagequant"
# Not needed by Clang or GCC, but keeps the library code identical to the Windows build
git -C "$WORK_DIR/libimagequant" apply "$LIB_DIR/libimagequant-$LIQ_VERSION-msvc.patch"

mkdir -p "$OUT_DIR"

# build_lib <library file> <source directory> <source files...>
build_lib() {
    lib=$1
    src=$2
    shift 2
    obj="$WORK_DIR/obj/$lib"
    mkdir -p "$obj"
    for file in "$@"; do
        # CFLAGS is intentionally unquoted so that it is split into separate arguments
        $CC $CFLAGS -c "$src/$file" -o "$obj/${file%.c}.o"
    done
    rm -f "$OUT_DIR/$lib"
    if [ "$(uname)" = Darwin ]; then
        # Unlike ar, libtool also supports universal (multi-architecture) object files
        libtool -static -o "$OUT_DIR/$lib" "$obj"/*.o
    else
        ar rcs "$OUT_DIR/$lib" "$obj"/*.o
    fi
}

echo "Building GIFLIB $GIFLIB_VERSION"
build_lib libgif.a "$WORK_DIR/giflib" dgif_lib.c egif_lib.c gifalloc.c gif_err.c gif_font.c gif_hash.c openbsd-reallocarray.c quantize.c
echo "Building libimagequant $LIQ_VERSION"
build_lib libimagequant.a "$WORK_DIR/libimagequant" pam.c mediancut.c blur.c remap.c mempool.c kmeans.c nearest.c libimagequant.c
echo "Done: $OUT_DIR"
