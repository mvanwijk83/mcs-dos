// Execute production mount state and command handlers against protocol boundaries.
require('./setup');
const fs=require('fs'),{functions}=require('./source');
fs.writeFileSync('build/test-mount-lifecycle.c',`
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#define CBM_T_DIR 20
#define CBM_T_CBM 21
#define CBM_T_SEQ 16
struct DirectoryEntry {char name[17];unsigned int size;unsigned char type,access,remainder;};
#define PATHSIZE 128
#define MOUNT_COUNT 3
#define MOUNT_RECORD_SIZE 149
#define MOUNT_STATE_SIZE 575
#define MOUNT_NATIVE 128
#define SOFTIEC_MOUNT_NATIVE 4
typedef struct Path {unsigned char dev;char name[17],dir[128];unsigned char logical;} Path;
typedef struct MountRecord {unsigned char dev,source,model,type;char dir[128],name[17];} MountRecord;
static MountRecord mounts[3];
static struct { union { Path path; MountRecord mount; } slot; } command_target;
static unsigned char mount_bypass,sd_ready,drive=9,argc,optionalheader,answer=1,prompts,closed,commands,failnew;
static char mount_hostdir[128],mount_cwd[128],working[24][128],output[1024],last[40],selected[128],statusbuf[64];
static char io[256];
static const char *args[5];
static unsigned char argquoted[5];
#define OUTPUT_FILE 1
static unsigned char outputkind;
#define redirected outputkind
static Path outputpath,p1;
#define mount_confirm() yesno(SYSOUT_REPLACE_MOUNT)
static unsigned char image_entry(unsigned char dev,char *name,unsigned char directory);
static unsigned char ultimate,ultcalls,ultdev,ulteject,readat,fail_ambiguous,fail_native;
static unsigned char drivemodel(unsigned char d,unsigned char r){return d==9?DRIVE_SD2IEC:d==11?DRIVE_SOFTIEC:DRIVE_1541;}
static unsigned char location_index(unsigned char d){return d?d-7:0;}
static unsigned char ultimate_drive(unsigned char d){return ultimate&&d==8;}
static unsigned char softiec_long_mount(MountRecord *r);
static unsigned char softiec_mount(const Path *p,unsigned char d,unsigned char u){
    if(u==SOFTIEC_MOUNT_NATIVE){
        if(((const MountRecord *)p)->type&MOUNT_NATIVE)return softiec_long_mount((MountRecord *)p);
        u=0;
    }
    ++ultcalls;ultdev=d;ulteject=u;
    if(fail_ambiguous){fail_ambiguous=0;strcpy(statusbuf,SYSOUT_AMBIGUOUS_FILE_NAME);return 0;}
    strcpy(statusbuf,"00,OK");return 1;
}
static unsigned char softiec_long_mount(MountRecord *r){++ultcalls;ultdev=r->dev;ulteject=0;if(fail_native){fail_native=0;strcpy(statusbuf,"89,FAILED");return 0;}return 1;}
static void error(const char *s){if(!optionalheader){strcat(output,s);strcat(output,"\\n");}}
static void print(const char *fmt,...){char text[256];va_list a;va_start(a,fmt);vsnprintf(text,sizeof(text),fmt,a);va_end(a);strcat(output,text);}
static const char *drivename(unsigned char d){return d==8?"8":d==9?"9":"0";}
static const char *typename(unsigned char t){return t==CBM_T_DIR?"DIR":"SEQ";}
static void uppername(const char *s,char *d){while(*s)*d++=toupper(*s++);*d=0;}
static unsigned char yesno(const char *s){++prompts;return answer;}
static void channel_close(unsigned char n){++closed;}
static void channel_buffer(unsigned char n,unsigned char active){}
static unsigned char command(unsigned char d,const char *s){++commands;strcpy(last,s);if(failnew&&!strcmp(s,"cd:BAD.D64")){failnew=0;return 0;}return 1;}
#define POKE(a,b) ((void)0)
typedef struct {unsigned char type;} PartitionInfo;
static unsigned char parent_status, partition_type=1;
static unsigned char partition_info(unsigned char d,unsigned char n,PartitionInfo *info){
    info->type=partition_type;return n==255;
}
static unsigned char statuschannel(unsigned char d){return 15;}
static int channel_write(unsigned char lfn,const void *data,unsigned int length){
    static const unsigned char parent[]={0x43,0x44,':',0x5f};
    ++commands;
    return lfn==15&&length==sizeof(parent)&&!memcmp(data,parent,length)?length:0;
}
static unsigned char diskstatus(unsigned char d,unsigned char report){return parent_status;}
static unsigned char host_select(unsigned char d,const char *s,unsigned char m){if(!mount_bypass)return 0;strcpy(selected,s);return 1;}
static void nav_invalidate(void){sd_ready=0;}
static unsigned char directory_open(unsigned char f,unsigned char d){readat=0;return 0;}
static unsigned char directory_read(unsigned char f,struct DirectoryEntry *e){
    memset(e,0,sizeof(*e));if(!readat++){strcpy(e->name,"DISK");return 0;}
    if(readat==2){strcpy(e->name,"DOCS");e->type=CBM_T_DIR;return 0;}
    if(readat==3){strcpy(e->name,"INNER.D64");e->type=CBM_T_SEQ;return 0;}
    if(readat==4){strcpy(e->name,"GAME.D64");e->type=CBM_T_SEQ;return 0;}
    if(readat==5){strcpy(e->name,"NEXT.D81");e->type=CBM_T_SEQ;return 0;}
    if(readat==6){strcpy(e->name,"BAD.D64");e->type=CBM_T_SEQ;return 0;}
    if(readat==7){strcpy(e->name,"NewSD2IECDsk.D64");e->type=CBM_T_SEQ;return 0;}return 2;
}
static unsigned char path(const char *text,Path *p){
    char full[128],*slash;const char *q=text;p->dev=drive;
    if(text[0]>='0'&&text[0]<='9'&&strchr(text,':')){p->dev=atoi(text);q=strchr(text,':')+1;}
    if(*q==0x5c){full[0]=0;++q;}else strcpy(full,working[location_index(p->dev)]);
    if(*q){if(*full)strcat(full,"\\\\");strcat(full,q);}
    slash=strrchr(full,0x5c);p->name[0]=0;
    if(!*q)strcpy(p->dir,full);
    else {strcpy(p->name,slash?slash+1:full);if(slash)*slash=0;else full[0]=0;strcpy(p->dir,full);}
    return 1;
}
${functions('imagekind','imageformat','imagetype','mount_active','mount_geometry','mount_invalidate','mount_reset','close_media','sd_leave','sd_insert','image_entry','mount_select','mount_guard','target_device','mount_source','ultimate_insert','mountcmd','mount_restore')}
static void invoke(const char *name){argc=2;args[1]=name;output[0]=0;mountcmd(0);}
int main(void){
    const char native_image[]={68,117,97,108,32,83,73,68,32,84,101,115,116,46,100,54,52,0};
    if(imagekind(native_image)!=1)return 20;
    Path p;unsigned char n;
    if(sizeof(MountRecord)!=149||sizeof(mounts)+sizeof(mount_hostdir)!=575)return 1;
    if(imagekind("a.d64")!=1||imagekind("a.DNP")!=4||imagekind("a.DHD")!=7||imagekind("a.d64x"))return 2;
    if(strcmp(imagetype("a.D64",CBM_T_SEQ),"D64")||strcmp(imagetype("a.D64",CBM_T_DIR),"DIR"))return 3;
    strcpy(working[2],"@1\\\\GAMES");invoke("GAME.D64");
    if(mounts[0].dev!=9||strcmp(mounts[0].dir,"@1\\\\GAMES")||strcmp(mount_hostdir,"@1\\\\GAMES")||working[2][0]||mount_geometry(9)!=1||!strstr(output,"GAME.D64 mounted to drive 9"))return 4;
    if(!mount_select(9,"")||strcmp(selected,"@1\\\\GAMES"))return 5;
    if(!mount_select(9,"DOCS"))return 6;
    if(mount_select(9,"INNER.D64"))return 7;
    strcpy(working[2],"DOCS");answer=0;n=commands;invoke("NEXT.D81");
    if(commands!=n||strcmp(working[2],"DOCS")||strcmp(mounts[0].name,"GAME.D64"))return 8;
    n=prompts;argc=3;args[1]="/p";args[2]="NEXT.D81";mountcmd(0);
    if(prompts!=n)return 32;
    answer=1;
    if(mount_geometry(9)!=3||strcmp(mounts[0].dir,"@1\\\\GAMES")||working[2][0])return 9;
    memset(&command_target.slot.path,0xa5,sizeof(command_target.slot.path));
    failnew=1;args[1]="BAD.D64";args[2]="/P";output[0]=0;mountcmd(0);
    if(prompts!=n)return 33;
    if(strcmp(mounts[0].name,"NEXT.D81")||!strstr(output,"Cannot mount BAD.D64"))return 10;
    p.dev=9;strcpy(p.dir,"@1\\\\GAMES");strcpy(p.name,"NEXT.D81");
    if(!mount_guard(&p))return 11;
    argc=1;mountcmd(1);
    if(mount_active(9)||strcmp(working[2],"@1\\\\GAMES"))return 12;
    ultimate=1;drive=0;argc=3;args[1]="11:\\\\USB1\\\\FUN.D64";args[2]="8:";mountcmd(0);
    if(mounts[1].dev!=8||strcmp(mounts[1].dir,"USB1")||ultdev!=8||ulteject)return 13;
    p.dev=11;strcpy(p.dir,"USB1");strcpy(p.name,"FUN.D64");if(mount_guard(&p))return 17;
    mounts[1].name[0]=0;strcpy(mounts[1].name,"FUN.D64");mount_restore();
    if(ultcalls!=2)return 14;
    argc=2;args[1]="8:";mountcmd(1);if(mounts[1].dev||!ulteject)return 15;
    mounts[1].dev=8;ultimate=0;n=ultcalls;mount_restore();
    if(mounts[1].dev||ultcalls!=n)return 19;
    mount_reset();if(mount_active(9)||mounts[1].dev||mount_hostdir[0])return 16;
    drive=9;argc=1;n=commands;mountcmd(1);
    if(commands<n+2)return 18;
    parent_status=62;invoke("\\\\@1\\\\NEWSD2IECDSK.D64");
    if(mounts[0].dev!=9||strcmp(last,"cd:NewSD2IECDsk.D64")||
       !strstr(output,"NEWSD2IECDSK.D64 mounted"))return 28;
    parent_status=0;argc=1;mountcmd(1);
    if(mounts[0].dev)return 29;
    parent_status=74;invoke("\\\\@1\\\\NEWSD2IECDSK.D64");
    if(mounts[0].dev||!strstr(output,"Cannot mount NEWSD2IECDSK.D64"))return 30;
    parent_status=62;partition_type=2;invoke("\\\\@1\\\\NEWSD2IECDSK.D64");
    if(mounts[0].dev||!strstr(output,"Cannot mount NEWSD2IECDSK.D64"))return 31;
    parent_status=0;partition_type=1;
    ultimate=1;drive=0;argc=3;args[1]="11:\\\\USB1\\\\FUN.D64";args[2]="8:";
    fail_ambiguous=1;output[0]=0;mountcmd(0);
    if(mounts[1].dev||!strstr(output,SYSOUT_AMBIGUOUS_FILE_NAME)||strstr(output,"Cannot mount"))return 21;
    output[0]=0;mountcmd(0);if(mounts[1].dev!=8)return 22;
    fail_ambiguous=1;output[0]=0;mountcmd(0);
    if(mounts[1].dev!=8||strcmp(mounts[1].name,"FUN.D64")||!strstr(output,SYSOUT_AMBIGUOUS_FILE_NAME)||strstr(output,"Cannot mount"))return 23;
    args[1]="11:\\\\USB1\\\\Last Ninja 2, the [Side B].d64";output[0]=0;mountcmd(0);
    if(!(mounts[1].type&MOUNT_NATIVE)||strcmp(mounts[1].dir,"USB1\\\\Last Ninja 2, the [Side B].d64")||strcmp(mounts[1].name,"LAST NINJA 2, TH")||!strstr(output,"Last Ninja 2, the [Side B].d64 mounted"))return 24;
    n=ultcalls;mount_restore();if(ultcalls!=n+1||!(mounts[1].type&MOUNT_NATIVE))return 25;
    p.dev=11;strcpy(p.dir,"USB1");strcpy(p.name,"LAST NINJA 2, TH");if(mount_guard(&p))return 26;
    fail_native=1;args[1]="11:\\\\USB1\\\\Last Ninja 2, the [Side C].d64";output[0]=0;n=ultcalls;mountcmd(0);
    if(ultcalls!=n+2||strcmp(mounts[1].dir,"USB1\\\\Last Ninja 2, the [Side B].d64")||!strstr(output,"Cannot mount Last Ninja 2, the [Side C].d64"))return 27;
    answer=0;n=prompts;argc=4;args[1]="11:\\\\USB1\\\\UTILS\\\\NATIVE.D64";args[2]="8:";args[3]="/P";
    mountcmd(0);
    if(prompts!=n||mounts[1].dev!=8||strcmp(mounts[1].name,"NATIVE.D64")||strcmp(mounts[1].dir,"USB1\\\\UTILS"))return 34;
    n=ultcalls;args[3]="/X";output[0]=0;mountcmd(0);
    if(ultcalls!=n||!strstr(output,SYSOUT_SYNTAX_MOUNT))return 35;
    args[3]="/P";argquoted[3]=1;output[0]=0;mountcmd(0);
    if(ultcalls!=n||!strstr(output,SYSOUT_SYNTAX_MOUNT))return 36;
    argquoted[3]=0;argc=5;args[4]="/P";output[0]=0;mountcmd(0);
    if(ultcalls!=n||!strstr(output,SYSOUT_SYNTAX_MOUNT))return 37;
    argc=2;args[1]="/P";output[0]=0;mountcmd(1);
    if(ultcalls!=n||!strstr(output,SYSOUT_SYNTAX_UNMOUNT))return 38;
    return 0;
}
`);
require('./simulator')('build/test-mount-lifecycle.c',{mount:true});
console.log('PASS mount roots, replacement confirmation and rollback, source context, nested-image rejection, geometry, protection and Ultimate dispatch');
