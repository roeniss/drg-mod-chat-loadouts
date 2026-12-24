# Chat Loadouts

A Deep Rock Galactic mod: type a build in chat on the Space Rig and it is equipped.

![Reply in the game chat](release/screenshot.png)

| Command | What it does |
|---|---|
| `/b warthog 21222 light` | Weapon, five upgrade digits (0 keeps a tier), overclock |
| `/b warthog 21222 light, breach 21222` | Two weapons at once |
| `/b karl` | Equips the karl.gg build in the clipboard (open its `karl.gg/preview` page, Ctrl+A, Ctrl+C) |
| `/b copy` | Copies a teammate's primary and secondary weapon; `/b copy name` or `/b copy 2` picks one |
| `/b list` | Weapon names of your class |
| `/b` | Help |

- Names can be short (`light`, `lwm`), in English or in your game language. Weapons of your other classes work too.
- It only equips what you own. It never buys or unlocks anything.
- Client side only: nobody else needs the mod, and only you see the commands and replies.
- The clipboard is read only on `/b karl`, and nothing is sent anywhere.

## Install

The packed mod is `release/ChatLoadouts.zip`. To try it without mod.io, put `ChatLoadouts.pak` in
`Deep Rock Galactic/FSD/Mods/ChatLoadouts/` and enable it in the game's mod menu. The game switches such local mods off at every start.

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
