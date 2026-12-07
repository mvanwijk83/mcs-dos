require('./setup');
const fs = require('fs'), {crc} = require('./easyflash-image');
const source = fs.readFileSync('src/easyflash/journal.h', 'utf8');
const implementation = source.slice(source.indexOf('static const unsigned int crc_table'),
    source.indexOf('static unsigned char get'));
const range = source.match(/static unsigned int flashcrc\([^]*?\n}/)[0];
const record = source.match(/static unsigned int recordcrc\([^]*?\n}/)[0];
const finish = source.match(/static void finishrecord\([^]*?\n}/)[0];
const fixtures = [
    Buffer.from('123456789'), Buffer.from(Array.from({length: 256}, (_, i) => i)),
    Buffer.alloc(1024, 255), require('../scripts/petscii')(fs.readFileSync('disk-content/readme.txt', 'utf8'))
];
let declarations = '', checks = '';
fixtures.forEach((b, i) => {
    declarations += 'static const unsigned char data' + i + '[]={' + [...b].join(',') + '};\n';
    checks += '    c = 65535;\n' +
              '    for (i = 0; i < sizeof(data' + i + '); ++i)\n' +
              '        c = crcbyte(c, data' + i + '[i]);\n' +
              '    if (c != ' + crc(b) + ')\n        return ' + (i + 1) + ';\n';
});
const harness = `
#include "../src/cart-protocol.h"
static unsigned char block[64];
static unsigned char flash[512];
static volatile unsigned int seeds[]={0,65535,4660,43981,255,65280};
#define FLASH_BUFFER block
static void flashblock(unsigned char bank,unsigned char page,unsigned char offset){
    unsigned int at=(unsigned int)(page&31)*256+(offset&192);
    memcpy(block,flash+at,64);
}
${implementation}
${range}
static unsigned char entry[40], failed, error, target;
static unsigned int data_crc, cursor, writebase;
#define HEADER 40U
static void put(unsigned int at,unsigned char value){flash[at]=value;}
static void putword(unsigned int at,unsigned int value){put(at,value);put(at+1,value>>8);}
static unsigned char get(unsigned char side,unsigned int at){return flash[at];}
${record}
${finish}
${declarations}
/* Compare production CRC steps with an independent host result for each byte vector. */
int main(void)
{
    unsigned int c, i, j, at, n;
${checks}
    /* Exercise the complete cache block, nonzero offsets and empty ranges. */
    for(i=0;i<64;++i)block[i]=i;
    c=65535;for(i=0;i<64;++i)c=crcbyte(c,block[i]);
    if(crcblock(65535,0,64)!=c)return 20;
    c=65535;for(i=17;i<64;++i)c=crcbyte(c,block[i]);
    if(crcblock(65535,17,47)!=c)return 21;
    if(crcblock(65535,0,0)!=65535)return 22;
    for(i=0;i<512;++i)flash[i]=(i*73+19)&255;
    for(j=0;j<6;++j)for(at=0;at<320;at+=31)for(n=0;n<160;n+=17){
        c=seeds[j];for(i=0;i<n;++i)c=crcbyte(c,flash[at+i]);
        if(flashcrc(56,128,at,n,seeds[j])!=c)return 23;
    }
    /* Metadata CRC updates interleaved with writes must survive optimization. */
    for(j=0;j<6;++j){
        memset(entry,0,sizeof(entry));
        for(i=0;i<17;++i)entry[i]='A'+i;
        writebase=31+j*19;cursor=writebase+HEADER+23;
        data_crc=65535;failed=error=target=0;
        for(i=writebase+HEADER;i<cursor;++i){flash[i]=i;data_crc=crcbyte(data_crc,flash[i]);}
        finishrecord(j,1,255,writebase+HEADER,23);
        if(failed||error||flash[writebase+31]!=165)return 24;
        c=65535;
        for(i=writebase+HEADER;i<cursor;++i)c=crcbyte(c,flash[i]);
        for(i=0;i<26;++i)c=crcbyte(c,entry[i]);
        for(i=28;i<31;++i)c=crcbyte(c,entry[i]);
        for(i=32;i<40;++i)c=crcbyte(c,entry[i]);
        if(flash[writebase+26]!=(unsigned char)c||flash[writebase+27]!=(c>>8))return 25;
    }
    return 0;
}
`;
fs.writeFileSync('build/test-journal-crc.c', harness);
require('./simulator')('build/test-journal-crc.c');
console.log('PASS production CRC against independent reference vectors');
