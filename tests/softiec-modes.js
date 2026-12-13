// Capability detection and the boundary between IEC partitions and native UCI.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
fs.writeFileSync('build/test-softiec-modes.c', `
#include <string.h>
static unsigned int ultimatebase=0xde1c;
static unsigned char mode, writes, probes, packets[8], sent, aborted;
static unsigned char available=1, shortwrite, more_reply, failed_reply, badpath;
static unsigned char io[256];
static char workspace[1100], statusbuf[80], selected[128], nativepath[512];
static unsigned char statuschannel(unsigned char d){return available?15:0;}
static int channel_write(unsigned char f,const void *p,unsigned int n){
    const unsigned char *b=p;
    ++probes;
    /* Accept either compiler case encoding for the command letters. */
    if(n!=5 || (b[0]&127)!=71 || b[1]!=45 || (b[2]&127)!=80 || b[3] || b[4]!=13)
        if(n!=5 || (b[0]&127)!=103 || b[1]!=45 || (b[2]&127)!=112 || b[3] || b[4]!=13)return 0;
    return shortwrite?4:5;
}
static int channel_read(unsigned char f,void *p,unsigned int n){
    unsigned char *b=p;
    memset(b,0,n);
    if(mode==0){memcpy(b,"31,SYNTAX ERROR,00,00",20);return 20;}
    b[30]=13;
    if(mode==2){b[1]=1;memcpy(b+3,"/Temp/",6);b[27]=255;}
    if(mode==3)return 30;
    if(mode==4)b[30]=0;
    if(mode==5)b[9]=42;
    return 31;
}
static void poke(unsigned int a,unsigned char v){++writes;if(a==ultimatebase+1)packets[sent++]=v;else if(v==4)++aborted;}
#define POKE(a,v) poke(a,v)
${functions('softiec_model')}
static unsigned char desired;
static unsigned char drivemodel(unsigned char d,unsigned char r){return desired;}
static unsigned char host_select(unsigned char d,const char *p,unsigned char m){strcpy(selected,p);return m==DRIVE_SOFTIEC_PART;}
static unsigned char location_select(unsigned char d,const char *p){return host_select(d,p,desired);}
static unsigned char softiec_wait(unsigned char m,unsigned char v){return 1;}
static unsigned char softiec_reply(unsigned char *p,unsigned int cap,unsigned int *n,unsigned char *more){
    const char *path=badpath?"relative":"/USB1/Long partition root/Games/";
    *n=strlen(path);memcpy(p,path,*n);*more=more_reply;return !failed_reply;
}
static unsigned char softiec_dos(unsigned char c,const char *a,const char *b,unsigned char *p,unsigned int cap,unsigned int *n,unsigned char *more){
    if(c!=0x11)return 0;strcpy(nativepath,a);return 1;
}
${functions('softiec_root_at','softiec_root')}
int main(void){
    unsigned char i;
    for(i=0;i<6;++i){mode=i;ultimatebase+=16;probes=0;
        if(softiec_model(11)!=(i==0?DRIVE_SOFTIEC:i<3?DRIVE_SOFTIEC_PART:0))return 1+i;
        if(probes!=1)return 10+i;
        if(i<3){if(!softiec_model(11)||probes!=1)return 20+i;}
    }
    ultimatebase+=16;available=0;probes=0;if(softiec_model(11)||probes)return 30;
    available=1;shortwrite=1;if(softiec_model(11))return 31;shortwrite=0;
    desired=DRIVE_SOFTIEC;nativepath[0]=0;
    if(softiec_root(11,"USB1")!=1||strcmp(nativepath,"/")||sent)return 32;
    desired=DRIVE_SOFTIEC_PART;strcpy(workspace,"/Saved DOS context/");
    if(softiec_root(11,"@2\\\\GAMES")!=2 || strcmp(selected,"@2\\\\GAMES") ||
       strcmp(nativepath,"/USB1/Long partition root/Games/") || strcmp(workspace,"/Saved DOS context/"))return 33;
    if(sent!=4||packets[0]!=5||packets[1]!=34||packets[2]!=2||packets[3]!=36)return 34;
    sent=0;nativepath[0]=0;if(softiec_root(11,"")||sent||nativepath[0])return 35;
    more_reply=1;if(softiec_root(11,"@2")||aborted!=1||nativepath[0])return 36;
    more_reply=0;badpath=1;sent=0;if(softiec_root(11,"@2")||nativepath[0])return 37;
    badpath=0;failed_reply=1;sent=0;if(softiec_root(11,"@2")||nativepath[0])return 38;
    return 0;
}
`);
require('./simulator')('build/test-softiec-modes.c');
require('./simulator')('build/test-softiec-modes.c', {petscii:true});
console.log('PASS legacy/early/current SoftIEC capability replies, probe caching, malformed/failed replies, partition-to-native path mapping and DOS context preservation');
