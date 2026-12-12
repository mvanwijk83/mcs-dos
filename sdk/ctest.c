/* Repeat at the prompt and inside a batch. Nonzero failures identify the
 * check that failed. The successful nested EXIT deliberately returns 73. */
#include <mcsdos.h>
#include <stdlib.h>
#include <string.h>

static char label[] = "C runtime";
static unsigned char cleared[257];
static unsigned int limit;
#define STACK_POINTER (*(volatile unsigned int *)0x23)

static __noinline unsigned char recurse(unsigned char depth, unsigned int parent)
{
    volatile unsigned char local[12];
    unsigned int sp = STACK_POINTER;
    if (sp >= parent || sp < limit - 256) return 6;
    for (unsigned char i = 0; i < 12; ++i) local[i] = depth + i;
    if (depth) {
        unsigned char result = recurse(depth - 1, sp);
        if (result) return result;
    } else {
        if ((mcs_getapi() >> 8) != 1 || mcs_getversion() != 0x0203) return 7;
        if (mcs_write("Nested calls OK\n")) return 8;
    }
    if (STACK_POINTER != sp || mcs_getmem() != limit) return 9;
    for (unsigned char i = 0; i < 12; ++i)
        if (local[i] != depth + i) return 10;
    return 0;
}

static __noinline void finish(void)
{
    mcs_exit(73);
}

int main(void)
{
    char tail[128];
    if (strcmp(label, "C runtime")) return 1;
    for (unsigned int i = 0; i < sizeof(cleared); ++i) {
        if (cleared[i]) return 2;
        cleared[i] = 0x55;
    }
    label[0] = 'X';
    limit = mcs_getmem();
    /* Exercise the compiler runtime's 32-bit helpers and conversion. */
    ultoa((unsigned long)limit * 10 / 17, tail, 10);
    if (atoi(tail) != (unsigned int)((unsigned long)limit * 10 / 17)) return 13;
    /* Oscar64 may already have reserved main's outgoing argument area. */
    if (STACK_POINTER > limit - 2 || STACK_POINTER < limit - 32) return 3;
    if (mcs_getcmdline(tail) || mcs_write((const char *)limit) != 1) return 4;
    char *a = malloc(100), *b = malloc(100);
    if (!a || !b || malloc(100)) return 5;
    strcpy(a, "C runtime passed\n");
    memset(b, 0x5a, 100);
    unsigned char result = recurse(3, limit);
    if (result) return result;
    if (strcmp(a, "C runtime passed\n") || b[99] != 0x5a) return 11;
    free(b);
    free(a);
    char *joined = malloc(210);
    if (!joined) return 12;
    strcpy(joined, "C runtime passed\n");
    mcs_write(joined);
    free(joined);
    if (!strcmp(tail, "exit")) finish();
    return 0;
}
