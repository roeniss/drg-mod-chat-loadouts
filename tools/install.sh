#!/bin/bash
# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
# If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
# install.sh            backs up the saves, removes the UE4SS test mod, installs dist/ChatLoadouts.pak
# install.sh uninstall  removes ChatLoadouts from the game
R="$(cd "$(dirname "$0")/.." && pwd)"; G="/c/Program Files (x86)/Steam/steamapps/common/Deep Rock Galactic/FSD"; W="$G/Binaries/Win64"; M="$G/Mods/ChatLoadouts"
tasklist | grep -qi 'FSD-Win64' && { echo "STOP: the game is running"; exit 2; }
if [ "$1" = uninstall ]; then rm -f "$M/ChatLoadouts.pak"; rmdir "$M" 2>/dev/null; echo "uninstalled"; exit 0; fi
[ -f "$R/dist/ChatLoadouts.pak" ] || { echo "STOP: no pak, run gen.sh and pack.sh"; exit 1; }
B="$R/backups/SaveGames-$(date +%Y%m%d-%H%M%S)"; mkdir -p "$B" && cp -rp "$G/Saved/SaveGames/." "$B/" && diff -rq "$G/Saved/SaveGames" "$B" || { echo "STOP: backup failed"; exit 1; }
echo "saves backed up: $B"
if [ -d "$W/ue4ss/Mods/ChatBuildsSpike" ]; then K="$R/work/ue4ss-removed-$(date +%H%M%S)"; mkdir -p "$K"; mv "$W/ue4ss" "$W/dwmapi.dll" "$K/" && echo "UE4SS test mod moved out of the game"; fi
O="$G/Mods/ChatBuilds"; [ -f "$O/ChatBuilds.pak" ] && rm -f "$O/ChatBuilds.pak" && rmdir "$O" && echo "removed the old ChatBuilds version"   # the mod's first name
mkdir -p "$M" && cp "$R/dist/ChatLoadouts.pak" "$M/" && cmp "$R/dist/ChatLoadouts.pak" "$M/ChatLoadouts.pak" && echo "installed: $M/ChatLoadouts.pak"
