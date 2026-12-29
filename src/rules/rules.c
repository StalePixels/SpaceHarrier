/* The rules of the game: docs/map.md. Nothing here touches the screen.
 *
 * What a thing does with its spare bytes depends on its type:
 *   dh, mate   a shot at the player: its steps up and sideways
 *   mate       parts of a boss, chains: the thing that they belong to
 *   rate       things on the ground: how fast they leave the middle
 *              jumpers: the place in their path
 *   hits       hits to go */
#include <stdint.h>
#include <string.h>

#include "game/game.h"

#define NO_ONE        0xFF
#define PLAYER        0xFE          /* the player in line_up */
#define FAR           0x1F
#define LOAD_PASSES   29            /* the original needs them to scale a picture */
#define MIDDLE        0x40

/* Tables of the original. */
#define SIZES         ORIG(0x806C)      /* 3 bytes for each z, the size first */
#define Z_STEPS       ORIG(0x8100)
#define COLUMNS       ORIG(0x864F)
#define STAGES        ORIG(0x8200)
#define CIRCLE_SMALL  ORIG(0x8278)      /* 16 pairs: sideways, up */
#define CIRCLE_BIG    ORIG(0x8298)
#define JUMP          ORIG(0x82B8)
#define WAVE          ORIG(0x82C6)
#define DEMO_PATH     0x82D6U

static uint16_t script, script_back;
static uint8_t line_up[THINGS + 1], line_rows[THINGS + 1], line_n;     /* things_move */
static uint8_t player_rank;
static uint8_t load_wait;
static uint8_t script_wait, speed_goal, speed_wait;
static uint8_t half;                    /* of an odd speed */
static uint8_t z_step;                  /* the floor's steps in this pass */
static uint8_t drift, fly_wait, next_id;
static uint8_t head_z, head_x;          /* of a dragon, for its parts */
static uint8_t animal;                  /* the thing to ride on */
static uint8_t turn_wait;               /* the two heads turn round */
static uint8_t heads_shoot;
static uint8_t text_row;                /* where a moving text stops */
static uint8_t parts_go;                /* bit 0: the big face waits, bit 1: it goes */
static uint16_t demo_at;
static uint8_t demo_wait;
static thing_t *t;                      /* the thing that moves */

/* --- helpers -------------------------------------------------------------- */

static uint8_t random_next(void)
{
    uint8_t bit = random_seed[0], i, out;

    bit = ((bit >> 6) ^ (bit >> 3)) & 1;
    for (i = 4; i; ) {
        --i;
        out = random_seed[i] >> 7;
        random_seed[i] = (uint8_t)(random_seed[i] << 1) | bit;
        bit = out;
    }
    return random_seed[0];
}

static void points(uint8_t n, uint8_t digit)
{
    uint8_t *d = score + digit;

    if (demo)
        return;
    *d += n;
    while (*d > 9 && d != score) {
        *d -= 10;
        ++*--d;
    }
}

/* A new thing, or 0 when there is no room. */
static thing_t *make(uint8_t type, uint8_t x, uint8_t h, uint8_t state)
{
    thing_t *n = things;
    uint8_t i;

    for (i = THINGS; i; --i, ++n)
        if (!n->type) {
            memset(n, 0, sizeof *n);
            n->type = type;
            n->z = FAR;
            n->x = x;
            n->h = h;
            n->state = state;
            n->timer = 16;
            n->mate = NO_ONE;
            n->hits = 1;
            n->id = ++next_id;
            line_up[line_n++] = n - things;
            return n;
        }
    return 0;
}

#define INDEX(p)      ((uint8_t)((p) - things))

/* --- the level script ------------------------------------------------------ */

static uint8_t take(void)
{
    return *ORIG(script++);
}

/* A thing at a column of the script. */
static thing_t *at_column(uint8_t type, uint8_t column, uint8_t h)
{
    uint8_t x = COLUMNS[column];
    thing_t *n;

    if (floor_way < 0)
        x += 11;
    else if (floor_way > 0)
        x -= 12;
    n = make(type, x, h, column);
    if (!n)
        return 0;
    if (floor_way < 0)
        n->rate = column * 8 + 0x60;
    else if (floor_way > 0)
        n->rate = 0xB0 - column * 8;
    else if (column < 5)
        n->rate = 0x28 - column * 8;
    else
        n->rate = (column - 5) * 8;
    return n;
}

/* A thing and what stands on it. */
static void place(uint8_t type)
{
    uint8_t b = take(), h = b >> 4 << 1, column = b & 15;
    thing_t *a = at_column(type, column, h), *n, *last;

    if (!a)
        return;
    if (type == T_TOWER) {
        a->flags |= F_HARD;
        n = at_column(type, column, h + 4);
        if (!n)
            return;
        n->flags |= F_HARD;
        n = at_column(type, column, h + 8);
        if (n)
            n->flags |= F_HARD;
    } else if (type == T_CHAIN) {
        last = a;
        n = at_column(type, column, h + 4);
        if (n) {
            n->mate = INDEX(a);
            last = n;
            if (!(player_flags & P_RIDES)) {
                n = at_column(type, column, h + 8);
                if (n) {
                    n->mate = INDEX(last);
                    last = n;
                }
            }
        }
        a->mate = INDEX(last);
    }
}

static void fight(uint8_t n)
{
    hits[0] = n;
    boss |= B_FIGHT;
}

static void dragon(void)
{
    thing_t *a = make(0x3C, MIDDLE, 4, 0), *n;
    uint8_t i;

    if (!a)
        return;
    a->z = 0x12;
    a->rank = 10;
    a->flags = F_HARD | F_EVEN | F_SAFE;
    n = make(0x3E, MIDDLE, 0, 0);
    if (n) {
        n->z = 0x12;
        n->rank = 10;
        n->flags = F_HARD | F_EVEN | F_SAFE;
        n->mate = INDEX(a);
    }
    for (i = 0; i < 5; ++i) {
        n = make(0x40, MIDDLE - 2 - 2 * i, i + 5, 0);
        if (n) {
            n->z = 0x14 + 2 * i;
            n->rank = 9 - i;
        }
    }
    fight(60);
}

