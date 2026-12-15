/* The loader supplies X/Y = exclusive limit and clears BSS through minimum.
 * The SDK places fixed frames below the dynamic stack's guaranteed space. */
#pragma section(startup, 0)
#pragma region(startup, 0x8010, 0x8021, , , {startup})
#ifndef DOSCODESTART
#define DOSCODESTART 0x8021
#endif
#pragma region(main, DOSCODESTART, DOSFIXEDEND, , , {code, data, bss, heap, stack})
#pragma stacksize(DOSFRAMES)
#pragma heapsize(0)

int main(void);
__asm startup {
#ifdef DOSWORKSPACE
    /* Same 17-byte startup layout in both modes. */
    lda #<DOSSTACKLO
    sta $23
    lda #<DOSSTACKHI
    sta $24
    nop
    nop
    nop
#else
    txa
    sec
    sbc #2
    sta $23
    tya
    sbc #0
    sta $24
#endif
    jsr main
    lda accu
    rts
}
#pragma startup(startup)
