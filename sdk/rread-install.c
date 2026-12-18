#include <mcsdos.h>
#include <stdlib.h>
#include <string.h>

static void number(unsigned int n)
{
    char s[6];
    utoa(n,s,10);
    doswrite(s);
}

int main(void)
{
    DosKeep k;
    char arg[80];
    unsigned char id=dosfindtsr(CSIG,0), reply, err, op=1, r[5];
    if (dosgetargc()==1 && !id) {
        k.signature=CSIG;
        k.image=payload;
        k.length=sizeof(payload);
        k.entry=0;
        k.fixups=fixups;
        k.count=sizeof(fixups)/3;
        k.events=DOSMESSAGE|DOSPROMPT|DOSFILEIO;
        return doskeep(&k);
    }
    if (!id) return doswrite("Run RREAD first.\n");
    if (dosgetargc()<2 || dosgetargc()>3 || dosgetarg(1,arg,sizeof(arg))) goto usage;
    if (dosgetargc()==3) {
        if (strcmp(arg,"stat") || dosgetarg(2,arg,sizeof(arg))) goto usage;
        op=2;
    } else if (!strcmp(arg,"check")) {
        err=doscalltsr(id,0,r,sizeof(r),&reply);
        if (err || reply) return 1;
        if (!r[0]) return doswrite("No result yet.\n");
        if (r[1]) {
            doswrite("DOS "); number(r[1]);
        } else if (r[0]==2) {
            doswrite("Type "); number(r[2]);
            doswrite(" blocks "); number(*(unsigned int *)(r+3));
        } else {
            doswrite("Bytes "); number(r[2]);
            doswrite(" first "); number(r[3]);
            doswrite(" last "); number(r[4]);
        }
        dosnewline();
        return r[1];
    }
    err=doscalltsr(id,op,arg,strlen(arg),&reply);
    if (err || reply) return doswrite("Request refused.\n");
    return 0;
usage:
    return doswrite("RREAD [check|[stat] path]\n");
}
