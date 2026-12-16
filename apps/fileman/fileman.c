/* FILEMAN 9C. Both paths are logical, so '..' never escapes a SUBST root.
 * The KERNAL covers screen RAM on reads. Draw from pane state, never by
 * reading text back from the display. */
#pragma optimize(outline)
#include <mcsdos.h>
#include <string.h>

typedef unsigned char Byte;
typedef unsigned int Word;
#define REG(a) (*(volatile Byte *)(a))
#define SCREEN ((Byte *)0xe000)
#define COLOR ((Byte *)0xd800)
#define ROWS 19
#define BAR 881
#define DOWN 17
#define UP 145
#define LEFT 157
#define RIGHT 29
#define F1 133
#define F3 134
#define F5 135
#define F6 139
#define F7 136

typedef struct {
    char path[DOSPATHSIZE];
    DosFind rows[ROWS];
    Word top;
    Byte count, cursor, more, parent;
} Pane;
static Pane panes[2];
static char size[7], stamp[15];
static Byte pageFlags=DOSPAGEKEEP;
static Byte side, border, background, sprites, letters;
/* No dialog or stat data needs to survive a page read. */
static union {
    DosFind pending[ROWS+1];
    struct {
        DosStat info;
        char text[40];
        unsigned long mask;
        Byte drives[9];
        char source[DOSPATHSIZE];
    } ui;
} scratch;
static char path[DOSPATHSIZE];

static Byte key(Byte picker)
{
    Byte k;
    do k=__asm { jsr $ffe4; sta accu }; while (!k);
    if (k==3 && !picker) {
        REG(0xd020)=border;
        REG(0xd021)=background;
        REG(0xd015)=sprites;
        REG(0xc6)=0;
        if (doscls()) {
            /* Older development cartridges have no console home service. */
            memset(SCREEN,32,1000);
            memset(COLOR,REG(0x286),1000);
        }
        /* The interactive shell adds the blank line before the prompt. */
        dosconwrite("FILEMAN v1.0 - File manager for MCS-DOS\n(C)2026 MCS Labs\n");
        dosexit(0);
    }
    return k;
}

/* High bit of the ink requests reverse video. */
static void put(Word at,const char *s,Byte ink)
{
    while (*s) {
        Byte c=*s++;
        if (c>=192) c-=128;
        else if (c>=96) c-=32;
        else if (c>=64) c-=64;
        SCREEN[at]=c|(ink&128);
        COLOR[at++]=ink;
    }
}

static void message(const char *s)
{
    memset(SCREEN+BAR,32,38);
    put(BAR,s,1);
}

static void error(Byte r)
{
    if (dosgeterrortext(r,scratch.ui.text,39)) strcpy(scratch.ui.text,"File error");
    message(scratch.ui.text);
    key(0);
}

static void frame(void)
{
    border=REG(0xd020);
    background=REG(0xd021);
    sprites=REG(0xd015);
    REG(0xd015)=0;
    REG(0xd020)=REG(0xd021)=6;
    memset(COLOR,14,1000);
    memset(SCREEN,32,1000);
    memset(SCREEN,64,40);
    memset(SCREEN+840,64,40);
    memset(SCREEN+920,64,40);
    SCREEN[0]=SCREEN[20]=112;
    SCREEN[19]=SCREEN[39]=110;
    for (Word i=40;i<840;i+=40)
        SCREEN[i]=SCREEN[i+19]=SCREEN[i+20]=SCREEN[i+39]=93;
    SCREEN[840]=107; SCREEN[859]=SCREEN[860]=113; SCREEN[879]=115;
    SCREEN[880]=SCREEN[919]=93;
    SCREEN[920]=109; SCREEN[959]=125;
    /* Petmate legend: normal white keys, reverse cyan actions. */
    put(960,"CRSR",1);
    put(964,"Nav",131);
    put(967,"1",1);
    put(968,"Drive",131);
    put(973,"3",1);
    put(974,"Copy",131);
    put(978,"5",1);
    put(979,"Ren",131);
    put(982,"6",1);
    put(983,"Del",131);
    put(986,"7",1);
    put(987,"MkDir",131);
    put(992,"R/S",1);
    put(995,"Quit ",131);
}

