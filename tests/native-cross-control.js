// Positive control for XDIR's transfer checks on independent backends.
// Only substitute paths and omit the diagnostic request. Use the actual
// native gateway and an independent 1541 readback of the staged output.
const assert = require('assert/strict'), fs = require('fs');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const out = 'build/cross-control';
fs.mkdirSync(out,{recursive:true});
const src = fs.readFileSync('sdk/xdir.c','utf8')
    .replaceAll('p6a\\\\','0:').replaceAll('p6b\\\\','8:');
fs.writeFileSync(out+'/control.c',src.slice(0,src.indexOf('static __noinline unsigned char enable')) +
    'static unsigned char enable(unsigned char w) { return 0; }\n' +
    src.slice(src.indexOf('static unsigned char block(')).replace(/    doswrite\(model==3 .*;/,''));
const app = require('../sdk/oscar64/build')(out+'/control.c',{out});
require('./shell')('native-cross-control', async ({disk,command,enter})=>{
    const drive = (...args)=>execFileSync(tool('vice','c1541'),['-attach',disk,...args],
        {windowsHide:true,stdio:'pipe'});
    await command('detach 8');
    drive('-write',app.file,'control.com,p');
    await command('attach "'+disk+'" 8');
    for (const option of ['setup','base','write','check']) {
        await enter('cls');
        const text = await enter('control '+option);
        console.log(text);
        assert(text.includes('XDIR passed'),text);
    }
    await command('detach 8');
    drive('-read','result,s',out+'/result');
    assert.deepEqual(fs.readFileSync(out+'/result'),Buffer.from(Array.from({length:513},(_,i)=>i^0x33)));
    console.log('PASS XDIR control across cartridge and 1541, verified published output');
}).catch(e=>{ console.error(e); process.exitCode=1; });
