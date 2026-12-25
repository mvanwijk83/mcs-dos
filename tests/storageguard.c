/* Run on 8: with a SUBST at 10:. Check that a query cannot damage
 * application storage or the file/search state on a rejected call. */
#include <mcsdos.h>
static DosDriveInfo info;
static DosDiskFree space;
static DosError error;
static DosFind entry;
static unsigned char h, buf[2];
static unsigned int got;
int main(void)
{
    if (sizeof(info)!=5 || sizeof(space)!=7) return 1;
    info.logical = 99;
    if (dosgetdriveinfo(7,&info)!=DOSINVALID || info.logical!=99 ||
        dosgetdiskfree(31,&space)!=DOSINVALID ||
        dosgetdriveinfo(8,(DosDriveInfo *)0x7fff)!=DOSINVALID ||
        dosgetdiskfree(8,(DosDiskFree *)(dosgetmem()-6))!=DOSINVALID) return 2;
    if (dosgetdriveinfo(30,&info)!=DOSNODEVICE || dosgetfileerror(&error) ||
        error.code!=DOSNODEVICE || error.device!=30 || info.logical!=99) return 3;
    if (dosfindfirst("8:*.exe",&entry) ||
        dosfopen("8:driveinfo.exe",DOSREAD,DOSPRG,&h)) return 4;
    if (dosgetdriveinfo(10,&info)!=DOSBUSY || info.logical!=99 ||
        dosgetdiskfree(0,&space)!=DOSBUSY) return 5;
    if (dosfread(h,buf,2,&got) || got!=2 || buf[0] || buf[1]!=128 || dosfclose(h)) return 6;
    if (dosgetdriveinfo(10,&info) || info.logical!=10 || info.device!=8 ||
        info.filesystem!=DOSFS_1541 || info.flags!=(DOSVOL_ALIAS|DOSVOL_FILES|DOSVOL_BLOCKS)) return 7;
    if (dosgetdiskfree(10,&space) || space.flags!=DOSFREE_BLOCKS || !space.blocks || space.bytes) return 8;
    if (dosgetdiskfree(0,&space) || space.flags!=DOSFREE_BYTES || !space.bytes || space.blocks) return 9;
    if (dosfindnext(&entry) || dosfindclose()) return 10;
    return doswrite("Storage guard OK\n");
}
