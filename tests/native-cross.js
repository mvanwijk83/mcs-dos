// Diagnostic on two disposable 1581 partitions. Never enable production switching here.
const assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const app = require('../sdk/oscar64/build')('sdk/xdir.c',{out:'build/cross'});
require('./shell')('native-cross', async ({disk,command,enter})=>{
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',app.file,'xdir.com,p'],
        {windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    async function check(cmd,part) {
        await enter('cls');
        const text = await enter(cmd);
        console.log(cmd,text.trim());
        if (part) assert(text.includes(part),text);
        return text;
    }
    await check('md p6a /size:400');
    await check('md p6b /size:400');
    await check('xdir setup','XDIR passed');
    await check('xdir base','Failed step 6 DOS 8');
    await check('xdir read','Failed step 11 DOS 8');
    await check('xdir write','Failed step 11 DOS 8');
    await check('xdir check','XDIR passed');
    await check('xdir setup','Failed step 1');
    console.log('PASS 1581 duplicate reader and partition guards, verified originals');
},undefined,{drive:1581}).catch(e=>{ console.error(e); process.exitCode=1; });
