// Real C pointer retained across a callback, a batch unwind and a TSR unload.
const fs=require('fs'), assert=require('assert/strict'), {execFileSync}=require('child_process');
const {tool}=require('./setup');
const out='build/movable';
fs.mkdirSync(out,{recursive:true});
fs.writeFileSync(out+'/probe.c',`
#include <resident.h>
DOSPERSIST(unsigned char) cursor;
static unsigned char data[33];
unsigned char resident(void) {
    if (dosevent==DOSINIT) {
        cursor=data+7;
        *cursor=41;
        return 0;
    }
    if (cursor!=data+7) return 255;
    *dosmsgptr=dosid;
    return ++*cursor;
}`);
const c=require('../sdk/tsr').build(out+'/probe.c','TEST.MOVE',{out,pointers:['cursor']});
assert.equal(c.pointers.length,1);
fs.writeFileSync(out+'/pointer.c',`
#include <mcsdos.h>
static const unsigned char image[]={${c.image.join(',')}};
static const unsigned char fixes[]={${c.fixups.join(',')}};
static const unsigned int slots[]={${c.pointers.join(',')}};
int main(void) {
    DosKeepMove k;
    unsigned char id=dosfindtsr(${c.signature}UL,0),owner,reply;
    if (id) {
        if (doscalltsr(id,1,&owner,1,&reply) || owner!=id || reply>49) return 1;
        return dosputchar('0'+reply-40);
    }
    k.keep.signature=${c.signature}UL;
    k.keep.image=image;
    k.keep.length=sizeof(image);
    k.keep.entry=0;
    k.keep.fixups=fixes;
    k.keep.count=sizeof(fixes)/3;
    k.keep.events=DOSINIT|DOSMESSAGE;
    k.view.top=k.view.height=0;
    k.pointers=slots;
    k.count=1;
    k.required=1;
    return doskeepmove(&k);
}`);
const {file}=require('../sdk/oscar64/build')(out+'/pointer.c',{out});
fs.writeFileSync(out+'/start.bat',require('../scripts/petscii')('@echo off\rpointer\r'));
const map=fs.readFileSync('build/easyflash/shell.map','utf8');
const head=parseInt(map.match(/^(\w+) - \w+ : memory_blocks,/m)[1],16);
require('./shell')('movable',async ({command,disk,enter,memory})=>{
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',file,'pointer.exe,p',
        '-write',out+'/start.bat','start.bat,s','-write','build/native-examples/atsr.exe','atsr.exe,p'],
        {windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    const word=async p=>{const [l,h]=await memory(p,p+1);return l+256*h;};
    async function check(n) {
        await enter('cls');
        const text=await enter('pointer');
        assert(text.includes('\n'+n+'\n'),text);
    }
    await enter('atsr');
    const pinned=await word(head);
    assert.equal(pinned,0xa000-25);
    const limit=pinned+25-await word(pinned+2);
    await enter('start.bat');
    const first=await word(head);
    assert.equal(first,limit-25,'no gap after batch release');
    assert.equal(await word(first),pinned);
    await check(2);
    await enter('unload atsr');
    assert.equal(await word(head),0xa000-25,'pointer resident moved to the top');
    await check(3);
    await enter('unload /a');
    assert.equal(await word(head),0);
    console.log('PASS C persistent pointer, batch and fixed neighbour, preserved counter and instance ID');
}).catch(e=>{console.error(e);process.exitCode=1;});
