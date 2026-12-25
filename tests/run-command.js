require('./setup');
const fs=require('fs');
const {fn,functions}=require('./source');
const harness=`
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../tests/location-fixture.h"
#include <ctype.h>
#include <time.h>
#define VERSION "test"
#define MCS_BUILD_NUMBER "test"
#define print(...) ((void)0)
#include "../src/sysout.h"
#define uctrlcmd() ((void)0)
#define callcmd() ((void)0)
#define batch_cache_clear() ((void)0)
#define POKE(a,b) ((void)0)
static unsigned char aborted,copysuppress,noseparators,cachevalid,drive,quit,echoon,reboot;
static int argc,reads,helpid=-1;
static unsigned char batching;
static int parameters,batchfail;
#define batch_parameters(i) (++parameters)
#define choicecmd(s) ((void)0)

static char *args[33];
static unsigned char rawparse[13], rawline[9];
static char parsebuf[98], line[65];
#define MAXARGS 33
#define rawset(a,b,c) ((void)0)
#define rawget(a,b) 0
static unsigned char argquoted[33];
static char output[100];
static struct {unsigned char dev; char name[17]; char dir[128]; unsigned char logical;} p1;
static unsigned char native_redirect;
static int stop(void) {return 0;}
static int path(const char *s,void *p) {
    const char *q=strchr(s,':');p1.dev=drive;
    if(q){p1.dev=s[0]-'0';s=q+1;}
    strcpy(p1.name,s);return 1;
}
static void outs(const char *s) {strcat(output,s);}
static void say(const char *s) {strcat(output,s);strcat(output,"\\n");}
static void newline(void) {strcat(output,"\\n");}
#define consoleout outs
#define consoleline newline
static void error(const char *s) {strcat(output,s);}
static int getch(void) {++reads;return 'X';}
static void help(int id) {helpid=id;}
static int commandid(const char *s) {return !stricmp(s,"CLS")?2:!stricmp(s,"RUN")?19:-1;}

#define volcmd(n) ((void)0)
#define clear() (++cleared)
#define copycmd(n) ((void)0)
#define delcmd() ((void)0)
#define dircmd() ((void)0)
#define diskcopycmd() ((void)0)
#define editcmd() ((void)0)
#define formatcmd() ((void)0)
#define labelcmd() ((void)0)
#define TSR_LISTENER 1
#define TSR_INVOKE 128
static unsigned char workspace[160],resident_events,messages;
static void resident_service(unsigned char op) {
    if(op==TSR_INVOKE) { ++messages;workspace[159]=1; }
}
#define typecmd(n) ((void)0)
#define renamecmd() ((void)0)

#define settingscmd(k,s) ((void)0)
#define setcmd(s) ((void)0)
#define keycmd(s) ((void)0)
#define findcmd() ((void)0)
#define diskinitcmd() ((void)0)
#define tapecopycmd() ((void)0)
#define attribcmd() ((void)0)
#define bootsplash(n) ((void)0)
static int launched, saved, batches, cleared, probes, fault, native;
static void native_run(char *command, unsigned char implicit, int found) {++native;}
static char launchname[17];
static unsigned char launchabsolute,launchlength,launchdevice;
static unsigned int launchaddress;
#define CBM_T_PRG 17
#define MAXFILES 4
static struct DirectoryEntry {char name[17];unsigned char type;} files[MAXFILES];
static unsigned char location_models[24],at,broken,closes,buffered;
static char diskcmd[64];
static int channel_open(char f,char d,char sa,const char *s) {
    at=buffered=0;
    return f!=6 || d!=8 || sa || broken==1;
}
#define channel_buffer(f,on) (buffered=(on))
#define channel_close(f) (++closes)
#define channel_read(f,p,n) (buffered?2:0)
static int directory_read(char f,struct DirectoryEntry *e) {
    if (++at==1) return 0;
    if (at==4) return broken==2?1:2;
    strcpy(e->name,at==2?"both.BAT":"both.EXE");
    e->type=at==2?16:CBM_T_PRG;
    return 0;
}
static int findfile(void *p) {
    ++probes;
    if (!stricmp(p1.name,"both.exe") || !stricmp(p1.name,"both.bat") ||
        !stricmp(p1.name,"program.exe") || !stricmp(p1.name,"data.exe") ||
        !stricmp(p1.name,"abcdefghijkl.exe") ||
        (!p1.dev && (!stricmp(p1.name,"cart.exe") || !stricmp(p1.name,"test.exe") ||
                     !stricmp(p1.name,"script.bat")))) return 0;
    if (!stricmp(p1.name,"broken.exe")) return -2;
    if(!strcmp(p1.name,"fault"))return -2;
    if(strcmp(p1.name,"program") && strcmp(p1.name,"two words") && strcmp(p1.name,"CLS") && strcmp(p1.name,"data") && stricmp(p1.name,"test.bat") && strcmp(p1.name,"two words.bat"))return -1;
    files[0].type=(!strcmp(p1.name,"data") || (strlen(p1.name)>=4 && !stricmp(p1.name+strlen(p1.name)-4,".bat")))?16:CBM_T_PRG;
    return 0;
}
static int runbatch(unsigned char type) {++batches;return !batchfail;}
static int session_run(void) {++saved;return !fault;}
static int cart_launch(const char *s,unsigned char a,unsigned int n) {++launched;return 1;}
static void launch(void) {++launched;}
${functions('command_scan','command_match')}
#define shell_beep(ms) ((void)0)
${functions('filename','tokenize','command_lookup','runcmd','executecommand')}

static void run(const char *s) {
    strcpy(line,s);output[0]=0;launched=saved=batches=cleared=probes=fault=parameters=native=0;
    cachevalid=1;launchabsolute=1;launchname[0]=0;
    executecommand(line);
}
int main(void) {
    run("program");
    if(launched!=1 || saved!=1 || probes!=1 || launchabsolute || strcmp(launchname,"program") || !cachevalid)return 1;
    run("RUN program");
    if(launched!=1 || saved!=1 || launchabsolute || cachevalid)return 2;
    run("8:program");
    if(launched!=1 || launchdevice!=8 || drive)return 3;
    run("\\"two words\\"");
    if(launched!=1 || strcmp(launchname,"two words"))return 4;
    run("data");
    if(launched || saved || !strstr(output,SYSOUT_BAD_CMD_OR_FILE_NAME))return 5;
    run("missing");
    if(launched || saved || !strstr(output,SYSOUT_BAD_CMD_OR_FILE_NAME))return 6;
    run("CLS");
    if(cleared!=1 || probes || launched)return 7;
    run("program /A 8192");
    if(probes!=1 || launched || native || !strstr(output,SYSOUT_BAD_CMD_OR_FILE_NAME))return 8;
    run("RUN program /A 8192");
    if(launched!=1 || !launchabsolute || launchaddress!=8192)return 9;
    run("RUN program /A 1");
    if(launched || saved)return 10;
    run("RUN test.bat");
    if(batches!=1 || launched)return 11;
    run("8:");
    if(drive!=8 || launched || probes)return 12;
    run("fault");
    if(launched || saved || output[0])return 13;
    strcpy(line,"program");fault=1;launched=saved=0;executecommand(line);
    if(launched || saved!=1)return 14;
    run("test.bat");
    if(batches!=1 || launched || saved || probes!=1)return 15;
    run("8:test.bat");
    if(batches!=1 || p1.dev!=8 || launched || saved)return 16;
    run("\\"two words.bat\\"");
    if(batches!=1 || launched || strcmp(p1.name,"two words.bat"))return 17;
    run("test.BAT");
    if(batches!=1 || launched)return 18;
    run("missing.bat");
    if(batches || launched || !strstr(output,SYSOUT_BAD_CMD_OR_FILE_NAME))return 19;
    run("test.bat /A 8192");
    if(batches!=1 || launched)return 20;
    run("RUN test.bat /A 8192");
    if(batches!=1 || launched)return 21;
    batching=1;run("test.bat");
    if(batches!=1 || parameters!=1 || output[0])return 22;
    run("RUN test.bat");
    if(batches!=1 || parameters!=1 || output[0])return 23;
    batchfail=1;run("test.bat");
    if(batches!=1 || parameters)return 24;
    run("8:test.exe");
    if(native!=1 || saved || launched)return 25;
    run("RUN TEST.EXE");
    if(native!=1 || saved || launched)return 26;
    run("RUN test.exe /A 8192");
    if(native || saved || launched || !output[0])return 27;
    batchfail=0;drive=8;batching=0;
    run("both hello");
    if(!native || batches || probes!=2 || strcmp(args[0],"both") || strcmp(args[1],"hello"))return 28;
    run("RUN test one");
    if(!batches || native || probes!=3 || p1.dev!=8)return 29;
    run("cart");
    if(!native || p1.dev || drive!=8 || probes!=4)return 30;
    run("script");
    if(!batches || p1.dev || drive!=8 || probes!=5)return 31;
    run("8:cart");
    if(native || probes!=3 || !strstr(output,SYSOUT_BAD_CMD_OR_FILE_NAME))return 32;
    run("broken");
    if(native || batches || probes!=2 || output[0])return 33;
    run("abcdefghijkl");
    if(!native || probes!=2 || strlen(p1.name)!=16)return 34;
    run("abcdefghijklm");
    if(native || probes!=1 || !strstr(output,SYSOUT_BAD_CMD_OR_FILE_NAME))return 35;
    run("no.ext");
    if(native || probes!=1)return 36;
    run("data");
    if(native || launched || probes!=1)return 37;
    native_redirect=1;
    run("program");
    if(launched || saved || !strstr(output,SYSOUT_REDIR_NOT_SUPPORTED))return 38;
    run("test");
    if(batches || native || !strstr(output,SYSOUT_REDIR_NOT_SUPPORTED))return 39;
    run("cart");
    if(!native || p1.dev || drive!=8)return 40;
    native_redirect=0;
    run("0:missing");
    if(probes!=3)return 41;
    run("RUN missing");
    if(probes!=5 || !strstr(output,SYSOUT_FILE_NOT_FOUND))return 42;
    location_models[1]=DRIVE_1541II;
    run("RUN both");
    if(!native || batches || probes || closes!=1 || strcmp(diskcmd,"$0:both*") || cachevalid)return 43;
    strcpy(p1.name,"both.EXE");
    if(command_scan(0)!=2 || strcmp(diskcmd,"$0:both.EXE") || command_match(2)!=1)return 44;
    broken=1;run("RUN cart");
    if(native || !output[0] || probes || closes!=3)return 45;
    broken=2;run("RUN both");
    if(native || batches || !output[0] || probes || closes!=4)return 46;
    location_models[1]=DRIVE_1581;
    run("RUN both");
    if(!native || probes!=2 || closes!=4)return 47;
    resident_events=TSR_LISTENER;
    run("both");
    if(messages!=1 || native || probes || batches)return 48;
    run("CLS");
    if(messages!=1 || !cleared)return 49;
    run("RUN both");
    if(messages!=1 || !native)return 50;
    native_redirect=1;
    run("both");
    if(messages!=1 || !native)return 51;
    return 0;
}
`;
fs.writeFileSync('build/test-run-command.c',harness);
require('./simulator')('build/test-run-command.c');
console.log('PASS implicit PRG/batch dispatch, built-in precedence, quotes/devices, data/missing rejection, explicit RUN /A, batches and failed session save');
