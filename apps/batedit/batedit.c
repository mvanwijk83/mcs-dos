/* BATEDIT.EXE - EDIT's packed CR document and 38 by 22 viewport.
 * Oscar's --workspace places the C stack below the expandable text. */
#pragma optimize(outline)
#include <mcsdos.h>
#include <string.h>
typedef unsigned char Byte;
typedef unsigned int Word;
#define REG(a) (*(volatile Byte *)(a))
#define SCREEN ((Byte *)0xe000)
#define COLOR ((Byte *)0xd800)
#define WIDTH 38
#define ROWS 22
#define STOP 3
#define DEL 20
static Byte *text;
static Word length,capacity,pos,line,top,left,row;
static char path[DOSPATHSIZE], *name;

#include "../../build/batedit/words.h"
enum { WHITE=1, ARG=5, CMD=7, SWITCH=10, FRAME=11, SPECIAL=14, NORMAL=15, LABEL=143, UNKNOWN=255 };
static const Byte codes[]={128,32,0,64,192,96,64,96};
/* Keep this call separate. Inlining into the status bar
 * loses the PETSCII table lookup with the bundled Oscar64 optimizer. */
static __noinline Byte code(Byte c)
{
    return c==96 ? 32 : codes[c>>5]+(c&31);
}

static Byte keyword(Byte *s,Byte *end)
{
    const Byte *w=words;
    Byte index=0;
    do {
        Byte *p=s;
        while (p<end && ((*p^*w)&127)==0) {
            ++p;
            if (*w&128) {
                if (p==end) return index;
                break;
            }
            ++w;
        }
        while (!(*w++&128)) {}
        ++index;
    } while (*w);
    return UNKNOWN;
}

/* Scan from the logical start even after horizontal scrolling. Only
 * the visible slice has attributes. No colour data lives in the file. */
static Byte ink[WIDTH];
static Byte *first,*end;
static void paint(Byte *a,Byte *b,Byte color)
{
    if (b<=first) return;
    if (a<first) a=first;
    while (a<b && a-first<WIDTH) ink[a++-first]=color;
}

static void highlight(Byte *p)
{
    Byte cmd=UNKNOWN,expect=1,condition=0,quote,kind,c,plain=0;
    Byte *s,*v,*q;
    memset(ink,NORMAL,WIDTH);
    while (p<end && p<first+WIDTH) {
        c=*p;
        if (c==' ') { ++p; continue; }
        if (expect && c==':') { paint(p,end,LABEL); return; }
        if ((expect && c=='@') || (!plain && (c=='(' || c==')' || c=='=' ||
            (c=='+' && cmd==K_COPY))) || c=='>' || c=='<') {
            paint(p,p+1,SPECIAL);
            ++p;
            if (c=='>' || c=='<') plain=expect=0;
            continue;
        }
        s=p++;
        quote=c=='"';
        if (plain) {
            while (p<end) {
                if (!quote && (*p=='>' || *p=='<')) break;
                if (*p++=='"') quote^=1;
            }
            kind=NORMAL;
        } else {
            while (p<end) {
                Byte ch=*p;
                if (!quote && (ch==' ' || ch=='/' || ch=='(' || ch==')' ||
                    ch=='=' || ch=='>' || ch=='<' || (ch=='+' && cmd==K_COPY))) break;
                if (ch=='"') quote^=1;
                ++p;
            }
            kind=c=='/' ? SWITCH : ARG;
            if (expect) {
                cmd=keyword(s,p);
                expect=cmd==K_ELSE;
                if (cmd==UNKNOWN || (cmd>=K_IN && cmd<=K_OFF)) return;
                kind=CMD;
                if (cmd==K_REM) { paint(s,p,CMD); return; }
                if (cmd==K_IF) condition=2;
                if (cmd==K_PAUSE || cmd==K_ECHO_DOT) plain=1;
            } else if (condition) {
                if (condition==1 || keyword(s,p)!=K_NOT) {
                    --condition;
                    if (!condition) expect=1;
                }
            } else if (cmd==K_FOR) {
                Byte k=keyword(s,p);
                if (k==K_IN || k==K_DO) kind=CMD;
                if (k==K_DO) expect=1;
            } else if (kind!=SWITCH && cmd<=K_CHOICE) {
                Byte k=(c&127)=='o' ? keyword(s,p) : UNKNOWN;
                if (cmd!=K_ECHO || (k!=K_ON && k!=K_OFF)) kind=NORMAL;
                plain=1;
            }
        }
        if (kind!=NORMAL) paint(s,p,kind);
        if (kind==CMD) continue;
        /* Percent expressions override argument, switch and message ink. */
        for (v=s;v<p;++v) {
            if (*v!='%' || v+1==p) continue;
            q=v+1;
            if (*q>='0' && *q<='9') ++q;
            else if (*q=='%' && q+1<p && (q[1]&127)>='a' && (q[1]&127)<='z') q+=2;
            else {
                while (q<p && *q!='%') ++q;
                if (q==p) break;
                ++q;
            }
            paint(v,q,WHITE);
            v=q-1;
        }
    }
}

