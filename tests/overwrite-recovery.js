// Fault injection at each publication step must retain the old disk contents.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
fs.writeFileSync('build/test-overwrite-recovery.c', `
#include <string.h>
#include <stdio.h>
typedef struct Path {unsigned char dev;char name[17],dir[128];} Path;
static unsigned char cachevalid, approved=2, ready=1, locked, occupied, renames, failrename, failrollback, diagnostics;
static char diskcmd[160];
static struct {char name[17];unsigned char value;} entries[5];
static int findfile(const Path *p){unsigned char i;if(occupied)return 0;for(i=0;i<5;++i)if(!strcmp(entries[i].name,p->name))return i;return -1;}
static int approvewrite(const Path *p){return approved;}
static unsigned char location_file(unsigned char d,const char *s){return ready;}
static int deletable(const Path *p){return !locked;}
static void error(const char *s){++diagnostics;}
static void print(const char *s,const char *a,const char *b){++diagnostics;}
static unsigned char scratch(const Path *p){int i=findfile(p);if(i<0)return 0;entries[i].name[0]=0;return 1;}
static unsigned char command(unsigned char dev,const char *text){
    char from[17],to[17];unsigned char n=0,i,j;
    ++renames;if(renames==failrename||(failrollback&&renames==3))return 0;
    text+=3;while(*text&&*text!='=')to[n++]=*text++;to[n]=0;
    strcpy(from,text+1);
    for(i=0;i<5;++i)if(entries[i].name[0]&&!strcmp(entries[i].name,to))return 0;
    for(i=0;i<5;++i)if(!strcmp(entries[i].name,from)){strcpy(entries[i].name,to);return 1;}
    return 0;
}
${functions('spare_name','rename_file','stagewrite','finishwrite')}
static void reset(Path *p){memset(entries,0,sizeof(entries));strcpy(entries[0].name,"TARGET");entries[0].value=11;
    strcpy(p->name,"TARGET");p->dev=8;p->dir[0]=0;approved=2;ready=1;locked=occupied=renames=failrename=failrollback=diagnostics=0;}
static unsigned char value(const char *name){unsigned char i;for(i=0;i<5;++i)if(!strcmp(entries[i].name,name))return entries[i].value;return 0;}
static void written(const Path *p){strcpy(entries[1].name,p->name);entries[1].value=22;}
int main(void){
    Path p;char original[17],staged[17];unsigned char step;
    reset(&p);if(!stagewrite(&p,original)||strcmp(original,"TARGET")||!strcmp(p.name,"TARGET")||value("TARGET")!=11)return 1;
    written(&p);if(!finishwrite(&p,original,1)||strcmp(p.name,"TARGET")||value("TARGET")!=22||entries[0].name[0])return 2;
    // Failed data transfer never publishes a partial new file.
    reset(&p);stagewrite(&p,original);written(&p);if(finishwrite(&p,original,0)||value("TARGET")!=11||entries[1].name[0]||renames)return 3;
    // Failure renaming the original or publishing the new file rolls back.
    for(step=1;step<=2;++step){reset(&p);stagewrite(&p,original);written(&p);failrename=step;
        if(finishwrite(&p,original,1)||strcmp(p.name,"TARGET")||value("TARGET")!=11||entries[1].name[0])return 4;}
    // If rollback fails too, both complete files remain under recovery names.
    reset(&p);stagewrite(&p,original);written(&p);strcpy(staged,p.name);failrename=2;failrollback=1;
    if(finishwrite(&p,original,1)||strcmp(p.name,"TARGET")||value(staged)!=22||entries[0].value!=11||!entries[0].name[0]||diagnostics!=1)return 5;
    // A destination becoming locked during the transfer must remain untouched.
    reset(&p);stagewrite(&p,original);written(&p);locked=1;
    if(finishwrite(&p,original,1)||value("TARGET")!=11||entries[1].name[0])return 6;
    reset(&p);approved=0;if(stagewrite(&p,original)||strcmp(p.name,"TARGET")||value("TARGET")!=11)return 7;
    reset(&p);occupied=1;if(stagewrite(&p,original)||strcmp(p.name,"TARGET")||value("TARGET")!=11)return 8;
    reset(&p);p.dev=0;if(!stagewrite(&p,original)||original[0]||strcmp(p.name,"TARGET")||!finishwrite(&p,original,1)||renames)return 9;
    // A new destination also gets staged and leaves no partial file on failure.
    reset(&p);entries[0].name[0]=0;approved=1;stagewrite(&p,original);written(&p);
    if(!finishwrite(&p,original,1)||value("TARGET")!=22||renames!=1)return 10;
    reset(&p);stagewrite(&p,original);written(&p);ready=0;
    if(finishwrite(&p,original,1)||strcmp(p.name,"TARGET")||value("TARGET")!=11||!entries[1].name[0])return 11;
    return 0;
}
`);
require('./simulator')('build/test-overwrite-recovery.c');
console.log('PASS staged disk publication, transfer failure, rename rollback, recovery files, locks and cartridge passthrough');
