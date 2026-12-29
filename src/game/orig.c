/* The original's memory out of its tape: docs/map.md, "From the tape to
 * memory". Runs in main memory, with MMU6 and MMU7 as windows. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "tilemap/tilemap.h"
#include "game/game.h"

#define TAPE_START   1016UL
#define TAPE_LENGTH  0xBF00U
#define TAPE_KEY     0x79
#define KEY_BACK     763            /* a byte's key is so far before it */
#define SWAP_FIRST   0x8200U
#define SWAP_LAST    0xFDFFU
#define SWAP_COUNT   0x357FU

orig_read_t orig_request = { 0, TAPE_START, TAPE_LENGTH, PAGE_ORIG, 0 };

/* n bytes at p, each XORed with TAPE_KEY and with the byte KEY_BACK before it. */
static void unscramble(uint8_t *p, uint16_t n) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)p; (void)n;
__asm
    pop hl
    pop de                      ; de = p
    pop bc                      ; bc = n
    push hl
    ld hl,-763
    add hl,de
    ex de,hl                    ; hl = p, de = the key
unscramble_next:
    ld a,(de)
    xor a,(hl)
    xor a,0x79
    ld (hl),a
    inc hl
    inc de
    dec bc
    ld a,b
    or a,c
    jr nz,unscramble_next
    ret
__endasm;
}
/*
static void unscramble(uint8_t *p, uint16_t n)
{
    do {
        *p ^= TAPE_KEY ^ *(p - KEY_BACK);
        ++p;
    } while (--n);
}
*/

/* sp_mmu_slot_map refuses slot 6, because banks run there. This does not. */
static void windows(uint8_t page6, uint8_t page7)
{
    ZXN_NEXTREGA(REG_MMU6, page6);
    ZXN_NEXTREGA(REG_MMU7, page7);
}

uint8_t orig_load(void)
{
    uint8_t old6 = sp_mmu_slot_get(6), old7 = sp_mmu_slot_get(7);
    uint8_t page, byte, *p, *q;
    uint16_t n, a, b;

    if ((uint8_t)(uint16_t)sp_far8_ptr(orig_read, &orig_request, SPO_PAGE_DISK) != SPO_OK)
        return SPO_READ;

    /* the font, code 32 on, to the end of the page before the first */
    windows(PAGE_KEY, PAGE_KEY);
    sp_font_rom_copy(SP_PTR(0xFD00 - 32 * 8));

    for (page = 0; page < 6; ++page) {
        windows(PAGE_ORIG - 1 + page, PAGE_ORIG + page);
        unscramble(SP_PTR(0xE000), page < 5 ? 0x2000 : TAPE_LENGTH - 5 * 0x2000U);
    }

    a = SWAP_FIRST;
    b = SWAP_LAST;
    for (n = SWAP_COUNT; n; --n) {
        if (n == SWAP_COUNT || !ORIG_OFS(a) || ORIG_OFS(b) == 0x1FFF)
            windows(ORIG_PAGE(a), ORIG_PAGE(b));
        p = SP_PTR(0xC000 | ORIG_OFS(a));
        q = SP_PTR(0xE000 | ORIG_OFS(b));
        byte = *p;
        *p = *q;
        *q = byte;
        ++a;
        --b;
    }

    windows(ORIG_PAGE(0xC200), ORIG_PAGE(0xFF00));
    memcpy(SP_PTR(0xFF00), SP_PTR(0xC200), 255);

    /* E000 is in the same page as FF00 */
    memcpy(side_steps, SP_PTR(0xE000), sizeof side_steps);
    p = SP_PTR(0xEB00);
    for (n = 0; n != sizeof ground_rows; ++n)
        ground_rows[n] = *p++ >> 1;

    windows(old6, old7);
    return SPO_OK;
}
