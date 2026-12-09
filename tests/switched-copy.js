// Production same-device copy: bounded arena borrowing, scratch fallback,
// byte-exact sector assembly and cleanup before the publication layer runs.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
fs.writeFileSync('build/test-switched-copy.c', `
#include <stdio.h>
#include <string.h>
#define CBM_T_PRG 17
#define CBM_T_USR 18
#define MEMORY_TEMP 3
typedef struct MemoryBlock {unsigned char marker;} MemoryBlock;
static MemoryBlock block;
static struct Path {unsigned char dev;char name[17],dir[128];} p1={8,"SOURCE","SRC"},p2={8,"TARGET","DST"};
static unsigned char io[256], workspace[960], arena[8194];
static char diskcmd[64];
static unsigned char entryoffset, fail, errors, allocated, released, opens, rawopens, reads, stops;
static unsigned char sourceclosed, targetclosed, writes, refusals;
static unsigned int capacity, length=24000, copied, position;
static unsigned int memory_largest(void){return capacity;}
static MemoryBlock *memory_alloc(unsigned int size,const char *name,unsigned char kind){
    if(size!=capacity||strcmp(name,"COPY")||kind!=MEMORY_TEMP)++errors;
    if(refusals)return 0;
    ++allocated;return &block;
}
static unsigned int memory_start(MemoryBlock *p){if(p!=&block)++errors;return (unsigned int)(arena+1);}
static void memory_release(MemoryBlock *p){if(p!=&block)++errors;++released;}
static unsigned char fileentry(void *p){io[3]=1;io[4]=0;return fail!=1;}
static unsigned char location_file(unsigned char dev,const char *dir){return !(fail==4&&!strcmp(dir,"DST"));}
static unsigned char rawopen(unsigned char dev){++rawopens;return !(fail==2&&rawopens==2);}
static unsigned char blockio(unsigned char dev,unsigned char track,unsigned char sector,unsigned char mode){
    unsigned int i,n=length-position;
    ++reads;
    if(track!=reads||sector||dev!=8||mode)++errors;
    if(fail==3&&reads==5)return 0;
    if(n>254)n=254;
    io[0]=position+n<length?track+1:0;io[1]=io[0]?0:n+1;
    if(fail==8&&reads==5)io[0]=io[1]=0;
    for(i=0;i<n;++i)io[i+2]=(position+i)*73+19;
    position+=n;return 1;
}
static void channel_close(unsigned char n){if(n==2)++sourceclosed;else if(n==3)++targetclosed;else ++errors;}
static unsigned char channel_open(unsigned char n,unsigned char dev,unsigned char s,const char *name){
    ++opens;
    if(n!=3||dev!=8||s!=3||strcmp(name,opens==1?"0:TARGET,s,w":"0:TARGET,s,a"))++errors;
    return fail==5;
}
static unsigned int channel_write(unsigned char n,const char *data,unsigned int size){
    unsigned int i;
    ++writes;
    if(n!=3||size>(allocated?capacity:sizeof(workspace)))++errors;
    for(i=0;i<size;++i)if((unsigned char)data[i]!=(unsigned char)((copied+i)*73+19))++errors;
    copied+=size;return fail==6?size-1:size;
}
static unsigned char diskstatus(unsigned char dev,unsigned char report){return fail==7?25:0;}
static unsigned char stop(void){++stops;return fail==9&&reads==4;}
${functions('switchedcopy')}
static unsigned char run(unsigned int size,unsigned char failure,unsigned char refuse){
    capacity=size;fail=failure;refusals=refuse;
    errors=allocated=released=opens=rawopens=reads=stops=sourceclosed=targetclosed=writes=0;
    copied=position=0;memset(arena,165,sizeof(arena));
    return switchedcopy(16);
}
int main(void){
    unsigned char i;
    if(!run(8161,0,0)||errors||opens!=3||copied!=length||released!=1)return 1;
    if(arena[0]!=165||arena[8162]!=165)return 2;
    if(!run(2048,0,0)||errors||opens!=12||copied!=length||released!=1)return 3;
    if(!run(500,0,0)||errors||opens!=32||copied!=length||allocated||released)return 4;
    if(!run(8161,0,1)||errors||opens!=32||copied!=length||allocated||released)return 5;
    for(i=1;i<=9;++i){
        /* Fail after the first scratch-sized round for the raw-open case. */
        if(run(i==2?1024:8161,i,0)||errors||allocated!=released)return 6+i;
        if(i==9&&(writes||!sourceclosed))return 20;
    }
    return 0;
}
`);
require('./simulator')('build/test-switched-copy.c');
console.log('PASS arena/scratch copy spans, exact bytes, allocation refusal, source/write/status/STOP failures and cleanup');
