/* Installed on a disposable disk only. Test two successive turns with
 * automatic close in between. Report the first failing step by MESSAGE. */
#include <resident.h>
#include <mcsdos.h>
static unsigned char step, turns, previous;
static unsigned char buf[48];
static DosError diagnostic;
static unsigned int count;
static unsigned char verify(void)
{
    unsigned char h;
    if (dosrmdir("0:forbid")!=DOSBUSY) return 1;
    if (dosfdelete((char *)0x8000)!=DOSINVALID) return 21;
    if (dosfopen((char *)0x8000,DOSREAD,DOSAUTO,&h)!=DOSINVALID) return 2;
    if (dosfstat("8:status.com",(DosStat *)0x9fe0)!=DOSINVALID) return 3;
    if (dosgetfileerror(&diagnostic) || diagnostic.code!=DOSINVALID) return 4;
    if (dosgeterrortext(DOSINVALID,(char *)buf,sizeof(buf)) || !buf[0]) return 5;
    if (dosfwrite(1,buf,1,&count)!=DOSBADHANDLE || count) return 6;
    if (previous && dosfclose(previous)!=DOSBADHANDLE) return 7;
    if (dosfopen("0:guard",DOSREPLACE,DOSSEQ,&h)) return 16;
    if (dosfseek(h,0)!=DOSDENIED) return 17;
    if (dosfwrite(h,(void *)0x8000,1,&count)!=DOSINVALID || count) return 18;
    if (dosfclose(h)!=DOSINVALID) return 19;
    if (dosfopen("0:guard",DOSREAD,DOSAUTO,&h)!=DOSMISSING) return 20;
    if (dosfopen("8:status.com",DOSREAD,DOSPRG,&h)) return 8;
    previous=h;
    if (dosfdelete("0:forbid")!=DOSBUSY) return 22;
    if (dosfwrite(h,buf,1,&count)!=DOSDENIED || count) return 13;
    if (dosfabort(h)!=DOSDENIED) return 14;
    if (dosfseek(h,0x10000UL)!=DOSRANGE || dosfseek(h,0)) return 15;
    if (dosfread(h,(void *)0x8000,2,&count)!=DOSINVALID || count) return 9;
    if (dosfread(h,buf,65535,&count)!=DOSINVALID || count) return 10;
    if (dosfread(h,buf,2,&count) || count!=2 || buf[0] || buf[1]!=128) return 11;
    /* Deliberately leave this channel open. */
    return 0;
}
unsigned char resident(void)
{
    if (dosevent==DOSMESSAGE && dosmsglen==5) {
        dosmsgptr[0]=1;
        dosmsgptr[1]=step;
        dosmsgptr[2]=turns;
        dosmsgptr[3]=dosmsgptr[4]=0;
    }
    if (dosevent==DOSPROMPT && turns<2 && !step) {
        if (dosfclose(1)!=DOSBUSY) step=12;
        return DOSREQUESTIO;
    }
    if (dosevent==DOSFILEIO) {
        step=verify();
        ++turns;
    }
    return 0;
}
