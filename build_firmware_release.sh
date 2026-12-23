#! /usr/bin/env bash

# Stop at the first failing step, a failed build must never end up in dist/
set -euo pipefail

# Find platformio: on the PATH, or in the default install (bin on Linux/macOS, Scripts on Windows)
if command -v pio >/dev/null 2>&1; then
  platformio="pio"
elif command -v platformio >/dev/null 2>&1; then
  platformio="platformio"
elif [ -x ~/.platformio/penv/bin/platformio ]; then
  platformio=~/.platformio/penv/bin/platformio
elif [ -x ~/.platformio/penv/Scripts/platformio.exe ]; then
  platformio=~/.platformio/penv/Scripts/platformio.exe
else
  echo "platformio not found" >&2
  exit 1
fi

# esptool may be installed in PlatformIO's own Python
PATH="$PATH:$HOME/.platformio/penv/bin:$HOME/.platformio/penv/Scripts"
if ! command -v esptool >/dev/null 2>&1; then
  echo "esptool not found, install it with: pip install esptool" >&2
  exit 1
fi

# Today's version, or the next free one (.1, .2) when it is already released: a release has a tag
# on GitHub. A build that isn't released yet keeps its version, so building it again is fine.
version=$(date +%y.%m.%d)
name=$(date +%Y-%m-%d)
tags=$(git ls-remote --tags origin)
suffix=""
number=0
while grep -q "refs/tags/${version}${suffix}\$" <<< "$tags"; do
  number=$((number + 1))
  suffix=".$number"
done
version="$version$suffix"
name="$name$suffix"
echo "Building release $version"

# Bump the version in settings.h
search="^    String grill_firmware_version.*"
replace="    String grill_firmware_version       = \"$version\";"

# -i.bak works with both GNU sed (Linux, Git Bash) and BSD sed (macOS), plain -i "" is BSD only
sed -i.bak "s#${search}#${replace}#" src/Settings.h
rm src/Settings.h.bak

if ! grep -q "grill_firmware_version       = \"$version\";" src/Settings.h; then
  echo "Version bump in src/Settings.h failed" >&2
  exit 1
fi

# Build, a failed build stops the script here (set -e) before anything is copied
"$platformio" run

# Copy ota update
cp .pio/build/esp32dev/firmware.bin dist/grilly-plus-$name-ota.bin

# Build full flash firmware including partitions, bootloader,...
esptool --chip esp32 merge-bin -o dist/grilly-plus-$name-full.bin \
  --flash-mode dio --flash-size 4MB \
  0x1000 .pio/build/esp32dev/bootloader.bin \
  0x8000 .pio/build/esp32dev/partitions.bin \
  0xe000 ~/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin \
  0x10000 .pio/build/esp32dev/firmware.bin

# How to release
# - On a branch release-yy.mm.dd: run ./build_firmware_release.sh. It adds .1, .2 to the version for
#   another release on the same day
# - Add the release's section to changelog.md
# - Commit the version bump, changelog and new dist, open a PR whose description is the short
#   release notes (under ~2000 characters, grills read them)
# - Merging the PR tags the merge commit and publishes the release with both bins
#   (.github/workflows/release.yml)
