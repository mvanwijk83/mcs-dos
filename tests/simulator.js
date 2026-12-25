// Compile production extracts with the same compiler used for the shell.
// Oscar64 -e exits unsuccessfully when main returns a nonzero test result.
const {tool} = require('./setup');
const {execFileSync} = require('child_process');
const fs = require('fs');
const {constant} = require('./source');
/** Compile and execute the C fixture at source; a nonzero fixture result fails the suite. */
module.exports = function simulate(source, options = {}) {
    const support = fs.readFileSync('src/c64-support.c', 'utf8');
    // Include the actual production helpers, while leaving disk/screen I/O mocked.
    // Load the real arena declarations before defining the flat-RAM access macros.
    const helpers = (options.memory ? '#include "../src/memory.h"\n' : '') +
        '#include "../src/sysout.h"\n#ifndef PATHSIZE\n#define PATHSIZE 128\n#endif\n#define ram_read(d,s,n) memcpy(d,s,n)\n#define ram_string(d,s) strcpy(d,s)\n#define ram_equal(a,b) (!strcmp(a,b))\n#define ram_byte(p) (*(unsigned char *)(p))\n#define fixture_mount_get(i,p) memcpy(p,&mounts[i],sizeof(*(p)))\n#define working_get(d,p) strcpy(p,working[location_index(d)])\n#define working_set(d,p) strcpy(working[location_index(d)],p)\n#define working_clear(d) (working[location_index(d)][0]=0)\n#include <string.h>\n#include <ctype.h>\n#include <stdarg.h>\n' +
        fs.readFileSync('src/storage.h', 'utf8').split('\n').filter(s => s.startsWith('#define DRIVE_')).join('\n') + '\n' +
        'typedef const char *StringPtr;\n' +
        support.slice(support.indexOf('char *strpbrk('), support.indexOf('void screen_reverse(')) +
        support.slice(support.indexOf('int vsnprintf('));
    const input = source.replace(/\.c$/, '-oscar.c');
    const mounts = options.mount ? '' : '\n#define mount_active(d) 0\n#define mount_geometry(d) 0\n#define mount_guard(p) 1\n#define mount_select(d,p) 1\n#define mountcmd(o) ((void)0)\n#define makediskcmd() ((void)0)\n#define mount_reset() ((void)0)\n#define mount_restore() ((void)0)\n#define mount_invalidate() ((void)0)\n#define imagetype(n,t) typename(t)\n#define imagekind(n) 0\n#define imageformat(k) ""\n#define softiec_mount(p,d,u) 0\n';
    let regional = options.regional ? '' : '\n#include "../src/datetime.h"\nLocaleFormat locale={2,44,46,45,58,1};\nchar locale_code[7];\nunsigned char dir_dates,clockkind,clockdevice;\nDateTime boot_time;\nvoid file_timestamp(const char *n,unsigned char native) {}\nvoid clockcmd(unsigned char t,const char *s) {}\nvoid nlscmd(void) {}\nvoid locale_startup(void) {}\n';
    if (options.timestamp) regional = regional.replace('void file_timestamp(const char *n,unsigned char native) {}', '');
    else if (!options.regional) regional += '\nvoid timestamp_entry(const char *n,unsigned char t,unsigned char k,unsigned long b,unsigned char known) {}\n';
    const subst = options.subst ? '' : '\n#include "../tests/subst-fixture.h"\n';
    let fixture = fs.readFileSync(source, 'utf8').replace(/\bmount_get\(/g, 'fixture_mount_get(');
    if (!options.keepBss) fixture = fixture.replace(/^#pragma bss.*$/gm, '');
    if (!options.subst) fixture = fixture.replaceAll('.logical', '.dev').replaceAll('->logical', '->dev');
    fs.writeFileSync(input, helpers + mounts + regional + subst + '\nstatic unsigned char directory_locks[' + Math.ceil(constant('MAXFILES') / 8) + '];\n#define CBM_A_RO 1\n#define CBM_A_RW 3\n#include "../src/dir-filter.h"\n' + fixture);
    execFileSync(tool('oscar64', 'oscar64'),
        ['-n', '-Os', ...(options.outline === false ? [] : ['-Oo']),
         ...(options.petscii ? ['-psci'] : []), '-e', '-o=' + source.replace(/\.c$/, '.prg'), input],
        {stdio: 'inherit', windowsHide: true, timeout: 120000});
};
