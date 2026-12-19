// Fault injection at each publication step must retain the old disk contents.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
fs.writeFileSync('build/test-overwrite-recovery.c', `
#include <string.h>
#include <stdio.h>
typedef struct Path {unsigned char dev;char name[17],dir[128];} Path;
static unsigned char cachevalid, approved=2, ready=1, locked, occupied, renames, failrename, failrollback, diagnostics;
static char diskcmd[160],reserved_backup[17];
static unsigned int probes;
static unsigned char failcleanup;
static struct {char name[17];unsigned char value;} entries[80];
static int findfile(const Path *p){unsigned char i;++probes;
    if(occupied==3)return strcmp(p->name,"repozz")?0:-1;
    if(occupied)return occupied==2?-2:0;for(i=0;i<80;++i)if(!strcmp(entries[i].name,p->name))return i;return -1;}
static int approvewrite(const Path *p){return approved;}
static unsigned char location_file(unsigned char d,const char *s){return ready;}
static int deletable(const Path *p){return !locked;}
static void error(const char *s){++diagnostics;}
static void print(const char *s,const char *a,const char *b){++diagnostics;}
static unsigned char scratch(const Path *p){int i=findfile(p);if(i<0||failcleanup)return 0;entries[i].name[0]=0;return 1;}
static unsigned char command(unsigned char dev,const char *text){
    char from[17],to[17];unsigned char n=0,i,j;
    ++renames;if(renames==failrename||(failrollback&&renames==3))return 0;
    text+=3;while(*text&&*text!='=')to[n++]=*text++;to[n]=0;
    strcpy(from,text+1);
    for(i=0;i<80;++i)if(entries[i].name[0]&&!strcmp(entries[i].name,to))return 0;
    for(i=0;i<80;++i)if(!strcmp(entries[i].name,from)){strcpy(entries[i].name,to);return 1;}
    return 0;
}
${fs.readFileSync('src/core.h','utf8').match(/^enum \{ WRITE_DISCARD.*$/m)[0]}
${functions('spare_name','rename_file','stagewrite','finishwrite','write_action')}
${fs.readFileSync('src/core.h','utf8').match(/^#define (?:stagewrite|finishwrite|write_spare)\(.*$/gm).join('\n')}
static void reset(Path *p){memset(entries,0,sizeof(entries));strcpy(entries[0].name,"TARGET");entries[0].value=11;
    strcpy(p->name,"TARGET");p->dev=8;p->dir[0]=0;approved=2;ready=1;locked=occupied=renames=failrename=failrollback=diagnostics=failcleanup=0;probes=0;}
static unsigned char value(const char *name){unsigned char i;for(i=0;i<80;++i)if(!strcmp(entries[i].name,name))return entries[i].value;return 0;}
static void written(const Path *p){strcpy(entries[1].name,p->name);entries[1].value=22;}
int main(void){
    Path p;char original[17],staged[17];unsigned char step,i;unsigned int before;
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
    // The final filename must never be its own staging/backup name.
    for(step=0;step<2;++step){
        reset(&p);strcpy(p.name,"0");strcpy(entries[0].name,step?"0":"");approved=step?2:1;
        cachevalid=1;if(!stagewrite(&p,original)||!strcmp(p.name,"0")||!cachevalid)return 12;
        strcpy(staged,p.name);written(&p);before=probes;
        if(!finishwrite(&p,original,1)||value("0")!=22||strcmp(p.name,"0"))return 13;
        if(probes-before!=(step?1:0))return 14; // no post-write directory name lookup
    }
    // Preserve length and prefix, including all 16 characters, and leave
    // existing lookalikes untouched while reserving two different spare names.
    reset(&p);strcpy(p.name,"abcdefghijklmnop");strcpy(entries[0].name,p.name);
    strcpy(entries[2].name,"abcdefghijklmno0");entries[2].value=33;
    if(!stagewrite(&p,original)||strlen(p.name)!=16||strncmp(p.name,original,15)||
       strcmp(reserved_backup,"abcdefghijklmno1")||strcmp(p.name,"abcdefghijklmno2"))return 15;
    written(&p);if(!finishwrite(&p,original,1)||value(original)!=22||value("abcdefghijklmno0")!=33)return 16;
    // Crowded suffixes fall back to two characters, without changing length.
    reset(&p);strcpy(p.name,"report");strcpy(entries[0].name,p.name);
    for(i=0;i<36;++i){strcpy(entries[i+2].name,"repor0");entries[i+2].name[5]=i<10?'0'+i:'a'+i-10;
        if(!strcmp(entries[i+2].name,p.name))entries[i+2].name[0]=0;entries[i+2].value=33;}
    if(!stagewrite(&p,original)||strcmp(reserved_backup,"repo00")||strcmp(p.name,"repo01"))return 17;
    written(&p);if(!finishwrite(&p,original,1)||value("report")!=22||value("repor0")!=33)return 18;
    // Exhaustion fails before writing and restores the requested path.
    reset(&p);strcpy(p.name,"0");occupied=1;
    if(stagewrite(&p,original)||strcmp(p.name,"0")||renames||probes!=35)return 19;
    // Failed backup cleanup reports failure and retains both complete files.
    reset(&p);stagewrite(&p,original);written(&p);failcleanup=1;
    if(finishwrite(&p,original,1)||value("TARGET")!=22||value(reserved_backup)!=11)return 20;
    // A name claimed after planning must fail safely through DOS, never scratch it.
    reset(&p);stagewrite(&p,original);written(&p);
    strcpy(entries[2].name,reserved_backup);entries[2].value=33;
    if(finishwrite(&p,original,1)||value("TARGET")!=11||value(reserved_backup)!=33||entries[1].name[0])return 21;
    reset(&p);entries[0].name[0]=0;approved=1;stagewrite(&p,original);written(&p);
    strcpy(entries[2].name,"TARGET");entries[2].value=33;
    if(finishwrite(&p,original,1)||value("TARGET")!=33||entries[1].name[0])return 22;
    reset(&p);occupied=2;if(stagewrite(&p,original)||strcmp(p.name,"TARGET")||renames)return 23;
    // Exercise the full 16-bit two-character search, including its last value.
    reset(&p);occupied=3;cachevalid=1;
    if(!write_spare(&p,(char *)"report",(const char *)0)||strcmp(p.name,"repozz")||!cachevalid)return 24;
    if(write_spare(&p,(char *)"report","repozz")||diagnostics!=1)return 25;
    return 0;
}
`);
require('./simulator')('build/test-overwrite-recovery.c');
require('./simulator')('build/test-overwrite-recovery.c',{petscii:true});
console.log('PASS ASCII/PETSCII spare names, staged disk publication, rollback, recovery files, locks and cartridge passthrough');
