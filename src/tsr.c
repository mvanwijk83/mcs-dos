/* Cooperative residents. This bank executes at $a000 with user RAM visible.
 * A resident reuses the allocation state byte for its nonzero instance ID. */
#include "core.h"
#include "native.h"
#include "native-state.h"
#pragma code(memory_code)
#pragma data(memory_data)

__noinline void bank_memcmd(void);
__noinline MemoryBlock *bank_memory_alloc(Word size, const char *name, Byte kind);
__noinline void bank_memory_release(MemoryBlock *block);

#include "resident-layout.h"

static Resident *metadata(MemoryBlock *block)
{
    return (Resident *)((Byte *)block - sizeof(Resident));
}

static MemoryBlock *instance(Byte id)
{
    MemoryBlock *b;
    for (b=memory_blocks; b; b=b->next)
        if (b->kind==MEMORY_RESIDENT && b->state==id) return b;
    return 0;
}

static Byte inside(Word address, Word length)
{
    return address>=WORKSPACE_START && address<NATIVE_LIMIT && length<=NATIVE_LIMIT-address;
}

/* Ordinary events are leaf callbacks. Save Oscar64's register file in
 * transient I/O scratch, independent of both native ZP snapshots. */
#pragma optimize(push)
#pragma optimize(noasm)
static __noinline Byte invoke(MemoryBlock *b, Byte event, Byte command)
{
    *(Word *)(workspace+154) = metadata(b)->entry;
    workspace[159] = b->state;
    return __asm {
        lda workspace+144
        pha
        lda workspace+145
        pha
        lda #<busy
        sta workspace+144
        lda #>busy
        sta workspace+145
        lda 0x0286
        pha
        ldx #2
    save:
        lda 0,x
        sta io,x
        inx
        cpx #0x90
        bne save
        ldy command
        lda event
        ldx workspace+159
        jsr jump
        cld
        sta workspace+159
        pla
        sta 0x0286
        pla
        sta workspace+145
        pla
        sta workspace+144
        ldx #2
    restore:
        lda io,x
        sta 0,x
        inx
        cpx #0x90
        bne restore
        jmp done
    busy:
        lda #8
        sec
        rts
    jump:
        jmp (0xc39a)
    done:
        lda workspace+159
        sta accu
    };
}
#pragma optimize(pop)

/* RDTIM snapshots the three jiffy bytes atomically. Only timer subscribers
 * pay for the extra timestamp, directly before their resident metadata.
 * Their descriptor's bytes field holds the requested interval instead. */
#ifndef TSR_TICKS
static unsigned long tsr_ticks(void)
{
    return __asm {
        jsr 0xffde
        sta accu
        stx accu+1
        sty accu+2
        lda #0
        sta accu+3
    };
}
#define TSR_TICKS() tsr_ticks()
#endif
#define STAMP(m) (((unsigned long *)(m))[-1])
#define IDLE_TICKS 6
static Byte idle_tick;

static void refresh_events(void)
{
    MemoryBlock *b;
    if (view_owner && !instance(view_owner)) bank_viewport(VIEW_RELEASE);
    resident_events=0;
    for (b=memory_blocks;b;b=b->next)
        if (b->kind==MEMORY_RESIDENT) resident_events |= metadata(b)->events;
}

/* Only these three events have a spare return byte. KEY and MESSAGE
 * results, including $40, retain their original meaning. */
static void request_io(MemoryBlock *b, Byte result)
{
    if (result==TSR_FILEIO && (metadata(b)->events & TSR_FILEIO)) {
        metadata(b)->events |= TSR_PENDING;
        resident_events |= TSR_PENDING;
    }
}

/* FILEIO borrows the foreground frame only at an empty prompt. Keep
 * both ZP snapshots away from io[], which is live during file transfers. */
__noinline void resident_restore_paths(void);
__noinline void resident_delete(void);
__noinline void resident_system_query(void);
#define FILE_ACTIVE (*(volatile Byte *)(workspace+153))
static __noinline void resident_dispatch(void)
{
    Byte op=NATIVE_A;
    /* The file bank validates both request and payload against the
     * relocated limits. Keep console diagnostics ($47) and internal
     * selectors out of the callback. */
    if ((op<0x20 || op>0x22) && op!=0x2c && (op<0x40 || op>0x46) && op!=0x48 && op!=0x49 && op!=0x4d && op!=0x55) {
        NATIVE_A=BUSY;
        NATIVE_XY=0;
        return;
    }
    if (!FILE_ACTIVE) {
        memset(FS,0,sizeof(FileState));
        FS->resident=1;
        FILE_ACTIVE=1;
    }
    if (op<=0x2c) resident_system_query();
    else if (op==0x4d) resident_delete();
    else NATIVE_A=native_files(op);
}

