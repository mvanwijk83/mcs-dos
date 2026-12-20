// Simulate destructive UCI FIFOs and verify every byte sent by the probe.
const fs=require('fs'), {execFileSync}=require('child_process'), {tool}=require('./setup');
const target='apps/uctrl/resttest.c';
const bytes=s=>Array.from(Buffer.from(s)).join(',');
const steps=[
    [[6,1],'HTTP target','000 OK'],
    [[3,2],[2],'00,OK'],
    [[3,5,0],Array(12).fill(0),'00,OK'],
    [[3,5,1],[192,168,0,9,...Array(8).fill(0)],'00,OK']
];
for(const name of ['version','configs/Drive%20A%20Settings/Drive%20Type']){
    steps.push([[6,17,1,...Buffer.from('192.168.0.9/v1/'+name)],[5],'000 OK'],
        [[6,50,5,255],name==='version'?'{"version":"0.1"}':'{"Drive A Settings":{"Drive Type":{"values":["1541","1581"]}}}','HTTP/1.1 200 OK\r\n'],
        [[6,18,5],[],'000 OK']);
}
const code=fs.readFileSync(target,'utf8').replace('#include <mcsdos.h>','')
    .replace(/port\[(\d)\]\s*=(?!=)\s*([^;]+);/g,'send($1,$2);')
    .replace(/port\[(\d)\]/g,'readport($1)').replace('int main(void)','int probe(void)');
fs.writeFileSync('build/resttest-sim.c',`
#include <string.h>
typedef unsigned char U;
static U cmd[100],pos,step,err,mode,active,di,si,dn,sn;
static const U *d,*s;
static void doswrite(const char *p){if(active)err=80;}
static void dosnewline(void){if(active)err=81;}
static void dosputchar(U c){if(active)err=82;}
static U readport(U reg) {
    if(reg==1)return 201;
    if(reg==2)return d[di++];
    if(reg==3)return s[si++];
    return active ? 32|(di<dn?128:0)|(si<sn?64:0) : 0;
}
static void send(U reg,U v) {
    if(reg==1){if(pos<100)cmd[pos++]=v;else err=83;return;}
    if(v==2){if(!active||di!=dn||si!=sn)err=84;active=0;return;}
    if(v!=1||active) {err=85;return;}
    switch(step++){
    ${steps.map(([q,b,t],i)=>`case ${i}: {
        static const U want[]={${bytes(q)}}, body[]={${bytes(b)||0}}, status[]={${bytes(t)}};
        if(pos!=sizeof(want)||memcmp(want,cmd,pos))err=${i+1};
        d=body;dn=${b.length};s=status;sn=sizeof(status);
        break;
    }`).join('\n')}
    default:err=86;return;
    }
    if(mode==1 && step==6){static const U bad[]={${bytes('503 SERVICE UNAVAILABLE')}};s=bad;sn=sizeof(bad);dn=0;}
    if(mode==2 && step==9){static const U empty[]={123,125};d=empty;dn=sizeof(empty);}
    pos=di=si=0;active=1;
}
${code}
int main(void){
    if(probe()||step!=10||active)return err?err:90;
    if(err)return err;
    step=0;mode=1;
    if(!probe()||step!=7||active)return 91;
    step=0;mode=2;
    if(!probe()||step!=10||active)return 92;
    return err;
}
`);
execFileSync(tool('oscar64','oscar64'),['-n','-Os','-psci','-e','-o=build/resttest-sim.prg','build/resttest-sim.c'],{stdio:'inherit',windowsHide:true});
console.log('PASS RESTTEST discovery, GET bytes, FIFO draining, 503, missing metadata and handle cleanup');