static void header(Pane *p,Byte x)
{
    const char *s=*p->path ? p->path : "<none>";
    Byte n=strlen(s);
    memset(SCREEN+x+1,64,18);
    memset(COLOR+x+1,14,18);
    if (n>18) {
        memcpy(scratch.ui.text,s,7);
        memcpy(scratch.ui.text+7,"...",3);
        strcpy(scratch.ui.text+10,s+n-8);
        s=scratch.ui.text;
        n=18;
    }
    put(x+(20-n)/2,s,side*20==x ? 131 : 3);
    if (*p->path) put(41+x,"Name          Type",7);
}

static void row(Pane *p,Byte x,Byte i)
{
    Word at=80+x+40*i;
    DosFind *e=p->rows+i;
    Byte focus=(p==panes+side && p->cursor==i) ? 128 : 0;
    memset(SCREEN+at+1,32,18);
    if (i>=p->count) return;
    Byte dir=e->flags&DOSDIRECTORY;
    Byte ink=focus ? 3 : dir ? 1 : 15;
    if (focus) memset(SCREEN+at+1,160,18);
    memset(COLOR+at+1,ink,18);
    put(at+1,e->name,ink|focus);
    Byte type=dir ? 'D' : e->type==DOSDEL ? 'd' :
        e->type>=DOSSEQ && e->type<=DOSREL ? "spur"[e->type-DOSSEQ] : '?';
    scratch.ui.text[0]=type; scratch.ui.text[1]=0;
    put(at+18,scratch.ui.text,(focus ? 3 : 1)|focus);
}

static void paint(Pane *p)
{
    Byte x=p==panes ? 0 : 20;
    header(p,x);
    for (Byte i=0;i<ROWS;++i) row(p,x,i);
}

/* Read one extra record to distinguish a full last page. Keep the
 * previous pane usable if an IEC error interrupts the new request. */
static Byte load(Pane *p,const char *dir,Word top)
{
    Byte n, r, parent=dir[strlen(dir)-1]!='\\';
    Byte first=parent && !top;
    message("Reading...");
    /* Earlier API 1.0 cartridges reject the continuation flag. */
    for (;;) {
        r=dosreaddir(dir,top ? top-parent : 0,scratch.pending+first,ROWS+1-first,pageFlags,&n);
        if (r!=DOSINVALID || !pageFlags) break;
        pageFlags=0;
    }
    if (r) { error(r); return 0; }
    if (first) {
        strcpy(scratch.pending->name,"..");
        scratch.pending->flags=DOSDIRECTORY;
        ++n;
    }
    if (!n && top) return 0;
    if (dir!=p->path) strcpy(p->path,dir);
    p->parent=parent;
    p->top=top;
    p->more=n>ROWS && top<=65535-ROWS;
    p->count=n>ROWS ? ROWS : n;
    memcpy(p->rows,scratch.pending,p->count*sizeof(DosFind));
    return 1;
}

static void openpath(Pane *p)
{
    Byte r=dosresolvepath(path,path,sizeof(path));
    if (r) error(r);
    else if (load(p,path,0)) {
        p->cursor=0;
        paint(p);
    }
}

static Byte join(Pane *p,const char *name)
{
    Byte n=strlen(p->path);
    if (n+strlen(name)+p->parent>=sizeof(path)) { error(DOSBADPATH); return 0; }
    strcpy(path,p->path);
    if (p->parent) path[n++]='\\';
    strcpy(path+n,name);
    return 1;
}

static void move(Pane *p,Byte k)
{
    Byte old=p->cursor;
    if (!p->count) return;
    if (k==DOWN) {
        if (old+1<p->count) ++p->cursor;
        else if (p->more && load(p,p->path,p->top+ROWS)) {
            p->cursor=0;
            paint(p);
            return;
        }
    } else if (old) --p->cursor;
    else if (p->top && load(p,p->path,p->top-ROWS)) {
        p->cursor=p->count-1;
        paint(p);
        return;
    }
    row(p,20*side,old);
    row(p,20*side,p->cursor);
}