/* A head and the lower half under it. `last` is F_HITS_2 or 0. */
static void one_head(uint8_t state, uint8_t h, uint8_t last)
{
    thing_t *a = make(0x54, MIDDLE, h, state), *n;

    if (!a)
        return;
    a->flags = F_HARD | F_EVEN | F_SAFE | last;
    a->dh = 8;
    n = make(0x56, MIDDLE, h, state);
    if (n) {
        n->flags = F_HARD | F_EVEN | F_SAFE | last;
        n->mate = INDEX(a);
    }
}

/* Two heads at the ends of a neck of five. Four of these have the hits of the
 * one head, the rest those of the other. */
static void two_heads(void)
{
    thing_t *n;
    uint8_t i;

    make(0x5A, MIDDLE, 9, 0);
    one_head(0xFD, 9, F_HITS_2);
    for (i = 0; i < 5; ++i) {
        n = make(0x58, MIDDLE, 10 + i, 0xFE + i);
        if (n)
            n->flags = i < 3 ? F_HARD | F_SAFE | F_HITS_2 : F_HARD | F_SAFE;
    }
    one_head(3, 15, 0);
    hits[1] = 49;
    fight(35);
    head_z = 0x1E;
    boss &= ~B_GONE;
    turn_wait = 0;
    heads_shoot = 0;
}

static void face(void)
{
    thing_t *n = make(0x62, MIDDLE, 2, 6);
    uint8_t i;

    if (n) {
        n->z = 0x15;
        n->rank = 10;
        n->flags |= F_SAFE;
        animal = INDEX(n);
    }
    for (i = 0; i < 4; ++i) {
        n = make(0x64, MIDDLE, i + 3, 5 - i);
        if (n) {
            n->flags |= F_SAFE;
            n->z = 0x16 + i;
            n->rank = 7 - i;
        }
    }
    boss |= B_FIGHT;
    player_flags |= P_LEAVES;
    parts_go = 0;
}

static void last_part(uint8_t type, uint8_t x, uint8_t h, uint8_t state)
{
    thing_t *n = make(type, x, h, state);

    if (n)
        n->flags |= F_HARD;
}

static void pair(uint8_t type, uint8_t second, uint8_t x, uint8_t h, uint8_t state)
{
    thing_t *a = make(type, x, h, state), *n;

    if (a) {
        n = make(second, x, h, state);
        if (n)
            n->mate = INDEX(a);
    }
}

static void row_of_six(const uint8_t *z, uint8_t n, uint8_t second)
{
    thing_t *a;
    uint8_t i;

    for (i = 0; i < n; ++i) {
        a = make(0x60, MIDDLE, 0, i >= second ? 2 : 1);
        if (a)
            a->timer = z[i];
    }
}

/* The codes over 0x7F. Returns 1 when the pass is done. */
static uint8_t code(uint8_t c)
{
    static const uint8_t six[6] = { 1, 15, 30, 1, 15, 30 }, three[3] = { 1, 1, 20 };
    uint8_t a, i, x;
    thing_t *n;

    switch (c) {
    case 0xFF:
        events |= E_OVER;
        return 1;
    case 0xFE:
        speed_wait = 35;
        speed_goal = take();
        script_wait = 1;
        return 1;
    case 0xFD:
        a = take();
        script_back = script + 1;
        script = a | (uint16_t)take() << 8;
        return 0;
    case 0xFC:
        script = script_back;
        return 0;
    case 0xFB:
        a = take();
        script_wait = 14;
        n = make(0x36, a == 5 ? 0x70 : a == 6 ? 0x10 : 9, 13, a);
        if (n) {
            n->timer = 4;
            n->z = a == 5 || a == 6 ? 1 : 0x15;
            if (n->z == 1)
                n->h = 0;
        }
        return 1;
    case 0xFA:
        script_wait = 60;
        for (a = 1; a != 8; a <<= 1)
            make(0x38, MIDDLE, 1, a);
        return 1;
    case 0xF9:
        master_n = take();
        load_wait = LOAD_PASSES;
        return 1;
    case 0xF8:
        dragon();
        return 1;
    case 0xF6:
        ground = take();
        sky = take();
        events |= E_COLOURS;
        script_wait = 1;
        return 1;
    case 0xF5:
        x = take();
        script_wait = 40;
        pair(0x42, 0x44, x, 30, x & 0x40 ? 1 : 2);
        return 1;
    case 0xF4:
        script_wait = 80;
        if (lives < 9)
            ++lives;
        boss = 0;
        parts_go = 0;
        player_flags = 0;
        events |= E_STAGE;
        return 1;
    case 0xF3:                          /* six round an eye */
        a = take();
        for (i = 0; i < 6; ++i) {
            static const uint8_t place_on[6] = { 0, 3, 5, 8, 11, 14 };

            n = make(0x48, MIDDLE, i & 1 ? 14 - a : 14, place_on[i]);
            if (n)
                n->hits = i == 5 ? 1 : 2;
        }
        n = make(0x4A, MIDDLE, 14, 17);
        if (n) {
            n->hits = 4;
            n->z = 0x1B;
        }
        head_z = 0x1B;
        head_x = MIDDLE;
        boss |= B_FIGHT;
        return 1;
    case 0xF2:
        boss |= B_FIGHT;
        return 1;
    case 0xF1:
        script_wait = 24;
        make(0x4C, MIDDLE, 0, 0);
        return 1;
    case 0xF0:
        script_wait = 40;
        make(0x4E, take(), 8, 0);
        return 1;
    case 0xEF:
        a = take();
        script_wait = 20;
        n = make(0x50, a & 1 ? 0x70 : 9, 20, a);
        if (n) {
            if (a == 0x82) {
                n->z = 0x16;
                n->h = 9;
            }
            i = INDEX(n);
            n = make(0x52, a & 1 ? 0x70 : 9, 20, a);
            if (n)
                n->mate = i;
        }
        return 1;
    case 0xEE:
        script_wait = 64;
        return 1;
    case 0xED:
        two_heads();
        return 1;
    case 0xEC:
    case 0xEB:
        a = take();
        script_wait = 15;
        n = make(c == 0xEC ? 0x5C : 0x5E, a & 1 ? 0x78 : 8, 4, a);
        if (n) {
            n->z = 0;
            n->timer = c == 0xEC ? 2 : 1;
            n->flags |= F_SAFE;
        }
        return 1;
    case 0xEA:
        row_of_six(six, 6, 3);
        return 1;
    case 0xE9:
        script_wait = 10;
        face();
        return 1;
    case 0xE8:
        parts_go |= 2;
        return 1;
    case 0xE6:
        script_wait = 60;
        player_flags |= P_LEAVES;
        return 1;
    case 0xE5:
        script_wait = 35;
        pair(0x66, 0x68, 0x76, 0, 1);
        return 1;
    case 0xE4:
        row_of_six(three, 3, 1);
        return 1;
    case 0xE3:
    case 0xE2:
        x = take();
        script_wait = 6;
        n = make(c == 0xE3 ? 0x6A : 0x6C, x, 4, c == 0xE3 && !(x & 0x40));
        if (n) {
            if (c == 0xE3)
                n->z = 0x18;
            else
                n->flags |= F_SAFE;
        }
        return 1;
    case 0xE1:
        last_part(0x6E, 0x28, 4, 0);
        last_part(0x6E, 0x58, 4, 0);
        last_part(0x70, MIDDLE, 4, 7);
        last_part(0x72, MIDDLE, 0, 7);
        fight(60);
        return 1;
    case 0xE0:
        {
            uint8_t deep = 0x30, wide = 12;

            if (*ORIG(script) == 0xFF) {
                ++script;
                deep = 0x28;
                wide = 4;
            }
            n = make(T_TEXT, wide, deep, 0);
            if (n) {
                n->timer = 80;
                n->text = ORIG(script);
            }
            while (take() != 0xFF)
                ;
            ++script_wait;
        }
        return 1;
    }
    return 1;                           /* E7, and what is not a code */
}

