#!/usr/bin/env bash
# Scans the MCU linker map for heap allocation symbols.
# Usage: scripts/check-zero-heap.sh <build-dir>
# Exit 0 = no heap. Exit 1 = heap symbols found (CI failure).
set -euo pipefail

BUILD_DIR="${1:?Usage: $0 <build-dir>}"

MAP_FILES=$(find "$BUILD_DIR" -name "*.map" 2>/dev/null)
if [[ -z "$MAP_FILES" ]]; then
    # Fall back to ELF inspection via nm
    ELF_FILES=$(find "$BUILD_DIR" -name "*.elf" 2>/dev/null)
    if [[ -z "$ELF_FILES" ]]; then
        echo "ERROR: No .map or .elf files found in $BUILD_DIR" >&2
        exit 1
    fi
    SYMBOLS=$(arm-none-eabi-nm "$ELF_FILES" 2>/dev/null | grep -E 'malloc|sbrk|_malloc_av_|__heap_start|operator new' || true)
else
    SYMBOLS=$(grep -hE 'malloc|sbrk|_malloc_av_|__heap_start|operator new' $MAP_FILES || true)
fi

if [[ -n "$SYMBOLS" ]]; then
    echo "FAIL: Heap allocation symbols found in MCU binary:" >&2
    echo "$SYMBOLS" >&2
    exit 1
fi

echo "PASS: No heap allocation symbols in MCU binary"
