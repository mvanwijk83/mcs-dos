/* The payload, fixups and signature are supplied by tsr-examples.js. */
#include <mcsdos.h>
#include <stdlib.h>
#include <string.h>

static void number(unsigned int n)
{
    char text[6];
    utoa(n,text,10);
    doswrite(text);
}

static unsigned char report(void)
{
    unsigned char id=dosfindtsr(CSIG,0), reply;
    unsigned int counts[5];
    if (!id) return doswrite("No EVENTS resident.\n");
    while (id) {
        if (doscalltsr(id,0,counts,sizeof(counts),&reply) || reply) return 1;
        doswrite("ID "); number(id);
        doswrite("  Prompt "); number(counts[0]);
        doswrite("  Timer "); number(counts[1]);
        doswrite("\n       Idle "); number(counts[2]);
        doswrite("  Keys "); number(counts[3]);
        doswrite("  IO "); number(counts[4]);
        dosnewline();
        id=dosfindtsr(CSIG,id);
    }
    return 0;
}

int main(void)
{
    DosKeep k;
    char arg[10];
    k.signature=CSIG;
    k.image=payload;
    k.length=sizeof(payload);
    k.entry=0;
    k.fixups=fixups;
    k.count=sizeof(fixups)/3;
    k.events=DOSMESSAGE|DOSTIMER|DOSPROMPT|DOSKEY|DOSIDLE;
    k.interval=60;
    if (dosgetargc()>1) {
        if (dosgetargc()!=2 || dosgetarg(1,arg,sizeof(arg))) return 1;
        if (!strcmp(arg,"check")) return report();
        if (!strcmp(arg,"timer")) k.events=DOSMESSAGE|DOSTIMER;
        else if (!strcmp(arg,"io")) k.events=DOSMESSAGE|DOSTIMER|DOSPROMPT|DOSFILEIO;
        else return doswrite("EVENTS [check|timer|io]\n");
    }
    unsigned char error=doskeep(&k);
    doswrite("Install refused\n");
    return error;
}
