#include "mcsdos.h"

#define DOSAPI 0x09fc
#pragma optimize(push)
#pragma optimize(noasm)

unsigned int dosgetversion(void)
{
    return __asm {
        lda #1
        jsr DOSAPI
        stx accu+1
        sty accu
    };
}

unsigned int dosgetapi(void)
{
    return __asm {
        lda #2
        jsr DOSAPI
        stx accu+1
        sty accu
    };
}

unsigned int dosgetmem(void)
{
    return __asm {
        lda #6
        jsr DOSAPI
        stx accu
        sty accu+1
    };
}

unsigned char dosgetcmdline(char *buffer)
{
    return __asm {
        ldx buffer
        ldy buffer+1
        lda #3
        jsr DOSAPI
        sta accu
    };
}

unsigned char doswrite(const char *text)
{
    return __asm {
        ldx text
        ldy text+1
        lda #$11
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char dosputchar(unsigned char c)
{
    return __asm {
        ldx c
        lda #$10
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char doswritebuf(const char *text, unsigned int count)
{
    unsigned int request[2];
    request[0] = (unsigned int)text;
    request[1] = count;
    unsigned int *ptr = request;
    return __asm {
        ldx ptr
        ldy ptr+1
        lda #$12
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char dosnewline(void)
{
    return __asm {
        lda #$13
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char dosconwrite(const char *text)
{
    return __asm {
        ldx text
        ldy text+1
        lda #$14
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char dosisredirected(void)
{
    return __asm {
        lda #$15
        jsr DOSAPI
        stx accu
    };
}

__noinline unsigned char dosgetargc(void)
{
    return __asm {
        lda #4
        jsr DOSAPI
        stx accu
    };
}

__noinline unsigned char dosgetdrive(void)
{
    return __asm {
        lda #$23
        jsr DOSAPI
        stx accu
    };
}

__noinline unsigned char dosabortcheck(void)
{
    return __asm {
        lda #7
        jsr DOSAPI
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
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char dosgetarg(unsigned char index, char *buffer, unsigned char capacity)
{
    return query(5, index, buffer, capacity);
}

__noinline unsigned char dosgetenv(const char *name, char *buffer, unsigned char capacity)
{
    return query(0x20, (unsigned int)name, buffer, capacity);
}

__noinline unsigned char dosgetcwd(char *buffer, unsigned char capacity)
{
    return query(0x24, 0, buffer, capacity);
}

void dosexit(unsigned char status)
{
    __asm {
        ldx status
        lda #0
        jsr DOSAPI
    }
}
#pragma optimize(pop)
