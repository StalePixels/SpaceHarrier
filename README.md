# Space Harrier Enhancer

A mod of the Spectrum game Space Harrier for the ZX Spectrum Next. It plays the original's fifteen stages from your own tape file, with a new engine: 256-colour pictures painted over the original's, hardware sprites at every size, a shaded floor, and a new picture on every frame. Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

<img src="docs/screenshots/dragon.png" width="256" height="192" alt="The two-headed dragon over the green squares of stage 3"> <img src="docs/screenshots/ride.png" width="256" height="192" alt="The ride on the dragon in the bonus stage"> <img src="docs/screenshots/title.png" width="256" height="192" alt="The menu, with the logo over the moving floor">

## Get the game

The game is on SPUN, the Next's package manager: [Space Harrier Enhancer](https://spun.nextbestnetwork.com/catalogue/z02qxy). On a Next with SPUN:

```
.spun get z02qxy
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/z02qxy/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/space_harrier](https://www.stalepixels.com/dev/spooge/space_harrier/).

## What you need

- A ZX Spectrum Next with 2 MB of RAM.
- `Space Harrier.tzx`, the original tape file, 49913 bytes. The first run downloads it through the Next's WiFi and saves it beside the NEX. You can also put it there yourself. The program checks its size and its CRC32 at each start, and never writes over a file that is on the card.

Open `SpaceHarrier.nex` in the NextZXOS Browser.

## Keys

The menu has the original's keys and choices: S starts a game, R changes the keys, J chooses the joystick (keys, Kempston or Sinclair).

| Key | What it does |
|---|---|
| 9, 0 | left, right |
| 2, W | up, down |
| M | fire |
| SYMBOL SHIFT | pause, and go on |

For the table of the best scores, left and right choose a letter and fire takes it.

## Build

You need Docker, with the image `z88dk/z88dk:latest`, git and Python 3.9 or later. After a clone, get the framework:

```
git submodule update --init
```

`make` builds `build/debug/SpaceHarrier.nex` and `make release` builds `build/release/SpaceHarrier.nex`. The build does not need the original tape file.

[AGENTS.md](AGENTS.md) explains the engine, [docs/map.md](docs/map.md) the original, and [test/README.md](test/README.md) the tests.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
