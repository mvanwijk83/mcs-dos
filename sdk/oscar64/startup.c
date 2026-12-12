/* The loader supplies X/Y = exclusive limit and clears BSS through minimum.
 * The SDK places fixed frames below the dynamic stack's guaranteed space. */
#pragma section(startup, 0)
#pragma region(startup, 0x8010, 0x8021, , , {startup})
#pragma region(main, 0x8021, MCS_FIXED_END, , , {code, data, bss, heap, stack})
#pragma stacksize(MCS_FRAMES)
#pragma heapsize(0)

int main(void);
__asm startup {
    txa
    sec
    sbc #2
    sta $23
    tya
    sbc #0
    sta $24
    jsr main
    lda accu
    rts
}
#pragma startup(startup)
