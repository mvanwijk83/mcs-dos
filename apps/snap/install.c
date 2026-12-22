/* The builder prepends the relocated image template and fixups. */
#include <ctype.h>

int main(void)
{
    DosKeepMove k;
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
    k.keep.signature=CSIG;
    k.keep.image=payload;
    k.keep.length=sizeof(payload);
    k.keep.entry=0;
    k.keep.fixups=fixups;
    k.keep.count=sizeof(fixups)/3;
    k.keep.events=DOSKEY|DOSPROMPT|DOSFILEIO|DOSINVOKE;
    k.view.top=k.view.height=0;
    k.pointers=0;
    k.count=k.required=0;
    dosconwrite("SNAP.COM: Installed\n");
    return doskeepmove(&k);
}
