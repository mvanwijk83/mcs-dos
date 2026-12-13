/* Use the public file API. Work in a disposable parent with empty
 * P6A and P6B. CREATE only, never replace an existing file. */
#include <mcsdos.h>
#include <ctype.h>
#include <stdlib.h>

static int stricmp(const char *x,const char *y)
{
    while (*x && toupper(*x)==toupper(*y)) { ++x; ++y; }
    return toupper(*x)-toupper(*y);
}

#define LEFT "p6a\\sample"
#define RIGHT "p6b\\sample"
#define OUT "p6b\\result"
#define JOINED "p6a\\joined"
static unsigned char a,b,buf[260];
static unsigned int done;
static unsigned long pos;
static DosStat info;
static DosFind entry;
static char arg[10],number[6];
static unsigned char block(unsigned char h, unsigned int start, unsigned int n,
                           unsigned char seed, unsigned char write)
{
    unsigned int i;
    if (write) {
        for (i=0;i<n;++i) buf[i]=(unsigned char)(start+i)^seed;
        return dosfwrite(h,buf,n,&done) || done!=n;
    }
    if (dosfread(h,buf,n,&done) || done!=n) return 1;
    for (i=0;i<n;++i)
        if (buf[i]!=((unsigned char)(start+i)^seed)) return 1;
    return dosftell(h,&pos) || pos!=start+n;
}

static unsigned char create(const char *name,unsigned char seed)
{
    return dosfopen(name,DOSCREATE,DOSSEQ,&a) ||
        block(a,0,260,seed,1) || block(a,260,253,seed,1) || dosfclose(a);
}

static unsigned char verify(const char *name,unsigned char seed)
{
    return dosfopen(name,DOSREAD,DOSSEQ,&a) ||
        block(a,0,260,seed,0) || block(a,260,253,seed,0) ||
        dosfread(a,buf,1,&done) || done || dosfclose(a);
}

static unsigned char setup(void)
{
    if (dosfstat(LEFT,&info)!=DOSMISSING || dosfstat(RIGHT,&info)!=DOSMISSING ||
        dosfstat(OUT,&info)!=DOSMISSING) return 1;
    if (create(LEFT,0x55) || verify(LEFT,0x55)) return 2;
    if (create(RIGHT,0xaa) || verify(RIGHT,0xaa)) return 3;
    return 0;
}

static unsigned char baseline(void)
{
    if (dosfopen(LEFT,DOSREAD,DOSSEQ,&a) || block(a,0,23,0x55,0)) return 10;
    /* Establish that two simultaneous readers work without a switch. */
    if (dosfopen(LEFT,DOSREAD,DOSSEQ,&b) || block(b,0,71,0x55,0)) return 6;
    if (block(a,23,260,0x55,0)) return 7;
    if (block(b,71,260,0x55,0)) return 8;
    if (dosfclose(b) || dosfseek(a,0) || block(a,0,23,0x55,0) || dosfclose(a)) return 9;
    return 0;
}

static unsigned char readers(void)
{
    if (dosfopen(LEFT,DOSREAD,DOSSEQ,&a) || block(a,0,23,0x55,0)) return 10;
    if (dosfopen(RIGHT,DOSREAD,DOSSEQ,&b)) return 11;
    if (block(b,0,71,0xaa,0)) return 12;
    if (block(a,23,260,0x55,0)) return 13;
    if (block(b,71,260,0xaa,0)) return 14;
    if (dosfseek(a,0) || block(a,0,23,0x55,0)) return 15;
    if (block(b,331,182,0xaa,0)) return 16;
    if (dosfclose(b) || block(a,23,260,0x55,0) || dosfclose(a)) return 17;
    if (dosfopen(RIGHT,DOSREAD,DOSSEQ,&b) || block(b,0,17,0xaa,0)) return 18;
    if (dosfstat(LEFT,&info) || block(b,17,260,0xaa,0)) return 19;
    if (dosfindfirst("p6a\\sam*",&entry) || dosfindclose()) return 20;
    if (dosfstat("p6a\\absent",&info)!=DOSMISSING || block(b,277,236,0xaa,0)) return 21;
    if (dosfclose(b)) return 22;
    return 0;
}

