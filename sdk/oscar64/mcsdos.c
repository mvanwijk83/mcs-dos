#include "mcsdos.h"

#define MCSAPI 0x09fc
#pragma optimize(push)
#pragma optimize(noasm)

unsigned int mcs_getversion(void)
{
    return __asm {
        lda #1
        jsr MCSAPI
        stx accu+1
        sty accu
    };
}

unsigned int mcs_getapi(void)
{
    return __asm {
        lda #2
        jsr MCSAPI
        stx accu+1
        sty accu
    };
}

unsigned int mcs_getmem(void)
{
    return __asm {
        lda #6
        jsr MCSAPI
        stx accu
        sty accu+1
    };
}

unsigned char mcs_getcmdline(char *buffer)
{
    return __asm {
        ldx buffer
        ldy buffer+1
        lda #3
        jsr MCSAPI
        sta accu
    };
}

unsigned char mcs_write(const char *text)
{
    return __asm {
        ldx text
        ldy text+1
        lda #$11
        jsr MCSAPI
        sta accu
    };
}

void mcs_exit(unsigned char status)
{
    __asm {
        ldx status
        lda #0
        jsr MCSAPI
    }
}
#pragma optimize(pop)
