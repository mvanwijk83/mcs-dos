// Check PETSCII labels, moving columns, and clearing digits after numbers shrink.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
fs.writeFileSync('build/test-editor-status.c', `
#include <stdio.h>
#include <string.h>
static unsigned char cells[1000];
static unsigned int screenbase;
#define POKE(a,v) cells[a]=(v)
${functions('editposition')}
static unsigned char matches(const unsigned char *text, unsigned char n) {
    unsigned char i;
    if(cells[960]!=245||cells[999]!=246)return 0;
    for (i=1;i<24;++i) if (cells[960+i]!=(i<n?text[i]:160)) return 0;
    for (i=24;i<39;++i) if (cells[960+i]!=221) return 0;
    return 1;
}
int main(void) {
    static const unsigned char one[]={160,204,142,160,177,160,195,143,140,160,177};
    static const unsigned char two[]={160,204,142,160,177,178,160,195,143,140,160,178,180};
    static const unsigned char three[]={160,204,142,160,177,178,183,160,195,143,140,160,184};
    memset(cells,221,sizeof(cells));
    cells[960]=245;cells[999]=246;
    editposition(1,1); if (!matches(one,sizeof(one))) return 1;
    editposition(12,24); if (!matches(two,sizeof(two))) return 2;
    editposition(127,8); if (!matches(three,sizeof(three))) return 3;
    editposition(9128,9128);
    editposition(1,1); if (!matches(one,sizeof(one))) return 4;
    return 0;
}
`);
require('./simulator')('build/test-editor-status.c', {petscii:true});
console.log('PASS unpadded Ln/Col, variable Col position, shrinking counters and preserved status hint');
