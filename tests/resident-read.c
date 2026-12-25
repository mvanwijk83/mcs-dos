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
    unsigned char h, rc;
    char *value=(char *)buf;
    /* The gateway writes through an address passed in registers. Oscar64
     * otherwise folds the CD test against the previous file byte. */
    volatile unsigned char *observed=buf;
    if (dosgetenv((char *)0x8000,value,48)!=DOSINVALID ||
        dosgetenv("DRIVE",(char *)0x8000,48)!=DOSINVALID) return 23;
    value[0]='!';
    if (dosgetenv("UNKNOWN8",value,48)!=2 ||
        dosgetenv("VER",value,1)!=DOSINVALID || observed[0]!='!') return 24;
    if (dosgetenv("DATE",value,48) || dosgetenv("TIME",value,48)) return 25;
    if (dosgetcountry((DosCountry *)0x8000)!=DOSINVALID ||
        dosgetbootdatetime((DosDateTime *)0x9fff)!=DOSINVALID ||
        dosgetdatetime((DosDateTime *)0x9fff)!=DOSINVALID) return 31;
    if (dosgetcountry((DosCountry *)buf) || observed[6] || observed[7]>2 || observed[12]>1) return 32;
    buf[2]=0xff;
    rc=dosgetdatetime((DosDateTime *)buf);
    if (!turns) {
        if (rc!=2 || observed[2]!=0xff) return 33;
    } else if (rc || observed[0]!=0xe8 || observed[1]!=7 || observed[2]!=2 ||
               observed[3]!=29 || observed[4]!=23 || observed[5]!=59 || observed[6]!=58) return 37;
    if (dosrmdir("0:forbid")!=DOSBUSY) return 1;
    if (dosfdelete((char *)0x8000)!=DOSINVALID) return 21;
    if (dosfopen((char *)0x8000,DOSREAD,DOSAUTO,&h)!=DOSINVALID) return 2;
    if (dosfstat("8:status.com",(DosStat *)0x9fe0)!=DOSINVALID) return 3;
    if (dosgetfileerror(&diagnostic) || diagnostic.code!=DOSINVALID) return 4;
    if (dosgeterrortext(DOSINVALID,(char *)buf,sizeof(buf)) || !buf[0]) return 5;
    if (dosfwrite(1,buf,1,&count)!=DOSBADHANDLE || count) return 6;
    if (previous && dosfclose(previous)!=DOSBADHANDLE) return 7;
    if (dosfopen("0:guard",DOSREPLACE,DOSSEQ,&h)) return 16;
    if (dosgetenv("testvar",value,48) || observed[0]!='9' ||
        dosgetenv("DATE",value,48)!=DOSBUSY || observed[0]!='9') return 26;
    rc=dosgetbootdatetime((DosDateTime *)buf);
    if (rc && rc!=2) return 37;
    if (dosgetdatetime((DosDateTime *)buf)!=DOSBUSY || observed[0]!='9') return 34;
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
    if (dosfread(h,buf,1,&count) || count!=1 || observed[0]) return 11;
    if (dosgetdatetime((DosDateTime *)buf)!=DOSBUSY || observed[0] ||
        dosgetcountry((DosCountry *)buf) || observed[7]>2 || observed[12]>1) return 35;
    if (dosgetenv("TIME",value,48)!=DOSBUSY || dosgetenv("CD",value,48) ||
        observed[0]!='8' || observed[1]!=':' || observed[2]!=0x5c) return 27;
    if (dosgetenv("CWD",value,48) || observed[0]!=0x5c ||
        dosgetenv("TESTVAR",value,48) || observed[0]!='9') return 28;
    if (dosgetenv("ERRORLEVEL",value,48) ||
        (turns && (observed[0]!='4' || observed[1]!='2' || observed[2]))) return 29;
    if (dosfread(h,buf,1,&count) || count!=1 || observed[0]!=128) return 30;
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
        if (dosfclose(1)!=DOSBUSY || dosgetenv("ver",(char *)buf,48)!=DOSBUSY) step=12;
        if (dosgetcountry((DosCountry *)buf)!=DOSBUSY ||
            dosgetdatetime((DosDateTime *)buf)!=DOSBUSY) step=36;
        return DOSREQUESTIO;
    }
    if (dosevent==DOSFILEIO) {
        step=verify();
        ++turns;
    }
    return 0;
}
