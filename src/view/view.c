/* The picture: rows on Layer 2, things as sprites, texts on the tilemap. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "dma/dma.h"
#include "mem/mem.h"
#include "palette/palette.h"
#include "tilemap/tilemap.h"
#include "game/game.h"

#define PLAY_ROWS     160
#define PATTERNS      128
#define SPRITES       128
#define HIDDEN        0x40              /* keeps the five bytes of a sprite */

static uint8_t back_buffer;             /* 0: pages 18 on, 1: PAGE_L2_B on */
static uint8_t sky_done[2];             /* rows of sky that a buffer has */
static uint8_t sky_line;                /* the first row under the sky */
static uint8_t horizon_old, floor_x_old, floor_z_old, player_x_old, player_row_old;
static uint16_t back_old;
static uint8_t run_step;
static uint8_t copper[16 * 6 + 2];

typedef struct { uint8_t id, x, row, size; } last_t;
static last_t last[THINGS];

/* The sprites of the picture, and the tile that each pattern has. */
static uint8_t attributes[SPRITES * 5];
static uint8_t *attribute;
static uint8_t sprite_n, sprite_last, pattern_n;
static uint8_t has_page[PATTERNS], has_tile[PATTERNS];
static uint8_t send_first[PATTERNS], send_n;

/* --- the floor and the sky ------------------------------------------------- */

static uint8_t row_page;

static void row_copy(uint8_t y, uint8_t page, uint16_t from)
{
    ZXN_NEXTREGA(REG_MMU0, page);
    ZXN_NEXTREGA(REG_MMU1, row_page + (y >> 5));
    sp_dma_copy((const void *)from, (void *)(0x2000 | (uint16_t)(y & 31) << 8), 256);
}

static uint8_t middle(uint8_t a, uint8_t b)
{
    return view_half ? b : (uint8_t)(((uint16_t)a + b) >> 1);
}

static uint8_t rows[89 * 2];            /* a width less 1 and a depth, for each row */
static uint8_t rows_of;
static uint8_t floor_n, floor_side, floor_phase;

/* The floor: floor_n rows, down to the last one of the playfield. */
static void floor_rows(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,floor_dma
    ld bc,0x0C6B                ; 12 bytes
    otir
    ld a,(_floor_side)
    ld (floor_k + 1),a
    ld a,(_floor_phase)
    ld (floor_p + 1),a
    ld a,(_row_page)
    ld (floor_page + 1),a
    ld a,(_floor_n)
    ld b,a                      ; b = rows to go
    ld a,160
    sub a,b
    ld c,a                      ; c = y
    ld hl,_rows
floor_next:
    ld a,(hl)                   ; w, the width less 1
    inc hl
    ld e,a
    ld (floor_cp + 1),a
    swapnib
    and a,15
    add a,62                    ; PAGE_FLOOR
    nextreg 0x50,a
    ld a,e
    and a,15
    add a,a
    ld (floor_high + 1),a
    ld a,e
    inc a
    ld d,a
    ld (floor_sub + 1),a
    srl a
    ld (floor_half + 1),a
floor_k:
    ld e,0
    mul d,e                     ; d = the start for the side
    ld a,(hl)                   ; the depth
    inc hl
floor_p:
    add a,0
    and a,16
    ld a,d
    jr z,floor_cp
floor_half:
    add a,0                     ; the other colour
floor_cp:
    cp a,0
    jr z,floor_in
    jr c,floor_in
floor_sub:
    sub a,0
floor_in:
    add a,128
    ld e,a
floor_high:
    ld a,0
    adc a,0
    ld d,a                      ; de = the first pixel
    ld a,0x1D                   ; from: both bytes
    out (0x6B),a
    ld a,e
    out (0x6B),a
    ld a,d
    out (0x6B),a
    ld a,c
    and a,0xE0
    swapnib
    rrca
floor_page:
    add a,0
    nextreg 0x51,a
    ld a,0xA9                   ; to: the high byte. The low one is always 0
    out (0x6B),a
    ld a,c
    and a,31
    or a,0x20
    out (0x6B),a
    ld a,0xCF                   ; load
    out (0x6B),a
    ld a,0x87                   ; go
    out (0x6B),a
    inc c
    djnz floor_next
    ret
floor_dma:
    defb 0xC3                   ; reset
    defb 0x65,0x00,0x01         ; from A to B, 256 bytes
    defb 0x54,0x02              ; A is memory and counts up
    defb 0x50,0x02              ; so is B
    defb 0xAD,0x00,0x20         ; continuous, to 0x2000
    defb 0x82                   ; stop at the end
__endasm;
}
/*
static void floor_rows(void)
{
    const uint8_t *t = rows;
    uint8_t y, w, from;

    for (y = PLAY_ROWS - floor_n; y != PLAY_ROWS; ++y) {
        w = *t++;
        from = (uint8_t)(((uint16_t)(uint8_t)(w + 1) * floor_side) >> 8);
        if ((uint8_t)(*t++ + floor_phase) & 16)
            from += (uint8_t)(w + 1) >> 1;
        if (from > w)
            from -= w + 1;
        row_copy(y, PAGE_FLOOR + (w >> 4), 128 + from + ((uint16_t)(w & 15) << 9));
    }
}
*/

