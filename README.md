# Hyperdepot

![Hyperdepot](docs/media/banner.png)

An unofficial [Satisfactory](https://www.satisfactorygame.com/) mod that gets more out of the Dimensional Depot. A Depot Port that puts items from the depot onto belts, an uploader that never backs up, uploads straight from crates and vehicles, building from your storage containers, and settings for how much the depot holds and how fast it uploads.

Built for Satisfactory 1.2.6 (CL520140) with SML 3.12.1. Windows client, plus Windows and Linux dedicated servers. In beta.

## Get started

1. Research the **Hyper Uploader** and then the **Depot Port** in the MAM's **Hyperdepot** tree.
2. Build the **Depot Port** and the **Hyper Uploader** from the build menu, next to the Programmable Splitter and the Dimensional Depot Uploader they are based on. Prefer them in one place? Pause menu > **Mods** > **Hyperdepot** > **Show in the Hyper build menu tab** moves them to their own **Hyper** tab, shared with Hyperbelt, Hyperpipes and Hyperspawner when installed.
3. To change how much the depot holds or how fast it uploads, open pause menu > **Session Settings** > **Hyperdepot**.

| | What it does | Cost |
| --- | --- | --- |
| Depot Port | belts items out of the depot, and uploads what comes in | 2 Modular Frame, 2 Rotor, 20 Cable |
| Hyper Uploader | uploads at once, and sinks what the depot has no room for | 10 Reinforced Iron Plate, 5 Rotor, 50 Cable |

<img alt="Depot Port" src="docs/media/render-port.png" width="400"> <img alt="Hyper Uploader" src="docs/media/render-uploader.png" width="400">

**Research.** The Hyperdepot tree in the MAM, from the top:

| Research | What it does | Cost |
| --- | --- | --- |
| Hyper Uploader | unlocks the building | 50 Reinforced Iron Plate, 50 Rotor, 200 Cable, 10 Modular Frame |
| Depot Port | unlocks the building | 50 Modular Frame, 50 Motor, 50 SAM Fluctuator |
| Depot Expansion (+5 stacks) | the depot holds 5 more stacks of each item | 50 Heavy Modular Frame, 50 Computer, 250 SAM Fluctuator |
| Depot Expansion (+10 stacks) | 10 more on top | 50 Fused Modular Frame, 50 Supercomputer, 500 SAM Fluctuator |
| Upload Upgrade: 480/min | 0.25 to 0.125 seconds an upload | 100 High-Speed Connector, 50 Computer, 250 SAM Fluctuator |
| Upload Upgrade: 960/min | 0.125 to 0.0625 seconds an upload | 50 Turbo Motor, 50 Supercomputer, 500 SAM Fluctuator |

These add to the game's own depot research, which stops at 5 stacks and 0.25 seconds. Do its four upload upgrades first: each upgrade takes a fixed slice off the 4 seconds you start with, so ours are small until those are done. The size and upload time settings apply on top of all of it.

The save only records which researches you bought. If you remove the mod, the depot goes back to what the game's own research gives; what is stored above that stays, but nothing more uploads until it is back under the limit.

**The Depot Port** works like a Programmable Splitter. Use it (the interact key) and set items on each output: the port sends them out, taken straight from the depot. Whatever comes in on its input is uploaded at once. The orange arrow on its roof marks the input, the green ones the outputs.

**The Hyper Uploader** uploads the moment items arrive. Once the depot is full of an item, the rest goes to the AWESOME Sink for points, so the depot stays topped up and the belt never backs up.

**Crates and vehicles.** Look at a crate, truck, freight wagon or drone and press **U** (rebindable in the game's key settings) to upload its cargo. Press it again to stop. It runs at the depot's own upload speed, one at a time per player, and carries on when you walk away. You need an upload slot unlocked, as for uploading by hand. Fuel and fluids stay where they are.

**Settings.** These are kept in each save, and are on the new game screen too. All apply straight away.

| Setting | Range | Default | What it does |
| --- | --- | --- | --- |
| Dimensional Depot size multiplier | 1 to 1,000 | 1 | Multiplies the stacks of each item the depot holds, research included. Lowering it keeps what is stored, but nothing more uploads until it is back under the limit. |
| Dimensional Depot upload time (%) | 0 to 100 | 100 | Upload time as a share of the game's, research included. 0 is instant. |
| Build, craft and research from storage containers | on or off | on | The build gun, the workbench and the MAM also spend from every storage container, at any distance. Your inventory and the depot are spent first. |

[Report a problem](https://github.com/josh-tf/hyperdepot/issues)

Use the same mod version on host and clients, and keep a backup of saves you test with. Clients follow the host's settings.

## See also

- **[Hyperbelt](https://ficsit.app/mod/Hyperbelt)** ([GitHub](https://github.com/josh-tf/hyperbelt)): six tiers of conveyor belt and lift, up to 240,000 items a minute.
- **[Teleport Logistics](https://ficsit.app/mod/TeleportLogistics)** ([GitHub](https://github.com/josh-tf/teleport-logistics)): send items and fluids between distant factories over named routes, and travel between your outposts.
- **[Hypertweaks](https://github.com/josh-tf/hypertweaks)**: quality of life settings in one mod, all off until you change one.

## Development

```sh
bash scripts/build.sh
```

The banner and logo in `docs/media` come from `node scripts/make-banner.mjs`.

`scripts/self-test.sh` builds a Linux server version into `out/` that checks the settings, ports, uploads, restock and research in game, and that no item is lost, 20 seconds after a world loads. Look for `SELFTEST` in the server's log. It takes its content from the last full build.

[Models and icons](docs/models.md)

## Credits

Both buildings keep the game's own models, with violet lights and added parts. Satisfactory and FICSIT belong to Coffee Stain.
