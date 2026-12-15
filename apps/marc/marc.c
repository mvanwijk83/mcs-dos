/* MARC for MCS-DOS. Level 0 LHA, stored and LArc LZS members.
 * All exits before an explicit close abandon the current staged output. */
#include <mcsdos.h>
#include <string.h>
#include <ctype.h>

typedef unsigned char B;
typedef unsigned int W;
typedef unsigned long L;
static char path[146], *leaf, op;
static DosFind file;
static B count, reader, writer, compress, measuring;
static B in[120], out[120], ip, used, fill;
static W done, crc, expected;
static L size, packed, total, bytes, remaining;
// Level 0: two size/checksum bytes, 20 fixed bytes, <=16 filename
// bytes, little-endian CRC16 and an optional 5-byte extended area.
static B h[45];
#define PACK (*(L *)(h+7))
#define SIZE (*(L *)(h+11))

static void fail(const char *msg)
{
    doswrite(msg);
    dosnewline();
    dosexit(1);
}
static void check(B error)
{
    if (error) {
        dosprintfileerror();
        dosexit(error);
    }
}
static void damaged(void) { fail("Archive damaged."); }

static B get(void)
{
    if (ip==used) {
        if (dosabortcheck()) fail("Aborted.");
        check(dosfread(reader,in,sizeof(in),&done));
        used=done;
        ip=0;
        if (!used) damaged();
    }
    return in[ip++];
}

static void flush(void)
{
    if (fill) {
        // A flush inside encode() must leave the current input count intact.
        W written;
        check(dosfwrite(writer,out,fill,&written));
        if (written!=fill) fail("Short write.");
        fill=0;
    }
}
static void put(B c)
{
    out[fill++]=c;
    if (fill==sizeof(out)) flush();
}
static void update(B c)
{
    crc ^= c;
    for (B i=8;i;--i) crc=(crc>>1)^((crc&1)?0xa001:0);
}
static void number(L n,B width)
{
    char digits[11];
    B i=10;
    digits[10]=0;
    do {
        digits[--i]='0'+n%10;
        n/=10;
    } while (n);
    while (i+width>10) digits[--i]=' ';
    doswrite(digits+i);
}
static void ratio(L p,L s)
{
    // Floor of 100*p/s without a 32-bit multiplication overflow.
    L rem=0;
    B percent=0;
    if (s) for (B i=100;i;--i) {
        if (rem>=s-p) { rem-=s-p; ++percent; }
        else rem+=p;
    }
    doswrite(" (");
    number(percent,op=='l'?3:2);
    doswrite("%)");
}
static void stats(void)
{
    if (op=='l') {
        number(size,6);
        dosputchar(' ');
        number(packed,6);
    } else {
        number(op=='a'?size:packed,6);
        doswrite(" -> ");
        number(op=='a'?packed:size,6);
        if (op=='a') ratio(size-packed,size);
    }
    dosnewline();
}
static char *base(char *p)
{
    char *start=p;
    while (*p) {
        if (*p==':' || *p==0x5c) start=p+1;
        ++p;
    }
    return start;
}
static void valid(B c)
{
    if (c<32 || c>126 || strchr("\\/:*?\",=<>|",c)) fail("Invalid filename.");
}
static B sum(void)
{
    B s=0;
    for (B i=2;i<h[0]+2;++i) s+=h[i];
    return s;
}
static void member(void)
{
    if (count==254) fail("Too many files.");
    ++count;
    doswrite(leaf);
    if (op=='a' || op=='x') dosnewline();
}