static void ground_draw(void)
{
    uint8_t h = middle(horizon_old, horizon) | 1, y, n, side, depth, line = 148 - h;
    uint16_t back;

    row_page = back_buffer ? PAGE_L2_B : SPO_PAGE_L2;
    sky_line = line;
    for (y = sky_done[back_buffer]; y < line; ++y)      /* what was not sky yet */
        row_copy(y, PAGE_SKY, SKY_INDEX << 8);
    sky_done[back_buffer] = line;
    for (n = 0; n < 3; ++n)
        row_copy(line + 9 + n, PAGE_SKY, (uint16_t)0);
    back = back_x;
    for (n = 0; n < 9; ++n)
        row_copy(line + n, PAGE_BACK, (uint16_t)n * 640 + back);

    side = floor_x * 2;                         /* twelfths of two squares */
    if (!view_half && floor_way)
        side = floor_way > 0 ? (side ? side - 1 : 11) : (side == 11 ? 0 : side + 1);
    depth = (uint8_t)(0 - floor_z * 4);
    if (!view_half && floor_z != floor_z_old)
        depth -= (uint8_t)((floor_z_old - floor_z) & 7) * 2;
    side = side ? 12 - side : 0;
    if (rows_of != h) {                         /* the table of this horizon */
        rows_of = h;
        ZXN_NEXTREGA(REG_MMU0, PAGE_DEPTH);
        memcpy(rows, (const void *)((uint16_t)(h - 45) * 96), (uint16_t)h * 2);
    }
    floor_n = h;
    floor_side = side * 21 + (side >> 2);       /* 256 is two squares */
    floor_phase = depth;
    floor_rows();
}

/* --- sprites ---------------------------------------------------------------- */

/* Gives the tile a pattern, and lists it when the pattern has another. */
static uint8_t pattern(uint8_t page, uint8_t tile)
{
    uint8_t n = pattern_n;

    if (n == PATTERNS)
        return 0;
    ++pattern_n;
    if (has_page[n] != page || has_tile[n] != tile) {
        has_page[n] = page;
        has_tile[n] = tile;
        send_first[send_n++] = n;
    }
    return n;
}

static void sprite(int16_t x, int16_t y, uint8_t n, uint8_t group)
{
    if (sprite_n == SPRITES || x <= -16 || x >= 256 || y <= -16 || y >= PLAY_ROWS)
        return;
    x += 32;
    y += 32;
    *attribute++ = (uint8_t)x;
    *attribute++ = (uint8_t)y;
    *attribute++ = group << 4 | (uint8_t)((uint16_t)x >> 8);
    *attribute++ = 0xC0 | n >> 1;
    *attribute++ = 0x80 | (n & 1) << 6;
    ++sprite_n;
}

/* A thing with its foot at y and its middle at x. */
static void thing(uint8_t p, uint8_t size, int16_t x, int16_t y, uint8_t group)
{
    uint8_t tile, page = PAGE_THINGS + p;

    if (size < 2)
        size = 2;
    while (!size_tiles[size] && size != 2)
        --size;
    tile = size_tiles[size];
    x -= size >> 1;
    y -= size;
    if (size <= 16) {
        sprite(x, y, pattern(page, tile), group);
        return;
    }
    if (p != P_SHADOW) {                        /* the top half of a shadow is empty */
        sprite(x, y, pattern(page, tile), group);
        sprite(x + 16, y, pattern(page, tile + 1), group);
    }
    sprite(x, y + 16, pattern(page, tile + 2), group);
    sprite(x + 16, y + 16, pattern(page, tile + 3), group);
}

