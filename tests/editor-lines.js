// Exercise production storage and row insertion against the real user allocator.
require('./setup');
const fs = require('fs');
const {functions} = require('./source');
const code = `
#include <string.h>
#include <ctype.h>
#pragma heapsize(0)
#pragma stacksize(2048)
#pragma region(fixturestack, 0xc800, 0xd000, , , {stack})
${fs.readFileSync('src/memory.h', 'utf8').split('void ram_read(')[0]}
#endif
#define EDITROWS 24
static char editbuf[960], text[40];
static MemoryBlock *editextra;
static unsigned int editrows, editview, screenbase;
static unsigned char cells[1000];
#define POKE(a,v) cells[a] = (v)
${functions('memory_start', 'memory_alloc', 'memory_release', 'memory_largest',
            'memory_free', 'editrow', 'editgrow', 'editinsert', 'renderedit')}
MemoryBlock *memory_blocks;
#define CBM_T_SEQ 3
typedef struct Path { char name[17]; unsigned char dev; } Path;
static Path p1 = {"TEST", 8};
static struct { unsigned char type; } files[1] = {{CBM_T_SEQ}};
static unsigned char io[256], cachevalid, editprompt, errors, badwrite, crlf, failread;
static unsigned int source_rows, readpos, writepos, measured;
static unsigned char errorlevel, copysuppress, opens, closes, frames, prompts;
static unsigned char answer = 1, failure, attempts, retrykey = 'Q';
static unsigned char names, inputs, declines = 1, probes, fullnew;
static int space = -1;
#define CH_STOP 3
static int editspace(const Path *p, unsigned int bytes) { ++probes; measured = bytes; return fullnew && !strcmp(p->name, "OTHER") ? 0 : space; }
static int getch(void) { ++prompts; return retrykey; }
static void editframe(void) { ++frames; }
static char line[128];
#define LINE 128
static int reserved_device(const char *s) { return 0; }
static int findfile(const Path *p) { return 0; }
static int openreadtype(const Path *p, unsigned char f, unsigned char t) { return 1; }
/* Generate full-width rows independently of the editor's storage representation. */
static int readio(unsigned char f, unsigned char *dst, unsigned int size)
{
    unsigned int n = 0, stride = crlf ? 42 : 41, offset;
    if (failread && readpos >= 1024) return -1;
    while (n < size && readpos < source_rows * stride) {
        offset = readpos++ % stride;
        dst[n++] = offset < 40 ? 'A' : offset == 40 ? 13 : 10;
    }
    return n;
}
static void channel_close(unsigned char f) { if (f == 3) ++closes; }
static void error(const char *s) { ++errors; errorlevel = 1; }
static void say(const char *s) { ++errors; }
static unsigned char fullanswer = 1;
static int yesno(const char *s) { return !strcmp(s, SYSOUT_EDIT_DISK_FULL) ? fullanswer : answer; }
static void editstatus(void) {}
static void editsaving(void) {}
static void outs(const char *s) {}
static int input(char *s, unsigned int n, unsigned char m) {
    ++inputs;
    if (!names) return 0;
    --names;
    strcpy(s, names ? "EXISTING" : "OTHER");
    return 1;
}
static int editpath(const char *s) { strcpy(p1.name, s); return 1; }
static int preparewrite(const Path *p) {
    ++attempts;
    if (failure == 4 && attempts == 1) { errorlevel = 1; return 0; }
    if (failure == 5 && attempts <= declines) return 0;
    return 1;
}
static int openwrite(const Path *p, unsigned char t) {
    ++opens; writepos = 0;
    if (failure == 1 && attempts == 1) { errorlevel = 1; return 0; }
    return 1;
}
/* Check serialized bytes rather than reconstructing the editor's rows. */
static int channel_write(unsigned char f, const void *src, unsigned int n)
{
    unsigned int i;
    if (failure == 2 && attempts == 1) return n - 1;
    for (i = 0; i < n; ++i)
        if (((const char *)src)[i] != (writepos++ % 41 < 40 ? 'A' : 13)) badwrite = 1;
    return n;
}
static int diskstatus(unsigned char d, unsigned char m) { return failure == 3 && attempts == 1 ? 25 : 0; }
${functions('editload', 'editsave')}

/* Check every cell, including padding and row boundaries. */
static int row(unsigned int n, char value)
{
    unsigned char i;
    ram_read(text, editrow(n), 40);
    for (i = 0; i < 40; ++i)
        if (text[i] != value) return 0;
    return 1;
}
int main(void)
{
    MemoryBlock *batch;
    unsigned int capacity, free, i;
    static const unsigned char petscii[6] = {32, 65, 193, 96, 160, 255};
    static const unsigned char screen_codes[6] = {32, 1, 65, 32, 96, 127};
    memset(editbuf, ' ', sizeof(editbuf));
    editrows = EDITROWS;
    memset(editrow(0), 'A', 40);
    memset(editrow(1), 'B', 40);
    if (!editinsert(1) || !row(0, 'A') || !row(1, ' ') || !row(2, 'B') || editextra)
        return 1;
    memset(editrow(23), 'Z', 40);
    if (!editinsert(23) || !editextra || !row(23, ' ') || !row(24, 'Z')) return 2;
    capacity = editrows;
    if (capacity != 228 || !editgrow(capacity - 1) || editgrow(capacity)) return 3;
    memset(editrow(capacity - 1), 'Q', 40);
    if (!row(capacity - 1, 'Q')) return 39;
    if (editinsert(0)) return 40;
    if (!row(0, 'A')) return 41;
    if (!row(capacity - 1, 'Q')) return 42;
    memset(editrow(capacity - 1), ' ', 40);
    if (!editinsert(0) || !row(0, ' ') || !row(1, 'A') || !row(25, 'Z')) return 5;
    memory_release(editextra);
    editextra = (MemoryBlock *)0;
    editrows = EDITROWS;
    batch = memory_alloc(4000, "BATCH", MEMORY_BATCH);
    memset((void *)memory_start(batch), 'X', 4000);
    free = memory_free();
    if (!editgrow(24) || editrows >= capacity) return 6;
    if (*(char *)memory_start(batch) != 'X' || *((char *)memory_start(batch) + 3999) != 'X')
        return 7;
    memory_release(editextra);
    if (memory_free() != free) return 8;
    editextra = (MemoryBlock *)0;
    editrows = EDITROWS;
    memory_release(batch);
    batch = memory_alloc(memory_largest(), "FULL", MEMORY_BATCH);
    memset(editbuf + 920, 'Z', 40);
    if (editgrow(24) || editinsert(0) || !row(23, 'Z')) return 9;
    memory_release(batch);
    source_rows = 228;
    if (!editload() || !row(227, 'A') || errors) return 10;
    editsave();
    if (badwrite || writepos != 228 * 41) return 11;
    memory_release(editextra);
    source_rows = 130; readpos = 0; crlf = 1;
    if (!editload() || !row(129, 'A') || !row(130, ' ')) return 12;
    editsave();
    if (badwrite || writepos != 130 * 41) return 13;
    memory_release(editextra);
    source_rows = 229; readpos = 0; crlf = 0;
    if (editload() || errors != 1 || memory_free() != WORKSPACE_SIZE) return 14;
    source_rows = 130; readpos = 0; failread = 1;
    if (editload() || errors != 2 || memory_free() != WORKSPACE_SIZE) return 15;
    editextra = (MemoryBlock *)0; editrows = EDITROWS; editview = 0;
    memset(editbuf, ' ', sizeof(editbuf));
    memset(cells, 85, sizeof(cells));
    memcpy(editbuf, petscii, 6);
    editbuf[22 * 40] = 66;
    renderedit();
    for (i = 0; i < 6; ++i) if (cells[40 + i] != screen_codes[i]) return 16;
    if (cells[920] != 2) return 17;
    for (i = 0; i < 40; ++i) if (cells[i] != 85 || cells[960 + i] != 85) return 18;
    editview = 1; editbuf[23 * 40] = 67;
    renderedit();
    if (cells[40] != 32 || cells[920] != 3) return 19;
    if (!editgrow(122)) return 20;
    editview = 100;
    *editrow(100) = 68; *editrow(122) = 69;
    renderedit();
    if (cells[40] != 4 || cells[920] != 5) return 21;
    memory_release(editextra);
    /* Capacity refusal leaves both the buffer and the destination untouched. */
    editextra = (MemoryBlock *)0; editrows = EDITROWS;
    memset(editbuf, ' ', sizeof(editbuf)); memset(editbuf, 'A', 40);
    space = 0; attempts = opens = 0; answer = 1;
    if (!editsave() || attempts || opens || measured != 41 || !row(0, 'A')) return 50;
    fullanswer = 0;
    if (editsave() || attempts || opens || !row(0, 'A')) return 60;
    answer = 0;
    /* Declining the initial save confirmation also performs no I/O. */
    if (editsave() || opens) return 51;
    answer = 1; space = -1; retrykey = 'R';
    memset(editbuf, 'A', 8 * 40); /* Force both a full batch and a final flush. */
    /* Open, short write, close status, and preparation failures all retry. */
    for (failure = 1; failure <= 4; ++failure) {
        attempts = opens = closes = frames = prompts = 0;
        if (editsave() || attempts != 2 || frames != 1 || prompts != 1 ||
            writepos != 8 * 41 || badwrite || errorlevel || copysuppress || !row(0, 'A')) return 52 + failure;
        if (closes != (failure == 2 || failure == 3 ? 2 : 1)) return 57;
    }
    failure = 2; retrykey = 'Q'; attempts = opens = closes = frames = prompts = 0;
    if (editsave() || attempts != 1 || frames != 1 || prompts != 1 || !row(0, 'A')) return 58;
    failure = 5; attempts = opens = frames = prompts = 0;
    if (editsave() || opens || frames || prompts) return 59;
    /* Decline two replacements, then save as a new name without losing text. */
    strcpy(p1.name, "TEST"); declines = names = 2;
    attempts = opens = inputs = probes = 0;
    if (editsave() || attempts != 3 || opens != 1 || inputs != 2 || probes != 3 ||
        strcmp(p1.name, "OTHER") || measured != 8 * 41 || writepos != 8 * 41 ||
        !row(0, 'A') || badwrite || errorlevel || copysuppress) return 61;
    /* A new filename receives its own space check before any write. */
    strcpy(p1.name, "TEST"); declines = names = fullnew = fullanswer = 1;
    attempts = opens = inputs = probes = 0;
    if (!editsave() || attempts != 1 || opens || inputs != 1 || probes != 2 ||
        strcmp(p1.name, "OTHER") || measured != 8 * 41 || !row(0, 'A')) return 62;
    return 0;
}`;
fs.writeFileSync('build/test-editor-lines.c', code);
require('./simulator')('build/test-editor-lines.c');
console.log('PASS editor overflow, insertion, batch memory, full-capacity/CRLF load and exact saves, overflow/read failure cleanup and viewport/PETSCII rendering, full-disk continuation, save retries and overwrite-to-save-as');