static Word eol(Word i)
{
    while (i<length && text[i]!=13) ++i;
    return i;
}
static Word prev(Word i)
{
    if (i) --i;
    while (i && text[i-1]!=13) --i;
    return i;
}

static Word draw(Word i,Byte y)
{
    Word n=eol(i),at=(Word)y*40;
    Byte j,more=n-i>left+WIDTH;
    end=text+n;
    first=text+i+left;
    SCREEN[at]=93;
    j=0;
    if (first<end) {
        Byte count=more ? WIDTH : end-first;
        highlight(text+i);
        do {
            Byte a=ink[j];
            SCREEN[at+1+j]=code(first[j])|(a&128);
            COLOR[at+1+j]=a;
        } while (++j<count);
    }
    while (j<WIDTH) {
        SCREEN[at+1+j]=32;
        COLOR[at+1+j]=NORMAL;
        ++j;
    }
    SCREEN[at+39]=more ? 62 : 93;
    COLOR[at+39]=more ? NORMAL : FRAME;
    return n<length ? n+1 : length;
}

static void render(void)
{
    Word i=top;
    Byte y;
    for (y=1;y<=ROWS;++y) i=draw(i,y);
}

/* Move rows in display order or reverse order to handle overlap.
 * Restore the KERNAL between rows so keyboard scans can continue. */
static void scroll(Byte down,Byte start)
{
    Word to=(Word)(down ? start : ROWS)*40;
    Word from=down ? to+40 : to-40;
    while (start++<ROWS) {
        __asm { php
                sei
                lda $01
                pha
                lda #$35
                sta $01 }
        memcpy(SCREEN+to,SCREEN+from,40);
        __asm { pla
                sta $01
                plp }
        memcpy(COLOR+to,COLOR+from,40);
        to=from;
        from+=down ? 40 : -40;
    }
}

static Byte y=1;
static Byte insert(Word i,Byte c)
{
    if (length==capacity) return 0;
    memmove(text+i+1,text+i,length-i);
    text[i]=c;
    ++length;
    return 1;
}

static void edit(Byte c)
{
    Word col=pos-line,n;
    Byte redraw=0;
    if (c==157) {
        if (!pos) return;
        --pos;
        if (!col) { line=prev(line); --row; --y; }
    } else if (c==29) {
        if (pos==length) return;
        if (text[pos++]==13) { line=pos; ++row; ++y; }
    } else if (c==145 || c==17) {
        if (c==145) {
            if (!line) return;
            n=line-1; line=prev(line); --row; --y;
        } else {
            n=eol(line);
            if (n==length) return;
            line=n+1; n=eol(line); ++row; ++y;
        }
        pos=line+col;
        if (pos>n) pos=n;
    } else if (c==19) {
        top=pos=line=row=0; y=1; redraw=2;
    } else if (!c || c==13) {
        if (!insert(c ? pos : line,13)) return;
        /* At the bottom the first shift is empty. The viewport scroll
         * below then carries the shortened line up with the other rows. */
        if (!left) {
            scroll(0,y+(c!=0));
            if (c) draw(line,y);
            redraw=1;
        } else redraw=2;
        if (c) { line=++pos; ++row; ++y; }
        else pos=line;
    } else if (c==DEL) {
        if (!pos) return;
        redraw=1;
        if (!col) { line=prev(line); --row; --y; redraw=2; }
        --pos; --length;
        memmove(text+pos,text+pos+1,length-pos);
    } else if (c==148) {
        if (!insert(pos,32)) return;
        redraw=1;
    } else if (c>=32 && (c<128 || c>=160)) {
        if (pos<length && text[pos]!=13) text[pos]=c;
        else if (!insert(pos,c)) return;
        ++pos;
        redraw=1;
    }
    col=pos-line;
    if (col<left || col>=left+WIDTH) {
        left=(col<left ? col : col-(WIDTH-8)) & 0xfff8;
        redraw=2;
    }
    if (!y || y>ROWS) {
        Byte down=y!=0;
        top=down ? eol(top)+1 : line;
        y=down ? ROWS : 1;
        if (redraw!=2) { scroll(down,1); redraw=1; }
    }
    if (redraw==2) render();
    else if (redraw) draw(line,y);
}

