/* The screens round the game: the menu, the keys, the joystick, the best
 * scores. The floor moves behind them. Texts, the logo and the table of scores
 * come from the original's memory, and the table stays there. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <z80.h>

#include "game/game.h"

#define ORIG_AT(a)    ((uint8_t *)((uint16_t)(a) & 0x1FFF))     /* at MMU0 */
#define TABLE         0x6100U           /* 15 lines of 20 bytes */
#define LINE_SCORE    4                 /* 10 characters */
#define LINE_NAME     15                /* 3 letters */
#define LINES         15
#define LOGO_TILE     128
#define IDLE_PASSES   500               /* 20 seconds */

static uint8_t text[40];

static void page_in(uint16_t a)
{
    ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(a));
}

static void page_out(void)
{
    ZXN_NEXTREGA(REG_MMU0, 0xFF);
}

/* Text n of a list that starts at `a`, in the middle of a row, or at `col`. */
static void say(uint8_t row, uint8_t col, uint16_t a, uint8_t n, uint8_t c)
{
    const uint8_t *s;
    uint8_t k = 0;

    page_in(a);
    for (s = ORIG_AT(a); n; ++s)
        if (*s == 0xFF)
            --n;
    while (k < 38 && *s != 0xFF)
        text[k++] = *s++;
    text[k] = 0xFF;
    page_out();
    text_at(row, col ? col : 20 - (k >> 1), text, c);
}

static void clear(uint8_t from, uint8_t to)
{
    memset(TILES + (uint16_t)from * 80, 0, (uint16_t)(to - from) * 80);
}

/* The logo as tiles: SPACE, 16 by 3 cells, and HARRIER, 21 by 3. */
static uint8_t logo_part(uint16_t a, uint8_t wide, uint8_t row, uint8_t col, uint8_t tile)
{
    static uint8_t data[21 * 23];
    uint8_t x, y, line;
    uint8_t *g, *cell;

    page_in(a);
    memcpy(data, ORIG_AT(a), (uint16_t)wide * 23);
    page_out();
    for (y = 0; y < 3; ++y) {
        cell = TILES + ((uint16_t)(row + y) * 40 + col) * 2;
        for (x = 0; x < wide; ++x) {
            g = GLYPHS + (uint16_t)tile * 8;
            for (line = 0; line < 8; ++line)
                *g++ = y == 2 && line == 7 ? 0 : data[(uint16_t)(y * 8 + line) * wide + x];
            *cell++ = tile++;
            *cell++ = C_LOGO + y * 2;
        }
    }
    return tile;
}

static void logo(void)
{
    logo_part(0x5C92, 21, 8, 9, logo_part(0xBA8E, 16, 5, 12, LOGO_TILE));
}

/* The key that is down, as its place in keys_ascii, or 0xFF. */
static const uint8_t keys_ascii[40] = {
    '^', 'Z', 'X', 'C', 'V', 'A', 'S', 'D', 'F', 'G', 'Q', 'W', 'E', 'R', 'T', '1', '2', '3', '4', '5',
    '0', '9', '8', '7', '6', 'P', 'O', 'I', 'U', 'Y', '>', 'L', 'K', 'J', 'H', '_', '*', 'M', 'N', 'B'
};

static uint8_t key_now(void)
{
    uint8_t row, k, half = 0xFE, n = 0;

    for (row = 8; row; --row) {
        k = ~z80_inp((uint16_t)half << 8 | 0xFE) & 31;
        if (k) {
            while (!(k & 1)) {
                k >>= 1;
                ++n;
            }
            return n;
        }
        n += 5;
        half = half << 1 | 1;
    }
    return 0xFF;
}

/* The next key, or 0xFF after `wait` passes. The floor goes on. */
static uint8_t key_next(uint16_t wait)
{
    uint8_t k;

    while (key_now() != 0xFF)
        front_pass();
    while (wait--) {
        front_pass();
        k = key_now();
        if (k != 0xFF)
            return k;
    }
    return 0xFF;
}

static void menu_texts(void)
{
    clear(4, 24);
    logo();
    say(12, 12, 0x9BB0, 0, C_WHITE);
    say(14, 12, 0x9BB0, 1, C_WHITE);
    say(16, 12, 0x9BB0, 2, C_WHITE);
    say(20, 0, 0xA0EC, 0, C_CYAN);              /* the name and SEGA */
    say(21, 0, 0xA10D, 0, C_CYAN);              /* Elite */
    say(22, 0, 0xA12E, 0, C_CYAN);              /* the programmer */
}

