// Real 1541 and cartridge candidates. All writes stay in disposable images.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const petscii = require('../scripts/petscii');
const messages = require('./output');
const out = 'build/test-lookup';
const app = require('../sdk/oscar64/build')('sdk/sysstat.c',{out});
const program = fs.readFileSync(app.file);
const script = petscii('@echo off\recho BATCH=%0,%1\rexit /b 31\r');
require('./shell')('native-lookup',async ({command,enter,disk})=>{
    await command('detach 8');
    const args = ['-attach',disk];
    const files = {
        'legacy.com':program,'bothx.exe':script,'both.bat':script,'both.exe':program,'local.bat':script,
        'two words.exe':program,'ver.exe':program,'broken.exe':program.subarray(0,-1),
        'broken.bat':script,'shadow.exe':program,'shadow':petscii('data'),
        'start.bat':petscii('@echo off\rboth /v one\rlocal param\recho WRONG\r'),
        'keep':petscii('original\r'),'abcdefghijkl.exe':program,'remote2.exe':program
    };
    for (const [name,data] of Object.entries(files)) {
        fs.writeFileSync(out+'/'+name,data);
        args.push('-write',out+'/'+name,name+(name.endsWith('.exe') || name==='legacy.com'?',p':',s'));
    }
    execFileSync(tool('vice','c1541'),args,{windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    async function check(cmd,...parts) {
        await enter('cls');
        const text = await enter(cmd);
        console.log(cmd,text);
        for (const part of parts) assert(text.includes(part),text);
        return text;
    }
    // Same native bytes under the retired suffix must not run as a native program.
    await check('legacy',messages.SYSOUT_BAD_CMD_OR_FILE_NAME);
    await check('legacy.com /v',messages.SYSOUT_BAD_CMD_OR_FILE_NAME);
    await check('abcdefghijkl','Logical drive: 8');
    await check('abcdefghijkl.exe','Logical drive: 8');
    await check('both /v one','Arg 0=[both]','Arg 2=[one]');
    await check('run "two words" /v "a  b"','Arg 0=[two words]','Arg 2=[a  b]');
    await check('ver','MCS-DOS Version');
    await check('run ver','Logical drive: 8');
    await check('shadow',messages.SYSOUT_BAD_CMD_OR_FILE_NAME);
    await check('broken >keep',messages.SYSOUT_BAD_EXE);
    await check('local >keep',messages.SYSOUT_REDIR_NOT_SUPPORTED);
    await check('shadow >keep',messages.SYSOUT_REDIR_NOT_SUPPORTED);
    await check('type keep','original');
    await enter('copy both.exe 0:local.exe');
    await enter('copy both.exe 0:remote.exe');
    await enter('copy both.bat 0:script.bat');
    await check('local hello','BATCH=local,hello');
    assert((await enter('echo RC=%ERRORLEVEL%')).includes('RC=31'));
    await check('remote /v','Logical drive: 8','Arg 0=[remote]');
    await check('script one','BATCH=script,one');
    await check('8:remote',messages.SYSOUT_BAD_CMD_OR_FILE_NAME);
    await check('run \\remote',messages.SYSOUT_FILE_NOT_FOUND);
    await check('remote.exe',messages.SYSOUT_FILE_NOT_FOUND);
    const result = await check('run remote /v >info');
    assert(!result.includes('Logical drive:'),result);
    await check('type info','Logical drive: 8','Arg 0=[remote]');
    const batch = await check('start','Arg 0=[both]','BATCH=local,param');
    assert(!batch.includes('WRONG'));
    console.log('PASS lookup order, explicit scope, collisions, batch chaining and deferred output');
}).catch(e=>{console.error(e);process.exitCode=1;});
