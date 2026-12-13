// Inject device failures into the production CLOSE and publication paths.
require('./setup');
const fs = require('fs');
const src = fs.readFileSync('src/native-state.h','utf8') + fs.readFileSync('src/native-files.c','utf8');
function section(first,last) {
    const start = src.indexOf(first), end = src.indexOf(last,start);
    if (start<0 || end<0) throw Error(first);
    return src.slice(start,end);
}
fs.writeFileSync('build/test-native-recovery.c', `
#include <string.h>
#include <stdio.h>
typedef struct Path {unsigned char dev; char name[17],dir[128];} Path;
${section('typedef unsigned char Byte','typedef struct FileState')}
static Byte cachevalid, attempt, fault, rollback, cleanup, status, warned;
static char fmtbuf[160], old[17], fresh[17];
#define SYSOUT_COPY_CON_RECOVER "%s %s"
static void consoleout(const char *text) { warned=!strcmp(text,"BACK STAGE"); }
static Byte location_file(Byte dev,const char *dir) { return 1; }
static Byte rename_stage(Byte dev,const char *from,const char *to) {
    ++attempt;
    if (attempt==fault || (attempt==3 && rollback)) return PUBLISH;
    if (!strcmp(old,from)) strcpy(old,to);
    else if (!strcmp(fresh,from)) strcpy(fresh,to);
    else return MISSING;
    return OK;
}
static Byte scratch(Path *p) {
    if (cleanup) return 0;
    if (!strcmp(old,p->name)) old[0]=0;
    else if (!strcmp(fresh,p->name)) fresh[0]=0;
    else return 0;
    return 1;
}
static void channel_abort(Byte f) {}
static void channel_close(Byte f) {}
static Byte device_error(Byte dev,Byte fallback) {return status;}
${section('static Byte publish(', '/* APPEND')}
${section('static Byte close_file(', '/* A streamed')}
static Stream s;
static void setup(void) {
    memset(&s,0,sizeof(s));
    s.path.dev=8;s.writing=s.id=1;s.channel=3;
    strcpy(old,"FILE");strcpy(fresh,"STAGE");
    strcpy(s.target,old);strcpy(s.path.name,fresh);strcpy(s.backup,"BACK");
    attempt=fault=rollback=cleanup=status=warned=0;
}
int main(void) {
    setup();
    if (close_file(&s,1) || old[0] || strcmp(fresh,"FILE") || s.id) return 1;
    setup();status=FULL;
    if (close_file(&s,1)!=FULL || attempt || fresh[0] || strcmp(old,"FILE")) return 2;
    setup();fault=1;
    if (close_file(&s,1)!=PUBLISH || fresh[0] || strcmp(old,"FILE")) return 3;
    setup();fault=2;
    if (close_file(&s,1)!=PUBLISH || attempt!=3 || fresh[0] || strcmp(old,"FILE")) return 4;
    setup();fault=2;rollback=1;
    if (close_file(&s,1)!=PUBLISH || !warned || strcmp(old,"BACK") || strcmp(fresh,"STAGE")) return 5;
    setup();cleanup=1;
    if (close_file(&s,1)!=PUBLISH || strcmp(old,"BACK") || strcmp(fresh,"FILE")) return 6;
    setup();s.failed=WRITEERR;status=FULL;
    if (close_file(&s,1)!=WRITEERR || attempt || fresh[0] || strcmp(old,"FILE")) return 7;
    return 0;
}
`);
require('./simulator')('build/test-native-recovery.c');
console.log('PASS native late close, failed renames, rollback, recovery names, cleanup and first error');
