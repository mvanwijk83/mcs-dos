// Host-generated uint32 oracle, including decimal/word boundaries and locales.
require('./setup');
const fs=require('fs'),{functions}=require('./source');
const values=new Set([0,1,9,10,99,100,255,256,999,1000,65535,65536,16776960,4294967295]);
for(let p=10;p<=1000000000;p*=10)for(let d=-1;d<=1;++d)values.add(p+d);
for(let p=256;p<4294967296;p*=256)for(let d=-1;d<=1;++d)values.add(p+d);
let seed=0x5a17c9e3;
for(let i=0;i<512;++i){seed=(Math.imul(seed,1664525)+1013904223)>>>0;values.add(seed);}
const list=[...values];
const grouped=list.map(v=>v.toLocaleString('en-US'));
fs.writeFileSync('build/test-decimal-format.c',`
#include <string.h>
static unsigned char noseparators;
${functions('decimal')}
static const unsigned long values[]={${list.map(v=>v+'UL').join(',')}};
static const char *const grouped[]={${grouped.map(v=>JSON.stringify(v)).join(',')}};
static const char *const plain[]={${list.map(v=>JSON.stringify(String(v))).join(',')}};
int main(void){
    unsigned int i,j;unsigned char sep,mode;
    char expected[14];const char *actual;
    for(mode=0;mode<2;++mode)for(sep=0;sep<3;++sep){
        noseparators=mode;locale.thousands=sep==0?0:sep==1?',':'.';
        for(i=0;i<sizeof(values)/sizeof(values[0]);++i){
            strcpy(expected,mode||!sep?plain[i]:grouped[i]);
            if(!mode&&sep==2)for(j=0;expected[j];++j)if(expected[j]==',')expected[j]='.';
            actual=decimal(values[i]);
            if(strcmp(actual,expected)||strlen(actual)>13)return 1;
        }
    }
    /* Exhaust the word-arithmetic remainder domain against the independently
     * implemented unsigned formatter already used by the shell's print path. */
    noseparators=1;
    for(i=0;i<10000;++i){
        snprintf(expected,sizeof(expected),"%u",i);
        if(strcmp(decimal(i),expected))return 2;
    }
    return 0;
}
`);
require('./simulator')('build/test-decimal-format.c');
console.log('PASS '+list.length+' uint32 values across grouping modes, decimal/word boundaries and maximum value');
