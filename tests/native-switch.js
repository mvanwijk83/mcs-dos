// Exercise the real reservation policy on resolved paths without touching a drive.
const fs = require('fs');
const files = fs.readFileSync('src/native-files.c','utf8');
const part = (start,end)=>files.slice(files.indexOf(start),files.indexOf(end,files.indexOf(start)));
const file = 'build/test-native-switch.c';
fs.writeFileSync(file, String.raw`
typedef struct Path { unsigned char dev; char name[17],dir[128]; } Path;
static Path p2,outputpath;
static unsigned char workspace[960];
#include "../src/native-state.h"
static Byte mounted,cmddev[2],cmdslot,outputkind,outputfailed,location_models[24];
#define OUTPUT_FILE 1
#define protected_file(p) 0
#define location_index(d) ((d)-7)
#undef mount_active
#define mount_active(d) mounted
${part('static Byte same(', 'static Byte protected_file(')}
${part('static Byte allow_switch(', 'static char letter(')}
int main(void)
{
    Stream *s=FS->slot;
    cmddev[0]=p2.dev=s->path.dev=11;
    strcpy(p2.name,"sample"); strcpy(s->target,"sample"); strcpy(s->path.name,"sample");
    s->id=1;
    s->position=257;
    strcpy(p2.dir,"@1\\src");
    strcpy(s->path.dir,"@1\\dest\\sub");
    if (reserve(&p2,0,0)!=BUSY) return 1;
    location_models[4]=DRIVE_SOFTIEC_PART;
    if (reserve(&p2,0,0) || reserve(&p2,1,0) || reserve(&p2,0,1)) return 2;
    s->writing=1;
    strcpy(p2.dir,"@1");
    if (reserve(&p2,0,1)) return 3;
    strcpy(p2.dir,"@10\\src");
    if (reserve(&p2,0,0)!=BUSY) return 4;
    strcpy(p2.dir,"@2\\src");
    if (reserve(&p2,0,1)!=BUSY) return 5;
    p2.dir[0]=0;
    if (reserve(&p2,0,1)!=BUSY) return 6;
    location_models[4]=DRIVE_SOFTIEC;
    strcpy(s->path.dir,"USB1");
    strcpy(p2.dir,"usb1\\tmp");
    if (reserve(&p2,0,0)) return 7;
    mounted=1;
    if (reserve(&p2,0,0)!=BUSY) return 8;
    mounted=0;
    strcpy(p2.dir,"USB10");
    if (reserve(&p2,0,0)!=BUSY) return 9;
    strcpy(p2.dir,"usb1");
    if (reserve(&p2,0,0)!=BUSY) return 10;
    strcpy(p2.dir,"USB1\\tmp");
    outputpath=s->path;
    outputkind=OUTPUT_FILE;
    if (reserve(&p2,0,0)!=BUSY || outputfailed) return 11;
    outputkind=s->writing=0;
    location_models[4]=DRIVE_SD2IEC;
    if (reserve(&p2,0,0)!=BUSY) return 12;
    location_models[4]=DRIVE_1581;
    if (reserve(&p2,0,1)!=BUSY) return 13;
    strcpy(p2.dir,"USB1");
    if (reserve(&p2,0,0)!=BUSY || reserve(&p2,0,1)) return 14;
    location_models[4]=DRIVE_1541;
    if (reserve(&p2,0,0) || reserve(&p2,1,0)!=BUSY) return 15;
    if (s->position!=257 || s->id!=1) return 16;
    return 0;
}
`);
require('./simulator')(file);
console.log('PASS SoftIEC directory switches, root boundaries, locks, mounts and 1581 guards');
