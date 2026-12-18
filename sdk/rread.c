/* One explicit request per read. MESSAGE copies the path before returning.
 * CHECK only reads the last result, so even a failed request runs once. */
#include <resident.h>
#include <mcsdos.h>

static char path[80];
static unsigned char pending, result[5], data[16];

static unsigned char read_sample(void)
{
    unsigned char h, err, closeerr;
    static unsigned int n;
    static unsigned long pos;
    static DosStat info;
    if (pending==2) {
        err=dosfstat(path,&info);
        if (!err) {
            result[2]=info.type;
            *(unsigned int *)(result+3)=info.blocks;
        }
        return err;
    }
    err=dosfopen(path,DOSREAD,DOSAUTO,&h);
    if (err) return err;
    err=dosfread(h,data,sizeof(data),&n);
    if (!err) err=dosftell(h,&pos);
    if (!err && pos!=n) err=DOSREADERR;
    if (!err) {
        result[2]=n;
        result[3]=n ? data[0] : 0;
        result[4]=n ? data[n-1] : 0;
    }
    closeerr=dosfclose(h);
    return err ? err : closeerr;
}

unsigned char resident(void)
{
    unsigned char i, *msg=dosmsgptr;
    if (dosevent==DOSMESSAGE) {
        if (!doscommand) {
            if (dosmsglen!=sizeof(result)) return DOSINVALID;
            for (i=0;i<sizeof(result);++i) msg[i]=result[i];
        } else {
            if (pending) return DOSBUSY;
            if (doscommand>2 || !dosmsglen || dosmsglen>=sizeof(path)) return DOSINVALID;
            for (i=0;i<dosmsglen;++i) path[i]=msg[i];
            path[i]=0;
            pending=doscommand;
            result[0]=0;
        }
    } else if (dosevent==DOSPROMPT && pending) return DOSREQUESTIO;
    else if (dosevent==DOSFILEIO && pending) {
        result[1]=read_sample();
        result[0]=pending;
        pending=0;
    }
    return 0;
}
