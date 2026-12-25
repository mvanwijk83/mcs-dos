// Use a second disk and a full BAM on the same drive, keeping the program on 0:.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const build = require('../sdk/oscar64/build');
const out = 'build/native-storage';
const app = build('sdk/driveinfo.c',{out});
const guard = build('tests/storageguard.c',{out});
const c1541 = args => execFileSync(tool('vice','c1541'),args,{windowsHide:true,stdio:'pipe'});
require('./shell')('native-storage',async ({disk,command,enter})=>{
    await command('detach 8');
    c1541(['-attach',disk,'-write',app.file,'driveinfo.exe,p','-write',guard.file,'guard.exe,p']);
    await command('attach "'+disk+'" 8');
    async function check(cmd,...parts) {
        await enter('cls');
        const text = await enter(cmd,160);
        console.log(cmd,text);
        for (const part of parts) assert(text.includes(part),text);
    }
    await enter('subst 10: 8:\\');
    await check('driveinfo 10','Drive 10 -> 8 SUBST','Filesystem: 1541',' blocks');
    await enter('cls');
    const result = await enter('guard',160);
    assert(result.includes('Storage guard OK'),result+await enter('echo STEP=%ERRORLEVEL%'));
    await enter('cls');
    const busy = await enter('driveinfo 0 >nul');
    const status = await enter('echo STATUS=%ERRORLEVEL%');
    assert(busy.includes('File or device busy') && status.includes('STATUS=8'),status);
    async function cartridgeFree() {
        await enter('cls');
        const report = await enter('chkdsk 0:');
        const match = report.match(/([0-9.,]+) bytes available on disk/);
        assert(match, report);
        const free = Number(match[1].replace(/[.,]/g,''));
        await check('driveinfo 0','Free: '+free+' bytes');
        return free;
    }
    const before = await cartridgeFree();
    await enter('copy driveinfo.exe 0:di.exe');
    assert.equal(before - await cartridgeFree(), fs.statSync(app.file).size);
    await command('detach 8');
    c1541(['-format','empty,mc','d64',disk]);
    await command('attach "'+disk+'" 8');
    await check('0:di 10','Free: 664 blocks');
    await command('detach 8');
    const full = fs.readFileSync(disk);
    for(let track=1;track<=35;track++) if(track!==18)
        full.fill(0,357*256+track*4,357*256+track*4+4);
    fs.writeFileSync(disk,full);
    await command('attach "'+disk+'" 8');
    await check('0:di 10','Free: 0 blocks');
    console.log('PASS drive records, live streams, aliases, media exchange and zero free blocks');
}).catch(error=>{console.error(error);process.exitCode=1;});
