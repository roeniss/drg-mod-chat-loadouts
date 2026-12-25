# Chat Loadouts - Deep Rock Galactic mod for easy loadout change

Type a build in chat on the Space Rig and it is equipped.

![Typing /b m1000 21222 hoverclock in chat equips the M1000 Classic with those upgrades and that overclock](release/screenshot.png)

| Command | What it does |
|---|---|
| `/b m1000 21222 hoverclock` | Equips the M1000 Classic with the upgrades 2-1-2-2-2 and the overclock Hoverclock |
| `/b m1000 21222 hoverclock, boomstick 21222 jumbo` | Two weapons at once, separated by a comma. If you leave out the overclock, the current one stays |
| `/b karl` | Equips a build copied from karl.gg ([steps](#equip-a-karlgg-build)) |
| `/b copy` | Copies a teammate's primary and secondary weapon ([details](#copy-a-teammate)) |
| `/b list` | Shows the weapon names of your class |
| `/b` | Shows the help |

## How to write a build

```
/b  m1000   21222   hoverclock
    weapon  |       overclock (optional)
            one digit per upgrade tier, from tier 1 to tier 5
```

- **Weapon:** any part of its name. Weapons of your other classes work too.
- **Digits:** 1 is the first upgrade of the tier, 2 the second, 3 the third. 0 means no change.
- **Overclock:** any part of its name, or its initials (`hover`, or `lwm` for Light-Weight Magazines). Leave it out to keep the current one.
- Names work in English and in your game language. If a name fits several things, you get a list and nothing is changed.

## Good to know

- It only equips what you own. It never buys or unlocks anything.
- Client side only: nobody else needs the mod, and only you see the commands and replies.
- The clipboard is read only on `/b karl`, and nothing is sent anywhere.

## Equip a karl.gg build

1. Open the build on karl.gg. The address must look like `karl.gg/preview/12345`. If it says `karl.gg/build/12345`, change `build` to `preview`.
2. Click an empty spot on the page, then press **Ctrl+A** (select all) and **Ctrl+C** (copy). Detailed and Compact view both work.
3. Go back to the game. On the Space Rig, open the chat, type `/b karl` and press Enter.
4. The reply shows what was equipped, and what was skipped because you do not own it.

Copy the whole page, not only its link: the mod does not go online, it reads the build from the copied text. It equips the primary
and secondary weapon. Grenade, equipment and perks are left alone. You do not have to be playing the class of the build.

## Copy a teammate

- One teammate in the lobby: `/b copy` copies them right away.
- Several teammates: `/b copy` changes nothing yet and shows everyone's number. Then type `/b copy 2`, or part of a name: `/b copy karl`.

```
Copy from whom?
Type /b copy and a name or number:
- 1: Karl_99
- 2: Molly
- 3: Bosco
```

## Install

Subscribe on [mod.io](https://mod.io/g/drg/m/chat-loadouts) and enable the mod in the game's mod menu.

Without mod.io: download `ChatLoadouts.zip` from the [latest release](https://github.com/roeniss/drg-mod-chat-loadouts/releases/latest), put the
`ChatLoadouts.pak` inside it in `Deep Rock Galactic/FSD/Mods/ChatLoadouts/` and enable it in the mod menu. The game switches such local mods off at every start.

## How it is built

The mod is made of Unreal blueprints, but nobody draws them by hand: a C++ editor plugin generates them.

| Path | Content |
|---|---|
| `bpgen/Plugins/BPGen/Source/BPGen/GraphBuilder.*` | Small helper to write blueprint graphs in C++ |
| `.../ModText.cpp` | Reading commands and karl.gg text, name search |
| `.../ModEquip.cpp` | Weapons, upgrades, saving, teammate copy |
| `.../ModChat.cpp` | Chat box and replies |
| `.../BPGenCommandlet.cpp`, `.../TestEquip.cpp` | Generator entry point and tests against a fake game |
| `tools/` | Build scripts (Git Bash on Windows) |

You need Unreal Engine 4.27, Visual Studio build tools, and the [FSD-Template](https://github.com/DRG-Modding/FSD-Template) project (`FSD.uproject` with the game's
headers and dummy assets) in `ue/`. The template and the game's files are not part of this repository. Paths to Unreal and
the game are at the top of each script.

```sh
mkdir -p work/logs dist
bash tools/compile.sh   # builds the generator
bash tools/gen.sh       # generates the blueprints and runs the tests
bash tools/pack.sh      # writes dist/ChatLoadouts.pak
bash tools/install.sh   # backs up your saves and installs the pak
```

## Credits

Not affiliated with Ghost Ship Games or karl.gg. Thanks to the authors of karl.gg and of the Dwarf Builds mod, whose open source
code showed how loadouts can be written safely. Written with Claude Code.

## License

[MPL-2.0](LICENSE), copyright (c) 2026 Roeniss Moon. You may use, change and share this code, also in other mods. If you distribute
it, changed or not, you must publish the source of these files, including your changes to them, under the same license.
