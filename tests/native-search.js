// Exercise the real cursor against a streamed, uncached host listing.
const fs = require('fs');
const {fn} = require('./source');
const src = fs.readFileSync('src/native.c','utf8');
const body = src.slice(src.indexOf('typedef struct SearchResult'),src.indexOf('static Byte search('));
fs.writeFileSync('build/test-native-search.c', `
typedef struct Path { unsigned char dev; char name[17],dir[128]; } Path;
static Path p2,outputpath;
static unsigned char workspace[960];
#include "../src/native-state.h"
typedef struct HostCursor { Byte index; } HostCursor;
struct DirectoryEntry { char name[17]; Byte type,access; Word size,blocks; };
static struct DirectoryEntry directory_entries[1];
static Byte outputkind,fail,cachevalid,cachedev,count,single;
static char cachedir[128];
#define OUTPUT_FILE 1
#define CBM_T_DEL 0
#define CBM_T_DIR 20
#define CBM_T_CBM 21
#define native_files(op) 0
#define statuschannel(d) 1
#define host_device(d) 1
#define location_list(d,p) 0
static Byte host_open(Path *p,HostCursor *c,Byte f,Byte hidden)
{
    c->index = 0;
    return f==6 && hidden && p->dev==11 && !strcmp(p->dir,"USB1");
}
static Byte host_next(HostCursor *c,struct DirectoryEntry *e)
{
    static const char *names[] = {"z9","z2","z5","z1","z7","z4","z6","q1","z3","z8"};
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
    return 0;
}
`);
require('./simulator')('build/test-native-search.c');
console.log('PASS native streamed search, private names, retry, metadata and EOF');
