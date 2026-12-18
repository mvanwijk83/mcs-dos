/* File services are synchronous. This bank owns both open streams.
 * p1 remains the executable identity. p2 is transient path scratch. */
#include "core.h"
#include "native.h"
#pragma code(files_code)
#pragma data(files_data)
#include "overwrite-name.h"

#include "native-state.h"

static Byte valid(Word p, Word n)
{
    return p >= NATIVE_BASE && p < NATIVE_LIMIT && n <= NATIVE_LIMIT-p;
}

static const char *description(Byte code)
{
    const char *s;
    switch (code) {
    case OK: return "";
    case ENDSEARCH: s = "No more files"; break;
    case RANGE: s = "Seek past end of file"; break;
    case INVALID: s = "Invalid file request"; break;
    case BADHANDLE: s = "Invalid file handle"; break;
    case MISSING: s = SYSOUT_FILE_NOT_FOUND; break;
    case BADPATH: s = SYSOUT_PATH_NOT_FOUND; break;
    case EXISTS: s = SYSOUT_FILE_OR_DIRECTORY_EXISTS; break;
    case BADTYPE: s = SYSOUT_UNSUPPORTED_FILE_TYPE; break;
    case DENIED: s = "Access denied"; break;
    case BUSY: s = "File or device busy"; break;
    case UNSUPPORTED: s = "Operation not supported"; break;
    case NODEVICE: s = SYSOUT_DRIVE_NOT_READY; break;
    case FULL: s = "Disk full"; break;
    case READERR: s = SYSOUT_READ_FAULT_ERR; break;
    case WRITEERR: s = SYSOUT_WRITE_FAULT_ERR; break;
    default: s = "Cannot publish file";
    }
    return s;
}

/* Keep the first device failure across CLOSE, rollback and scratch. */
static Byte device_error(Byte dev, Byte fallback)
{
    Byte code = diskstatus(dev, 0);
    char *t;
    if (code < 20) return OK;
    if (!FS->diagnostic[2]) {
        FS->diagnostic[2] = code;
        if (dev && code != 255 && (t = strchr(statusbuf, ',')) &&
            (t = strchr(t+1, ','))) {
            FS->diagnostic[3] = atoi(t+1);
            if ((t = strchr(t+1, ','))) FS->diagnostic[4] = atoi(t+1);
        }
    }
    switch (code) {
    case 26: return DENIED;
    case 60: case 70: return BUSY;
    case 62: return MISSING;
    case 63: return EXISTS;
    case 64: return BADTYPE;
    case 72: return FULL;
    case 74: case 255: return NODEVICE;
    }
    return fallback;
}

static Byte same(const Path *a, const Path *b)
{
    return a->dev == b->dev && !stricmp(a->dir, b->dir);
}

static Byte protected_file(const Path *p)
{
    MemoryBlock *owner;
    BatchImage *image;
    if (!FS->resident && same(&p1,p) && !stricmp(p1.name,p->name)) return 1;
    for (owner = memory_blocks; owner; owner = owner->next) {
        if (owner->kind != MEMORY_BATCH) continue;
        image = (BatchImage *)memory_start(owner);
        if (image->refs && image->dev == p->dev &&
            !stricmp(owner->name,p->name) && !stricmp((char *)(image+1),p->dir)) return 1;
    }
    return 0;
}

/* path() resolves SUBST and caches the physical backend before reserve().
 * Never probe or select a drive to decide whether it may be switched.
 * Legacy paths start with a storage root, partitioned paths with @number. */
static Byte allow_switch(const Path *a, const Path *b)
{
    Byte model = location_models[location_index(a->dev)], n = 0;
    if ((model != DRIVE_SOFTIEC && model != DRIVE_SOFTIEC_PART) ||
        mount_active(a->dev)) return 0;
    while (a->dir[n] && a->dir[n] != 0x5c) ++n;
    return n && !strnicmp(a->dir,b->dir,n) &&
        (!b->dir[n] || b->dir[n] == 0x5c);
}

