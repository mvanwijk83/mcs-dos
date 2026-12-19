/* SNAP.COM. DOSKEY only queues work. DOSFILEIO owns the quiet prompt. */
#include <resident.h>
#include <mcsdos.h>

typedef unsigned char Byte;
enum { SAVE=1, VIEW, ERASE };
static Byte action, next=1, slot;
/* SET permits 32 bytes. Leave room for a separator, 0.SNP and NUL. */
static char path[32+1+6];
static Byte cells[1001];
static unsigned int count;

/* The shell screen lives under the KERNAL. Exchange one row at a time
 * with interrupts masked only while ROM is hidden. In the viewer the
 * same buffer holds the original screen, including reverse video. */
static __noinline void screen(Byte swap)
{
    volatile Byte *ram=(volatile Byte *)0xe000;
    unsigned int i=0;
    do {
        Byte n=40;
        __asm { php; sei; lda #$34; sta $01 }
        do {
            Byte c=ram[i];
            if (swap) ram[i]=cells[i];
            cells[i]=c;
            ++i;
        } while (--n);
        __asm { lda #$36; sta $01; plp }
    } while (i<1000);
}

static void show(void)
{
    Byte key;
    screen(1);
    do key=__asm { jsr $ffe4; sta accu }; while (key!=3);
    screen(1);
}

static Byte perform(void)
{
    Byte h,err;
    unsigned int i;
    /* Read once per operation, before opening anything. Only an absent
     * setting may fall back to the current directory on query failure. */
    err=dosgetenv("SNAPPATH",path,33);
    if (err==2) path[0]=0;
    else if (err) return err;
    i=0;
    while (path[i]) ++i;
    if (i && path[i-1]!=0x5c && path[i-1]!=':') path[i++]=0x5c;
    path[i++]=slot;
    path[i++]='.';
    path[i++]='s';
    path[i++]='n';
    path[i++]='p';
    path[i]=0;
    if (action==ERASE) return dosfdelete(path);
    if (action==SAVE) {
        screen(0);
        for (i=0;i<1000;++i) {
            Byte c=cells[i]&127;
            cells[i]=c<32 ? c+64 : c<64 ? c : c<96 ? c+128 : c+64;
        }
        err=dosfopen(path,DOSREPLACE,DOSSEQ,&h);
        if (err) return err;
        err=dosfwrite(h,cells,1000,&count);
        if (err || count!=1000) {
            dosfabort(h);
            return err ? err : DOSWRITEERR;
        }
        err=dosfclose(h);
        if (!err && ++next==10) next=0;
        return err;
    }
    err=dosfopen(path,DOSREAD,DOSSEQ,&h);
    if (err) return err;
    err=dosfread(h,cells,sizeof(cells),&count);
    if (dosfclose(h) || err || count!=1000) return DOSREADERR;
    for (i=0;i<1000;++i) {
        Byte c=cells[i];
        if (c<32 || (c>=128 && c<160)) return DOSREADERR;
        cells[i]=c<64 ? c : c<96 ? c-64 : c<128 ? c-32 :
                 c<192 ? c-64 : c-128;
    }
    show();
    return 0;
}

Byte resident(void)
{
    /* Physical matrix positions distinguish HOME from CTRL-S, CTRL-R
     * from CTRL-9, and ordinary 0 from Commodore-0. */
    static const Byte digits[]={35,56,59,8,11,16,19,24,27,32};
    static const Byte eraseKeys[]={0x30,0x81,0x95,0x96,0x97,0x98,0x99,0x9a,0x9b,0x29};
    static const Byte viewKeys[]={0x92,0x90,5,0x1c,0x9f,0x9c,0x1e,0x1f,0x9e,0x12};
    Byte i,err;
    if (dosevent==DOSINVOKE) {
        const char *p;
        if (dosinvargc!=2) return DOSPASSTHROUGH;
        p=dosinvargv[1];
        if ((p[0]&127)=='q' && (!p[1] || ((p[1]&127)=='u' &&
            (p[2]&127)=='i' && (p[3]&127)=='t' && !p[4]))) return DOSTERMINATE;
        return DOSPASSTHROUGH;
    }
    if (dosevent==DOSKEY) {
        if (doskeyflags!=132 && doskeyflags!=130) return doscommand;
        if (doskeyflags==132 && doskeyscan==13 && doscommand==19) {
            i=next;
            action=SAVE;
        } else {
            for (i=0;i<10 && digits[i]!=doskeyscan;++i) {}
            if (i==10 || doscommand!=(doskeyflags==132 ? viewKeys[i] : eraseKeys[i]))
                return doscommand;
            action=doskeyflags==132 ? VIEW : ERASE;
        }
        slot='0'+i;
        doskeyio=DOSREQUESTIO;
    } else if (dosevent==DOSPROMPT) {
        /* Never carry a delayed operation across a command or path change. */
        action=0;
    } else if (dosevent==DOSFILEIO && action) {
        err=perform();
        if (err && (action==SAVE || err!=DOSMISSING)) {
            static const char message[]="SNAP: DOS 00   RUN/STOP";
            for (i=0;i<sizeof(message)-1;++i) cells[i]=message[i]&127;
            cells[10]='0'+err/10;
            cells[11]='0'+err%10;
            for (count=i;count<1000;++count) cells[count]=32;
            show();
        }
        action=0;
    }
    return 0;
}