// parse() and its data occupy this range only until the files open.
// No persistent routine or string can live here. See build.js.
#define ring ((B *)0x8021)
static B bits, mask;
static W pos;
static void init(void)
{
    memset(ring,32,2048);
    pos=2031;
    mask=bits=0;
    crc=0;
}
static void remember(B c)
{
    ring[pos]=c;
    pos=(pos+1)&2047;
    update(c);
}
static W take(B n)
{
    W v=0;
    do {
        if (!mask) {
            if (!remaining) damaged();
            --remaining;
            bits=get();
            mask=128;
        }
        v=(v<<1) | ((bits&mask)!=0);
        mask>>=1;
    } while (--n);
    return v;
}
static void decode(void)
{
    L left=size;
    remaining=packed;
    init();
    while (left) {
        W ref=0;
        B n=1,c;
        if (h[4]==104) { c=get(); --remaining; }
        else if (take(1)) c=take(8);
        else {
            ref=take(11);
            n=take(4)+2;
            if (n>left) damaged();
            c=ring[ref];
        }
        left-=n;
        for (;;) {
            remember(c);
            if (op=='x') put(c);
            if (!--n) break;
            ref=(ref+1)&2047;
            c=ring[ref];
        }
    }
    if (remaining) damaged();
    if (crc!=expected) {
        doswrite("CRC error\nCRC: ");
        number(crc,1);
        doswrite("\nExpected: ");
        number(expected,1);
        dosnewline();
        damaged();
    }
}
static void readArchive(void)
{

    if (op=='l') doswrite("Filename           Size Packed\n---------------- ------ ------\n");
    for (;;) {
        h[0]=get();
        if (!h[0]) break;
        if (h[0]<23 || h[0]>43) fail("Unsupported header.");
        for (B i=1;i<h[0]+2;++i) h[i]=get();
        B n=h[21];
        if (sum()!=h[1] || !n || n>16 || n+22>h[0]) damaged();
        if (h[20] || h[2]!=45 || h[3]!=108 || h[6]!=45 ||
            !((h[4]==104 && h[5]==48) || (h[4]==122 && h[5]==115)))
            fail("Unsupported method.");
        size=SIZE;
        packed=PACK;
        if (h[4]==104 && size!=packed) damaged();
        B *tag=h+22+n;
        expected=*(W *)tag;
        B type=DOSSEQ;
        if (h[0]==n+27 && !tag[2] && tag[3]==77 && tag[4]==67 && tag[5]==83) {
            type=tag[6];
            if (type<DOSSEQ || type>DOSUSR) damaged();
        }
        for (B i=0;i<n;++i) {
            B c=h[i+22];
            valid(c);
            leaf[i]=c>=97 && c<=122 ? c-32 : c>=65 && c<=90 ? c+128 : c;
        }
        leaf[n]=0;
        if (!strcmp(leaf,".") || !strcmp(leaf,"..")) damaged();
        member();
        // One 16-character filename column and one separator.
        if (op=='l' || op=='t') while (n++<17) dosputchar(' ');
        if (op=='l') {
            number(size,6);
            dosputchar(' ');
            number(packed,6);
            if (packed<=size) ratio(packed,size);
            dosnewline();
            for (L i=packed;i;--i) get();
        } else {
            if (op=='x') check(dosfopen(path,DOSCREATE,type,&writer));
            decode();
            if (op=='x') {
                flush();
                check(dosfclose(writer));
                stats();
            } else doswrite("OK\n");
        }
        total+=size;
        bytes+=packed;
    }
    check(dosfclose(reader));
}

static W last[64];
static void emit(B c)
{
    ++packed;
    if (!measuring) put(c);
}
static void send(W value,W bit)
{
    do {
        bits<<=1;
        if (value&bit) ++bits;
        if (++mask==8) { emit(bits); mask=0; }
    } while (bit>>=1);
}
// One candidate per hash slot. Matching directly against the updating
// window allows overlapping runs without another lookahead buffer.
static void encode(B lzs)
{
    W ref=0;
    B n=0;
    init();
    memset(last,0,sizeof(last));
    size=packed=0;
    for (;;) {
        if (dosabortcheck()) fail("Aborted.");
        check(dosfread(reader,in,sizeof(in),&done));
        for (B i=0;i<done;++i) {
            B c=in[i];
            ++size;
            if (lzs) {
                W prev=last[c&63];
                last[c&63]=pos;
                if (n && (n==17 || ring[(ref+n)&2047]!=c)) {
                    if (n==1) send(256+ring[ref],256);
                    else send((ref<<4)+(n-2),32768);
                    n=0;
                }
                if (!n) {
                    if (ring[prev]==c) { ref=prev; n=1; }
                    else send(256+c,256);
                } else ++n;
            } else emit(c);
            remember(c);
        }
        if (!done) break;
    }
    if (n==1) send(256+ring[ref],256);
    if (n>1) send((ref<<4)+(n-2),32768);
    if (mask) emit(bits<<(8-mask));
}
static void create(void)
{

    B err=dosfindfirst(path,&file);
    while (!err) {
        if (file.type>=DOSSEQ && file.type<=DOSUSR) {
            strcpy(leaf,file.name);
            member();
            check(dosfopen(path,DOSREAD,file.type,&reader));
            measuring=1;
            encode(compress);
            B lzs=packed<size;
            if (!lzs) packed=size;
            memset(h,0,sizeof(h));
            h[2]=h[6]=45; h[3]=108;
            h[4]=lzs?122:104; h[5]=lzs?115:48;
            PACK=packed;
            SIZE=size;
            h[17]=33; h[19]=32;
            B n=strlen(leaf);
            h[21]=n;
            h[0]=27+n;
            for (B i=0;i<n;++i) {
                B c=leaf[i];
                if (c>=193 && c<=218) c-=128;
                else if (c>=65 && c<=90) c+=32;
                valid(c);
                h[22+i]=c;
            }
            B *tag=h+22+n;
            *(W *)tag=expected=crc;
            // Generic OS (0), ASCII MCS and the API's CBM type.
            tag[3]=77; tag[4]=67; tag[5]=83; tag[6]=file.type;
            h[1]=sum();
            for (B i=0;i<h[0]+2;++i) put(h[i]);
            check(dosfseek(reader,0));
            measuring=0;
            encode(lzs);
            if (size!=SIZE || packed!=PACK || expected!=crc) fail("File changed.");
            check(dosfclose(reader));
            stats();
            total+=size;
            bytes+=packed;
        }
        err=dosfindnext(&file);
    }
    if (err!=DOSEND) check(err);
    if (!count) fail("No matching files.");
    put(0);
    flush();
    check(dosfclose(writer));
}

