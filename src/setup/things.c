/* Every thing in colour and at every size, from the original's one-bit shapes.
 *
 * tools/shapes.py has the same steps. A thing is first 1024 values of 0 or 15
 * in `pixels`, 15 where the original has a set bit. The mask makes them the
 * colours 0 to 15. Then each size is cut into 4-bit tiles in the thing's page.
 *
 * MMU0 and MMU1 are windows here: the source, and the page to write. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "game/game.h"

#define PIXELS        ((uint8_t *)0x4000)   /* 1024 bytes that the start-up used */
#define FROM(a)       ((const uint8_t *)((uint16_t)(a) & 0x1FFF))
#define TO            ((uint8_t *)0x2000)
#define MASKS_PAGE    34                    /* bank masks: the first 32 things */
#define MASKS_BANKED  32

extern const uint8_t things_b_msk[];
extern const uint8_t things_nxp[];

static const uint8_t sizes[] = {
    2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
    18, 19, 20, 22, 23, 24, 26, 28, 31, 32
};

/* Masters, in the order of P_*. A half picture has 16 lines. */
static const uint16_t masters[P_EXPLOSION] = {
    0x7260, 0x6B00, 0x6B78, 0x6BF0, 0x75AC, 0x6C68, 0x6DA8, 0x6CE8, 0x6DE4,
    0x6EA4, 0x6F64, 0x7024, 0x70E4, 0x71A4, 0x7224, 0x72CC, 0x742C, 0x74EC,
    0x766C, 0x790C, 0x76EC, 0x778C, 0x784C, 0x79CC, 0x7A34, 0x7AB4,
    0x7B74, 0x7BF4, 0x7CB4, 0x7D74, 0x7EE4
};

static void from_orig(uint16_t a)
{
    ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(a));
    ZXN_NEXTREGA(REG_MMU1, ORIG_PAGE(a) + 1);   /* a picture can cross over */
}

static void eight(uint8_t *p, uint8_t bits)
{
    uint8_t i;

    for (i = 8; i; --i) {
        *p++ = bits & 0x80 ? 15 : 0;
        bits <<= 1;
    }
}

/* Pairs of lines of 9 bytes, 24 pixels wide, from column `left`. */
static void pairs_9(const uint8_t *q, uint8_t pairs, uint8_t left)
{
    uint8_t *p = PIXELS + left;

    do {
        eight(p, q[4]);
        eight(p + 8, q[2]);
        eight(p + 16, q[0]);
        eight(p + 32, q[6]);
        eight(p + 40, q[7]);
        eight(p + 48, q[8]);
        p += 64;
        q += 9;
    } while (--pairs);
}

static void shape(uint8_t n)
{
    const uint8_t *q;
    uint8_t *p = PIXELS, *s, i, x, y;

    memset(PIXELS, 0, 1024);
    if (n < P_EXPLOSION) {
        from_orig(masters[n]);
        q = FROM(masters[n]);
        i = n == P_URIAH_JOINT || n == P_HORNED_NECK || n == P_DRAGON_NECK ? 64 : 128;
        do {
            eight(p, *q++);
            p += 8;
        } while (--i);
    } else if (n == P_EXPLOSION) {
        from_orig(0xD8B2);
        q = FROM(0xD8B2);
        for (i = 16; i; --i) {
            eight(p, q[9]);
            eight(p + 8, q[7]);
            eight(p + 16, q[4]);
            eight(p + 24, q[1]);
            eight(p + 32, q[10]);
            eight(p + 40, q[11]);
            eight(p + 48, q[5]);
            eight(p + 56, q[2]);
            p += 64;
            q += 12;
        }
    } else if (n == P_ENEMY_SHOT) {
        from_orig(0xDDB6);
        pairs_9(FROM(0xDDB6), 12, 0);
        for (y = 32; y; ) {                     /* 24 to 32, from the end */
            --y;
            s = PIXELS + (uint16_t)(y * 3 >> 2) * 32;
            p = PIXELS + (uint16_t)y * 32;
            for (x = 32; x; ) {
                --x;
                p[x] = s[x * 3 >> 2];
            }
        }
    } else if (n < P_FALL) {
        from_orig(0xE200 + 144 * (n - P_PLAYER));
        pairs_9(FROM(0xE200 + 144 * (n - P_PLAYER)), 16, 4);
    } else {
        from_orig(0xDF72);
        pairs_9(FROM(0xDF72), 15, 4);
    }
}

static void paint(uint8_t n)
{
    const uint8_t *m;
    uint8_t *p = PIXELS;
    uint16_t i;

    if (n < MASKS_BANKED) {
        ZXN_NEXTREGA(REG_MMU0, MASKS_PAGE + (n >> 4));
        m = FROM((uint16_t)(n & 15) << 9);
    } else
        m = things_b_msk + ((uint16_t)(n - MASKS_BANKED) << 9);
    for (i = 512; i; --i) {
        *p++ ^= *m >> 4;
        *p++ ^= *m++ & 15;
    }
}

/* Our own: a flat dark oval, and a ball of light. */
static void shadow(void)
{
    static const uint8_t half[6] = { 8, 13, 15, 15, 13, 8 };
    uint8_t y;

    memset(PIXELS, 0, 1024);
    for (y = 0; y < 6; ++y)
        memset(PIXELS + (uint16_t)(26 + y) * 32 + 16 - half[y], 1, half[y] * 2);
}

static void light(void)
{
    uint8_t x, y, a, b;
    uint16_t far2;
    uint8_t *p = PIXELS;

    for (y = 0; y < 32; ++y)
        for (x = 0; x < 32; ++x) {
            a = x < 16 ? 16 - x : x - 15;
            b = y < 16 ? 16 - y : y - 15;
            far2 = (uint16_t)a * a + (uint16_t)b * b;
            *p++ = far2 > 250 ? 0 : 9 - (uint8_t)(far2 >> 5);
        }
}

static void cut(uint8_t n)
{
    static uint8_t from[32];
    const uint8_t *s;
    uint8_t *to;
    uint8_t i, size, x, y, v, wide, tile = 0;

    ZXN_NEXTREGA(REG_MMU1, PAGE_THINGS + n);
    memset(TO, 0, 0x2000);
    for (i = 0; i < sizeof sizes; ++i) {
        size = sizes[i];
        size_tiles[size] = tile;
        for (x = 0; x < size; ++x)
            from[x] = ((uint16_t)x * 64 + 32) / size >> 1;
        wide = size > 16;
        for (y = 0; y < size; ++y) {
            s = PIXELS + (uint16_t)from[y] * 32;
            to = TO + (uint16_t)(tile + (y & 16 ? 2 : 0)) * 128 + (y & 15) * 8;
            for (x = 0; x < size; ++x) {
                if (x == 16)
                    to += 128 - 8;
                v = s[from[x]];
                if (x & 1)
                    *to++ |= v;
                else
                    *to = v << 4;
            }
        }
        tile += wide ? 4 : 1;
    }
}

void *setup_things(void)
{
    uint8_t n;

    for (n = 0; n < THING_N; ++n) {
        if (n == P_SHADOW)
            shadow();
        else if (n == P_PLAYER_SHOT)
            light();
        else {
            shape(n);
            paint(n);
        }
        cut(n);
    }
    ZXN_NEXTREGA(REG_MMU0, 0xFF);
    ZXN_NEXTREGA(REG_MMU1, 0xFF);
    return 0;
}
