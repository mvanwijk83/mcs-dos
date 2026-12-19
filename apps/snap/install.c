/* The builder prepends the relocated image template and fixups. */
#include <ctype.h>

int main(void)
{
    DosKeep k;
    char arg[6];
    unsigned char id=dosfindtsr(CSIG,0);
    if (dosgetargc()!=1) {
        if (dosgetargc()!=2 || dosgetarg(1,arg,sizeof(arg)) ||
            tolower(arg[0])!='q' || (arg[1] && (tolower(arg[1])!='u' ||
            tolower(arg[2])!='i' || tolower(arg[3])!='t' || arg[4])))
            return doswrite("SNAP [Q|QUIT]\n");
        return id ? dosremovetsr(id) : 0;
    }
    if (id) return doswrite("SNAP.COM: Already installed\n");
    k.signature=CSIG;
    k.image=payload;
    k.length=sizeof(payload);
    k.entry=0;
    k.fixups=fixups;
    k.count=sizeof(fixups)/3;
    k.events=DOSKEY|DOSPROMPT|DOSFILEIO|DOSINVOKE;
    dosconwrite("SNAP.COM: Installed\n");
    return doskeep(&k);
}
