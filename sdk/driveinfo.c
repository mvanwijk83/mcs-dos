/* DRIVEINFO [number] queries one logical drive, including a SUBST alias. */
#include <mcsdos.h>
#include <stdlib.h>

static DosDriveInfo info;
static DosDiskFree space;
static char text[12];
static const char *models[] = {"Unknown","1541","1571","1581","1541-II","1570",
    "CMD HD","CMD FD","SoftIEC","SD2IEC","SoftIEC partitions"};
static const char *kinds[] = {"Unknown","Native","1541","1571","1581","Host","Cartridge","Volume list"};

static void number(unsigned long n)
{
    ultoa(n,text,10);
    doswrite(text);
}

int main(void)
{
    unsigned char drive = dosgetdrive(), r;
    if (dosgetargc() > 1) {
        if (dosgetargc()!=2 || dosgetarg(1,text,3) || text[0]<'0' || text[0]>'9' ||
            (text[1] && (text[1]<'0' || text[1]>'9'))) {
            doswrite("Usage: DRIVEINFO [number]\n");
            return 1;
        }
        drive = atoi(text);
    }
    r = dosgetdriveinfo(drive,&info);
    if (r) goto failed;
    doswrite("Drive "); number(info.logical);
    doswrite(" -> "); number(info.device);
    if (info.flags & DOSVOL_ALIAS) doswrite(" SUBST");
    dosnewline();
    doswrite("Device: ");
    doswrite(!info.device ? "Cartridge" : info.model <= DOSMODEL_SOFTIECPART ? models[info.model] : "?");
    doswrite("\nFilesystem: ");
    doswrite(info.filesystem <= DOSFS_ROOT ? kinds[info.filesystem] : "?");
    if (info.flags & DOSVOL_IMAGE) doswrite(" image");
    doswrite("\nSupports:");
    if (info.flags & DOSVOL_FILES) doswrite(" files");
    if (info.flags & DOSVOL_DIRS) doswrite(" directories");
    dosnewline();
    r = dosgetdiskfree(drive,&space);
    if (r) goto failed;
    doswrite("Free: ");
    if (space.flags & DOSFREE_BYTES) { number(space.bytes); doswrite(" bytes"); }
    else if (space.flags & DOSFREE_BLOCKS) { number(space.blocks); doswrite(" blocks"); }
    else doswrite("unknown");
    dosnewline();
    return 0;
failed:
    doswrite("DOS "); number(r); doswrite(" ");
    dosprintfileerror();
    return r;
}
