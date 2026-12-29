/* The game: its memory, its state, and the calls between its banks. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "spooge.h"

/* --- 8K pages ---------------------------------------------------------------
 *
 * 47          the ROM's font at its end, while the original is unscrambled
 * 48 to 53    the original's memory, 0x4000 to 0xFFFF, as its own program has it
 *             The things: one page each from 96 on, so the game needs 2 MB. */
#define PAGE_L2_B       56          /* the second Layer 2 buffer, 6 pages */
#define PAGE_FLOOR      62          /* 6: rows of 512 pixels */
#define PAGE_SKY        68          /* rows of one colour */
#define PAGE_BACK       69          /* the backdrop: 9 rows of 640 */
#define PAGE_DEPTH      70          /* the rows of the floor for each horizon */
#define PAGE_THINGS     96
#define PAGE_KEY        47
#define PAGE_ORIG       48
#define ORIG_PAGE(a)    ((uint8_t)(PAGE_ORIG - 2 + ((uint16_t)(a) >> 13)))
#define ORIG_OFS(a)     ((uint16_t)(a) & 0x1FFF)

/* Main memory: orig.c. Reads the original from the tape's file, and gives it
 * the form that it has when it runs. Returns SPO_OK or SPO_READ. */
uint8_t orig_load(void);
extern orig_read_t orig_request;

/* --- the rules ---------------------------------------------------------------
 *
 * One call of rules_pass is one pass of the original, a 25th of a second. The
 * rules change this state and never the screen. docs/map.md has the numbers. */

/* The original from 0x6000 to 0x9FFF, while pages 49 and 50 are in MMU0 and
 * MMU1. The rules need that. */
#define ORIG(a)       ((const uint8_t *)((uint16_t)(a) - 0x6000U))

#define THINGS        13
#define SHOTS         8

/* Types, with the numbers that the scripts have. */
#define T_NONE        0
#define T_TEXT        0x24
#define T_EXPLOSION   0x2A
#define T_TOWER       0x2C
#define T_CHAIN       0x30
#define T_SHOT        0x3A          /* at the player */
#define T_SHOT_2      0x74          /* the same, three times as fast */

/* thing_t.flags */
#define F_DEAD        0x01          /* an explosion: shots go through it */
#define F_HARD        0x02          /* a shot does not destroy it */
#define F_EVEN        0x08          /* its size counts as an even number */
#define F_SAFE        0x10          /* the player can go through it */
#define F_HITS_2      0x20          /* its hits are hits[1], not hits[0] */
#define F_UP          0x40
#define F_BACK        0x80

typedef struct {
    uint8_t type;
    uint8_t z, x, h;                /* distance, place, height */
    uint8_t state, timer, flags;
    uint8_t dh, mate, rate, hits;   /* see rules.c */
    uint8_t row, size;              /* on the screen: the foot, and its pixels */
    uint8_t id;                     /* a new number for each new thing */
    uint8_t rank;                   /* in a fight: its place in the order of moves */
    const uint8_t *text;
} thing_t;

typedef struct {
    uint8_t on, x, z, row, h, size, id;
} shot_t;

extern thing_t things[THINGS];
extern shot_t shots[SHOTS];

/* The player: x in cells of 8 pixels, row in pairs of pixel rows. */
#define P_RUNS        0x01
#define P_FIRED       0x02
#define P_FALLS       0x04
#define P_SAFE        0x08
#define P_LEAVES      0x10          /* the program flies */
#define P_RIDES       0x20          /* the bonus stage */
extern uint8_t player_x, player_row, player_flags, player_timer;
extern uint8_t player_hidden;

#define K_LEFT        0x01
#define K_RIGHT       0x02
#define K_UP          0x04
#define K_DOWN        0x08
#define K_FIRE        0x10
#define K_PAUSE       0x20
extern uint8_t keys;
extern uint8_t controls;            /* 0 keys, 1 Kempston, 2 Sinclair */
extern uint8_t key_rows[12];        /* half row and bit: pause, fire, down, up, right, left */
uint8_t keys_read(void);            /* main.c: K_* */
void front_pass(void);              /* main.c: a pass of the floor alone, shown */

extern uint8_t stage;               /* 1 to 15 */
extern uint8_t lives;
extern uint8_t score[10];           /* digits, the units last */
extern uint8_t speed;
extern uint8_t horizon;             /* 0x2D to 0x59: rows of floor */
extern uint8_t floor_z, floor_x;    /* the phases, 0 to 7 and 0 to 5 */
extern int8_t floor_way;            /* sideways in this pass */
extern uint16_t back_x;             /* the backdrop's place, in pixels */
extern uint8_t sky, ground;         /* attributes of the original */
extern uint8_t boss;                /* B_* */
#define B_FIGHT       0x01
#define B_GONE        0x02          /* the last hit was made */
#define B_CALL        0x04          /* the animal waits for the player */
#define B_END         0x08
extern uint8_t hits[2];
extern uint8_t bonus;               /* things hit in the bonus stage */
extern uint8_t demo;