#pragma optimize(push)
#pragma optimize(noasm)
static __noinline void file_callback(void)
{
    __asm {
        php
        lda workspace+144
        pha
        lda workspace+145
        pha
        lda 0x0286
        pha
        lda #<gate
        sta workspace+144
        lda #>gate
        sta workspace+145
        ldx #2
    save:
        lda 0,x
        sta workspace,x
        inx
        cpx #0x90
        bne save
        lda #64
        ldx workspace+159
        ldy #0
        jsr jump
        cld
        ldx #2
    restore:
        lda workspace,x
        sta 0,x
        inx
        cpx #0x90
        bne restore
        pla
        sta 0x0286
        pla
        sta workspace+145
        pla
        sta workspace+144
        plp
        jmp done
    jump:
        jmp (0xc39a)
    gate:
        cld
        sta workspace+147
        stx workspace+148
        sty workspace+149
        ldx #2
    suspend:
        lda 0,x
        sta workspace+160,x
        lda workspace,x
        sta 0,x
        inx
        cpx #0x90
        bne suspend
        jsr resident_dispatch
        ldx #2
    resume:
        lda workspace+160,x
        sta 0,x
        inx
        cpx #0x90
        bne resume
        ldx workspace+148
        ldy workspace+149
        lda workspace+147
        cmp #1
        rts
    done:
        nop
    }
}
#pragma optimize(pop)

static void run_io(MemoryBlock *b)
{
    Resident *m=metadata(b);
    Byte status=errorlevel, quiet=optionalheader, previous=previous_status;
    NATIVE_BASE=memory_start(b);
    NATIVE_LIMIT=(Word)m-((m->events & TSR_TIMER) ? 4 : 0);
    *(Word *)(workspace+154)=m->entry;
    workspace[159]=b->state;
    FILE_ACTIVE=0;
    /* ERRORLEVEL describes the prompt, even after a failed transfer. */
    previous_status=status;
    file_callback();
    previous_status=previous;
    if (FILE_ACTIVE) {
        optionalheader=1;
        native_files(FILE_END);
        resident_restore_paths();
        optionalheader=quiet;
        errorlevel=status;
    }
}

/* Select the next pending ID in circular order. Never retain a pointer
 * between polls: an intervening command may have unloaded the instance. */
static void pending_io(void)
{
    MemoryBlock *b, *chosen=0;
    Byte distance=255;
    resident_events &= ~TSR_PENDING;
    for (b=memory_blocks;b;b=b->next) {
        if (b->kind==MEMORY_RESIDENT && (metadata(b)->events & TSR_PENDING)) {
            Byte delta=b->state-resident_last_io-1;
            if (chosen) resident_events |= TSR_PENDING;
            if (!chosen || delta<distance) {
                chosen=b;
                distance=delta;
            }
        }
    }
    if (!chosen) return;
    if (redirected || kbhit()) {
        resident_events |= TSR_PENDING;
        return;
    }
    resident_last_io=chosen->state;
    metadata(chosen)->events &= ~TSR_PENDING;
    memset(workspace+156,0,3);
    run_io(chosen);
}

/* Walk in MEM /C order. A consumed key never reaches another handler. */
static void notify(Byte event)
{
    MemoryBlock *b;
    Byte key=event==TSR_KEY ? workspace[159] : 0;
    if (event!=TSR_KEY) memset(workspace+156,0,3);
    for (b=memory_blocks;b;b=b->next)
        if (b->kind==MEMORY_RESIDENT && (metadata(b)->events & event)) {
            workspace[156]=0;
            Byte result=invoke(b,event,key);
            if (event==TSR_PROMPT) request_io(b,result);
            else if (!(key=result)) {
                request_io(b,workspace[156]);
                break;
            }
        }
    workspace[159]=key;
}

/* Called only on a quiet prompt poll, after both keyboard checks.
 * Recompute one shared wakeup delay. Coalesce missed periods after I/O. */
