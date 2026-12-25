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

__noinline unsigned char doscls(void)
{
    return __asm {
        lda #$16
        jsr DOSAPI
        sta accu
    };
}

__noinline void dosgetviewport(DosViewport *view)
{
    unsigned int rows = __asm {
        lda #$17
        jsr DOSAPI
        stx accu
        sty accu+1
    };
    view->top = (unsigned char)rows;
    view->height = rows >> 8;
}

__noinline unsigned char dossetviewport(unsigned char top, unsigned char height)
{
    return __asm {
        ldx top
        ldy height
        lda #$18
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

__noinline unsigned char dosgetprogram(char *buffer, unsigned char capacity)
{
    return query(0x25, 0, buffer, capacity);
}

__noinline unsigned char dosresolvepath(const char *path, char *buffer, unsigned char capacity)
{
    return query(0x26, (unsigned int)path, buffer, capacity);
}

__noinline unsigned char dostruename(const char *path, char *buffer, unsigned char capacity)
{
    return query(0x27, (unsigned int)path, buffer, capacity);
}

void dosexit(unsigned char status)
{
    __asm {
        ldx status
        lda #0
        jsr DOSAPI
    }
}

/* Expose writes through output parameters to Oscar64's optimizer. A store
 * through an indirect pointer in inline assembly alone is invisible to it. */
static volatile unsigned int transferred;
static volatile unsigned char opened;

/* Oscar64 cannot see the gateway's indirect writes. Make the mutation
 * visible to callers so a second read can change a previously tested byte.
 * Only touch successful, nonempty output in writable application RAM. */
static __noinline void changed(void *buffer)
{
    volatile unsigned char *p = buffer;
    *p = *p;
}

static __forceinline unsigned char record(unsigned char service, void *ptr)
{
    unsigned char result = __asm {
        ldx ptr
        ldy ptr+1
        lda service
        jsr DOSAPI
        sta accu
    };
    if (!result) changed(ptr);
    return result;
}

static __forceinline unsigned char storage(unsigned char service, unsigned char drive, void *dst)
{
    unsigned char request[3];
    request[0] = drive;
    *(void **)(request+1) = dst;
    unsigned char result = record(service, request);
    if (!result) changed(dst);
    return result;
}

__noinline unsigned char dosgetdrives(unsigned char upper, unsigned long *mask)
{
    return storage(0x2b, upper, mask);
}

__noinline unsigned char dosgetdriveinfo(unsigned char drive, DosDriveInfo *info)
{
    return storage(0x28, drive, info);
}

__noinline unsigned char dosgetdiskfree(unsigned char drive, DosDiskFree *space)
{
    return storage(0x29, drive, space);
}

__noinline unsigned char dosgetcountry(DosCountry *country)
{
    return record(0x21, country);
}

__noinline unsigned char dosgetdatetime(DosDateTime *dt)
{
    return record(0x22, dt);
}

__noinline unsigned char dosgetbootdatetime(DosDateTime *dt)
{
    return record(0x2c, dt);
}

__noinline unsigned char dosfopen(const char *path, unsigned char mode, unsigned char type, unsigned char *handle)
{
    unsigned char request[4], *ptr = request;
    *(const char **)request = path;
    request[2] = mode;
    request[3] = type;
    unsigned char result = __asm {
        ldx ptr
        ldy ptr+1
        lda #$40
        jsr DOSAPI
        sta accu
        stx opened
    };
    *handle = opened;
    return result;
}

static __forceinline unsigned char fileio(unsigned char op, unsigned char handle,
    const void *data, unsigned int size, unsigned int *done)
{
    unsigned char request[5], *ptr = request;
    request[0] = handle;
    *(const void **)(request+1) = data;
    *(unsigned int *)(request+3) = size;
    unsigned char result = __asm {
        ldx ptr
        ldy ptr+1
        lda op
        jsr DOSAPI
        sta accu
        stx transferred
        sty transferred+1
    };
    *done = transferred;
    return result;
}

__noinline unsigned char dosfread(unsigned char handle, void *data, unsigned int size, unsigned int *done)
{
    unsigned char result = fileio(0x41,handle,data,size,done);
    if (*done) changed(data);
    return result;
}

__noinline unsigned char dosfwrite(unsigned char handle, const void *data, unsigned int size, unsigned int *done)
{
    return fileio(0x42,handle,data,size,done);
}

__noinline unsigned char dosfstat(const char *path, DosStat *info)
{
#ifdef DOSBASE
    /* Byte alignment keeps the relocatable frame stable at odd origins. */
    unsigned char request[4], *ptr = request;
    *(const char **)request = path;
    *(DosStat **)(request+2) = info;
#else
    unsigned int request[2], *ptr = request;
    request[0] = (unsigned int)path;
    request[1] = (unsigned int)info;
#endif
    unsigned char result = __asm {
        ldx ptr
        ldy ptr+1
        lda #$44
        jsr DOSAPI
        sta accu
    };
    if (!result) changed(info);
    return result;
}

__noinline unsigned char dosfclose(unsigned char handle)
{
    return __asm {
        ldx handle
        lda #$43
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char dosfabort(unsigned char handle)
{
    return __asm {
        ldx handle
        lda #$45
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char dosgetfileerror(DosError *info)
{
    return __asm {
        ldx info
        ldy info+1
        lda #$46
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char dosprintfileerror(void)
{
    return __asm {
        lda #$47
        jsr DOSAPI
        sta accu
    };
}
__noinline unsigned char dosftell(unsigned char handle, unsigned long *offset)
{
    unsigned char request[5], *ptr = request;
    request[0] = handle;
    unsigned char result = __asm {
        ldx ptr
        ldy ptr+1
        lda #$48
        jsr DOSAPI
        sta accu
    };
    if (!result) *offset = *(volatile unsigned long *)(request+1);
    return result;
}

__noinline unsigned char dosfseek(unsigned char handle, unsigned long offset)
{
    unsigned char request[5], *ptr = request;
    request[0] = handle;
    *(unsigned long *)(request+1) = offset;
    return __asm {
        ldx ptr
        ldy ptr+1
        lda #$49
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char dosfindfirst(const char *pattern, DosFind *entry)
{
    unsigned int request[2], *ptr = request;
    request[0] = (unsigned int)pattern;
    request[1] = (unsigned int)entry;
    unsigned char result = __asm {
        ldx ptr
        ldy ptr+1
        lda #$4a
        jsr DOSAPI
        sta accu
    };
    if (!result) changed(entry);
    return result;
}

__noinline unsigned char dosfindnext(DosFind *entry)
{
    unsigned char result = __asm {
        ldx entry
        ldy entry+1
        lda #$4b
        jsr DOSAPI
        sta accu
    };
    if (!result) changed(entry);
    return result;
}

__noinline unsigned char dosfindclose(void)
{
    return __asm {
        lda #$4c
        jsr DOSAPI
        sta accu
    };
}
static __forceinline unsigned char change(unsigned char service, const void *ptr)
{
    return __asm {
        ldx ptr
        ldy ptr+1
        lda service
        jsr DOSAPI
        sta accu
    };
}

__noinline unsigned char doskeep(const DosKeep *request)
{
    return change(0x30,request);
}

__noinline unsigned char doskeepviewport(const DosKeepViewport *request)
{
    return change(0x34,request);
}

__noinline unsigned char doskeepmove(const DosKeepMove *request)
{
    return change(0x35,request);
}

__noinline unsigned char dosfindtsr(unsigned long signature, unsigned char previous)
{
    unsigned char request[5];
    *(unsigned long *)request=signature;
    request[4]=previous;
    unsigned char *ptr=request;
    return __asm {
        ldx ptr
        ldy ptr+1
        lda #0x31
        jsr DOSAPI
        stx accu
    };
}

__noinline unsigned char dosremovetsr(unsigned char id)
{
    return change(0x32,(void *)(unsigned int)id);
}

__noinline unsigned char doscalltsr(unsigned char id, unsigned char command,
                                   void *buffer, unsigned char length, unsigned char *reply)
{
    unsigned char request[5];
    request[0]=id;
    request[1]=command;
    *(void **)(request+2)=buffer;
    request[4]=length;
    unsigned char *ptr=request;
    return __asm {
        ldx ptr
        ldy ptr+1
        lda #0x33
        jsr DOSAPI
        bcs failed
        lda reply
        sta accu
        lda reply+1
        sta accu+1
        txa
        ldy #0
        sta (accu),y
        lda #0
    failed:
        sta accu
    };
}

__noinline unsigned char dosgeterrortext(unsigned char code, char *buffer, unsigned char capacity)
{
    unsigned char request[4];
    *(char **)request = buffer;
    request[2] = capacity;
    request[3] = code;
    unsigned char result = change(0x55,request);
    if (!result) changed(buffer);
    return result;
}

__noinline unsigned char dosreaddir(const char *path, unsigned int offset, DosFind *entries,
                                   unsigned char capacity, unsigned char flags, unsigned char *count)
{
    unsigned char request[8], *ptr = request;
    *(const char **)request = path;
    *(unsigned int *)(request+2) = offset;
    *(DosFind **)(request+4) = entries;
    request[6] = capacity;
    request[7] = flags;
    unsigned char result = __asm {
        ldx ptr
        ldy ptr+1
        lda #$54
        jsr DOSAPI
        stx opened
        sta accu
    };
    if (!result) {
        *count = opened;
        if (*count) changed(entries);
    }
    return result;
}

__noinline unsigned char dossetenv(const char *name, const char *value)
{
    const char *request[2];
    request[0] = name;
    request[1] = value;
    return change(0x2a,request);
}

__noinline unsigned char dosfdelete(const char *path)
{
    return change(0x4d,path);
}

__noinline unsigned char dosfrename(const char *path, const char *newname)
{
    const char *request[2];
    request[0] = path;
    request[1] = newname;
    return change(0x4e,request);
}

__noinline unsigned char dosmkdir(const char *path, unsigned int sectors)
{
    unsigned int request[2];
    request[0] = (unsigned int)path;
    request[1] = sectors;
    return change(0x4f,request);
}

__noinline unsigned char dosrmdir(const char *path)
{
    return change(0x50,path);
}

__noinline unsigned char dosfcopy(const char *source, const char *destination, unsigned char mode)
{
    unsigned char request[5];
    *(const char **)request = source;
    *(const char **)(request+2) = destination;
    request[4] = mode;
    return change(0x51,request);
}

__noinline unsigned char dosfsetattr(const char *path, unsigned char readonly)
{
    unsigned char request[3];
    *(const char **)request = path;
    request[2] = readonly;
    return change(0x52,request);
}

__noinline unsigned char dosfsettime(const char *path, const DosDateTime *time)
{
    unsigned char request[9];
    *(const char **)request = path;
    *(DosDateTime *)(request+2) = *time;
    return change(0x53,request);
}
#pragma optimize(pop)
