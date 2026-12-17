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

typedef struct Resident {
    Byte signature[4];
    Word entry;
    Byte events;
} Resident;
typedef struct Keep {
    Byte signature[4];
    Word image, length, entry, table, count;
    Byte events;
} Keep;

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

/* All current events are leaf callbacks. Save Oscar64's register file in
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
    resident_events=0;
    for (b=memory_blocks;b;b=b->next)
        if (b->kind==MEMORY_RESIDENT) resident_events |= metadata(b)->events;
}

/* Walk in MEM /C order. A consumed key never reaches another handler. */
static void notify(Byte event)
{
    MemoryBlock *b;
    Byte key=event==TSR_KEY ? workspace[159] : 0;
    memset(workspace+156,0,3);
    for (b=memory_blocks;b;b=b->next)
        if (b->kind==MEMORY_RESIDENT && (metadata(b)->events & event)) {
            Byte result=invoke(b,event,key);
            if (event==TSR_KEY && !(key=result)) break;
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
                invoke(b,TSR_TIMER,0);
            }
            left=b->bytes-(Byte)elapsed;
            if (left<delay) delay=left;
        }
        if (m->events & idle) invoke(b,TSR_IDLE,0);
    }
    /* Leave room for a late poll before the low clock byte wraps. */
    resident_delay=delay>128 ? 128 : delay;
}

/* Validate everything before consuming the installer. Relocate its source
 * image in place, then memmove it up. No second payload buffer is needed. */
static Byte keep(Word address)
{
    Keep k;
    Word i, off, prev=0, size, base, span;
    Byte *r, *image, id, result, interval=0;
    MemoryBlock *app=memory_blocks, *b;
    Resident *m;
    if (!inside(address,sizeof(k))) return INVALID;
    memcpy(&k,(void *)address,sizeof(k));
    if (k.entry>=k.length || !inside(k.image,k.length) || k.count>k.length ||
        (k.events & ~0x3f)) return INVALID;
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
    m->events=k.events;
    if (k.events & 1) {
        memset(workspace+156,0,3);
        result=invoke(b,1,0);
        if (result) {
            /* The loader still owns app and releases it after FILE_END. */
            if (b==app) b->kind=MEMORY_NATIVE;
            else bank_memory_release(b);
            return result;
        }
    }
    if (interval) {
        b->bytes=interval;
        STAMP(m)=TSR_TICKS();
    }
    resident_events |= k.events;
    resident_id=id;
    return OK;
}

static Byte service(Byte op, Word address)
{
    Byte *p=(Byte *)address, id;
    MemoryBlock *b;
    if (op==0x30) return keep(address);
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
        bank_memory_release(b);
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
        if (strlen(s)<=12) strcat(name,".COM");
        for (b=memory_blocks;b;b=b->next)
            if (b->kind==MEMORY_RESIDENT && (!stricmp(b->name,s) || !stricmp(b->name,name))) {
                if (found) { error("Multiple residents. Specify /I:id"); return; }
                found=b;
            }
    }
    if (found) bank_memory_release(found);
    else error("Resident not found");
    return;
invalid:
    error(SYSOUT_INVALID_PARAM);
}

__noinline void bank_resident_service(Byte operation)
{
    if (!operation) bank_memcmd();
    else if (operation==1) { unload(); refresh_events(); }
    else if (operation==TSR_PERIODIC) periodic();
    else if (operation==TSR_KEY || operation==TSR_PROMPT) notify(operation);
    else NATIVE_A=service(operation,NATIVE_XY);
}