/* Six digits suffice after scaling. Decimal subtraction keeps both
 * the 16-bit and 32-bit division runtimes out of the image. */
static void decimal(char *s,unsigned long v)
{
    static const unsigned long places[]={100000,10000,1000,100,10,1};
    Byte i=0;
    while (i<5 && v<places[i]) ++i;
    do {
        unsigned long step=places[i++];
        Byte digit='0';
        while (v>=step) { v-=step; ++digit; }
        *s++=digit;
    } while (i<6);
    *s=0;
}

static void two(char *s,Word n)
{
    while (n>=100) n-=100;
    while (n>=10) { ++*s; n-=10; }
    s[1]+=n;
}

/* SPACE is the only action that requests file metadata. */
static Byte info(Pane *p,DosFind *e)
{
    Byte r=DOSOK;
    scratch.ui.info.flags=0;
    /* DEL rows are ordinal decorations and may have no unique name. */
    if (!(e->flags&DOSDIRECTORY) && e->type!=DOSDEL) {
        if (!join(p,e->name)) return 0;
        message("Reading...");
        r=dosfstat(path,&scratch.ui.info);
        if (r) { error(r); return 0; }
    }
    stamp[0]=size[0]=0;
    if (scratch.ui.info.flags&DOSDATED) {
        char *s=stamp;
        strcpy(s,"00-00-00 00:00");
        two(s,scratch.ui.info.year); two(s+3,scratch.ui.info.month); two(s+6,scratch.ui.info.day);
        two(s+9,scratch.ui.info.hour); two(s+12,scratch.ui.info.minute);
    }
    if (scratch.ui.info.flags&DOSEXACT) {
        unsigned long v=scratch.ui.info.bytes;
        Byte unit=0;
        if (v>999999UL) {
            v>>=10; unit='K';
            if (v>99999UL) { v>>=10; unit='M'; }
        }
        decimal(size,v);
        if (unit) {
            Byte n=strlen(size);
            size[n]=unit; size[n+1]=0;
        }
    } else if (!(e->flags&DOSDIRECTORY)) {
        decimal(size,e->blocks);
        strcat(size,e->blocks>9999 ? "B" : e->blocks>999 ? "BL" : " BL");
    }
    message("");
    put(BAR,e->name,7);
    put(BAR+23-strlen(size),size,1);
    put(BAR+24,stamp,1);
    return 1;
}

static void drivepath(Byte dev)
{
    if (letters && dev) {
        path[0]='A'+dev-8;
        path[1]=0;
    } else decimal(path,dev);
    strcat(path,":");
}

static void choose(Pane *p)
{
    Byte n=0,j=0,i,r,k;
    message("Checking drives...");
    r=dosgetdrives(0,&scratch.ui.mask);
    if (r) { error(r); return; }
    for (i=0;i<=30;++i,scratch.ui.mask>>=1)
        if (scratch.ui.mask&1) {
            scratch.ui.drives[n++]=i;
            if (n==sizeof(scratch.ui.drives)) break;
        }
    if (!n) return;
    do {
        Byte at=13;
        message("Select drive");
        for (i=0;i<n;++i) {
            drivepath(scratch.ui.drives[i]);
            Byte len=strlen(path);
            if (at+len>38) { n=i; break; }
            put(BAR+at,path,i==j ? 135 : 1);
            at+=len+1;
        }
        k=key(1);
        if (k==LEFT && j) --j;
        if (k==RIGHT && j+1<n) ++j;
    } while (k!=13 && k!=3 && k!=F1);
    if (k==13) { drivepath(scratch.ui.drives[j]); openpath(p); }
}

static Byte confirm(const char *prompt,const char *name)
{
    message(prompt);
    put(BAR+22,name,7);
    for (;;) {
        Byte k=key(1)&127;
        if (k=='y') return 1;
        if (k=='n' || k==3 || k==13) return 0;
    }
}

