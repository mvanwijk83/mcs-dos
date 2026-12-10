// Shared CMD DOS lookup/selection policies, independent of drive geometry.
require('./setup');
const fs=require('fs'),{functions}=require('./source');
fs.writeFileSync('build/test-dos-partitions.c',`
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include "../src/storage.h"
struct DirectoryEntry {char name[17];unsigned int size;unsigned char type,access,remainder;};
static unsigned char at,entries,opened,closed,errors,readfail,infofail,invalid,selectfail,ignored;
static unsigned char active=1,cachevalid=1,queries,requested;
static char names[4][17],sent[16];
static unsigned int numbers[4];
static const char *message;
static unsigned char dos_begin(unsigned char d,unsigned char f,const char *request){
    ++opened;at=0;return d>=8&&f==6&&!strcmp(request,"$=p");
}
static unsigned char dos_partition(unsigned char f,struct DirectoryEntry *e){
    if(readfail)return 1;if(at==entries)return 2;
    strcpy(e->name,names[at]);e->size=numbers[at++];return 0;
}
static void channel_close(unsigned char f){++closed;}
static void error(const char *s){++errors;message=s;}
unsigned char partition_info(unsigned char d,unsigned char n,PartitionInfo *p){
    ++queries;requested=n;if(infofail)return 0;
    p->number=n==255?active:n;p->type=invalid;return 1;
}
static unsigned char command(unsigned char d,const char *s){
    strcpy(sent,s);if(selectfail)return 0;if(!ignored)active=atoi(s+2);return 1;
}
${functions('dos_partfind','dos_partselect')}
int main(void){
    PartitionInfo info;unsigned char model,fold;
    entries=1;numbers[0]=13;strcpy(names[0],"Work");invalid=1;
    /* HD, FD, SD2IEC and modern SoftIEC share the exact same wire operations. */
    for(model=DRIVE_CMD_HD;model<=DRIVE_SOFTIEC_PART;++model){
        if(model==DRIVE_SOFTIEC)continue;
        fold=model>=DRIVE_SD2IEC;
        if(dos_partfind(8,"Work",&info,fold)!=1||info.number!=13)return 1;
        if(dos_partfind(8,"WORK",&info,fold)!=(fold?1:2))return 2;
        opened=0;
        if(dos_partfind(8,"@13",&info,fold)!=1||opened||requested!=13)return 3;
        if(!dos_partselect(8,&info,!fold)||strcmp(sent,"cp13")||cachevalid)return 4;
        if(!fold&&requested!=255)return 5;
    }
    for(fold=0;fold<2;++fold){
        const char *bad[8]={"@","@0","@255","@256","@65536","@1x","@-1",""};
        for(at=0;at<8;++at)if(dos_partfind(8,bad[at],&info,fold)!=2)return 6;
        invalid=0;if(dos_partfind(8,"@1",&info,fold)!=2)return 7;
        invalid=255;if(dos_partfind(8,"Work",&info,fold)!=2)return 8;
        invalid=1;infofail=1;if(dos_partfind(8,"@1",&info,fold))return 9;
        infofail=0;readfail=1;closed=errors=0;
        if(dos_partfind(8,"Work",&info,fold)||closed!=1||errors!=1)return 10;
        readfail=0;
    }
    entries=2;numbers[1]=2;strcpy(names[1],"WORK");
    if(dos_partfind(8,"Work",&info,0)!=1||info.number!=13)return 11;
    errors=0;if(dos_partfind(8,"Work",&info,1)||errors!=1||strcmp(message,SYSOUT_AMBIGUOUS_PARTITION))return 12;
    strcpy(names[1],"Work");errors=0;
    if(dos_partfind(8,"Work",&info,0)||errors!=1||strcmp(message,SYSOUT_PARTITION_NOT_FOUND))return 13;
    entries=1;strcpy(names[0],"BAD/NAME");
    if(dos_partfind(8,"BAD/NAME",&info,0)!=2||dos_partfind(8,"@13",&info,0)!=1)return 14;
    entries=3;numbers[0]=0;numbers[1]=255;numbers[2]=13;
    strcpy(names[0],"Work");strcpy(names[1],"Work");strcpy(names[2],"Work");
    if(dos_partfind(8,"Work",&info,0)!=1||info.number!=13)return 15;
    info.number=2;active=13;ignored=1;errors=0;cachevalid=1;
    if(dos_partselect(8,&info,1)||active!=13||cachevalid||errors!=1||strcmp(message,SYSOUT_PARTITION_SELECT_FAILED))return 16;
    info.number=2;queries=0;
    if(!dos_partselect(8,&info,0)||queries)return 17;
    ignored=0;selectfail=1;queries=0;cachevalid=1;
    if(dos_partselect(8,&info,1)||queries||cachevalid)return 18;
    return 0;
}
`);
require('./simulator')('build/test-dos-partitions.c');
console.log('PASS shared HD/FD/SD2IEC/SoftIEC partition lookup, aliases, ambiguity, failures and selection verification policies');