static Byte out;
static void label(const char *s)
{
    /* Callers limit text to 38 cells, including the 26-byte filename tail. */
    while (*s) SCREEN[960+out++]=code(*s++);
}
static __noinline void pad(Byte stop)
{
    while (out<stop) SCREEN[960+out++]=32;
}
static void bar(const char *s)
{
    out=0; pad(39);
    out=1; label(s);
}
static void number(Word n)
{
    static const Word places[]={1000,100,10,1};
    Byte i=0;
    while (i<3 && n<places[i]) ++i;
    do {
        Word d=places[i];
        Byte c=48;
        while (n>=d) { ++c; n-=d; }
        SCREEN[960+out++]=c;
    } while (++i<4);
}

static Byte key(void)
{
    return __asm { jsr $ffe4; sta accu };
}
static Byte waitkey(void)
{
    Byte c;
    do c=key(); while (!c);
    return c;
}
static Byte getedit(void)
{
    static Byte held;
    Word x=(pos-line-left+4)*8;
    Byte c,t=REG(162);
    /* Write final cells directly. Clearing the strip first causes flicker. */
    /* Borrow the left margin for three- and four-digit line numbers. */
    out=0; label(" Ln "+(row>=99)); number(row+1);
    label(" Col "); number(pos-line+1);
    pad(14); label(" Free:"); number(capacity-length);
    pad(26);
    REG(0xd000)=x;
    REG(0xd010)=x>>8;
    REG(0xd001)=50+y*8;
    REG(0xd015)=1;
    for (;;) {
        if (REG(197)==0 && (REG(653)&4)) {
            if (!held) { held=1; c=0; break; }
        } else held=0;
        c=key();
        if (c) break;
        if ((Byte)(REG(162)-t)>=30) {
            REG(0xd015)^=1;
            t=REG(162);
        }
    }
    REG(0xd015)=0;
    return c;
}

static void frame(void)
{
    Byte i;
    const char *s=*path ? name : "Untitled";
    memset(COLOR,FRAME,960);
    memset(COLOR+960,WHITE,40);
    memset(SCREEN,64,40);
    memset(SCREEN+920,64,40);
    SCREEN[0]=112; SCREEN[39]=110;
    SCREEN[920]=109; SCREEN[959]=125;
    memset(SCREEN+12,160,16);
    memset(COLOR+12,15,16);
    i=(40-strlen(s))/2;
    while (*s) {
        Byte c=*s++;
        if (*path && c>='a' && c<='z') c|=128;
        SCREEN[i++]=code(c)|128;
    }
    out=26; label("RUN/STOP:quit ");
    render();
}

static Byte filename(void)
{
    char *p=path;
    Byte dot=0;
    name=p;
    while (*p) {
        if (*p==':' || *p=='\\') { name=p+1; dot=0; }
        if (*p=='.') dot=1;
        ++p;
    }
    if (p==name) return DOSINVALID;
    if (!dot) {
        if (p-path>DOSPATHSIZE-5) return DOSINVALID;
        strcpy(p,".BAT");
        p+=4;
    }
    return p-name>16 ? DOSINVALID : 0;
}