#pragma section(once_code, 0)
#pragma section(once_data, 0)
#pragma region(once, 0x8021, 0x8821, , , {once_code, once_data})
#pragma code(once_code)
#pragma data(once_data)
static char archive[133]={1};
static __noinline void parse(void)
{
    B argc=dosgetargc();
    char arg[4];
    doswrite("MARC v1.0 - File archiver & packer\n(C)2026 MCS Labs\n\n");
    if (dosisredirected()) dosnewline();
    if (argc>1 && !dosgetarg(1,arg,4)) {
        char *p=arg+(arg[0]=='/');
        if (*p && !p[1]) op=tolower(*p);
    }
    if (!op || !strchr("axlt",op) || argc<3 || argc>(op=='a'?5:op=='x'?4:3) ||
        dosgetarg(2,archive,128) || (op=='a' && argc<4) ||
        (argc>=4 && dosgetarg(3,path,128)) ||
        (argc==5 && (dosgetarg(4,arg,4) || tolower(arg[0])!='l' ||
            !((tolower(arg[1])=='h' && arg[2]=='0') ||
              (tolower(arg[1])=='z' && tolower(arg[2])=='s'))))) {
        doswrite("Usage:\n  MARC [/]a archive source [option]\n  MARC [/]x archive [destination]\n  MARC [/]l archive\n  MARC [/]t archive\n\nCommands:\n  a: Create a new archive.\n  l: View list of files in archive.\n  t: Test integrity of archive.\n  x: Extract files from archive.\n\nOptions:\n  lh0: No compression.\n  lzs: LZSS compression, 2 KB dictionary\n");
        dosexit(argc>1 && op!='?');
    }
    compress=argc!=5 || arg[2]!='0';
    char *name=base(archive);
    if (!*name || (op=='a' && !*base(path))) fail("Missing filename.");
    if (!strchr(name,'.')) strcat(archive,".lha");
    doswrite(op=='a'?"Creating ":op=='x'?"Extracting ":op=='t'?"Testing ":"Archive: ");
    doswrite(archive);
    doswrite(op=='l'?"\n\n":"...\n\n");
    if (op=='a') {
        leaf=base(path);
        check(dosfopen(archive,DOSCREATE,DOSSEQ,&writer));
    } else {
        leaf=path+strlen(path);
        if (leaf!=base(path)) *leaf++=0x5c;
        check(dosfopen(archive,DOSREAD,DOSAUTO,&reader));
    }
}
#pragma code(code)
#pragma data(data)
int main(void)
{
    parse();
    if (op=='a') create();
    else readArchive();
    dosnewline();
    if (op!='l') doswrite(op=='a'?"Archived ":op=='x'?"Extracted ":"Tested ");
    number(count,1);
    if (op=='t') return doswrite(count==1?" file: archive OK.\n":" files: archive OK.\n");
    if (op=='l') {
        doswrite(" files");
        B spaces=count<10?10:count<100?9:8;
        while (spaces--) dosputchar(' ');
    } else doswrite(" files:\n");
    size=total; packed=bytes;
    stats();
    return op=='l'?0:doswrite("\nDone.\n");
}