/* The slot of a type, 4 for the explosion, 5 a shot, 0xFF nothing. */
static uint8_t slot_of(uint8_t type)
{
    static const uint8_t slots[(0x76 - 0x22) >> 1] = {
        0, 0xFF, 1, 0xFF, 4, 3, 1, 3, 0, 0, 2, 3, 5, 0, 1,      /* 22 to 3E */
        2, 2, 3, 0xFF, 1, 0, 1, 1, 2, 3, 0, 1, 2, 0xFF, 2, 2,   /* 40 to 5E */
        1, 0, 2, 2, 1, 2, 2, 1, 2, 3, 0                         /* 60 to 74 */
    };

    if (type == T_TOWER && (stage == 7 || stage == 13))
        return 2;
    if ((type == 0x44 || type == 0x52) && (stage == 6 || stage == 11))
        return 1;
    return slots[(uint8_t)(type - 0x22) >> 1];
}

static void one_thing(uint8_t i)
{
    thing_t *t = things + i;
    last_t *l = last + i;
    uint8_t slot = slot_of(t->type), x = t->x, row = t->row, size = t->size, p;
    int16_t sx, sy, foot;

    if (slot == 0xFF)
        return;
    if (l->id == t->id) {
        x = middle(l->x, x);
        row = middle(l->row, row);
        size = middle(l->size, size);
    }
    sx = (int16_t)x * 2 + 4;
    sy = (int16_t)row * 2;
    if (slot == 4)
        p = P_EXPLOSION;
    else if (slot == 5)
        p = P_ENEMY_SHOT;
    else {
        p = slot_thing[slot];
        if (p == P_MINE && size >= 20)
            p = P_MINE_OPEN;
    }
    if (p == P_ENEMY_SHOT)
        size = (size >> 1) + (size >> 2);
    thing(p, size, sx, sy, slot == 5 ? G_SHOT : slot == 4 ? G_EXPLOSION : slot);
    if (t->h && t->type != T_CHAIN && t->type != T_TOWER) {
        foot = (int16_t)(0x50 - ground_rows[(uint16_t)(horizon - 0x2D) * 8 + t->z]) * 2;
        thing(P_SHADOW, size, sx, foot, G_DARK);
    }
}

static void player_draw(void)
{
    uint8_t x = player_x, p, pal = G_PLAYER;
    int16_t sx = (int16_t)(player_x_old + player_x) * 4 + 12;
    int16_t sy = (int16_t)player_row_old + player_row + 32;

    if (view_half) {
        sx = (int16_t)x * 8 + 12;
        sy = (int16_t)player_row * 2 + 32;
    }
    if (player_hidden || demo)
        return;
    if ((player_flags & P_SAFE) && (player_timer & 2))
        return;
    if (player_flags & P_FALLS)
        p = P_FALL;
    else if ((player_flags & P_RUNS) && !(player_flags & P_RIDES)) {
        static const uint8_t runs[6] = { 4, 5, 6, 5, 4, 3 };

        p = P_PLAYER + runs[run_step >> 2];
    } else
        p = P_PLAYER + 1 + floor_way;
    thing(p, 32, sx, sy, pal);
    if (player_row < 0x3C && !(player_flags & P_RIDES))
        thing(P_SHADOW, 24, sx, 154, G_DARK);
}

static void things_draw(void)
{
    static uint8_t order[THINGS];
    uint8_t n = 0, i, j, z, player_in = 0;
    shot_t *s;

    for (i = 0; i < THINGS; ++i) {
        if (!things[i].type || things[i].type == T_TEXT)
            continue;
        z = things[i].z;
        for (j = n; j && things[order[j - 1]].z > z; --j)
            order[j] = order[j - 1];
        order[j] = i;
        ++n;
    }
    for (i = 0; i < n; ++i) {
        if (!player_in && things[order[i]].z > 1) {
            player_in = 1;
            player_draw();
            for (j = SHOTS, s = shots; j; --j, ++s)
                if (s->on)
                    thing(P_PLAYER_SHOT, s->size, (int16_t)s->x * 8 + 4,
                          (int16_t)s->row * 2 + (s->size >> 1), G_LIGHT);
        }
        one_thing(order[i]);
    }
    if (!player_in) {
        player_draw();
        for (j = SHOTS, s = shots; j; --j, ++s)
            if (s->on)
                thing(P_PLAYER_SHOT, s->size, (int16_t)s->x * 8 + 4,
                      (int16_t)s->row * 2 + (s->size >> 1), G_LIGHT);
    }
}

