# The map of the original

`Space Harrier.tzx`, 49913 bytes, CRC32 1987E49F. `tools/map/map.json` lists every item, `tools/map/make_items.py` writes that list, and `tools/map/check.py` decodes it. Addresses are those of the running game.

## From the tape to memory

The tape has a BASIC program, a short machine code loader, and one block with everything else, in standard ROM blocks.

| Place in the file | What |
|---|---|
| 258 | BASIC |
| 453:556 | the loader |
| 1016:48896 | the game, for 0x4000 to 0xFEFF |

- **The key.** Each byte of the long block is XORed with 0x79 and with the byte of memory 763 places before it. The first 763 of those are the ROM's font, 0x3D05 to 0x3FFF. After them come the bytes that are loaded already.
- **The swap.** After the load, byte 0x8200 + n changes places with byte 0xFDFF - n, for n from 0 to 0x357E.
- **The copy.** The game starts at 0x8000. It first copies 0xC200 to 0xC2FE to 0xFF00, where two of the backdrops are.

`tools/tape.py` does the first two. The loading screen is the first 6912 bytes.

## Time

A pass of the main loop takes two frames of 50 Hz, so there are 25 in a second. All rates here are for each pass.

A pass does this in order: controls, floor and backdrop move, level script, all objects in the order of the list, sort the list by row (in a fight by rank, byte 2 of an object), the sound, the picture.

## The objects

There are 14 at most, with the player, in one list. An object has a type, a rank, a distance z, x, a height, a state, a timer, flags and hits.

- **The order.** A pass moves the objects in the order of the list, and new ones after them. Then it sorts the list by row, so that what is higher on the screen moves first. In a boss fight it sorts by rank. Objects with the same key keep their order.
- **z** goes from 31, far, to 0, near. **x** is 0x40 in the middle and shows from 8 to 0x77. An object outside that goes.
- **Size.** Table 0x806C has 3 bytes for each z: the size in pixels, from 32 down to 2, then the routine for it. The picture that shows is the nearest of 32, 24, 20, 16, 12, 10, 8, 6 and 4.
- **On the screen.** A row is a pair of pixel rows. Row 0x50 less half the number from 0xEB00 is the ground under an object: 32 bytes for each four rows of the horizon, by z. The height lifts it by size x height / 8 rows, with the part for each bit of the height rounded down. The foot is at pixel row 2 x row, the top is the size above that, and the middle is at pixel 2 x x + 4, to the nearest 2 pixels.
- **Horizon.** 0x69 less the player's row, 0x59 at most. The floor has so many pixel rows, down to pixel row 159.
- **Flags.** 0x01 an explosion, 0x02 a shot does not destroy it, 0x08 its size counts as even, 0x10 the player goes through it, 0x20 its hits are the second counter, 0x40 and 0x80 its way.

## The player

24x32 pixels, frames at 0xE200, 144 bytes each: 9 bytes for each pair of lines. A mask byte is for both lines. Frames 0 to 2 are for flight to the left, straight and to the right. Frames 3 to 6 are the run, in the order 4, 5, 6, 5, 4, 3. The fall has its own picture at 0xDF72, 30 lines.

- Left and right move 1 cell of 8 pixels, from 1 to 0x1C. Up and down move 4 rows, from row 4 to 0x3C. After 14 passes with no left or right, the player moves with the floor, back to the middle.
- At row 0x3C the player runs. 16 passes after the last "down", or with "up", the player flies again, and rises to row 0x24 with no key.
- Fire makes a shot, one for each press. It goes away one step in each pass, for 6 passes, and counts at z 5, 10, 15, 20, 25 and 30.
- A hit makes the player fall for 32 passes: up for 7, then down. Then a life goes. The player cannot be hit for 32 more passes, and "down" is forced. The floor stands still for all 64. Then the speed is 2 again.
- There are 9 lives at the start, and the game ends with the fall that has none left. A finished stage gives one, 9 at most.

An object hits the player when its z is 2 or 3, its foot is 1 to 30 rows under the player's row, and its x is 0 to 21 less than the player's x in quarters of a cell, plus 12.

A shot hits an object when it is 0 to 5 behind it, and within half the object's size of its foot and of its middle. A shot goes on after a hit. Objects with flag 0x02 cannot be destroyed, but in a fight each shot counts for the boss.

