#!/bin/bash
# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
# If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
# Generates the blueprints and runs the tests. Judged on our own markers plus blueprint compile warnings.
R="$(cd "$(dirname "$0")/.." && pwd)"; L="$R/work/logs/BPGen.txt"
bash "$R/tools/ue.sh" BPGen > /dev/null
grep -aE 'LogBPGen: .*(Error|TEST|BPGEN|Warning)' "$L" | grep -v LogInit | sort -u
grep -aq 'BPGEN done, 0 error(s)' "$L" && grep -aqE 'TEST RESULT passed=[1-9][0-9]* failed=0' "$L" && ! grep -aqE 'Fatal error|Assertion failed' "$L"
RC=$?; grep -aqE "COMPILE .*with [0-9]+ (Warning|Error)" "$L" && { echo "blueprint warnings"; RC=1; }; [ $RC = 0 ] && echo "GEN OK" || echo "GEN FAILED"; exit $RC
