/* Bank 38. Maps grow down from $BFFF beneath command ROM. Writes pass
 * through ROM, reads must go through the resident RAM gate. */
#include "core.h"
#include "native.h"
#include "native-state.h"
#include "resident-layout.h"
#pragma code(relocate_code)
#pragma data(relocate_data)

typedef struct MoveMap {
    Word size;
    Byte id, count;
} MoveMap;

/* The installer has already validated the static fixups. Persistent
 * pointers are sorted, disjoint two-byte slots, never static operands. */
static Byte valid_slots(const MoveRequest *q)
{
    Word i,j=0,last=0,off,bytes=2U*q->count;
    const Word *slots=(const Word *)q->pointers;
    const Byte *r=(const Byte *)q->keep.table;
    if (q->required>1) return 0;
    if (!bytes) return 1;
    if (q->pointers<WORKSPACE_START || q->pointers>=NATIVE_LIMIT ||
        bytes>NATIVE_LIMIT-q->pointers || q->keep.length<2) return 0;
    for (i=0;i<q->count;++i) {
        off=slots[i];
        if (off<last || off>=q->keep.length-1) return 0;
        last=off+2;
        while (j<q->keep.count && (*(const Word *)r & 0x7fff)<off) {
            r+=3;
            ++j;
        }
        if (j<q->keep.count && (*(const Word *)r & 0x7fff)<last) return 0;
    }
    return 1;
}

/* Stream in descending address order. Low six bits encode distance
 * from the previous patched byte (initially -1). Zero extends by 63.
 * $40 marks a split high byte with carry operand, $80 a complete word.
 * Unpublished bytes below move_floor are scratch until the final store. */
static Byte remember(const MoveRequest *q, Byte id)
{
    MoveMap map;
    const Byte *r=(const Byte *)q->keep.table, *image=(const Byte *)q->keep.image;
    Word i,off,cursor=0,gap,pos=move_floor,bytes=2U*q->count;
    Word lower=0xa000U+HIDDEN_STATE_SIZE+sizeof(map)+bytes;
    Byte tag;
    if (!valid_slots(q)) return INVALID;
    if (pos<lower) goto full;
    for (i=0;i<q->keep.count;++i,r+=3) {
        off=*(const Word *)r & 0x7fff;
        gap=off-cursor;
        while (gap>=63) {
            if (pos==lower) goto full;
            *(volatile Byte *)--pos=0;
            gap-=63;
        }
        tag=gap+1;
        cursor=off+1;
        if (r[1]&128) tag|=0x40;
        else if (i+1<q->keep.count && *(const Word *)(r+3)==(0x8000U | cursor)
                 && r[5]==image[off]) {
            tag|=0x80;
            ++cursor;
            ++i;
            r+=3;
        }
        if (pos==lower) goto full;
        *(volatile Byte *)--pos=tag;
        if (tag&0x40) {
            if (pos==lower) goto full;
            *(volatile Byte *)--pos=r[2];
        }
    }
    pos-=bytes;
    if (bytes) memcpy((void *)pos,(void *)q->pointers,bytes);
    pos-=sizeof(map);
    map.size=move_floor-pos;
    map.id=id;
    map.count=q->count;
    memcpy((void *)pos,&map,sizeof(map));
    move_floor=pos;
    return OK;
full:
    return q->required ? FULL : OK;
}

static Word locate(Byte id, MoveMap *map)
{
    Word p=move_floor;
    while (p<MOVE_END) {
        ram_read(map,(void *)p,sizeof(MoveMap));
        if (map->id==id) return p;
        p+=map->size;
    }
    return 0;
}

/* Removal can occur inside an API call. Leave the file and command
 * buffers alone and copy towards higher addresses, last chunk first. */
static void discard(Byte id)
{
    MoveMap map;
    Byte buf[32],n;
    Word p=locate(id,&map);
    if (!p) return;
    while (p>move_floor) {
        n=p-move_floor>sizeof(buf)?sizeof(buf):p-move_floor;
        p-=n;
        ram_read(buf,(void *)p,n);
        memcpy((void *)(p+map.size),buf,n);
    }
    move_floor+=map.size;
}

/* Only between commands. Fetch a short chunk at a time to bound the
 * interval with IRQs masked. A split high byte may span two chunks. */
static void repair(Word pos, const MoveMap *map, Word old, Word base, Word length)
{
    Word end=pos+map->size,delta=base-old,offset=0,slots=2U*map->count;
    Byte i,n,c,carry=0;
    Byte *p=(Byte *)base;
    pos+=sizeof(MoveMap);
    while (slots) {
        n=slots>64?64:slots;
        ram_read(io,(void *)pos,n);
        for (i=0;i<n;i+=2) {
            Word *slot=(Word *)(base+*(Word *)(io+i));
            Word relative=*slot-old;
            /* Include C's one-past pointer. NULL and external addresses
             * stay untouched. Do not retain pointers to other residents. */
            if (relative<=length) *slot=base+relative;
        }
        slots-=n;
        pos+=n;
    }
    while (end>pos) {
        n=end-pos>64?64:end-pos;
        end-=n;
        ram_read(io,(void *)end,n);
        while (n) {
            c=io[--n];
            if (carry) {
                p[offset++]+=((base+c)>>8)-((old+c)>>8);
                carry=0;
            } else if (!c) offset+=63;
            else {
                offset+=(c&63)-1;
                if (c&128) {
                    *(Word *)(p+offset)+=delta;
                    offset+=2;
                } else if (c&64) carry=1;
                else p[offset++]+=(Byte)delta;
            }
        }
    }
}

/* Reverse the chain temporarily to visit high addresses first. No table
 * of block pointers, recursion or second copy of the payload is needed.
 * A fixed block bounds its neighbours. Never move a batch or CALL frame. */
static void compact(void)
{
    MemoryBlock *b=memory_blocks,*next,*prev=NULL;
    Word limit=WORKSPACE_END,old,base,pos,length;
    MoveMap map;
    Resident *m;
    compact_pending=0;
    if (move_floor==MOVE_END) return;
    while (b) {
        next=b->next;
        b->next=prev;
        prev=b;
        b=next;
    }
    memory_blocks=NULL;
    while (prev) {
        b=prev;
        prev=b->next;
        old=memory_start(b);
        base=limit-b->size;
        if (base!=old && b->kind==MEMORY_RESIDENT && (pos=locate(b->state,&map))) {
            memmove((void *)base,(void *)old,b->size);
            b=(MemoryBlock *)limit-1;
            m=(Resident *)((Byte *)b-sizeof(Resident));
            m->entry+=base-old;
            length=(Word)m-base;
            if (m->events & TSR_TIMER) length-=4;
            repair(pos,&map,old,base,length);
            old=base;
        }
        limit=old;
        b->next=memory_blocks;
        memory_blocks=b;
    }
}

__noinline Byte bank_resident_move(Word address, Byte id)
{
    if (address) return remember((const MoveRequest *)address,id);
    if (id) discard(id);
    else compact();
    return OK;
}