static void periodic(void)
{
    MemoryBlock *b;
    unsigned long elapsed, now=TSR_TICKS();
    Byte delay=255, idle=0, left;
    resident_tick=(Byte)now;
    memset(workspace+156,0,3);
    if (resident_events & TSR_IDLE) {
        Byte age=resident_tick-idle_tick;
        if (age>=IDLE_TICKS) {
            idle=TSR_IDLE;
            idle_tick=resident_tick;
            age=0;
        }
        delay=IDLE_TICKS-age;
    }
    for (b=memory_blocks;b;b=b->next) {
        Resident *m;
        if (b->kind!=MEMORY_RESIDENT) continue;
        m=metadata(b);
        if (m->events & TSR_TIMER) {
            elapsed=now-STAMP(m);
            if (now<STAMP(m)) elapsed+=5184000UL; /* KERNAL midnight */
            if (elapsed>=b->bytes) {
                STAMP(m)=now;
                elapsed=0;
                request_io(b,invoke(b,TSR_TIMER,0));
            }
            left=b->bytes-(Byte)elapsed;
            if (left<delay) delay=left;
        }
        if (m->events & idle) request_io(b,invoke(b,TSR_IDLE,0));
    }
    /* Leave room for a late poll before the low clock byte wraps. */
    resident_delay=delay>128 ? 128 : delay;
}

/* Validate everything before consuming the installer. Relocate its source
 * image in place, then memmove it up. No second payload buffer is needed. */
static Byte keep(Word address, Byte movable)
{
    Keep k;
    Word i, off, prev=0, size, base, span;
    Byte *r, *image, id, result, interval=0;
    MemoryBlock *app=memory_blocks, *b;
    Resident *m;
    if (!inside(address,sizeof(k))) return INVALID;
    memcpy(&k,(void *)address,sizeof(k));
    if (k.entry>=k.length || !inside(k.image,k.length) || k.count>k.length) return INVALID;
    if (k.events & TSR_TIMER) {
        if (!inside(address,sizeof(k)+1)) return INVALID;
        interval=*(Byte *)(address+sizeof(k));
        if (!interval) return INVALID;
    }
    span = k.count*3;
    if (span && (!inside(k.table,span) ||
        (k.table<k.image+k.length && k.image<k.table+span))) return INVALID;
    for (i=0,r=(Byte *)k.table;i<k.count;++i,r+=3) {
        off = *(Word *)r & 0x7fff;
        if (off>=k.length || (i && off<=prev)) return INVALID;
        prev=off;
    }
    size=k.length+sizeof(Resident)+(interval ? 4 : 0);
    /* The foreground owns the complete prefix. Try higher holes first. */
    b=bank_memory_alloc(size,app->name,MEMORY_RESIDENT);
    if (!b) {
        if (size>app->size-sizeof(MemoryBlock)) return FULL;
        b=app;
    }
    id=resident_id;
    do { if (!++id) ++id; } while (instance(id));
    if (movable) {
        result=resident_move(address,id);
        if (result) {
            if (b!=app) bank_memory_release(b);
            return result;
        }
    }
    base=(Word)b-size;
    image=(Byte *)k.image;
    NATIVE_KEEP=1; /* No return into the installer past this point. */
    for (i=0,r=(Byte *)k.table;i<k.count;++i,r+=3) {
        off=*(Word *)r;
        if (off & 0x8000)
            image[off & 0x7fff] += (base-0x8000U+r[2]) >> 8;
        else image[off] += (Byte)base;
    }
    memmove((void *)base,image,k.length);
    b->kind=MEMORY_RESIDENT;
    b->size=size+sizeof(MemoryBlock);
    b->bytes=k.length;
    b->state=id;
    m=metadata(b);
    memcpy(m->signature,k.signature,4);
    m->entry=base+k.entry;
    m->events=(k.events & 126) | ((k.events & TSR_INVOKE) ? TSR_LISTENER : 0);
    if (k.events & 1) {
        memset(workspace+156,0,3);
        result=invoke(b,1,0);
        if (result) {
            /* The loader still owns app and releases it after FILE_END. */
            if (movable) resident_move(0,id);
            if (b==app) b->kind=MEMORY_NATIVE;
            else bank_memory_release(b);
            return result;
        }
    }
    if (interval) {
        b->bytes=interval;
        STAMP(m)=TSR_TICKS();
    }
    resident_events |= m->events;
    resident_id=id;
    return OK;
}

/* Retire the map before its instance ID can be reused. Actual moves wait
 * until the main loop, including removal from a foreground API call. */
static void release_resident(MemoryBlock *b)
{
    if (move_floor!=MOVE_END) resident_move(0,b->state);
    bank_memory_release(b);
}

