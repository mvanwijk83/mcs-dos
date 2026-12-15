/* Run on the full, locked fixture created by native-guards.js. */
#include <mcsdos.h>
static unsigned char f;
static DosError detail;
static unsigned char payload[300];

int main(void)
{
    unsigned char err;
    unsigned int n;
    DosStat info;
    if (dosfopen("guard.com",DOSREPLACE,DOSAUTO,&f)!=DOSBUSY) return 1;
    if (dosfopen("locked",DOSAPPEND,DOSAUTO,&f)!=DOSDENIED) return 2;
    if (dosfstat("locked",&info) || !(info.flags&DOSREADONLY) ||
        (info.flags&DOSEXACT)) return 3;
    if (dosfopen("locked",DOSREAD,DOSPRG,&f)!=DOSBADTYPE) return 4;
    if (dosfopen("*.txt",DOSREAD,DOSAUTO,&f)!=DOSINVALID) return 5;
    if (dosfopen("bad,s,w",DOSCREATE,DOSAUTO,&f)!=DOSINVALID) return 6;
    if (dosfopen("locked",DOSREAD,DOSSEQ,&f) || dosfclose(f)) return 7;
    err = dosfcopy("fill","keep",DOSREPLACE);
    if (err!=DOSFULL && err!=DOSWRITEERR) return 10;
    if (dosgetfileerror(&detail) || detail.code!=err || detail.device!=8) return 11;
    err = dosfopen("keep",DOSREPLACE,DOSAUTO,&f);
    if (!err) {
        err = dosfwrite(f,payload,sizeof(payload),&n);
        if (!err) err = dosfclose(f);
    }
    if (!err || dosgetfileerror(&detail) || detail.code!=err || detail.device!=8) return 8;
    if (err!=DOSFULL && err!=DOSWRITEERR) return 9;
    dosprintfileerror();
    return doswrite("Guards OK\n");
}
