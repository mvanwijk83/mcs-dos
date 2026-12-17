/* The example builder supplies the two signatures and C payload arrays. */
#include <mcsdos.h>
#include <string.h>

static void number(unsigned char n)
{
    if (n>=100) dosputchar('0'+n/100);
    if (n>=10) dosputchar('0'+n/10%10);
    dosputchar('0'+n%10);
}

static unsigned char check(unsigned long signature, const char *name)
{
    unsigned char id=0, owner, reply;
    while ((id=dosfindtsr(signature,id))) {
        owner=0;
        if (doscalltsr(id,1,&owner,1,&reply) || owner!=id) {
            doswrite("Message failed\n");
            return 1;
        }
        doswrite(name);
        number(id);
        doswrite(" count ");
        number(reply);
        dosnewline();
    }
    return 0;
}

int main(void)
{
    DosKeep k;
    char arg[10];
    unsigned char fail[]={0xa9,77,0x60};
    k.signature=CSIG;
    k.image=payload;
    k.length=sizeof(payload);
    k.entry=0;
    k.fixups=fixups;
    k.count=sizeof(fixups)/3;
    k.events=DOSINIT|DOSMESSAGE;
    if (dosgetargc()>1) {
        if (dosgetarg(1,arg,sizeof(arg))) return 1;
        if (!strcmp(arg,"check")) {
            if (check(ASIG,"ASM ID ") || check(CSIG,"C ID ")) return 1;
            return doswrite("Check complete\n");
        }
        if (!strcmp(arg,"drop")) return dosremovetsr(dosfindtsr(CSIG,0));
        if (!strcmp(arg,"fail")) {
            k.image=fail;
            k.length=sizeof(fail);
            k.count=0;
        } else if (!strcmp(arg,"bad")) {
            k.entry=k.length;
        } else return doswrite("CTSR [check|drop|fail|bad]\n");
    }
    unsigned char error=doskeep(&k);
    doswrite("Install refused\n");
    return error;
}
