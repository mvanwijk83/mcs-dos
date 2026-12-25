// Exercise the real allocator, service and callback bridge at their C64 addresses.
const fs=require('fs'), assert=require('assert/strict');
const {signature,relocate}=require('../sdk/tsr');
assert.equal(signature('123456789'),0xcbf43926);
const probe=relocate(base=>Buffer.from([base+0xfa,0x55,(base+0xfa)>>8,0xff]));
assert.deepEqual([...probe.fixups],[0,0,0,2,128,250]);
const c=require('../sdk/tsr').build('sdk/ctsr.c','MCSLABS.CTSR',{out:'build/tsr-test'});
const memory=fs.readFileSync('src/memory.c','utf8').split('MemoryBlock *memory_blocks,')[1];
const tsr=fs.readFileSync('src/tsr.c','utf8').split('#pragma data(memory_data)')[1]
    .replace('"resident-layout.h"','"../src/resident-layout.h"');
const moving=fs.readFileSync('src/relocate.c','utf8').split('#pragma data(relocate_data)')[1];
const types=fs.readFileSync('src/native-state.h','utf8').split('enum { READING')[0];
fs.writeFileSync('build/test-tsr.c',`
#pragma heapsize(0)
#pragma stacksize(2048)
#pragma region(fixturestack, 0xc800, 0xd000, , , {stack})
#pragma section(scratch,0,,,bss)
#pragma region(work,0xc300,0xc6c0,,, {scratch})
#pragma bss(scratch)
unsigned char workspace[960];
#pragma bss(bss)
#undef ram_read
#undef ram_string
#undef ram_equal
#undef ram_byte
#undef working_set
#undef working_get
#undef working_clear
#include <stddef.h>
#include "../src/memory.h"
#include "../src/native.h"
${types}
unsigned char io[256], argc, errors;
char *batch,*args[3];
void error(const char *s){++errors;}
__noinline void bank_memcmd(void){}
MemoryBlock *memory_blocks,${memory.replace(/^#pragma (code|data).*$/gm,'')}
static unsigned long ticks;
#define TSR_TICKS() ticks
static Byte queued, redirected, errorlevel, previous_status, optionalheader, cleaned, restored;
typedef struct FileState { Byte count, resident; } FileState;
#define FS ((FileState *)(workspace+304))
__noinline Byte native_files(Byte op){
    if(op==FILE_END) ++cleaned;
    else ++FS->count;
    errorlevel=99;
    return 0;
}
__noinline void resident_system_query(void){NATIVE_A=native_files(NATIVE_A);}
__noinline void resident_delete(void){NATIVE_A=native_files(NATIVE_A);}
__noinline void resident_restore_paths(void){++restored;}
#define kbhit() queued
${fs.readFileSync('src/core.h','utf8').match(/^#define VALID_VIEW.*$/m)[0]}
static Byte view_owner, home_top, home_bottom=24;
#define VIEW_RELEASE 4
static void bank_viewport(Byte op) {
    if (op==VIEW_RELEASE) { view_owner=home_top=0; home_bottom=24; }
}
${tsr}
void ram_read(void *dst,const void *src,Word n){memcpy(dst,src,n);}
${moving}
__noinline Byte resident_move(Word address,Byte id){return bank_resident_move(address,id);}
static const Byte payload[]={${c.image.join(',')}};
static const Byte fixes[]={${c.fixups.join(',')}};
#define K ((Keep *)0x8010)
#define R ((Byte *)0x8050)
#define P ((Byte *)0x8100)
static MemoryBlock *start(void){
    MemoryBlock *b=bank_memory_alloc(bank_memory_largest(),"sample.com",MEMORY_NATIVE);
    NATIVE_LIMIT=(Word)b;
    NATIVE_KEEP=0;
    memset(K,0,sizeof(Keep));
    K->image=0x8100;K->length=256;K->events=33;K->table=0x8050;
    P[0]=0xa9;P[1]=0;P[2]=0x60;
    return b;
}
int main(void){
    MemoryBlock *a,*b,*batchblock;
    Word addr;
    memory_reset();
    batchblock=bank_memory_alloc(67,"batch",MEMORY_BATCH);
    a=start();
    if (service(0x30,NATIVE_LIMIT-1)!=INVALID) return 1;
    K->count=1;K->table=K->image;
    if (service(0x30,0x8010)!=INVALID) return 2;
    K->table=0x8050;*(Word *)R=256;
    if (service(0x30,0x8010)!=INVALID) return 3;
    K->count=2;*(Word *)R=4;*(Word *)(R+3)=4;
    if (service(0x30,0x8010)!=INVALID || NATIVE_KEEP) return 4;
    P[4]=250;P[9]=128;*(Word *)(R+3)=0x8009;R[5]=250;
    if(service(0x30,0x8010)||!NATIVE_KEEP||instance(1)!=a) return 5;
    addr=memory_start(a);
    /* 92-byte batch above a 288-byte allocation. $9e84+$fa crosses a page. */
    if(addr!=0x9e84 || *(volatile Byte *)(addr+4)!=0x7e || *(volatile Byte *)(addr+9)!=0x9f) return 6;
    if(a->size!=288 || a->next!=batchblock) return 7;
    b=start();resident_id=255;
    if(service(0x30,0x8010)||instance(2)!=b) return 8;
    start();
    if(service(0x31,0x8010)||NATIVE_XY!=2) return 9;
    K->image=2;
    if(service(0x31,0x8010)||NATIVE_XY!=1) return 10;
    R[0]=2;*(Word *)(R+2)=NATIVE_LIMIT;R[4]=1;
    if(service(0x33,0x8050)!=INVALID) return 11;
    if(service(0x32,1)||instance(1)||service(0x32,1)!=MISSING) return 12;
    bank_memory_release(memory_blocks);
    start();P[1]=77;
    if(service(0x30,0x8010)!=77 || b->next!=batchblock || resident_id!=2) return 13;
    bank_memory_release(memory_blocks);
    start();
    if(service(0x30,0x8010)||instance(3)!=a) return 14;
    bank_memory_release(memory_blocks);
    argc=2;args[1]=(char *)"/A";unload();
    if(memory_blocks!=batchblock || batchblock->next || errors) return 15;
    bank_batch_release();
    if(bank_memory_free()!=8192) return 16;
    start();
    memcpy(P,payload,sizeof(payload));
    memcpy(R,fixes,sizeof(fixes));
    K->length=sizeof(payload);K->count=sizeof(fixes)/3;
    if(service(0x30,0x8010)||!instance(4)) return 17;
    start();
    R[0]=4;R[1]=7;*(Word *)(R+2)=0x8080;R[4]=1;
    if(service(0x33,0x8050) || NATIVE_XY!=7 || *(volatile Byte *)0x8080!=4) return 18;
    if(service(0x33,0x8050) || NATIVE_XY!=14) return 19;
    bank_memory_release(memory_blocks);
    bank_resident_service(1);
    if(memory_blocks || resident_events) return 20;
    a=start();
    K->events=30;
    *(volatile Byte *)0x801f=0;
    if(service(0x30,0x8010)!=INVALID || resident_events) return 21;
    /* TAX / INC $0340,X / TYA / RTS. Independent counters per event. */
    memset((void *)0x340,0,32);
    P[0]=0xaa;P[1]=0xfe;P[2]=0x40;P[3]=3;P[4]=0x98;P[5]=0x60;
    *(volatile Byte *)0x801f=60;ticks=5183995UL;
    if(service(0x30,0x8010)) return 22;
    if(a->size!=292) return 42;
    if(resident_events!=30) return 43;
    bank_resident_service(TSR_PROMPT);
    workspace[159]=88;bank_resident_service(TSR_KEY);
    if(*(volatile Byte *)0x342!=1 || *(volatile Byte *)0x350!=1 || workspace[159]!=88) return 23;
    ticks=10;periodic();periodic();
    if(*(volatile Byte *)0x344 || *(volatile Byte *)0x348!=1 || resident_delay!=6) return 24;
    ticks=54;periodic();
    if(*(volatile Byte *)0x344 || resident_delay!=1) return 25;
    ticks=55;periodic();
    if(*(volatile Byte *)0x344!=1 || *(volatile Byte *)0x348!=2) return 26;
    ticks=180000;periodic();periodic();
    if(*(volatile Byte *)0x344!=2 || *(volatile Byte *)0x348!=3) return 27;
    /* A newer filter consumes the key before it reaches the counter. */
    b=start();K->events=16;
    if(service(0x30,0x8010)) return 28;
    workspace[159]=88;notify(TSR_KEY);
    if(workspace[159] || *(volatile Byte *)0x350!=1) return 29;
    if(service(0x32,a->state) || resident_events!=16) return 30;
    /* Jump into the temporary gateway vector. Check BUSY and restoration. */
    addr=memory_start(b);
    *(Byte *)addr=0x6c;*(Byte *)(addr+1)=0x90;*(Byte *)(addr+2)=0xc3;
    workspace[144]=17;workspace[145]=19;
    workspace[159]=89;notify(TSR_KEY);
    if(workspace[159]!=8 || workspace[144]!=17 || workspace[145]!=19) return 31;
    if(service(0x32,b->state) || resident_events || memory_blocks) return 32;
    memory_reset();
    const Byte mask=TSR_FILEIO|TSR_KEY|TSR_IDLE|TSR_TIMER|TSR_PROMPT;
    const Byte pending=mask|TSR_PENDING;
    a=start();K->events=TSR_INVOKE|1;
    if(service(0x30,0x8010) || resident_events!=TSR_LISTENER)return 33;
    argc=2;args[0]=(char *)"sample";args[1]=(char *)"test";
    /* Return the event byte, then verify the borrowed argument vector. */
    addr=memory_start(a);
    *(Byte *)addr=0x60;
    bank_resident_service(TSR_INVOKE);
    if(!workspace[159] || errorlevel!=128 || workspace[158]!=2 ||
       *(Word *)(workspace+156)!=(Word)args)return 60;
    args[0]=(char *)"8:sample";
    if(deliver_command())return 61;
    args[0]=(char *)"sample.COM";
    *(Byte *)addr=0xa9;*(Byte *)(addr+1)=255;
    if(deliver_command())return 62;
    *(Byte *)(addr+1)=254;
    if(!deliver_command() || errorlevel || memory_blocks || resident_events)return 63;
    args[1]=(char *)"/A";
    memory_reset();
    a=start();K->events=TSR_PROMPT;P[1]=64;
    if(service(0x30,0x8010))return 34;
    notify(TSR_PROMPT);
    if(resident_events!=TSR_PROMPT || service(0x32,1))return 35;
    a=start();K->events=mask;*(volatile Byte *)0x801f=60;
    /* TAX / INC $0340,X / LDA #$40 / RTS */
    P[0]=0xaa;P[1]=0xfe;P[2]=0x40;P[3]=3;P[4]=0xa9;P[5]=64;P[6]=0x60;
    *(volatile Byte *)0x380=0;
    if(service(0x30,0x8010))return 36;
    notify(TSR_KEY);
    if(workspace[159]!=64 || resident_events!=mask)return 37;
    /* Only a consumed key can schedule a turn via $c39c. */
    addr=memory_start(a);
    memcpy((void *)0x8200,(void *)addr,8);
    *(Byte *)addr=0xa9; *(Byte *)(addr+1)=64;
    *(Byte *)(addr+2)=0x8d; *(Byte *)(addr+3)=0x9c; *(Byte *)(addr+4)=0xc3;
    *(Byte *)(addr+5)=0xa9; *(Byte *)(addr+6)=88; *(Byte *)(addr+7)=0x60;
    notify(TSR_KEY);
    if(workspace[159]!=88 || resident_events!=mask)return 56;
    *(Byte *)(addr+6)=0;
    notify(TSR_KEY);
    if(workspace[159] || resident_events!=pending)return 57;
    memcpy((void *)addr,(void *)0x8200,8);
    notify(TSR_PROMPT);notify(TSR_PROMPT);
    queued=1;bank_resident_service(TSR_FILEIO);
    if(resident_events!=pending || resident_last_io || *(volatile Byte *)0x380)return 38;
    queued=0;redirected=1;bank_resident_service(TSR_FILEIO);
    if(resident_events!=pending || resident_last_io)return 55;
    redirected=0;bank_resident_service(TSR_FILEIO);bank_resident_service(TSR_FILEIO);
    if(resident_events!=mask || resident_last_io!=2 || *(volatile Byte *)0x380!=1)return 39;
    /* IDLE and TIMER must each be able to request a turn independently. */
    ticks+=6;periodic();
    if(resident_events!=pending)return 40;
    pending_io();
    ticks+=54;idle_tick=(Byte)ticks;periodic();
    if(resident_events!=pending)return 48;
    b=start();K->events=TSR_FILEIO|TSR_PROMPT;P[1]=64;
    if(service(0x30,0x8010))return 41;
    notify(TSR_PROMPT);pending_io();
    if(resident_last_io!=3 || resident_events!=pending)return 44;
    notify(TSR_PROMPT);pending_io();
    if(resident_last_io!=2 || resident_events!=pending)return 45;
    if(service(0x32,3) || resident_events!=mask)return 46;
    /* Direct dispatch check with the relocated limits from the last turn. */
    if(NATIVE_BASE!=memory_start(a) || NATIVE_LIMIT!=(Word)metadata(a)-4)return 49;
    /* Requests are validated in the real file bank. Test that only the
     * fifteen permitted selectors reach it, including no EXIT. */
    for(addr=0;addr<256;++addr) {
        NATIVE_A=addr;NATIVE_XY=0x8100;
        resident_dispatch();
        if ((addr>=0x20 && addr<=0x22) || addr==0x2c || (addr>=0x40 && addr<=0x46) || addr==0x48 || addr==0x49 || addr==0x4d || addr==0x55) {
            if(NATIVE_A || !FILE_ACTIVE || !FS->resident)return 50;
        } else if(NATIVE_A!=BUSY || NATIVE_XY)return 51;
    }
    if(FS->count!=15)return 52;
    /* LDA #$43 / JMP ($c390) exercises the gateway and automatic cleanup. */
    addr=memory_start(a);
    *(Byte *)addr=0xa9;*(Byte *)(addr+1)=0x43;*(Byte *)(addr+2)=0x6c;
    *(Byte *)(addr+3)=0x90;*(Byte *)(addr+4)=0xc3;
    errorlevel=42;previous_status=17;optionalheader=0;
    run_io(a);
    if(previous_status!=17 || !cleaned || !restored || errorlevel!=42 || optionalheader || FS->count!=1)return 54;
    notify(TSR_PROMPT);bank_resident_service(1);
    if(resident_events || memory_blocks)return 47;
    a=start();
    Byte *v=(Byte *)K+sizeof(Keep)+1;
    v[0]=24;v[1]=2;
    if(service(0x34,0x8010)!=INVALID || NATIVE_KEEP || view_owner)return 55;
    v[0]=1;v[1]=23;P[1]=77;
    if(service(0x34,0x8010)!=77 || view_owner)return 56;
    bank_memory_release(a);
    a=start();
    if(service(0x34,0x8010) || view_owner!=a->state || home_top!=1 || home_bottom!=23)return 57;
    b=start();v[0]=0;v[1]=24;
    if(service(0x34,0x8010)!=BUSY || NATIVE_KEEP)return 58;
    if(service(0x32,a->state) || view_owner || home_bottom!=24)return 59;
    if(service(0x34,0x8010) || !view_owner)return 60;
    /* Mirror loader cleanup when the resident used the freed high hole. */
    if(b->kind==MEMORY_NATIVE) bank_memory_release(b);
    bank_resident_service(1);
    if(memory_blocks || view_owner)return 61;
    memory_reset();
    /* A pinned batch above two residents. Move the lower resident twice,
     * first over a small overlapping gap, then to the very top. */
    batchblock=bank_memory_alloc(127,"batch",MEMORY_BATCH);
    a=start();
    MoveRequest *q=(MoveRequest *)K;
    memset(q,0,sizeof(MoveRequest));
    K->image=0x8100;K->length=8;K->events=1;
    P[1]=77;
    if(service(0x35,0x8010)!=77 || move_floor!=MOVE_END)return 62;
    bank_memory_release(a);
    a=start();q->required=1;
    K->length=8;
    if(service(0x35,0x8010) || a->size!=40)return 63;
    b=start();
    q->pointers=0x8080;q->count=4;
    Word *slots=(Word *)0x8080;
    slots[0]=10;slots[1]=12;slots[2]=14;slots[3]=16;
    K->count=4;
    *(Word *)R=4;*(Word *)(R+3)=0x8005;R[5]=241;
    *(Word *)(R+6)=6;*(Word *)(R+9)=0x80e0;R[11]=211;
    *(Word *)(P+4)=0x80f1;P[6]=211;P[224]=128;
    slots[0]=5;if(service(0x35,0x8010)!=INVALID)return 64;
    slots[0]=11;if(service(0x35,0x8010)!=INVALID)return 65;
    slots[0]=10;
    if(service(0x35,0x8010))return 66;
    addr=memory_start(b);
    Word *fields=(Word *)(addr+10);
    fields[0]=addr+247;fields[1]=0;fields[2]=0xe000;fields[3]=addr+256;
    if(service(0x32,1) || !compact_pending)return 67;
    for(Byte turn=0;turn<2;++turn) {
        if(turn)bank_batch_release();
        if(!compact_pending || resident_move(0,0) || compact_pending)return 68;
        b=instance(2);
        addr=memory_start(b);
        if(addr!=0xa000-288-(turn?0:152) || metadata(b)->entry!=addr)return 69;
        fields=(Word *)(addr+10);
        if(fields[0]!=addr+247 || fields[1] || fields[2]!=0xe000 || fields[3]!=addr+256)return 70;
        if(*(Word *)(addr+4)!=addr+241 || *(Byte *)(addr+6)!=(Byte)(addr+211) ||
            *(Byte *)(addr+224)!=(Byte)((addr+211)>>8))return 71;
    }
    if(service(0x32,2) || move_floor!=MOVE_END || memory_blocks)return 72;
    /* No room beneath ROM. Required mobility rejects without consuming
     * the installer, optional mobility installs a fixed resident. */
    a=start();q->count=0;q->required=1;
    move_floor=0xa000+HIDDEN_STATE_SIZE;
    if(service(0x35,0x8010)!=FULL || NATIVE_KEEP)return 73;
    q->required=0;
    if(service(0x35,0x8010) || a->kind!=MEMORY_RESIDENT)return 74;
    bank_resident_service(1);
    if(move_floor!=MOVE_END || memory_blocks)return 75;
    return 0;
}
`);
require('./simulator')('build/test-tsr.c',{keepBss:true});
console.log('PASS resident bounds, split operands, ID wrap, INIT rollback, batch ownership, timers, midnight, key chains, gateway guard, request coalescing, fairness and cancellation');