static Byte load(void)
{
    Byte h,r,c,cr=0;
    Word n;
    r=dosfopen(path,DOSREAD,DOSSEQ,&h);
    if (r) return r==DOSMISSING ? 0 : r;
    for (;;) {
        /* Normalize in place. Probe EOF separately for an exact fit. */
        Byte extra;
        Word room=capacity-length;
        Byte *src=room ? text+length : &extra;
        r=dosfread(h,src,room ? room : 1,&n);
        if (r || !n) break;
        do {
            c=*src++;
            if (cr && c==10) { cr=0; continue; }
            cr=c==13;
            if (length==capacity) { r=DOSFULL; break; }
            if (c==10) c=13;
            text[length++]=c==13 || (c>=32 && (c<128 || c>=160)) ? c : '.';
        } while (--n);
        if (r) break;
    }
    c=dosfclose(h);
    return r ? r : c;
}

static Byte yes(const char *s)
{
    Byte c;
    bar(s);
    label(" (Y/N)?");
    do c=waitkey()&127; while (c!='y' && c!='n' && c!=STOP);
    return c=='y';
}
static Byte askname(void)
{
    Byte c,n=0;
    for (;;) {
        bar("File name: ");
        path[n]=0;
        label(path+(n>26 ? n-26 : 0));
        SCREEN[960+out]=100;
        c=waitkey();
        if (c==STOP) return 0;
        if (c==13) {
            if (!n) return 0;
            if (!filename()) return 1;
        } else if (c==DEL) {
            if (n) --n;
        } else if (c>=32 && (c<128 || c>=160) && n<DOSPATHSIZE-1) path[n++]=c;
    }
}

/* Closing publishes a staged replacement. Never publish a short write. */
static Byte save(void)
{
    Byte h,r,c,mode=DOSCREATE;
    Word n;
    if (!yes("Save changes")) return 0;
    for (;;) {
        if (!*path && !askname()) return 0;
        bar("Saving...");
        r=dosfopen(path,mode,DOSSEQ,&h);
        if (r==DOSEXISTS) {
            if (yes("Overwrite existing file")) mode=DOSREPLACE;
            else *path=0;
            continue;
        }
        if (!r) {
            r=dosfwrite(h,text,length,&n);
            if (r || n!=length) { dosfabort(h); r=DOSWRITEERR; }
            else r=dosfclose(h);
        }
        if (!r) return 0;
        if (r==DOSFULL) return yes("Disk full. Continue editing");
        bar("Write failure. (R)etry or (Q)uit?");
        do c=waitkey()&127; while (c!='r' && c!='q' && c!=STOP);
        if (c!='r') return 0;
    }
}

int main(void)
{
    Byte r=0,border=REG(0xd020),bg=REG(0xd021),sprites=REG(0xd015);
    text=dosgetworkspace();
    capacity=dosgetworkspacesize();
    if (!capacity) r=DOSFULL;
    else if (dosgetargc()>1) {
        if (dosgetargc()>2 || dosgetarg(1,path,sizeof(path)) || *path=='/') r=DOSINVALID;
        else {
            r=filename();
            if (!r) r=load();
        }
    }
    if (r) {
        if (r==DOSFULL) doswrite("File too large\n");
        else { dosgeterrortext(r,path,sizeof(path)); doswrite(path); doswrite("\n"); }
        return r;
    }
    REG(0xd020)=REG(0xd021)=0;
    REG(0xd027)=15;
    /* Use the same underscore sprite as EDIT, also when invoked by a batch. */
    memset((void *)0xe400,0,64);
    REG(0xe415)=255;
    SCREEN[1016]=144;
    frame();
    for (;;) {
        Byte c=getedit();
        if (c==STOP) {
            if (!save()) break;
            frame();
        } else edit(c);
    }
    REG(0xd020)=border;
    REG(0xd021)=bg;
    REG(0xd015)=sprites;
    doscls();
    dosconwrite("BATEDIT v1.0\nBatch file editor for MCS-DOS\n(C)2026 MCS Labs\n");
    return 0;
}

