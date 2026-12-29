# Models and icons

The Hyper Depot Port and the Hyper Uploader are child Blueprints of the game's Programmable Splitter and Dimensional Depot Uploader, with models of our own in their place: same size, same belt ends, and they stack with the game's. The models, their collision boxes (`assets/collision.json`: centre, size, turn about Y, turn about Z) and the pictures are committed as exported, so a build needs nothing else. They are drawn in Blender with a private parts kit shared by the Hyper mods.

`scripts/make-assets.py` imports them. The 256 px icons are the 512 px ones at half size. `node scripts/make-banner.mjs` draws the banner, the logo and the line-up from `docs/media/render-*.png`.

The mod's own icon is drawn from `assets/icon128.svg`.