#define INPUT scratch.ui.text
static Byte input(const char *prompt,Byte limit)
{
    Byte n=0, start=strlen(prompt);
    for (;;) {
        INPUT[n]=0;
        message(prompt);
        put(BAR+start,INPUT,15);
        SCREEN[BAR+start+n]=160;
        COLOR[BAR+start+n]=15;
        Byte k=key(1);
        if (k==3) return 0;
        if (k==13) {
            if (n && (!strcmp(INPUT,".") || !strcmp(INPUT,".."))) {
                error(DOSINVALID);
                return 0;
            }
            return n;
        }
        if (k==20 && n) --n;
        if (k==':' || k=='\\' || k=='/' || k=='*' || k=='?' || k=='=' || k==',') {
            error(DOSINVALID);
            return 0;
        }
        if (n<limit && (limit==4 ? k>='0' && k<='9' :
            k>=32 && k<128 || k>=192))
            INPUT[n++]=k;
    }
}

static void refresh(Pane *p)
{
    if (!load(p,p->path,p->top)) {
        if (!p->top || !load(p,p->path,0)) return;
    }
    if (p->cursor>=p->count) p->cursor=p->count ? p->count-1 : 0;
    paint(p);
}

static void operate(Pane *p,DosFind *e,Byte k)
{
    Byte r;
    if (k==F7) {
        if (!*p->path || !input("Name: ",16) || !join(p,INPUT)) return;
        r=dosmkdir(path,0);
        /* MKDIR with no size requests sectors only on a 1581. */
        if (r==DOSINVALID) {
            if (!input("Sectors: ",4)) return;
            Word n=0;
            for (char *s=INPUT;*s;++s) n=n*10+*s-'0';
            r=dosmkdir(path,n);
        }
    } else {
        Byte dir=e->flags&DOSDIRECTORY;
        if (!dir && e->type==DOSDEL) { error(DOSBADTYPE); return; }
        if (!join(p,e->name)) return;
        if (k==F3) {
            if (dir) { error(DOSBADTYPE); return; }
            p=p==panes ? panes+1 : panes;
            if (!*p->path) { error(DOSBADPATH); return; }
            strcpy(scratch.ui.source,path);
            if (!join(p,e->name) || !confirm("Copy file (Y/N)?",e->name)) return;
            message("Copying...");
            r=dosfcopy(scratch.ui.source,path,DOSCREATE);
            if (r==DOSEXISTS) {
                if (!confirm("Overwrite file (Y/N)?",e->name)) return;
                message("Copying...");
                r=dosfcopy(scratch.ui.source,path,DOSREPLACE);
            }
        } else if (k==F5) {
            if (!input("Name: ",16)) return;
            r=dosfrename(path,INPUT);
        } else {
            if (!confirm(dir ? "Delete folder (Y/N)?" : "Delete file (Y/N)?",e->name)) return;
            r=dir ? dosrmdir(path) : dosfdelete(path);
        }
    }
    if (r) { error(r); return; }
    refresh(p);
    if (!strcmp(panes->path,panes[1].path)) refresh(p==panes ? panes+1 : panes);
}

int main(void)
{
    /* GETDRIVE returns the shell's drive display mode in Y. */
    letters=__asm { lda #$23; jsr $09fc; sty accu };
    frame();
    header(panes,0);
    header(panes+1,20);
    strcpy(path,".");
    openpath(panes);
    Byte showing=0;
    for (;;) {
        Pane *p=panes+side;
        if (!showing) message("");
        Byte k=key(0);
        if (showing && k==32) k=0;
        showing=0;
        DosFind *e=p->rows+p->cursor;
        /* Empty panes and the synthetic parent are never operation targets. */
        Byte entry=p->count && !(p->parent && !p->top && !p->cursor);
        if (k==LEFT || k==RIGHT) {
            Byte next=k==RIGHT;
            if (next!=side) {
                side=next;
                header(p,20*!side);
                row(p,20*!side,p->cursor);
                p=panes+side;
                header(p,20*side);
                row(p,20*side,p->cursor);
            }
        } else if (k==F1) choose(p);
        else if (k==UP || k==DOWN) move(p,k);
        else if (k==F7 || (entry && (k==F3 || k==F5 || k==F6))) operate(p,e,k);
        else if (p->count) {
            if (k==32 && entry) { showing=info(p,e); continue; }
            if (k==13 && (e->flags&DOSDIRECTORY) && join(p,e->name)) openpath(p);
        }
    }
}
