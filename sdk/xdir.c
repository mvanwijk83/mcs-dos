/* Development cartridge only. Work in a disposable parent with empty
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
#define API 0x09fc
static unsigned char a,b,buf[260];
static unsigned int done;
static unsigned long pos;
static DosStat info;
static DosFind entry;
static char arg[10],number[6];
static volatile unsigned char model;

static __noinline unsigned char enable(unsigned char writing)
{
    return __asm {
        ldx writing
        lda #$ef
        jsr API
        stx model
        sta accu
    };
}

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

static void decimal(unsigned int n)
{
    utoa(n,number,10);
    doswrite(number);
}

int main(void)
{
    unsigned char step,err;
    DosError detail;
    if (dosgetargc()!=2 || dosgetarg(1,arg,sizeof(arg)) ||
        (stricmp(arg,"setup") && stricmp(arg,"check") &&
         stricmp(arg,"base") && stricmp(arg,"read") && stricmp(arg,"write")))
        return doswrite("XDIR SETUP  BASE  READ  WRITE  CHECK\nUse empty P6A and P6B directories.\n");
    unsigned char writing = !stricmp(arg,"write");
    err = enable(writing);
    if (err) {
        doswrite("Probe unavailable ");
        decimal(err);
        dosnewline();
        return err;
    }
    doswrite(model==3 ? "1581\n" : model==8 ? "Legacy SoftIEC\n" : "Partitioned SoftIEC\n");
    if (!stricmp(arg,"setup")) step = setup();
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
