/* 9: is a SUBST for 8:\DIR1. Check both orders of the context guard. */
#include <mcsdos.h>
static DosFind entry;
static unsigned char h, byte, first;
static unsigned int n;
static unsigned long pos;
int main(void)
{
    if (dosfindfirst("8:\\*.com",&entry)) return 1;
    if (dosfopen("9:info",DOSREAD,DOSAUTO,&h)) return 2;
    if (dosfread(h,&first,1,&n) || n!=1) return 3;
    if (dosfindnext(&entry)!=DOSBUSY || dosftell(h,&pos) || pos!=1) return 4;
    if (dosfseek(h,0) || dosfread(h,&byte,1,&n) || n!=1 || byte!=first) return 5;
    if (dosfclose(h) || dosfindnext(&entry) || dosfindclose()) return 6;
    if (dosfopen("8:\\dir1\\info",DOSREAD,DOSAUTO,&h)) return 7;
    if (dosfindfirst("8:\\*",&entry)!=DOSBUSY) return 8;
    if (dosfindfirst("9:in?o",&entry) || entry.type!=DOSSEQ) return 9;
    if (dosfindnext(&entry)!=DOSEND || dosfclose(h)) return 10;
    return doswrite("Directory guard OK\n");
}
