// Provisioning keeps configured partitions and the independent UCI path intact.
require('./setup');
const fs=require('fs'), {functions}=require('./source');
const text=s=>'{'+[...Buffer.from(s),0].join(',')+'}';
const scratch=fs.readFileSync('src/host.c','utf8').match(/typedef struct HostStorageScratch \{[\s\S]*?\} HostStorageScratch;/)[0];
fs.writeFileSync('build/test-softiec-storage.c', `
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#define MEMORY_TEMP 3
#define MEMORY_NATIVE 2
typedef struct MemoryBlock {unsigned char kind;} MemoryBlock;
static MemoryBlock *memory_blocks;
static unsigned char cachevalid;
struct DirectoryEntry {unsigned int size;char name[17];};
${scratch}
static HostStorageScratch arena;
static unsigned char files[sizeof(arena)+1];
static MemoryBlock block;
static unsigned char allocated,released,oom;
static MemoryBlock *memory_alloc(unsigned int size,const char *name,unsigned char kind){
    if(oom||allocated||size!=sizeof(arena)||kind!=MEMORY_TEMP)return 0;allocated=1;return &block;
}
static unsigned int memory_start(MemoryBlock *b){return (unsigned int)&arena;}
static void memory_release(MemoryBlock *b){allocated=0;++released;}
static unsigned char io[256],packet[80],sent,phase,at,rootcount=4,parts,scan,adds,aborts,closed;
static unsigned char cancel,badroot,badquery,badadd,badrestore,missing,inventory_open;
static char statusbuf[64];
static unsigned int ultimatebase=0xde1c;
static const char names[5][17]={${['SD','Flash','Temp','USB1','USB0'].map(text).join(',')}};
static const char temp[]=${text('/Temp/')},original[]=${text('/SD/Games/')};
static char cwd[512];
static struct Part {unsigned char id;char name[17],path[40];} entries[8];
static unsigned char stop(void){return cancel;}
static unsigned char softiec_wait(unsigned char m,unsigned char v){return 1;}
static void poke(unsigned int a,unsigned char v){
    if(a==ultimatebase+1){packet[sent++]=v;return;}
    if(v==4){++aborts;phase=0;return;}
    if(v==1)phase=packet[1];
}
#define POKE(a,v) poke(a,v)
static unsigned char root(unsigned char *p,unsigned int *n,unsigned char *more){
    p[0]=16;*n=1+strlen(names[at]);memcpy(p+1,names[at],*n-1);
    ++at;*more=at<rootcount;if(badroot)*n=18;return 1;
}
static unsigned char softiec_dos(unsigned char c,const char *a,const char *b,unsigned char *p,unsigned int cap,unsigned int *n,unsigned char *more){
    *more=0;*n=0;
    if(c==0x12){*n=strlen(cwd);memcpy(p,cwd,*n);return 1;}
    if(c==0x11){
        if(missing&&a[0]==47&&a[1]==83&&a[2]==68&&a[3]==47){strcpy(statusbuf,"83,NO SUCH DIRECTORY");return 0;}
        if(badrestore&&strlen(a)>1)return 0;strcpy(cwd,a);return 1;
    }
    if(c==0x13)return 1;
    if(c==0x14){phase=0;at=0;return root(p,n,more);}
    return 0;
}
static unsigned char softiec_reply(unsigned char *p,unsigned int cap,unsigned int *n,unsigned char *more){
    unsigned char i,id;const char *q;char *colon;
    *more=0;*n=0;
    if(!phase)return root(p,n,more);
    if(packet[0]!=5)return 0;
    packet[sent]=0;
    if(phase==0x22){
        if(inventory_open)return 0;
        id=atoi((char *)packet+4);
        if(packet[2]!=2||packet[3]!=36||badquery){strcpy(statusbuf,"99,ERROR");return 0;}
        for(i=0;i<parts&&entries[i].id!=id;++i){}
        if(i==parts)return 0;
        if(missing&&entries[i].path[1]==83&&entries[i].path[2]==68&&entries[i].path[3]==47){statusbuf[0]=9;statusbuf[1]=0;phase=sent=0;return 0;}
        *n=strlen(entries[i].path);memcpy(p,entries[i].path,*n);
    }else if(phase==0x20){
        id=packet[2];if(badadd)return 0;
        for(i=0;i<parts;++i)if(entries[i].id==id)return 0;
        q=(char *)packet+3;colon=strchr(q,':');if(!colon||parts==8)return 0;
        entries[parts].id=id;memcpy(entries[parts].name,q,colon-q);entries[parts].name[colon-q]=0;
        strcpy(entries[parts].path,colon+1);++parts;++adds;
    }else return 0;
    phase=sent=0;return 1;
}
static unsigned char host_begin(unsigned char d,unsigned char f,unsigned char p,unsigned char h){scan=0;inventory_open=1;return d==11&&f==6&&p&&!h;}
static unsigned char dos_partition(unsigned char f,struct DirectoryEntry *e){
    if(scan==parts)return 2;e->size=entries[scan].id;strcpy(e->name,entries[scan++].name);return 0;
}
static void channel_close(unsigned char f){inventory_open=0;++closed;}
${functions('host_storage')}
static void reset(void){
    memset(entries,0,sizeof(entries));parts=1;entries[0].id=1;
    strcpy(entries[0].path,temp);strcpy(entries[0].name,"RAMDISK");strcpy(cwd,original);
    adds=aborts=closed=phase=sent=cancel=badroot=badquery=badadd=badrestore=allocated=released=oom=0;rootcount=4;
    missing=inventory_open=0;statusbuf[0]=0;
}
int main(void){
    reset();if(!host_storage(11)||parts!=4||adds!=3||strcmp(cwd,original)||allocated||released!=1)return 1;
    if(entries[0].id!=1||strcmp(entries[0].path,temp)||strcmp(entries[0].name,"RAMDISK"))return 2;
    if(entries[1].id!=2||strcmp(entries[1].name,names[0])||entries[3].id!=4||strcmp(entries[3].name,names[3]))return 3;
    if(!host_storage(11)||adds!=3||parts!=4||allocated)return 4;
    rootcount=5;if(!host_storage(11)||parts!=5||adds!=4||entries[4].id!=5||strcmp(entries[4].name,names[4]))return 5;
    reset();parts=2;entries[1].id=2;strcpy(entries[1].name,names[3]);strcpy(entries[1].path,original);
    if(!host_storage(11)||parts!=5||entries[1].id!=2||strcmp(entries[1].path,original)||strcmp(entries[4].name,"@5"))return 6;
    reset();badroot=1;if(host_storage(11)||adds||allocated||strcmp(cwd,original)||aborts!=1)return 7;
    reset();badquery=1;if(host_storage(11)||adds||allocated||closed!=1||strcmp(cwd,original))return 8;
    reset();cancel=1;if(host_storage(11)||adds||allocated||aborts!=1||strcmp(cwd,original))return 9;
    reset();badadd=1;if(host_storage(11)||adds||allocated||strcmp(cwd,original))return 10;
    reset();badrestore=1;if(host_storage(11)||adds||allocated)return 11;
    reset();oom=1;if(host_storage(11)||adds||allocated||released)return 12;
    reset();missing=1;strcpy(cwd,"/");if(!host_storage(11)||parts!=3||adds!=2||strcmp(entries[1].name,names[1])||allocated)return 13;
    reset();missing=1;strcpy(cwd,"/");parts=2;entries[1].id=2;strcpy(entries[1].name,names[0]);
    entries[1].path[0]=47;strcpy(entries[1].path+1,names[0]);strcat(entries[1].path,"/");
    if(!host_storage(11)||parts!=4||adds!=2||entries[1].id!=2||allocated)return 14;
    reset();oom=cachevalid=1;block.kind=MEMORY_NATIVE;memory_blocks=&block;
    if(!host_storage(11)||cachevalid||released||allocated||adds!=3||strcmp(cwd,original))return 15;
    return 0;
}
`);
require('./simulator')('build/test-softiec-storage.c');
require('./simulator')('build/test-softiec-storage.c',{petscii:true});
console.log('PASS automatic storage partitions, configured mapping/name preservation, idempotency, hotplug, collision aliases, cancellation, failure cleanup and arena release');