/* n bytes to a port: 0x5B patterns, 0x57 attributes. */
static void port_dma(const uint8_t *from, uint16_t n, uint8_t port) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)from; (void)n; (void)port;
__asm
    pop hl
    pop de                      ; de = from
    ex (sp),hl                  ; hl = n
    ld (port_dma_n),hl
    ld (port_dma_from),de
    pop hl                      ; the return address
    dec sp
    pop af                      ; a = port
    ld (port_dma_port),a
    push hl
    ld hl,port_dma_list
    ld bc,0x126B                ; 18 bytes
    otir
    ret
port_dma_list:
    defb 0xC3                   ; reset
    defb 0x7D                   ; from A to B, address and length
port_dma_from:
    defw 0
port_dma_n:
    defw 0
    defb 0x54,0x02              ; A is memory and counts up
    defb 0x68,0x02              ; B is a port and stays
    defb 0xAD                   ; continuous
port_dma_port:
    defb 0x5B
    defb 0x00
    defb 0x82                   ; stop at the end
    defb 0xCF                   ; load
    defb 0x87                   ; go
    defb 0x83,0x83
__endasm;
}

static void sprites_send(void)
{
    uint8_t i, n;

    for (i = 0; i < send_n; ++i) {
        n = send_first[i];
        ZXN_NEXTREGA(REG_MMU0, has_page[n]);
        IO_SPRITE_SLOT = n >> 1 | (n & 1) << 7;
        port_dma((const uint8_t *)((uint16_t)has_tile[n] << 7), 128, 0x5B);
    }
    IO_SPRITE_SLOT = 0;
    n = sprite_n > sprite_last ? sprite_n : sprite_last;
    if (n)
        port_dma(attributes, (uint16_t)n * 5, 0x57);
    sprite_last = sprite_n;
}

/* --- the picture -------------------------------------------------------------- */

static void texts_draw(void);

void *view_draw(void)
{
    uint8_t i;

    ground_draw();
    attribute = attributes;
    sprite_n = pattern_n = send_n = 0;
    things_draw();
    view_sprites = sprite_n;
    for (i = sprite_n; i < sprite_last; ++i) {
        *attribute++ = 0;
        *attribute++ = 0;
        *attribute++ = 0;
        *attribute++ = HIDDEN;
        *attribute++ = 0;
    }
    if (view_half) {                            /* the next pass starts here */
        for (i = 0; i < THINGS; ++i) {
            last[i].id = things[i].type ? things[i].id : 0;
            last[i].x = things[i].x;
            last[i].row = things[i].row;
            last[i].size = things[i].size;
        }
        horizon_old = horizon;
        floor_z_old = floor_z;
        player_x_old = player_x;
        player_row_old = player_row;
        if (++run_step == 24)
            run_step = 0;
    }
    ZXN_NEXTREGA(REG_MMU0, 0xFF);
    ZXN_NEXTREGA(REG_MMU1, 0xFF);
    return 0;
}

/* The copper's list: a new colour for the sky every 4 lines down to the horizon,
 * and under the picture the first one again. It writes each one at the right end
 * of the line before, where nobody sees it. */