static void script_run(void)
{
    uint8_t c, n;

    if (load_wait && !--load_wait)
        script_wait = 1;
    if ((boss & B_FIGHT) && !(boss & B_END))
        return;
    if (load_wait)
        return;
    n = script_wait;
    script_wait = n - speed;
    if (n >= speed)
        return;
    for (;;) {
        c = take();
        if (c & 0x80) {
            if (code(c))
                return;
            continue;
        }
        place(c);
        n = take();
        if (n) {
            script_wait = n;
            return;
        }
    }
}

/* --- shots at the player ---------------------------------------------------- */

static void shoot_as(uint8_t type, uint8_t x, uint8_t h, uint8_t z)
{
    thing_t *n = make(type, x, h, z);
    uint8_t away = z < 13 ? 13 : z, to;

    if (!n)
        return;
    tone_shot = 12;
    n->z = away;
    n->state = away;
    n->timer = away >> 1;
    n->mate = away >> 1;
    n->flags = type == T_SHOT_2 ? 0 : F_HARD;
    to = player_x * 4 + 6;
    if (to < x) {
        n->flags |= F_BACK;
        n->rate = x - to;
    } else
        n->rate = to - x;
    to = 16 - (player_row >> 2);
    if (to < h) {
        n->flags |= F_UP;
        n->dh = h - to;
    } else
        n->dh = to - h;
}

static void shoot(void)
{
    shoot_as(T_SHOT, t->x, t->h, t->z);
}

/* In the first four stages only half of these come. */
static void shoot_maybe(void)
{
    uint8_t skip = random_seed[0] & 0x80;

    if (stage < 5) {
        random_next();
        if (skip)
            return;
    }
    shoot();
}

static void shoot_1_in_16(void)
{
    if (!(random_next() & 15))
        shoot();
}

/* --- how each type moves ----------------------------------------------------
 *
 * Each works on t and says what comes next. */
#define GO            0                 /* it is gone */
#define SHOW          1
#define SHOW_BOSS     2                 /* it ends with the fight */
#define BURST         3
#define NOT_SEEN      4

/* Up and down between 0 and `top`, with the direction in a bit. */
static void swing_h(uint8_t *way, uint8_t bit, uint8_t low, uint8_t top)
{
    if (*way & bit) {
        if (--t->h == low)
            *way &= ~bit;
    } else if (++t->h >= top)
        *way |= bit;
}

/* From side to side between 0x30 and 0x50. */
static void swing_x(uint8_t step)
{
    if (t->state & 1) {
        t->x -= step;
        if (t->x < 0x30)
            t->state &= ~1;
    } else {
        t->x += step;
        if (t->x >= 0x50)
            t->state |= 1;
    }
}

/* With the floor: nearer, away from the middle, and sideways. */
static uint8_t on_ground(void)
{
    uint8_t n, up;
    int16_t a;

    if (floor_way) {
        n = side_steps[t->z];
        t->x += floor_way > 0 ? n : (uint8_t)-n;
        up = t->x >= MIDDLE;
        if (floor_way < 0)
            up = !up;
        if (up) {
            if (t->rate < 252)
                t->rate += 4;
            else {
                t->x = MIDDLE - 1;
                t->rate -= 6;
            }
        } else if (t->rate >= 6)
            t->rate -= 6;
        else {
            t->x = MIDDLE;
            t->rate += 4;
        }
        n = floor_x & 3;
        if (n && n != 3)
            ++t->rate;
    }
    if (!z_step)
        return SHOW;
    n = Z_STEPS[t->z];
    if (t->z < z_step)
        return GO;
    t->z -= z_step;
    if (n) {
        a = t->timer;
        do {
            a -= t->rate;
            while (a < 0) {
                if (t->x >= MIDDLE)
                    ++t->x;
                else
                    --t->x;
                a += 0x28;
            }
        } while (--n);
        t->timer = (uint8_t)a;
    }
    return SHOW;
}

static uint8_t bouncer(void)            /* 32 */
{
    if (t->state & 1)
        t->state &= ~1;
    else {
        t->state |= 1;
        if (t->state & 8) {
            if (--t->h >= 0x12)
                return GO;
            if (t->h < 4)
                t->state &= ~8;
        } else if (++t->h >= 16)
            t->state |= 8;
    }
    return on_ground();
}

static uint8_t bomber(void)             /* 36 */
{
    uint8_t climb = 0;

    switch (t->state) {
    case 9:
    case 10:
        t->x += t->state == 9 ? (uint8_t)-5 : 5;
        if (!t->z)
            return GO;
        if (--t->z == 0x16)
            shoot_maybe();
        return SHOW;
    case 1:
        t->x -= 4;
        if (t->x < 12) {
            t->state = 10;
            t->timer = 4;
        }
        return SHOW;
    case 6:
        t->x += 2;
        climb = t->x < 0x22;
        break;
    case 5:
        t->x -= 2;
        climb = t->x >= 0x62;
        break;
    default:
        t->x += 4;
        if (t->x >= 0x74) {
            t->state = 9;
            t->timer = 4;
        }
        return SHOW;
    }
    if (!climb && --t->timer)
        return SHOW;
    t->timer = 3;
    if (++t->z >= 0x17) {
        t->state = t->state == 5 ? 2 : 1;
        t->h = 13;
    }
    if (++t->h >= 16)
        t->h = 12;
    return SHOW;
}

