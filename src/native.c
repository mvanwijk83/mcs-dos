#include "core.h"
#include "native.h"
#pragma code(services_code)
#pragma data(services_data)

/* Never add a user-supplied length to a 16-bit address before validation. */
static unsigned char owned(unsigned int address, unsigned int size)
{
    return address >= WORKSPACE_START && address < NATIVE_LIMIT && size <= NATIVE_LIMIT - address;
}

static unsigned char terminated(unsigned int address)
{
    if (!owned(address, 1)) return 0;
    while (address < NATIVE_LIMIT)
        if (!*(char *)address++) return 1;
    return 0;
}

/* Return the number of characters, without the terminator, in X/Y.
 * Read every request field before writing, so in-place calls are safe. */
static unsigned char copy_result(unsigned int dst, unsigned int capacity, const char *text)
{
    unsigned int length = strlen(text);
    if (!owned(dst, capacity) || length >= capacity) return 1;
    memcpy((void *)dst, text, length + 1);
    NATIVE_XY = length;
    return 0;
}

/* X/Y points at { destination word, capacity byte, optional selector }.
 * GETARG adds a byte index, GETENV a pointer to a terminated name. */
static unsigned char query(unsigned char service, unsigned int address)
{
    unsigned char *request = (unsigned char *)address;
    unsigned char index, capacity;
    unsigned int dst, name;
    char *value;
    if (!owned(address, service == 5 ? 4 : service == 0x20 ? 5 : 3)) return 1;
    dst = *(unsigned int *)request;
    capacity = request[2];
    if (service == 5) {
        index = request[3];
        if (index >= argc - NATIVE_FIRST) return 2;
        value = args[index + NATIVE_FIRST];
    } else if (service == 0x20) {
        name = *(unsigned int *)(request + 3);
        if (!terminated(name)) return 1;
        if (!*(char *)name || strlen((char *)name) > 8 || strchr((char *)name, '=')) return 2;
        uppername((char *)name, io);
        value = envget(io);
        if (!value) return 2;
    } else {
        /* Use the logical suffix and canonical @partition form. Resolving
         * display labels here would perform disk I/O during an API call. */
        io[0] = 0x5c;
        subst_cwd(drive, io + 1);
        value = io;
    }
    return copy_result(dst, capacity, value);
}

/* Remove only RUN/STOP from the KERNAL queue. Ordinary typeahead must
 * survive polling. Keep the queue stable while moving its remaining bytes. */
static void poll_abort(void)
{
    unsigned char i, n;
    __asm { php
            sei }
    n = PEEK(198);
    if (n <= 10) {
        for (i = 0; i < n; ++i) {
            if (PEEK(631 + i) != CH_STOP) continue;
            for (++i; i < n; ++i) POKE(630 + i, PEEK(631 + i));
            POKE(198, n - 1);
            aborted = 1;
            if (batching) batchstop = 1;
            break;
        }
    }
    __asm { plp }
    NATIVE_X = aborted;
}

/* Bank 33 exposes the entire application at $8000 and above. */
static __noinline void native_dispatch(void)
{
    unsigned char service = NATIVE_A;
    unsigned int address = NATIVE_XY;
    NATIVE_A = 0;
    switch (service) {
    case 1: /* GETVERSION */
        NATIVE_X = atoi(VERSION);
        NATIVE_Y = atoi(strchr(VERSION, '.') + 1);
        break;
    case 2: /* GETAPI */
        NATIVE_X = 1;
        NATIVE_Y = NATIVE_MINOR;
        break;
    case 3: /* GETCMDLINE */
        NATIVE_A = copy_result(address, NATIVE_LIMIT - address, NATIVE_TAIL);
        break;
    case 4: /* GETARGC */
        NATIVE_X = argc - NATIVE_FIRST;
        break;
    case 5: /* GETARG */
    case 0x20: /* GETENV */
    case 0x24: /* GETCWD */
        NATIVE_A = query(service, address);
        break;
    case 6: /* GETMEM */
        NATIVE_XY = NATIVE_LIMIT;
        break;
    case 7: /* ABORTCHECK */
        poll_abort();
        break;
    case 0x10: /* PUTCHAR */
        outc(NATIVE_X);
        break;
    case 0x11: /* WRITE */
    case 0x14: /* CONWRITE */
        if (!terminated(address)) NATIVE_A = 1;
        else if (service == 0x14) consoleout((char *)address);
        else outs((char *)address);
        break;
    case 0x12: { /* WRITEBUF: two little-endian words, source and count */
        unsigned int count;
        if (!owned(address, 4)) {
            NATIVE_A = 1;
            break;
        }
        count = *(unsigned int *)(address + 2);
        address = *(unsigned int *)address;
        if (!owned(address, count)) NATIVE_A = 1;
        else while (count--) outc(*(unsigned char *)address++);
        break;
    }
    case 0x13: /* NEWLINE */
        newline();
        break;
    case 0x15: /* ISREDIRECTED */
        NATIVE_X = redirected;
        break;
    case 0x23: /* GETDRIVE */
        NATIVE_X = drive;
        NATIVE_Y = dosdrives();
        break;
    case 0x40: case 0x41: case 0x42: case 0x43:
    case 0x44: case 0x45: case 0x46: case 0x47:
        NATIVE_A = native_files(service);
        break;
    default:
        NATIVE_A = 0xff;
    }
    if (service >= 0x10 && service <= 0x13 && !NATIVE_A && redirected && outputfailed)
        NATIVE_A = 3;
}
/* Keep the original shell ZP snapshot intact across repeated API calls.
 * The application sees no ROML or ROMH. Only the resident bridge changes
 * mappings. EXIT abandons all application frames, including its API JSR. */
#pragma code(code)
#pragma optimize(push)
#pragma optimize(noasm)
__noinline void native_enter(unsigned int limit)
{
    NATIVE_LIMIT = limit;
    bank_leave(BANK_NONE);
    __asm {
        php
        tsx
        stx workspace+146
        lda #<service
        sta workspace+144
        lda #>service
        sta workspace+145
        ldx #2
    save_native_zp:
        lda 0,x
        sta workspace,x
        inx
        cpx #0x90
        bne save_native_zp
        ldx workspace
        ldy workspace+1
        lda #0
        jsr 0x8000
        jmp finish
    service:
        cmp #0
        bne dispatch
        txa
        ldx workspace+146
        txs
        jmp finish
    dispatch:
        cld
        sta workspace+147
        stx workspace+148
        sty workspace+149
        ldx #2
    save_app:
        lda 0,x
        sta workspace+160,x
        lda workspace,x
        sta 0,x
        inx
        cpx #0x90
        bne save_app
        lda #BANK_SERVICES
        jsr bank_leave
        jsr native_dispatch
        lda #BANK_NONE
        jsr bank_leave
        ldx #2
    restore_app:
        lda workspace+160,x
        sta 0,x
        inx
        cpx #0x90
        bne restore_app
        ldx workspace+148
        ldy workspace+149
        lda workspace+147
        cmp #1
        rts
    finish:
        sta errorlevel
        ldx #2
    restore_native_zp:
        lda workspace,x
        sta 0,x
        inx
        cpx #0x90
        bne restore_native_zp
        plp
    }
    bank_leave(BANK_FILEUTIL);
}
#pragma optimize(pop)
#pragma data(data)
