// Check PETSCII labels, moving columns, and clearing digits after numbers shrink.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
fs.writeFileSync('build/test-editor-status.c', `
#include <stdio.h>
#include <string.h>
static unsigned char cells[1000];
static unsigned int screenbase,editcap=9127,editlen;
#define POKE(a,v) cells[a]=(v)
${functions('editposition')}
static unsigned char matches(const unsigned char *text, unsigned char n) {
    unsigned char i;
    if(cells[960]!=245||cells[999]!=246)return 0;
    for (i=1;i<24;++i) {
        unsigned char c=i<n-1?text[i]:32;
        if(c>=64&&c<96)c-=64;
        if(cells[960+i]!=(c|128))return 0;
    }
    for (i=24;i<39;++i) if (cells[960+i]!=221) return 0;
    return 1;
}
int main(void) {
    static const unsigned char one[]=" Ln 1 Col 1    Free:9127";
    static const unsigned char two[]=" Ln 12 Col 24  Free:995";
    static const unsigned char three[]=" Ln 127 Col 8  Free:0";
    static const unsigned char wide[]=" Ln 1000 Col 1000 F:7129";
    memset(cells,221,sizeof(cells));
    cells[960]=245;cells[999]=246;
    editposition(1,1); if (!matches(one,sizeof(one))) return 1;
    editlen=8132;
    editposition(12,24); if (!matches(two,sizeof(two))) return 2;
    editlen=editcap;
    editposition(127,8); if (!matches(three,sizeof(three))) return 3;
    editlen=1998;
    editposition(1000,1000); if (!matches(wide,sizeof(wide))) return 5;
    editlen=0;
    editposition(1,1); if (!matches(one,sizeof(one))) return 4;
    return 0;
}
`);
require('./simulator')('build/test-editor-status.c', {petscii:true});
console.log('PASS unpadded Ln/Col, Free and compact F counters, shrinking counters and preserved status hint');