/* Do not switch a device's selected partition underneath a live channel.
 * Pin its command channel as well. Closing SA15 can close all its files. */
static Byte reserve(Path *p, Byte writing, Byte stat)
{
    Byte i, pinned = 0;
    Stream *s;
    if (outputkind == OUTPUT_FILE && same(p,&outputpath) &&
        (!stricmp(p->name,FS->target) || !stricmp(p->name,outputpath.name) ||
         !stricmp(p->name,FS->backup))) {
        if (!stat) outputfailed = 1;
        return BUSY;
    }
    for (i=0; i<2; ++i) {
        s = FS->slot+i;
        if (!s->id) continue;
        if (s->path.dev == p->dev) {
            if (!same(&s->path,p)) {
                if (!allow_switch(&s->path,p)) return BUSY;
            } else if ((writing || s->writing ||
                (!stat && location_models[location_index(p->dev)] == DRIVE_1581)) &&
                (!stricmp(p->name,s->target) ||
                !stricmp(p->name,s->path.name) || !stricmp(p->name,s->backup))) return BUSY;
        }
        if (s->path.dev) pinned |= cmddev[0] == s->path.dev ? 1 : 2;
    }
    if (outputkind == OUTPUT_FILE && p->dev == outputpath.dev &&
        (!same(p,&outputpath) || (!p->dev && writing))) return BUSY;
    if (p->dev && p->dev != cmddev[0] && p->dev != cmddev[1]) {
        if (pinned == 3) return BUSY;
        if (pinned) cmdslot = pinned & 1;
    }
    if (outputkind == OUTPUT_FILE && outputpath.dev && p->dev && p->dev != outputpath.dev &&
        pinned && !(pinned & (cmddev[0] == p->dev ? 1 : cmddev[1] == p->dev ? 2 : 0)) &&
        !(pinned & (cmddev[0] == outputpath.dev ? 1 : 2))) return BUSY;
    if (writing && protected_file(p)) return BUSY;
    return OK;
}

static char letter(Byte type)
{
    return type == CBM_T_SEQ ? 's' : type == CBM_T_PRG ? 'p' : 'u';
}

static Byte start(Path *p, Byte f, Byte mode, Byte type)
{
    Byte err, failed;
    snprintf(diskcmd,sizeof(diskcmd),"0:%s,%c,%c",p->name,letter(type),
        mode == READING ? 'r' : mode == APPEND ? 'a' : 'w');
    failed = channel_open(f,p->dev,f,diskcmd);
    err = device_error(p->dev,mode ? WRITEERR : READERR);
    if (failed || err) {
        if (p->dev) channel_close(f);
        else channel_abort(f);
        return err ? err : NODEVICE;
    }
    eof[f] = 0;
    /* RTC auto-detection cycles through IEC command channels. Evicting
     * an active drive's SA15 also closes its data files on a 1541.
     * Leave the optional creation date unset while IEC is reserved. */
    if (mode && !p->dev && !FS->copycart && !(FS->slot[0].id && FS->slot[0].path.dev) &&
        !(FS->slot[1].id && FS->slot[1].path.dev) &&
        !(outputkind == OUTPUT_FILE && outputpath.dev)) cart_touch(f);
    return OK;
}

static int getbytes(Byte f, void *dst, Word n)
{
    int got;
    if (eof[f]) return 0;
    POKE(144,0);
    got = channel_read(f,dst,n);
    if (PEEK(144) & 64) eof[f] = 1;
    if (PEEK(144) & 0xbf) return -1;
    return got;
}

/* Use distinct names even for two writers in the same directory. */
static Byte spare(Path *p, const char *target, const char *avoid)
{
    if (!spare_name(p,target,avoid)) return BUSY;
    if (outputkind == OUTPUT_FILE && same(p,&outputpath) &&
        (!stricmp(p->name,FS->target) || !stricmp(p->name,FS->backup) ||
         !stricmp(p->name,outputpath.name))) return BUSY;
    return OK;
}

