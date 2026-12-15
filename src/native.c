#include "core.h"
#include "native.h"
#include "native-state.h"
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

static unsigned char streams_active(void)
{
    return redirected || FS->slot[0].id || FS->slot[1].id;
}

#include "path-parse.h"

/* Keep this call separate. Oscar64 otherwise merges GETPROGRAM with
 * the five-byte input queries and reads a nonexistent source pointer. */
static __noinline Byte full_name(Word address, Byte dev, const char *dir, const char *leaf)
{
    Byte *request = (Byte *)address;
    if (!owned(address, 3)) return INVALID;
    strcpy(io, drivename(dev));
    strcat(io, ":\\");
    strcat(io, dir);
    if (*dir && *leaf) strcat(io, "\\");
    strcat(io, leaf);
    return copy_result(*(Word *)request, request[2], io);
}

/* Parse without bus access. Only TRUENAME applies the current mapping.
 * p1 remains the loader's selection throughout execution. */
static __noinline Byte resolve_path(Byte service, Word address)
{
    const char *text;
    Byte quiet = optionalheader, ok;
    if (!owned(address, 5)) return INVALID;
    text = *(const char **)(address + 3);
    if (!terminated((Word)text)) return INVALID;
    if (!*text || strlen(text) >= ABS_PATH_SIZE || strpbrk(text, "=,\r")) return BADPATH;
    optionalheader = 1;
    filename(text, io);
    ok = parse_path(io, &p2, 0) && !reserved_device(p2.name);
    if (ok && service == 0x27) ok = subst_resolve(&p2);
    optionalheader = quiet;
    if (!ok) return BADPATH;
    return full_name(address, p2.dev, p2.dir, p2.name);
}

/* X/Y points at { destination word, capacity byte, optional selector }.
 * GETARG adds a byte index. Named queries add a pointer to a string. */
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
        if (!*(char *)name || strlen((char *)name) > 10 || strchr((char *)name, '=')) return 2;
        uppername((char *)name, io);
        index = native_variable(streams_active());
        if (index) return index;
        value = io;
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

/* No channel or cache index survives a call. Resume by name even if
 * a file operation has replaced the entire directory buffer. */
typedef struct SearchResult {
    char name[17];
    Byte type, flags;
    Word blocks;
} SearchResult;

static Byte private_name(const char *name, const Path *stage, const char *target,
                         const char *backup)
{
    return stage->dev == p2.dev && !stricmp(stage->dir,p2.dir) &&
        (!stricmp(name,stage->name) || !stricmp(name,target) || !stricmp(name,backup));
}

static void candidate(SearchResult *best, const char *name, Byte type, Byte access, Word blocks)
{
    Byte i;
    Stream *s;
    if (type == CBM_T_DEL || strcmp(name,FS->after) <= 0 ||
        (best->name[0] && strcmp(name,best->name) >= 0) || !match(FS->search.name,name)) return;
    if (outputkind == OUTPUT_FILE && private_name(name,&outputpath,FS->target,FS->backup)) return;
    for (i=0;i<2;++i) {
        s = FS->slot+i;
        if (s->id && s->writing && private_name(name,&s->path,s->target,s->backup)) return;
    }
    strcpy(best->name,name);
    best->type = type;
    best->flags = access == CBM_A_RO;
    if (type == CBM_T_DIR || type == CBM_T_CBM) best->flags |= 8;
    best->blocks = blocks;
}

/* Keep the entry local to one iteration. In the inlined loop Oscar64
 * reused a temporary for &entry before initializing it on the first
 * call to host_next. That let the first record overwrite unrelated RAM. */
static __noinline Byte search_next(HostCursor *cursor, SearchResult *best)
{
    struct DirectoryEntry entry;
    Byte r = host_next(cursor,&entry);
    if (!r) candidate(best,entry.name,entry.type,entry.access,entry.size);
    return r;
}

static Byte scan(Word dst)
{
    HostCursor cursor;
    SearchResult best;
    Word i;
    Byte r;
    p2 = FS->search;
    strcpy(p2.name,"*");
    FS->diagnostic[1] = p2.dev;
    r = native_files(FILE_SCAN);
    if (r) return r;
    if (!statuschannel(p2.dev)) return NODEVICE;
    memset(&best,0,sizeof(best));
    if (host_device(p2.dev)) {
        if (!host_open(&p2,&cursor,6,1)) return BADPATH;
        do { r = search_next(&cursor,&best); } while (!r);
        if (r != 2) return READERR;
    } else {
        if ((!cachevalid || cachedev != p2.dev || strcmp(cachedir,p2.dir)) &&
            !location_list(p2.dev,p2.dir)) return BADPATH;
        for (i=0;i<count;++i)
            candidate(&best,directory_entries[i].name,directory_entries[i].type,
                      DIR_ACCESS(i),directory_entries[i].blocks);
    }
    if (!best.name[0]) {
        FS->searching = 0;
        return ENDSEARCH;
    }
    strcpy(FS->after,best.name);
    memcpy((void *)dst,&best,sizeof(best));
    return OK;
}

static Byte search(Byte op, Word addr)
{
    Word pattern;
    if (op == 0x4c) { FS->searching = 0; return OK; }
    if (op == 0x4a) {
        if (FS->searching) return BUSY;
        if (!owned(addr,4)) return INVALID;
        pattern = *(Word *)addr;
        addr = *(Word *)(addr+2);
        if (!terminated(pattern) || strlen((char *)pattern) >= ABS_PATH_SIZE ||
            strpbrk((char *)pattern,"=,\r")) return INVALID;
        if (!path((char *)pattern,&p2)) return BADPATH;
        if (!p2.name[0] || !owned(addr,sizeof(SearchResult))) return INVALID;
        FS->search = p2;
        FS->after[0] = 0;
    } else if (!FS->searching) return BADHANDLE;
    else if (!owned(addr,sizeof(SearchResult))) return INVALID;
    Byte result = scan(addr);
    if (op == 0x4a) FS->searching = result == OK;
    return result;
}

