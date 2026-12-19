// Exercise a staged ca65 program and damaged copies on disposable media.
const assert=require('assert/strict'),fs=require('fs'),path=require('path');
const {execFileSync}=require('child_process');
const {tool}=require('./setup');
const run=(exe,args)=>execFileSync(exe,args,{stdio:'pipe',windowsHide:true});
const ca=name=>process.env.CC65_HOME ? path.join(process.env.CC65_HOME,'bin',name) : name;
const dir='build/staged';
fs.mkdirSync(dir,{recursive:true});
run(ca('ca65'),['sdk/stage.s','-o',dir+'/stage.o']);
run(ca('ld65'),['-t','none','--start-addr','32766','-D','__STACKSTART__=40960',
    '-D','__STACKSIZE__=25',dir+'/stage.o','-o',dir+'/stage.com']);
const stage=fs.readFileSync(dir+'/stage.com'),first=stage.readUInt16LE(18);
assert.equal(stage.readUInt16LE(13)+2,stage.length);
const patch=(pos,n)=>{const b=Buffer.from(stage);b.writeUInt16LE(n,pos);return b;};
const code=bytes=>{const b=Buffer.from(stage);b.set(bytes,b.readUInt16LE(22)-32768+2);return b;};
const edge=patch(15,8167);
edge.writeUInt16LE(8167,20);
const tight=patch(15,8167);
const files={stage,edge,tight,missing:stage.subarray(0,first+2),tiny:stage.subarray(0,first+1),
    extra:Buffer.concat([stage,Buffer.of(1)]),badsel:patch(22,0x8000+first),
    badmain:patch(3,0x8010),badsize:patch(20,first-1),badrc:code([0xa9,2,0x60]),
    // WRITE must return BUSY, not write to the console or touch channel 2.
    guard:code([0xa9,0x11,0x20,0xfc,9,0x49,8,0x60])};
const real=process.argv.includes('--1541');
require('./shell')('native-preload'+(real?'-1541':''),async ({command,disk,enter})=>{
    await command('detach 8');
    const args=['-attach',disk];
    for(const [name,data] of Object.entries(files)) {
        const f=dir+'/'+name+'.com';
        fs.writeFileSync(f,data);
        args.push('-write',f,name+'.com,p');
    }
    const batch=dir+'/job.bat';
    fs.writeFileSync(batch,require('../scripts/petscii')('@echo off\rtight\rtight all\recho STILL-ALIVE\r'));
    args.push('-write',batch,'job.bat,s');
    run(tool('vice','c1541'),args);
    await command('attach "'+disk+'" 8');
    async function check(cmd,...parts) {
        await enter('cls');
        const text=await enter(cmd,200);
        console.log(cmd,text.trim().split('\n').slice(-6).join(' '));
        for(const p of parts)assert(text.includes(p),text);
        return text;
    }
    await check('stage','Selecting image','Short image');
    await check('run stage.com all','Selecting image','Full image');
    const redir=await check('stage all > 0:result','Selecting image');
    assert(!redir.includes('Full image'),redir);
    await check('type 0:result','Full image');
    await check('missing','Short image');
    await check('missing all','Invalid COM executable');
    await check('guard','Short image');
    for(const n of ['extra all','tiny','badsel','badmain','badsize','badrc'])
        await check(n,'Invalid COM executable');
    await check('job.bat','Short image','Out of memory','STILL-ALIVE');
    await check('edge all','Full image');
    await check('stage','Short image');
    console.log('PASS staged loads, direct console, redirected output, bounds, EOF, cleanup');
},undefined,real?{drive:1541,viceArgs:['-pal','-drive8truedrive','+trapdevice8']}:{}).catch(e=>{console.error(e);process.exitCode=1;});
