/* Display only the metadata the filesystem actually supplied. */
#include <mcsdos.h>
#include <stdlib.h>

static char path[128], digits[12];
static DosStat info;

int main(void)
{
    if (dosgetargc()!=2 || dosgetarg(1,path,sizeof(path))) return doswrite("INFO filename\n");
    unsigned char err = dosfstat(path,&info);
    if (err) { dosprintfileerror(); return err; }
    doswrite(info.flags & DOSDIRECTORY ? "DIR" : info.type == DOSPRG ? "PRG" :
        info.type == DOSSEQ ? "SEQ" : info.type == DOSUSR ? "USR" :
        info.type == DOSREL ? "REL" : "Other");
    doswrite("  Blocks: ");
    utoa(info.blocks,digits,10);
    doswrite(digits);
    if (info.flags & DOSEXACT) {
        doswrite("  Bytes: ");
        ultoa(info.bytes,digits,10);
        doswrite(digits);
    }
    if (info.flags & DOSREADONLY) doswrite("  RO");
    return dosnewline();
}
