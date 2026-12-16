/* Read one FILEMAN-sized window, preserving disk order and DEL entries. */
#include <mcsdos.h>
#include <stdlib.h>
#include <string.h>

static DosFind page[19];
static char path[DOSPATHSIZE], text[40];
static unsigned long mask;
static unsigned char count;

static void number(unsigned int n)
{
    utoa(n,text,10);
    doswrite(text);
}

int main(void)
{
    unsigned char argc=dosgetargc(), i, r, drives;
    unsigned long n=0;
    strcpy(path,".");
    if (argc>3 || (argc>1 && dosgetarg(1,path,sizeof(path)))) goto usage;
    drives=!strcmp(path,"/d") || !strcmp(path,"/D");
    if (argc==3) {
        if (dosgetarg(2,text,6) || !*text) goto usage;
        for (i=0;text[i];++i) {
            if (text[i]<'0' || text[i]>'9') goto usage;
            n=n*10+(text[i]-'0');
        }
        if (n>(drives ? 30UL : 65535UL)) goto usage;
    }
    if (drives) {
        r=dosgetdrives((unsigned char)n,&mask);
        if (!r) {
            doswrite("Drives:");
            for (i=0;i<=30;++i,mask>>=1)
                if (mask&1) { dosputchar(' '); number(i); }
            dosnewline();
            return 0;
        }
    } else {
        r=dosreaddir(path,(unsigned int)n,page,19,0,&count);
        if (!r) {
            for (i=0;i<count;++i) {
                DosFind *e=page+i;
                dosputchar(e->flags&DOSDIRECTORY ? 'D' : e->type==DOSDEL ? 'd' :
                    e->type>=DOSSEQ && e->type<=DOSREL ? "spur"[e->type-DOSSEQ] : '?');
                dosputchar(' ');
                doswrite(e->name);
                dosnewline();
            }
            doswrite("Entries: "); number(count); dosnewline();
            return 0;
        }
    }
    if (!dosgeterrortext(r,text,sizeof(text))) doswrite(text);
    else { doswrite("DOS "); number(r); }
    dosnewline();
    return r;
usage:
    doswrite("DIRPAGE [directory [offset]]\nDIRPAGE /D [upper]\n");
    return 1;
}
