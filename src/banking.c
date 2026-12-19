#include "banking.h"
#pragma code(bank_switch)

/* The switch and all return gates execute in resident RAM. Only the mapping
 * change is atomic; KERNAL interrupts remain available to banked commands.
 *
 * Restore a ROM bank mapping from resident RAM, preserving the interrupt state.
 *
 * bank: Bank number, or BANK_NONE to hide cartridge ROM. */
/* Called from inline assembly with the bank in A, including when a
 * gate has a live result in Oscar64's zero-page accumulator. */
__noinline void bank_map(void)
{
    __asm {
        php
        sei
        sta 0x07f5
        cmp #0xff
        bne select_bank
        lda #4
        bne set_mode
    select_bank:
        sta 0xde00
        lda #7
    set_mode:
        sta 0xde02
        lda #0x36
        sta 1
        plp
    }
}

__noinline void bank_leave(unsigned char bank)
{
    __asm { lda bank; jsr bank_map }
}

/* Select a command bank and return the previous bank for the caller to restore.
 *
 * bank: Bank number to expose in the cartridge window. */
__noinline unsigned char bank_enter(unsigned char bank)
{
    unsigned char previous = BANK_CURRENT;
    bank_leave(bank);
    return previous;
}
#pragma code(code)
