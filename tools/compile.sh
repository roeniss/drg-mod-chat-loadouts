#!/bin/bash
# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
# If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
# Compiles the generator plugin and copies it into the template project.
R="$(cd "$(dirname "$0")/.." && pwd)"; U="/c/Program Files/Epic Games/UE_4.27/Engine"
"$U/Binaries/DotNET/UnrealBuildTool.exe" UE4Editor Win64 Development -Project="$(cygpath -w "$R/bpgen/BPGenHost.uproject")" -NoHotReload -Progress > "$R/work/logs/compile.txt" 2>&1; RC=$?
grep -E 'error|Error|ERROR|Total execution|warning C' "$R/work/logs/compile.txt" | sort -u | head -${1:-30}
[ $RC = 0 ] && { mkdir -p "$R/ue/Plugins/BPGen"; cp -r "$R/bpgen/Plugins/BPGen/BPGen.uplugin" "$R/bpgen/Plugins/BPGen/Binaries" "$R/ue/Plugins/BPGen/"; }
echo "compile exit $RC"; exit $RC
