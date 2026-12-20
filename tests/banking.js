// Exercise production gates with nested services and real mapping writes.
const fs = require('fs');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const gates = fs.readFileSync('src/bank-gates.c', 'utf8').replaceAll('\r\n', '\n');
function gate(name) {
    const start = gates.search(new RegExp('^__noinline [^\\n]*\\b' + name + '\\(', 'm'));
    if (start < 0) throw Error('Missing gate ' + name);
    return gates.slice(start, gates.indexOf('\n}', start) + 2);
}
const macros = gates.slice(gates.indexOf('#define BANK_PUSH'), gates.indexOf('\n__noinline'));
const memory = fs.readFileSync('src/memory.c', 'utf8');
const access = memory.slice(memory.indexOf('__noinline void ram_read'), memory.indexOf('void working_get'));
// The simulator links the same routines into its single code section.
const mapping = fs.readFileSync('src/banking.c', 'utf8').replace('#include "banking.h"', '')
    .replace('#pragma code(bank_switch)', '');
fs.writeFileSync('build/test-banking.c', `
#include "../src/banking.h"
#include "../src/memory.h"
#include <string.h>
#define PATHSIZE 128
#define ABS_PATH_SIZE (PATHSIZE + 3)
#define SYSOUT_PATH_TOO_LONG "Path too long"
${mapping}
#define POKE(a,v) (*(volatile unsigned char *)(a)=(v))
unsigned char ram_byte(const void *src);
${access}
${macros}
typedef struct Path { unsigned char dev; } Path;
typedef struct HostRecord { unsigned char type; } HostRecord;
typedef struct ImageLabel { unsigned char marker; } ImageLabel;
static unsigned char failed, errors;
static volatile unsigned char writeanswer;
typedef unsigned char UByte;
__noinline int bank_ultimate_service(UByte op) {
    if (BANK_CURRENT!=BANK_ULTIMATE || op!=8) failed=53;
    return writeanswer;
}
${gate('ultimate_service')}
__noinline void bank_uctrlcmd(void) {
    if (BANK_CURRENT!=BANK_UCTRL || ultimate_service(8)!=0xe7 || BANK_CURRENT!=BANK_UCTRL) failed=54;
}
${gate('uctrlcmd')}
__noinline unsigned char files_dispatch(unsigned char op);
__noinline unsigned char softiec_reply(unsigned char *data,unsigned int capacity,
                                      unsigned int *length,unsigned char *more);
${gate('native_files')}
${gate('uci_reply')}
__noinline unsigned char softiec_reply(unsigned char *data,unsigned int capacity,
                                      unsigned int *length,unsigned char *more) {
    if (BANK_CURRENT!=BANK_HOST || capacity!=256) failed=49;
    *length=capacity-1;
    *more=1;
    data[0]=writeanswer;
    return writeanswer;
}
__noinline unsigned char files_dispatch(unsigned char op) {
    unsigned char data,more,r;
    unsigned int length;
    if(BANK_CURRENT!=BANK_FILES || op!=0x44) failed=50;
    r=uci_reply(&data,256,&length,&more);
    if(BANK_CURRENT!=BANK_FILES || data!=writeanswer || length!=255 || more!=1) failed=51;
    return r;
}
static char text[] = "banked result";
static void error(const char *s) { ++errors; }
static void filename(const char *s, char *d) { strcpy(d, s); }
__noinline int bank_editspace(const Path *p, unsigned int bytes);
__noinline void bank_editcmd(void);
__noinline unsigned char bank_imagekind(const char *name);
__noinline char *bank_decimal(unsigned long bytes);
__noinline int bank_host_find(const Path *p);
__noinline unsigned char bank_softiec_list(const Path *p, HostRecord *records, unsigned char count, char *names);
__noinline unsigned char bank_path(const char *s, Path *p);
__noinline int bank_preparewrite(const Path *p);
__noinline int bank_batch_return(void);
__noinline int bank_copyfile(unsigned char moving);
__noinline int bank_openwrite(const Path *p, unsigned char type);
__noinline int bank_deletable(const Path *p);
__noinline int bank_output_append(void);
__noinline int bank_makedisk_title(const char *label, const char *id, ImageLabel *title);
__noinline MemoryBlock *bank_memory_alloc(unsigned int size,const char *name,unsigned char kind);
__noinline void bank_memory_release(MemoryBlock *block);
static MemoryBlock allocation;
${gate('memory_alloc')}
${gate('memory_release')}
${gate('editcmd')}
${gate('editspace')}
${gate('imagekind')}
${gate('decimal')}
${gate('host_find')}
${gate('softiec_list')}
${gate('path')}
${gate('preparewrite')}
${gate('batch_return')}
${gate('copyfile')}
${gate('openwrite')}
${gate('deletable')}
${gate('output_append')}
${gate('makedisk_title')}
__noinline unsigned char irq(void) {
    return __asm { php; pla; and #4; sta accu };
}
__noinline MemoryBlock *bank_memory_alloc(unsigned int size,const char *name,unsigned char kind) {
    if(BANK_CURRENT!=BANK_MEMORY||size!=4096||kind!=MEMORY_TEMP||name==text||strcmp(name,text))failed=45;
    allocation.bytes=size;allocation.kind=kind;
    if(imagekind(text)!=237||BANK_CURRENT!=BANK_MEMORY)failed=46;
    return &allocation;
}
__noinline void bank_memory_release(MemoryBlock *block) {
    if(BANK_CURRENT!=BANK_MEMORY||block!=&allocation||block->bytes!=4096)failed=47;
}
__noinline unsigned char cpu_sp(void) {
    return __asm { tsx; stx accu };
}
__noinline int bank_host_find(const Path *p) {
    if (BANK_CURRENT != BANK_HOST || p->dev != 29) failed = 1;
    return -12345;
}
__noinline char *bank_decimal(unsigned long bytes) {
    Path p = {29};
    if (BANK_CURRENT != BANK_VOLUME || bytes != 0x12345678UL) failed = 2;
    if (host_find(&p) != -12345 || BANK_CURRENT != BANK_VOLUME) failed = 3;
    return text;
}
__noinline unsigned char bank_imagekind(const char *name) {
    if (BANK_CURRENT != BANK_MOUNT || name != text) failed = 4;
    if (decimal(0x12345678UL) != text || BANK_CURRENT != BANK_MOUNT) failed = 5;
    return 237;
}
__noinline void bank_editcmd(void) {
    Path p = {29};
    HostRecord r = {73};
    if (BANK_CURRENT != BANK_EDITOR) failed = 6;
    if (imagekind(text) != 237 || BANK_CURRENT != BANK_EDITOR) failed = 7;
    if (softiec_list(&p, &r, 191, text) != 233 || BANK_CURRENT != BANK_EDITOR) failed = 13;
    if (!path(text, &p) || p.dev != 22 || BANK_CURRENT != BANK_EDITOR) failed = 15;
}
__noinline unsigned char bank_softiec_list(const Path *p, HostRecord *records, unsigned char count, char *names) {
    if (BANK_CURRENT != BANK_SOFTIEC || p->dev != 29 || records->type != 73 ||
        count != 191 || names != text) failed = 14;
    return 233;
}
__noinline unsigned char bank_path(const char *s, Path *p) {
    if (BANK_CURRENT != BANK_NAV || s == text || strcmp(s, text)) failed = 16;
    if (imagekind(text) != 237 || BANK_CURRENT != BANK_NAV) failed = 17;
    p->dev = 22;
    return 1;
}
__noinline int bank_batch_return(void) {if(BANK_CURRENT!=BANK_CALL)failed=35;return writeanswer;}
__noinline int bank_preparewrite(const Path *p) {
    if (BANK_CURRENT != BANK_FILEMGMT || p->dev != 29) failed = 19;
    return writeanswer;
}
__noinline int bank_copyfile(unsigned char moving) {
    if (BANK_CURRENT != BANK_TRANSFER || moving != 1) failed = 22;
    return writeanswer;
}
__noinline int bank_openwrite(const Path *p, unsigned char type) {
    if (BANK_CURRENT != BANK_FILEMGMT || p->dev != 29 || type != 73) failed = 25;
    if (imagekind(text) != 237 || BANK_CURRENT != BANK_FILEMGMT) failed = 26;
    return writeanswer;
}
__noinline int bank_deletable(const Path *p) {
    if (BANK_CURRENT != BANK_FILEMGMT || p->dev != 29) failed = 27;
    return writeanswer;
}
__noinline int bank_output_append(void) {
    if (BANK_CURRENT != BANK_TRANSFER) failed = 30;
    return writeanswer;
}
__noinline int bank_makedisk_title(const char *label, const char *id, ImageLabel *title) {
    if (BANK_CURRENT != BANK_STORAGE || label != text || id != text+2 || title->marker != 73) failed = 31;
    if (imagekind(text) != 237 || BANK_CURRENT != BANK_STORAGE) failed = 32;
    return writeanswer;
}
__noinline int bank_editspace(const Path *p, unsigned int bytes) {
    if (BANK_CURRENT != BANK_VOLUME || p->dev != 29 || bytes != 9348) failed = 43;
    return (int)writeanswer - 1;
}
int main(void) {
    unsigned char i, j, k, sp, disabled;
    char longname[ABS_PATH_SIZE+1], hidden[128], visible[128];
    Path p;
    ImageLabel title={73};
    memset(longname, 'x', ABS_PATH_SIZE); longname[ABS_PATH_SIZE] = 0;
    for (i = 0; i < 2; ++i) {
        if (i) { __asm { sei } } else { __asm { cli } }
        disabled = irq();
        for (j = 0; j < 3; ++j) {
            bank_leave(j == 0 ? BANK_NONE : j == 1 ? BANK_BOOT : BANK_MOUNT);
            sp = cpu_sp();
            for (k = 0; k < 100; ++k) editcmd();
            writeanswer=0xe7;
            uctrlcmd();
            if(native_files(0x44)!=0xe7)return 52;
            p.dev = 29;
            if(memory_alloc(4096,text,MEMORY_TEMP)!=&allocation)return 48;
            memory_release(&allocation);
            for (writeanswer = 0; writeanswer < 3; ++writeanswer)
                if (editspace(&p,9348) != (int)writeanswer - 1) return 44;
            writeanswer = 0;
            if (batch_return()) return 36;
            if (preparewrite(&p)) return 20;
            if (copyfile(1)) return 23;
            if (openwrite(&p,73) || deletable(&p)) return 28;
            if (output_append() || makedisk_title(text,text+2,&title)) return 33;
            writeanswer = 1;
            if (!batch_return()) return 37;
            if (!preparewrite(&p)) return 21;
            if (!copyfile(1)) return 24;
            if (!openwrite(&p,73) || !deletable(&p)) return 29;
            if (!output_append() || !makedisk_title(text,text+2,&title)) return 34;
            memset(visible, 'p', 127); visible[127] = 0;
            ram_string(hidden, visible);
            if (!ram_equal(hidden, visible)) return 38;
            visible[126] = 'q';
            if (ram_equal(hidden, visible)) return 39;
            ram_read(visible, hidden, sizeof(hidden));
            if (!ram_equal(hidden, visible)) return 40;
            if (ram_equal(hidden, "")) return 41;
            hidden[0] = 0;
            if (!ram_equal(hidden, "")) return 42;
            errors = 0;
            if (path(longname, &p) || errors != 1) return 18;
            if (failed) return failed;
            if (BANK_CURRENT != (j == 0 ? BANK_NONE : j == 1 ? BANK_BOOT : BANK_MOUNT)) return 8;
            if (*(volatile unsigned char *)0xde02 != (j == 0 ? 4 : 7)) return 9;
            if (j && *(volatile unsigned char *)0xde00 != BANK_CURRENT) return 10;
            if (*(volatile unsigned char *)1 != 0x36 || irq() != disabled) return 11;
            if (cpu_sp() != sp) return 12;
        }
    }
    return 0;
}
`);
execFileSync(tool('oscar64', 'oscar64'),
    ['-n', '-Os', '-Oo', '-e', '-o=build/test-banking.prg', 'build/test-banking.c'],
    {stdio: 'inherit', windowsHide: true, timeout: 120000});
console.log('PASS nested bank gates, byte/word/pointer returns, RAM-under-ROM access, mapping, IRQ state and CPU stack balance');