static Byte stage(Path *p, char *target, char *backup, Byte exists)
{
    strcpy(target,p->name);
    backup[0] = 0;
    if (!p->dev) return OK;
    if (exists) {
        if (spare(p,target,0)) return BUSY;
        strcpy(backup,p->name);
    }
    return spare(p,target,backup);
}

static Byte rename_stage(Byte dev, const char *from, const char *to)
{
    Byte f = statuschannel(dev), n;
    snprintf(diskcmd,sizeof(diskcmd),"r0:%s=%s",to,from);
    n = strlen(diskcmd);
    cachevalid = 0;
    if (!f || channel_write(f,diskcmd,n) != n) return NODEVICE;
    return device_error(dev,PUBLISH);
}

static Byte publish(Path *p, char *target, char *backup, Byte commit)
{
    Byte err = OK;
    cachevalid = 0;
    if (!location_file(p->dev,p->dir)) return BADPATH;
    if (commit) {
        if (backup[0]) err = rename_stage(p->dev,target,backup);
        if (!err) {
            err = rename_stage(p->dev,p->name,target);
            if (!err) {
                if (!backup[0]) return OK;
                strcpy(p->name,backup);
                return scratch(p) ? OK : PUBLISH;
            }
            if (backup[0] && rename_stage(p->dev,backup,target)) {
                snprintf(fmtbuf,sizeof(fmtbuf),SYSOUT_COPY_CON_RECOVER,backup,p->name);
                consoleout(fmtbuf);
                return PUBLISH;
            }
        }
    }
    if (!scratch(p) && !err) return PUBLISH;
    return err;
}

/* APPEND copies the original into the unpublished stream. Never append
 * directly to a live destination, even for one byte. */
static Byte prefix(Path *p, const char *target, Byte f, Byte type)
{
    int n;
    Byte err;
    p2 = *p;
    strcpy(p2.name,target);
    err = start(&p2,2,READING,type);
    if (err) return err;
    while ((n = getbytes(2,io,120)) > 0) {
        if (channel_write(f,io,n) != n) { err = WRITEERR; break; }
    }
    channel_close(2);
    if (n < 0) return READERR;
    return err;
}

static Byte close_file(Stream *s, Byte commit)
{
    Byte err = s->failed, dev = s->path.dev, late;
    s->id = 0;
    if (!s->writing) {
        if (s->channel) channel_close(s->channel);
        return OK;
    }
    cachevalid = 0;
    if (!dev && (!commit || err)) {
        channel_abort(s->channel);
        return commit ? err : OK;
    }
    channel_close(s->channel);
    late = device_error(dev,WRITEERR);
    if (!err || !commit) err = late;
    if (dev) {
        late = publish(&s->path,s->target,s->backup,commit && !err);
        if (!err) err = late;
    }
    return err;
}

/* A streamed host directory can expose two entries under one alias.
 * Finish enumeration before accepting a match or approving a creation. */
static int lookup(Path *p, Byte stat)
{
    HostCursor cursor;
    struct DirectoryEntry entry;
    Byte r;
    int index = -1;
    FS->softiec = FS->remainder = 0;
    if (!host_device(p->dev)) return findfile(p);
    /* Request the dated listing only for partitioned SoftIEC FSTAT.
     * SD2IEC needs its ordinary hidden-file listing for exact lookup. */
    if (!host_open(p,&cursor,6,stat && drivemodel(p->dev,0)==DRIVE_SOFTIEC_PART ? 3 : 1)) return -2;
    while (!(r = host_next(&cursor,&entry))) {
        if (stricmp(entry.name,p->name)) continue;
        if (index >= 0) { channel_close(6); return -3; }
        index = 0;
        strcpy(directory_entries[0].name,entry.name);
        directory_entries[0].blocks = entry.size;
        if (stat) memcpy(directory_entries+1,&entry.modified,7);
        directory_entries[0].type = entry.type;
        directory_locks[0] = entry.access == CBM_A_RO ? 1 : 0;
        if (!cursor.partitions && entry.type != CBM_T_DIR &&
            entry.size < (cursor.model == DRIVE_SD2IEC ? 65535U : 9999U))
            FS->remainder = entry.remainder;
    }
    if (index == 0) {
        strcpy(p->name,directory_entries[0].name);
        if (!cursor.partitions && (cursor.model == DRIVE_SOFTIEC ||
            cursor.model == DRIVE_SOFTIEC_PART)) FS->softiec = 1;
    }
    return r == 2 ? index : -2;
}

