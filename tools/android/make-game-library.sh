#!/usr/bin/env bash
# Makes the game library for the Android app, from your own ROM, on a Linux
# computer (or Windows' WSL): Golden Sun: Dark Dawn's code translated to C++
# and compiled for Android (arm64) with the NDK.
#
# usage: make-game-library.sh ROM.nds [OUT.so]
#
# Run it from the folder of the "bright-dawn-host-tools" package (the one with
# bright-dawn and builder/ in it): that program has to carry the same version
# label as the app, or the app will not load the library.
#
# Needs Python 3.10 or later, about 2 GB of free space and a few GB of
# downloads (the NDK, unless ANDROID_NDK_HOME names one). Nothing of the game
# is kept but the library.
set -euo pipefail

if [ $# -lt 1 ]; then
  sed -n '2,13p' "$0"
  exit 1
fi
rom=$(realpath "$1")
out=$(realpath -m "${2:-bright-dawn-game.so}")
here=$(cd "$(dirname "$0")" && pwd)
api=28

[ -x "$here/bright-dawn" ] || { echo "error: $here/bright-dawn is not here: run this from the host tools package"; exit 1; }
[ -f "$here/builder/tools/gamebuilder/build_game.py" ] || { echo "error: no builder/ next to bright-dawn"; exit 1; }

ndk="${ANDROID_NDK_HOME:-}"
if [ -z "$ndk" ]; then
  ndk="$here/android-ndk-r27c"
  if [ ! -d "$ndk" ]; then
    echo "== Downloading the Android NDK (about 600 MB)"
    curl -fL -o "$here/ndk.zip" https://dl.google.com/android/repository/android-ndk-r27c-linux.zip
    unzip -q "$here/ndk.zip" -d "$here"
    rm -f "$here/ndk.zip"
  fi
fi
cxx="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android${api}-clang++"
[ -x "$cxx" ] || { echo "error: no compiler at $cxx"; exit 1; }

# The builder takes one program as the compiler. This one is the NDK's with
# the C++ runtime linked in, so that the library needs no other of ours.
wrapper=$(mktemp)
trap 'rm -f "$wrapper"' EXIT
printf '#!/bin/sh\nexec "%s" -static-libstdc++ "$@"\n' "$cxx" > "$wrapper"
chmod +x "$wrapper"

python3 "$here/builder/tools/gamebuilder/build_game.py" "$rom" \
  --program "$here/bright-dawn" \
  --compiler "$wrapper" \
  --out "$out" \
  --jobs "$(nproc)"

echo
echo "The game library: $out"
echo "Put it on the phone, with your ROM:"
echo "  adb shell mkdir -p /sdcard/Android/data/org.brightdawn.android/files/game"
echo "  adb push \"$out\" /sdcard/Android/data/org.brightdawn.android/files/game/bright-dawn-game.so"
echo "  adb push \"$rom\" /sdcard/Android/data/org.brightdawn.android/files/"
