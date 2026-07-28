#!/bin/bash

TIMEOUT=15
SUCCESS_MARKER="[init] fin"
HDD_FILE="x86_64.hdd"
DOWNLOAD_URL="https://synapseos.ru/static/community/last/x86_64.hdd.gz"
QEMU_CMD=(qemu-system-x86_64 -smp 4 -m 1g -hda "$HDD_FILE" -serial stdio)

# Download HDD image if not present
if [ ! -f "$HDD_FILE" ]; then
    echo "Downloading $HDD_FILE..."
    if ! curl -fSL --progress-bar -o "$HDD_FILE" "$DOWNLOAD_URL"; then
        echo "ERROR: Failed to download $HDD_FILE from $DOWNLOAD_URL"
        exit 1
    fi
    gzip -d x86_64.hdd.gz
    echo "Download complete."
fi

LOGFILE=$(mktemp)
trap 'rm -f "$LOGFILE"; kill "$QEMU_PID" 2>/dev/null' EXIT

"${QEMU_CMD[@]}" > "$LOGFILE" 2>&1 &
QEMU_PID=$!

START_TIME=$(date +%s)
FOUND=false

while true; do
    CURRENT_TIME=$(date +%s)
    ELAPSED=$((CURRENT_TIME - START_TIME))

    if [ "$ELAPSED" -ge "$TIMEOUT" ]; then
        echo "ERROR: Timeout of ${TIMEOUT}s reached, marker not found"
        kill "$QEMU_PID" 2>/dev/null
        wait "$QEMU_PID" 2>/dev/null
        exit 1
    fi

    if ! kill -0 "$QEMU_PID" 2>/dev/null; then
        echo "ERROR: QEMU exited prematurely"
        cat "$LOGFILE"
        exit 1
    fi

    if grep -qF "$SUCCESS_MARKER" "$LOGFILE"; then
        FOUND=true
        break
    fi

    sleep 0.2
done

if [ "$FOUND" = true ]; then
    echo "SUCCESS: '$SUCCESS_MARKER' found after ${ELAPSED}s"
    kill "$QEMU_PID" 2>/dev/null
    wait "$QEMU_PID" 2>/dev/null
    exit 0
fi