static Byte metadata(Word dst, int i)
{
    Byte *out = (Byte *)dst;
    DateTime dt;
    if (i < 0) return MISSING;
    memset(out,0,15);
    out[0] = directory_entries[i].type;
    out[1] = DIR_ACCESS(i) == CBM_A_RO;
    if (out[0] == CBM_T_DIR || out[0] == CBM_T_CBM) out[1] |= 8;
    *(Word *)(out+2) = directory_entries[i].blocks;
    if (FS->softiec && ((DateTime *)(directory_entries+1))->year) {
        memcpy(out+8,directory_entries+1,7);
        out[1] |= 4;
    }
    if (FS->remainder >= 2 && (directory_entries[i].blocks || FS->remainder == 2)) {
        unsigned long bytes = (unsigned long)directory_entries[i].blocks * 254;
        if (FS->remainder > 2) bytes -= 256 - FS->remainder;
        *(unsigned long *)(out+4) = bytes;
        out[1] |= 2;
    }
    if (FS->softiec && !(out[1] & 8) && (out[1] & 6) != 6) {
        /* host_next closed the stream and invalidated the directory cache.
         * Entry 0 holds our match. The idle tail is disjoint from the live
         * gateway, handle table, output buffer and application allocation. */
        if (softiec_metadata(&p2,p2.name,(char *)(directory_entries+1)) & 2) {
            if (!(out[1] & 2)) {
                *(unsigned long *)(out+4) = softiec_file_size;
                out[1] |= 2;
            }
            if (!(out[1] & 4) && fat_datetime((Byte *)(directory_entries+1)+512,(DateTime *)(out+8)))
                out[1] |= 4;
        }
    }
    if (!p2.dev) {
        if (cart_gettime(p2.name,&dt)) {
            out[1] |= 4;
            memcpy(out+8,CART_TEXT+32,7);
        }
        if (!CART_MAILBOX[4]) {
            out[1] |= 2;
            memcpy(out+4,CART_TEXT+20,2);
        }
    }
    return OK;
}

/* Internal calls use the two pointers and mode of the FCOPY request.
 * These selectors never pass through the public gateway. */
enum { CHECK_TARGET=0xe0, COPY_SOURCE, COPY_TARGET, COPY_FINISH, MUTATION_STATUS };
/* Use one inlined entry for FOPEN, FSTAT and both halves of FCOPY.
 * Oscar64 1.32 loses the error byte when restoring a separate frame
 * for open_file with two call sites (a rejected writer looked open). */
