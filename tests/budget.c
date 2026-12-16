/* One archive writer and 254 two-pass member reads, without ID reuse. */
#include <mcsdos.h>
static unsigned char writer, reader, byte;
static unsigned int done;
static DosFind entry;
static DosStat info;
int main(void)
{
    if (dosfopen("0:trial",DOSCREATE,DOSSEQ,&writer)) return 1;
    if (dosfindfirst("0:absent??",&entry)!=DOSEND) return 2;
    if (dosfindfirst("0:pat*",&entry) || dosfindclose()) return 3;
    for (unsigned int i=0;i<254;++i) {
        if (dosfopen("0:pattern",DOSREAD,DOSAUTO,&reader) || reader!=i+2) return 4;
        if (dosfread(reader,&byte,1,&done) || done!=1 || dosfseek(reader,0)) return 5;
        if (dosfread(reader,&byte,1,&done) || done!=1 || dosfclose(reader)) return 6;
    }
    if (dosfopen("0:pattern",DOSREAD,DOSAUTO,&reader)!=DOSBUSY) return 7;
    if (dosfstat("0:pattern",&info) || dosfindfirst("0:pat*",&entry)) return 8;
    if (dosfwrite(writer,&byte,1,&done) || done!=1 || dosfabort(writer)) return 9;
    /* FCOPY needs no public ID, even after all 255 have been issued. */
    if (dosfcopy("0:pattern","0:private",DOSCREATE) ||
        dosfclose(reader)!=DOSBADHANDLE ||
        dosfopen("0:pattern",DOSREAD,DOSAUTO,&reader)!=DOSBUSY) return 10;
    return doswrite("254 members OK\n");
}