static unsigned char writer(void)
{
    if (dosfopen(OUT,DOSCREATE,DOSSEQ,&b) || block(b,0,260,0x33,1)) return 30;
    if (dosfopen(LEFT,DOSREAD,DOSSEQ,&a) || block(a,0,260,0x55,0)) return 31;
    if (dosfseek(a,0) || block(a,0,260,0x55,0)) return 32;
    if (block(b,260,253,0x33,1) || dosfclose(b)) return 33;
    if (block(a,260,253,0x55,0) || dosfclose(a)) return 34;
    if (verify(OUT,0x33)) return 35;
    if (verify(LEFT,0x55) || verify(RIGHT,0xaa)) return 36;
    if (dosfstat("p6a\\result",&info)!=DOSMISSING) return 37;
    return 0;
}

/* Keep a single writer open through a directory walk and two passes
 * per file. This is a byte-for-byte concatenation, without headers. */
static unsigned char mix(void)
{
    unsigned char err, pass, member=0, seed;
    unsigned int i, n;
    const char *path;
    if (dosfopen(JOINED,DOSCREATE,DOSSEQ,&b)) return 40;
    err = dosfindfirst("p6b\\??????",&entry);
    while (!err) {
        if (!stricmp(entry.name,"result") || !stricmp(entry.name,"sample")) {
            if (member>1 || stricmp(entry.name,member ? "sample" : "result")) return 41;
            path = member ? RIGHT : OUT;
            seed = member ? 0xaa : 0x33;
            if (dosfstat(path,&info) || info.type!=DOSSEQ ||
                ((info.flags&DOSEXACT) && info.bytes!=513)) return 42;
            if (dosfopen(path,DOSREAD,DOSSEQ,&a)) return 43;
            for (pass=0;pass<2;++pass) {
                if (pass && dosfseek(a,0)) return 44;
                for (i=0;i<513;i+=n) {
                    n = i ? 253 : 260;
                    if (block(a,i,n,seed,0)) return 45;
                    if (pass && (dosfwrite(b,buf,n,&done) || done!=n)) return 46;
                }
                if (dosfread(a,buf,1,&done) || done) return 47;
            }
            if (dosfclose(a)) return 48;
            ++member;
        }
        err = dosfindnext(&entry);
    }
    if (err!=DOSEND || member!=2) return 49;
    if (dosfclose(b) || dosfopen(JOINED,DOSREAD,DOSSEQ,&a)) return 50;
    for (member=0;member<2;++member) {
        seed = member ? 0xaa : 0x33;
        for (i=0;i<513;++i) {
            if (!(i&255) && (dosfread(a,buf,i==512 ? 1 : 256,&done) ||
                done!=(i==512 ? 1 : 256))) return 51;
            if (buf[i&255]!=((unsigned char)i^seed)) return 52;
        }
    }
    if (dosfread(a,buf,1,&done) || done || dosfclose(a)) return 53;
    return 0;
}

static void decimal(unsigned int n)
{
    utoa(n,number,10);
    doswrite(number);
}

int main(void)
{
    unsigned char step;
    DosError detail;
    if (dosgetargc()!=2 || dosgetarg(1,arg,sizeof(arg)) ||
        (stricmp(arg,"setup") && stricmp(arg,"check") &&
         stricmp(arg,"mix") && stricmp(arg,"base") && stricmp(arg,"read") && stricmp(arg,"write")))
        return doswrite("XDIR SETUP  BASE  READ  WRITE  CHECK\n     MIX\nUse empty P6A and P6B directories.\n");
    unsigned char writing = !stricmp(arg,"write");
    if (!stricmp(arg,"setup")) step = setup();
    else if (!stricmp(arg,"mix")) step = mix();
    else if (!stricmp(arg,"base")) step = baseline();
    else if (!stricmp(arg,"check")) step = verify(LEFT,0x55) ? 4 : verify(RIGHT,0xaa) ? 5 : 0;
    else {
        step = readers();
        if (!step && writing) step = writer();
    }
    if (step) {
        dosgetfileerror(&detail);
        doswrite("Failed step ");
        decimal(step);
        doswrite(" DOS ");
        decimal(detail.code);
        doswrite(" drive ");
        decimal(detail.status);
        dosnewline();
        return step;
    }
    return doswrite("XDIR passed\n");
}
