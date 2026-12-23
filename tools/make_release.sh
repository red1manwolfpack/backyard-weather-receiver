#!/bin/sh
# Builds the install-page firmware (receiver and indoor sensor) from a clean copy of the last
# commit, so private.ini and src/secrets.h can never end up in the public files.
# Usage: tools/make_release.sh RECEIVER_VERSION INDOOR_VERSION   e.g. tools/make_release.sh 1.1.0 1.0.0
# Writes docs/firmware/<name>-<version>/ and docs/manifest*.json. Also set FW_VERSION in src/main.cpp.
#
# The four images stay separate files (not one merged image): a merged image fills the gap
# between them with blanks, which would wipe saved settings and rain totals on every update.
set -e
V="$1"; VI="$2"; [ -n "$V" ] && [ -n "$VI" ] || { echo "usage: $0 RECEIVER_VERSION INDOOR_VERSION"; exit 1; }
ROOT=$(cd "$(dirname "$0")/.." && pwd)
TMP=$(mktemp -d)
git -C "$ROOT" archive HEAD | tar -x -C "$TMP"
PK="$HOME/.platformio/packages"
PY=$(head -1 "$(command -v pio)" | sed "s/^#!//")  # PlatformIO's own Python, which has the serial module esptool needs
ESPTOOL="$PK/tool-esptoolpy/esptool.py"
BOOT0="$PK/framework-arduinoespressif32/tools/partitions/boot_app0.bin"

# copy_parts BUILD_DIR OUT_DIR
copy_parts() {
  mkdir -p "$2"
  cp "$1/bootloader.bin" "$1/partitions.bin" "$1/firmware.bin" "$2/"
  cp "$BOOT0" "$2/boot_app0.bin"
}
# manifest FILE NAME VERSION CHIP DIR
manifest() {
  cat > "$1" <<JSON
{
  "name": "$2",
  "version": "$3",
  "new_install_prompt_erase": true,
  "builds": [
    {
      "chipFamily": "$4",
      "parts": [
        { "path": "$5/bootloader.bin", "offset": 4096 },
        { "path": "$5/partitions.bin", "offset": 32768 },
        { "path": "$5/boot_app0.bin", "offset": 57344 },
        { "path": "$5/firmware.bin", "offset": 65536 }
      ]
    }
  ]
}
JSON
}

# The compiler writes full source paths into the firmware. Shorten them so your computer's username stays out.
export PLATFORMIO_BUILD_FLAGS="-ffile-prefix-map=$HOME=. -ffile-prefix-map=$TMP=."
(cd "$TMP" && pio run -e t3) & P1=$!
(cd "$TMP/indoor-sensor" && pio run -e qtpy) & P2=$!
wait $P1; wait $P2
B="$TMP/indoor-sensor/.pio/build/qtpy"
# PlatformIO only makes the ESP32-S2 bootloader image at upload time, so make it here from the framework's copy
"$PY" "$ESPTOOL" --chip esp32s2 elf2image --flash_mode dio --flash_freq 80m --flash_size 4MB \
  -o "$B/bootloader.bin" "$PK/framework-arduinoespressif32/tools/sdk/esp32s2/bin/bootloader_dio_80m.elf"
for f in "$TMP/.pio/build/t3" "$B"; do
  if grep -a -q -i -e "$HOME" -e "$(id -un)" "$f"/*.bin; then echo "STOP: your username is inside $f. Nothing was written."; exit 1; fi
done
rm -rf "$ROOT/docs/firmware/receiver-$V"
copy_parts "$TMP/.pio/build/t3" "$ROOT/docs/firmware/receiver-$V"
manifest "$ROOT/docs/manifest.json" "Backyard Weather Receiver" "$V" "ESP32" "firmware/receiver-$V"

rm -rf "$ROOT/docs/firmware/indoor-$VI"
copy_parts "$B" "$ROOT/docs/firmware/indoor-$VI"
manifest "$ROOT/docs/manifest-indoor.json" "Backyard Weather Indoor Sensor" "$VI" "ESP32-S2" "firmware/indoor-$VI"

rm -rf "$TMP"
echo "Wrote docs/firmware/receiver-$V/, docs/firmware/indoor-$VI/ and both manifests"