static __forceinline Byte open_file(Byte *request, Byte op)
{
    Byte mode, type, i, err, stat = op == 0x44;
    Word addr, dst;
    int index;
    Stream *s = 0;
    if (!valid((Word)request,4)) return INVALID;
    addr = *(Word *)request;
    dst = *(Word *)(request+2);
    if (op == COPY_TARGET) {
        addr = dst;
        mode = request[4];
        type = FS->slot[0].type;
    } else {
        mode = op == 0x40 ? request[2] : 0;
        type = op == 0x40 ? request[3] : 0;
    }
    if (stat && !valid(dst,15)) return INVALID;
    if (!valid(addr,1) || mode > APPEND) return INVALID;
    for (i=0; i<ABS_PATH_SIZE; ++i) {
        if (addr+i >= NATIVE_LIMIT) return INVALID;
        if (!*(char *)(addr+i)) break;
    }
    if (!i || i == ABS_PATH_SIZE || strpbrk((char *)addr,"*?=,\r")) return INVALID;
    if (!path((char *)addr,&p2)) return BADPATH;
    FS->diagnostic[1] = p2.dev;
    if (!p2.name[0] || reserved_device(p2.name)) return INVALID;
    err = reserve(&p2,mode,stat);
    if (err) return err;
    if (!stat) {
        for (i=0; i<2; ++i)
            if (!FS->slot[i].id) { s = FS->slot+i; break; }
        if (!s || (op==0x40 && FS->next == 255)) return BUSY;
        s->channel = i+3;
        for (i=0; i<PEEK(0x98); ++i)
            if (PEEK(0x259+i) == s->channel) return BUSY;
        if (mode && (FS->slot[0].id && FS->slot[0].writing ||
                     FS->slot[1].id && FS->slot[1].writing)) return BUSY;
    }
    if (!statuschannel(p2.dev)) return NODEVICE;
    if (mode && !mount_guard(&p2)) return DENIED;
    cachevalid = 0;
    index = lookup(&p2,stat);
    if (index == -2) return BADPATH;
    if (index == -3) return DENIED;
    if (stat) return metadata(dst,index);
    if (index >= 0) {
        if (mode == CREATE) return EXISTS;
        if (mode && DIR_ACCESS(index) == CBM_A_RO) return DENIED;
        if (type && type != directory_entries[index].type) return BADTYPE;
        type = directory_entries[index].type;
    } else {
        if (!mode) return MISSING;
        if (!type) type = CBM_T_SEQ;
    }
    if (type < CBM_T_SEQ || type > CBM_T_USR) return BADTYPE;
    if (!location_file(p2.dev,p2.dir)) return BADPATH;
    if (op == COPY_SOURCE && FS->copycart) copy_datetime(&p2, &FS->copytime);
    s->position = 0;
    s->type = type;
    s->path = p2;
    s->writing = mode ? 1 : 0;
    s->failed = s->backup[0] = 0;
    strcpy(s->target,p2.name);
    if (mode) {
        err = stage(&s->path,s->target,s->backup,index >= 0);
        if (err) return err;
        cachevalid = 0;
    }
    err = start(&s->path,s->channel,mode && p2.dev ? CREATE : mode,type);
    if (err) return err;
    if (mode == APPEND && index >= 0 && s->path.dev) {
        err = prefix(&s->path,s->target,s->channel,type);
        if (err) {
            close_file(s,0);
            return err;
        }
    }
    /* FCOPY owns both slots exclusively and never exposes their IDs. */
    NATIVE_XY = s->id = op==0x40 ? ++FS->next : s->channel;
    return OK;
}

static Byte transfer(Stream *s, Byte *request, Byte writing)
{
    Word p = *(Word *)(request+1), n = *(Word *)(request+3), done = 0;
    Byte chunk, err;
    int got;
    if (writing != s->writing) return DENIED;
    if (s->failed) return s->failed;
    if (!n) return OK;
    if (!valid(p,n)) return INVALID;
    while (done < n) {
        chunk = n-done > 120 ? 120 : n-done;
        got = writing ? channel_write(s->channel,(void *)(p+done),chunk) :
                        getbytes(s->channel,(void *)(p+done),chunk);
        if (got > 0) {
            done += got;
            if (!writing) s->position += got;
        }
        NATIVE_XY = done;
        if (got < 0 || (writing && got != chunk)) {
            err = device_error(s->path.dev,writing ? WRITEERR : READERR);
            s->failed = err ? err : writing ? WRITEERR : READERR;
            return s->failed;
        }
        if (got < chunk) break;
    }
    return OK;
}

