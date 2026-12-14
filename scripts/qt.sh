#!/usr/bin/env bash
# Run from build/arm after fetching the pinned sources.
set -euo pipefail
root=$PWD
tc=arm-kobo-linux-gnueabihf
export PATH="$root/x-tools/$tc/bin:$PATH"
sysroot=$root/x-tools/$tc/$tc/sysroot
jobs=${JOBS:-4}
if [[ ! -f qtbuild/Makefile ]]; then
    git -C qtbase apply --reverse --check ../setup/qt5/patches/qt5.15.patch 2>/dev/null ||
        git -C qtbase apply ../setup/qt5/patches/qt5.15.patch
    mkdir -p qtbuild
    cd qtbuild
    MAKEFLAGS="-j$jobs" ../qtbase/configure -opensource -confirm-license -release -shared \
        -prefix /mnt/onboard/.adds/kobochess/qt -extprefix "$root/qt" \
        -hostprefix "$root/host" -sysroot "$sysroot" -xplatform "$tc-g++" \
        -qt-zlib -qt-libpng -qt-libjpeg -qt-freetype -qt-harfbuzz -qt-pcre \
        -no-zstd -no-openssl -no-glib -no-xcb -no-xkbcommon -no-dbus -no-fontconfig \
        -no-opengl -no-cups -no-icu -no-iconv -no-tslib -no-feature-sql -linuxfb \
        -nomake tests -nomake examples -no-compile-examples
    cd "$root"
fi
make -C qtbuild -j"$jobs"
make -C qtbuild install
