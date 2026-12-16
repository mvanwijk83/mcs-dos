// Real 1541 directory art, including two identical DEL separators and a blank line.
const fs=require('fs'), assert=require('assert/strict');
const {execFileSync}=require('child_process');
const {tool}=require('./setup');
const build=require('../sdk/oscar64/build'), out='build/native-pages';
const app=build('sdk/dirpage.c',{out}), guard=build('tests/pageguard.c',{out});
require('./shell')('native-pages',async ({disk,command,enter})=>{
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',app.file,'dirpage.com,p',
        '-write',guard.file,'guard.com,p'],{windowsHide:true,stdio:'pipe'});
    const bytes=fs.readFileSync(disk);
    for(let i=5;i<8;i++){
        const pos=358*256+32*i+2;
        assert.equal(bytes[pos],0);
        bytes[pos]=0x80;
        bytes.fill(0xa0,pos+3,pos+19);
        if(i<7) bytes.write('---',pos+3);
    }
    fs.writeFileSync(disk,bytes);
    await command('attach "'+disk+'" 8');
    await enter('subst 20: 8:\\');
    async function check(cmd,part){
        await enter('cls');
        const text=await enter(cmd,200);
        console.log(text);
        assert(text.includes(part),text);
    }
    await check('guard','Page guard OK');
    await check('dirpage /d','Drives: 0 8 20');
    await check('dirpage 20: 5','d ---\nd ---\nd\nEntries: 3');
    await check('dirpage 8: 8','Entries: 0');
    console.log('PASS drive mask, ordinal pages, duplicate and blank DEL, independent FIND and diagnostics');
}).catch(error=>{console.error(error);process.exitCode=1;});
