// Optional DIR header lookup must stay quiet and restore normal error reporting.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
const harness = `
static char volume[17]="TEST", diskid[3];
static unsigned char io[256], idoff=10, ox, optionalheader, redirected, outputcol;
static unsigned char ready, ids, errors, failures, editprompt, transfer_errors, errorlevel;
static const char *message;
static unsigned char rootmetadata(unsigned char d,char *name,char *id) { return 0; }
static void consoleout(const char *s) { ++errors; message=s; }
static void consoleline(void) {}
static void screen_reverse(int enable) {}
static void clear(void) {}
static void outs(const char *s) { if(strstr(s,"Disk ID"))++ids;outputcol=1; }
static void newline(void) { outputcol=ox=0; }
static void uppername(const char *s,char *d) { strcpy(d,s); }
static const char *drivename(unsigned char d) { return "8"; }
static void print(const char *fmt,...) { if(!strcmp(fmt,SYSOUT_DISK_ID_HEADER))++ids; }
${functions('error')}
static unsigned char bam(unsigned char d) {
    if (!ready) { ++failures; error("Unavailable ID"); return 0; }
    io[10]='m';io[11]='c';return 1;
}
${functions('volumeheader')}
int main(void) {
    errorlevel=7;
    volumeheader(8);
    if(errors || ids || failures!=1 || optionalheader || errorlevel!=7)return 1;
    redirected=1;error("Normal error");
    if(errors!=1 || redirected!=1 || errorlevel!=1)return 2;
    ready=1;volumeheader(8);
    if(ids!=1 || strcmp(diskid,"MC") || optionalheader || errors!=1)return 3;
    volumeheader(0);
    if(ids!=1 || optionalheader || failures!=1)return 4;
    transfer_errors=1;error(SYSOUT_PARTITION_NOT_FOUND);
    if(strcmp(message,SYSOUT_PATH_NOT_FOUND)||transfer_errors!=2)return 5;
    error(SYSOUT_DIRECTORY_NOT_FOUND);
    if(strcmp(message,SYSOUT_PATH_NOT_FOUND))return 6;
    error(SYSOUT_INVALID_FILE_NAME);
    if(strcmp(message,SYSOUT_INVALID_FILE_NAME))return 7;
    transfer_errors=0;error(SYSOUT_PARTITION_NOT_FOUND);
    if(strcmp(message,SYSOUT_PARTITION_NOT_FOUND))return 8;
    return 0;
}
`;
fs.writeFileSync('build/test-optional-diskid.c', harness);
require('./simulator')('build/test-optional-diskid.c');
console.log('PASS optional disk-ID failure is quiet, successful ID survives, normal errors restored');
