// Fresh approval metadata and exact-name 1541 lock checks, with backend fallbacks.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
fs.writeFileSync('build/test-overwrite-metadata.c', `
#include <stdio.h>
#include <string.h>
#define CBM_T_DIR 20
#define CBM_T_CBM 21
#define CBM_T_SEQ 16
typedef struct Path {unsigned char dev;char name[17],dir[128];} Path;
struct DirectoryEntry {char name[17];unsigned char type,access;};
static unsigned char model=DRIVE_1541,locked,failopen,shortread,readfail,reader;
static unsigned char filtered,full,closed,errors,copysuppress=1,editprompt,answer=1;
static unsigned char prompts,saving,lookups,readonly;
static int target=10;
static char diskcmd[160],requested[40];
static unsigned char location_file(unsigned char d,const char *s){return 1;}
static unsigned char drivemodel(unsigned char d,unsigned char f){return model;}
static void error(const char *s){++errors;}
static unsigned char channel_open(char f,char d,char s,const char *name){
    ++filtered;reader=0;strcpy(requested,name);return failopen;
}
static int channel_read(char f,void *p,unsigned int n){return shortread?1:n;}
static void channel_close(char f){++closed;}
static unsigned char directory_open(char f,char d){++full;reader=0;return failopen;}
static unsigned char directory_read(char f,struct DirectoryEntry *e){
    if(readfail)return 1;
    strcpy(e->name,"TARGET");e->type=CBM_T_SEQ;e->access=locked?CBM_A_RO:CBM_A_RW;
    return reader++<2?0:2;
}
static unsigned char match(const char *p,const char *n){return 1;}
static int write_target(const Path *p){
    ++lookups;memset(directory_locks,0,sizeof(directory_locks));
    if(readonly)directory_locks[1]=4;return target;
}
static unsigned char yesno(const char *s){++prompts;return answer;}
static void editsaving(void){++saving;}
${functions('deletable','approvewrite')}
static void reset(void){filtered=full=closed=errors=reader=failopen=shortread=readfail=locked=0;}
int main(void){
    Path p={8,"TARGET",""};unsigned char i;
    const unsigned char models[]={DRIVE_1541,DRIVE_1541II,DRIVE_1571,DRIVE_1581,
        DRIVE_1570,DRIVE_CMD_HD,DRIVE_CMD_FD,DRIVE_SD2IEC,DRIVE_SOFTIEC,DRIVE_SOFTIEC_PART,0};
    const char *names[]={"*","T?RGET","A=B","A,B","A:B",""};
    for(i=0;i<sizeof(models);++i){
        reset();model=models[i];
        if(!deletable(&p)||closed!=1||errors)return 1;
        if(i<2){if(filtered!=1||full||strcmp(requested,"$0:TARGET"))return 2;}
        else if(full!=1||filtered)return 3;
    }
    model=DRIVE_1541;
    for(i=0;i<sizeof(names)/sizeof(names[0]);++i){
        reset();strcpy(p.name,names[i]);if(!deletable(&p)||full!=1||filtered||closed!=1)return 4;
    }
    strcpy(p.name,"TARGET");reset();locked=1;
    if(deletable(&p)||closed!=1||errors!=1)return 5;
    reset();failopen=1;if(deletable(&p)||closed!=1||errors!=1)return 6;
    reset();shortread=1;if(deletable(&p)||closed!=1||errors!=1)return 7;
    reset();readfail=1;if(deletable(&p)||closed!=1||errors!=1)return 8;
    // Use the freshly populated entry's own bitmap bit, with no second read.
    reset();if(approvewrite(&p)!=2||lookups!=1||filtered||full)return 9;
    readonly=1;if(approvewrite(&p)||errors!=1||filtered||full)return 10;
    readonly=0;target=-1;if(approvewrite(&p)!=1)return 11;
    target=-2;if(approvewrite(&p))return 12;
    target=10;copysuppress=0;answer=0;if(approvewrite(&p)||prompts!=1)return 13;
    answer=1;editprompt=1;if(approvewrite(&p)!=2||prompts!=2||saving!=1||filtered||full)return 14;
    return 0;
}
`);
require('./simulator')('build/test-overwrite-metadata.c');
require('./simulator')('build/test-overwrite-metadata.c',{petscii:true});
console.log('PASS ASCII/PETSCII lock metadata, exact-name 1541/1541-II queries, backend/wildcard fallbacks and channel cleanup');
