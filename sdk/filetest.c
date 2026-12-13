/* A non-destructive binary round trip. CREATE refuses existing files. */
#include <mcsdos.h>
static unsigned char bytes[513], a, b;
static unsigned int n;
static char path[128];

static unsigned char test(void)
{
    unsigned int i;
    for (i=0;i<sizeof(bytes);++i) bytes[i] = i;
    if (dosfopen(path,DOSCREATE,DOSSEQ,&a)) return 1;
    if (dosfwrite(a,bytes,512,&n) || n!=512 || dosfclose(a)) return 2;
    if (dosfopen(path,DOSAPPEND,DOSAUTO,&a) ||
        dosfwrite(a,bytes,1,&n) || n!=1 || dosfclose(a)) return 3;
    if (dosfopen(path,DOSREPLACE,DOSAUTO,&a) ||
        dosfwrite(a,bytes,7,&n) || dosfabort(a)) return 4;
    if (dosfopen(path,DOSREAD,DOSAUTO,&a) || dosfopen(path,DOSREAD,DOSAUTO,&b)) return 5;
    if (dosfread(b,bytes,7,&n) || n!=7 || dosfread(a,bytes,sizeof(bytes),&n) || n!=513) return 6;
    for (i=0;i<513;++i) if (bytes[i]!=(unsigned char)i) return 7;
    if (dosfread(a,bytes,1,&n) || n || dosfread(b,bytes,1,&n) || n!=1 || bytes[0]!=7) return 8;
    if (dosfclose(a) || dosfclose(b) || dosfclose(a)!=DOSBADHANDLE) return 9;
    return 0;
}

int main(void)
{
    DosError detail;
    if (dosgetargc()!=2 || dosgetarg(1,path,sizeof(path))) return doswrite("FILETEST newfile\n");
    unsigned char step = test();
    if (step) {
        dosgetfileerror(&detail);
        dosprintfileerror();
        doswrite("Failed step ");
        dosputchar('0'+step);
        dosnewline();
        return detail.code ? detail.code : step;
    }
    return doswrite("Verified 513 bytes\n");
}
