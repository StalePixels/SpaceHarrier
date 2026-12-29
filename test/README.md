# Tests

They run the NEX in MAME's `tbblue` through the pinesy harness, from NextZXOS on a copy of the SD card image, and read the machine's memory. All use the release build. `GAME_NEX` in the shell names another one.

| Variable | What it is |
|---|---|
| `PINESY_HARNESS` | the folder of the harness |
| `PINESY_HARNESS_RUNS` | a folder for the runs |
| `PINESY_HARNESS_IMAGES` | a folder for the copies of the SD card |
| `SPECTRUM_ROM` | the ROM of a 48K Spectrum, for `orig.sh` |
| `PYTHON` | a Python 3 with Pillow, for `start.sh` |

| Test | What it checks |
|---|---|
| `start.sh` | the start-up, and each pixel and colour of the loading screen |
| `orig.sh` | the memory that the program makes from the tape, against `tools/tape.py`. It reads them at the menu, and leaves out what the game changes |
| `play.sh fly` | the menu, and the first stage with nobody at the keys |
| `play.sh over` | the end of a game, and the initials. Give it `STATE_POKE="lives 0 0; score 4 1"` |
| `play.sh attract` | the attract mode, and a key to go back to the menu |
| `play.sh sixty` | the first stage at 60 Hz |
| `tour.sh N ...` | jumps to each stage N |
| `boss.sh N:ADDRESS ...` | the same, and 81 passes later the level script goes on at the address |
| `beat.sh N:ADDRESS:TYPES ...` | the boss of stage N can be beaten with its real number of hits, and the game goes on. `2:63A1:4A`, `3:6439:54_58`, `9:6631:3C`, `14:6783:70_72_6E`, and `15:678E:54_58_4A_3C` with `BEAT_SECONDS=400` for the whole last stage |
| `play.sh keys` | somebody plays: moves, fire, pause |
| `play.sh menu` | other keys, and the choice of the joystick |
| `play.sh download` | the tape from the server. It needs the network and runs at real speed |
| `compare.py OURS ORIGINAL N` | every thing of stage N in every pass, against the original |

`play.sh`, `tour.sh` and `boss.sh` leave `state.txt` in the run's folder, with the state of the game twice a second, `script.txt`, with the place in the level script at each change, and snapshots. `state.lua` says what else a run can change: `STATE_POKE`, `STATE_JUMP`, `STATE_THEN` and `STATE_EVERY`.

## The comparison with the original

`compare.py` needs `state.txt` of a run with `STATE_EVERY=1`, and the same from the original. For that, `original.lua` runs in MAME's `spectrum`, with a .z80 of the original at its menu. It says which variables it needs. A stage starts at the address of its F4 code: the table is in `tour.sh`.

| Boss | `boss.sh` |
|---|---|
| the ring | `2:63A1` |
| the two-headed dragon | `3:6439` |
| the dragon | `9:6631` |
| the last boss | `14:6783` |
| the ending | `15:67F9` |

Nobody is at the keys. Shots at the player are random, so in a fight with them the player can be hit at another time than in the original. Then the rows differ from there on, because the horizon follows the player.
