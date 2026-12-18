require('./setup');
const fs = require('fs');
const {functions} = require('./source');
const harness = `
#include <stdio.h>
#include <string.h>
#include "../tests/location-fixture.h"
#include <ctype.h>
#include <time.h>
#define LINE 128
#define INPUT_COPY_CON 2
#define RAWMAP 16
#define KEYBUFSIZE 256
#define CH_ENTER 13
#define CH_STOP 3
#define CH_CURS_UP 145
#define CH_CURS_DOWN 17
#define CH_CURS_LEFT 157
#define CH_CURS_RIGHT 29
#define CH_HOME 19
#define CH_DEL 20
#define PEEK(a) ((a)==197 ? scan : held)
static unsigned char held,scan=64, ox=3,oy, histcount,histnext,editprompt,cachevalid=1,cachedev;
static unsigned int count;
static unsigned char rawline[RAWMAP];
static char keybindings[256],shownline[40],workspace[960];
static void history_recall(char *buf,unsigned char slot) {buf[0]=0;}
static unsigned char events[10],mods[10];
static int used,reads,newlines;
typedef struct {unsigned char dev; char name[17]; char dir[128];} Path;
static Path p1,p2;
static struct {char name[17];} files[1];
static clock_t ticks;
static clock_t testclock(void) {return ++ticks;}
#define clock testclock
static int gap=-1;
static unsigned char sprite, during_io, after_io, check_restore;
static int kbhit(void) {if (gap==reads){gap=-1;return 0;}held=mods[reads];return reads<used;}
static unsigned char getch(void) {
    if(check_restore){after_io=sprite;check_restore=0;}
    held=mods[reads];return events[reads++];}
static void textcursor(unsigned char c) {}
static void caret_init(void) {}
static void caret_show(unsigned char x,unsigned char y) {sprite=1;}
static void caret_hide(void) {sprite=0;}
static void gotoxy(unsigned char x,unsigned char y) {}
static void newline(void) {++newlines;}
#define consoleline newline
static void screen_puts(const char *s) {strcpy(shownline,s);}
static int commandid(const char *s) {return -1;}
static int path(const char *s,Path *p) {return 0;}
static const char *drivename(unsigned char d) {return "8";}
static int directory(unsigned char d) {return 0;}
static void showprompt(void) {}
#define TSR_KEY 16
#define TSR_PERIODIC 12
#define TSR_PENDING 128
#define TSR_FILEIO 64
static unsigned char filecalls;
static unsigned char resident_events, resident_tick, resident_delay, calls;
static void resident_service(unsigned char op) {
    if (op==TSR_FILEIO) {
        during_io=sprite;check_restore=1;
        ++filecalls; resident_events &= ~TSR_PENDING; return; }
    ++calls;
    workspace[159]=workspace[159]=='X' ? 'Y' : 0;
}
${functions('rawget','rawset','keytext','rawedit','controlkey','input')}
static void prepare(unsigned char code,unsigned char mod,unsigned char recall) {
    memset(keybindings,0,sizeof(keybindings));strcpy(keybindings,"HELP");
    events[0]=code;mods[0]=mod;events[1]=13;mods[1]=0;
    used=2;reads=held=newlines=0;scan=64;editprompt=0;controlkey();
}
int main(void) {
    char buf[65];
    int i;
    unsigned char codes[7];
    codes[0]=133;codes[1]=137;codes[2]=134;codes[3]=138;codes[4]=135;codes[5]=139;codes[6]=136;
    for(i=0;i<7;++i) {
        prepare(codes[i],0,1);memset(keybindings,0,sizeof(keybindings));strcpy(keytext(keybindings,i+1),"HELP");
        if(!input(buf,65,1) || strcmp(buf,"HELP") || reads!=2 || newlines!=1)return 1+i;
        prepare(codes[i],4,1);memset(keybindings,0,sizeof(keybindings));strcpy(keytext(keybindings,i+1),"HELP");used=1;
        if(!input(buf,65,1) || strcmp(buf,"HELP") || reads!=1 || newlines!=1)return 8+i;
        if(strncmp(shownline,"HELP",4))return 15;
    }
    prepare(134,4,1);if(!input(buf,65,1) || *buf || reads!=2)return 16;
    prepare(133,4,0);if(!input(buf,65,0) || *buf || reads!=2)return 17;
    prepare(133,4,1);editprompt=1;if(!input(buf,65,1) || *buf || reads!=2 || newlines)return 18;
    prepare('X',0,1);events[1]=133;mods[1]=4;used=2;
    if(!input(buf,65,1) || strcmp(buf,"HELP") || reads!=2)return 19;
    for(i=0;i<9;++i)if(rawline[i])return 20;
    prepare(140,4,1);if(!input(buf,65,1) || *buf || reads!=2)return 21;
    for(i=0;i<7;++i) {
        prepare(13,0,1);held=4 | ((i&1)?1:0);scan=i<6?4+i/2:3;
        if(controlkey()!=codes[i] || controlkey()!=0)return 22+i;
        held=0;if(controlkey()!=0)return 29;
        held=4 | ((i&1)?1:0);if(controlkey()!=codes[i])return 30;
    }
    prepare(13,0,1);held=4;scan=64;if(controlkey())return 31;
    scan=0;if(controlkey())return 32;
    scan=3;held=5;if(controlkey()!=140)return 33;
    prepare(13,4,1);used=0;held=4;scan=4;
    if(!input(buf,65,1) || strcmp(buf,"HELP") || reads || newlines!=1)return 34;
    memset(workspace,42,sizeof(workspace));
    prepare('X',2,0);events[1]=CH_STOP;
    if(input(buf,65,INPUT_COPY_CON) || strcmp(buf,"X") || newlines!=1)return 35;
    prepare('X',0,0);events[1]=CH_STOP;
    if(input(buf,65,0) || *buf || newlines!=1)return 36;
    for(i=0;i<sizeof(workspace);++i)if(workspace[i]!=42)return 37;
    resident_events=TSR_KEY;
    prepare('X',0,1);if(!input(buf,65,1)||strcmp(buf,"Y")||calls!=1)return 38;
    prepare('Q',0,1);if(!input(buf,65,1)||*buf||calls!=2)return 39;
    prepare('X',0,0);if(!input(buf,65,INPUT_COPY_CON)||strcmp(buf,"X")||calls!=2)return 40;
    prepare(CH_STOP,0,1);if(!input(buf,65,1)||*buf||calls!=2)return 41;
    /* A held Commodore qualifier at an empty prompt must reach KEY
     * before the editor attempts completion, including the scan index. */
    prepare(129,2,1);held=2;scan=56;
    if(!input(buf,65,1)||*buf||calls!=3||workspace[157]!=56 ||
       (unsigned char)workspace[158]!=130)return 46;
    resident_events=TSR_PENDING|TSR_FILEIO;
    prepare('X',0,1);gap=1;if(!input(buf,65,1)||filecalls)return 42;
    prepare('X',0,0);gap=0;if(!input(buf,65,INPUT_COPY_CON)||filecalls)return 43;
    prepare('X',0,1);gap=0;if(!input(buf,65,1)||filecalls!=1||strcmp(buf,"X"))return 44;
    if(during_io || !after_io)return 45;
    return 0;
}
`;
fs.writeFileSync('build/test-key-input.c', harness);
require('./simulator')('build/test-key-input.c');
console.log('PASS F1-F7 recall and CTRL accept, redraw before execution, unbound/F8 keys, prompt-only behavior, current-input replacement, and physical CTRL keys with an empty KERNAL queue');
