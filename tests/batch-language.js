// Execute the production interpreter and expansion code on the 6502. Commands
// deliberately trash shared state between yields, as real shell commands do.
require('./setup');
const withChains=process.argv.includes('--chains');
const withCalls=withChains||process.argv.includes('--calls');
const fixture=withChains?'build/test-batch-chains.c':withCalls?'build/test-batch-calls.c':'build/test-batch-language.c';
const fs = require('fs'), {functions} = require('./source');
const memoryHeader=fs.readFileSync('src/memory.h','utf8').split('void ram_read')[0]+'\n#endif\n';
const arena=fs.readFileSync('src/memory.c','utf8').slice(fs.readFileSync('src/memory.c','utf8').indexOf('MemoryBlock *memory_blocks')).replace(/\bbank_/g,'').replace(/^#pragma (code|data).*$/gm,'');
const production = (withCalls?['batch', 'expand', 'call']:['batch','expand']).map(name => fs.readFileSync('src/' + name + '.c', 'utf8')
    .replace('#include "core.h"', '').replace(/^#pragma (code|data).*$/gm, '')
    .replace(/\bbank_/g, '')).join('\n');
fs.writeFileSync(fixture, `
#pragma heapsize(0)
#pragma stacksize(2048)
/* Keep fixture call frames outside the real $8000-$9FFF user arena. */
#pragma region(fixturestack, 0xc800, 0xd000, , , {stack})
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "../src/datetime.h"
#define LINE 128
#define PATHSIZE 128
#define VERSION "2.2"
#define native_variable(busy) shell_expand(0,busy,0,0)
#define MCS_BUILD_NUMBER "12345.6"
char locale_code[7]="INT";
static unsigned char startupdevice=9, previous_status=42;
#define CH_STOP 3
#define CBM_T_DIR 20
#define CBM_T_CBM 21
#define CBM_T_DEL 0
#define CBM_T_SEQ 16
#define CBM_T_REL 19
#define MAXARGS 33
typedef struct Path { unsigned char dev; char name[17], dir[128]; unsigned char logical; } Path;
typedef struct Entry { char name[17]; unsigned int blocks; unsigned char type; } Entry;
typedef struct HostCursor { unsigned char dev,lfn,model,partitions,done,dates; } HostCursor;
struct DirectoryEntry {char name[17];unsigned int size;unsigned char type,access,remainder;DateTime modified;};
${memoryHeader}
#include "../src/batch.h"
/* Fixture devices are 0, 8 and 9; leave the real user arena untouched. */
static char batchstorage[1025], *batch=batchstorage, line[LINE], working[3][128], output[2048], diagnostic[100];
static unsigned char batching, batchstop, aborted, echoon, drive=8, errorlevel, rawline[16];
static unsigned int batchpos, batchlen, count, yields, beeps, scans;
static Path p1;
static Entry directory_entries[4];
static char env[33], keys[128];
static unsigned char keypos;
static unsigned char optionalheader,argc,argquoted[MAXARGS],rawparse[(LINE+MAXARGS+7)/8];
static char parsebuf[LINE+MAXARGS],*args[MAXARGS];
static unsigned char probe_host,probe_fail,probe_header,scriptdev=8;
static unsigned int probe_pos,probe_total=4,probe_opened,probe_closed;
static unsigned char clockgood, clockreads;
static unsigned char stopbeep, stoplist;
static void error(const char *s) {if(optionalheader)return; errorlevel=1; strcpy(diagnostic,s); }
static int stop(void) {return 0;}
static void batchcheck(void) {batchstop=aborted=0;}
static void showprompt(void) {}
static void say(const char *s) {strcat(output,s);strcat(output,"|");}
static void consoleout(const char *s) {strcat(output,s);}
static void consoleline(void) {strcat(output,"|");}
static int getch(void) {return keys[keypos++];}
void shell_beep(unsigned int ms) {++beeps;if(stopbeep)batchstop=aborted=1;}
static const char *drivename(unsigned char d) {return d==8?"8":"9";}
static unsigned char location_index(unsigned char d) {return d-7;}
static unsigned char subst_find(unsigned char d) {return 0;}
static void subst_cwd(unsigned char d,char *dst) {strcpy(dst,working[d?d-7:0]);}
static void displaypath(unsigned char d,const char *p,char *out) {strcpy(out,p);}
static void pathdisplay(const Path *p,char *out) {strcpy(out,p->dir);}
static char *envget(const char *name) {return !strcmp(name,"V")&&*env?env:(char *)0;}
unsigned char clock_snapshot(DateTime *dt) {++clockreads; return clockgood;}
void date_format(const DateTime *dt,char *out) {strcpy(out,"DATE");}
void time_format(const DateTime *dt,char *out) {strcpy(out,"TIME");}
void filename(const char *s,char *d);
static unsigned char path(const char *s,Path *p) {
    if(probe_fail==1){error("Bad path");return 0;}
    const char *slash=strrchr(s,92);p->dev=p->logical=scriptdev;p->dir[0]=0;
    strcpy(p->name,slash?slash+1:s);return 1;
}
static unsigned char host_device(unsigned char d) {return probe_host;}
static unsigned char drivemodel(unsigned char d,unsigned char report) {return 1;}
static unsigned char drivemode(unsigned char d,unsigned char mode) {return 1;}
static unsigned char location_select(unsigned char d,const char *dir) {
    if(probe_fail==2){error("Missing directory");return 0;}return 1;
}
static unsigned char directory_open(char f,char d) {
    ++probe_opened;probe_pos=0;probe_header=1;return probe_fail==3||f!=4;
}
static unsigned char stream_next(struct DirectoryEntry *entry) {
    if(probe_fail==4){error("Read error");return 1;}
    if(probe_pos==probe_total)return 2;
    entry->type=CBM_T_SEQ;entry->access=1;
    if(probe_total>4)strcpy(entry->name,probe_pos==probe_total-1?"LAST.TXT":"OTHER");
    else if(!probe_pos)strcpy(entry->name,"A.TXT");
    else if(probe_pos==1){strcpy(entry->name,"FOLDER");entry->type=CBM_T_DIR;}
    else if(probe_pos==2)strcpy(entry->name,"TWO WORDS.TXT");
    else strcpy(entry->name,"C.TXT");
    ++probe_pos;return 0;
}
static unsigned char directory_read(char f,struct DirectoryEntry *entry) {
    if(probe_header){probe_header=0;return probe_fail==4?1:0;}return stream_next(entry);
}
static void channel_close(unsigned char f) {++probe_closed;}
static unsigned char host_open(const Path *p,HostCursor *cursor,unsigned char f,unsigned char hidden) {
    ++probe_opened;probe_pos=0;cursor->lfn=f;cursor->done=probe_fail==3||f!=4;return !cursor->done;
}
static unsigned char host_next(HostCursor *cursor,struct DirectoryEntry *entry) {
    unsigned char r=stream_next(entry);if(r){cursor->done=1;channel_close(cursor->lfn);}return r;
}
static unsigned char location_list(unsigned char d,const char *dir) {
    if(stoplist){stoplist=0;batchstop=aborted=1;return 0;}
    ++scans;count=4;
    strcpy(directory_entries[0].name,"C.TXT");directory_entries[0].type=16;
    strcpy(directory_entries[1].name,"A.TXT");directory_entries[1].type=16;
    strcpy(directory_entries[2].name,"B.TXT");directory_entries[2].type=20;
    strcpy(directory_entries[3].name,"D.PRG");directory_entries[3].type=17;
    ${withCalls?'for(unsigned char i=0;i<4;++i)filename(directory_entries[i].name,directory_entries[i].name);':''}
    return 1;
}
${functions('rawget', 'rawset', 'uppername', 'filename', 'match', 'tokenize')}

static struct {const char *name,*source;} scripts[5];
static const char *loaded;
static unsigned int filepos,fileopens;
#define openreadtype(p,f,t) openread(p,f)
static int openread(const Path *p,unsigned char f){unsigned char i;for(i=0;i<5;++i)if(scripts[i].name&&!stricmp(p->name,scripts[i].name)){loaded=scripts[i].source;filepos=0;++fileopens;return 1;}error(SYSOUT_FILE_NOT_FOUND);return 0;}
static int readio(unsigned char f,void *dst,unsigned int n){unsigned int left=strlen(loaded)-filepos;if(n>left)n=left;memcpy(dst,loaded+filepos,n);filepos+=n;return n;}
static char io[256];
${withCalls?arena:"int batch_return(void) {return 0;}"}
${production}
static unsigned char run(const char *script) {
    strcpy(batch,script);batchlen=strlen(batch);batchpos=0;
    strcpy(p1.name,"TEST.BAT");batch_reset();batching=1;
    output[0]=diagnostic[0]=0;yields=0;
    while(batching || batchdepth) {
        if(!batch_next())continue;
        if(++yields>100)return 0;
        if(!strncmp(line,"SET V=",6))strcpy(env,line+6);
        else if(!strcmp(line,"FAIL"))errorlevel=1;
        else {say(line);errorlevel=0;}
        memset(directory_entries,0x55,sizeof(directory_entries));count=0;
    }
    return !*diagnostic;
}
static int call_run(const char *script){
    memory_reset();scripts[0].name="ROOT.BAT";scripts[0].source=script;filename("ROOT.BAT",p1.name);p1.dev=scriptdev=0;p1.dir[0]=0;
    batching=batchdepth=batchstop=aborted=0;echoon=0;fileopens=yields=0;output[0]=diagnostic[0]=0;
    strcpy(line,"ROOT.BAT ORIGINAL");runbatch(0);batch_parameters(1);
    while(batching||batchdepth){
        if(!batch_next())continue;if(++yields>500)return 0;
        if(!strnicmp(line,"CALL ",5)){tokenize(line);callcmd();}
        else if(!strnicmp(line,"RUN ",4)){tokenize(line);if(path(args[1],&p1)&&runbatch(0))batch_parameters(0);}
        else if(!strncmp(line,"SET V=",6)){strcpy(env,line+6);errorlevel=0;}
        else if(!strcmp(line,"FAIL"))errorlevel=1;
        else if(tokenize(line)&&argc&&strlen(args[0])>=4&&!stricmp(args[0]+strlen(args[0])-4,".BAT")){if(path(args[0],&p1)&&runbatch(0))batch_parameters(1);}
        else {say(line);errorlevel=0;}
    }
    batch_release();return memory_free()==WORKSPACE_SIZE;
}
#define CHECK(n,c) if(!(c)){printf("FAIL %u %s\\n",n,diagnostic);return n;}
int main(void) {
    char text[1025];unsigned int i;
    strcpy(working[1],"GAMES");strcpy(env,"VALUE");errorlevel=7;
    CHECK(1,shell_expand("%errorlevel%/%DRIVE%/%CD%/%VER%/%V%/%DATE%/%TIME%/%MISSING%",strlen("%errorlevel%/%DRIVE%/%CD%/%VER%/%V%/%DATE%/%TIME%/%MISSING%"),text,sizeof(text)));
    CHECK(2,!strcmp(text,"7/8/8:\\\\GAMES/2.2/VALUE///")&&errorlevel==7);
    strcpy(line,"%BUILD%/%COUNTRY%/%BOOTDRIVE%/%CWD%");
    CHECK(90,shell_expand(line,strlen(line),text,sizeof(text))&&!strcmp(text,"12345.6/INT/9/\\\\GAMES"));
    strcpy(io,"ERRORLEVEL");CHECK(91,!native_variable(0)&&!strcmp(io,"42"));
    strcpy(io,"DATE");CHECK(92,native_variable(1)==8);
    strcpy(io,"MISSING");CHECK(93,native_variable(1)==2);
    strcpy(working[1],"@2");
    strcpy(io,"CD");CHECK(101,native_variable(1)==8);
    strcpy(io,"CWD");CHECK(102,!native_variable(1)&&!strcmp(io,"\\\\@2"));
    strcpy(io,"CD");CHECK(103,!native_variable(0)&&!strcmp(io,"8:\\\\@2"));
    strcpy(working[1],"GAMES");
    strcpy(line,"TEST.BAT one \\"two words\\" /C:ABC");batching=1;batch_parameters(1);
    CHECK(3,shell_expand("%0|%1|%2|%3|%9",strlen("%0|%1|%2|%3|%9"),text,sizeof(text)));
    CHECK(4,!strcmp(text,"TEST.BAT|one|\\"two words\\"|/C:ABC|"));
    CHECK(5,run("@ECHO OFF\\r: comment (ignored)\\rIF \\"a\\"==\\"a\\" ECHO YES\\rIF NOT x==x ECHO NO\\r"));
    CHECK(6,strstr(output,"ECHO YES|")&&!strstr(output,"ECHO NO|"));
    strcpy(env,"BEFORE");
    CHECK(7,run("IF x==x (\\rSET V=AFTER\\rECHO %V%\\r) ELSE (\\rECHO WRONG\\r)\\rECHO %V%\\r"));
    CHECK(8,!strcmp(output,"ECHO BEFORE|ECHO AFTER|"));
    CHECK(9,run("FAIL\\rIF ERRORLEVEL 2 ECHO NO\\rIF ERRORLEVEL 1 GOTO ANSWER1\\rECHO NO\\r:answer1\\rEXIT\\rECHO NO\\r"));
    CHECK(10,!*output&&errorlevel==1);
    CHECK(11,run("GOTO answer%ERRORLEVEL%\\r:answer1\\rEXIT 25\\r"));
    CHECK(12,errorlevel==25);
    CHECK(13,run("GOTO LONGNAMEzzz\\rECHO NO\\r:LONGNAMEabc\\rEXIT 42\\r"));
    CHECK(14,errorlevel==42);
    CHECK(15,!run("GOTO MISSING\\r")&&!strcmp(diagnostic,"Label not found"));
    CHECK(16,run("FOR %%f IN (A B) DO (\\rIF \\"%%f\\"==\\"A\\" ECHO %%f\\r)\\r"));
    CHECK(17,!strcmp(output,"ECHO A|"));
    CHECK(18,run("FOR %%f IN (\\\\*.TXT) DO TYPE %%f\\r"));
    CHECK(19,!strcmp(output,"TYPE \\\\A.TXT|TYPE \\\\C.TXT|")&&scans>=3);
    CHECK(20,run("FOR %%a IN (1 2) DO ECHO %%a\\rFOR %%b IN (X Y) DO ECHO %%b\\r"));
    CHECK(21,!strcmp(output,"ECHO 1|ECHO 2|ECHO X|ECHO Y|"));
    CHECK(22,run("FOR %%a IN (1 2) DO GOTO END\\rECHO NO\\r:END\\rEXIT 9\\r")&&!*output&&errorlevel==9);
    CHECK(23,!run("FOR %f IN (*) DO ECHO %f\\r"));
    CHECK(24,!run("IF x==x (\\rECHO NO\\r"));
    for(i=0;i<1024;++i)text[i]='X';text[1024]=0;
    CHECK(25,!shell_expand(text,1024,line,LINE));
    output[0]=0;strcpy(keys,"zB");keypos=beeps=0;choicecmd("/C:ABC Which option");
    CHECK(26,!strcmp(output,"Which option [A,B,C]?B|")&&errorlevel==2&&beeps==1);
    output[0]=0;strcpy(keys,"aA");keypos=beeps=0;choicecmd("/C:A /N /S Pick");
    CHECK(27,!strcmp(output,"PickA|")&&errorlevel==1&&beeps==1);
    keys[0]=3;keypos=0;choicecmd("");CHECK(28,errorlevel==0);
    choicecmd("/C:");CHECK(29,errorlevel==255);
    CHECK(30,run("IF NOT x==x (\\rECHO NO\\r) ELSE (\\rIF x==x (\\rECHO YES\\r)\\r)\\r"));
    CHECK(31,!strcmp(output,"ECHO YES|"));
    CHECK(32,run("IF x==y ECHO NO ELSE (ECHO YES)\\r")&&!*output);
    CHECK(33,run("IF x==x (\\rREM ignored ( \\\"\\r: ignored )\\rECHO YES\\r)\\r")&&!strcmp(output,"ECHO YES|"));
    CHECK(34,!run("FOR %%a IN (1) DO FOR %%b IN (2) DO ECHO NO\\r")&&!strcmp(diagnostic,"Too many nested FOR commands"));
    CHECK(35,run("IF x==x ECHO NO ELSE\\r")&&!strcmp(output,"ECHO NO ELSE|"));
    clockreads=0;
    CHECK(130,shell_expand("%BOOTDATE%/%BOOTTIME%",21,text,sizeof(text))&&!strcmp(text,"/")&&!clockreads);
    boot_time.year=2026;
    CHECK(131,shell_expand("%BOOTDATE%/%BOOTTIME%",21,text,sizeof(text))&&!strcmp(text,"DATE/TIME")&&!clockreads);
    clockgood=1;clockreads=0;errorlevel=73;
    CHECK(36,shell_expand("%DATE%/%TIME%",13,text,sizeof(text))&&!strcmp(text,"DATE/TIME")&&clockreads==1&&errorlevel==73);
    strcpy(env,"%ERRORLEVEL%");
    CHECK(37,shell_expand("%V%",3,text,sizeof(text))&&!strcmp(text,"%ERRORLEVEL%"));
    CHECK(38,run("ECHO text (\\rECHO \\\"unclosed\\r")&&!strcmp(output,"ECHO text (|ECHO \\\"unclosed|"));
    errorlevel=3;
    CHECK(39,run("FOR %%n IN (2) DO IF ERRORLEVEL %%n EXIT %%n\\r")&&errorlevel==2);
    stopbeep=1;strcpy(keys,"zA");keypos=0;choicecmd("/C:A");
    CHECK(40,errorlevel==0&&keypos==1);stopbeep=batchstop=aborted=0;
    stoplist=1;
    CHECK(41,run("FOR %%f IN (*.TXT) DO ECHO NO\\rECHO CONTINUED\\r")&&!strcmp(output,"ECHO CONTINUED|"));
    CHECK(42,run("IF x==x IF y==z (ECHO NO) ELSE (ECHO INNER)\\r")&&!strcmp(output,"ECHO INNER|"));
    /* The expanded statement cap includes a whole block, and its terminator
     * must fit separately. A long source file can still contain many short statements. */
    strcpy(text,"IF x==x (\\rREM ");i=strlen(text);
    while(i<BATCHTEXT-strlen("\\rECHO YES\\r)"))text[i++]='X';
    strcpy(text+i,"\\rECHO YES\\r)");
    CHECK(43,strlen(text)==BATCHTEXT&&run(text)&&!strcmp(output,"ECHO YES|"));
    strcat(text," ");
    CHECK(44,!run(text)&&!*output&&!strcmp(diagnostic,SYSOUT_BATCH_CMD_TOO_LONG));
    strcpy(env,"01234567890123456789012345678901");
    CHECK(45,!run("IF x==x (\\rREM %V%%V%%V%%V%%V%%V%%V%%V%\\rECHO NO\\r)\\r")&&!*output);
    text[0]=0;
    for(i=0;i<40;++i)strcat(text,"ECHO YES\\r");
    CHECK(46,strlen(text)>BATCHTEXT&&run(text)&&yields==40);
    CHECK(102,run("REM a > b\\rREM > empty\\r@REM >> other\\r")&&!strcmp(output,"REM > empty|REM >> other|"));
    CHECK(47,run("IF x==x (\\rFOR %%a IN (1 2) DO ECHO %%a\\rFOR %%b IN (X Y) DO ECHO %%b\\r)\\r")&&!strcmp(output,"ECHO 1|ECHO 2|ECHO X|ECHO Y|"));
    CHECK(48,run("IF EXIST A.TXT ECHO YES\\rIF NOT EXIST MISSING ECHO MISSING\\rIF EXIST MISSING ECHO NO\\r")&&!strcmp(output,"ECHO YES|ECHO MISSING|"));
    CHECK(49,run("IF EXIST \\\"TWO WORDS.TXT\\" (ECHO QUOTED) ELSE (ECHO NO)\\r")&&!strcmp(output,"ECHO QUOTED|"));
    strcpy(env,"A.TXT");
    CHECK(50,run("IF EXIST %V% ECHO VARIABLE\\rFOR %%f IN (A.TXT MISSING) DO IF EXIST %%f ECHO %%f\\r")&&!strcmp(output,"ECHO VARIABLE|ECHO A.TXT|"));
    CHECK(51,run("IF EXIST *.TXT ECHO WILD\\rIF EXIST FOLDER ECHO NO\\rIF EXIST \\\"\\" ECHO NO\\r")&&!strcmp(output,"ECHO WILD|"));
    errorlevel=73;
    CHECK(52,run("IF EXIST MISSING ECHO NO\\rEXIT\\r")&&errorlevel==73&&!*diagnostic);
    for(i=1;i<=4;++i){probe_fail=i;errorlevel=71;
        CHECK(53,run("IF EXIST A.TXT ECHO NO\\rEXIT\\r")&&errorlevel==71&&!optionalheader&&!*output);}
    probe_fail=0;probe_opened=probe_closed=0;
    CHECK(54,run("IF EXIST A.TXT EXIT 17\\r")&&probe_opened==1&&probe_closed==1);
    probe_host=1;probe_opened=probe_closed=0;
    CHECK(55,run("IF EXIST A.TXT ECHO HOST\\rIF NOT EXIST ABSENT ECHO ABSENT\\r")&&!strcmp(output,"ECHO HOST|ECHO ABSENT|")&&probe_opened==2&&probe_closed==2);
    probe_total=1001;
    CHECK(56,run("IF EXIST LAST.* ECHO LAST\\r")&&!strcmp(output,"ECHO LAST|"));
    probe_host=0;
    CHECK(57,run("IF EXIST LAST.* ECHO LAST\\r")&&!strcmp(output,"ECHO LAST|"));
    probe_total=4;
    CHECK(58,!run("IF EXIST\\r"));
    output[0]=0;strcpy(keys,"Aa");keypos=beeps=0;choicecmd("/C:a /S /N Lower");
    CHECK(59,errorlevel==1&&beeps==1&&keypos==2&&!strcmp(output,"Lowera|"));
    output[0]=0;strcpy(keys,"A");keypos=beeps=0;choicecmd("/S /C:aA Mixed");
    CHECK(60,errorlevel==2&&!beeps&&!strcmp(output,"Mixed [a,A]?A|"));
    output[0]=0;strcpy(keys,"A");keypos=beeps=0;choicecmd("/C:a Lower");
    CHECK(61,errorlevel==1&&!beeps&&!strcmp(output,"Lower [A]?A|"));
    output[0]=0;strcpy(keys,"a");keypos=beeps=0;choicecmd("/C:A Upper");
    CHECK(62,errorlevel==1&&!beeps);
    probe_host=1;probe_fail=4;probe_opened=probe_closed=0;errorlevel=69;
    CHECK(63,run("IF EXIST A.TXT ECHO NO\\rEXIT\\r")&&errorlevel==69&&!*output&&!*diagnostic&&probe_opened==1&&probe_closed==1);
    probe_host=probe_fail=0;
    CHECK(64,run("FOR %%f IN (\\\\*.TXT) DO IF EXIST %%f ECHO %%f\\r")&&!strcmp(output,"ECHO \\\\A.TXT|ECHO \\\\C.TXT|"));
    strcpy(batchtext,"IF EXIST A.TXT ECHO AFTER-STOP");batch_begin();batching=0;aborted=1;
    CHECK(65,batch_next()&&!aborted&&!strcmp(line,"ECHO AFTER-STOP"));
    strcpy(batchtext,"GOTO MISSING");batch_begin();batching=0;errorlevel=73;diagnostic[0]=output[0]=0;
    CHECK(66,!batch_next()&&errorlevel==73&&!*diagnostic&&!*output&&!batchdepth);
    strcpy(batchtext,"EXIT");batch_begin();batching=0;errorlevel=73;diagnostic[0]=output[0]=0;
    CHECK(67,!batch_next()&&errorlevel==73&&!*diagnostic&&!*output&&!batchdepth);
    strcpy(batchtext,"EXIT 19");batch_begin();batching=0;
    CHECK(68,!batch_next()&&errorlevel==73&&!*diagnostic&&!*output&&!batchdepth);
    strcpy(batchtext,"EXIT /B 19");batch_begin();batching=0;
    CHECK(86,!batch_next()&&errorlevel==73&&!*diagnostic&&!*output&&!batchdepth);
    CHECK(87,run("FAIL\\rEXIT /b\\rECHO WRONG\\r")&&errorlevel==1&&!*output);
    CHECK(88,run("EXIT /B 19\\rECHO WRONG\\r")&&errorlevel==19&&!*output);
    CHECK(89,!run("EXIT /B 256\\rECHO WRONG\\r")&&!*output&&!strcmp(diagnostic,SYSOUT_SYNTAX_ERR));
    CHECK(90,!run("EXIT /B 19 extra\\rECHO WRONG\\r")&&!*output&&!strcmp(diagnostic,SYSOUT_SYNTAX_ERR));
    scripts[1].name="CHILD.BAT";scripts[1].source="ECHO CHILD=%1,%2,%9\\rEXIT /B 23\\r";
    CHECK(69,call_run("CALL CHILD.BAT one \\"two words\\"\\rIF ERRORLEVEL 23 ECHO CODE-OK\\rECHO PARENT=%1\\rCALL CHILD AGAIN\\r")&&!*diagnostic);
    CHECK(70,strstr(output,"ECHO CHILD=one,\\"two words\\",|")&&strstr(output,"ECHO CODE-OK|")&&strstr(output,"ECHO PARENT=ORIGINAL|")&&fileopens==2);
    scripts[1].source="SET V=AFTER\\rFOR %%a IN (X Y) DO ECHO CHILD=%%a\\r";
    CHECK(71,call_run("SET V=BEFORE\\rIF x==x (\\rCALL CHILD.BAT\\rECHO FROZEN=%V%\\r)\\rECHO LIVE=%V%\\rFOR %%a IN (A B) DO (\\rCALL CHILD.BAT\\rECHO PARENT=%%a\\r)\\r")&&!*diagnostic);
    CHECK(72,strstr(output,"ECHO FROZEN=BEFORE|")&&strstr(output,"ECHO LIVE=AFTER|")&&strstr(output,"ECHO PARENT=A|")&&strstr(output,"ECHO PARENT=B|")&&fileopens==2);
    CHECK(73,call_run("CALL MISSING.BAT\\rIF ERRORLEVEL 1 ECHO CAUGHT\\rECHO CONTINUED\\r")&&strstr(output,"ECHO CAUGHT|")&&strstr(output,"ECHO CONTINUED|"));
    CHECK(74,call_run("CALL ROOT.BAT\\rEXIT /B\\r")&&!strcmp(diagnostic,SYSOUT_OUT_OF_MEMORY)&&fileopens==1);
    scripts[1].source="IF x==x (\\r";
    CHECK(75,call_run("CALL CHILD.BAT\\rECHO WRONG\\r")&&!strcmp(diagnostic,SYSOUT_SYNTAX_ERR)&&!strstr(output,"WRONG"));
    scripts[1].source="FOR %%f IN (X Y) DO ECHO CHILD=%%f\\r";
    CHECK(78,call_run("FOR %%f IN (*.TXT) DO (\\rCALL CHILD.BAT %%f\\rECHO PARENT=%%f\\r)\\r")&&!*diagnostic&&strstr(output,"ECHO PARENT="));
    filename("A.TXT",text);CHECK(79,strstr(output,text));filename("C.TXT",text);CHECK(80,strstr(output,text));
    scripts[1].source="IF x==x )\\r";
    CHECK(76,call_run("CALL CHILD.BAT\\rECHO WRONG\\r")&&!strcmp(diagnostic,SYSOUT_SYNTAX_ERR)&&!strstr(output,"WRONG"));
    memset(text,'X',300);text[300]=0;scripts[1].source=text;
    CHECK(77,call_run("CALL CHILD.BAT\\rECHO WRONG\\r")&&!strcmp(diagnostic,SYSOUT_BATCH_CMD_TOO_LONG)&&!strstr(output,"WRONG"));
    scripts[1].source="EXIT 37\\rECHO WRONG\\r";
    CHECK(91,call_run("CALL CHILD.BAT\\rECHO WRONG\\r")&&!*diagnostic&&!*output&&errorlevel==37);
    scripts[1].source="FAIL\\rEXIT\\rECHO WRONG\\r";
    CHECK(92,call_run("CALL CHILD.BAT\\rECHO WRONG\\r")&&!*diagnostic&&!*output&&errorlevel==1);
    scripts[1].source="FAIL\\rEXIT /b\\rECHO WRONG\\r";
    CHECK(93,call_run("CALL CHILD.BAT\\rIF ERRORLEVEL 1 ECHO CAUGHT\\r")&&!*diagnostic&&!strcmp(output,"ECHO CAUGHT|"));
    scripts[1].source="FAIL\\rEXIT /B 0\\rECHO WRONG\\r";
    CHECK(94,call_run("CALL CHILD.BAT\\rIF NOT ERRORLEVEL 1 ECHO ZERO\\r")&&!*diagnostic&&!strcmp(output,"ECHO ZERO|"));
    scripts[1].source="EXIT /B invalid\\rECHO WRONG\\r";
    CHECK(95,call_run("CALL CHILD.BAT\\rECHO WRONG\\r")&&!strcmp(diagnostic,SYSOUT_SYNTAX_ERR)&&!*output);
    scripts[1].source="CALL GRAND.BAT\\rECHO WRONG\\r";
    scripts[2].name="GRAND.BAT";scripts[2].source="FOR %%a IN (1 2) DO (IF x==x (EXIT 41))\\rECHO WRONG\\r";
    CHECK(96,call_run("FOR %%a IN (A B) DO (CALL CHILD.BAT\\rECHO WRONG)\\rECHO WRONG\\r")&&!*diagnostic&&!*output&&errorlevel==41);
    scripts[1].source="ECHO CHAIN=%0,%1,%2\\rEXIT /B 27\\r";
    CHECK(97,call_run("CHILD.BAT one \\"two words\\"\\rECHO WRONG\\r")&&!*diagnostic&&!strcmp(output,"ECHO CHAIN=CHILD.BAT,one,\\"two words\\"|")&&errorlevel==27&&!batch_calls);
    CHECK(98,call_run("RUN CHILD.BAT two\\rECHO WRONG\\r")&&!*diagnostic&&!strcmp(output,"ECHO CHAIN=CHILD.BAT,two,|")&&errorlevel==27);
    scripts[1].source="GRAND.BAT %1\\rECHO WRONG\\r";
    scripts[2].source="FOR %%a IN (X Y) DO ECHO GRAND=%%a,%1\\rEXIT /B 39\\r";
    CHECK(99,call_run("FOR %%a IN (A B) DO (CALL CHILD.BAT %%a\\rIF ERRORLEVEL 39 ECHO STATUS-OK\\rECHO PARENT=%%a,%1)\\r")&&!*diagnostic&&!strstr(output,"WRONG")&&strstr(output,"ECHO GRAND=X,A|")&&strstr(output,"ECHO GRAND=Y,B|")&&strstr(output,"ECHO PARENT=A,ORIGINAL|")&&strstr(output,"ECHO PARENT=B,ORIGINAL|")&&fileopens==3);
    CHECK(100,call_run("IF %1==ORIGINAL ROOT.BAT AGAIN\\rECHO SELF=%1\\rEXIT /B 29\\r")&&!*diagnostic&&!strcmp(output,"ECHO SELF=AGAIN|")&&errorlevel==29&&fileopens==1);
    CHECK(101,call_run("FOR %%a IN (A B) DO (MISSING.BAT other\\rIF ERRORLEVEL 1 ECHO FAILED\\rECHO PARENT=%%a,%1)\\r")&&strstr(output,"ECHO FAILED|")&&strstr(output,"ECHO PARENT=A,ORIGINAL|")&&strstr(output,"ECHO PARENT=B,ORIGINAL|")&&!strcmp(diagnostic,SYSOUT_FILE_NOT_FOUND));
    memset(batchloops,0,sizeof(batchloops));batchloops[0].active=batchloops[0].wildcard=1;batchloops[0].variable='F';
    strcpy(batchtext,"CALL \\1F");{unsigned char native[8]={71,49,193,46,66,65,84,0};memcpy(batchloops[0].value,native,8);}
    CHECK(81,batch_leaf(0,7));for(i=5;i<12;++i)CHECK(82,rawget(rawline,i));
    CHECK(83,tokenize(line)&&path(args[1],&p1)&&(unsigned char)p1.name[2]==193);
    memset(batchloops[0].value,'X',127);batchloops[0].value[127]=0;
    CHECK(84,!batch_leaf(0,7));for(i=0;i<16;++i)CHECK(85,!rawline[i]);
    puts("PASS batch parameters, global variables, frozen blocks, conditions, labels, loops, cache replacement, CHOICE and bounded failures");
    return 0;
}
`);
let generated=fs.readFileSync(fixture,'utf8');
const callTests=generated.indexOf('    scripts[1].name="CHILD.BAT";');
const finish=generated.indexOf('    puts("PASS batch parameters',callTests);
const chainTests=generated.indexOf('    scripts[1].source="ECHO CHAIN=');
const chainEnd=generated.indexOf('    memset(batchloops,0,sizeof(batchloops));batchloops[0].active=batchloops[0].wildcard=1;',chainTests);
if(withCalls){
    const begin=generated.indexOf('    strcpy(working[1],"GAMES")');
    generated=generated.slice(0,begin)+(withChains?
        '    scripts[1].name="CHILD.BAT";scripts[2].name="GRAND.BAT";\n'+generated.slice(chainTests,chainEnd)+generated.slice(finish):
        generated.slice(callTests,chainTests)+generated.slice(chainEnd));
    generated=generated.replace('char text[1025];','static char text[1025];');
    generated=generated.replace('strcpy(p->name,slash?slash+1:s);return 1;', 'filename(slash?slash+1:s,p->name);return 1;');
}else{
    generated=generated.slice(0,callTests)+generated.slice(finish);
    const start=generated.indexOf('static int call_run('),stop=generated.indexOf('#define CHECK',start);
    generated=generated.slice(0,start)+generated.slice(stop);
}
fs.writeFileSync(fixture,generated);
// Match the cartridge's -Os for the CALL interpreter. Global -Oo in
// Oscar64 1.32.273 breaks the PETSCII wildcard comparison in test 79.
const options={regional:true, subst:true, outline:!withCalls};
require('./simulator')(fixture, options);
require('./simulator')(fixture, {...options, petscii:true});
if(withCalls){
    const map=fs.readFileSync(fixture.replace(/\.c$/,'.map'),'utf8');
    const bss=parseInt(map.match(/^([0-9a-f]+) .* : BSSEnd,/m)[1],16);
    const stack=parseInt(map.match(/^([0-9a-f]+) .* : StackEnd,/m)[1],16);
    require('assert')(bss<=0x8000&&stack>=0xa000,'Fixture code/data/stack must not overlap the tested user arena');
}
