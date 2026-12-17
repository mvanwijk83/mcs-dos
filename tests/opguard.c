/* Only on the disposable VICE test disk. 10: aliases its root. */
#include <mcsdos.h>
#include <stdlib.h>
#include <string.h>
static unsigned char h,buf[513];
static unsigned int got;
static DosDateTime dt={2024,2,29,12,34,56};
static DosStat info;
static DosError last;
static char text[8];
static unsigned char check(void)
{
    if (dosfdelete((const char *)0x7fff)!=DOSINVALID ||
        dosfrename("8:data",(char *)dosgetmem())!=DOSINVALID ||
        dosfdelete("8:*")!=DOSINVALID || dosrmdir("10:")!=DOSINVALID ||
        dosfcopy("8:data","0:bad",DOSAPPEND)!=DOSINVALID ||
        dosfsetattr("8:data",2)!=DOSINVALID) return 1;
    if (dosfdelete("10:guard.com")!=DOSBUSY ||
        dosfdelete("10:live.bat")!=DOSBUSY ||
        dosfrename("8:data","0:new")!=DOSBADPATH) return 2;
    if (dosfopen("8:data",DOSREAD,DOSPRG,&h) ||
        dosfdelete("10:data")!=DOSBUSY ||
        dosfcopy("8:data","0:new",DOSCREATE)!=DOSBUSY ||
        dosfread(h,buf,2,&got) || got!=2 || buf[1]!=1 || dosfclose(h)) return 3;
    if (dosfcopy("8:data","10:data",DOSREPLACE)!=DOSBUSY ||
        dosgetfileerror(&last) || last.code!=DOSBUSY || last.device!=8) return 4;
    if (dosfcopy("8:data","0:first",DOSCREATE)) return 5;
    if (dosfcopy("8:data","0:first",DOSCREATE)!=DOSEXISTS ||
        dosfstat("0:first",&info) || info.type!=DOSPRG || info.bytes!=513) return 6;
    if (dosfsettime("0:first",&dt) || dosfstat("0:first",&info) ||
        !(info.flags&DOSDATED) || memcmp(&info.year,&dt,7)) return 7;
    if (dosfcopy("0:first","0:dated",DOSCREATE) || dosfstat("0:dated",&info) ||
        !(info.flags&DOSDATED) || memcmp(&info.year,&dt,7) || info.bytes!=513 ||
        dosfdelete("0:dated")) return 16;
    dt.year=2023;
    if (dosfsettime("0:first",&dt)!=DOSINVALID ||
        dosfsetattr("0:first",1) || dosfstat("0:first",&info) ||
        !(info.flags&DOSREADONLY) || info.year!=2024) return 8;
    if (dosfdelete("0:first")!=DOSDENIED ||
        dosfrename("0:first","second")!=DOSDENIED ||
        dosfsetattr("0:first",0) || dosfrename("0:first","second")) return 9;
    if (dosfsetattr("8:data",1) || dosfdelete("10:data")!=DOSDENIED ||
        dosfsetattr("10:data",0)) return 10;
    if (dosfcopy("0:second","10:copy",DOSCREATE) ||
        dosfrename("10:copy","data")!=DOSEXISTS ||
        dosfrename("8:copy","10:result")) return 11;
    if (dosfcopy("8:data","8:result",DOSREPLACE)) return 12;
    if (dosfdelete("0:second") || dosfstat("0:second",&info)!=DOSMISSING ||
        dosfopen("8:result",DOSREAD,DOSPRG,&h) ||
        dosfread(h,buf,sizeof(buf),&got) || got!=513 || dosfclose(h)) return 13;
    for (unsigned int i=0;i<513;i++) if (buf[i]!=(unsigned char)i) return 14;
    dt.year=2024;
    if (dosmkdir("8:folder",0)!=DOSUNSUPPORTED ||
        dosfsettime("8:data",&dt)!=DOSUNSUPPORTED ||
        dosfdelete("8:absent")!=DOSMISSING) return 15;
    return 0;
}
int main(void)
{
    unsigned char r=check();
    if (!r) doswrite("Mutation guard OK\n");
    else {
        dosgetfileerror(&last);
        doswrite("Step "); utoa(r,text,10); doswrite(text);
        doswrite(" DOS "); utoa(last.code,text,10); doswrite(text);
        doswrite(" status "); utoa(last.status,text,10); doswrite(text); dosnewline();
    }
    return r;
}
