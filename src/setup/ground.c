/* The rows that the picture is made of, and the colours of a stage.
 *
 * Layer 2 indexes: 0 the haze, 15 the sky, which the copper colours, 16 to 31 the backdrop,
 * 32 to 63 the floor: 16 shades from the horizon to the player, two of each
 * for the light and the dark squares. 64 up are the panel's. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "game/game.h"
#include "palette/palette.h"

#define FROM(a)       ((const uint8_t *)((uint16_t)(a) & 0x1FFF))
#define TO            ((uint8_t *)0x2000)

extern const uint8_t things_nxp[];

/* A row of floor: 512 pixels, squares of w halves of a pixel, w from 1. An edge
 * is at 128, so that the view can start anywhere from there on. */
static void floor_row(uint8_t *to, uint8_t w)
{
    uint8_t shade = 32 + ((w - 1) / 6 << 1), dark = 0, n;
    uint16_t x = 0, at = 256 % w;       /* halves of a pixel before an edge */

    if ((256 / w) & 1)
        dark = 1;
    while (x != 512) {
        if (at >= 2)
            n = (uint8_t)(at >> 1);
        else
            n = 1;
        at += at < 2 ? w : 0;
        at -= (uint16_t)n * 2;
        do {
            to[x] = shade | dark;
            if (++x == 512)
                return;
        } while (--n);
        if (at < 2) {
            at += w;
            dark ^= 1;
        }
    }
}

void *setup_floor(void)
{
    uint8_t w, h, r, *to;

    for (w = 0; w < 96; ++w) {
        ZXN_NEXTREGA(REG_MMU1, PAGE_FLOOR + (w >> 4));
        floor_row(TO + (uint16_t)(w & 15) * 512, w + 1);
    }
    /* For each horizon, 45 to 89 rows in steps of 2, and each row of floor
     * from the top: the width of a square less 1, and its depth. */
    ZXN_NEXTREGA(REG_MMU1, PAGE_DEPTH);
    for (h = 45; h < 91; h += 2) {
        to = TO + (uint16_t)(h - 45) * 96;
        for (r = 1; r <= h; ++r) {
            w = (uint8_t)((uint16_t)r * 96 / h);
            *to++ = w ? w - 1 : 0;
            *to++ = (uint8_t)((uint16_t)h * 40 / r);
        }
    }
    ZXN_NEXTREGA(REG_MMU1, PAGE_SKY);
    for (w = 0; w < 32; ++w)
        memset(TO + (uint16_t)w * 256, w == 31 ? 64 : w, 256);         /* the panel's */
    ZXN_NEXTREGA(REG_MMU1, 0xFF);
    return 0;
}

/* The backdrop: runs of n bytes and an address, as the original has them, 9
 * rows from the bottom up in its order. Twice, so that it goes round. */
static void backdrop(uint16_t runs)
{
    static uint8_t bits[9 * 40];
    const uint8_t *q, *d;
    uint8_t *p, n, x, y, at = 0, i, v;
    uint16_t a;

    memset(bits, 0, sizeof bits);
    for (;;) {
        ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(runs));
        q = FROM(runs);
        n = q[0];
        if (n == 0xFF)
            break;
        a = q[1] | (uint16_t)q[2] << 8;
        runs += 3;
        at += n;
        if (a & 0x8000) {
            ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(a));
            d = FROM(a);
            for (y = 0; y < 9; ++y)
                for (i = 0; i < n; ++i) {
                    v = *d++;
                    x = at - 1 - i;
                    if (x < 40)
                        bits[y * 40 + x] = v;
                }
        }
    }
    ZXN_NEXTREGA(REG_MMU1, PAGE_BACK);
    p = TO;
    for (y = 0; y < 9; ++y) {
        for (i = 0; i < 2; ++i)
            for (x = 0; x < 40; ++x) {
                v = bits[y * 40 + x];
                for (n = 8; n; --n) {
                    *p++ = v & 0x80 ? 31 - y : SKY_INDEX;
                    v <<= 1;
                }
            }
    }
}

/* An attribute of the original has two colours. A square is one of them, and
 * the haze takes both to the same at the horizon. */
static const uint8_t rgb[8][3] = {
    { 0, 0, 0 }, { 1, 2, 6 }, { 6, 1, 1 }, { 6, 1, 5 },
    { 1, 5, 1 }, { 1, 5, 6 }, { 7, 6, 1 }, { 6, 6, 6 }
};

static void colour(uint8_t index, uint8_t r, uint8_t g, uint8_t b)
{
    sp_pal_9bit_set(RPC_SELECT_LAYER_2_PALETTE_0, index, sp_rgb333_to_9bit(r, g, b));
}

static uint8_t between(uint8_t a, uint8_t b, uint8_t n)     /* n of 16 */
{
    return (uint8_t)((a * (16 - n) + b * n + 8) >> 4);
}

/* Index i gets n sixteenths of colour b and the rest of a. */
static void blend(uint8_t i, const uint8_t *a, const uint8_t *b, uint8_t n)
{
    /* WORKAROUND(z88dk array-same-index-one-read): between(a[k], b[k], n) in one
     * expression can lose the second read. So each read has a variable. */
    uint8_t one, two, red, green, blue;

    one = *a++;
    two = *b++;
    red = between(one, two, n);
    one = *a++;
    two = *b++;
    green = between(one, two, n);
    one = *a;
    two = *b;
    blue = between(one, two, n);
    colour(i, red, green, blue);
}

