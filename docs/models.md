# Models and icons

The Depot Port is the game's Programmable Splitter and the Hyper Uploader its Dimensional Depot Uploader, with their lights in violet and parts of ours added as a second mesh: depot tanks in the Port's corners and along the Uploader's sides, a portal with direction arrows in the Port's roof, and an overflow hopper on top of the Uploader. The added parts are in `assets/`, so a build needs nothing from the game.

To rebuild them (Blender 4.3, headless):

```bash
blender -b --factory-startup --python scripts/make-models.py
```

Add `-- <folder>` for previews from four sides.

The icons and page renders also show the game's own meshes, which are not in this repo. Export them once with [FModel](https://fmodel.app) into `vanilla/` (git-ignored): the meshes and textures of `CA_SplitterProgrammable/` and `CentralStorage/`, under `FactoryGame/Content/FactoryGame/Buildable/Factory/`.

The mod's own icon is drawn from `assets/icon128.svg`.
