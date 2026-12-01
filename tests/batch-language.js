// Execute the production interpreter and expansion code on the 6502. Commands
// deliberately trash shared state between yields, as real shell commands do.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
const production = ['batch', 'expand'].map(name => fs.readFileSync('src/' + name + '.c', 'utf8')
    .replace('#include "core.h"', '').replace(/^#pragma (code|data).*$/gm, '')
    .replace(/\bbank_/g, '')).join('\n');
fs.writeFileSync('build/test-batch-language.c', `
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "../src/datetime.h"
#define LINE 128
#define PATHSIZE 128
#define VERSION "2.2"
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
#include "../src/batch.h"
static char batch[1025], line[LINE], working[24][128], output[2048], diagnostic[100];
static unsigned char batching, batchstop, aborted, echoon, drive=8, errorlevel, rawline[16];
static unsigned int batchpos, batchlen, count, yields, beeps, scans;
static Path p1;
static Entry directory_entries[4];
static char env[33], keys[128];
static unsigned char keypos;
static unsigned char optionalheader,argc,argquoted[MAXARGS],rawparse[(LINE+MAXARGS+7)/8];
static char parsebuf[LINE+MAXARGS],*args[MAXARGS];
static unsigned char probe_host,probe_fail,probe_header;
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
static unsigned char path(const char *s,Path *p) {
    if(probe_fail==1){error("Bad path");return 0;}
    const char *slash=strrchr(s,92);p->dev=p->logical=8;p->dir[0]=0;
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
    return 1;
}
${functions('rawget', 'rawset', 'uppername', 'match', 'tokenize')}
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
#define CHECK(n,c) if(!(c)){printf("FAIL %u %s\\n",n,diagnostic);return n;}
int main(void) {
    char text[1025];unsigned int i;
    strcpy(working[1],"GAMES");strcpy(env,"VALUE");errorlevel=7;
    CHECK(1,shell_expand("%errorlevel%/%DRIVE%/%CD%/%VER%/%V%/%DATE%/%TIME%/%MISSING%",strlen("%errorlevel%/%DRIVE%/%CD%/%VER%/%V%/%DATE%/%TIME%/%MISSING%"),text,sizeof(text)));
    CHECK(2,!strcmp(text,"7/8/8:\\\\GAMES/2.2/VALUE///")&&errorlevel==7);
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
    puts("PASS batch parameters, global variables, frozen blocks, conditions, labels, loops, cache replacement, CHOICE and bounded failures");
    return 0;
}
`);
require('./simulator')('build/test-batch-language.c', {regional:true, subst:true});
require('./simulator')('build/test-batch-language.c', {regional:true, subst:true, petscii:true});
