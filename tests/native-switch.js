// Both versions use the actual reservation policy. No real device is touched.
const fs = require('fs');
const files = fs.readFileSync('src/native-files.c','utf8');
const service = fs.readFileSync('src/native.c','utf8');
const part = (src,start,end)=>src.slice(src.indexOf(start),src.indexOf(end,src.indexOf(start)));
for (const dev of [false,true]) {
    const file = 'build/test-native-switch-'+Number(dev)+'.c';
    fs.writeFileSync(file, `
${dev?'#define NATIVE_DEV 1':''}
typedef struct Path { unsigned char dev; char name[17],dir[128]; } Path;
static Path p1,p2,outputpath;
static unsigned char workspace[960];
#include "../src/native-state.h"
static Byte model,redirected,mounted,NATIVE_X,cmddev[2],cmdslot,outputkind,outputfailed;
#define OUTPUT_FILE 1
static Byte path(const char *text, Path *p) { return 1; }
static Byte drivemodel(Byte d, Byte r) { return model; }
#define protected_file(p) 0
#ifdef NATIVE_DEV
#undef mount_active
#define mount_active(d) mounted
${part(service,'static Byte probe_begin','#endif')}
#endif
${part(files,'static Byte same(', 'static Byte protected_file(')}
${part(files,'static Byte allow_switch(', 'static char letter(')}
int main(void)
{
    Stream *s=FS->slot;
    cmddev[0]=p2.dev=s->path.dev=11;
    strcpy(p2.dir,"@1\\\\p6a");
    strcpy(s->path.dir,"@1\\\\p6b");
    strcpy(p2.name,"sample"); strcpy(s->target,"sample"); strcpy(s->path.name,"sample");
    s->id=1;
    if (reserve(&p2,0,0)!=BUSY) return 1;
#ifdef NATIVE_DEV
    model=DRIVE_SOFTIEC_PART;
    if (probe_begin(0)!=DENIED) return 2;
    strcpy(p1.name,"xdir.com");
    mounted=1;
    if (probe_begin(0)!=DENIED) return 3;
    mounted=0; redirected=1;
    if (probe_begin(0)!=DENIED) return 4;
    redirected=0;
    if (probe_begin(0) || NATIVE_X!=model || reserve(&p2,0,0)) return 5;
    if (reserve(&p2,1,0)!=BUSY) return 6;
    s->writing=1;
    if (reserve(&p2,0,1)!=BUSY) return 7;
    model=DRIVE_SOFTIEC;
    if (probe_begin(1) || reserve(&p2,0,1)) return 8;
    strcpy(p2.dir,"@2\\\\p6a");
    if (reserve(&p2,0,0)!=BUSY) return 9;
    strcpy(p2.dir,"@1\\\\p6c");
    if (reserve(&p2,0,0)!=BUSY) return 10;
    strcpy(p2.dir,s->path.dir);
    if (reserve(&p2,0,0)!=BUSY) return 11;
    strcpy(p2.dir,"p6a"); strcpy(s->path.dir,"p6b");
    if (reserve(&p2,0,0)!=BUSY || probe_begin(0)!=DENIED) return 12;
    model=DRIVE_1581;
    if (probe_begin(1)!=UNSUPPORTED || probe_begin(0)) return 13;
    s->writing=0;
    if (reserve(&p2,0,0) || reserve(&p2,1,0)!=BUSY) return 14;
    model=DRIVE_SD2IEC;
    if (probe_begin(0)!=UNSUPPORTED) return 15;
#endif
    return 0;
}
`);
    require('./simulator')(file);
}
console.log('PASS production directory guard and scoped development probe');
