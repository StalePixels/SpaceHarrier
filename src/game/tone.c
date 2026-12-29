/* The sounds: the original's, on the beeper. docs/map.md, "The sound".
 *
 * Each pass has two short tones, one before the original's picture and one
 * after it. Here they come after the two pictures of the pass. A tone is a half
 * period, as for the ROM's BEEP, and a number of half periods, and takes about
 * a millisecond. It runs at 3.5 MHz, so that its time is the original's. */
#include <stdint.h>
#include <arch/zxn.h>

#include "game/game.h"

static uint16_t turns;          /* of the delay loop, 26 T-states each */
static uint8_t halves;

/* `halves` times: turn the speaker over, then wait. The border stays black. */
static void speaker(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    nextreg 0x07,0              ; 3.5 MHz
    ld a,(_halves)
    ld b,a
    ld c,0x10
speaker_half:
    ld a,c                      ; 58 T-states round the delay
    out (0xFE),a
    xor a,0x10
    ld c,a
    ld hl,(_turns)
speaker_wait:
    dec hl
    ld a,h
    or a,l
    jr nz,speaker_wait
    djnz speaker_half
    xor a,a
    out (0xFE),a
    nextreg 0x07,3              ; 28 MHz
    ret
__endasm;
}
/*
static void speaker(void)
{
    uint8_t level = 0x10;

    ZXN_NEXTREG(REG_TURBO_MODE, 0);
    do {
        z80_outp(0xFE, level);
        level ^= 0x10;
        wait(turns * 26);
    } while (--halves);
    z80_outp(0xFE, 0);
    ZXN_NEXTREG(REG_TURBO_MODE, 3);
}
*/

static void tone(uint8_t half, uint8_t n)
{
    turns = (60 + 4 * (uint16_t)half + 13) / 26;
    halves = n;
    speaker();
}

/* `after` is 0 for the first tone of a pass, 1 for the second one. */
void tones_play(uint8_t after)
{
    if (demo)
        return;
    if (!after) {
        if (tone_shot)
            tone(tone_shot << 4, 2);
        else if (tone_hit)
            tone(0xB0 + (random_seed[0] & 0x3F), 1);
        else if (tone_fall >= 4)
            tone(0x40, 10);
        else if (!tone_fall && tone_fire)
            tone(0x15, 6);
    } else {
        if (tone_shot)
            tone(0xFF - (tone_shot << 4), 5);
        else if (tone_fall >= 4)
            tone(0x40, 10);
        else if (!tone_fall && tone_hit)
            tone(0xFE - (tone_hit << 4), 2);
        else if (!tone_fall && tone_fire)
            tone(0x40, 4);
    }
}