static void copper_list(void)
{
    uint8_t i, n = (sky_line >> 2) + 1, *p = copper;
    const uint8_t *c;

    if (n > 16)
        n = 16;
    c = sky_colours;
    for (i = n - 1; i; --i) {
        *p++ = 0x80 | 40 << 1;
        *p++ = sky_line - i * 4 - 1;
        *p++ = 0x40;                            /* the palette's index */
        *p++ = SKY_INDEX;
        *p++ = 0x41;                            /* and its colour */
        *p++ = c[i - 1];
    }
    *p++ = 0x80 | 40 << 1;                      /* line 193 */
    *p++ = 193;
    *p++ = 0x40;
    *p++ = SKY_INDEX;
    *p++ = 0x41;
    *p++ = c[n - 1];
    *p++ = 0xFF;
    *p++ = 0xFF;
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x10);     /* the first one of Layer 2 */
    ZXN_NEXTREG(REG_COPPER_CONTROL_L, 0);
    ZXN_NEXTREG(REG_COPPER_CONTROL_H, 0);
    p = copper;
    for (i = n * 6; i; --i) {
        ZXN_NEXTREGA(0x60, *p++);
    }
    ZXN_NEXTREG(0x60, 0xFF);
    ZXN_NEXTREG(0x60, 0xFF);
    ZXN_NEXTREG(REG_COPPER_CONTROL_L, 0);
    ZXN_NEXTREG(REG_COPPER_CONTROL_H, 0xC0);
}

void *view_show(void)
{
    ZXN_NEXTREGA(REG_LAYER_2_RAM_BANK, back_buffer ? PAGE_L2_B >> 1 : SPO_L2_BANK);
    back_buffer ^= 1;
    copper_list();
    sprites_send();
    texts_draw();
    ZXN_NEXTREGA(REG_MMU0, 0xFF);
    return 0;
}

/* --- texts -------------------------------------------------------------------- */

static uint8_t text_rows[4];            /* rows that a moving text is on */

static void row_clear(uint8_t row)
{
    memset(TILES + (uint16_t)row * 80, 0, 80);
}

static void texts_draw(void)
{
    static uint8_t line[24];
    thing_t *t = things;
    uint8_t i, n = 0, row, k;
    const uint8_t *s;

    if (!view_half)
        return;
    for (i = 0; i < 4; ++i)
        if (text_rows[i]) {
            row_clear(text_rows[i]);
            text_rows[i] = 0;
        }
    for (i = THINGS; i; --i, ++t) {
        if (t->type != T_TEXT || n == 4)
            continue;
        row = 4 + (t->row >> 2);
        if (row > 23)
            continue;
        s = t->text;
        ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(0x6000));
        ZXN_NEXTREGA(REG_MMU1, ORIG_PAGE(0x8000));
        if (t->mate == 1 || t->mate == 2) {
            ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(0xA876));
            s = (const uint8_t *)(0xA876 & 0x1FFF);
            if (t->mate == 2)
                s += 9 + (stage - 1) * 8;
        }
        for (k = 0; k < 23 && *s != 0xFF; ++k)
            line[k] = *s++;
        line[k] = 0xFF;
        if (t->mate == 1) {
            line[6] = stage > 9 ? '1' : ' ';
            line[7] = '0' + stage % 10;
        }
        text_at(row, 4 + t->x, line, C_LABEL);
        text_rows[n++] = row;
    }
}

static void number(uint8_t row, uint8_t col, const uint8_t *digits, uint8_t n)
{
    uint8_t *to = TILES + ((uint16_t)row * 40 + col) * 2, seen = 0;

    for (; n; --n) {
        seen |= *digits | (n == 1);
        *to++ = seen ? '0' + *digits : ' ';
        *to++ = C_WHITE;
        ++digits;
    }
}

static uint8_t bonus_seen;

/* The bonus stage: 100,000 for each thing, as 1,200,000. The noughts are at
 * 0xB63C of the original. */
static void bonus_draw(void)
{
    static uint8_t s[12];
    uint8_t *p = s, n = bonus / 10;

    bonus_seen = bonus;
    if (n) {
        *p++ = '0' + n;
        *p++ = ',';
    }
    *p++ = '0' + bonus % 10;
    ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(0xB63C));
    memcpy(p, (const void *)(0xB63C & 0x1FFF), 7);
    text_at(5, 16, s, C_LABEL);
}

