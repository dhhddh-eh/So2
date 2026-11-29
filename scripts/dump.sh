#!/usr/bin/env bash
set -euo pipefail
APK="${1:?usage: dump.sh base.apk}"
: "${IL2CPP_DUMPER:?set IL2CPP_DUMPER}"

WORK="$(pwd)/dump_work"; mkdir -p "$WORK"; rm -rf "$WORK"/*
unzip -o "$APK" 'lib/arm64-v8a/libil2cpp.so' \
                 'assets/bin/Data/Managed/Metadata/global-metadata.dat' -d "$WORK" >/dev/null

SO="$WORK/lib/arm64-v8a/libil2cpp.so"
META="$WORK/assets/bin/Data/Managed/Metadata/global-metadata.dat"
[ -f "$SO" ]   || { echo "no libil2cpp.so";   exit 1; }
[ -f "$META" ] || { echo "no metadata";       exit 1; }

mkdir -p dump_out
"$IL2CPP_DUMPER" "$SO" "$META" dump_out
echo "done: dump_out/dump.cs"
