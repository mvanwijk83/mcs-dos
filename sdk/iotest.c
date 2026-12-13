/* Use FILETEST's 513-byte fixture. CREATE protects existing destinations. */
#include <mcsdos.h>
#include <stdlib.h>

static char input[128], output[128], pattern[128], digits[6];
static unsigned char reader, writer, data[2];
static unsigned int done, matches;
static unsigned long offset;
static DosFind entry;
static DosStat info;

static unsigned char test(void)
{
    unsigned char err;
    if (dosfindfirst(pattern,&entry)) return 1;
    if (dosfindfirst(pattern,&entry)!=DOSBUSY) return 2;
    if (dosfstat(input,&info) || dosfopen(input,DOSREAD,DOSAUTO,&reader)) return 3;
    if (dosftell(reader,&offset) || offset) return 4;
    if (dosfopen(output,DOSCREATE,DOSSEQ,&writer)) return 5;
    if (dosfseek(writer,0)!=DOSDENIED || dosftell(writer,&offset)!=DOSDENIED) return 6;
    if (dosfseek(reader,255) || dosfread(reader,data,2,&done) ||
        done!=2 || data[0]!=255 || data[1]) return 7;
    if (dosftell(reader,&offset) || offset!=257 ||
        dosfwrite(writer,data,2,&done) || done!=2) return 8;
    if (dosfseek(reader,513) || dosfread(reader,data,1,&done) || done) return 9;
    if (dosfseek(reader,0x10001UL)!=DOSRANGE ||
        dosftell(reader,&offset) || offset!=513) return 10;
    if (dosfseek(reader,0) || dosfread(reader,data,2,&done) ||
        done!=2 || data[0] || data[1]!=1) return 11;
    if (dosfwrite(writer,data,2,&done) || done!=2) return 12;
    if (dosfclose(reader) || dosftell(reader,&offset)!=DOSBADHANDLE) return 13;
    do {
        doswrite(entry.name);
        dosnewline();
        ++matches;
        err = dosfindnext(&entry);
    } while (!err);
    if (err!=DOSEND || dosfindnext(&entry)!=DOSBADHANDLE || dosfindclose()) return 14;
    if (dosfclose(writer)) return 15;
    if (dosfopen(output,DOSREAD,DOSAUTO,&reader)) return 16;
    if (dosfread(reader,data,2,&done) || done!=2 || data[0]!=255 || data[1]) return 17;
    if (dosfread(reader,data,2,&done) || done!=2 || data[0] || data[1]!=1) return 18;
    if (dosfread(reader,data,1,&done) || done || dosfclose(reader)) return 19;
    return 0;
}

int main(void)
{
    if (dosgetargc()!=4 || dosgetarg(1,input,sizeof(input)) ||
        dosgetarg(2,output,sizeof(output)) || dosgetarg(3,pattern,sizeof(pattern)))
        return doswrite("IOTEST fixture newfile pattern\n");
    unsigned char step = test();
    if (step) {
        dosprintfileerror();
        doswrite("Failed step ");
    } else doswrite("I/O passed, matches ");
    utoa(step ? step : matches,digits,10);
    doswrite(digits);
    dosnewline();
    return step;
}
