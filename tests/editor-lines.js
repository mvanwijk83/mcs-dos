// Exercise packed logical lines, exact saving, editing and the real user allocator.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
const code = `
#include <string.h>
#include <ctype.h>
#pragma heapsize(0)
#pragma stacksize(2048)
#pragma region(fixturestack, 0xc800, 0xd000, , , {stack})
${fs.readFileSync('src/memory.h', 'utf8').split('void ram_read(')[0]}
#endif
${fs.readFileSync('src/c64-support.h','utf8').split('\n').filter(l=>l.startsWith('#define CH_')).join('\n')}
static char editbuf[960], line[128];
static MemoryBlock *editextra;
static unsigned int editlen, editcap, editpos, editline, editview, editrownum, editviewrow, editleft;
static unsigned int screenbase;
#define EDIT_COLUMNS 38
#define EDIT_ROWS 22
static struct { unsigned char before[40], text[1000], after[40]; } display;
#define cells display.text
static unsigned char snapshot[1002];
static unsigned char color_snapshot[1000];
#define POKE(a,v) (*(unsigned char *)(a))=(v)
#define PEEK(a) (*(unsigned char *)(a))
${functions('memory_start','memory_alloc','memory_release','memory_largest','memory_free',
 'editaddress','editread','editwrite','editgrow','editsplice','editend','editprev','editdrawline','renderedit','editscroll','editkey')}
MemoryBlock *memory_blocks;
#define CBM_T_SEQ 3
#define LINE 128
static struct { char name[17]; unsigned char dev; } p1={"TEST",8};
static struct { unsigned char type; } files[1]={{CBM_T_SEQ}};
static unsigned char io[256], cachevalid, editprompt, errorlevel, copysuppress, errors;
static const char *source, *expected;
static unsigned int sourcelen, sourcepos, writepos, measured;
static unsigned char failread, failure, attempts, opens, closes, frames, prompts, badwrite;
static unsigned char names, inputs, declines=1, probes, fullnew, answer=1, fullanswer=1;
static unsigned char retrykey='Q';
static int space=-1;
static int reserved_device(const char *s){return 0;}
static int findfile(const void *p){return 0;}
static int openreadtype(const void *p,unsigned char f,unsigned char t){return 1;}
static int readio(unsigned char f,unsigned char *dst,unsigned int size){
    unsigned int n=0;
    if(failread && sourcepos>=1024)return -1;
    while(n<size && sourcepos<sourcelen){dst[n++]=source?source[sourcepos]:'A';++sourcepos;}
    return n;
}
static void channel_close(unsigned char f){if(f==3)++closes;}
static void error(const char *s){++errors;errorlevel=1;}
static void say(const char *s){error(s);}
static int yesno(const char *s){return !strcmp(s,SYSOUT_EDIT_DISK_FULL)?fullanswer:answer;}
static void editstatus(void){}
static void editsaving(void){}
static void editframe(void){++frames;}
static void outs(const char *s){}
static int input(char *s,unsigned int n,unsigned char m){
    ++inputs;if(!names)return 0;--names;strcpy(s,names?"EXISTING":"OTHER");return 1;
}
static int editpath(const char *s){strcpy(p1.name,s);return 1;}
static int editspace(const void *p,unsigned int bytes){
    ++probes;measured=bytes;return fullnew&&!strcmp(p1.name,"OTHER")?0:space;
}
static int stagewrite(void *p,char *original){
    original[0]=0;
    ++attempts;
    if(failure==4&&attempts==1){errorlevel=1;return 0;}
    if(failure==5&&attempts<=declines)return 0;
    return 1;
}
static int finishwrite(void *p,const char *original,unsigned char ok){return ok;}
static void channel_abort(unsigned char f){channel_close(f);}
static int openwrite(const void *p,unsigned char t){
    ++opens;writepos=0;
    if(failure==1&&attempts==1){errorlevel=1;return 0;}
    return 1;
}
static int channel_write(unsigned char f,const void *src,unsigned int n){
    unsigned int i;
    if(failure==2&&attempts==1)return n-1;
    for(i=0;i<n;++i){
        if(((const char *)src)[i]!=(expected?expected[writepos]:'A'))badwrite=1;
        ++writepos;
    }
    return n;
}
static int diskstatus(unsigned char d,unsigned char m){return failure==3&&attempts==1?25:0;}
static int getch(void){++prompts;return retrykey;}
${functions('editload','editsave')}
static unsigned char load(const char *s,unsigned int n){
    if(editextra)memory_release(editextra);
    strcpy(p1.name,"TEST");source=s;sourcelen=n;sourcepos=0;errorlevel=0;
    return editload();
}
static unsigned char saved(const char *s,unsigned int n){
    expected=s;badwrite=0;
    return !editsave()&&!badwrite&&writepos==n&&measured==n;
}
static unsigned char equal(const char *s,unsigned int n){
    unsigned int i;
    if(editlen!=n)return 0;
    for(i=0;i<n;++i)if(ram_byte(editaddress(i))!=s[i])return 0;
    return 1;
}
static unsigned char paint(unsigned char mode){
    unsigned int i;
    if(mode>=4)editscroll(mode==4);
    else if(mode==2)renderedit();
    else if(mode)editdrawline(editline,editend(editline),editrownum-editviewrow+1);
    snapshot[0]=90;snapshot[1001]=165;
    memcpy(snapshot+1,cells,sizeof(cells));
    memcpy(color_snapshot,(void *)0xd800,1000);
    renderedit();
    if(snapshot[0]!=90||snapshot[1001]!=165||memcmp(snapshot+1,cells,sizeof(cells))||
       memcmp(color_snapshot,(void *)0xd800,1000))return 0;
    for(i=0;i<40;++i)if(cells[i]!=85||cells[920+i]!=85||cells[960+i]!=85||display.before[i]!=93||display.after[i]!=93)return 0;
    return 1;
}
/* Independent contiguous-buffer model for mixed editing/navigation sequences. */
static char ref[2048];
static unsigned int reflen, refpos;
static void reference(unsigned char c){
    unsigned int start=refpos,end=refpos,p,col;
    unsigned char add=0, key=c;
    while(start&&ref[start-1]!=13)--start;
    while(end<reflen&&ref[end]!=13)++end;
    col=refpos-start;
    if(c==CH_HOME)refpos=0;
    else if(c==CH_CURS_LEFT){if(refpos)--refpos;}
    else if(c==CH_CURS_RIGHT){if(refpos<reflen)++refpos;}
    else if(c==CH_CURS_UP){
        if(start){p=start-1;while(p&&ref[p-1]!=13)--p;refpos=p+(col<start-1-p?col:start-1-p);}
    }else if(c==CH_CURS_DOWN){
        if(end<reflen){p=end+1;end=p;while(end<reflen&&ref[end]!=13)++end;refpos=p+(col<end-p?col:end-p);}
    }else if(c==CH_DEL){
        if(refpos){--refpos;--reflen;memmove(ref+refpos,ref+refpos+1,reflen-refpos);}
    }else{
        if(!c){refpos=start;c=13;add=1;}
        else if(c==CH_ENTER)add=1;
        else if(c==CH_INS){c=' ';add=1;}
        else if(refpos==reflen||ref[refpos]==13)add=1;
        if(add){memmove(ref+refpos+1,ref+refpos,reflen-refpos);++reflen;}
        ref[refpos]=c;
        if(key&&key!=CH_INS)++refpos;
        /* INST and CTRL+INST leave the caret before the inserted byte. */
    }
}
int main(void){
    MemoryBlock *batch;
    unsigned int i, cap, free, seed=73, j, row, start;
    unsigned char key;
    static const unsigned char keys[]={65,66,32,13,20,148,145,17,157,29,19,0,67};
    char text[100];
    static const char spaced[]=" spaces  \\r\\r tail ";
    reflen=refpos=fullnew=copysuppress=0;
    memset(&display,93,sizeof(display));
    screenbase=(unsigned int)cells;
    /* Preserve boundaries, trailing spaces, blank lines, and final-newline state. */
    for(i=39;i<=81;++i){
        memset(text,'A',i);text[39]=' ';text[i]=0;
        if(!load(text,i)||!saved(text,i))return 1;
        text[i]=13;text[i+1]=0;
        if(!load(text,i+1)||!saved(text,i+1))return 2;
    }
    if(!load(spaced,sizeof(spaced)-1)||!saved(spaced,sizeof(spaced)-1))return 3;
    if(!load("A\\r\\nB\\n\\n",6)||!saved("A\\rB\\r\\r",5))return 4;
    if(!load("",0)||!saved("",0))return 5;
    /* Typing beyond 40 keeps one line; Return at exactly 80 splits once. */
    for(i=0;i<80;++i)editkey(i==39?' ':'A');
    if(editrownum||editlen!=80||editpos!=80||editleft!=48)return 6;
    editkey(CH_ENTER);editkey('B');
    if(editrownum!=1||editline!=81||editpos!=82||editleft)return 7;
    memset(text,'A',80);text[39]=' ';text[80]=13;text[81]='B';
    if(!saved(text,82))return 8;
    editkey(CH_DEL);editkey(CH_DEL); /* Delete B, then join the explicit return. */
    if(editrownum||editpos!=80||editlen!=80)return 9;
    editkey(CH_HOME);for(i=0;i<40;++i)editkey(CH_CURS_RIGHT);
    editkey(CH_ENTER);
    if(editrownum!=1||editline!=41||editlen!=81)return 10;
    editkey(CH_DEL); /* Join at the split, including its boundary space. */
    if(!equal(text,80)||editpos!=40||editrownum)return 11;
    editkey(CH_INS);editkey('Z');editkey(CH_DEL);
    if(!equal(text,80))return 12;
    editkey(0); /* Insert a blank logical line before the current one. */
    if(editpos||editrownum||editlen!=81||ram_byte(editaddress(0))!=13)return 13;
    editkey(CH_CURS_RIGHT);
    if(editrownum!=1||editline!=1)return 14;
    /* Hundreds of short lines need no fixed row table or user allocation. */
    if(!load("",0))return 15;
    for(i=0;i<400;++i)editkey(CH_ENTER);
    if(editcap!=sizeof(editbuf)+memory_largest()||editextra||editlen!=400||editrownum!=400||editviewrow!=379||editview!=379)return 16;
    editkey(CH_DEL);
    if(editrownum!=399||editline!=399||editview!=379)return 17;
    /* Screen clipping and PETSCII conversion, including short adjacent lines. */
    if(!load("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA BBBB\\rshort\\r",52))return 18;
    editleft=40;memset(cells,85,sizeof(cells));renderedit();
    if(cells[40]!=93||cells[41]!=32||cells[42]!=2||cells[80]!=93||cells[81]!=32)return 19;
    for(i=0;i<40;++i)if(cells[i]!=85||cells[960+i]!=85)return 20;
    /* A 38-byte row fits exactly. The next byte is indicated on screen only;
     * horizontal panning and shortening restore the ordinary blue rail. */
    memset(text,'A',39);
    if(!load(text,38))return 57;
    renderedit();
    if(cells[79]!=93||PEEK(0xd84f)!=14||cells[78]!=1)return 58;
    if(!load(text,39))return 59;
    renderedit();
    if(cells[79]!=62||PEEK(0xd84f)!=3||cells[40]!=93)return 60;
    editleft=8;renderedit();
    if(cells[79]!=93||PEEK(0xd84f)!=14)return 61;
    editleft=0;editpos=39;editline=0;
    editkey(CH_DEL);renderedit();
    if(editlen!=38||cells[79]!=93||PEEK(0xd84f)!=14||!saved(text,38))return 62;
    /* Cross scratch/overflow in both directions without damaging a batch. */
    batch=memory_alloc(4000,"BATCH",MEMORY_BATCH);free=memory_free();
    memset((void *)memory_start(batch),'X',4000);
    if(!load((const char *)0,1200)||!editextra)return 21;
    if(!editsplice(950,0,"01234567890123456789",20))return 22;
    editread(text,945,30);
    if(memcmp(text,"AAAAA01234567890123456789AAAAA",30))return 23;
    if(!editsplice(950,20,(const char *)0,0)||!saved((const char *)0,1200))return 24;
    if(*(char *)memory_start(batch)!='X'||*((char *)memory_start(batch)+3999)!='X')return 25;
    memory_release(editextra);editextra=(MemoryBlock *)0;
    if(memory_free()!=free)return 26;
    memory_release(batch);
    cap=sizeof(editbuf)+memory_largest();
    if(!load((const char *)0,cap)||!saved((const char *)0,cap))return 27;
    editpos=editlen;editline=0;
    editkey(CH_ENTER);
    if(editlen!=cap||editrownum||ram_byte(editaddress(cap-1))!='A')return 28;
    if(load((const char *)0,cap+1)||editextra||memory_free()!=WORKSPACE_SIZE)return 29;
    failread=1;
    if(load((const char *)0,1200)||editextra||memory_free()!=WORKSPACE_SIZE)return 30;
    failread=0;
    batch=memory_alloc(memory_largest(),"FULL",MEMORY_BATCH);
    if(!load((const char *)0,960)||editextra||editcap!=960)return 31;
    editpos=960;
    editkey('B');
    if(editlen!=960||editextra)return 32;
    memory_release(batch);
    /* Scroll in both directions, including horizontal changes and RAM overflow. */
    if(!load("",0))return 45;
    for(i=0;i<100;++i){
        for(j=0;j<(i%5?7:81);++j)editkey('A'+i%26);
        editkey(CH_ENTER);
    }
    editkey(CH_HOME);memset(cells,85,sizeof(cells));renderedit();
    for(i=0;i<100;++i){
        key=editkey(CH_CURS_DOWN);
        if(i>=21&&key!=4)return 46;
        if(!paint(key))return 47;
    }
    for(i=0;i<100;++i){
        key=editkey(CH_CURS_UP);
        if(i>=21&&key!=5)return 48;
        if(!paint(key))return 49;
    }
    for(i=0;i<80;++i)if(!paint(editkey(CH_CURS_RIGHT)))return 50;
    if(!paint(editkey(CH_CURS_DOWN)))return 51;
    if(!paint(editkey(CH_ENTER)))return 52;
    if(!paint(editkey(CH_DEL)))return 53;
    if(!paint(editkey(0)))return 54;
    /* Compare 1,000 mixed operations against a separately implemented model. */
    if(!load("",0))return 41;
    refpos=reflen=0;
    memset(cells,85,sizeof(cells));renderedit();
    for(i=0;i<1000;++i){
        seed=seed*25173+13849;key=keys[seed%sizeof(keys)];
        reference(key);
        if(!paint(editkey(key)))return 55;
        if(!equal(ref,reflen)||editpos!=refpos)return 42;
        row=start=0;
        for(j=0;j<refpos;++j)if(ref[j]==13){++row;start=j+1;}
        if(editrownum!=row||editline!=start||editviewrow>row||row>=editviewrow+22||
            editleft>refpos-start||refpos-start>=editleft+38)return 43;
        row=0;for(j=0;j<editview;++j)if(ref[j]==13)++row;
        if(row!=editviewrow||(editview&&ref[editview-1]!=13))return 44;
    }
    if(fullnew||copysuppress)return 56;
    /* Capacity and retry/save-as behavior use the exact packed byte count. */
    if(!load((const char *)0,300))return 33;
    space=0;attempts=opens=0;answer=fullanswer=1;
    if(!editsave()||attempts||opens||measured!=300)return 34;
    fullanswer=0;if(editsave()||attempts||opens)return 35;
    space=-1;retrykey='R';expected=(const char *)0;
    for(failure=1;failure<=4;++failure){
        attempts=opens=closes=frames=prompts=0;
        if(!saved((const char *)0,300)||attempts!=2||frames!=1||prompts!=1||errorlevel||copysuppress)return 36;
        if(closes!=(failure==2||failure==3?2:1))return 37;
    }
    failure=2;retrykey='Q';attempts=frames=prompts=0;
    if(editsave()||attempts!=1||frames!=1||prompts!=1||editlen!=300)return 38;
    failure=5;declines=names=2;attempts=opens=inputs=probes=0;
    if(!saved((const char *)0,300)||attempts!=3||opens!=1||inputs!=2||probes!=3||strcmp(p1.name,"OTHER"))return 39;
    strcpy(p1.name,"TEST");declines=names=fullnew=fullanswer=1;attempts=opens=inputs=probes=0;
    if(!editsave()||attempts!=1||opens||inputs!=1||probes!=2||measured!=300)return 40;
    if(editextra)memory_release(editextra);
    return 0;
}`;
fs.writeFileSync('build/test-editor-lines.c',code);
require('./simulator')('build/test-editor-lines.c');
console.log('PASS logical lines, horizontal viewport, exact whitespace/EOF saves, split/join, packed overflow, incremental/full redraw equivalence, OOM atomicity, batch memory, retries and save-as');
