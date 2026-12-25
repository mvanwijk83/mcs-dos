// Validate command reports and rejected options through observable output and side effects.
require('./setup');
const fs = require('fs');
const {functions} = require('./source');
let code = 'static unsigned char noseparators,validate,ox;\n' +
           functions('decimal', 'allocated', 'reportoptions', 'memory_row', 'memory_text', 'memory_amount', 'memory_address', 'memory_listing', 'memcmd', 'deletable',
               'delcmd', 'mounted_image_info', 'driveinfo', 'volcmd');
code = code.replace(/static (?:unsigned char|int) deletable\(const Path \*p\)\s*\{[\s\S]*?\n\}/,
    'static unsigned char deletable(void *p) { return 1; }');
const harness = `

#include <stdio.h>
#include <string.h>
#include "../tests/location-fixture.h"
#include <ctype.h>
#include <stdarg.h>
#include "../src/cart-protocol.h"
#define MOUNT_COUNT 3
#define MOUNT_NATIVE 128
typedef struct MountRecord {
    unsigned char dev, source, model, type;
    char dir[128], name[17];
} MountRecord;
static MountRecord mounts[MOUNT_COUNT];
static int argc, errors, prompts, deleted, answer = 1;
static char *args[12], argstore[2][20];
static char out[1000], volume[17] = "TEST", io[256];
static unsigned char drive = 8, redirected, idoff = 162, aborted;
static unsigned char envready;
static char *envget(const char *name) { return 0; }
static unsigned int count = 2;
static unsigned int freeblocks = 660;
#define BSSEnd (*(char *)0x750a)
typedef struct {char data[1440];} History;
static MemoryBlock records[3];
MemoryBlock *memory_blocks, *batch_image;
unsigned int memory_start(const MemoryBlock *b) {return b==records?0x8000:b==records+1?0x9800:0x9c00;}
static unsigned int freebytes=2000;
unsigned int memory_free(void) { return freebytes; }
static unsigned char view_top, view_bottom=24, pagelines, pauses, cancel;
static unsigned char page(void) { ++pauses; return !cancel; }

static struct {
    unsigned char dev; char name[17]; char dir[128];
} p1;

static struct {
    unsigned int blocks;
    char name[17];
    unsigned char type;
} files[2] = {{2, "one"}, {2, "two"}};

/* Resolve a controlled fixture path without performing device I/O.
 *
 * s: Path text supplied by the caller.
 * p: Result path or placeholder used by this fixture. */
static int path(const char *s, void *p)
{
    p1.dev = drive;
    p1.name[0] = 0;
    if (!strchr(s, ':'))
        strcpy(p1.name, s);
    return 1;
}

/* Record a reported error so rejection and cleanup can be checked without screen I/O.
 *
 * s: Error message supplied by production code; this fixture observes the reported error. */
static void error(const char *s)
{
    ++errors;
}

/* Provide the line-output hook; the fixture captures text when report layout is under test.
 *
 * s: Line text supplied by the production handler. */
static void say(const char *s)
{
    strcat(out, s);
    strcat(out, "\\n");
}

static CartStats statsreply;
static unsigned char statsfailed, statscalls;

/* Capture an un-terminated string without adding a newline.
 *
 * s: Text to emit without a newline. */
static void outs(const char *s)
{
    strcat(out, s);
    memset(&statsreply, 0, sizeof(statsreply)); /* Output may reuse the mailbox. */
}

static void outc(unsigned char c)
{
    unsigned int length = strlen(out);
    const char *line = strrchr(out, 10);
    out[length] = c;
    if (!redirected && length - (line ? line + 1 - out : 0) == 39)
        out[++length] = 10;
    out[length + 1] = 0;
}

/* Provide the newline hook; fixtures capture it when text layout is under test. */
static void newline(void)
{
    strcat(out, "\\n");
}

/* Format the supplied values into captured output for independent report comparisons.
 *
 * s: Printf-style format string.
 * ...: Values consumed by the format string. */
static void print(const char *s, ...)
{
    char b[200];
    va_list a;
    va_start(a, s);
    vsprintf(b, s, a);
    va_end(a);
    strcat(out, b);
}

static const CartStats *cart_stats(void)
{
    ++statscalls;
    if (statsfailed) return (const CartStats *)0;
    statsreply.capacity = 64000;
    statsreply.used = 12345;
    statsreply.files = 5;
    return &statsreply;
}

static int compactions, compactresult = 1;

/* Count compaction requests and return the configured result without writing flash. */
static int cart_compact(void)
{
    if (strcmp(out, SYSOUT_COMPACT_BUSY "\\n")) ++errors;
    ++compactions;
    return compactresult;
}

/* Return a planned answer and observe confirmations without reading a keyboard.
 *
 * s: Confirmation prompt supplied by the production handler. */
static int yesno(const char *s)
{
    ++prompts;
    return answer;
}

/* Record a simulated file deletion without changing physical media.
 *
 * p: Fixture path identifying the file selected for deletion. */
static int scratch(void *p)
{
    ++deleted;
    return 1;
}

/* Accept controlled fixture candidates; wildcard matching has its own dedicated coverage.
 *
 * p: Controlled wildcard pattern.
 * s: Controlled candidate name. */
static int match(const char *p, const char *s)
{
    return 1;
}

/* Provide the DOS command interface without talking to a physical disk drive.
 *
 * d: Device identifier.
 * s: DOS command text. */
static int command(int d, const char *s)
{
    return 1;
}

/* Provide fixture directory metadata instead of loading a physical disk.
 *
 * d: Synthetic device identifier. */
static int directory(int d)
{
    return 1;
}

/* Provide a successful allocation-map lookup; the fixture supplies disk counts directly.
 *
 * d: Synthetic device identifier. */
static int bam(int d)
{
    return 1;
}

/* Supported geometry lets validation reach the command-channel fixture. */
static unsigned char drivetype(unsigned char d, unsigned char report)
{
    return 1;
}

static unsigned char model = 1;

/* Supply the configured drive model so report formatting can be tested independently.
 *
 * d: Device identifier.
 * report: Whether the caller requests an error report. */
static int drivemodel(int d, int report)
{
    return model;
}

/* Provide filename conversion for controlled fixture inputs.
 *
 * s: Source name.
 * d: Destination name buffer. */
${functions('uppername')}

/* Provide the volume-heading hook without introducing unrelated directory output.
 *
 * d: Synthetic device identifier. */
static void volumeheader(int d)
{
}

static int findfile(const void *p) { return 0; }
/* Raw 1581 traversal is exercised against independently audited full D81s.
 * Here, provide its completed statistics to test the report formatting. */
#define DRIVE_1581 3
typedef struct DiskWide1581 {unsigned int blocks,files,free,directories,directoryblocks;unsigned char id[2];} DiskWide1581;
static unsigned char diskwide1581(unsigned char d,DiskWide1581 *r) {
    memset(r,0,sizeof(*r));r->blocks=4;r->files=2;r->free=3156;r->id[0]='M';r->id[1]='C';return 1;
}
${code}
/* Reset observable state and load fixture inputs before an independent case.
 *
 * a: First optional command argument; null omits it.
 * b: Second optional command argument; null omits it. */
static void reset(const char *a, const char *b)
{
    out[0] = 0;
    ox = 1;
    errors = prompts = deleted = noseparators = 0;
    freeblocks = 660;
    argc = 1;
    if (a) {
        strcpy(argstore[0], a);
        args[argc++] = argstore[0];
    }
    if (b) {
        strcpy(argstore[1], b);
        args[argc++] = argstore[1];
    }
}

/* Run the independent fixture cases; failure results identify the violated invariant. */
int main(void)
{
    int i;
    const char *removed[11];
    removed[0] = "/T";
    removed[1] = "/U";
    removed[2] = "/F";
    removed[3] = "/R";
    removed[4] = "/A";
    removed[5] = "/T:0";
    removed[6] = "/A:1";
    removed[7] = "/F:1";
    removed[8] = "/X";
    removed[9] = "/S";
    removed[10] = "/s";
    for (i = 0; i < 11; ++i) {
        reset(removed[i], 0);
        memcmd();
        if (!errors || out[0])
            return 1;
        reset(removed[i], 0);
        volcmd(1);
        if (!errors || out[0])
            return 2;
    }
    reset(0, 0);
    memcmd();
    if (errors || !strstr(out, "Total memory         65,536 bytes") || !strstr(out, "Reserved for C64      6,432") ||
        strstr(out, "REU"))
        return 3;
    reset("/s", 0);
    memcmd();
    if (!errors || out[0])
        return 4;
    reset(0, 0);
    volcmd(1);
    if (errors || !strstr(out, "169,984 bytes total") || !strstr(out, "1,024 bytes allocated"))
        return 5;
    if (strstr(out, "memory"))
        return 19;
    drive = 0;
    reset(0, 0);
    volcmd(1);
    if (errors || !strstr(out, " 64,000 bytes total disk space") ||
        !strstr(out, " 12,345 bytes allocated in 5 files") ||
        !strstr(out, " 51,655 bytes available on disk") || strstr(out, "blocks") ||
        strstr(out, "memory"))
        return 20;
    if (statscalls != 1) return 80;
    reset(0, 0);
    statsfailed = 1;
    volcmd(1);
    if (errors != 1 || out[0]) return 81;
    statsfailed = 0;
    reset(0, 0);
    noseparators = 1;
    volcmd(1);
    if (!strstr(out, "  64000 bytes total disk space") || strchr(out, ','))
        return 21;
    reset("/c", 0);
    volcmd(1);
    if (errors || compactions != 1 || strcmp(out, SYSOUT_COMPACT_BUSY "\\n" SYSOUT_COMPACT_COMPLETE "\\n"))
        return 22;
    compactresult = 0;
    reset("/C", 0);
    volcmd(1);
    if (errors || strcmp(out, SYSOUT_COMPACT_BUSY "\\n" SYSOUT_ALREADY_COMPACT "\\n"))
        return 23;
    compactresult = -1;
    reset("/C", 0);
    volcmd(1);
    if (!errors || strcmp(out, SYSOUT_COMPACT_BUSY "\\n"))
        return 24;
    reset("/V", "/C");
    volcmd(1);
    if (!errors || compactions != 3)
        return 25;
    reset("/C", 0);
    memcmd();
    if (errors || compactions != 3)
        return 26;
    if (strstr(out, "Drive model"))
        return 28;
    drive = 8;
    reset(0, 0);
    volcmd(1);
    if (!strstr(out, "\\n\\nDrive model: 1541\\nDrive ID:    8 (IEC), A (DOS)\\n"))
        return 29;
    drive = 9;
    model = 2;
    reset(0, 0);
    volcmd(1);
    if (!strstr(out, "Drive model: 1571\\nDrive ID:    9 (IEC), B (DOS)\\n"))
        return 30;
    drive = 30;
    model = 3;
    reset(0, 0);
    volcmd(1);
    if (!strstr(out, "Drive model: 1581\\nDrive ID:    30 (IEC), W (DOS)\\n"))
        return 31;
    drive = 0;
    reset(0, 0);
    volcmd(1);
    if (!strstr(out, "\\n\\nDrive model: EasyFlash\\nDrive ID:    0\\n"))
        return 32;
    drive = 8;
    model = 1;
    reset("/V", 0);
    volcmd(1);
    if (errors || strstr(out, "Drive model"))
        return 33;
    drive = 8;
    reset("/C", 0);
    volcmd(1);
    if (!errors || compactions != 3)
        return 27;
    reset("8:", "/S");
    volcmd(1);
    if (!errors || out[0])
        return 6;
    reset("/s", "8:");
    volcmd(1);
    if (!errors || out[0])
        return 7;
    reset("8:", 0);
    volcmd(1);
    if (errors || !strstr(out, "169,984 bytes total"))
        return 11;
    reset("8:", "9:");
    volcmd(1);
    if (!errors || out[0])
        return 8;
    reset("file", 0);
    volcmd(1);
    if (!errors || out[0])
        return 9;
    reset("8:", 0);
    memcmd();
    if (!errors || out[0])
        return 10;
    reset("file", 0);
    delcmd();
    if (prompts != 1 || deleted != 1)
        return 13;
    reset("*", "/p");
    delcmd();
    if (prompts || deleted != 2)
        return 14;
    reset("/P", "file");
    delcmd();
    if (prompts || deleted != 1)
        return 15;
    reset("file", "/X");
    delcmd();
    if (!errors || deleted || prompts)
        return 16;
    reset("/P", 0);
    delcmd();
    if (!errors || deleted)
        return 17;
    reset("file", 0);
    answer = 0;
    delcmd();
    if (prompts != 1 || deleted)
        return 18;
    /* A native leaf is ASCII on disk and must retain its case in PETSCII. */
    {
        static const char suffix[] = {0x49,0x4d,0xc1,0x47,0x45,0x2e,0x44,0x36,0x34,0};
        unsigned char i;
        mounts[2].dev = 9; mounts[2].source = 11; mounts[2].type = MOUNT_NATIVE;
        strcpy(mounts[2].dir, "USB1\\\\GAMES\\\\");
        i = strlen(mounts[2].dir);
        memset(mounts[2].dir + i, 'x', 12);
        strcpy(mounts[2].dir + i + 12, "imAge.d64");
        for (i = 0; i < 2; ++i) {
            redirected = i;
            out[0] = 0;
            driveinfo(9);
            if (!strstr(out, "Disk image:  11:\\\\USB1\\\\GAMES\\\\XXXXXXXXXXXX\\n             "))
                return 34;
            if (!strstr(out, suffix)) return 35;
        }
        /* A source ending exactly on the right margin advances only once. */
        memset(mounts[2].dir, 0x58, 23);
        mounts[2].dir[23] = 0;
        for (i = 0; i < 2; ++i) {
            redirected = i;
            out[0] = 0;
            driveinfo(9);
            if (!strstr(out, "Disk image:  11:\\\\") ||
                out[strlen(out) - 2] != 0xd8 || out[strlen(out) - 1] != 10)
                return 38;
        }
        out[0] = 0;
        driveinfo(8);
        if (strstr(out, "Disk image:")) return 36;
        mounts[2].type = 1;
        strcpy(mounts[2].dir, "@1");
        strcpy(mounts[2].name, "GAME.D64");
        out[0] = 0;
        driveinfo(9);
        if (!strstr(out, "Disk image:  11:\\\\@1\\\\GAME.D64\\n")) return 37;
    }
    redirected=0;freebytes=WORKSPACE_SIZE;
    reset(0,0);memcmd();
    if(strcmp(out,"Memory summary:\\n\\n  Resident shell       27,402\\n  DOS workspace        12,512\\n"
        "  ROM window (shared)   8,192\\n  Reserved for C64      6,432\\n  User space            8,192\\n"
        "  Unused                2,806\\n  -------------------- ------\\n  Total memory         65,536 bytes\\n"
        "\\nUser space:\\n\\n  Total user space      8,192\\n  Allocated                 0\\n"
        "  Free                  8,192\\n  Largest program size  8,167 bytes\\n")) return 41;
    pauses=0;
    reset("/C",0);memcmd();
    if(!strstr(out,"Modules using memory:\\n\\nID  Name             Area       Size St") ||
       !strstr(out,"--- ---------------- --------- ----- ---\\nNone\\n\\nMemory summary:\\n\\n") || pauses) return 42;
    view_bottom=23;reset("/C",0);memcmd();
    if(pauses!=1 || !strstr(out,"Largest program size"))return 51;
    cancel=1;reset("/C",0);memcmd();
    if(pauses!=2 || strstr(out,"Memory summary:"))return 52;
    cancel=0;view_top=16;pauses=0;reset(0,0);memcmd();
    if(pauses!=2 || !strstr(out,"Largest program size"))return 53;
    redirected=1;pauses=0;reset("/C",0);memcmd();
    if(pauses || !strstr(out,"Largest program size"))return 54;
    redirected=view_top=0;view_bottom=24;
    freebytes=WORKSPACE_SIZE-1792;
    reset("/C",0);
    memory_blocks=records;records[0].next=records+1;records[1].size=1024;records[1].bytes=1023;
    strcpy(records[1].name,"BUILD.BAT");records[1].state=2;
    records[0].size=768;records[0].bytes=768;
    strcpy(records[0].name,"TOOL.EXE");records[0].state=1;
    memcmd();
    if(errors || !strstr(out,"    TOOL.EXE         8000-82FF   768 RUN") ||
       !strstr(out,"    BUILD.BAT        9800-9BFF 1,024 W")) return 39;
    if(strstr(out,"TOOL.EXE")>strstr(out,"BUILD.BAT")) return 40;
    if(strstr(out,"\\nNone\\n") || !strstr(out,"\\n\\nMemory summary:\\n\\n")) return 43;
    if(!strstr(out,"Largest program size      0 bytes"))return 44;
    reset(0,0);memcmd();
    if(!strstr(out,"Allocated             1,792") || strstr(out,"Modules using memory:")) return 45;
    if(!strstr(out,"ROM window (shared)   8,192")) return 47;
    locale.thousands=0;reset(0,0);memcmd();
    if(!strstr(out,"Total memory          65536 bytes") || !strstr(out,"Allocated              1792")) return 46;
    memory_blocks=records+1;freebytes=WORKSPACE_SIZE-1024;reset(0,0);memcmd();
    if(!strstr(out,"Largest program size   6119 bytes") || !strstr(out,"Free                   7168"))return 50;
    memory_blocks=records;
    records[0].kind=records[1].kind=MEMORY_BATCH;
    records[0].state=records[1].state=2;strcpy(records[0].name,"parent.bat");strcpy(records[1].name,"build.bat");
    records[1].next=records+2;records[2].size=54;records[2].kind=MEMORY_CONTEXT;records[2].state=2;strcpy(records[2].name,SYSOUT_CALL_STATE);
    batch_image=records+1;reset("/C",0);memcmd();
    if(!strstr(out,"    PARENT.BAT       8000-82FF   768 W")||!strstr(out,"    BUILD.BAT        9800-9BFF  1024 RUN")||!strstr(out,"    Call state       9C00-9C35    54 \\n")||strstr(out,"CALL STATE"))return 48;
    batch_image=records;reset("/C",0);memcmd();
    if(!strstr(out,"    PARENT.BAT       8000-82FF   768 RUN")||!strstr(out,"    BUILD.BAT        9800-9BFF  1024 W")||!strstr(out,"    Call state       9C00-9C35    54 \\n"))return 49;
    records[1].kind=MEMORY_RESIDENT;records[1].state=255;
    strcpy(records[1].name,"LONGFILENAME.EXE");locale.thousands='.';reset("/C",0);memcmd();
    if(!strstr(out,"255 LONGFILENAME.EXE 9800-9BFF 1.024 RES"))return 55;
    records[1].state=1;reset("/C",0);memcmd();
    if(!strstr(out,"  1 LONGFILENAME.EXE 9800-9BFF 1.024 RES"))return 56;
    return 0;
}
`;
fs.writeFileSync('build/test-amount-switches.c', harness);
require('./simulator')('build/test-amount-switches.c', {memory:true});

console.log(
    'PASS full MEM/CHKDSK reports, removed switch rejection, drive arguments and DEL confirmation');
