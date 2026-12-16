/* Included by the UCI simulator after its path and packet fixtures. */
/* FILE STATE */
typedef struct HostCursor { Byte model, partitions, done; } HostCursor;
struct DirectoryEntry { char name[17]; Word size; Byte type, access, remainder; DateTime modified; };
static struct { char name[17]; Word blocks; Byte type; } directory_entries[54];
static Byte dated, requested;
static Byte result[15], saved_frame[960], model, remainder, kind;
#define CBM_T_CBM 21
#define CART_TEXT ((char *)io)
#define CART_MAILBOX io
#define cart_gettime(n,d) 0
static Byte host_device(Byte dev) { return dev == 11; }
static int findfile(Path *p) { return -1; }
static Byte host_open(Path *p, HostCursor *c, Byte f, Byte hidden)
{
    requested=hidden;
    c->model=model; c->partitions=c->done=0;
    return 1;
}
static Byte host_next(HostCursor *c, struct DirectoryEntry *entry)
{
    if (c->done++) return 2;
    memset(&entry->modified,0,sizeof(DateTime));
    if (dated && requested==3) {
        entry->modified.year=2026; entry->modified.month=1; entry->modified.day=2;
        entry->modified.hour=15; entry->modified.minute=48;
    }
    strcpy(entry->name,p2.name);
    entry->size=3; entry->type=kind; entry->access=3; entry->remainder=remainder;
    return 0;
}
static void channel_close(Byte f) {}
/* FILE LOOKUP */

static Byte check_one(Byte scenario, Byte calls, Byte exact, unsigned long bytes)
{
    int i;
    reset(scenario);
    cancel=1; /* A poll for STOP would abort the multi-entry resolution. */
    memset(workspace,0xa5,sizeof(workspace));
    strcpy(p2.dir,modern ? "@1" : "USB1\\VERY LONG PARENT");
    strcpy(p2.name,scenario<20 ? "VERY LONG IMAGE" : "DATA.BIN");
    i=lookup(&p2,1);
    memcpy(saved_frame,workspace,sizeof(workspace));
    if(i!=0 || metadata((Word)result,i)!=OK) return 1;
    if(result[0]!=kind || *(Word *)(result+2)!=3 || (result[1]&2)!=exact ||
       *(unsigned long *)(result+4)!=bytes) return 2;
    if(statcalls!=calls || aborted || errors || strcmp(path,"/SD/Original/")) return 3;
    if (dated) {
        if (!(result[1]&4) || *(Word *)(result+8)!=2026 || result[10]!=1 || result[11]!=2 ||
            result[12]!=15 || result[13]!=48 || result[14]) return 5;
    } else if (scenario==20 && calls) {
        if (!(result[1]&4) || *(Word *)(result+8)!=2025 || result[10]!=12 || result[11]!=16 ||
            result[12]!=13 || result[13]!=27 || result[14]!=42) return 6;
    } else if (result[1]&4) return 7;
    if(memcmp(saved_frame,workspace,sizeof(workspace))) return 4;
    return 0;
}
static Byte check_stat(void)
{
    p2.dev=11; modern=0; model=DRIVE_SOFTIEC; kind=16;
    if(check_one(20,1,2,513UL)) return 56;
    if(check_one(21,1,2,0UL)) return 57;
    if(check_one(22,1,0,0UL)) return 58; /* short FILE_STAT reply */
    if(check_one(23,0,0,0UL)) return 59; /* ambiguous native alias */
    if(check_one(24,1,0,0UL)) return 60; /* directory in FILE_STAT */
    if(check_one(13,1,0,0UL)) return 61; /* rejected request */
    if(check_one(12,1,2,7864320UL)) return 62;
    ultimatebase=0;
    if(check_one(20,0,0,0UL) || writes) return 67;
    ultimatebase=0xde1c;
    modern=dated=1; model=DRIVE_SOFTIEC_PART; remainder=7;
    if(check_one(20,0,2,513UL) || getpaths) return 63;
    remainder=0;
    if(check_one(20,1,2,513UL)) return 64;
    dated=0; remainder=7;
    if(check_one(20,1,2,513UL)) return 68;
    if(check_one(13,1,2,513UL)) return 69;
    remainder=0;
    kind=CBM_T_DIR;
    if(check_one(20,0,0,0UL) || getpaths) return 65;
    model=DRIVE_SD2IEC; kind=16;
    if(check_one(20,0,0,0UL) || getpaths) return 66;
    return 0;
}
