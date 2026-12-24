#!/bin/bash
# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
# If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
# ue.sh <commandlet> [args]: runs a commandlet in the template project and prints only the lines that matter.
R="$(cd "$(dirname "$0")/.." && pwd)"; U="/c/Program Files/Epic Games/UE_4.27/Engine"; C=$1; shift; L="$R/work/logs/$C.txt"
timeout 170 "$U/Binaries/Win64/UE4Editor-Cmd.exe" "$(cygpath -m "$R/ue/FSD.uproject")" -run=$C "$@" -unattended -nullrhi -nosplash -nosound -NoLogTimes -stdout > "$L" 2>&1; RC=$?
grep -aE 'LogBPGen|BPGEN|TEST |Fatal|Assertion|Unhandled|Failed to (find|load)|LogCook.*(Error|Warning)' "$L" | sort -u | head -60
echo "$C exit $RC"; exit $RC
