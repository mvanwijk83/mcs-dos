// Exercise streamed host listings and the banked complete-directory cache.
const fs = require('fs');
const {fn} = require('./source');
const src = fs.readFileSync('src/native.c','utf8');
const body = src.slice(src.indexOf('typedef struct SearchResult'),src.indexOf('static Byte search('));
fs.writeFileSync('build/test-native-search.c', `
typedef struct Path { unsigned char dev; char name[17],dir[128]; } Path;
static Path p2,outputpath;
static unsigned char workspace[960];
#include "../src/native-state.h"
typedef struct HostCursor { Word index; } HostCursor;
struct DirectoryEntry { char name[17]; Byte type,access,remainder; Word size,blocks; };
static struct DirectoryEntry directory_entries[296];
static Byte outputkind,fail,cachevalid,cachedev,count,single;
/* A direct load sees ROM, while the resident gate sees the saved path. */
static char cachedir[128]="ROM", hiddenPath[128];
#undef ram_equal
static Byte ram_equal(const char *a,const char *b){return a==cachedir && !strcmp(hiddenPath,b);}
static Byte probes,lists;
static Byte list_disk(Byte dev,const char *dir)
{
    ++lists;
    cachedev=dev;
    strcpy(hiddenPath,dir);
    cachevalid=1;
    return 1;
}
static Byte opens, closes, large, returned, active;
static Word reads, total=200;
#define streams_active() active
#define NATIVE_X returned
#define owned(p,n) 1
#define terminated(p) 1
#define ABS_PATH_SIZE 131
static Byte path(const char *s, Path *p){return 1;}
#define path_join(p) 1
#define channel_close(f) (++closes)
#define OUTPUT_FILE 1
#define CBM_T_DEL 0
#define CBM_T_DIR 20
#define CBM_T_CBM 21
#define native_files(op) 0
#define statuschannel(d) 1
#define host_device(d) (++probes,(d)==11)
#define location_list(d,p) list_disk(d,p)
static Byte partitions,at;
static const Byte listing[]={1,1,1,0,34,'U','S','B','1',34,0,0,0};
static Byte channel_read(Byte f,Byte *dst,Word n)
{
    if (f!=6 || at+n>sizeof(listing)) return 0;
    memcpy(dst,listing+at,n);
    at+=n;
    return n;
}
${fn('dos_partition')}
static Byte host_open(Path *p,HostCursor *c,Byte f,Byte hidden)
{
    ++opens;
    at=0;
    c->index = 0;
    return f==6 && hidden && p->dev==11 && !strcmp(p->dir,partitions ? "" : "USB1");
}
static Byte host_next(HostCursor *c,struct DirectoryEntry *e)
{
    static const char *names[] = {"z9","z2","z5","z1","z7","z4","z6","q1","z3","z8"};
    if (partitions) return dos_partition(6,e);
    if (large) {
        if (c->index==total) { ++closes; return fail ? 1 : 2; }
        strcpy(e->name,"art");
        e->type=CBM_T_DEL;
        e->access=CBM_A_RW;
        e->size=c->index++;
        ++reads;
        return 0;
    }
    if (c->index==(single ? 1 : 10)) return fail ? 1 : 2;
    strcpy(e->name,single ? "sample" : names[c->index]);
    ++c->index;
    e->type = e->name[1]=='9' ? CBM_T_DIR : 16;
    e->access = CBM_A_RO;
    e->size = 345;
    return 0;
}
${fn('match')}
${body}
${src.slice(src.indexOf('static __noinline Byte page_next'),src.indexOf('/* Probe only physical'))}
static SearchResult page[20];
static Word request[4];
static SearchResult result;
int main(void)
{
    Stream *w=FS->slot;
    Word dst=(Word)&result;
    FS->searching=1;
    FS->search.dev=11;
    strcpy(FS->search.dir,"USB1");
    strcpy(FS->search.name,"z?");
    w->path=outputpath=FS->search;
    outputkind=w->id=w->writing=1;
    strcpy(w->path.name,"z1"); strcpy(w->target,"z2"); strcpy(w->backup,"z3");
    strcpy(outputpath.name,"z4"); strcpy(FS->target,"z5"); strcpy(FS->backup,"z6");
    if (sizeof(result)!=21 || scan(dst) || strcmp(result.name,"z7") ||
        result.type!=16 || result.flags!=1 || result.blocks!=345) return 1;
    fail=1;
    if (scan(dst)!=READERR || strcmp(FS->after,"z7") || strcmp(result.name,"z7")) return 2;
    fail=0;
    if (scan(dst) || strcmp(result.name,"z8")) return 3;
    if (scan(dst) || strcmp(result.name,"z9") || result.flags!=9) return 4;
    if (scan(dst)!=ENDSEARCH || FS->searching) return 5;
    /* XDIR step 20: the first record is the only match. */
    single=FS->searching=1;
    FS->after[0]=0;
    strcpy(FS->search.name,"sam*");
    w->writing=outputkind=0;
    memset(&result,0x55,sizeof(result));
    if (scan(dst) || strcmp(result.name,"sample") || result.type!=16) return 6;
    if (scan(dst)!=ENDSEARCH) return 7;
    request[0]=(Word)"11:";
    request[2]=(Word)page;
    request[3]=19;
    single=0;
    w->writing=outputkind=1;
    if (read_page((Word)request) || returned!=4 || strcmp(page[0].name,"z9") ||
        strcmp(page[1].name,"z7") || strcmp(page[2].name,"q1") ||
        strcmp(page[3].name,"z8")) return 8;
    w->writing=outputkind=opens=0;
    large=1;
    if (read_page((Word)request) || returned!=19 || opens!=1 || reads!=19 ||
        closes!=1 || page[18].blocks!=18 || page[0].type!=CBM_T_DEL) return 9;
    request[1]=19;
    if (read_page((Word)request) || returned!=19 || opens!=2 || reads!=57 ||
        closes!=2 || page[0].blocks!=19 || page[18].blocks!=37) return 10;
    request[1]=199;
    fail=1;
    if (read_page((Word)request)!=READERR) return 11;
    fail=0;
    if (read_page((Word)request) || returned!=1 || page[0].blocks!=199) return 12;
    opens=closes=0; reads=0;
    request[3]=0x100+20;
    total=400;
    /* FILEMAN asks for one extra row, so consecutive pages overlap. */
    for (Word i=0;i<380;i+=19) {
        request[1]=i;
        if (read_page((Word)request) || returned!=20 || opens!=1 ||
            reads!=i+20 || closes || page[0].blocks!=i || page[19].blocks!=i+19) return 13;
    }
    request[1]=171;
    if (read_page((Word)request) || reads!=381 || page[0].blocks!=171) return 14;
    request[1]=380;
    if (read_page((Word)request) || reads!=400 || returned!=20 || page[19].blocks!=399) return 15;
    request[1]=399;
    if (read_page((Word)request) || returned!=1 || closes!=1 || FS->paging!=2) return 16;
    request[1]=144;
    if (read_page((Word)request) || reads!=400 || page[0].blocks!=144) return 17;
    request[1]=143;
    if (read_page((Word)request) || opens!=2 || reads!=563 || page[0].blocks!=143) return 18;
    request[0]=(Word)"11:other";
    request[1]=0;
    if (read_page((Word)request) || opens!=3 || closes!=2 || reads!=583) return 19;
    fail=1;request[1]=395;
    if (read_page((Word)request)!=READERR || FS->paging || closes!=3) return 20;
    fail=0;request[1]=0;
    if (read_page((Word)request) || !FS->paging || opens!=4) return 21;
    end_pages();
    if (FS->paging || closes!=4) return 22;
    active=1;
    if (read_page((Word)request) || FS->paging || closes!=5) return 23;
    /* Modern SoftIEC root. FILEMAN requires the directory bit on replay too. */
    active=large=opens=0;
    partitions=1;
    p2.dir[0]=0;
    request[0]=(Word)"11:";
    request[3]=20;
    if (read_page((Word)request) || returned!=1 || strcmp(page[0].name,"USB1") ||
        page[0].type!=CBM_T_DIR || page[0].flags!=9) return 24;
    request[3]=0x100+20;
    if (read_page((Word)request) || returned!=1 || page[0].flags!=9) return 25;
    memset(page,0,sizeof(page));
    if (read_page((Word)request) || opens!=2 || returned!=1 ||
        strcmp(page[0].name,"USB1") || page[0].flags!=9) return 26;
    end_pages();
    partitions=0;
    strcpy(p2.dir,"USB1");
    if (read_page((Word)request) || returned!=10 || page[0].flags!=9 ||
        page[1].flags!=1) return 27;
    end_pages();
    /* The path stub leaves p2 pre-resolved. Reuse a disk listing across
     * forward, backward and FIND requests, with no second model probe. */
    probes=0;
    p2.dev=8; p2.dir[0]=0;
    request[0]=(Word)"8:";
    count=21;
    for (Byte j=0;j<count;++j) {
        strcpy(directory_entries[j].name,"item");
        directory_entries[j].type=16;
        directory_entries[j].blocks=j;
    }
    strcpy(directory_entries[0].name,"first");
    if (read_page((Word)request) || returned!=20 || page[0].blocks) return 28;
    request[1]=19;
    if (read_page((Word)request) || returned!=2 || page[0].blocks!=19) return 29;
    request[3]=20; request[1]=0;
    if (read_page((Word)request) || returned!=20 || page[0].blocks) return 30;
    FS->search=p2; FS->after[0]=0;
    if (scan(dst) || strcmp(result.name,"first") || lists!=1 || probes!=1) return 31;
    strcpy(p2.dir,"sub");
    if (read_page((Word)request) || lists!=2) return 32;
    p2.dev=9;
    if (read_page((Word)request) || lists!=3) return 33;
    cachevalid=0;
    if (read_page((Word)request) || lists!=4 || probes!=4) return 34;
    /* The visible offset must skip a redirected file, even on a hit. */
    outputkind=1; outputpath=p2; strcpy(outputpath.name,"first");
    request[1]=1;
    if (read_page((Word)request) || page[0].blocks!=2 || lists!=4) return 35;
    return 0;
}
`);
require('./simulator')('build/test-native-search.c');
console.log('PASS native streamed search, private names, retry, metadata, EOF and disk cache reuse');