/* The words come from the original: 0xA473. */
void *view_panel(void)
{
    static uint8_t d[2], words[16];

    if (bonus != bonus_seen)
        bonus_draw();
    ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(0xA473));
    memcpy(words, (const void *)(0xA473 & 0x1FFF), 16);
    ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(0x6104));
    text_at(25, 6, words, C_CYAN);
    text_at(25, 13, (const uint8_t *)(0x6103 & 0x1FFF), C_WHITE);
    ZXN_NEXTREGA(REG_MMU0, 0xFF);
    TILES[(25 * 40 + 24) * 2] = 0;
    memset(TILES + (25 * 40 + 24) * 2, 0, 16);
    text_at(26, 6, words + 4, C_CYAN);
    number(26, 13, score, 10);
    text_at(26, 26, words + 10, C_CYAN);
    d[0] = stage / 10;
    d[1] = stage % 10;
    number(26, 32, d, 2);
    d[0] = 0;
    d[1] = lives;
    number(25, 32, d, 2);
    TILES[(25 * 40 + 28) * 2] = '^';            /* a small runner */
    TILES[(25 * 40 + 28) * 2 + 1] = C_YELLOW;
    return 0;
}

/* --- the hardware --------------------------------------------------------------- */

void *view_stage(void)
{
    memset(last, 0, sizeof last);
    horizon_old = horizon = 0x31;
    player_x_old = player_x;
    player_row_old = player_row;
    floor_z_old = floor_z;
    sky_done[0] = sky_done[1] = 0;
    bonus_seen = 0;
    memset(TILES + 4 * 80, 0, 20 * 80);
    return 0;
}

void *view_start(void)
{
    static const uint8_t colours[20 * 2] = {
        0xE3, 1, 0xE3, 1, 0xE3, 1, 0xFF, 1, 0xE3, 1, 0xFC, 0, 0xE3, 1, 0x1F, 1, 0xE3, 1, 0xE4, 0,
        0xE3, 1, 0xFF, 0, 0xE3, 1, 0xF8, 0, 0xE3, 1, 0xE8, 0,
        0x01, 1, 0xFC, 0, 0x01, 1, 0xFF, 1
    };
    static const uint8_t runner[8] = { 0x18, 0x18, 0x7E, 0x99, 0x18, 0x24, 0x42, 0x81 };
    uint8_t y;

    ZXN_NEXTREG(0x6B, 0x00);                    /* the tilemap: off for now */
    memset(TILES, 0, 40 * 32 * 2);
    memset(GLYPHS, 0, 32 * 8);
    sp_font_rom_copy(GLYPHS);
    ZXN_NEXTREGA(REG_MMU0, ORIG_PAGE(0x5E80));
    memcpy(GLYPHS + 0x30 * 8, (const void *)(0x5E80 & 0x1FFF), 0x2F * 8);
    memcpy(GLYPHS + '^' * 8, runner, 8);
    sp_pal_9bit_load(RPC_SELECT_TILEMAP_PALETTE_0, 0, colours, 20);
    ZXN_NEXTREG(0x6E, 0x20);
    ZXN_NEXTREG(0x6F, 0x2C);
    ZXN_NEXTREG(0x4C, 0x0F);
    ZXN_NEXTREG(REG_GLOBAL_TRANSPARENCY_COLOR, 0xE3);
    ZXN_NEXTREG(0x6B, 0x88);                    /* on, 40 columns, text */

    ZXN_NEXTREG(0x15, 0x53);                    /* tilemap, sprites, Layer 2; sprite 0 on top */
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x0F);
    ZXN_NEXTREG(0x18, 0);                       /* Layer 2: all of it */
    ZXN_NEXTREG(0x18, 255);
    ZXN_NEXTREG(0x18, 0);
    ZXN_NEXTREG(0x18, 191);
    ZXN_NEXTREG(0x19, 16);                      /* sprites: the playfield, x in twos */
    ZXN_NEXTREG(0x19, 143);
    ZXN_NEXTREG(0x19, 32);
    ZXN_NEXTREG(0x19, 191);
    ZXN_NEXTREG(0x4B, 0x00);                    /* 0 of each 16 is clear */
    memset(has_page, 0, sizeof has_page);

    for (back_buffer = 0; back_buffer < 2; ++back_buffer) {     /* the panel's ground */
        row_page = back_buffer ? PAGE_L2_B : SPO_PAGE_L2;
        for (y = PLAY_ROWS; y < 192; ++y)
            row_copy(y, PAGE_SKY, 31 << 8);
    }
    back_buffer = 1;
    sprite_last = SPRITES;
    ZXN_NEXTREGA(REG_MMU0, 0xFF);
    ZXN_NEXTREGA(REG_MMU1, 0xFF);
    return 0;
}
