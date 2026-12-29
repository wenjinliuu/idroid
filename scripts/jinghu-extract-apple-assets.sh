#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later

# Extracts prebuilt Apple-side guest binaries and Metal bundles from an official
# tiann/iDroid Release APK into the build/ tree layout expected by scripts/build-apk.sh,
# so a Linux-only CI runner can build a complete APK without a Mac Xcode runner.
set -eu

if [ $# -lt 1 ] || [ $# -gt 2 ]; then
  echo "usage: $0 OFFICIAL_APK [OUT_BUILD_DIR]" >&2
  exit 2
fi

APK=$1
OUT=${2:-build}

if [ ! -f "$APK" ]; then
  echo "jinghu-extract-apple-assets.sh: APK not found: $APK" >&2
  exit 1
fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

unzip -q "$APK" 'assets/*' -d "$TMP"
A="$TMP/assets"

copy_file() {
  src="$A/$1"
  dst="$OUT/$2"
  if [ ! -f "$src" ]; then
    echo "jinghu-extract-apple-assets.sh: missing file in APK: assets/$1" >&2
    exit 1
  fi
  mkdir -p "$(dirname "$dst")"
  cp -f "$src" "$dst"
}

copy_dir() {
  src="$A/$1"
  dst="$OUT/$2"
  if [ ! -d "$src" ]; then
    echo "jinghu-extract-apple-assets.sh: missing directory in APK: assets/$1" >&2
    exit 1
  fi
  rm -rf "$dst"
  mkdir -p "$(dirname "$dst")"
  cp -R "$src" "$dst"
}

# Metal guest bundles (iOS, watchOS, macOS). Note: assets/gpu-vision/tiles.dylib
# is cross-compiled on Linux directly by scripts/build-apk.sh using NDK clang/ld64.lld.
copy_dir  gpu/reims-graphics.bundle          gpu/bundle/reims-graphics.bundle
copy_dir  gpu-watch/reims-graphics.bundle    gpu/bundle-watch/reims-graphics.bundle
copy_dir  gpu-mac/reims-graphics.bundle      gpu/bundle-mac/reims-graphics.bundle

# Camera, AirPlay, Audio (iOS + macOS), Gamepad.
copy_file camera/ISP.mediacapture            camera/ISP.mediacapture
copy_file daemons/idroid-camera-zoom.dylib   camera/idroid-camera-zoom.dylib
copy_file airplay/H264H7.videoencoder        guest-airplay/H264H7.videoencoder
copy_dir  audio/iDroidAudio.driver           guest-audio/iDroidAudio.driver
copy_dir  audio-mac/iDroidAudio.driver       guest-audio-mac/iDroidAudio.driver
copy_dir  gamepad/GamepadOutput.plugin       guest-gamepad/GamepadOutput.plugin

# Unified daemons (iOS + tvOS) and helper dylibs.
copy_file daemons/idroid-daemon              guest-daemon/idroid-daemon
copy_file daemons-tv/idroid-daemon           guest-daemon/idroid-daemon-tvos
copy_file daemons/idroid-map-snapshot.dylib  guest-installer/idroid-map-snapshot.dylib
copy_file daemons/idroid-sensors.dylib       guest-installer/idroid-sensors.dylib
copy_file daemons/idroid-airdrop.dylib       guest-installer/idroid-airdrop.dylib
copy_file daemons/idroid-status-bar.dylib    guest-installer/idroid-status-bar.dylib

# macOS guest daemons.
copy_file daemons-mac/idroid-dns             guest-dns/idroid-dns-mac
copy_file daemons-mac/idroid-mac-input       guest-installer/idroid-mac-input
copy_file daemons-mac/idroid-location        guest-location/idroid-location-mac

# Hooks (iOS + tvOS).
copy_file hooks-ios/launchdhook-idroid.dylib guest-hooks/ios/launchdhook-idroid.dylib
copy_file hooks-ios/SystemHook-idroid.dylib  guest-hooks/ios/SystemHook-idroid.dylib
copy_file hooks-tvos/launchdhook-idroid.dylib guest-hooks/tvos/launchdhook-idroid.dylib
copy_file hooks-tvos/SystemHook-idroid.dylib  guest-hooks/tvos/SystemHook-idroid.dylib

# Stopwatch companion dylibs and Share/Files IPA installer app.
copy_file native-clock-phone/idroid-stopwatch.dylib guest-stopwatch/native-clock-phone/idroid-stopwatch.dylib
copy_file native-clock-watch/idroid-stopwatch.dylib guest-stopwatch/native-clock-watch/idroid-stopwatch.dylib
copy_dir  share/Payload                      guest-installer/share/Payload

# Restore executable bits on Mach-O executables stripped by APK zip packaging.
chmod +x \
  "$OUT/gpu/bundle/reims-graphics.bundle/reims-graphics" \
  "$OUT/gpu/bundle-watch/reims-graphics.bundle/reims-graphics" \
  "$OUT/gpu/bundle-mac/reims-graphics.bundle/Contents/MacOS/reims-graphics" \
  "$OUT/camera/ISP.mediacapture" \
  "$OUT/guest-airplay/H264H7.videoencoder" \
  "$OUT/guest-audio/iDroidAudio.driver/iDroidAudio" \
  "$OUT/guest-audio-mac/iDroidAudio.driver/Contents/MacOS/iDroidAudio" \
  "$OUT/guest-gamepad/GamepadOutput.plugin/GamepadOutput" \
  "$OUT/guest-daemon/idroid-daemon" \
  "$OUT/guest-daemon/idroid-daemon-tvos" \
  "$OUT/guest-dns/idroid-dns-mac" \
  "$OUT/guest-installer/idroid-mac-input" \
  "$OUT/guest-location/idroid-location-mac" \
  "$OUT/guest-installer/share/Payload/Install.app/Install" \
  "$OUT/guest-installer/share/Payload/Install.app/PlugIns/Share.appex/Share" \
  "$OUT/guest-installer/share/Payload/Install.app/PlugIns/Folder.appex/Folder"

REV="unknown"
if [ -f "$A/revision.txt" ]; then
  REV=$(tr -d '\r\n' < "$A/revision.txt")
fi
echo "jinghu-extract-apple-assets.sh: extracted Apple-side assets from $APK (revision $REV) into $OUT"