static uint8_t trio(void)               /* 38 */
{
    if (t->z >= 0x11) {
        if (!(t->flags & F_BACK)) {
            t->flags |= F_HARD;
            --t->z;
        } else if (++t->z >= FAR)
            return GO;
        return SHOW;
    }
    if (t->state) {
        if (t->state & 1) {
            t->x -= 2;
            if (t->x < 0x20)
                t->state = 0;
        } else if (t->state & 2) {
            t->x += 2;
            if (t->x >= 0x60)
                t->state = 0;
        } else if (++t->h >= 16)
            t->state = 0;
        return SHOW;
    }
    if (--t->timer)
        return SHOW;
    if (t->flags & F_BACK)
        ++t->z;
    else if (--t->z == 5)
        t->flags |= F_BACK;
    t->timer = 10;
    if (t->z >= 15 || (t->z >= 8 && t->z < 11))
        t->flags |= F_HARD;
    else {
        t->flags &= ~F_HARD;
        if (t->z == 12 || t->z == 5)
            shoot();
    }
    return SHOW;
}

static uint8_t shot(void)               /* 3A, 74 */
{
    uint8_t steps = t->type == T_SHOT_2 ? 3 : 1, i;
    int16_t a;

    if (t->z < steps)
        return GO;
    t->z -= steps;
    a = t->mate;
    for (i = steps; i; --i)
        for (a -= t->rate; a < 0; a += t->state)
            t->x += t->flags & F_BACK ? (uint8_t)-1 : 1;
    t->mate = (uint8_t)a;
    a = t->timer;
    for (i = steps; i; --i)
        for (a -= t->dh; a < 0; a += t->state)
            t->h += t->flags & F_UP ? (uint8_t)-1 : 1;
    t->timer = (uint8_t)a;
    return SHOW;
}

/* A dragon turns round: what was first is last. */
static void rank_turn(void)
{
    t->rank = 10 - t->rank;
}

static uint8_t dragon_move(void)        /* 3C, 40 */
{
    if (!hits[0])
        return BURST;
    if (--t->timer)
        return SHOW;
    t->timer = 2;
    if (t->state & 16) {
        if (++t->z >= 0x1E) {
            t->state &= ~16;
            rank_turn();
        }
    } else {
        if (t->z)
            --t->z;
        if (t->z < 6)
            t->timer = 3;
        if (!t->z) {
            t->state |= 16;
            rank_turn();
        }
    }
    swing_x(t->z < 16 ? 2 : 1);
    swing_h(&t->state, 4, 4, 16);
    if (t->type == 0x3C && !(t->state & 16) && !((t->z - 1) & 7))
        shoot();
    return SHOW;
}

static uint8_t under_head(void)         /* 3E, 56: 4 below another */
{
    thing_t *m = things + t->mate;

    if (t->mate == NO_ONE || (t->type == 0x56 && m->type != 0x54))
        return BURST;
    t->z = m->z;
    t->x = m->x;
    t->h = m->h - 4;
    t->rank = m->rank;
    return SHOW_BOSS;
}

static uint8_t left_half(void)          /* 42 */
{
    uint8_t step;

    if (t->z < 5) {
        if (++t->h >= 0x11)
            return GO;
        if (!(random_next() & 14))
            shoot();
        return SHOW;
    }
    step = --t->z < 16 ? 2 : 1;
    t->x += t->state & 1 ? (uint8_t)-step : step;
    if (t->h >= 3)
        t->h -= 2;
    return SHOW;
}

static uint8_t right_half(void)         /* 44, 52, 68: beside another */
{
    thing_t *m = things + t->mate;

    if (t->mate == NO_ONE || !m->type)
        return GO;
    if (m->type == T_EXPLOSION)
        return BURST;
    t->z = m->z;
    t->x = m->x + (SIZES[3 * (m->z < 4 ? 0 : m->z - 4)] >> 1) - 1;
    t->h = m->h;
    return SHOW;
}

/* On a circle of the table round a middle: pairs of a number sideways, with a
 * sign in bit 7, and one for the distance. */
static void circle(const uint8_t *table, uint8_t radius, uint8_t middle)
{
    uint8_t n = table[(t->state & 15) * 2], x = middle;

    for (radius = n & 0x80 ? (uint8_t)-radius : radius, n &= 0x7F; n; --n)
        x += radius;
    t->x = x;
}

static uint8_t round_the_eye(void)      /* 48 */
{
    uint8_t r = SIZES[3 * head_z] >> 2, back;

    ++t->state;
    if (t->state >= 0xC0)
        r += r >> 1;
    back = CIRCLE_SMALL[(t->state & 15) * 2 + 1];
    t->rank = 4 - back;
    t->z = head_z + back;
    if (t->z > FAR)
        t->z = t->z & 0x80 ? 0 : FAR;
    circle(CIRCLE_SMALL, r, head_x);
    return SHOW_BOSS;
}

static uint8_t eye(void)                /* 4A */
{
    t->rank = 4;
    if (!--t->timer) {
        t->timer = 2;
        if (t->state & 0x80) {
            if (++t->z >= 0x1C)
                t->state &= 0x7F;
        } else if (--t->z < 7) {
            t->state |= 0x80;
            t->timer = 16;
        }
    }
    swing_x(1);
    head_z = t->z;
    head_x = t->x;
    if (t->z & 1) {
        shoot_1_in_16();
        return SHOW;
    }
    return SHOW_BOSS;
}

static uint8_t riser(void)              /* 4C */
{
    if (t->z >= 15) {
        t->timer = 1;
        t->z -= z_step;
        return SHOW;
    }
    if (!t->z)
        return GO;
    --t->z;
    if (t->h < 16)
        ++t->h;
    return SHOW;
}

