#include "resident.h"
#pragma section(startup, 0)
#pragma region(startup, DOSBASE, DOSCODE, , , {startup})
#pragma region(main, DOSCODE, DOSRESEND, , , {code, data, bss, heap, stack})
#pragma stacksize(DOSFRAMES)
#pragma heapsize(0)
unsigned char dosevent, dosid, doscommand;
/* Let C consume the result: leaf functions may return in A while a
 * register-restoring epilogue may leave it in Oscar64's ACCU. The event
 * is dead once the callback returns, so reuse its byte for the reply. */
static __noinline void dispatch(void)
{
    dosevent=resident();
}
__asm startup {
    sta dosevent
    stx dosid
    sty doscommand
    lda #<DOSSTACKLO
    sta $23
    lda #<DOSSTACKHI
    sta $24
    jsr dispatch
    lda dosevent
    rts
}
#pragma startup(startup)
