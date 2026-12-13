/* Destructive cases run only on tests/native-files.js disposable media. */
#include <mcsdos.h>
static char path[128], data[300], option[8];
static unsigned char a,b;
static unsigned int n;
static DosError detail;

int main(void)
{
    if (dosgetarg(1,option,8) || dosgetarg(2,path,sizeof(path))) return 100;
    switch(option[0]) {
    case 'p':
        return dosfopen(path,DOSREPLACE,DOSAUTO,&a);
    case 'c':
        doswritebuf(data,sizeof(data));
        if (dosfopen(path,DOSREAD,DOSAUTO,&a)!=DOSBUSY) return 20;
        if (dosgetfileerror(&detail) || detail.code!=DOSBUSY) return 21;
        dosconwrite("Conflict caught\n");
        return 0;
    case 'a':
    case 'e':
        if (dosfopen(path,DOSREPLACE,DOSAUTO,&a) ||
            dosfwrite(a,"lost",4,&n)) return 22;
        if (option[0]=='e') dosexit(37);
        return 0;
    case 'w':
        if (dosfopen(path,DOSREPLACE,DOSAUTO,&a)) return 23;
        if (dosfopen(path,DOSREAD,DOSAUTO,&b)!=DOSBUSY) return 24;
        if (dosfwrite(a,(char *)0xfffe,4,&n)!=DOSINVALID || n) return 25;
        if (dosfclose(a)!=DOSINVALID) return 26;
        return doswrite("Poisoned write discarded\n");
    case 'r':
        if (dosfopen(path,DOSREAD,DOSAUTO,&a)) return 27;
        if (dosfopen(path,DOSREPLACE,DOSAUTO,&b)!=DOSBUSY) return 28;
        if (dosfread(a,data,0,&n) || n) return 29;
        if (dosfread(a,(void *)0x7fff,3,&n)!=DOSINVALID || n) return 30;
        if (dosfread(a,data,256,&n) || n!=256 || data[0] || (unsigned char)data[255]!=255) return 31;
        if (dosfclose(a)) return 32;
        if (dosfopen((char *)0xffff,DOSREAD,DOSAUTO,&a)!=DOSINVALID) return 33;
        if (dosfstat(path,(DosStat *)0x9fe5)!=DOSINVALID) return 34;
        return doswrite("Bounds and locks OK\n");
    case 'u':
        if (dosfopen(path,DOSCREATE,DOSUSR,&a) ||
            dosfwrite(a,"123456789",9,&n) || n!=9 || dosfclose(a)) return 35;
        return doswrite("USR created\n");
    case 'z':
        if (dosfopen(path,DOSCREATE,DOSPRG,&a) || dosfclose(a)) return 36;
        return doswrite("Zero created\n");
    }
    return 99;
}