static uint8_t squares(void)            /* 4E */
{
    uint8_t way = t->state, now = 0;

    if (++t->timer & 1)
        return SHOW;
    if (t->z >= 13)
        --t->z;
    switch (way) {
    case 2:
        if (++t->x >= 0x51)
            way = 8;
        break;
    case 4:
        if (++t->h >= 20) {
            way = 2;
            now = 1;
        }
        break;
    case 8:
        if (--t->h < 9) {
            way = 1;
            now = 1;
        }
        break;
    default:
        t->x -= 2;
        if (t->x < 0x30)
            way = 4;
    }
    if (now || !(t->rate & 1))
        t->state = way;
    if (!(t->timer & 2)) {
        ++t->x;
        if (!t->timer)
            ++t->rate;
        if (!(t->timer & 0x3F))
            shoot_maybe();
    }
    return SHOW;
}

static uint8_t rider(void)              /* 50 */
{
    uint8_t step;

    if (t->state == 0x82)
        t->x += 2;
    else if (t->state & 16) {
        if (++t->z >= FAR)
            return GO;
        if (!--t->timer)
            t->state ^= 3;
    } else if (--t->z == 4) {
        t->state |= 16;
        t->timer = 7;
    }
    step = t->z < 15 ? 4 : 2;
    if (t->state & 1)
        t->x -= step;
    else {
        t->x += step;
        if (t->x >= 0x70 && t->state == 0x82)
            t->state = 0x89;
    }
    if (t->state != 0x82) {
        if (t->state & 8) {
            if (!--t->h)
                t->state &= ~8;
        } else if (t->h < 30)
            ++t->h;
    }
    if (t->z >= 0x11 && ((t->state & 16) || t->state == 0x90))
        shoot_1_in_16();
    return SHOW;
}

static uint8_t neck(void)               /* 54, 58 */
{
    uint8_t n = hits[t->flags & F_HITS_2 ? 1 : 0], back;

    if (!n || n > 0x80)
        return BURST;
    if ((turn_wait & 3) == 3)
        --t->state;
    if (!--t->timer) {
        t->timer = 4;
        if (t->flags & F_BACK) {
            if (--t->h < 9)
                t->flags &= ~F_BACK;
        } else if (++t->h >= 16)
            t->flags |= F_BACK;
    }
    back = CIRCLE_BIG[(t->state & 15) * 2 + 1];
    t->rank = back + 2;
    t->z = head_z < back ? 0 : head_z - back;
    circle(CIRCLE_BIG, (SIZES[3 * head_z] >> 1) - 1, MIDDLE);
    if (t->type == 0x54 && heads_shoot && !--t->dh) {
        t->dh = boss & B_GONE ? 4 : 8;
        shoot();
    }
    return SHOW;
}

static uint8_t heads_lead(void)         /* 5A: not seen */
{
    t->rank = 17;
    if (turn_wait)
        --turn_wait;
    heads_shoot = 0;
    if (!--t->timer) {
        t->timer = boss & B_GONE ? 2 : 5;
        if (t->flags & F_BACK) {
            if (++t->z >= 0x1E) {
                t->flags &= ~F_BACK;
                turn_wait = 32;
            }
        } else {
            heads_shoot = 1;
            if (--t->z < 9) {
                t->flags |= F_BACK;
                turn_wait = 32;
            }
        }
    }
    head_z = t->z;
    return boss & B_FIGHT ? NOT_SEEN : GO;
}

static uint8_t hopper(void)             /* 5C */
{
    uint8_t x = t->x;

    if (t->state & 4) {
        if (++t->h >= 12)
            t->state = (t->state | 8) & ~4;
        if (t->h == 10)
            shoot();
        return SHOW;
    }
    if (t->state & 8) {
        if (--t->h < 7)
            t->state &= ~8;
        if (t->h == 10)
            shoot();
        return SHOW;
    }
    if (!(--t->timer & 1) && ++t->z >= FAR)
        return GO;
    if (!(t->state & 1)) {
        if (x == 0x58)
            return SHOW;
        ++t->x;
        if (x == 0x20)
            t->state |= 4;
        else if (x < 0x18 || (x > 0x20 && x < 0x30) || x >= 0x38)
            ++t->x;
    } else {
        if (x < 0x29)
            return SHOW;
        --t->x;
        if (x == 0x60)
            t->state |= 4;
        else if (x >= 0x68 || (x >= 0x50 && x < 0x60) || x < 0x48)
            --t->x;
    }
    return SHOW;
}

static uint8_t runner(void)             /* 5E */
{
    uint8_t x = t->x, step = 3;

    if (!(--t->timer & 1) && ++t->z >= FAR)
        return GO;
    if (!(t->state & 1)) {
        if (x == 0x5A)
            shoot();
        else if ((x >= 0x28 && x < 0x30) || (x >= 0x40 && x < 0x48) || x > 0x5A)
            step = 1;
        t->x += step;
    } else {
        if (x == 0x28)
            shoot();
        else if ((x >= 0x50 && x < 0x58) || (x >= 0x38 && x < 0x40) || x < 0x28)
            step = 1;
        t->x -= step;
    }
    return SHOW;
}

static uint8_t jumper(void)             /* 60: dh says which part of its way */
{
    t->rank = t->dh;
    uint8_t right = t->state & 1, n;

    if (t->z > 9) {
        if (!--t->timer) {
            t->timer = 1;
            t->z -= 2;
            t->x += right ? (uint8_t)-2 : 2;
        }
        return SHOW;
    }
    if (t->z == 9) {
        if (!t->dh) {
            t->dh = 1;
            t->rate = 0;
        }
        if (t->dh == 1) {
            n = JUMP[t->rate];
            if (!n)
                shoot();
            if (n == 0x80) {
                t->dh = 2;
                t->timer = 20;
                return SHOW;
            }
            t->h += n;
            t->x += right ? 4 : (uint8_t)-4;
            ++t->rate;
        } else if (!--t->timer) {
            --t->z;
            t->state |= 4;
            t->mate = random_next() & 3;
        } else
            t->x += right ? (uint8_t)-4 : 4;
        return SHOW;
    }
    if (t->z != 2)
        --t->z;
    t->x += right ? 4 : (uint8_t)-4;
    if (t->state & 4) {
        t->h += t->mate;
        if (t->h >= 16) {
            t->h = 16;
            t->state &= ~4;
        }
    } else if (t->h < t->mate) {
        t->h = 0;
        t->state |= 4;
    } else
        t->h -= t->mate;
    return SHOW;
}

