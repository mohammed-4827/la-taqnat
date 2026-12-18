#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${CC:=x86_64-w64-mingw32-clang}" "${RC:=x86_64-w64-mingw32-windres}"
out=${1:-out}
mkdir -p "$out"
obj=$(mktemp)
layout=$(mktemp)
trap 'rm -f "$obj" "$layout"' EXIT
"$RC" -c 65001 -i app.rc -o "$obj"
"${CXX:-${CC%clang}clang++}" -std=c++17 -Os -fno-rtti -fno-exceptions -c text-layout.cpp -o "$layout"
"$CC" -static -std=c11 -Os -s -municode -mwindows -DUNICODE -D_UNICODE -ffunction-sections -fdata-sections -Wl,--gc-sections,--no-insert-timestamp,--delayload=comdlg32.dll,--delayload=dwmapi.dll,--delayload=dwrite.dll,--delayload=bcrypt.dll main.c "$obj" "$layout" -lc++ -Wl,--stack,8388608 -lwindowscodecs -lwtsapi32 -ldwrite -lole32 -o "$out/LaTaqnat.exe" -lcomdlg32 -lcomctl32 -lmsimg32 -lshcore -lgdi32 -luser32 -lshell32 -ladvapi32 -lbcrypt -ldwmapi -ldelayimp
case "$CC" in *i686*) arch=x86;; *) arch=x64;; esac
mkdir -p "$out/tools"
cp "vendor/ots/$arch/"* "$out/tools/"
cp -R fonts notices artwork "$out/"
if [ ! -e "$out/azkar.ini" ]; then cp azkar.ini "$out/"; fi
