/* A text on the tilemap, up to a 0xFF, as the original ends its texts. */
#include <stdint.h>

#include "game/game.h"

void text_at(uint8_t row, uint8_t col, const uint8_t *s, uint8_t c)
{
    uint8_t *to = TILES + ((uint16_t)row * 40 + col) * 2;

    while (*s != 0xFF) {
        *to++ = *s++;
        *to++ = c;
    }
}
