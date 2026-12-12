# Hyperdepot

![Hyperdepot](docs/media/banner.png)

More out of the Dimensional Depot.

## Buildings (MAM > Hyperdepot research)

- **Depot Port** (a Programmable Splitter underneath): whatever comes in on its input is uploaded to the depot at once.
  Set items on each output as on a Programmable Splitter and the port sends them out, taken straight from the depot.
  Wildcards (Any, None, Overflow) do nothing on a port.
- **Hyper Uploader** (a Dimensional Depot Uploader underneath): uploads the moment items arrive. Once the depot is full of
  an item, the rest goes to the AWESOME Sink for points, so the depot stays topped up and the belt never backs up.

Both keep the game's own mesh with violet lights, plus parts of ours: violet depot tanks on the Port's corners and along the
Uploader's sides, a portal in the Port's roof with an orange arrow on the input side and green ones on the outputs, and an
overflow hopper on top of the Uploader.

## Uploading from crates and vehicles

Look at a crate, truck, freight wagon or drone and press **U** (rebindable in the game's key settings) to upload its cargo
to the depot; press it again to stop. It runs at the depot's own upload speed, one at a time per player, and carries on when
you walk away. You need an upload slot unlocked, as for uploading by hand. Fuel and fluids stay where they are.

## Save settings (pause menu > Session Settings > Hyperdepot, also on the new game screen)

- **Dimensional Depot size multiplier** (1–1000): multiplies the stacks of each item the depot holds, research included.
- **Dimensional Depot upload time (%)** (0–100): upload time as a share of the game's, research included. 0 is instant.
- **Build, craft and research from storage containers** (on by default): the build gun, the workbench and the MAM also
  spend from every storage container, at any distance. Your inventory and the depot are spent first.

All apply straight away. Multiplayer clients follow the host's settings.

Requires [SML](https://ficsit.app/mod/SML) 3.12.1+. Build: `scripts/build.sh` (toolchain in `~/development/satisfactory/.toolchains`).

Models: `blender -b --factory-startup --python scripts/make-models.py` rebuilds `assets/` (add `-- <folder>` for previews
from four sides). The icons also need the vanilla meshes and textures, exported with FModel into `vanilla/` (Coffee Stain's,
not in git): `CA_SplitterProgrammable/` and `CentralStorage/` under `FactoryGame/Buildable/Factory/`.