static uint8_t face_move(void)          /* 62, 64 */
{
    uint8_t n, away;
    uint16_t wide;

    if (boss & B_CALL)
        return SHOW;
    if (!(--t->timer & 7)) {
        if (t->flags & F_BACK) {
            if (!t->z)
                rank_turn();
            if (!(parts_go & 1) || (parts_go & 2)) {
                parts_go &= ~1;
                if (t->type == 0x62 && t->z >= 7 && stage != 15) {
                    parts_go |= 1;
                    boss |= B_END;
                }
                if (++t->z >= 0x1D) {
                    boss &= ~B_FIGHT;
                    return GO;
                }
            }
        } else if (t->z)
            --t->z;
        else if (t->type != 0x62)
            t->flags |= F_BACK;
    }
    if (t->timer & 1)
        return SHOW;
    if (!t->z && !(t->flags & F_BACK) && !(t->state & 15) && t->type == 0x62) {
        boss |= B_CALL;
        t->flags |= F_BACK;
    }
    ++t->state;
    away = SIZES[3 * t->z];
    wide = 0;
    for (n = WAVE[t->state & 15]; n; --n)
        wide += away;
    wide >>= 2;
    if (t->state & 16)
        t->x = wide > MIDDLE - 8 ? 8 : MIDDLE - (uint8_t)wide;
    else
        t->x = wide > 0x77 - MIDDLE ? 0x77 : MIDDLE + (uint8_t)wide;
    swing_h(&t->flags, F_UP, 0, 9);
    return SHOW;
}

static uint8_t crosser(void)            /* 66 */
{
    if (t->z >= 5)
        --t->z;
    t->x -= t->z >= 15 ? 2 : t->z >= 7 ? 4 : 8;
    if (!(t->z & 1) && t->h < 16)
        ++t->h;
    if (t->x == 0x42)
        shoot();
    return SHOW;
}

/* 6A and 6C come a step in 4 passes, and shoot. */
static uint8_t comes(uint8_t mask)
{
    if (!--t->timer) {
        t->timer = 4;
        if (!--t->z)
            return 0;
        if (!(t->z & mask))
            shoot_maybe();
    }
    return 1;
}

static uint8_t wing(void)               /* 6A */
{
    uint8_t x = t->x;

    if (!comes(15))
        return GO;
    if (t->z < 11)
        t->x += t->state & 1 ? 4 : (uint8_t)-4;
    else if (t->state & 1) {
        --t->x;
        if (x >= 0x30 && x < 0x50)
            --t->x;
    } else {
        ++t->x;
        if (x < 0x38)
            ++t->x;
    }
    if (t->z >= 9)
        swing_h(&t->state, 8, 0, 16);
    return SHOW;
}

static uint8_t follower(void)           /* 6C */
{
    if (!comes(stage < 10 ? 15 : 7))
        return GO;
    if (t->z < 7) {
        if (player_x * 4 >= t->x)
            t->x += 2;
        else
            --t->x;
        return SHOW;
    }
    if (!(t->state & 8)) {
        if (++t->h >= 16)
            t->state |= 8;
        return SHOW;
    }
    if (--t->h)
        --t->h;
    if (!t->h)
        t->state &= ~8;
    return SHOW;
}

static uint8_t last_boss(void)          /* 6E, 70, 72 */
{
    ++t->timer;
    if (t->z >= 6) {
        if (t->timer & 1)
            --t->z;
    } else if (t->type == 0x6E) {
        if (!(t->timer & 15))
            shoot();
    } else if (t->type == 0x70 && !--t->state) {
        uint8_t x = random_next() & 0x7F;

        t->state = 6;
        shoot_as(T_SHOT_2, x, x & 15, FAR);
    }
    return SHOW_BOSS;
}

static uint8_t text_move(void)          /* 24 */
{
    if (t->state) {
        t->h -= 2;
        if (t->h <= text_row) {
            t->state = 0;
            text_row += 8;
        }
    } else if (!--t->timer)
        return GO;
    t->row = t->h + 8;
    return NOT_SEEN;
}

static uint8_t move(void)
{
    switch (t->type) {
    case T_TEXT:
        return text_move();
    case T_EXPLOSION:
        if (t->h > 16)
            t->h = 16;
        if (t->h)
            --t->h;
        return on_ground();
    case T_CHAIN:
        if (t->mate != NO_ONE && things[t->mate].type == T_EXPLOSION)
            return BURST;
        t->flags |= F_EVEN;
        return on_ground();
    case T_TOWER:
        t->flags |= F_EVEN;
        return on_ground();
    case 0x32:
        return bouncer();
    case 0x34:
        t->flags |= F_HARD;
        return on_ground();
    case 0x36:
        return bomber();
    case 0x38:
        return trio();
    case T_SHOT:
    case T_SHOT_2:
        return shot();
    case 0x40:
        t->flags |= F_SAFE | F_HARD;
        /* no break: it moves as the head */
    case 0x3C:
        return dragon_move();
    case 0x3E:
    case 0x56:
        return under_head();
    case 0x42:
        return left_half();
    case 0x44:
    case 0x52:
    case 0x68:
        return right_half();
    case 0x48:
        return round_the_eye();
    case 0x4A:
        return eye();
    case 0x4C:
        return riser();
    case 0x4E:
        return squares();
    case 0x50:
        return rider();
    case 0x54:
    case 0x58:
        return neck();
    case 0x5A:
        return heads_lead();
    case 0x5C:
        return hopper();
    case 0x5E:
        return runner();
    case 0x60:
        return jumper();
    case 0x62:
    case 0x64:
        return face_move();
    case 0x66:
        return crosser();
    case 0x6A:
        return wing();
    case 0x6C:
        return follower();
    case 0x6E:
    case 0x70:
    case 0x72:
        return last_boss();
    }
    return on_ground();
}

/* --- hits ------------------------------------------------------------------ */

static void burst(void)
{
    thing_t *m = things + t->mate;

    if (t->type == 0x4A)
        boss &= ~B_FIGHT;
    if ((t->type == 0x44 || t->type == 0x52 || t->type == 0x68) && t->mate != NO_ONE && m->type) {
        m->type = T_EXPLOSION;
        m->flags |= F_DEAD;
    }
    t->type = T_EXPLOSION;
    t->flags |= F_DEAD;
    points(1, 5);
    tone_hit = 7;
    t->rate = (random_next() & 0x7F) + 0x50;
}

