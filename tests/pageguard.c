#include <mcsdos.h>
#include <string.h>
#include <stdlib.h>
static DosFind page[8], match;
static unsigned char n, h;
static unsigned long mask;
static char msg[40];
static DosError err;

static unsigned char check(void)
{
    static const char *const text[]={
        "", "Invalid file request", "Invalid file handle", "File not found",
        "Path not found", "File or directory already exists", "Unsupported file type",
        "Access denied", "File or device busy", "Operation not supported",
        "Drive not ready", "Disk full", "Read fault error", "Write fault error",
        "Cannot publish file", "No more files", "Seek past end of file"
    };
    for (unsigned char i=0;i<=DOSRANGE;++i)
        if (dosgeterrortext(i,msg,sizeof(msg)) || strcmp(msg,text[i])) return 11;
    if (dosgetdrives(7,&mask)!=DOSINVALID || dosgetdrives(31,&mask)!=DOSINVALID ||
        dosgetdrives(8,&mask) || mask!=0x100101UL) return 1;
    if (dosreaddir(".",0,page,0,0,&n)!=DOSINVALID ||
        dosreaddir(".",0,page,1,2,&n)!=DOSINVALID ||
        dosreaddir(".",0,(DosFind *)(dosgetmem()-20),1,0,&n)!=DOSINVALID ||
        dosreaddir("8:*",0,page,1,0,&n)!=DOSINVALID) return 2;
    if (dosgeterrortext(DOSBUSY,msg,3)!=DOSINVALID ||
        dosgeterrortext(255,msg,sizeof(msg))!=DOSINVALID ||
        dosgeterrortext(DOSBUSY,msg,sizeof(msg)) || strcmp(msg,"File or device busy") ||
        dosgetfileerror(&err) || err.code!=DOSINVALID) return 3;
    if (dosfindfirst("8:*.exe",&match)) return 4;
    if (dosreaddir("20:",0,page,6,0,&n) || n!=6 || strcmp(page[0].name,"autoexec.sample") ||
        strcmp(page[5].name,"---") || page[5].type!=DOSDEL || page[5].blocks) return 5;
    if (dosreaddir("8:\\",6,page,8,0,&n) || n!=2 || strcmp(page[0].name,"---") ||
        page[0].type!=DOSDEL || page[1].type!=DOSDEL || *page[1].name) return 6;
    if (dosreaddir(".",65535,page,8,0,&n) || n || dosfindnext(&match) ||
        dosfindnext(&match)!=DOSEND) return 7;
    if (dosfindfirst("8:---",&match)!=DOSEND) return 8;
    if (dosfopen("0:trial",DOSCREATE,DOSSEQ,&h) ||
        dosgetdrives(0,&mask)!=DOSBUSY || dosreaddir("0:",0,page,8,0,&n) ||
        dosfabort(h)) return 9;
    for (unsigned char i=0;i<n;++i) if (!strcmp(page[i].name,"trial")) return 10;
    return 0;
}
int main(void)
{
    unsigned char r=check();
    if (r) { doswrite("Failed step "); utoa(r,msg,10); doswrite(msg); dosnewline(); }
    else doswrite("Page guard OK\n");
    return r;
}
