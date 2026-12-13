// Reader positioning, independent directory cursor and lifetime handle budget.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const out = 'build/test-native-io';
const build = require('../sdk/oscar64/build');
const files = ['sdk/iotest.c','sdk/filetest.c','tests/budget.c'].map(src=>build(src,{out}).file);
require('./shell')('native-io', async ({disk,command,enter})=>{
    const drive = (...args)=>execFileSync(tool('vice','c1541'),['-attach',disk,...args],
        {windowsHide:true,stdio:'pipe'});
    await command('detach 8');
    for (const file of files) drive('-write',file,require('path').basename(file)+',p');
    fs.writeFileSync(out+'/data',Buffer.from(Array.from({length:513},(_,i)=>i&255)));
    drive('-write',out+'/data','data,p');
    await command('attach "'+disk+'" 8');
    async function check(cmd,part) {
        await enter('cls');
        const text = await enter(cmd);
        console.log(cmd,text.trim());
        assert(text.includes(part),text);
        return text;
    }
    const names = await check('iotest data result *','I/O passed, matches 7');
    assert(names.includes('autoexec.sample\nbudget.com\ncga.cpi\nconfig.sample\ndata\nfiletest.com\niotest.com\n'),names);
    await check('iotest data result *.com','Failed step 5');
    await check('filetest 0:pattern','Verified 513 bytes');
    await check('iotest 0:pattern 0:done 0:pat?ern','I/O passed, matches 1');
    await check('budget','254 members OK');
    await command('detach 8');
    drive('-read','result,s',out+'/readback');
    assert.deepEqual([...fs.readFileSync(out+'/readback')],[255,0,0,1]);
    console.log('PASS native search, seek, output and open limit');
}).catch(e=>{console.error(e);process.exitCode=1;});
