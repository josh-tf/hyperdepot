# Hyperdepot

![Hyperdepot](docs/media/banner.png)

[![Get it on ficsit.app](https://img.shields.io/badge/Get%20it%20on-ficsit.app-f28a1e?style=for-the-badge)](https://ficsit.app/mod/Hyperdepot)

An unofficial [Satisfactory](https://www.satisfactorygame.com/) mod with additional ways to use the Dimensional Depot. A Hyper Depot Port puts items from the depot onto belts, and a Hyper Uploader sinks what the depot has no room for. One key uploads crates, vehicles, storage containers or your own inventory, and another restocks you from the depot. You can also build from your storage containers, and set how much the depot holds and how fast it uploads.

Built for Satisfactory 1.2.6 (CL520140) with SML 3.12.1. Windows client, plus Windows and Linux dedicated servers. In beta.

## Get started

1. Research the **Hyper Uploader** and then the **Hyper Depot Port** in the MAM's **Hyperdepot** tree.
2. Build the **Hyper Depot Port** and the **Hyper Uploader** from the build menu, next to the Programmable Splitter and the Dimensional Depot Uploader they are based on. Prefer them in one place? Pause menu > **Mods** > **Hyperdepot** > **Show in the Hyper build menu tab** moves them to their own **Hyper** tab, shared with the other Hyper mods when installed.
3. To change how much the depot holds or how fast it uploads, open pause menu > **Mod Savegame Settings** > **Hyperdepot**.

**Upgrading.** Aim a Hyper Uploader at the side of a Dimensional Depot Uploader and build it right there. Its belts stay connected, and what was still inside comes back to you with its parts.

| | What it does | Cost |
| --- | --- | --- |
| Hyper Depot Port | belts items out of the depot, and uploads what comes in | 2 Modular Frame, 2 Rotor, 20 Cable |
| Hyper Uploader | uploads at once, and sinks what the depot has no room for | 10 Reinforced Iron Plate, 5 Rotor, 50 Cable |

![Hyper Depot Port and Hyper Uploader](docs/media/lineup.png)

**Research.** The Hyperdepot tree in the MAM. The Hyper Depot Port leads to two branches, one for size and one for speed:

| Research | What it does | Cost |
| --- | --- | --- |
| Hyper Uploader | unlocks the building | 50 Reinforced Iron Plate, 50 Rotor, 200 Cable, 10 Modular Frame |
| Hyper Depot Port | unlocks the building | 50 Modular Frame, 50 Motor, 50 SAM Fluctuator |
| Depot Expansion (+5 stacks) | the depot holds 5 more stacks of each item | 50 Heavy Modular Frame, 50 Computer, 250 SAM Fluctuator |
| Depot Expansion (+10 stacks) | 10 more on top | 50 Fused Modular Frame, 50 Supercomputer, 500 SAM Fluctuator |
| Upload Upgrade: 480/min | 0.25 to 0.125 seconds an upload (480 a minute) | 100 High-Speed Connector, 50 Computer, 250 SAM Fluctuator |
| Upload Upgrade: 960/min | 0.125 to 0.0625 seconds an upload (960 a minute) | 50 Turbo Motor, 50 Supercomputer, 500 SAM Fluctuator |

These add to the game's own depot research, which stops at 5 stacks and 0.25 seconds. Do its four upload upgrades first: each upgrade takes a fixed slice off the 4 seconds you start with, so ours are small until those are done. The size and upload time settings apply on top of all of it.

**The Hyper Depot Port** works like a Programmable Splitter. Use it (the interact key) and set items on each output: the port sends them out, taken straight from the depot. Whatever comes in on its input is uploaded at once, or waits on the belt while the depot is full of it. The orange arrow on its roof marks the input, the green ones the outputs. By default it leaves 10% of the most the depot can hold of each item for you to build with. You can change that, or turn it off, in the settings.

**The Hyper Uploader** uploads the moment items arrive. Once the depot is full of an item, the rest goes to the AWESOME Sink for points, so the depot stays topped up and the belt keeps moving. You don't need a sink of your own. An item the sink doesn't take can still back it up.

**The upload key.** Look at a crate, truck, freight wagon, drone or storage container and press **U** to upload what is in it. Look at none of those and it uploads your own inventory instead: only items the depot already holds, and one stack of each stays on you. It never uploads equipment. Press the key again to stop. A small panel under the crosshair shows the item going up and how many have gone, and the total when it ends. It runs at the depot's own upload speed, one at a time per player, and carries on when you walk away. You need an upload slot unlocked, as for uploading by hand. Tools, weapons, fuel and fluids stay where they are.

The game also uses U to expand ADA's messages, so pressing it for one can do both. You can change our key in the game's key settings, or turn the inventory upload off.

**The restock key.** Press **Y** to top up what you carry from the depot, to at least one stack of each item. If you carry more than that, it fills your last stack. It never takes from storage containers, and never touches equipment. It needs no upload slot. You can change this key in the game's key settings too.

Inhalers and berries count as items for both keys, not as equipment.

**Settings.** These are kept in each save, and are on the new game screen too. All apply straight away.

| Setting | Range | Default | What it does |
| --- | --- | --- | --- |
| Dimensional Depot size multiplier | 1 to 1,000 | 1 | Multiplies the stacks of each item the depot holds, research included. Lowering it keeps what is stored, but nothing more uploads until it is back under the limit. |
| Dimensional Depot upload time (%) | 0 to 100 | 100 | Upload time as a share of the game's, research included, for you and for Dimensional Depot Uploaders. 0 is instant. |
| Build, craft and research from storage containers | on or off | on | The build gun, the workbench and the MAM also spend from every storage container, at any distance. Your inventory and the depot are spent first. |
| Hyper Depot Ports leave in the depot (%) | 0 to 90 | 10 | Hyper Depot Ports stop taking an item once the depot is down to this share of the most it can hold of it, size multiplier included. 0 lets them empty it. Only ports keep to this. |
| Upload key uploads your inventory | on or off | on | With nothing else to upload in view, **U** uploads what you carry. |
| Stacks to keep when uploading your inventory | 0 to 10 | 1 | Stacks of each item that stay on you. |
| Stacks to restock from the depot | 0 to 10 | 1 | **Y** tops up each item you carry to at least this many stacks. 0 turns the key off. |
| Research and build costs | Standard, Early game or Free | Standard | What this mod's research and buildings cost, for every player. |

**Costs.** Standard is the costs above, with any changes other mods make to them, such as ContentLib patches. Free needs no parts, but research is still done in order. Early game asks for parts you can make much sooner:

| Early game | Research (MAM) | Build cost |
| --- | --- | --- |
| Hyper Uploader | 20 Reinforced Iron Plate, 20 Rotor, 100 Cable | 5 Reinforced Iron Plate, 2 Rotor, 20 Cable |
| Hyper Depot Port | 20 Modular Frame, 50 Rotor, 200 Cable | 1 Modular Frame, 1 Rotor, 10 Cable |
| Depot Expansion (+5 stacks) | 50 Modular Frame, 25 Motor, 100 Steel Beam | |
| Depot Expansion (+10 stacks) | 25 Heavy Modular Frame, 50 Motor, 100 Encased Industrial Beam | |
| Upload Upgrade: 480/min | 50 Modular Frame, 25 Motor, 200 Cable | |
| Upload Upgrade: 960/min | 25 Heavy Modular Frame, 25 Computer, 500 Cable | |

Dismantling gives back what a building costs at the time, not what you paid.

**Before you uninstall,** dismantle your Hyper Depot Ports and Hyper Uploaders, as they go with the mod. If the depot is full of something your ports send or take in, make room for a stack of it first, then save: the few items a port holds have nowhere else to go. After that the depot is back to the size and speed of the game's own research. Anything stored above that stays, but nothing more uploads until it is back under the limit.

[Report a problem](https://github.com/josh-tf/hyperdepot/issues)

Use the same mod version on host and clients, and keep a backup of saves you test with. Clients follow the host's settings.

## Works with

None of these are needed, but they work well together:

- **[Hyperstorage](https://github.com/josh-tf/hyperstorage)**: build, craft and research from its containers, and upload them with **U**, as with the game's own. Fluid tanks are not included.
- **[Hypermonitors](https://github.com/josh-tf/hypermonitors)**: from Hypermonitors 0.5.2 and Hyperdepot 0.5.1, a monitor on a Hyper Depot Port or Hyper Uploader shows the items a minute through it.

## Help translate

Versions after 0.1.0 follow your game's language. Hyperdepot comes in English, German, French, Italian, Spanish, Brazilian Portuguese, Polish, Russian, Ukrainian, Japanese, Korean, and Simplified and Traditional Chinese.

The translations are AI-made, so some lines may sound wrong. Fixes and new languages are welcome:

- **On GitHub:** edit your language's file in [translations](https://github.com/josh-tf/hyperdepot/tree/main/translations) and open a pull request. For a new language, copy `en.po` and fill in each `msgstr`.
- **By email:** send the English line and your better version to `satisfactory (at) josh.tf`.

## See also

Hyperdepot is part of **[the Hyper series](https://github.com/josh-tf/hyper-series)**. That page shows all the mods and how they work together.

- **[Hyperbelt](https://ficsit.app/mod/Hyperbelt)** ([GitHub](https://github.com/josh-tf/hyperbelt)): six tiers of belt and lift plus the Flux, up to 240,000 items a minute.
- **[Hyperpipes](https://ficsit.app/mod/Hyperpipes)** ([GitHub](https://github.com/josh-tf/hyperpipes)): six tiers of pipe plus the Flux, up to 60,000 m³ of fluid a minute.
- **[Hypermachines](https://ficsit.app/mod/Hypermachines)** ([GitHub](https://github.com/josh-tf/hypermachines)): every production machine, extractor and generator in six tiers plus the Flux, up to 240,000 items a minute.
- **[Hyperdrones](https://github.com/josh-tf/hyperdrones)**: drone ports and drones in six tiers plus the Flux, with routes of many stops.
- **[Hypermonitors](https://github.com/josh-tf/hypermonitors)**: monitors for belts, pipes, machines, power and drone ports, and screens that list them all.
- **[Teleport Logistics](https://ficsit.app/mod/TeleportLogistics)** ([GitHub](https://github.com/josh-tf/teleport-logistics)): send items and fluids between distant factories, and travel between your outposts.
- **[Hypertweaks](https://ficsit.app/mod/Hypertweaks)** ([GitHub](https://github.com/josh-tf/hypertweaks)): 27 quality of life settings, all off until you change one.
- **[Hyperspawner](https://ficsit.app/mod/Hyperspawner)** ([GitHub](https://github.com/josh-tf/hyperspawner)): item and fluid spawners and sinks, for testing.

## Development

```sh
bash scripts/build.sh
```

The banner and logo in `docs/media` come from `node scripts/make-banner.mjs`.

`scripts/self-test.sh` builds a version for the Linux dedicated server, into `out/Hyperdepot`, that checks the settings, ports, uploads, restock and research in the game, and that no item is lost. It takes its content from the last full build, so run `scripts/build.sh` first. Never ship that build.

1. Copy `out/Hyperdepot` into the server's `FactoryGame/Mods`, turn off the server's auto-pause and start a new game. Never use a save you care about: the test clears its containers and splitters.
2. 20 seconds after the world loads, the server's log has `SELFTEST pass` and `FAIL` lines, then `SELFTEST done` with the totals.
3. The test ends in the middle of an upload. Save, then load that save, and it runs again and checks that nothing was lost. To start over in a new game instead, delete `FactoryGame/Saved/HyperdepotSelfTest.txt` first.

[Models and icons](docs/models.md)

`translations/` holds the text of the mod, one `.po` file per language. English comes from the source, so change it there and run `python3 scripts/localize.py`. To add a language, copy `en.po` to its code (`de.po`, `pt-BR.po`) and translate each `msgstr`. The build compiles them into the mod.

## Credits

Satisfactory and FICSIT belong to Coffee Stain.