/* Reopening an IEC reader keeps its slot, lock and public handle. */
static Byte position(Stream *s, unsigned long *offset, Byte seek)
{
    unsigned long target, left;
    int n;
    Byte f = s->channel;
    if (s->writing) return DENIED;
    if (!seek) { *offset = s->position; return OK; }
    if (s->failed) return s->failed;
    target = *offset;
    if (target == s->position) return OK;
    if (!s->path.dev) {
        CART_MAILBOX[0] = CART_SEEK;
        CART_MAILBOX[1] = f;
        *(volatile Word *)CART_TEXT = target > 65535UL ? 65535U : (Word)target;
        __asm { jsr 0x0880 }
        if (CART_MAILBOX[4]) return READERR;
        eof[f] = 0;
        s->position = *(volatile Word *)CART_TEXT;
        return s->position == target ? OK : RANGE;
    }
    if (target < s->position) {
        if (!location_file(s->path.dev,s->path.dir)) return BADPATH;
        channel_close(f);
        s->failed = start(&s->path,f,READING,s->type);
        if (s->failed) {
            s->channel = 0;
            return s->failed;
        }
        s->position = 0;
    }
    while (s->position < target) {
        left = target - s->position;
        n = getbytes(f,io,left > 120 ? 120 : (Word)left);
        if (n < 0) {
            s->failed = device_error(s->path.dev,READERR);
            if (!s->failed) s->failed = READERR;
            return s->failed;
        }
        if (!n) return RANGE;
        s->position += n;
    }
    return OK;
}

static Byte perform(Byte op, Word addr)
{
    Byte id = addr, i, err;
    Stream *s;
    NATIVE_XY = 0;
    if (op == 0x40 || op == 0x44 || op == COPY_SOURCE || op == COPY_TARGET)
        return open_file((Byte *)addr,op);
    if (op == 0x41 || op == 0x42 || op == 0x48 || op == 0x49) {
        if (!valid(addr,5)) return INVALID;
        id = *(Byte *)addr;
    }
    for (i=0; i<2; ++i) {
        s = FS->slot+i;
        if (!id || id != s->id) continue;
        FS->diagnostic[1] = s->path.dev;
        if (op == 0x43) return close_file(s,1);
        if (op == 0x45) return s->writing ? close_file(s,0) : DENIED;
        if (op == 0x48 || op == 0x49)
            return position(s,(unsigned long *)(addr+1),op == 0x49);
        err = transfer(s,(Byte *)addr,op == 0x42);
        if (err && op == 0x42 && s->writing) s->failed = err;
        return err;
    }
    return BADHANDLE;
}

static Byte begin(void)
{
    int index;
    Byte err;
    memset(FS,0,sizeof(FileState));
    if (!native_redirect) return OK;
    if (native_destination != OUTPUT_FILE)
        return output_open(native_destination,native_append) ? OK : WRITEERR;
    if (protected_file(&outputpath) || !mount_guard(&outputpath) ||
        reserved_device(outputpath.name) || strpbrk(outputpath.name,"*?=,")) {
        error(SYSOUT_INVALID_DEST);
        return DENIED;
    }
    cachevalid = 0;
    index = lookup(&outputpath,0);
    if (index == -3) { error(SYSOUT_INVALID_DEST); return DENIED; }
    if (index == -2) return BADPATH;
    if (index >= 0 && directory_entries[index].type != CBM_T_SEQ) {
        error(SYSOUT_DEST_MUST_BE_SEQ);
        return BADTYPE;
    }
    if (index >= 0 && DIR_ACCESS(index) == CBM_A_RO) {
        error(SYSOUT_FILE_IS_LOCKED);
        return DENIED;
    }
    if (!statuschannel(outputpath.dev) || !location_file(outputpath.dev,outputpath.dir)) {
        error(SYSOUT_DRIVE_NOT_READY);
        return NODEVICE;
    }
    err = stage(&outputpath,FS->target,FS->backup,index >= 0);
    if (!err && outputpath.dev && native_append && index >= 0) {
        if (!location_file(outputpath.dev,outputpath.dir)) return BADPATH;
        err = start(&outputpath,5,CREATE,CBM_T_SEQ);
        if (!err) {
            err = prefix(&outputpath,FS->target,5,CBM_T_SEQ);
            FS->copied = 1;
            channel_close(5);
            if (device_error(outputpath.dev,WRITEERR)) err = WRITEERR;
            cachevalid = 0;
            if (err) scratch(&outputpath);
        }
    }
    if (err) {
        error(SYSOUT_WRITE_FAULT_ERR);
        return err;
    }
    if (!outputpath.dev) return output_open(OUTPUT_FILE,native_append) ? OK : WRITEERR;
    /* The chosen spare must never be scratched by conventional redirection.
     * A nonempty APPEND prefix has already been copied and closed. */
    outputkind = OUTPUT_FILE;
    outputmode = FS->copied ? 'a' : 'w';
    outputused = outputstarted = outputfailed = outputcol = 0;
    return OK;
}

