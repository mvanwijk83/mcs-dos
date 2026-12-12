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

__noinline unsigned char mcs_putchar(unsigned char c)
{
    return __asm {
        ldx c
        lda #$10
        jsr MCSAPI
        sta accu
    };
}

__noinline unsigned char mcs_writebuf(const char *text, unsigned int count)
{
    unsigned int request[2];
    request[0] = (unsigned int)text;
    request[1] = count;
    unsigned int *ptr = request;
    return __asm {
        ldx ptr
        ldy ptr+1
        lda #$12
        jsr MCSAPI
        sta accu
    };
}

__noinline unsigned char mcs_newline(void)
{
    return __asm {
        lda #$13
        jsr MCSAPI
        sta accu
    };
}

__noinline unsigned char mcs_conwrite(const char *text)
{
    return __asm {
        ldx text
        ldy text+1
        lda #$14
        jsr MCSAPI
        sta accu
    };
}

__noinline unsigned char mcs_isredirected(void)
{
    return __asm {
        lda #$15
        jsr MCSAPI
        stx accu
    };
}

__noinline unsigned char mcs_getargc(void)
{
    return __asm {
        lda #4
        jsr MCSAPI
        stx accu
    };
}

__noinline unsigned char mcs_getdrive(void)
{
    return __asm {
        lda #$23
        jsr MCSAPI
        stx accu
    };
}

__noinline unsigned char mcs_abortcheck(void)
{
    return __asm {
        lda #7
        jsr MCSAPI
        stx accu
    };
}

/* Keep the request and JSR inside the linked wrapper. Oscar64 1.32.273
 * can omit a trailing shared helper from a minimal binary after tail merging. */
static __forceinline unsigned char query(unsigned char service, unsigned int selector,
                           char *buffer, unsigned char capacity)
{
    unsigned char request[5];
    *(char **)request = buffer;
    request[2] = capacity;
    *(unsigned int *)(request + 3) = selector;
    unsigned char *ptr = request;
    return __asm {
        ldx ptr
        ldy ptr+1
        lda service
        jsr MCSAPI
        sta accu
    };
}

__noinline unsigned char mcs_getarg(unsigned char index, char *buffer, unsigned char capacity)
{
    return query(5, index, buffer, capacity);
}

__noinline unsigned char mcs_getenv(const char *name, char *buffer, unsigned char capacity)
{
    return query(0x20, (unsigned int)name, buffer, capacity);
}

__noinline unsigned char mcs_getcwd(char *buffer, unsigned char capacity)
{
    return query(0x24, 0, buffer, capacity);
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
