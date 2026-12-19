/* VIEW.COM installs two rails. TEST exercises a temporary subrange. */
#include <mcsdos.h>
#include <string.h>

static unsigned char test(void)
{
    DosViewport v;
    unsigned char i;
    if (dossetviewport(0,0)!=DOSINVALID || dossetviewport(24,2)!=DOSINVALID ||
        dossetviewport(255,1)!=DOSINVALID || dossetviewport(1,255)!=DOSINVALID)
        return 1;
    if (dossetviewport(4,1) || doscls()) return 2;
    dosconwrite("First\nOne row");
    if (dossetviewport(6,5) || doscls()) return 3;
    dosgetviewport(&v);
    if (v.top!=6 || v.height!=5) return 4;
    for (i=0;i<8;++i) {
        *(volatile unsigned char *)646=i+1;
        dosputchar('0'+i);
        dosnewline();
    }
    return dosconwrite("Viewport OK");
}

int main(void)
{
    DosKeepViewport request;
    char arg[8];
    if (dosgetargc()>1) {
        if (dosgetargc()==2 && !dosgetarg(1,arg,sizeof(arg))) {
            if (!strcmp(arg,"test")) return test();
            if (!strcmp(arg,"drop")) return dosremovetsr(dosfindtsr(CSIG,0));
        }
        doswrite("VIEW [TEST|DROP]\n");
        return 1;
    }
    request.keep.signature=CSIG;
    request.keep.image=payload;
    request.keep.length=sizeof(payload);
    request.keep.entry=0;
    request.keep.fixups=fixups;
    request.keep.count=sizeof(fixups)/3;
    request.keep.events=DOSPROMPT;
    request.keep.interval=0;
    request.view.top=1;
    request.view.height=23;
    if (doskeepviewport(&request)==DOSBUSY)
        doswrite("Viewport already owned\n");
    else
        doswrite("Cannot install VIEW\n");
    return 1;
}