static void finish(void)
{
    Byte i, status = errorlevel, failed = 0, file = outputkind == OUTPUT_FILE;
    Stream *s;
    if (FS->paging==1) channel_close(6);
    FS->paging=0;
    for (i=0; i<2; ++i) {
        s = FS->slot+i;
        if (s->id) {
            if (s->writing) failed = 1;
            if (close_file(s,0)) failed = 1;
        }
    }
    if (redirected) {
        output_finish();
        if (file && outputpath.dev && (FS->copied || outputstarted || !outputfailed) &&
            publish(&outputpath,FS->target,FS->backup,!outputfailed)) {
            error(SYSOUT_WRITE_FAULT_ERR);
            failed = 1;
        }
        if (outputfailed) failed = 1;
    }
    errorlevel = status ? status : failed;
}

static __noinline Byte files_dispatch(Byte op)
{
    Byte err;
    Word addr = NATIVE_XY;
    if (op == CHECK_TARGET) {
        err = reserve(&p2,1,0);
        if (err) return err;
        if (!statuschannel(p2.dev)) return NODEVICE;
        if (!mount_guard(&p2)) return DENIED;
        cachevalid = 0;
        NATIVE_XY = lookup(&p2,0);
        return OK;
    }
    if (op == COPY_FINISH) {
        close_file(FS->slot,0);
        return FS->slot[1].id ? close_file(FS->slot+1,!addr) : OK;
    }
    if (op == MUTATION_STATUS) return device_error(FS->diagnostic[1],WRITEERR);
    if (op == FILE_SCAN) return reserve(&p2,0,1);
    if (op == FILE_BEGIN) return begin();
    if (op == FILE_END) { finish(); return OK; }
    if (op == 0x46) {
        if (!valid(addr,5)) return INVALID;
        memcpy((void *)addr,FS->diagnostic,5);
        return OK;
    }
    if (op == 0x47) {
        if (FS->diagnostic[0]) {
            consoleout(description(FS->diagnostic[0]));
            consoleline();
        }
        return OK;
    }
    if (op == 0x55) {
        Byte *req = (Byte *)addr;
        const char *s;
        Word dst;
        if (!valid(addr,4) || req[3]>RANGE) return INVALID;
        dst = *(Word *)addr;
        s = description(req[3]);
        if (!valid(dst,req[2]) || strlen(s)>=req[2]) return INVALID;
        strcpy((char *)dst,s);
        return OK;
    }
    optionalheader = 1;
    memset(FS->diagnostic,0,5);
    err = perform(op,addr);
    optionalheader = op == COPY_SOURCE || op == COPY_TARGET;
    FS->diagnostic[0] = err;
    return err;
}

#include "native-mutate.h"

#pragma code(code)
#pragma data(data)
/* Each dispatcher returns to its own bank through resident RAM. */
__noinline void native_mutate(void)
{
    bank_leave(BANK_MUTATE);
    mutate_dispatch();
    bank_leave(BANK_SERVICES);
}

__noinline void resident_delete(void)
{
    bank_leave(BANK_MUTATE);
    delete_dispatch();
    bank_leave(BANK_MEMORY);
}

__noinline Byte native_files(Byte op)
{
    Byte previous = bank_enter(BANK_FILES);
    Byte err = files_dispatch(op);
    bank_leave(previous);
    return err;
}
