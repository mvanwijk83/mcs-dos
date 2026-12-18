#include "resident.h"
#pragma section(startup, 0)
#pragma region(startup, DOSBASE, DOSCODE, , , {startup})
#pragma region(main, DOSCODE, DOSRESEND, , , {code, data, bss, heap, stack})
#pragma stacksize(DOSFRAMES)
#pragma heapsize(0)
unsigned char dosevent, dosid, doscommand;
__asm startup {
    sta dosevent
    stx dosid
    sty doscommand
    lda #<DOSSTACKLO
    sta $23
    lda #<DOSSTACKHI
    sta $24
    /* Oscar64 returns an unsigned char in A, the resident ABI result. */
    jmp resident
}
#pragma startup(startup)
