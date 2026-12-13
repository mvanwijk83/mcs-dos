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
    await check('xdir write','Probe unavailable 9');
    // Characterize this VICE model. Re-evaluate the guard if either
    // negative control ever succeeds on an updated emulator or ROM.
    await check('xdir base','Failed step 7 DOS 0 drive 0');
    // VICE 1581 invalidates the first channel when changing partitions.
    await check('xdir read','Failed step 13 DOS 12');
    await check('xdir check','XDIR passed');
    await check('xdir setup','Failed step 1');
    console.log('PASS reproduced 1581 read failure, verified originals and guarded writers');
},undefined,{drive:1581}).catch(e=>{ console.error(e); process.exitCode=1; });