## Points

Ten digits at 0xFD16, the last one at 0xFD1F. The routine at 0x85BA adds a number to one digit, and carries.

| When | Points |
|---|---|
| each pass, not while a boss is there | 1 |
| a shot destroys an object | 10,000 |
| bonus stage: the rider goes into a thing of type 30 | 90,000 |
| bonus stage: the same with another type | 100,000 |

In the bonus stage the number of things that were hit shows at the top, with the text at 0xB63C after it. Table 0x6100 has the fifteen best scores, 20 bytes each: place, score and three letters.

## The floor and the backdrop

- **Speed** goes from 0 to 4, and the script sets a target. It moves 1 step in 35 passes. Its phase is 0xFD08, 4 bands of 2 steps, and bit 2 changes the two colours.
- **Squares.** Table 0x8012 has 10 band heights for each of the 4 phases. The columns are at 0xEC80, 30 bytes a row.
- **Sideways.** The phase 0xFD07 goes from 0 to 5. It moves with the player's place: left of 10, right of 0x12.
- **Backdrop.** 9 rows of 40 bytes, made from the runs at 0xCD72, 0xCD8B, 0xCDA4 and 0xCDBD: a width, then an address, or 0 for nothing. It moves 1 pixel with the floor.

## The stages

Table 0x8200 has 6 bytes for each of 15 stages: the list of its four masters, the attribute of the floor, that of the sky, and the backdrop. Table 0x8300 has 29 more masters that the scripts load during a stage: the slot, the picture and the mask. An address with bit 15 set is a picture of half height: 16 lines, and 8 rows of mask. The rest is empty.

A master is 32x32 pixels, 1 bit each. Its mask has 16 rows of 4 bytes, one for each two lines, and is 1 where the background shows. The two clouds have no mask: the background shows where a bit is 0. The slots 0xBC, 0xC2, 0xC8 and 0xCE hold a master in all its sizes.

Names of the stages are at 0xA876.

## The level scripts

They start at 0x6241, one stage after the other. A byte under 0x80 makes an object: its type, then height x 16 + column, then the passes until the next code. 0 is at once. The column is a place on the screen, from table 0x864F. It is moved by 0x0B when the floor moves sideways.

| Code | Bytes after it | What it does |
|---|---|---|
| FF | | the game is over |
| FE | n | the speed goes to n |
| FD | address | runs a part, up to FC |
| FC | | the end of a part |
| FB | n | a flyer (36), from behind at the right (5) or the left (6), or from a side. 14 passes |
| FA | | three that circle (type 38). 60 passes |
| F9 | n | loads master n of 0x8300. 29 passes |
| F8 | | the dragon with five parts, 60 hits |
| F6 | floor, sky | new colours |
| F5 | place | a pair that flies together (42, 44). 40 passes |
| F4 | | the end of the stage. 80 passes |
| F3 | n | six (48) round an eye (4A), every second one n lower |
| F2 | | waits until the boss is dead |
| F1 | | 4C. 24 passes |
| F0 | x | 4E. 40 passes |
| EF | place | a bird in two halves (50, 52). 20 passes |
| EE | | waits 64 passes |
| ED | | the two-headed dragon (54, 56, 58, 5A). One head has 35 hits, the other 49 |
| EC, EB | side | a jumper from a side (5C, 5E). 15 passes |
| EA | | six jumpers from two sides (60) |
| E9 | | the animal to ride, and four parts (62, 64). 10 passes |
| E8 | | the ride ends |
| E7 | | nothing |
| E6 | | the player goes to the ground by itself. 60 passes |
| E5 | | two halves that cross (66, 68). 35 passes |
| E4 | | three jumpers (60) |
| E3, E2 | x | shooters (6A, 6C). 6 passes |
| E1 | | the last boss (6E, 70, 72), 60 hits |
| E0 | text, FF | the name of a boss, high on the screen |

F7 is not used, and a game that finds it does nothing.

## How the types move

Table 0x8176 has the routine of each type, by type - 0x20, and table 0x8120 the one that draws it. "Slot" is the picture: one of the four of the stage.