static void joystick(void)
{
    uint8_t k, i;

    clear(12, 24);
    for (;;) {
        for (i = 0; i < 3; ++i)
            say(13 + 2 * i, 11, 0x9BDF, i, controls == i ? C_YELLOW : C_WHITE);
        say(20, 0, 0x9BDF, 3, C_CYAN);
        k = key_next(0xFFFF);
        if (k == 0xFF)
            continue;
        k = keys_ascii[k];
        if (k == '>')
            return;
        if (k >= '1' && k <= '3')
            controls = k - '1';
    }
}

/* Pause, fire, down, up, right and left, as the original asks. A key is once. */
static void redefine(void)
{
    static uint8_t used[6];
    uint8_t i, j, k;

    clear(12, 24);
    for (i = 0; i < 6; ++i) {
        say(12 + 2 * i, 12, 0x9C24, i, C_WHITE);
        do {
            k = key_next(0xFFFF);
            for (j = 0; j < i; ++j)
                if (used[j] == k)
                    k = 0xFF;
        } while (k == 0xFF);
        used[i] = k;
        key_rows[2 * i] = ~(1 << (k / 5));
        key_rows[2 * i + 1] = 1 << (k % 5);
        text[0] = keys_ascii[k];
        text[1] = 0xFF;
        text_at(12 + 2 * i, 24, text, C_YELLOW);
    }
    for (i = 25; i; --i)
        front_pass();
}

static void table_draw(uint8_t mark)
{
    uint8_t i;

    say(4, 0, 0xA0C2, 0, C_LABEL);
    say(5, 14, 0xA0C2, 1, C_LABEL);
    for (i = 0; i < LINES; ++i)
        say(7 + i, 10, TABLE + 20 * i, 0, i == mark ? C_LABEL : C_BOARD);
}

/* The menu. Returns 1 for a game, 0 when nobody is there. */
void *front_menu(void)
{
    uint8_t k;

    menu_texts();
    for (;;) {
        k = key_next(IDLE_PASSES);
        if (k == 0xFF) {
            clear(4, 24);
            return (void *)0;
        }
        k = keys_ascii[k];
        if (k == 'S') {
            clear(4, 24);
            return (void *)1;
        }
        if (k == 'R')
            redefine();
        else if (k == 'J')
            joystick();
        menu_texts();
    }
}

/* The table over the attract mode. */
void *front_table(void)
{
    clear(4, 24);
    table_draw(0xFF);
    return 0;
}

/* The game is over: the score goes in the table if it is good enough, and the
 * player picks three letters with left, right and fire. */
void *front_over(void)
{
    uint8_t mine[10], i, j, place, seen = 0, letter, k, held;
    uint8_t *line, *cell;

    say(12, 0, 0x81F3, 0, C_RED);
    for (i = 75; i; --i)
        front_pass();
    clear(4, 24);

    for (i = 0; i < 10; ++i) {
        seen |= score[i];
        mine[i] = seen || i == 9 ? '0' + score[i] : ' ';
    }
    page_in(TABLE);
    for (place = LINES; place; --place)
        if (memcmp(mine, ORIG_AT(TABLE) + 20 * (place - 1) + LINE_SCORE, 10) <= 0)
            break;
    if (place < LINES) {
        for (i = LINES - 1; i > place; --i)
            for (j = LINE_SCORE; j < LINE_NAME + 3; ++j) {
                line = ORIG_AT(TABLE) + 20 * i + j;
                *line = *(line - 20);
            }
        line = ORIG_AT(TABLE) + 20 * place;
        memcpy(line + LINE_SCORE, mine, 10);
        memset(line + LINE_NAME, '.', 3);
    }
    page_out();
    table_draw(place);
    if (place < LINES) {
        say(23, 0, 0xA0DD, 0, C_LABEL);
        cell = TILES + ((uint16_t)(7 + place) * 40 + 10 + LINE_NAME) * 2;
        held = 1;
        for (i = 0; i < 3; ++i) {
            letter = 0;
            for (;;) {
                *cell = letter == 26 ? '.' : 'A' + letter;
                cell[1] = C_BOARD;
                for (j = 3; j; --j)
                    front_pass();
                k = keys_read();
                if (!(k & K_FIRE))
                    held = 0;
                else if (!held) {
                    held = 1;
                    break;
                }
                if (k & K_RIGHT)
                    letter = letter == 26 ? 0 : letter + 1;
                else if (k & K_LEFT)
                    letter = letter ? letter - 1 : 26;
            }
            page_in(TABLE);
            ORIG_AT(TABLE)[20 * place + LINE_NAME + i] = letter == 26 ? '.' : 'A' + letter;
            page_out();
            cell[1] = C_LABEL;
            cell += 2;
        }
    }
    for (i = 100; i; --i)
        front_pass();
    clear(4, 24);
    return 0;
}
