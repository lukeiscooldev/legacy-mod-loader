#!/bin/sh
# Cross-compiles the loader + hello mod with the Android NDK.
# Termux's clang can't build 32-bit ARM (no arm sysroot), so build on PC/CI.
#   export NDK=/path/to/android-ndk-r26b
#   sh build.sh            # builds armeabi-v7a (32-bit APK)
#   sh build.sh arm64      # builds arm64-v8a  (64-bit APK)
set -e
: "${NDK:?set NDK to your Android NDK root}"
ABI="${1:-armv7}"
TC="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
API=24
case "$ABI" in
  armv7|arm32) CLANG="$TC/armv7a-linux-androideabi${API}-clang++"; OUT=out/armeabi-v7a ;;
  arm64)       CLANG="$TC/aarch64-linux-android${API}-clang++";     OUT=out/arm64-v8a ;;
  *) echo "unknown ABI: $ABI"; exit 1 ;;
esac
FLAGS="-shared -fPIC -O2 -fvisibility=hidden -std=c++17 -llog"
mkdir -p "$OUT"
"$CLANG" $FLAGS loader/modloader.cpp -o "$OUT/libmodloader.so"
"$CLANG" $FLAGS mods/hello_mod.cpp   -o "$OUT/hello_mod.so"
"$CLANG" $FLAGS mods/test_menu.cpp  -o "$OUT/test_menu.so"
echo "done -> $OUT/libmodloader.so (APK: lib/$(basename $OUT)/) + $OUT/hello_mod.so + $OUT/test_menu.so (mods/)"
