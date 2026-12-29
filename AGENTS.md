# Space Harrier Enhancer

A mod of the Spectrum game for the ZX Spectrum Next: a NEX program written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/SpaceHarrier.nex`. `make release` builds `build/release/SpaceHarrier.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## The engine

`docs/map.md` is the map of the original: its file, its memory and its rules. The
engine is built from it. `test/README.md` has the tests, with a comparison of every
thing in every pass with the original: run it after a change to `rules.c`.

| Where | Files | What they do |
|---|---|---|
| main memory | `main.c`, `game/state.c` | the loop, the interrupt, the controls; all state that more than one bank uses |
| | `game/orig.c` | the original's memory from the tape |
| | `game/tone.c`, `game/text.c` | the beeper; a text on the tilemap |
| bank `rules` (16) | `rules.c` | the level scripts, how each thing moves, the hits, the player, the points |
| bank `masks` (17) | | the masks of the first 32 things |
| bank `setup` (18) | `things.c`, `ground.c` | every thing at every size; the rows of the floor, the backdrop, the colours |
| bank `view` (19) | `view.c` | the picture |
| bank `front` (22) | `front.c` | the menu, the keys, the joystick, the best scores |

`src/game/game.h` has the pages, the state and the calls.

### The original's memory

The game's block on the tape is scrambled. `orig_load` reads it to pages 48 to 53
and undoes that, with the font of the Next's own 48K ROM as the start of the key.
Then an address of the original is `ORIG_PAGE` and `ORIG_OFS`. The rules read it
with pages 49 and 50 in MMU0 and MMU1, through `ORIG`.

### Time

The original makes 25 passes in a second. `rules_pass` is one of them, and is
followed by two pictures: one half way from the last pass, and one of this pass.
At 60 Hz, two frames in five passes are extra. A picture that is far too late is
left out, so the game keeps its speed.

### The picture

- **Rows.** Layer 2 has two buffers. The floor, the haze and the backdrop are one
  DMA copy for each row. A row of floor has squares of one width: `floor_row`
  makes the 96 widths, with the shade in them. Sideways movement and the change
  of colours are both another start in the row.
- **The sky** is one index. The copper changes its colour every 4 lines. So stop
  the copper before a palette is written: its list uses the same index register.
  `view_show` starts it again.
- **Things** are 4-bit sprites. Each has a page, 96 + its number, with 25 sizes.
  Sprite 0 is the nearest. The patterns are given out again for each picture, and
  only those that have another tile are uploaded.
- **Colours.** Each of the stage's four slots has 16 colours of the sprite palette,
  and the explosion, the shots, the player and the shadows have their own.
- **Texts and the panel** are on the tilemap, in text mode, over the sprites.

### The pictures of the things

They are not in `gfx/pictures.json`, because the tape has them scrambled and in
several forms. `tools/shapes.py` has all of them as 32x32, and `src/setup/things.c`
does the same on the Next. The masks in `gfx/things/` are 4 bits for each pixel.

```
tools/art/things.py        paints art/things/*.png over the tape's shapes
tools/things.py make       the masks and palettes from the PNGs
tools/things.py check      compares them
tools/things_pack.py       the assets of the build, from the masks
```

`tools/art/loading.py` paints the loading screen. These need `SPECTRUM_ROM`, the
path of a 48K ROM, because the scrambling uses its font.

### Where it is not the original

- Shots at the player depend on random numbers, so they come at other times.
- In the last seconds of the ending the horizon is 4 rows off. The original's
  player, not seen by then, takes its row from memory that the last text has
  taken over.
- The menu has the moving floor of the first stage behind it. The original's is
  still.

### Rules for a change

- A variable that main memory or a second bank uses goes in `game/state.c`. The
  linker does not see the mistake. `sp.py audit` does: run it after each build.
- The game needs 2 MB: `--nex-2mb` in the `Makefile`.
- `SP_PRAGMAS` in the `Makefile` has the origin of each 16K bank. A new bank goes
  in that list.
