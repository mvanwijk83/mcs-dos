/* One explicit operation per MESSAGE. Never retain a handle across turns. */
#include <resident.h>
#include <mcsdos.h>

static char path[80];
static unsigned char pending, result[4];
static unsigned int count;
static unsigned long pos;

static unsigned char sample(unsigned char h, unsigned char offset, unsigned char *dst)
{
    unsigned char err=dosfseek(h,offset);
    if (!err) err=dosftell(h,&pos);
    if (!err && pos!=offset) return DOSREADERR;
    if (!err) err=dosfread(h,dst,1,&count);
    return err ? err : count ? DOSOK : DOSRANGE;
}

static unsigned char perform(void)
{
    unsigned char h, err, closeerr;
    if (pending==6) {
        err=dosfopen(path,DOSREAD,DOSSEQ,&h);
        if (err) return err;
        err=sample(h,4,result+3);
        if (!err) err=sample(h,0,result+2);
        closeerr=dosfclose(h);
        return err ? err : closeerr;
    }
    err=dosfopen(path,pending<=3 ? pending : DOSREPLACE,DOSSEQ,&h);
    if (err) return err;
    err=dosfwrite(h,pending==1 ? "one\r" : pending==2 ? "two\r" :
                  pending==3 ? "add\r" : "bad\r",4,&count);
    if (err || count!=4) {
        dosfabort(h);
        return err ? err : DOSWRITEERR;
    }
    if (pending==4) return dosfabort(h);
    if (pending==5) return DOSOK; /* Deliberate leak to test automatic abort. */
    return dosfclose(h);
}

unsigned char resident(void)
{
    unsigned char i,*msg=dosmsgptr;
    if (dosevent==DOSMESSAGE) {
        if (!doscommand) {
            if (dosmsglen!=sizeof(result)) return DOSINVALID;
            for (i=0;i<sizeof(result);++i) msg[i]=result[i];
        } else {
            if (pending) return DOSBUSY;
            if (doscommand>6 || !dosmsglen || dosmsglen>=sizeof(path)) return DOSINVALID;
            for (i=0;i<dosmsglen;++i) path[i]=msg[i];
            path[i]=0;
            pending=doscommand;
            result[0]=0;
        }
    } else if (dosevent==DOSPROMPT && pending) return DOSREQUESTIO;
    else if (dosevent==DOSFILEIO && pending) {
        result[1]=perform();
        result[0]=pending;
        pending=0;
    }
    return 0;
}