static void was_shot(void)
{
    uint8_t n;

    if (!(t->flags & F_HARD) && !--t->hits) {
        burst();
        return;
    }
    tone_fall = 6;
    if (!(boss & B_FIGHT))
        return;
    n = t->flags & F_HITS_2 ? 1 : 0;
    if (--hits[n])
        return;
    n = hits[n ^ 1];
    if (n && n <= 0x80)
        return;                         /* the other head is still there */
    boss &= ~B_FIGHT;
    burst();
}

static void shots_test(void)
{
    uint8_t half = t->size >> 1, i, x, n;
    shot_t *s = shots;

    for (i = SHOTS; i; --i, ++s) {
        if (!s->on)
            continue;
        n = s->z * 5;
        if (n < t->z || n - t->z >= 6)
            continue;
        if ((uint8_t)(s->row - t->row + half) >= t->size)
            continue;
        x = s->x * 4;
        if (x >= t->x + half || x + half < t->x)
            continue;
        was_shot();
        return;
    }
}

static void player_test(void)
{
    uint8_t x = player_x * 4 + 12;

    if (t->z < 2 || t->z > 3 || (t->flags & F_SAFE))
        return;
    if (player_row >= t->row || (uint8_t)(t->row - player_row) > 30)
        return;
    if (x < t->x || (uint8_t)(x - t->x) >= 22)
        return;
    if (player_flags & P_RIDES) {
        points(t->type == T_CHAIN ? 9 : 1, t->type == T_CHAIN ? 5 : 4);
        t->type = T_EXPLOSION;
        t->flags |= F_DEAD;
        tone_hit = 7;
        ++bonus;
    } else if (!(player_flags & (P_FALLS | P_SAFE))) {
        player_flags |= P_FALLS;
        player_timer = 0;
        speed = 0;
    }
}

/* How far a height lifts a thing: size x height / 8, in parts that are each
 * rounded down, as the original does it. */
static uint8_t lift(uint8_t size, uint8_t h)
{
    uint8_t up = 0, part = size >> 2;

    if (h & 1)
        up = part;
    part = size >> 1;
    if (h & 2)
        up += part;
    if (h & 4)
        up += size;
    size <<= 1;
    if (h & 8)
        up += size;
    size <<= 1;
    if (h & 16)
        up += size;
    return up >> 1;
}

/* Where a thing is on the screen. Returns 0 when it is off it. */
static uint8_t project(void)
{
    uint8_t size, foot;

    if ((uint8_t)(t->x - 8) >= 0x70)
        return 0;
    if (t->z > FAR)
        return 0;
    size = SIZES[3 * t->z];
    t->size = size;
    if (t->flags & F_EVEN)
        size &= ~1;
    foot = 0x50 - ground_rows[(uint16_t)(horizon - 0x2D) * 8 + t->z];
    t->row = foot - lift(size, t->h);
    return 1;
}

/* --- the player ------------------------------------------------------------- */

static void fire(void)
{
    shot_t *s = shots;
    uint8_t i;

    tone_fire = 5;
    if (demo)
        return;
    for (i = SHOTS; i; --i, ++s)
        if (!s->on) {
            s->on = 1;
            s->x = player_x + 1 + floor_way;
            s->h = player_row + 5;
            s->z = 0;
            s->id = ++next_id;
            return;
        }
}

static void shots_move(void)
{
    shot_t *s = shots;
    uint8_t i;

    for (i = SHOTS; i; --i, ++s)
        if (s->on) {
            if (++s->z >= 7)
                s->on = 0;
            else {
                s->size = *ORIG(0x80CC + 3 * s->z);
                s->row = s->h + (s->size >> 1);
            }
        }
}

/* The player sits on the animal. */
static void ride(void)
{
    thing_t *a = things + animal;
    uint8_t row;

    player_hidden = 0;
    if (a->type != 0x62)
        return;
    row = (a->row - 14) & 0xFC;
    player_row = row > 0x3C ? 0x3C : row;
    if (a->z >= 9)
        player_hidden = 1;
    else
        player_x = (uint8_t)(a->x - 3) >> 2;
}

static void player_move(void)
{
    uint8_t k = keys;

    player_hidden = 0;
    if (player_flags & P_LEAVES) {
        k = K_DOWN;
        if (parts_go & 2)
            player_flags &= ~P_RIDES;
        else if (player_flags & P_RIDES) {
            ride();
            k = 0;
        } else if (boss & B_CALL) {
            if (player_x < 0x13)
                k = K_DOWN | K_RIGHT;
            else if (player_x > 0x13)
                k = K_DOWN | K_LEFT;
            else if (player_row >= 0x34)
                k = K_UP;
            else {
                boss &= ~B_CALL;
                player_flags |= P_RIDES;
                player_rank = 1;
                k = 0;
            }
        }
    } else if (player_flags & P_FALLS)
        k = 0;
    else if (player_flags & P_SAFE)         /* on the ground, till a hit counts */
        k = (k & ~K_UP) | K_DOWN;

    if (!(player_flags & P_FALLS)) {
        if (!(k & K_FIRE))
            player_flags &= ~P_FIRED;
        else if (!(player_flags & P_FIRED)) {
            player_flags |= P_FIRED;
            fire();
        }
        if (k & K_LEFT) {
            drift = 14;
            if (player_x >= 2)
                --player_x;
        } else if (k & K_RIGHT) {
            drift = 14;
            if (player_x < 0x1C)
                ++player_x;
        }
    }
    if (!(player_flags & P_RIDES)) {    /* with no key, back to the middle */
        if (drift > 1)
            --drift;
        else
            player_x += floor_way;
    }

    if (player_flags & P_FALLS) {
        k = ++player_timer < 8 ? K_UP : K_DOWN;
        if (player_timer >= 32) {
            player_flags = (player_flags & ~P_FALLS) | P_SAFE;
            player_timer = 0;
            k = 0;
            if (!lives)
                events |= E_OVER;
            else {
                --lives;
                t = make(T_TEXT, 12, 0x28, 0);
                if (t) {
                    t->timer = 32;
                    t->text = ORIG(0x81E8);
                }
            }
        }
    } else if (player_flags & P_SAFE) {
        if (++player_timer >= 32) {
            player_flags &= ~P_SAFE;
            speed = 2;
        }
    }

    if (k & K_DOWN) {
        if (player_row < 0x3C)
            player_row += 4;
        else {
            player_flags |= P_RUNS;
            fly_wait = 16;
        }
    } else if (!(player_flags & P_RIDES)) {
        if (player_flags & P_RUNS) {
            if (!(k & K_UP) && --fly_wait)
                return;
            player_flags &= ~P_RUNS;
            player_rank = 0x30;
        }
        if (player_row >= 8 && ((k & K_UP) || player_row >= 0x28))
            player_row -= 4;
    }
}

