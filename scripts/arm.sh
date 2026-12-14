#!/usr/bin/env bash
# Linux x86_64, Ubuntu 24.04. Only writes to build/. No upload to a device.
set -euo pipefail
export LC_ALL=C.UTF-8
cd "$(dirname "$0")/.."
project=$PWD
mkdir -p build/arm
cd build/arm
tc=arm-kobo-linux-gnueabihf
export PATH="$PWD/x-tools/$tc/bin:$PATH"
export JOBS=${JOBS:-4}

fetch() {
    local dir=$1 url=$2 revision=$3
    if [[ ! -d $dir/.git ]]; then
        git init -q "$dir"
        git -C "$dir" remote add origin "$url"
    fi
    if ! git -C "$dir" rev-parse --verify HEAD >/dev/null 2>&1; then
        git -C "$dir" fetch --depth 1 origin "$revision"
        git -C "$dir" checkout -q --detach FETCH_HEAD
    fi
    [[ $(git -C "$dir" rev-parse HEAD) == "$revision" ]] || {
        echo "Unexpected source revision in $dir. Use a fresh build directory."; exit 1;
    }
}
download() {
    [[ -s $1 ]] || curl -fL --retry 3 "$2" -o "$1"
    echo "$3  $1" | sha256sum -c -
}

fetch setup https://github.com/Rain92/kobo-qt-setup-scripts f3afd64f78af5bcd1f847760534c9d0fc47ffa7d
fetch qtbase https://invent.kde.org/qt/qt/qtbase.git 46aa5835798404f6608c9c3b881819ee10c5d351
fetch qpa https://github.com/Rain92/qt6-kobo-platform-plugin 50ecc846a26e032032235c7ea1903d0b0c2e1172
git -C qpa submodule update --init --recursive
fetch stockfish https://github.com/official-stockfish/Stockfish c3483fa9a7d7c0ffa9fcc32b467ca844cfb63790
download kobo.tar.zst https://github.com/koreader/koxtoolchain/releases/download/2026.08/kobo.tar.zst \
    326dd2a2a5ca371073c4ebc783d578f93f4122d83c46b84ec85b9e3ed5ff2305
download firmware.zip https://ereaderfiles.kobo.com/firmwares/kobo12/Oct2026/kobo-update-4.46.23852.zip \
    a6eb07598267edd7638b50e4631bd0c470adfb0da0662329533c9f1ee0790159
[[ -x x-tools/$tc/bin/$tc-g++ ]] || tar --zstd -xf kobo.tar.zst
"$tc-g++" --version
mkdir -p fw sys/lib app plugin replay
unzip -p firmware.zip KoboRoot.tgz | tar xz -C fw ./lib ./usr/local/Kobo/nickel ./usr/bin/flock ./bin/busybox
# The update contains versioned files, but most SONAME symlinks are on the device.
# Reconstruct those names only in the emulator root, never distribute firmware.
for name in ld libc libpthread libdl libm librt libresolv; do
    lib=fw/lib/$name-2.11.1.so
    soname=$("$tc-readelf" -d "$lib" | sed -n 's/.*SONAME.*\[\(.*\)\].*/\1/p')
    [[ $soname == *.so.* ]]
    cp "$lib" "sys/lib/$soname"
done
file fw/usr/local/Kobo/nickel
qemu-arm -L sys fw/bin/busybox --list | grep -Ex 'flock|pidof|cut' | sort | diff - <(printf 'cut\nflock\npidof\n')
git -C qpa apply --reverse --check "$project/scripts/inputs.patch" 2>/dev/null ||
    git -C qpa apply "$project/scripts/inputs.patch"
git -C qpa apply --reverse --check "$project/scripts/monochrome.patch" 2>/dev/null ||
    git -C qpa apply "$project/scripts/monochrome.patch"
cp "$project/src/mono_display.h" qpa/src/kobochessmono.h
python3 "$project/tests/launcher.py"
python3 "$project/tests/supervisor.py"
python3 "$project/tests/display-dump.py"
bash "$project/scripts/qt.sh"

qmake=$PWD/host/bin/qmake
"$qmake" -v
(cd plugin && "$qmake" ../qpa/koboplatformplugin.pro && make -j"$JOBS")
(cd app && "$qmake" "$project/KoboChess.pro" && make -j"$JOBS")
(cd replay && "$qmake" "$project/KoboChess.pro" "TOUCH_REPLAY=$PWD/../qpa" && make -j"$JOBS")
flags=(-O2 -march=armv7-a -mfpu=neon -mfloat-abi=hard)
"$tc-gcc" "${flags[@]}" -Wall -Wextra -Werror "$project/src/display_dump.c" -o display-dump
"$tc-gcc" "${flags[@]}" -Wall -DFBINK_FOR_KOBO -Iqpa/FBInk "$project/src/guard.c" \
    qpa/FBInk/Release/libfbink.a -lm -o guard
# Stockfish 11's armv7 Makefile can select softfp. Use the same hard-float compiler explicitly.
"$tc-g++" "${flags[@]}" -std=c++14 -pthread -DNDEBUG -Wno-psabi stockfish/src/*.cpp stockfish/src/syzygy/tbprobe.cpp -o sf-arm
"$tc-g++" "${flags[@]}" -std=c++14 -I"$project/src" "$project/tests/core.cpp" -o core-arm
"$tc-g++" "${flags[@]}" -std=c++14 -I"$project/src" "$project/tests/mono.cpp" -o mono-arm
qemu-arm -L "$PWD/x-tools/$tc/$tc/sysroot" ./mono-arm
python3 "$project/scripts/package.py"
