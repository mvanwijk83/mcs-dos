// Compile the actual command + service against scripted, destructive UCI FIFOs.
// No hardware, network, flash, or machine commands are executed.
const fs=require('fs'), {execFileSync}=require('child_process'), {tool}=require('./setup');
const src=name=>fs.readFileSync('src/'+name,'utf8').replace(/^#(?:include|pragma).*$/gm,'');
const bytes=s=>Array.from(Buffer.from(s)).join(',')||'0';
const {steps,cases}=require('./uctrl-fixtures');
const simulation=`
#include <stdlib.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#define COMMAND_SCRATCH_SIZE 960
#define SYSOUT_INVALID_PARAM "Invalid parameter"
#define MEMORY_BATCH 1
#define OUTPUT_FILE 1
#define SUBST_COUNT 5
#define MOUNT_COUNT 3
#define stricmp strcmp
typedef unsigned char B;
typedef struct {B dev,target;} Record;
typedef struct {B refs,dev;} BatchImage;
typedef struct MemoryBlock {struct MemoryBlock *next;B kind;} MemoryBlock;
typedef struct {Record location;B active;} Loop;
MemoryBlock *memory_blocks;
Record substitutions[5],mounts[3],outputpath;
Loop batchloops[1];
B outputkind,cmddev[2],clockdevice,clockkind,location_models[24],cachevalid;
B argc,occupied,failed;
char *args[8],workspace[960],fmtbuf[160];
static B ram_byte(B *d){return *d;}
#define memory_start(b) (b)
static B drivepresent(B d){return d==occupied;}
static B subst_find(B d){return 0;}
static B mount_active(B d){return 0;}
static B location_index(B d){return d-7;}
static void channel_close(B n){}
static void working_clear(B n){}
static void batch_cache_clear(void){}
static void nav_invalidate(void){}
static void error(const char *s){failed=1;}
static void outs(const char *s){}
static void say(const char *s){}
#define snprintf(dst,size,fmt,arg) sprintf(dst,fmt,arg)
#define print(...) ((void)0)
const unsigned int ultimatebase=0xdf1c;
#define PEEK(a) read_port((a)-ultimatebase)
#define POKE(a,v) write_port((a)-ultimatebase,v)
static B buf[164],pos,active,problem;static unsigned int step;
static unsigned int di;
static unsigned int si;
typedef struct {const B *cmd,*body,*status;B n;unsigned int len,sn;} Step;
${steps.map(({command,body,status},i)=>'static const B c'+i+'[]={'+bytes(command)+'},b'+i+'[]={'+bytes(body)+'},s'+i+'[]={'+bytes(status)+'};').join('\n')}
static const Step steps[]={
${steps.map(({command,body,status},i)=>'{c'+i+',b'+i+',s'+i+','+command.length+','+body.length+','+status.length+'}').join(',\n')}
};
static B read_port(B r){
    if(r==1)return 201;
    if(!active)return 0;
    const Step *s=steps+step;
    if(r==2)return s->body[di++];
    if(r==3)return s->status[si++];
    return 32|(di<s->len?128:0)|(si<s->sn?64:0);
}
static void write_port(B r,B v){
    if(r==1){if(pos<sizeof(buf))buf[pos++]=v;else problem=250;return;}
    if(step>=${steps.length}){problem=251;return;}
    const Step *s=steps+step;
    if(v==1){
        if(active || pos!=s->n || memcmp(buf,s->cmd,pos))problem=1+(step%200);
        active=1;di=si=0;pos=0;
    }else if(v==2){
        if(!active || di!=s->len || si!=s->sn)problem=252;
        active=0;++step;
    }else problem=253;
}
${src('ultimate.h')}
${src('ultimate.c')}
int ultimate_service(UByte op){return bank_ultimate_service(op);}
${src('uctrl.c')}
static B run(const char *line,unsigned int stop,B fail,B busy){
    char input[90];
    strcpy(input,line);
    argc=1;occupied=busy;failed=0;
    if(input[0])args[argc++]=input;
    for(B j=0;input[j];++j)if(input[j]==' '){
        args[argc++]=input+j+1;
        input[j]=0;
    }
    bank_uctrlcmd();
    return failed==fail && !active && !pos && !problem && step==stop;
}
int main(void){
${cases.map(({args,stop,fail,occupied},i)=>'if(!run("'+args+'",'+stop+','+Number(fail)+','+occupied+'))return problem?problem:'+ (1+i)+';').join('\n')}
    return 0;
}
`;
fs.mkdirSync('build',{recursive:true});
fs.writeFileSync('build/uctrl-sim.c',simulation);
execFileSync(tool('oscar64','oscar64'),['-n','-Os','-psci','-e','-o=build/uctrl-sim.prg','build/uctrl-sim.c'],{stdio:'inherit',windowsHide:true});
console.log('PASS UCTRL',cases.length,'commands,',steps.length,'UCI transactions');
