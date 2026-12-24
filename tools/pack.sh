#!/bin/bash
# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
# If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
# Cooks /Game/_ChatLoadouts only and packs it into dist/ChatLoadouts.pak.
R="$(cd "$(dirname "$0")/.." && pwd)"; U="/c/Program Files/Epic Games/UE_4.27/Engine"
C="$R/ue/Saved/Cooked/WindowsNoEditor/FSD/Content/_ChatLoadouts"; rm -rf "$C"
bash "$R/tools/ue.sh" cook -targetplatform=WindowsNoEditor -cookdir="$(cygpath -m "$R/ue/Content/_ChatLoadouts")" -unversioned || echo "cook reported problems"
N=$(find "$C" -name '*.uasset' 2>/dev/null | wc -l); [ "$N" -ge 3 ] || { echo "PACK FAIL: only $N cooked assets"; exit 1; }
: > "$R/work/pak.txt"; find "$C" -type f | while read f; do echo "\"$(cygpath -m "$f")\" \"../../../FSD/Content/_ChatLoadouts/$(basename "$f")\" -compress" >> "$R/work/pak.txt"; done
rm -f "$R/dist/ChatLoadouts.pak"
"$U/Binaries/Win64/UnrealPak.exe" "$(cygpath -m "$R/dist/ChatLoadouts.pak")" -Create="$(cygpath -m "$R/work/pak.txt")" -compress > "$R/work/logs/pak.txt" 2>&1 || exit 1
"$U/Binaries/Win64/UnrealPak.exe" "$(cygpath -m "$R/dist/ChatLoadouts.pak")" -List | grep -oE '"[^"]+\.u[a-z]+"|Mount point.*'
