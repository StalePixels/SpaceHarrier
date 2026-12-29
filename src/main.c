/* Start-up, then the game's loop. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>
#include <z80.h>

#include "irq/irq.h"
#include "mem/mem.h"
#include "spooge.h"
#include "game/game.h"

#define KEYS          0x9B3C            /* pairs: a half row, a bit. Pause first */
#define KEYS_SINCLAIR 0x9B4A            /* the same for the joystick */

volatile uint8_t frames;                         /* counts, from the interrupt */
uint8_t late;                           /* pictures that were left out */
uint16_t passes;                        /* of the rules, for the tests */
uint8_t missed;                         /* pictures that were not ready in time */
static uint8_t sinclair_rows[12];
static uint8_t vectors[32 + 31];
static uint8_t due;                     /* the frame of the next picture */
static uint8_t sixty, sixth;

static void frame(void)
{
    ++frames;
}

static uint8_t pressed(const uint8_t *k)
{
    return !(z80_inp((uint16_t)k[0] << 8 | 0xFE) & k[1]);
}

uint8_t keys_read(void)
{
    static const uint8_t bits[6] = { K_PAUSE, K_FIRE, K_DOWN, K_UP, K_RIGHT, K_LEFT };
    static const uint8_t joystick[5] = { K_RIGHT, K_LEFT, K_DOWN, K_UP, K_FIRE };
    const uint8_t *k = controls == 2 ? sinclair_rows : key_rows;
    uint8_t i, out = 0, j;

    if (controls == 1) {
        if (pressed(key_rows))
            out = K_PAUSE;
        j = z80_inp(0x1F);
        for (i = 0; i < 5; ++i) {
            if (j & 1)
                out |= joystick[i];
            j >>= 1;
        }
        return out;
    }
    for (i = 0; i < 6; ++i) {
        if (pressed(k))
            out |= bits[i];
        k += 2;
    }
    return out;
}

/* The rules read the original's memory at MMU0 and MMU1. */
static void orig_in(void)
{
    ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(0x6000));
    ZXN_NEXTREGA(REG_MMU1, ORIG_PAGE(0x8000));
}

static void orig_out(void)
{
    ZXN_NEXTREGA(REG_MMU0, 0xFF);
    ZXN_NEXTREGA(REG_MMU1, 0xFF);
}

static void stage_start(void)
{
    orig_in();
    sp_far16(rules_stage, SP_BANK16(RULES_BANK));
    orig_out();
    sp_far16(setup_stage, SP_BANK16(SETUP_BANK));
    sp_far16(view_stage, SP_BANK16(VIEW_BANK));
    sp_far16(view_panel, SP_BANK16(VIEW_BANK));
    events = 0;
}

/* The two pictures of a pass, each at its frame, and the sounds. A picture that
 * is too late is left out, so the game keeps its speed. */
static void pictures(void)
{
    for (view_half = 0; view_half < 2; ++view_half) {
        if (view_half || (int8_t)(frames - due) < 3) {
            sp_far16(view_draw, SP_BANK16(VIEW_BANK));
            if ((int8_t)(frames - due) > 0)
                ++missed;
            while ((int8_t)(frames - due) <= 0)
                ;
            sp_far16(view_show, SP_BANK16(VIEW_BANK));
        } else
            ++late;
        ++due;
        tones_play(view_half);
    }
    if (sixty) {                            /* 25 passes in 60 frames: 2 more in 5 */
        sixth += 2;
        if (sixth >= 5) {
            sixth -= 5;
            ++due;
        }
    }
    if ((int8_t)(frames - due) > 8)
        due = frames;
}

void front_pass(void)
{
    orig_in();
    sp_far16(rules_floor, SP_BANK16(RULES_BANK));
    orig_out();
    pictures();
}

static uint8_t any_key(void)
{
    return ~z80_inp(0x00FE) & 31;
}

/* A game, or the attract mode with `demo` set, until it ends. */
static void play(void)
{
    orig_in();
    sp_far16(rules_game, SP_BANK16(RULES_BANK));
    orig_out();
    stage_start();
    if (demo)
        sp_far16(front_table, SP_BANK16(FRONT_BANK));
    due = frames;
    for (;;) {
        if (demo && any_key())
            return;
        keys = keys_read();
        if (!demo && (keys & K_PAUSE)) {
            while (keys_read())
                ;
            while (!keys_read())
                ;
            while (keys_read() & K_PAUSE)
                ;
            due = frames;
            continue;
        }
        orig_in();
        sp_far16(rules_pass, SP_BANK16(RULES_BANK));
        ++passes;
        orig_out();
        if (master_n != 0xFF)
            sp_far16(setup_master, SP_BANK16(SETUP_BANK));
        if (events & E_COLOURS)
            sp_far16(setup_colours, SP_BANK16(SETUP_BANK));
        if (events & E_OVER)
            return;
        if (events & E_STAGE) {
            if (demo)
                return;
            stage_start();
            due = frames;
            continue;
        }
        events = 0;
        sp_far16(view_panel, SP_BANK16(VIEW_BANK));
        pictures();
    }
}

/* The menu has the first stage's look, and no things. */
static void menu_scene(void)
{
    stage = 0;
    demo = 1;
    stage_start();
    due = frames;
}

int main(void)
{
    uint8_t i;

    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    while (orig_load() != SPO_OK)           /* the card failed: once more */
        ;
    for (i = 0; i < 12; ++i) {
        key_rows[i] = sp_peek(ORIG_OFS(KEYS) + i, ORIG_PAGE(KEYS));
        sinclair_rows[i] = sp_peek(ORIG_OFS(KEYS_SINCLAIR) + i, ORIG_PAGE(KEYS_SINCLAIR));
    }
    sp_far16(setup_things, SP_BANK16(SETUP_BANK));
    sp_far16(setup_floor, SP_BANK16(SETUP_BANK));
    sp_far16(view_start, SP_BANK16(VIEW_BANK));
    sixty = sp_video_is_60hz();
    sp_irq_im2_on((void *)(((uint16_t)vectors + 31) & 0xFFE0), frame);
    for (;;) {
        orig_in();
        demo = 1;
        sp_far16(rules_game, SP_BANK16(RULES_BANK));
        orig_out();
        menu_scene();
        random_seed[0] = frames;            /* the time at the menu is the seed */
        demo = !sp_far16(front_menu, SP_BANK16(FRONT_BANK));
        random_seed[1] ^= frames;
        random_seed[2] ^= random_seed[0] + 0x5A;
        i = demo;
        play();
        if (!i) {
            menu_scene();
            sp_far16(front_over, SP_BANK16(FRONT_BANK));
        } else
            while (any_key())
                ;
    }
}
