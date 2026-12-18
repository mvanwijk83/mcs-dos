/* The builder prepends the relocated image template and fixups. */
#include <string.h>
#include <ctype.h>

int main(void)
{
    DosKeep k;
    char arg[6];
    unsigned char id=dosfindtsr(CSIG,0),err,n;
    char *file=(char *)payload+IMAGE_SIZE+1;
    if (dosgetargc()!=1) {
        if (dosgetargc()!=2 || dosgetarg(1,arg,sizeof(arg)) ||
            tolower(arg[0])!='q' || (arg[1] && (tolower(arg[1])!='u' ||
            tolower(arg[2])!='i' || tolower(arg[3])!='t' || arg[4])))
            return doswrite("SNAP [Q|QUIT]\n");
        return id ? dosremovetsr(id) : 0;
    }
    if (id) return doswrite("SNAP.COM: Already installed\n");
    /* A missing variable keeps the name relative. Resolve an explicit
     * directory once, including a drive's remembered directory for "8:". */
    err=dosgetenv("SNAPPATH",file,DOSPATHSIZE);
    if (err==2 || (!err && !*file)) strcpy(file,"0.snp");
    else {
        if (err) goto invalid;
        n=strlen(file);
        if (n>DOSPATHSIZE-7) goto invalid;
        if (file[n-1]!=0x5c && file[n-1]!=':') strcat(file,"\\");
        strcat(file,"0.snp");
        if (dosresolvepath(file,file,DOSPATHSIZE)) goto invalid;
    }
    n=strlen(file);
    payload[IMAGE_SIZE]=n-5;
    k.signature=CSIG;
    k.image=payload;
    k.length=IMAGE_SIZE+1+n+1;
    k.entry=0;
    k.fixups=fixups;
    k.count=sizeof(fixups)/3;
    k.events=DOSKEY|DOSPROMPT|DOSFILEIO;
    dosconwrite("SNAP.COM: Installed\n");
    return doskeep(&k);
invalid:
    dosconwrite("SNAP.COM: Invalid SNAPPATH\n");
    return DOSBADPATH;
}