void *setup_colours(void)
{
    static uint8_t haze[3], shade[3];
    const uint8_t *high = rgb[sky >> 3 & 7], *hill = rgb[sky & 7];
    const uint8_t *light = rgb[ground >> 3 & 7], *dark = rgb[ground & 7];
    uint8_t i, k, n, v, one, two;

    ZXN_NEXTREG(REG_COPPER_CONTROL_H, 0);           /* the copper stops */
    colour(64, 0, 0, 1);
    for (k = 0; k < 3; ++k) {
        v = high[k];
        haze[k] = between(v, 7, 9);                 /* lighter than the sky */
        v = dark[k];
        if (dark == light)
            v >>= 1;
        shade[k] = v;
    }
    blend(0, haze, haze, 0);
    for (i = 0; i < 16; ++i) {
        n = i < 4 ? 12 - i * 3 : 0;                 /* haze near the horizon */
        one = *haze;
        two = *high;
        v = between(one, two, i) << 5;
        one = haze[1];
        two = high[1];
        v |= between(one, two, i) << 2;
        one = haze[2];
        two = high[2];
        sky_colours[i] = v | between(one, two, i) >> 1;
        blend(32 + i * 2, light, haze, n);
        blend(33 + i * 2, shade, haze, n);
        blend(16 + i, hill, haze, 4 + (i >> 1));
    }
    return 0;
}

static void group(uint8_t g, uint8_t thing)
{
    sp_pal_9bit_load(RPC_SELECT_SPRITES_PALETTE_0, g << 4, things_nxp + (uint16_t)thing * 32, 16);
}

/* The thing with this picture address, or P_MINE. */
static uint8_t thing_at(uint16_t a)
{
    static const uint16_t masters[P_EXPLOSION] = {
        0x7260, 0x6B00, 0x6B78, 0x6BF0, 0x75AC, 0x6C68, 0x6DA8, 0x6CE8, 0x6DE4,
        0x6EA4, 0x6F64, 0x7024, 0x70E4, 0x71A4, 0x7224, 0x72CC, 0x742C, 0x74EC,
        0x766C, 0x790C, 0x76EC, 0x778C, 0x784C, 0x79CC, 0x7A34, 0x7AB4,
        0x7B74, 0x7BF4, 0x7CB4, 0x7D74, 0x7EE4
    };
    uint8_t i;

    a &= 0x7FFF;
    for (i = 0; i < P_EXPLOSION; ++i)
        if (masters[i] == a)
            return i;
    return P_MINE;
}

static void slot_set(uint8_t slot, uint8_t thing)
{
    slot_thing[slot] = thing;
    group(slot, thing);
}

/* A row of the table at 0x8300: the slot by its page, then the picture. */
void *setup_master(void)
{
    const uint8_t *q;
    uint16_t a;
    uint8_t slot;

    ZXN_NEXTREG(REG_COPPER_CONTROL_H, 0);
    ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(0x8300));
    q = FROM(0x8300) + master_n * 5;
    slot = q[0];
    a = q[1] | (uint16_t)q[2] << 8;
    slot_set(slot == 0xBC ? 0 : slot == 0xC2 ? 1 : slot == 0xC8 ? 2 : 3, thing_at(a));
    master_n = 0xFF;
    return 0;
}

void *setup_stage(void)
{
    static const uint8_t dark[16 * 2] = { 0, 0, 0, 1 }, light[16 * 2] = {
        0, 0, 0x01, 1, 0x03, 0, 0x07, 1, 0x0F, 0, 0x37, 1, 0x7F, 0, 0xBF, 1, 0xDF, 1, 0xFF, 1
    };
    const uint8_t *q;
    uint16_t list, runs, a;
    uint8_t i;

    ZXN_NEXTREG(REG_COPPER_CONTROL_H, 0);
    ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(0x8200));
    q = FROM(0x8200) + 6 * (stage - 1);
    list = q[0] | (uint16_t)q[1] << 8;
    runs = q[4] | (uint16_t)q[5] << 8;
    for (i = 0; i < 4; ++i) {
        ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(list));
        q = FROM(list);
        a = q[0] | (uint16_t)q[1] << 8;
        if (!(a & 0xFF00))
            break;
        slot_set(i, thing_at(a));
        list += 4;
    }
    for (; i < 4; ++i)
        slot_set(i, P_MINE);
    group(G_EXPLOSION, P_EXPLOSION);
    group(G_SHOT, P_ENEMY_SHOT);
    group(G_PLAYER, P_PLAYER);
    sp_pal_9bit_load(RPC_SELECT_SPRITES_PALETTE_0, (uint8_t)(G_DARK << 4), dark, 16);
    sp_pal_9bit_load(RPC_SELECT_SPRITES_PALETTE_0, (uint8_t)(G_LIGHT << 4), light, 16);
    backdrop(runs);
    setup_colours();
    ZXN_NEXTREGA(REG_MMU0, 0xFF);
    ZXN_NEXTREGA(REG_MMU1, 0xFF);
    master_n = 0xFF;
    return 0;
}
