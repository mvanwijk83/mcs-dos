// Use a disposable disk so the example image stays clean.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const petscii = require('../scripts/petscii');
const messages = require('./output');
const out = 'build/test-native-output';
const app = require('../sdk/oscar64/build')('sdk/outtest.c',{out});
const sysstat = require('../sdk/oscar64/build')('sdk/sysstat.c',{out});
const bytes = fs.readFileSync(app.file);
const empty = Buffer.from([0,128,76,16,128,77,67,83,68,1,0,0,0,19,0,19,0,0,169,42,96]);
const live = petscii('@echo off\rquiet.exe > live.bat\recho SAFE=%ERRORLEVEL%\r');
require('./shell')('native-output',async ({command,enter,disk,memory})=>{
    const drive = (...args)=>execFileSync(tool('vice','c1541'),['-attach',disk,...args],
        {windowsHide:true,stdio:'pipe'});
    await command('detach 8');
    const files = {'out.exe':bytes,'quiet.exe':empty,'bad.exe':bytes.subarray(0,-1),
        'sysstat.exe':fs.readFileSync(sysstat.file),'empty':petscii('replace me\r'),
        'live.bat':live,'keep':petscii('keep me\r')};
    for (const [name,data] of Object.entries(files)) {
        fs.writeFileSync(out+'/'+name,data);
        drive('-write',out+'/'+name,name+(name.endsWith('.exe')?',p':',s'));
    }
    await command('attach "'+disk+'" 8');
    async function check(cmd,...parts) {
        const text = await enter(cmd);
        console.log(cmd,text.split('\n').slice(-6).join('\n'));
        for (const part of parts) assert(text.includes(part),text);
        return text;
    }
    const color = async ()=>(await memory(646))[0];
    const initial = await color();
    for (const [cmd,label,status] of [['out.exe','local',0],['run "out.exe" exit >report','redirected',37]]) {
        await enter('cls');
        const text = await check(cmd,'Console: '+label);
        assert.equal(text.includes('Standard output!'),!status,text);
        const row = text.split('\n').findIndex(s=>s.startsWith('Console:'));
        const cell = 0xd800 + 40*row;
        const colors = await memory(cell,cell+9);
        assert.equal(colors[0]&15,3);
        assert.equal(colors[9]&15,13);
        assert.equal(await color(),initial);
        assert.equal((await memory(0xd800+40*(text.split('\n').length-1)))[0]&15,initial&15);
        await check('echo RESULT=%ERRORLEVEL%','RESULT='+status);
    }
    await check('out long >>report','Console: redirected');
    await check('echo FLUSH=%ERRORLEVEL%','FLUSH=0');
    await check('out >nul','Console: redirected');
    await check('out.exe >0:report','Console: redirected');
    await enter('cls');
    await check('type 0:report','Standard output!');
    await check('quiet >empty');
    await check('echo SILENT=%ERRORLEVEL%','SILENT=42');
    await check('rem >reference');
    await check('bad.exe >keep',messages.SYSOUT_BAD_EXE);
    await check('missing.exe >keep',messages.SYSOUT_FILE_NOT_FOUND);
    await check('missing >keep',messages.SYSOUT_BAD_CMD_OR_FILE_NAME);
    await check('quiet.exe >quiet.exe',messages.SYSOUT_INVALID_DEST);
    await check('live.bat','SAFE=1');
    await enter('cls');
    const silent = await check('sysstat.exe /v "two words" >info');
    assert(!silent.includes('Logical drive:'),silent);
    await command('detach 8');
    function read(name) {
        const file = out+'/read-'+name;
        drive('-read',name+(name.endsWith('.exe')?',p':',s'),file);
        return fs.readFileSync(file);
    }
    assert.deepEqual(read('report'),petscii('Standard output!\r'.repeat(2)+
        '0123456789abcdef0123456789abcdef\r'.repeat(10)));
    const reference = read('reference');
    assert(reference.length === 0 || reference.equals(Buffer.from([13])));
    assert.deepEqual(read('empty'),reference);
    const info = read('info');
    assert(info.includes(petscii('Arg 2=[two words]\r')));
    assert(!info.includes(petscii('Arg 3=')));
    for (const name of ['keep','quiet.exe','live.bat']) assert.deepEqual(read(name),files[name]);
    console.log('PASS native output, colours, both returns, append, multi-buffer writes and protected sources');
}).catch(e=>{console.error(e);process.exitCode=1;});
