const {tool} = require('./setup');
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const build = require('../sdk/oscar64/build');
const out = 'build/native-setenv';
const app = build('sdk/sysstat.c',{out});
const guard = build('tests/envguard.c',{out});
fs.writeFileSync(out+'/check.bat',require('../scripts/petscii')(
    '@echo off\rset sample=before\rif x==x (\rsysstat /s sample inside\recho FROZEN=%sample%\r)\recho LIVE=%sample%\r'));
require('./shell')('native-setenv',async ({disk,command,enter})=>{
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',app.file,'sysstat.exe,p',
        '-write',guard.file,'guard.exe,p','-write',out+'/check.bat','check.bat,s'],
        {windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    async function check(cmd,...parts) {
        await enter('cls');
        const text=await enter(cmd,180);
        console.log(text);
        for (const part of parts) assert(text.includes(part),text);
    }
    await check('guard','SETENV passed');
    await check('set 12=bad','Invalid variable name');
    await check('set 9mix=','Invalid variable name');
    await check('set disk2=ok');
    await check('echo RESULT=%disk2%','RESULT=ok');
    await check('echo RESULT=%sample%','RESULT=after');
    await check('check.bat','FROZEN=before','LIVE=inside');
    await check('sysstat /e sample','inside');
    await check('sysstat /s sample ""','Variable removed');
    await check('sysstat /e sample','Variable not found');
    await check('sysstat /s ver bogus','Invalid name or value');
    assert((await enter('echo RC=%ERRORLEVEL%')).includes('RC=1'));
    await check('echo VERSION=%ver%','VERSION=2.3');
    await enter('sysstat /s sample "two words" >0:report');
    await check('type 0:report','Variable set');
    await check('echo RESULT=%sample%','RESULT=two words');
    console.log('PASS SETENV validation, full environment, stream and cursor, batch and redirection');
}).catch(error=>{console.error(error);process.exitCode=1;});
