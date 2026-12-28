<!-- ficsit.app listing for Hyperdepot. Short description (max 128 characters):
Belt items out of the Dimensional Depot, upload and restock with a key, build from storage, and set its size and upload speed.
-->
<img alt="Hyperdepot" src="https://raw.githubusercontent.com/josh-tf/hyperdepot/main/docs/media/banner.png" width="860">

**Get more out of the Dimensional Depot.**

Put items from the depot onto belts, and sink what it has no room for. Empty crates, vehicles, storage containers or your own inventory into it with one key, and restock from it with another. Build from your storage containers, and set how much the depot holds and how fast it uploads.

## What you get

<img alt="Depot Port" src="https://raw.githubusercontent.com/josh-tf/hyperdepot/main/docs/media/render-port.png" width="340"> <img alt="Hyper Uploader" src="https://raw.githubusercontent.com/josh-tf/hyperdepot/main/docs/media/render-uploader.png" width="340">

- **Depot Port:** works like a Programmable Splitter. Set items on each output and it belts them straight out of the depot. Whatever comes in on its input is uploaded at once.
- **Hyper Uploader:** uploads the moment items arrive. Once the depot is full of an item, the rest goes to the AWESOME Sink for points, so the belt keeps moving.
- **Upload key (U):** empties the crate, truck, freight wagon, drone or storage container you look at into the depot. Look at none of those and it uploads your own inventory.
- **Restock key (Y):** tops up what you carry from the depot, to at least one stack of each item.
- **Build from storage:** the build gun, the workbench and the MAM also spend from every storage container, at any distance.
- **Research:** two more depot sizes and two more upload speeds, on top of the game's own.

## Quick start

1. Research the **Hyper Uploader** and then the **Depot Port** in the MAM's **Hyperdepot** tree.
2. Build them from the build menu, next to the Programmable Splitter and the Dimensional Depot Uploader.
3. Change the depot's size or upload speed in pause menu > **Mod Savegame Settings** > **Hyperdepot**.

**Upgrading.** Aim a Hyper Uploader at the side of a Dimensional Depot Uploader and build it right there. Its belts stay connected, and what was still inside comes back to you with its parts.

Prefer one place for them all? Turn on **Show in the Hyper build menu tab** in pause menu > **Mods** > **Hyperdepot**. The other Hyper mods share it.

| | What it does | Cost |
| --- | --- | --- |
| Depot Port | belts items out of the depot, and uploads what comes in | 2 Modular Frame, 2 Rotor, 20 Cable |
| Hyper Uploader | uploads at once, and sinks what the depot has no room for | 10 Reinforced Iron Plate, 5 Rotor, 50 Cable |

## The two keys

- **You need an upload slot unlocked** to use the upload key, as for uploading by hand.
- **Your own inventory:** it uploads only items the depot already holds, and one stack of each stays on you.
- **Equipment, fuel and fluids stay where they are.** Inhalers and berries count as items.
- **Press U again to stop.** It runs at the depot's own upload speed, and carries on when you walk away.
- **Both keys can be changed** in the game's key settings. The game also uses U to expand ADA's messages, so one press can do both.

## Research

The **Hyperdepot** tree in the MAM. The Depot Port leads to two branches, one for size and one for speed.

| Research | What it does | Cost |
| --- | --- | --- |
| Hyper Uploader | unlocks the building | 50 Reinforced Iron Plate, 50 Rotor, 200 Cable, 10 Modular Frame |
| Depot Port | unlocks the building | 50 Modular Frame, 50 Motor, 50 SAM Fluctuator |
| Depot Expansion (+5 stacks) | the depot holds 5 more stacks of each item | 50 Heavy Modular Frame, 50 Computer, 250 SAM Fluctuator |
| Depot Expansion (+10 stacks) | 10 more on top | 50 Fused Modular Frame, 50 Supercomputer, 500 SAM Fluctuator |
| Upload Upgrade 1 | 0.25 to 0.125 seconds an upload (480 a minute) | 100 High-Speed Connector, 50 Computer, 250 SAM Fluctuator |
| Upload Upgrade 2 | 0.125 to 0.0625 seconds an upload (960 a minute) | 50 Turbo Motor, 50 Supercomputer, 500 SAM Fluctuator |

