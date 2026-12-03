// Capacity probes use fresh directory metadata without borrowing EDIT's buffer.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
fs.writeFileSync('build/test-editor-space.c', `
#include <string.h>
#include <stdlib.h>
#define FS_HOST 5
typedef struct Path { char name[17], dir[128]; unsigned char dev; } Path;
struct DirectoryEntry { char name[17]; unsigned int size; };
static unsigned char optionalheader, kind, ready = 1, opened, closed, pos, broken;
static unsigned char mailbox[32], status;
#define CART_MAILBOX mailbox
static unsigned int oldblocks, oldbytes, freeblocks, capacity = 64000, used;
static unsigned char location_file(unsigned char d, const char *s) { return ready; }
static unsigned char location_kind(void) { return kind; }
static unsigned char directory_open(char f, char d) { ++opened; pos = 0; return broken == 1; }
static unsigned char directory_read(char f, struct DirectoryEntry *e) {
    if (broken == 2) return 1;
    if (!pos++) { strcpy(e->name, "VOLUME"); return 0; }
    if (pos == 2) {
        strcpy(e->name, "TEST"); e->size = oldblocks;
        mailbox[28] = oldbytes; mailbox[29] = oldbytes >> 8; return 0;
    }
    e->size = freeblocks; return broken == 3 ? 1 : 2;
}
static void channel_close(unsigned char f) { ++closed; }
static const char *cart_stats(unsigned char line) {
    static char text[8]; unsigned int n = line ? used : capacity, i = 0, j;
    do { text[i++] = '0' + n % 10; n /= 10; } while (n);
    text[i] = 0;
    for (j = 0; j < i / 2; ++j) { char c = text[j]; text[j] = text[i-j-1]; text[i-j-1] = c; }
    return text;
}
static unsigned char cart_status(void) { return status; }
${functions('editspace')}
int main(void) {
    Path p = {"TEST", "", 8};
    freeblocks = 1;
    if (editspace(&p,254) != 1 || editspace(&p,255) != 0) return 1;
    freeblocks = 0; oldblocks = 2;
    if (editspace(&p,508) != 1 || editspace(&p,509) != 0) return 2;
    oldblocks = 0;
    if (editspace(&p,0) != 0) return 3;
    freeblocks = 65535;
    if (editspace(&p,9348) != 1) return 4;
    ready = 0;
    if (editspace(&p,41) != -1 || optionalheader) return 5;
    ready = 1; kind = FS_HOST; opened = 0;
    if (editspace(&p,41) != -1 || opened) return 6;
    kind = 0;
    for (broken = 1; broken <= 3; ++broken) {
        opened = closed = 0; optionalheader = 1;
        if (editspace(&p,41) != -1 || opened != 1 || closed != 1 || optionalheader != 1) return 7;
    }
    broken = optionalheader = 0; p.dev = 0; used = 63990; oldbytes = 100;
    if (editspace(&p,110) != 1 || editspace(&p,111) != 0) return 8;
    oldbytes = 0; used = capacity;
    if (editspace(&p,0) != 1 || editspace(&p,1) != 0) return 9;
    status = 25;
    if (editspace(&p,1) != -1 || optionalheader) return 10;
    return 0;
}
`);
require('./simulator')('build/test-editor-space.c');
console.log('PASS EDIT capacity rounding, replacement space, unknown/error fallback, cartridge byte capacity and quiet-state restoration');
