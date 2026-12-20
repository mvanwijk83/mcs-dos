/* RESTTEST.COM - read-only UCTRL feasibility probe, MCS-DOS API 1.0.
 * Network target 3 supplies the address. HTTP target 6 issues two GETs.
 * No DOS output while a UCI response is outstanding. */
#include <mcsdos.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned char Byte;
typedef unsigned int Word;
static volatile Byte *port;
static Byte data[897], status[257];
static Word size;
static char ip[16], url[96];
static Byte failed;

/* KERNAL jiffies, low 16 bits. */
static Word now(void)
{
    volatile Byte *j = (volatile Byte *)0xa1;
    Byte hi, lo;
    do { hi=j[0]; lo=j[1]; } while (hi!=j[0]);
    return ((Word)hi<<8)|lo;
}

static Byte waitfor(Byte mask, Byte value, Word ticks)
{
    Word start=now();
    while ((port[0]&mask)!=value)
        if ((Word)(now()-start)>=ticks) return 0;
    return 1;
}

static Byte detect(Word base)
{
    port=(volatile Byte *)base;
    if (port[1]!=0xc9) return 0;
    if (port[0]&0xfd) return 2;
    /* As in boot.c, distinguish a read-only ID from EasyFlash RAM. */
    port[1]=6;
    if (port[1]!=0xc9) { port[1]=0xc9; return 0; }
    return 1; /* HTTP target byte already queued */
}

/* The two selected endpoints fit in one UCI reply. Bound both FIFOs
 * and abort only a transaction we submitted, never a busy device. */
static Byte reply(void)
{
    Word n=0;
    size=0;
    status[0]=0;
    port[0]=1;
    if (!waitfor(0x20,0x20,900)) goto cancel;
    if (port[0]&0x10) goto cancel;
    while (port[0]&128) {
        if (size==896) goto cancel;
        data[size++]=port[2];
    }
    data[size]=0;
    while (port[0]&64) {
        if (n==256) goto cancel;
        status[n++]=port[3];
    }
    status[n]=0;
    port[0]=2;
    if (waitfor(0xfd,0,120)) return 1;
    failed=1;
    return 0;
cancel:
    port[0]=4;
    failed=1;
    return 0;
}

static Byte ok(void)
{
    return status[0]==48 && status[1]==48;
}

/* Display printable ASCII only. Do not send control codes to the screen. */
static void show(const Byte *s, Byte line)
{
    Byte c;
    while ((c=*s++)) {
        if (c==13 || c==10) {
            if (line) break;
            if (c==10) dosnewline();
        } else if (c>=32 && c<127)
            dosputchar(c>=97 && c<=122 ? c-32 : c>=65 && c<=90 ? c+128 : c);
    }
    dosnewline();
}

static Byte get(const char *path, const char *field)
{
    static const Byte http[]={72,84,84,80,47,49,46};
    Byte handle, c, success=0;
    char *p=url;
    strcpy(url,ip);
    strcat(url,path);
    doswrite("GET "); doswrite(path); dosnewline();
    if (!waitfor(0xfd,0,120)) return 0;
    port[1]=6; port[1]=0x11; port[1]=1;
    while ((c=*p++))
        port[1]=c>=65 && c<=90 ? c+32 : c>=193 && c<=218 ? c-128 : c;
    if (!reply()) return 0;
    if (!ok() || size!=1) { show(status,1); return 0; }
    handle=data[0];
    port[1]=6; port[1]=0x32; port[1]=handle; port[1]=255;
    if (reply()) {
        show(status,1);
        if (size) show(data,0);
        success=!memcmp(status,http,7) &&
                !memcmp(status+8," 200 ",5) && size && data[0]==123 &&
                strstr((const char *)data,field)!=0;
    }
    /* Also release after a timeout if the interface recovered. */
    if (!waitfor(0xfd,0,120)) return 0;
    port[1]=6; port[1]=0x12; port[1]=handle;
    return reply() && ok() && success;
}

int main(void)
{
    Byte i, count, r;
    char octet[4];
    r=detect(0xdf1c);
    if (!r) r=detect(0xde1c);
    if (r!=1) { doswrite(r ? "UCI busy\n" : "No UCI\n"); return 1; }
    port[1]=1;
    if (!reply()) goto error;
    if (!ok() || !size) { doswrite("No HTTP target\n"); return 1; }
    show(data,1);
    if (!waitfor(0xfd,0,120)) goto error;
    port[1]=3; port[1]=2;
    if (!reply() || !ok() || size!=1) goto error;
    count=data[0];
    for (i=0;i<count;i++) {
        port[1]=3; port[1]=5; port[1]=i;
        if (!reply()) goto error;
        if (!ok() || size!=12 || !data[0] || data[0]>=224) continue;
        ip[0]=0;
        for (Byte k=0;k<4;k++) {
            if (k) strcat(ip,".");
            utoa(data[k],octet,10);
            strcat(ip,octet);
        }
        doswrite("Local IP "); doswrite(ip); dosnewline();
        /* -psci converts literal letter case. Use ASCII bytes for JSON keys. */
        static const char version[]={34,118,101,114,115,105,111,110,34,0};
        static const char values[]={34,118,97,108,117,101,115,34,0};
        if (get("/v1/version",version) &&
            get("/v1/configs/Drive%20A%20Settings/Drive%20Type",values)) {
            doswrite("Local REST OK\n");
            return 0;
        }
        goto error;
    }
    doswrite("No active IP address\n");
    return 1;
error:
    doswrite(failed ? "UCI timeout or oversized reply\n" : "REST probe failed\n");
    return 1;
}
