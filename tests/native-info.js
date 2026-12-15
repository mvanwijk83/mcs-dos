// Phase 8A. Exercise both ends of the workspace and the same binary under a batch.
const {tool} = require('./setup');
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const build = require('../sdk/oscar64/build');
const out = 'build/native-info';
const app = build('sdk/envtest.c',{out,workspace:true});
const spare = 8167 - app.minimum;
const exact = build('sdk/envtest.c',{out:out+'/exact',workspace:true,stack:256+spare});
assert.equal(exact.minimum,8167);
const id = require('../build/easyflash/layout.json').buildNumber;
fs.writeFileSync(out+'/check.bat',require('../scripts/petscii')(
    '@echo off\rleave.com\renvtest.com\recho RES=%ERRORLEVEL%\r'));
fs.writeFileSync(out+'/leave.com',Buffer.from([0,128,76,16,128,77,67,83,68,1,0,0,0,19,0,19,0,0,169,37,96]));
require('./shell')('native-info', async ({disk,command,enter})=>{
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',app.file,'envtest.com,p',
        '-write',exact.file,'exact.com,p','-write',out+'/check.bat','check.bat,s',
        '-write',out+'/leave.com','leave.com,p'],{windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    async function check(cmd,...parts) {
        await enter('cls');
        const text = await enter(cmd,160);
        console.log(cmd,text);
        for(const part of parts) assert(text.includes(part),text);
        return text;
    }
    await check('echo %BUILD%/%BOOTDRIVE%/%CWD%',id+'/0/\\');
    await check('envtest leave.com','BUILD='+id,'Stream OK','Workspace: '+spare,'ENVTEST passed');
    await check('exact','Workspace: 0','ENVTEST passed');
    const text = await check('check.bat','ERRORLEVEL=37','RES=0','ENVTEST passed');
    const n = Number(text.match(/Workspace: (\d+)/)[1]);
    assert(n>0 && n<spare,text);
    await enter('envtest >0:report',160);
    await check('type 0:report','RTC busy','DATE=(busy)','TIME=(busy)','ENVTEST passed');
    await check('envtest','Workspace: '+spare,'ENVTEST passed');
    console.log('PASS system information, stream guards and SDK workspace');
}).catch(error=>{console.error(error);process.exitCode=1;});