static Byte service(Byte op, Word address)
{
    Byte *p=(Byte *)address, id;
    MemoryBlock *b;
    if (op==0x30) return keep(address,0);
    if (op==0x34 || op==0x35) {
        /* KEEPVIEWPORT appends top and height after the fixed interval
         * byte. Copy both before relocation can overwrite the request. */
        Byte top, height, result;
        if (!inside(address,op==0x35?sizeof(MoveRequest):sizeof(Keep)+3)) return INVALID;
        top=p[sizeof(Keep)+1];
        height=p[sizeof(Keep)+2];
        if (op==0x35 && !height) return top ? INVALID : keep(address,1);
        if (!VALID_VIEW(top,height)) return INVALID;
        if (view_owner) return BUSY;
        result=keep(address,op==0x35);
        if (!result) {
            home_top=top;
            home_bottom=top+height-1;
            view_owner=resident_id;
        }
        return result;
    }
    if (op==0x31) {
        if (!inside(address,5)) return INVALID;
        id=p[4];
        for (b=memory_blocks;b;b=b->next) {
            if (b->kind!=MEMORY_RESIDENT) continue;
            if (id) {
                if (b->state==id) id=0;
            } else if (*(unsigned long *)metadata(b)->signature==*(unsigned long *)p) {
                NATIVE_XY=b->state;
                return OK;
            }
        }
        NATIVE_XY=0;
        return MISSING;
    }
    if (op==0x32) {
        if (address>255) return INVALID;
        b=instance((Byte)address);
        if (!b) return MISSING;
        release_resident(b);
        refresh_events();
        return OK;
    }
    if (!inside(address,5) || (p[4] && !inside(*(Word *)(p+2),p[4]))) return INVALID;
    b=instance(p[0]);
    if (!b) return MISSING;
    if (!(metadata(b)->events & 32)) return UNSUPPORTED;
    memcpy(workspace+156,p+2,3);
    NATIVE_XY=invoke(b,32,p[1]);
    return OK;
}

/* A short-lived, read-only argv message. As with KEY, visit listeners
 * in MEM /C order. A decline leaves normal command processing intact. */
static Byte deliver_command(void)
{
    MemoryBlock *b;
    char name[17];
    const char *s=args[0];
    Byte reply;
    if (!*s || strlen(s)>16 || strpbrk(s,":\\*?")) return 0;
    strcpy(name,s);
    if (strlen(s)<=12 && !strchr(s,'.')) strcat(name,".EXE");
    for (b=memory_blocks;b;b=b->next) {
        if (b->kind!=MEMORY_RESIDENT || !(metadata(b)->events & TSR_LISTENER) ||
            stricmp(b->name,name)) continue;
        *(char ***)(workspace+156)=args;
        workspace[158]=argc;
        reply=invoke(b,TSR_INVOKE,0);
        if (reply==255) continue;
        if (reply==254) {
            release_resident(b);
            refresh_events();
            reply=0;
        }
        if (reply==253) error(SYSOUT_INVALID_PARAM);
        else errorlevel=reply;
        return 1;
    }
    return 0;
}

static void unload(void)
{
    MemoryBlock *b, *next, *found=0;
    char name[17], *s;
    Word id=0;
    if (argc!=2) goto invalid;
    s=args[1];
    if (!stricmp(s,"/A")) {
        for (b=memory_blocks;b;b=next) {
            next=b->next;
            if (b->kind==MEMORY_RESIDENT) bank_memory_release(b);
        }
        move_floor=MOVE_END;
        compact_pending=0;
        return;
    }
    if (*s=='/') {
        if (toupper(s[1])!='I' || s[2]!=':') goto invalid;
        s+=3;
        while (*s) {
            if (*s<'0' || *s>'9') goto invalid;
            id=id*10+(*s++-'0');
            if (id>255) goto invalid;
        }
        if (!id) goto invalid;
        found=instance(id);
    } else {
        if (!*s || strlen(s)>16) goto invalid;
        strcpy(name,s);
        if (strlen(s)<=12) strcat(name,".EXE");
        for (b=memory_blocks;b;b=b->next)
            if (b->kind==MEMORY_RESIDENT && (!stricmp(b->name,s) || !stricmp(b->name,name))) {
                if (found) { error("Multiple residents. Specify /I:id"); return; }
                found=b;
            }
    }
    if (found) release_resident(found);
    else error("Resident not found");
    return;
invalid:
    error(SYSOUT_INVALID_PARAM);
}

__noinline void bank_resident_service(Byte operation)
{
    if (!operation) bank_memcmd();
    else if (operation==1) { unload(); refresh_events(); }
    else if (operation==TSR_INVOKE) workspace[159]=deliver_command();
    else if (operation==TSR_PERIODIC) periodic();
    else if (operation==TSR_FILEIO) pending_io();
    else if (operation==TSR_KEY || operation==TSR_PROMPT) notify(operation);
    else NATIVE_A=service(operation,NATIVE_XY);
}
