// Exercise the real arena and CALL state manager with controlled disk reads.
require('./setup');
const fs=require('fs');
const memory=fs.readFileSync('src/memory.c','utf8').slice(fs.readFileSync('src/memory.c','utf8').indexOf('MemoryBlock *memory_blocks')).replace(/\bbank_/g,'').replace(/^#pragma (code|data).*$/gm,'');
const call=fs.readFileSync('src/call.c','utf8').replace('#include "core.h"','').replace(/^#pragma .*$/gm,'').replace(/\bbank_/g,'');
const code=`
/* Keep fixture call frames outside the real $8000-$9FFF user arena. */
#pragma heapsize(0)
#pragma stacksize(2048)
#pragma region(fixturestack, 0xc800, 0xd000, , , {stack})
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "../src/sysout.h"
#include "../src/datetime.h"
#include "../src/memory.h"
${fs.readFileSync("src/c64-support.c","utf8").match(/int stricmp\([^]*?\n}/)[0]}
#define LINE 128
#define PATHSIZE 128
typedef struct Path {unsigned char dev;char name[17],dir[128];unsigned char logical;} Path;
#include "../src/batch.h"
char *batch, line[LINE], batchtext[BATCHTEXT+1], batchargs[LINE], io[256];
unsigned char batchraw[32],batchparam[10],batchdepth,batchio;
BatchFrame batchframes[BATCHDEPTH];BatchLoop batchloops[BATCHLOOPS];
static Path p1;
static unsigned char batching,batchstop,echoon,argc,failopen,failread,errors,opened,closed;
static unsigned int batchpos,batchlen,available,position;
static const char *message;
static char *args[4];
static void error(const char *s){++errors;message=s;}
static unsigned char resolved_type;
#define openreadtype(p,f,t) (resolved_type=(t),openread(p,f))
static int openread(const Path *p,unsigned char f){++opened;position=0;return !failopen;}
static int readio(unsigned char f,void *dst,unsigned int n){if(failread)return -1;if(n>available-position)n=available-position;memset(dst,'X',n);position+=n;return n;}
static void channel_close(unsigned char f){++closed;}
static void filename(const char *s,char *d){strcpy(d,s);}
static int path(const char *name,Path *p){strcpy(p->name,name);return 1;}
void batch_reset(void){batchdepth=0;memset(batchloops,0,sizeof(batchloops));memset(batchparam,127,10);strcpy(batchargs,p1.name);batchparam[0]=0;}
void batch_parameters(unsigned char implicit){strcpy(batchargs,args[1]);memset(batchparam,127,10);batchparam[0]=0;}
${memory}
${call}
static void reset(unsigned int size){memory_reset();batching=batchdepth=errors=opened=closed=failread=failopen=0;echoon=1;batchpos=99;available=size;strcpy(p1.name,"TEST.BAT");p1.dev=0;p1.dir[0]=0;argc=2;}
static void invoke(const char *name){args[1]=(char *)name;callcmd();}
static unsigned int images(void){MemoryBlock *b;unsigned int n=0;for(b=memory_blocks;b;b=b->next)if(b->kind==MEMORY_BATCH)++n;return n;}
#define CHECK(n,c) if(!(c)){printf("FAIL %u free=%u err=%s\\n",n,memory_free(),errors?message:"");return n;}
int main(void){
    unsigned int n,overhead=sizeof(MemoryBlock)+sizeof(BatchImage)+2,depth,free;
    MemoryBlock *a,*b,*c,*root,*target,*saved;
    BatchSaved *state;
    char expected[128];
    printf("descriptor=%u image=%u saved=%u frame=%u loop=%u root-overhead=%u\\n",sizeof(MemoryBlock),sizeof(BatchImage),sizeof(BatchSaved),sizeof(BatchFrame),sizeof(BatchLoop),overhead);
    for(n=0;n<WORKSPACE_SIZE-overhead;n+=n?1023:1){
        reset(n);runbatch(0);
        CHECK(1,batching&&batchlen==n&&!batchpos&&opened==1&&closed==1&&!errors);
        CHECK(2,memory_free()==WORKSPACE_SIZE-n-overhead&&batch[n]==0);
        CHECK(3,batch_image->bytes==n&&images()==1&&image_data(batch_image)->refs==1);
        batch_release();CHECK(4,memory_free()==WORKSPACE_SIZE&&!batch);
    }
    reset(WORKSPACE_SIZE-overhead);runbatch(0);CHECK(5,batching&&!memory_free());
    reset(WORKSPACE_SIZE-overhead+1);runbatch(0);CHECK(6,!batching&&errors==1&&!strcmp(message,SYSOUT_OUT_OF_MEMORY)&&memory_free()==WORKSPACE_SIZE);
    reset(10);failread=1;runbatch(0);CHECK(7,!batching&&closed==1&&memory_free()==WORKSPACE_SIZE);
    reset(10);failopen=1;runbatch(0);CHECK(8,!batching&&memory_free()==WORKSPACE_SIZE);
    reset(10);for(n=0;n<50;++n)CHECK(9,memory_alloc(1,"X",MEMORY_TEMP));
    CHECK(10,memory_free()==WORKSPACE_SIZE-50*(sizeof(MemoryBlock)+1));
    reset(10);a=memory_alloc(1000,"A",MEMORY_NATIVE);b=memory_alloc(1000,"B",MEMORY_TEMP);c=memory_alloc(1000,"C",MEMORY_TEMP);
    CHECK(11,memory_start(a)==WORKSPACE_START);memory_release(b);b=memory_alloc(500,"D",MEMORY_TEMP);
    CHECK(12,memory_start(b)==WORKSPACE_START+1000+sizeof(MemoryBlock));
    memory_release(a);memory_release(b);memory_release(c);CHECK(13,memory_free()==WORKSPACE_SIZE);
    reset(100);runbatch(0);root=batch_image;batchpos=73;strcpy(batchargs,"PARENT");memset(batchparam,127,10);batchparam[0]=0;
    batchdepth=1;batchframes[0].pos=batchframes[0].end=10;batchframes[0].loop=0;
    available=10;invoke("CHILD.BAT");target=batch_image;saved=batch_calls;state=(BatchSaved *)memory_start(saved);
    CHECK(14,!errors&&target!=root&&images()==2&&state->depth==0&&state->textlength==0&&state->arglength==7);
    printf("simple CALL continuation=%u bytes\\n",saved->size);
    CHECK(15,batch_return()&&batch_image==root&&batchpos==73&&!strcmp(batchargs,"PARENT")&&!batchdepth&&echoon);
    invoke("CHILD.BAT");CHECK(16,batch_image==target&&opened==2&&images()==2);CHECK(17,batch_return());
    batchdepth=2;strcpy(batchtext,"CALL CHILD.BAT\\rECHO FROZEN\\r");memset(batchraw,0xa5,32);
    batchframes[0].pos=15;batchframes[0].end=strlen(batchtext);batchframes[0].loop=1;
    batchframes[1]=batchframes[0];batchframes[1].loop=0;
    memset(batchloops,0x33,sizeof(batchloops));batchloops[0].active=1;
    strcpy(batchargs,"PARENT\\0");strcpy(batchargs+7,"two words");batchparam[1]=7;memcpy(expected,batchargs,128);
    invoke("CHILD.BAT");saved=batch_calls;printf("block+FOR continuation=%u bytes\\n",saved->size);
    memset(batchtext,0x55,sizeof(batchtext));memset(batchraw,0,32);memset(batchframes,0,sizeof(batchframes));echoon=0;
    CHECK(18,batch_return()&&batchdepth==2&&batchframes[0].pos==15&&batchloops[0].active==1&&batchloops[0].variable==0x33&&echoon);
    CHECK(19,!strcmp(batchtext,"CALL CHILD.BAT\\rECHO FROZEN\\r")&&batchraw[0]==0xa5&&!strcmp(batchargs+7,"two words")&&batchparam[1]==7);
    batchdepth=0;batchloops[0].active=0;free=memory_free();failopen=1;invoke("MISSING.BAT");
    CHECK(20,batch_image==root&&memory_free()==free&&!batch_calls);failopen=0;errors=0;
    // A cached target is pinned even when saving the next caller needs reclamation.
    a=memory_alloc(memory_largest()-40,"FILL",MEMORY_TEMP);invoke("CHILD.BAT");
    CHECK(21,errors&&batch_image==root&&image_data(target)->refs==0&&!batch_calls);memory_release(a);errors=0;
    // Maximum live statement/argument/frame state stays bounded and round-trips.
    batchdepth=8;memset(batchtext,'X',256);batchtext[256]=0;memset(batchraw,0xa5,32);
    memset(batchargs,'A',127);batchargs[127]=0;memset(batchparam,127,10);batchparam[0]=0;
    for(n=0;n<8;++n){batchframes[n].pos=0;batchframes[n].end=256;batchframes[n].loop=0;}
    batchloops[0].active=1;invoke("CHILD.BAT");CHECK(32,batch_calls->size==822);
    printf("maximum continuation=%u bytes\\n",batch_calls->size);
    memset(batchraw,0,32);memset(batchtext,0,257);CHECK(33,batch_return()&&batchdepth==8&&strlen(batchtext)==256&&batchraw[31]==0xa5&&strlen(batchargs)==127);
    batchdepth=0;batchloops[0].active=0;strcpy(batchargs,"PARENT");memset(batchparam,127,10);batchparam[0]=0;
    // Mutual recursion shares two images, exceeds eight invocations, and stops at OOM.
    depth=0;for(;;){a=batch_image;invoke(depth%2?"TEST.BAT":"CHILD.BAT");if(errors){CHECK(22,batch_image==a);break;}++depth;CHECK(23,depth<200);}
    CHECK(24,depth>8&&images()==2&&!strcmp(message,SYSOUT_OUT_OF_MEMORY));printf("mutual recursion: %u nested CALLs before OOM\\n",depth);
    n=0;while(batch_return())++n;CHECK(25,n==depth&&batch_image==root);batch_release();CHECK(26,memory_free()==WORKSPACE_SIZE);
    // Idle sources are evicted before reporting OOM; active parent remains pinned.
    reset(100);runbatch(0);root=batch_image;available=2000;invoke("A.BAT");CHECK(27,batch_return());invoke("B.BAT");CHECK(28,batch_return());
    available=6000;invoke("BIG.BAT");CHECK(29,!errors&&batch_image!=root&&images()==2&&image_data(root)->refs==1);CHECK(30,batch_return());
    batch_release();CHECK(31,memory_free()==WORKSPACE_SIZE);
    reset(100);runbatch(0);available=10;strcpy(p1.dir,"ONE");invoke("CHILD.BAT");target=batch_image;CHECK(34,batch_return());
    strcpy(p1.dir,"TWO");invoke("CHILD.BAT");CHECK(35,batch_image!=target&&batch_return());
    strcpy(p1.dir,"ONE");p1.dev=9;invoke("CHILD.BAT");CHECK(36,batch_image!=target&&batch_return());
    p1.dev=0;invoke("CHILD.BAT");CHECK(37,batch_image==target&&opened==4&&batch_return());
    batch_cache_clear();CHECK(38,images()==1&&image_data(batch_image)->refs==1);batch_release();
    reset(100);a=memory_alloc(2000,"NATIVE",MEMORY_NATIVE);runbatch(0);CHECK(39,batching&&memory_start(a)==WORKSPACE_START&&images()==1);
    batch_release();CHECK(40,memory_free()==WORKSPACE_SIZE-2025);memory_release(a);
    reset(100);a=memory_alloc(WORKSPACE_SIZE-sizeof(MemoryBlock),"ALL",MEMORY_TEMP);runbatch(0);CHECK(41,!batching&&errors==1&&!memory_free()&&memory_blocks==a);memory_release(a);
    reset(100);runbatch(0);free=memory_free();memset(p1.dir,'X',120);p1.dir[120]=0;invoke("CHILD");CHECK(42,errors==1&&!strcmp(message,SYSOUT_PATH_TOO_LONG)&&memory_free()==free&&!batch_calls);batch_release();
    reset(100);runbatch(0);available=10;invoke("G1A.BAT");target=batch_image;CHECK(43,batch_return());
    invoke("G1a.BAT");CHECK(44,batch_image!=target&&images()==3&&batch_return());batch_release();
    reset(100);runbatch(0);available=10;strcpy(p1.dir,"DIR");invoke("CHILD.BAT");target=batch_image;CHECK(45,batch_return());
    strcpy(p1.dir,"dir");invoke("CHILD.BAT");CHECK(46,batch_image!=target&&images()==3&&batch_return());batch_release();
    // Chaining replaces only the live invocation, retaining older CALLs.
    reset(100);CHECK(47,runbatch(0));root=batch_image;batchpos=73;strcpy(batchargs,"PARENT");
    available=10;invoke("CHILD.BAT");target=batch_image;saved=batch_calls;echoon=0;
    strcpy(p1.name,"NEXT.BAT");CHECK(48,runbatch(0));a=batch_image;
    CHECK(49,a!=target&&batch_calls==saved&&image_data(root)->refs==1&&image_data(target)->refs==0&&image_data(a)->refs==1&&!batchpos&&!batchdepth&&!echoon);
    CHECK(50,batch_return()&&batch_image==root&&batchpos==73&&!strcmp(batchargs,"PARENT")&&echoon);
    // Self-chaining reuses the source without creating continuation records.
    strcpy(p1.name,"TEST.BAT");for(n=0;n<100;++n)CHECK(51,runbatch(0)&&batch_image==root&&image_data(root)->refs==1&&!batch_calls);
    CHECK(52,opened==3);batch_release();CHECK(53,memory_free()==WORKSPACE_SIZE);
    // Chaining to an image also held by an ancestor balances both references.
    reset(100);runbatch(0);root=batch_image;batchpos=73;available=10;invoke("CHILD.BAT");target=batch_image;
    strcpy(p1.name,"TEST.BAT");CHECK(54,runbatch(0)&&batch_image==root&&image_data(root)->refs==2&&image_data(target)->refs==0);
    CHECK(55,batch_return()&&batch_image==root&&batchpos==73&&image_data(root)->refs==1);batch_release();
    // Read failure and OOM leave the live source and its parser state intact.
    reset(100);runbatch(0);root=batch_image;batchpos=73;batchdepth=1;batchloops[0].active=1;free=memory_free();
    strcpy(p1.name,"FAIL.BAT");failread=1;CHECK(56,!runbatch(0));
    CHECK(57,batch_image==root&&batchpos==73&&batchdepth==1&&batchloops[0].active&&image_data(root)->refs==1&&memory_free()==free);
    failread=0;available=WORKSPACE_SIZE;CHECK(58,!runbatch(0));
    CHECK(59,batch_image==root&&batchpos==73&&batchdepth==1&&batchloops[0].active&&image_data(root)->refs==1&&memory_free()==free);batch_release();
    // Disk IDs/paths can be identical after a physical swap. Idle disk images
    // are reloaded, while the parent and recursive CALLs keep their snapshots.
    reset(100);p1.dev=8;runbatch(0);root=batch_image;available=10;invoke("CHILD.BAT");CHECK(60,batch_return());
    available=20;invoke("CHILD.BAT");CHECK(61,opened==3&&batchlen==20&&images()==2&&image_data(root)->refs==1);
    CHECK(62,batch_return());invoke("TEST.BAT");CHECK(63,opened==3&&batch_image==root&&image_data(root)->refs==2);
    CHECK(64,batch_return());batch_release();
    CHECK(65,!resolved_type);
    reset(100);p1.dev=8;
    CHECK(66,runbatch(16)&&resolved_type==16&&opened==1&&batchlen==100);
    batch_release();
    puts("PASS dynamic descriptors, exact capacity, rollback, compact snapshots, disk cache invalidation and memory-limited recursion");return 0;
}
`;
fs.writeFileSync('build/test-batch-loading.c',code);
require('child_process').execFileSync(require('./setup').tool('oscar64','oscar64'),['-n','-Os','-Oo','-e','-o=build/test-batch-loading.prg','build/test-batch-loading.c'],{stdio:'inherit',windowsHide:true});
