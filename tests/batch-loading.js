// Run the actual workspace allocator and batch loader together on the 6502.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
fs.writeFileSync('build/test-batch-loading.c', `
#include <string.h>
#include "../src/memory.h"
#include "../src/sysout.h"
typedef struct Path { unsigned char dev; char name[17]; } Path;
static Path p1;
static char *batch;
MemoryBlock memory_blocks[MEMORY_SLOTS];
static unsigned char batch_slot = MEMORY_NONE;
static unsigned char batching, batchstop, io[256], opened, closed, messages, failopen, failread;
static unsigned int batchpos, batchlen, available, position;
static const char *message;
static unsigned char openread(const Path *p, unsigned char lfn) { ++opened; return !failopen; }
static int readio(unsigned char lfn, void *buffer, unsigned int size) {
    unsigned int n = available - position;
    if (failread) return -1;
    if (n > size) n = size;
    memset(buffer, 'x', n); position += n; return n;
}
static void error(const char *s) { ++messages; message = s; }
static void channel_close(unsigned char lfn) { ++closed; }
static void batch_reset(void) {}
${functions('memory_reset','memory_gap','memory_alloc','memory_release','memory_free',
    'memory_largest','memory_shrink','batch_release','batch_allocate','batch_commit','runbatch')}
static void reset(unsigned int size) {
    memory_reset();
    batching = opened = closed = messages = failopen = failread = 0;
    batchpos = 99; batchlen = 0; available = size; position = 0;
    strcpy(p1.name,"TEST.BAT");
    *((unsigned char *)WORKSPACE_END) = 0x5a;
    *((unsigned char *)(WORKSPACE_START-1)) = 0x5a;
}
int main(void) {
    unsigned int size;
    unsigned char a,b,c,i;
    for (size=0; size<WORKSPACE_SIZE; size+= size ? 1023 : 1) {
        reset(size); runbatch();
        if (!batching || batchlen!=size || batchpos || opened!=1 || closed!=1 || messages) return 1;
        if ((unsigned int)batch!=WORKSPACE_END-size-1 || batch[size]) return 2;
        if (memory_free()!=WORKSPACE_SIZE-size-1 || memory_largest()!=memory_free()) return 3;
        if (size && (batch[0]!='x' || batch[size-1]!='x')) return 4;
        if (memory_blocks[batch_slot].bytes!=size || strcmp(memory_blocks[batch_slot].name,"TEST.BAT")) return 5;
        batch_release(); if (memory_free()!=WORKSPACE_SIZE || batch) return 6;
    }
    reset(WORKSPACE_SIZE-1); runbatch();
    if (!batching || memory_free() || batch[WORKSPACE_SIZE-1]) return 7;
    reset(WORKSPACE_SIZE); runbatch();
    if (batching || messages!=1 || strcmp(message,SYSOUT_OUT_OF_MEMORY) || closed!=1 || batch || memory_free()!=WORKSPACE_SIZE) return 8;
    if (*((unsigned char *)WORKSPACE_END)!=0x5a || *((unsigned char *)(WORKSPACE_START-1))!=0x5a) return 9;
    reset(10); failread=1; runbatch();
    if (batching || messages!=1 || closed!=1 || memory_free()!=WORKSPACE_SIZE) return 10;
    reset(10); failopen=1; runbatch(); if (batching || closed || messages || batch) return 11;
    reset(10); batching=1; runbatch(); if (!batching || opened || messages!=1) return 12;
    reset(100);
    a=memory_alloc(1000,"A",MEMORY_NATIVE); b=memory_alloc(1000,"B",MEMORY_TEMP);
    c=memory_alloc(1000,"C",MEMORY_TEMP);
    if (memory_blocks[a].start!=WORKSPACE_START || memory_free()!=WORKSPACE_SIZE-3000) return 13;
    memory_release(b);
    if (memory_largest()!=WORKSPACE_SIZE-3000) return 14;
    b=memory_alloc(500,"D",MEMORY_TEMP); if (memory_blocks[b].start!=WORKSPACE_START+1000) return 15;
    runbatch(); if (!batching || memory_blocks[batch_slot].start!=WORKSPACE_END-101) return 16;
    if (memory_free()!=WORKSPACE_SIZE-2601) return 17;
    batch_release(); memory_release(a);memory_release(b);memory_release(c);
    if (memory_largest()!=WORKSPACE_SIZE) return 18;
    for (i=0;i<MEMORY_SLOTS;++i) if(memory_alloc(1,"X",MEMORY_TEMP)==MEMORY_NONE) return 19;
    if(memory_alloc(1,"FULL",MEMORY_TEMP)!=MEMORY_NONE) return 20;
    reset(1); a=memory_alloc(WORKSPACE_SIZE,"ALL",MEMORY_TEMP); runbatch();
    if(batching || !messages || memory_blocks[a].size!=WORKSPACE_SIZE || closed!=1) return 21;
    return 0;
}
`);
const {execFileSync} = require('child_process'), {tool} = require('./setup');
execFileSync(tool('oscar64','oscar64'), ['-n','-Os','-Oo','-e',
    '-o=build/test-batch-loading.prg','build/test-batch-loading.c'], {stdio:'inherit',windowsHide:true});
console.log('PASS workspace allocation, fragmentation, exhaustion, packing, batch capacity and load rollback');
