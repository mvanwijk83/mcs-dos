/* The example builder supplies CSIG, payload and fixups. */
#include <mcsdos.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    DosKeep k;
    char arg[80];
    unsigned char id=dosfindtsr(CSIG,0), reply, err, op, r[4];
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
    if (!id) return doswrite("Run RWRITE first.\n");
    if (dosgetargc()<2 || dosgetarg(1,arg,sizeof(arg))) goto usage;
    if (dosgetargc()==2 && !strcmp(arg,"check")) {
        err=doscalltsr(id,0,r,sizeof(r),&reply);
        if (err || reply) return 1;
        if (!r[0]) return doswrite("No result yet.\n");
        if (r[1]) {
            utoa(r[1],arg,10);
            doswrite("DOS "); doswrite(arg); dosnewline();
        } else if (r[0]==6) {
            doswrite("Offset 4: "); dosputchar(r[3]);
            doswrite("  Offset 0: "); dosputchar(r[2]); dosnewline();
        } else doswrite(r[0]==4 ? "Aborted.\n" : r[0]==5 ? "Left open.\n" : "Committed.\n");
        return r[1];
    }
    if (dosgetargc()!=3) goto usage;
    if (!strcmp(arg,"new")) op=1;
    else if (!strcmp(arg,"replace")) op=2;
    else if (!strcmp(arg,"append")) op=3;
    else if (!strcmp(arg,"abort")) op=4;
    else if (!strcmp(arg,"leak")) op=5;
    else if (!strcmp(arg,"seek")) op=6;
    else goto usage;
    if (dosgetarg(2,arg,sizeof(arg)) || !*arg) goto usage;
    err=doscalltsr(id,op,arg,strlen(arg),&reply);
    if (err || reply) return doswrite("Request refused.\n");
    return 0;
usage:
    return doswrite("RWRITE check\nRWRITE new|replace|append path\nRWRITE abort|leak|seek path\n");
}