/* The remembered directory includes the SUBST prefix. Only the logical
 * number changes on input. Never touch p1 or the live search pattern. */
enum { VOLUME_FILES=1, VOLUME_DIRS=2, VOLUME_BLOCKS=4, VOLUME_BYTES=8,
       VOLUME_ALIAS=16, VOLUME_IMAGE=32 };
enum { SPACE_BLOCKS=1, SPACE_BYTES=2 };

static __noinline Byte free_space(Byte dev, Byte flags, Byte *result)
{
    struct DirectoryEntry entry;
    Byte r;
    Word capacity, used;
    if (flags & VOLUME_BYTES) {
        capacity = (Word)strtoul(cart_stats(0),0,10);
        if (cart_status()) return READERR;
        used = (Word)strtoul(cart_stats(1),0,10);
        if (cart_status() || used > capacity) return READERR;
        result[0] = SPACE_BYTES;
        *(unsigned long *)(result+3) = capacity - used;
    } else if (flags & VOLUME_BLOCKS) {
        /* Always read the current footer. An exchangeable disk may have
         * changed since the executable or the last directory was read. */
        cachevalid = 0;
        r = directory_open(2,dev);
        if (!r && !directory_read(2,&entry)) {
            do { r = directory_read(2,&entry); } while (!r);
        } else r = 1;
        channel_close(2);
        if (r != 2) return READERR;
        result[0] = SPACE_BLOCKS;
        *(Word *)(result+1) = entry.size;
    }
    return OK;
}

static __noinline Byte storage_info(Byte op, Word addr)
{
    Byte logical, dev, model=0, kind=6, flags=0, r, result[7];
    Word dst;
    Byte size = op == 0x28 ? 5 : 7;
    Substitution *alias;
    if (!owned(addr,3)) return INVALID;
    logical = *(Byte *)addr;
    dst = *(Word *)(addr+1);
    if (!owned(dst,size) || (logical && (logical<8 || logical>30))) return INVALID;
    if (streams_active()) return BUSY;
    alias = subst_check(logical);
    dev = alias ? alias->target : logical;
    FS->diagnostic[1] = dev;
    if (alias) flags = VOLUME_ALIAS;
    if (!dev) flags |= VOLUME_FILES | VOLUME_BYTES;
    else {
        if (!drivepresent(dev)) return NODEVICE;
        working_get(logical,p2.dir);
        if (!location_select(dev,p2.dir)) return BADPATH;
        model = location_models[location_index(dev)];
        kind = location_kind();
        if (location_root(dev,p2.dir)) {
            kind = 7; /* synthetic volume list */
            flags |= VOLUME_DIRS;
        } else {
            if (mount_active(dev)) flags |= VOLUME_IMAGE;
            if (!kind && model) kind = model == DRIVE_1571 ? 3 : 2;
            flags |= VOLUME_FILES;
            if (kind == 1 || kind == 4 || kind == FS_HOST) flags |= VOLUME_DIRS;
            if (kind && kind != FS_HOST) flags |= VOLUME_BLOCKS;
        }
    }
    if (op == 0x28) {
        result[0] = logical;
        result[1] = dev;
        result[2] = model;
        result[3] = kind;
        result[4] = flags;
    } else {
        memset(result,0,sizeof(result));
        r = free_space(dev,flags,result);
        if (r) return r;
    }
    memcpy((void *)dst,result,size);
    return OK;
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
    case 0x25: /* GETPROGRAM */
        NATIVE_A = full_name(address, p1.logical, pathdir(&p1), p1.name);
        break;
    case 0x26: /* RESOLVEPATH */
    case 0x27: /* TRUENAME */
        NATIVE_A = resolve_path(service, address);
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
    case 0x21: /* GETCOUNTRY */
        if (!owned(address, 13)) NATIVE_A = INVALID;
        else {
            memset((void *)address, 0, 7);
            strcpy((char *)address, locale_code);
            memcpy((void *)(address + 7), &locale, 6);
        }
        break;
    case 0x22: /* GETDATETIME */
        if (!owned(address, sizeof(DateTime))) NATIVE_A = INVALID;
        else if (streams_active()) NATIVE_A = BUSY;
        else {
            DateTime dt;
            if (!clock_snapshot(&dt)) NATIVE_A = 2;
            else memcpy((void *)address, &dt, sizeof(dt));
        }
        break;
    case 0x23: /* GETDRIVE */
        NATIVE_X = drive;
        NATIVE_Y = dosdrives();
        break;
    case 0x28: /* GETDRIVEINFO */
    case 0x29: /* GETDISKFREE */
        optionalheader = 1;
        memset(FS->diagnostic,0,5);
        FS->diagnostic[0] = NATIVE_A = storage_info(service,address);
        optionalheader = 0;
        break;
    case 0x4a: case 0x4b: case 0x4c:
        optionalheader = 1;
        memset(FS->diagnostic,0,5);
        NATIVE_A = FS->diagnostic[0] = search(service,address);
        optionalheader = 0;
        break;
    case 0x4d: case 0x4e: case 0x4f: case 0x50:
    case 0x51: case 0x52: case 0x53:
        NATIVE_A = service;
        native_mutate();
        break;
    case 0x40: case 0x41: case 0x42: case 0x43:
    case 0x48: case 0x49:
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
