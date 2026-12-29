/* The state that the rules, the picture and the tests share: game.h. It is in
 * main memory, because code in every bank reads it. */
#include <stdint.h>

#include "game/game.h"

thing_t things[THINGS];
shot_t shots[SHOTS];
uint8_t player_x, player_row, player_flags, player_timer, player_hidden;
uint8_t keys, stage, lives, score[10], speed, horizon, floor_z, floor_x;
int8_t floor_way;
uint16_t back_x;
uint8_t sky, ground, boss, hits[2], bonus, demo, events, master_n;
uint8_t tone_shot, tone_hit, tone_fire, tone_fall;
uint8_t random_seed[4];
uint8_t ground_rows[12 * 32];
uint8_t side_steps[32];
uint8_t size_tiles[33];
uint8_t slot_thing[4];
uint8_t controls;
uint8_t view_half, view_sprites;
uint8_t sky_colours[16];
uint8_t key_rows[12];