/* --- a pass ---------------------------------------------------------------- */

static void floor_move(void)
{
    floor_way = 0;
    if (demo) {
        if (!--demo_wait) {
            demo_at += 2;
            if (*ORIG(demo_at) == 0x80)
                demo_at = DEMO_PATH;
            demo_wait = *ORIG(demo_at + 1);
        }
        floor_way = (int8_t)*ORIG(demo_at);
    } else if (!(boss & B_FIGHT)) {
        if (player_x < 10)
            floor_way = 1;
        else if (player_x >= 0x12)
            floor_way = -1;
    }
    if (floor_way > 0) {
        if (++floor_x == 6)
            floor_x = 0;
        --back_x;
    } else if (floor_way < 0) {
        if (!floor_x--)
            floor_x = 5;
        ++back_x;
    }
    if (back_x == 0xFFFF)
        back_x = 319;
    else if (back_x == 320)
        back_x = 0;
    horizon = 0x69 - player_row;
    if (horizon > 0x59)
        horizon = 0x59;

    if (!demo && !(player_flags & (P_FALLS | P_SAFE)) && speed != speed_goal) {
        if (speed > speed_goal)
            speed = speed_goal;
        else if (!--speed_wait) {
            speed_wait = 35;
            ++speed;
        }
    }
    z_step = speed >> 1;
    if (speed & 1) {
        z_step += half;                     /* every second pass */
        half ^= 1;
    }
}

/* Moves the thing t. Returns 0 when it is gone. */
static uint8_t one_thing(void)
{
    uint8_t how = move();

    if (how == NOT_SEEN)
        return 1;
    if (how == GO)
        return 0;
    if (how == SHOW_BOSS && !(boss & B_FIGHT))
        how = BURST;                    /* the fight is over */
    if (how == BURST && !(t->flags & F_DEAD)) {
        boss |= B_GONE;
        burst();
    }
    if (!project())
        return 0;
    if (!(t->flags & F_DEAD))
        shots_test();
    if (!(t->flags & F_DEAD) && !demo)
        player_test();
    return 1;
}

/* Everything moves in the order of line_up: from the top of the screen down, as
 * it was in the last pass, and what is new after that. The player is in it too.
 * Then the order for the next pass: a stable sort, as the original's. In a fight
 * it is by rank, so that the parts of a boss keep their order. */
static void things_move(void)
{
    uint8_t i, j, k, row, one;
    uint8_t *at;

    for (i = 0; i < line_n; ) {
        k = line_up[i];
        if (k == PLAYER) {
            if (!demo)
                player_move();
            ++i;
            continue;
        }
        t = things + k;
        if (one_thing()) {
            ++i;
            continue;
        }
        t->type = T_NONE;
        --line_n;
        at = line_up + i;
        for (j = line_n - i; j; --j) {
            *at = *(at + 1);
            ++at;
        }
    }
    for (i = 0; i < line_n; ++i) {
        k = line_up[i];
        if (boss & B_FIGHT)
            row = k == PLAYER ? player_rank : things[k].rank;
        else
            row = k == PLAYER ? player_row + 16 : things[k].row;
        for (j = i; j; --j) {
            one = line_rows[j - 1];
            if (one <= row)
                break;
            line_rows[j] = one;
            line_up[j] = line_up[j - 1];
        }
        line_rows[j] = row;
        line_up[j] = k;
    }
}

void *rules_pass(void)
{
    if (tone_hit)
        --tone_hit;
    if (tone_shot)
        --tone_shot;
    if (tone_fall)
        --tone_fall;
    if (tone_fire)
        --tone_fire;
    floor_move();
    script_run();
    floor_z = (floor_z - z_step) & 7;
    shots_move();
    things_move();
    if (!(boss & B_FIGHT) || (boss & B_END))
        points(1, 9);
    return 0;
}

/* The floor alone, behind the menus. */
void *rules_floor(void)
{
    demo = 1;
    speed = 2;
    floor_move();
    floor_z = (floor_z - z_step) & 7;
    return 0;
}

void *rules_stage(void)
{
    const uint8_t *s;

    ++stage;
    s = STAGES + 6 * (stage - 1);
    ground = s[2];
    sky = s[3];
    memset(things, 0, sizeof things);
    memset(shots, 0, sizeof shots);
    line_up[0] = PLAYER;
    line_n = 1;
    player_rank = 0;
    player_x = 14;
    player_row = 0x38;
    player_flags = P_RUNS;
    player_hidden = 0;
    player_timer = 0;
    fly_wait = 8;
    drift = 1;
    floor_way = 0;
    boss = 0;
    parts_go = 0;
    bonus = 0;
    tone_shot = tone_hit = tone_fire = tone_fall = 0;
    text_row = 0x20;
    if (!demo) {
        t = make(T_TEXT, 12, 0x40, 4);  /* its number is the view's */
        t->timer = 80;
        t->mate = 1;
        t = make(T_TEXT, 12, 0x48, 4);  /* and its name */
        t->timer = 80;
        t->mate = 2;
        if (stage > 1) {
            t = make(T_TEXT, 6, 0, 0);      /* the last stage was good */
            t->timer = 80;
            t->text = ORIG(0x82EB);
        }
    }
    return 0;
}

void *rules_game(void)
{
    script = 0x6241;
    script_wait = 0x80;
    load_wait = 0;
    speed_goal = speed = 2;
    speed_wait = 35;
    stage = demo ? random_next() & 3 : *ORIG(0x6240) - 1;
    lives = 9;
    memset(score, 0, sizeof score);
    floor_x = floor_z = half = 0;
    back_x = 0;
    if (demo) {
        demo_at = DEMO_PATH;
        demo_wait = 1;
        speed = 2;
    }
    return 0;
}