These add to the game's own depot research, which stops at 5 stacks and 0.25 seconds. Do its four upload upgrades first: each upgrade takes a fixed slice off the 4 seconds you start with, so ours are small until those are done. The size and upload time settings apply on top of all of it.

## Settings

Kept in each save, and on the new game screen too. All apply straight away.

| Setting | Range | Default | What it does |
| --- | --- | --- | --- |
| Dimensional Depot size multiplier | 1 to 1,000 | 1 | Multiplies the stacks of each item the depot holds, research included. |
| Dimensional Depot upload time (%) | 0 to 100 | 100 | For you and for Dimensional Depot Uploaders. 0 is instant. |
| Build, craft and research from storage containers | on or off | on | Your inventory and the depot are spent first. |
| Depot Ports leave in the depot (%) | 0 to 90 | 10 | Ports leave this share of the most the depot can hold, for you to build with. 0 lets them empty it. |
| Upload key uploads your inventory | on or off | on | When nothing else to upload is in view. |
| Stacks to keep when uploading your inventory | 0 to 10 | 1 | Stacks of each item that stay on you. |
| Stacks to restock from the depot | 0 to 10 | 1 | 0 turns the restock key off. |
| Research and build costs | Standard, Early game or Free | Standard | Early game asks for parts you can make much sooner, and no SAM. Free needs none. |

Nothing stored is lost when you make the depot smaller, but nothing more uploads until it is back under the limit.

## Before you uninstall

1. If the depot is full of something your ports send or take in, make room for a stack of it. The few items a port holds have nowhere else to go.
2. Dismantle your Depot Ports and Hyper Uploaders, as they go with the mod.
3. Save.

The depot then goes back to the size and speed of the game's own research. Anything stored above that stays.

## Compatibility

Built for Satisfactory 1.2.6 (CL520140) with SML 3.12.1. Windows client, plus Windows and Linux dedicated servers; use the same mod version on host and clients. Clients follow the host's settings. Beta: keep a backup of your saves.

## Learn more

[Source](https://github.com/josh-tf/hyperdepot) · [Report a problem](https://github.com/josh-tf/hyperdepot/issues)

Got an idea for a mod? Email me at `satisfactory (at) josh.tf` and I'll look into it.

## Help translate

Versions after 0.1.0 follow your game's language. Hyperdepot comes in English, German, French, Italian, Spanish, Brazilian Portuguese, Polish, Russian, Ukrainian, Japanese, Korean, and Simplified and Traditional Chinese.

The translations are AI-made, so some lines may sound wrong. Fixes and new languages are welcome:

- **On GitHub:** edit your language's file in [translations](https://github.com/josh-tf/hyperdepot/tree/main/translations) and open a pull request. For a new language, copy `en.po` and fill in each `msgstr`.
- **By email:** send the English line and your better version to `satisfactory (at) josh.tf`.

## See also

- **[Hyperbelt](https://ficsit.app/mod/Hyperbelt)**: six tiers of belt and lift plus the Flux, up to 240,000 items a minute.
- **[Hyperpipes](https://ficsit.app/mod/Hyperpipes)**: six tiers of pipe plus the Flux, up to 60,000 m³ of fluid a minute.
- **[Hypermachines](https://ficsit.app/mod/Hypermachines)**: every production machine, extractor and generator in six tiers plus the Flux, up to 240,000 items a minute.
- **[Hyperdrones](https://github.com/josh-tf/hyperdrones)**: drone ports and drones in six tiers plus the Flux, with routes of many stops.
- **[Hypermonitors](https://github.com/josh-tf/hypermonitors)**: monitors for belts, pipes, machines, power and drone ports, and screens that list them all.
- **[Teleport Logistics](https://ficsit.app/mod/TeleportLogistics)**: send items and fluids between distant factories, and travel between your outposts.
- **[Hypertweaks](https://ficsit.app/mod/Hypertweaks)**: 27 quality of life settings, all off until you change one.
- **[Hyperspawner](https://ficsit.app/mod/Hyperspawner)**: item and fluid spawners and sinks, for testing.

## Credits

Both buildings keep the game's own models, with violet lights and added parts. Satisfactory and FICSIT belong to Coffee Stain; this is an unofficial mod.