| Type | Slot | Moves |
|---|---|---|
| 22, 26, 2E | 1, 2, 2 | with the floor |
| 24 | | a text. It rises 2 rows a pass to its place, and stays for its time |
| 28 | | a shot of the player |
| 2A | explosion | with the floor, and down to the ground |
| 2C | 4, in stages 7 and 13 the 3rd | a tower of three, 4 apart. Hard |
| 30 | 4 | a tower of three that all go together |
| 32 | 1 | with the floor, and up and down between 3 and 16 |
| 34 | 1 | with the floor. Hard |
| 36 | 3 | comes from behind or from a side, climbs to z 23, crosses, turns and shoots at z 22 |
| 38 | 4 | comes to z 16, then to z 5 and back in steps with a stop, shoots at z 12 and 5. Hard for most of the way |
| 3A, 74 | shot | at the player, in the whole steps that are nearest to a straight line. 74 is 3 times as fast, and a shot destroys it |
| 3C, 3E | 1, 2 | the dragon's head, and the lower half 4 under it. z between 0 and 30, x between 0x30 and 0x50, height between 4 and 16 |
| 40 | 3 | a part of the dragon: the same way, from another start |
| 42, 44 | 3, 4 | the two halves of a ship. To z 4, then up and away, with shots |
| 48, 4A | 2, 1 | six round an eye, on the circle of 0x8278. The eye goes between z 6 and 28 |
| 4C | 2 | comes from the ground up to height 16 |
| 4E | 2 | to z 12, then in a square, with shots |
| 50, 52 | 3, 4 | the two halves of a bird. To z 4 and away, from side to side |
| 54, 56 | 1, 2 | a head of the two-headed dragon, and its lower half |
| 58 | 3 | a part of the neck, on the circle of 0x8298 |
| 5A | | not seen: the distance of the two-headed dragon, 8 to 30 |
| 5C, 5E | 3 | cross the screen from a side and go away. 5C hops at x 0x20 or 0x60 |
| 60 | 2 | to z 9, then jumps by table 0x82B8, waits, and comes in a zigzag |
| 62, 64 | 1, 3 | the animal of the bonus stage and its parts, on the wave of 0x82C6. At z 0 it waits for the player |
| 66, 68 | 3, 2 | two halves that cross the screen |
| 6A | 3 | comes a step in 4 passes, near the end from side to side |
| 6C | 3 | the same, and follows the player from z 6 on |
| 6E, 70, 72 | 2, 3, 4 | the last boss: comes to z 5. 6E shoots each 16 passes, 70 sends 74 each 6 passes |

44 and 52 take slot 2 in stages 6 and 11. The fourth slot of a stage with three pictures has the mine: closed under 20 pixels, open from there.

Random numbers come from three bytes at 0xFD24: bits 3 and 6 of the first one go in at the end of a shift by one. The Spectrum's refresh register is the start value.

## The sound

One beeper, with a loop like the ROM's BEEP: a half period of 118 + 4 x HL T-states, DE times. A pass has two tones, one before its picture and one after it. The first counter that is not 0 makes them.

| Counter | Starts at | Before: HL, DE | After: HL, DE |
|---|---|---|---|
| an enemy shoots, 0xFD5E | 12 | counter x 16, 2 | 255 - counter x 16, 5 |
| something is hit, 0xFD3F | 7 | 0xB0 to 0xEF at random, 1 | 254 - counter x 16, 2 |
| a shot does not destroy, 0xFD3E | 6 | 0x40, 10, while it is 4 or more | the same |
| the player shoots, 0xFD40 | 5 | 0x15, 6 | 0x40, 4 |

After the picture, the third comes before the second. There is no music.

## The menu and the attract mode

The menu has start, keys and joystick: keyboard, Kempston, Sinclair 2. The keys are 6 pairs of half row and mask at 0x9B3A: pause, fire, down, up, right, left. With no key for a while, the game shows the scores and plays a stage by itself, on a path at 0x82D6. Any key goes back to the menu. Texts are at 0xA0C2.

After a game over, a score that is good enough gets three letters: left, right and fire choose them.

## What is not used

`map.json` has these as `unused`: buffers of the loader and of the assembler, tables that the program builds at run time, and routines that nothing calls. A check of the program's own bytes at 0xB47A is a protection.
