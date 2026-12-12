#!/bin/bash
# Builds every example named, or all of them, into build/<example>/<example>.app.elf.
# Run it with the ESP-IDF environment active.
cd "$(dirname "$0")"
names=("$@")
[ ${#names[@]} -eq 0 ] && names=($(ls ../../examples))
for name in "${names[@]}"; do
    idf.py -B "build/$name" -DPDI_PROGRAM="$name" set-target esp32 > /dev/null && \
    idf.py -B "build/$name" -DPDI_PROGRAM="$name" elf > "build/$name.log" 2>&1 && \
    echo "built build/$name/$name.app.elf" || { echo "failed $name, see build/$name.log"; exit 1; }
    missing=""
    for sym in $(xtensa-esp32-elf-readelf -r "build/$name/$name.app.elf" | awk '$1 ~ /^[0-9a-f]+$/ && $5 ~ /^[A-Za-z_]/ {print $5}' | sort -u); do
        grep -q "ESP_ELFSYM_EXPORT($sym)" ../../../devices/esp32/elf_loader/esp_elf_symbol.c || \
        grep -q "{\"$sym\"" ../../../src/posix/PosixExports.cpp || \
        [ "$sym" = "pdi_abi_major_1" ] || missing="$missing $sym"
    done
    [ -z "$missing" ] || { echo "$name calls what the firmware does not export:$missing"; exit 1; }
done
