// A 35-track disk with no free data blocks still allows a PRG to load.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const out = 'build/test-native-errors';
const app = require('../sdk/oscar64/build')('sdk/outtest.c',{out});
require('./shell')('native-errors',async ({command,enter,disk})=>{
    await command('detach 8');
    const blocks = Math.ceil(fs.statSync(app.file).size/254);
    fs.writeFileSync(out+'/fill',Buffer.alloc((664-blocks)*254-1,65));
    execFileSync(tool('vice','c1541'),['-format','full,23','d64',disk,'-attach',disk,
        '-write',app.file,'out.com,p','-write',out+'/fill','fill,s'],{windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    // The short cases flush only after return. LONG fills the 128-byte
    // buffer inside WRITE and can still use CONWRITE after the error.
    for (const [mode,expected] of [['',1],['exit',37],['long',3]]) {
        await enter('cls');
        const text = await enter('out.com '+mode+' >full');
        console.log(text);
        assert(text.includes('Console: redirected'),text);
        if (mode === 'long') assert(text.includes('Write failed'),text);
        const status = await enter('echo STATUS=%ERRORLEVEL%');
        assert(status.includes('STATUS='+expected),status);
    }
    const recovered = await enter('out.com');
    assert(recovered.includes('Standard output!'),recovered);
    console.log('PASS disk full during final flush and WRITE, EXIT preservation and console recovery');
}).catch(e=>{console.error(e);process.exitCode=1;});