/* What a pass asks for. The caller clears it. */
#define E_STAGE       0x01          /* the stage has ended */
#define E_OVER        0x02          /* the game is over */
#define E_COLOURS     0x04          /* sky and ground are new */
extern uint8_t events;
extern uint8_t master_n;            /* a master of 0x8300 to load, or 0xFF */
extern uint8_t tone_shot, tone_hit, tone_fire, tone_fall;   /* passes to go */
extern uint8_t random_seed[4];
extern uint8_t ground_rows[12 * 32];     /* from 0xEB00: halved. orig_load fills these two */
extern uint8_t side_steps[32];           /* from 0xE000 */

/* Bank rules. */
#define RULES_BANK    16
void *rules_game(void);             /* a new game, before the first stage */
void *rules_stage(void);            /* before each stage */
void *rules_pass(void);
void *rules_floor(void);            /* the floor alone */

/* Main memory: tone.c. The two sounds of a pass. */
void tones_play(uint8_t after);

/* --- the pictures -----------------------------------------------------------
 *
 * A thing's page has it at each size as 4-bit sprite tiles: size_tiles[size] is
 * the first tile, one of them up to 16 pixels, else 2 by 2. */
#define SETUP_BANK    18
#define THING_N       43
enum {                              /* tools/shapes.py has the same order */
    P_MINE, P_MINE_OPEN, P_MUSHROOM, P_BUSH, P_TREE, P_URIAH, P_URIAH_JOINT, P_JELLY, P_ARMOUR_OPEN,
    P_ARMOUR, P_SHIP_LEFT, P_SHIP_RIGHT, P_CRAB, P_HORNED, P_HORNED_NECK, P_POD, P_BIRD_RIGHT, P_BIRD_LEFT,
    P_DRAGON_HEAD, P_DRAGON_SCALE, P_DRAGON_NECK, P_STONE_FACE, P_ROCK, P_CLOUD_A, P_CLOUD_B, P_CRYSTAL,
    P_PILLAR, P_TRUNK_A, P_TRUNK_B, P_MAMMOTH, P_ROBOT, P_EXPLOSION, P_ENEMY_SHOT,
    P_PLAYER, P_FALL = P_PLAYER + 7, P_SHADOW, P_PLAYER_SHOT
};
extern uint8_t size_tiles[33];
extern uint8_t slot_thing[4];       /* the pictures of the stage's four slots */

/* Groups of 16 colours in the sprite palette: 0 to 3 are the slots. */
#define G_EXPLOSION   4
#define G_SHOT        5
#define G_PLAYER      6
#define G_DARK        7
#define G_LIGHT       8

/* Bank setup. The first two need the interrupts off. The others stop the copper. */
void *setup_things(void);           /* once: every thing at every size */
void *setup_floor(void);            /* once: the rows of the floor and the sky */
void *setup_stage(void);            /* the four pictures, the backdrop, colours */
void *setup_colours(void);         /* sky and ground of the script */
void *setup_master(void);           /* master_n of the script: a slot changes */

/* --- the picture --------------------------------------------------------------
 *
 * Bank view. A pass of the rules has two pictures: view_half 0 is half way from
 * the last pass to this one, 1 is this one. view_draw makes the picture on the
 * hidden buffer, view_show shows it while the beam is under the playfield.
 *
 * The sky is one palette entry, SKY_INDEX, and the copper gives it another colour
 * every few lines. So stop the copper before you write to a palette. view_show
 * starts it again. */
#define SKY_INDEX     15
#define VIEW_BANK     19
extern uint8_t view_half;
extern uint8_t sky_colours[16];      /* RRRGGGBB, from the horizon up */
extern uint8_t view_sprites;        /* how many the last picture had */
void *view_start(void);             /* once: the hardware */
void *view_stage(void);             /* a new stage */
void *view_draw(void);
void *view_show(void);
void *view_panel(void);             /* the panel's texts */

/* The tilemap, 40 by 32 cells. A colour is C_*. */
#define TILES         ((uint8_t *)0x6000)
#define GLYPHS        ((uint8_t *)0x6C00)
#define C_WHITE       2
#define C_YELLOW      4
#define C_CYAN        6
#define C_RED         8
#define C_LOGO        10            /* and 12 and 14: the three rows of the logo */
#define C_LABEL       16            /* on a dark ground: texts over the game */
#define C_BOARD       18            /* the same in white */
void text_at(uint8_t row, uint8_t col, const uint8_t *s, uint8_t colour);

/* --- the screens round the game ------------------------------------------------ */
#define FRONT_BANK    22
void *front_menu(void);             /* 1: a game, 0: nobody is there */
void *front_table(void);            /* the best scores, over the attract mode */
void *front_over(void);             /* the end of a game, and the initials */

#endif
