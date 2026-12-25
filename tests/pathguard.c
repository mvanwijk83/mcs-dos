/* Launched on 8: in dir1. 9: is a SUBST for 8:\dir1. */
#include <mcsdos.h>
#include <string.h>
static char buf[DOSPATHSIZE], full[DOSPATHSIZE+1];
static DosFind entry;
static unsigned char h;
static unsigned int got;
int main(void)
{
    if (dosgetprogram(buf,sizeof(buf)) || strcmp(buf,"8:\\guard.exe")) return 1;
    strcpy(buf,"stay");
    if (dosgetprogram(buf,4)!=DOSINVALID || strcmp(buf,"stay")) return 2;
    if (dosresolvepath((char *)0x7fff,buf,sizeof(buf))!=DOSINVALID ||
        dostruename(".", (char *)(dosgetmem()-2), 3)!=DOSINVALID) return 3;
    if (dosresolvepath("31:x",buf,sizeof(buf))!=DOSBADPATH ||
        dosresolvepath("9:con",buf,sizeof(buf))!=DOSBADPATH ||
        dostruename("toolongcomponent1",buf,sizeof(buf))!=DOSBADPATH ||
        dosresolvepath("",buf,sizeof(buf))!=DOSBADPATH || strcmp(buf,"stay")) return 4;
    strcpy(full,"30:\\");
    for (unsigned char i=0;i<7;++i) strcat(full,"abcdefghijklmnop\\");
    strcat(full,"1234567");
    if (strlen(full)!=130 || dosresolvepath(full,buf,sizeof(buf)) || strcmp(buf,full)) return 5;
    if (dosresolvepath(full,buf,130)!=DOSINVALID || strcmp(buf,full)) return 6;
    strcat(full,"8");
    if (dostruename(full,buf,sizeof(buf))!=DOSBADPATH) return 7;
    if (dosfindfirst("8:\\*.exe",&entry) ||
        dosfopen("8:\\pathinfo.exe",DOSREAD,DOSPRG,&h)) return 8;
    strcpy(buf,"9:..\\..\\new");
    if (dosresolvepath(buf,buf,sizeof(buf)) || strcmp(buf,"9:\\new") ||
        dostruename(buf,buf,sizeof(buf)) || strcmp(buf,"8:\\dir1\\new")) return 9;
    if (dosgetprogram(buf,sizeof(buf)) || strcmp(buf,"8:\\guard.exe") ||
        dosgetcwd(buf,sizeof(buf)) || strcmp(buf,"\\dir1")) return 10;
    if (dosfread(h,buf,2,&got) || got!=2 || buf[0] || (unsigned char)buf[1]!=128 ||
        dosfclose(h) || dosfindnext(&entry) || dosfindclose()) return 11;
    return doswrite("Path guard OK\n");
}
