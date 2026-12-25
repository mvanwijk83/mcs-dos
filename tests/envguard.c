/* Disposable session with an initially empty environment. */
#include <mcsdos.h>
#include <string.h>
#include <stdlib.h>

static char value[33], key[]="testkey0";
static const char *systemNames[]={"cd","cwd","ver","build","time","date","country","drive","bootdrive","errorlevel","bootdate","boottime"};
static unsigned char h;
static unsigned int got;
static DosFind entry;
static unsigned char badrequest(void)
{
    unsigned int ptr=dosgetmem()-3;
    return __asm {
        ldx ptr
        ldy ptr+1
        lda #$2a
        jsr $09fc
        sta accu
    };
}
static unsigned char check(void)
{
    unsigned char i;
    if (badrequest()!=DOSINVALID ||
        dossetenv((char *)0x7fff,"x")!=DOSINVALID ||
        dossetenv("v",(char *)dosgetmem())!=DOSINVALID) return 1;
    for (i=0;i<12;i++)
        if (dossetenv(systemNames[i],"shadow")!=DOSINVALID ||
            dossetenv(systemNames[i],"")!=DOSINVALID) return 2;
    if (dossetenv("","x")!=DOSINVALID || dossetenv("v=x","y")!=DOSINVALID ||
        dossetenv("0","x")!=DOSINVALID || dossetenv("12","x")!=DOSINVALID ||
        dossetenv("9mix","")!=DOSINVALID || dosgetenv("12",value,sizeof(value))!=2 ||
        dossetenv(" v","x")!=DOSINVALID || dossetenv("v ","x")!=DOSINVALID ||
        dossetenv("v","\"")!=DOSINVALID || dossetenv("v","x\ry")!=DOSINVALID ||
        dossetenv("abcdefghi","x")!=DOSINVALID) return 3;
    if (dossetenv("v","  a=b %VER%  ") || dosgetenv("V",value,sizeof(value)) ||
        strcmp(value,"  a=b %VER%  ") || dossetenv("V","") || dossetenv("v","") ||
        dosgetenv("v",value,sizeof(value))!=2) return 4;
    if (dosfindfirst("8:*.com",&entry) || dosfopen("8:guard.com",DOSREAD,DOSPRG,&h)) return 5;
    if (dossetenv("dircmd"," /b /on ") || dossetenv("DIRCMD","/z")!=DOSINVALID ||
        dosgetenv("DIRCMD",value,sizeof(value)) || strcmp(value," /b /on ") ||
        dossetenv("dircmd","") || dosfread(h,value,2,&got) || got!=2 ||
        value[0] || (unsigned char)value[1]!=128 || dosfclose(h) ||
        dosfindnext(&entry) || dosfindclose()) return 6;
    /* Six 42-byte entries plus one four-byte entry fill all 256 bytes. */
    for (i=0;i<6;i++) {
        key[7]='0'+i;
        if (dossetenv(key,"12345678901234567890123456789012")) return 7;
    }
    if (dossetenv("v","x") || dossetenv("v","yz")!=DOSFULL ||
        dossetenv("v","123456789012345678901234567890123")!=DOSINVALID ||
        dosgetenv("v",value,sizeof(value)) || strcmp(value,"x") ||
        dossetenv("V","y") || dossetenv("v","")) return 8;
    for (i=0;i<6;i++) {
        key[7]='0'+i;
        if (dosgetenv(key,value,sizeof(value)) || strlen(value)!=32 || dossetenv(key,"")) return 9;
    }
    return dossetenv("sample","after");
}

int main(void)
{
    unsigned char r=check();
    if (r) {
        doswrite("Failed step ");
        utoa(r,value,10);
        doswrite(value);
        dosnewline();
    } else doswrite("SETENV passed\n");
    return r;
}
