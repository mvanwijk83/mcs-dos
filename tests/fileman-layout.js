// Exercise FILEMAN's actual drawing and formatting against a synthetic host.
require('./setup');
const fs=require('fs');
const header=fs.readFileSync('sdk/oscar64/mcsdos.h','utf8').replace('#pragma compile("mcsdos.c")','');
const app=fs.readFileSync('apps/fileman/fileman.c','utf8')
    .replace('#include <mcsdos.h>',header)
    .replace(/#define REG[\s\S]*?#define ROWS/, `static Byte SCREEN[1000],COLOR[1000],reg;
#define REG(a) reg
#define ROWS`)
    .replace(/static Byte key\(Byte picker\)[\s\S]*?\/\* High bit/, 'static Byte key(Byte picker){return 0;}\n/* High bit')
    .split('static void drivepath(')[0];
fs.writeFileSync('build/test-fileman-layout.c',app+String.raw`
static DosStat sample;
static Byte fail, reads, legacy;
Byte dosgeterrortext(Byte code,char *s,Byte cap){strcpy(s,"Error");return 0;}
Byte dosfstat(const char *s,DosStat *out){*out=sample;return 0;}
Byte dosresolvepath(const char *s,char *dst,Byte cap){return 0;}
Byte dosreaddir(const char *s,Word offset,DosFind *out,Byte cap,Byte flags,Byte *count)
{
    ++reads;
    *count=0;
    if (legacy && flags) return DOSINVALID;
    while (*count<cap && offset<38) {
        strcpy(out->name,"art");
        out->type=DOSDEL;
        out->blocks=offset++;
        out->flags=0;
        ++out;
        ++*count;
    }
    return fail;
}
static Byte size_is(unsigned long n, const char *expected)
{
    Pane *p=panes;
    sample.bytes=n;
    if (!info(p,p->rows)) return 0;
    return !strcmp(size,expected);
}
int main(void)
{
    Pane *p=panes;
    frame();
    if (!load(p,"11:\\usb1\\games\\abcdefgh",0)) return 1;
    paint(p);
    if (SCREEN[8]!=174 || SCREEN[9]!=174 || SCREEN[10]!=174 || SCREEN[1]!=(128+49) ||
        SCREEN[18]!=(128+8) || strlen(p->path)!=23) return 2;
    if (SCREEN[98]!=196 || SCREEN[138]!=4 || p->rows[18].blocks!=17) return 3;
    for(Byte i=0;i<18;i++) move(p,DOWN);
    if (reads!=1 || p->cursor!=18) return 4;
    fail=DOSREADERR; move(p,DOWN);
    if (p->top || p->cursor!=18 || p->rows[18].blocks!=17) return 5;
    fail=0; move(p,DOWN);
    if (p->top!=19 || p->cursor || p->rows[0].blocks!=18 || p->rows[18].blocks!=36) return 6;
    for(Byte i=0;i<19;i++) move(p,DOWN);
    if (p->top!=38 || p->count!=1 || p->rows[0].blocks!=37 || p->more) return 7;
    p->rows[0].type=DOSSEQ;
    sample.flags=DOSEXACT|DOSDATED;
    sample.year=2024;sample.month=2;sample.day=29;sample.hour=12;sample.minute=4;
    if(!size_is(0,"0") || !size_is(999999UL,"999999") || !size_is(1000000UL,"976K") ||
       !size_is(102400000UL,"97M") || !size_is(4294967295UL,"4095M"))return 8;
    if(strcmp(stamp,"24-02-29 12:04"))return 9;
    sample.year=2000;sample.month=10;sample.day=31;sample.hour=0;sample.minute=9;
    if(!size_is(0xffffffffUL,"4095M") || strcmp(stamp,"00-10-31 00:09"))return 14;
    if(!size_is(102399999UL,"99999K") || !size_is(100001UL,"100001"))return 15;
    sample.flags=0;p->rows[0].blocks=65535;
    if(!size_is(0,"65535B") || *stamp) return 10;
    p->rows[0].blocks=1234;
    if(!size_is(0,"1234BL"))return 11;
    reads=0; legacy=1;
    if(!load(p,"11:",0) || reads!=2 || pageFlags) return 12;
    if(!load(p,p->path,19) || reads!=3) return 13;
    return 0;
}
`);
require('./simulator')('build/test-fileman-layout.c',{petscii:true});
console.log('PASS FILEMAN long paths, DEL rows, page lookahead, I/O rollback, sizes and timestamp');
