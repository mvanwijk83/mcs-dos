// Real 1581 subdirectory, cartridge fallback, and virtual drive aliases.
const assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const build = require('../sdk/oscar64/build');
const out = 'build/native-paths';
const app = build('sdk/pathinfo.c',{out});
const guard = build('tests/pathguard.c',{out});
const drives = build('sdk/driveinfo.c',{out});
require('./shell')('native-paths', async ({disk,command,enter})=>{
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',app.file,'pathinfo.com,p',
        '-write',drives.file,'driveinfo.com,p','-write',guard.file,'guard.com,p'],{windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    async function check(cmd,...parts) {
        await enter('cls');
        const text = await enter(cmd,160);
        console.log(cmd,text);
        for (const part of parts) assert(text.includes(part),text);
    }
    await enter('copy pathinfo.com 0:remote.com');
    await enter('md dir1 /size:400');
    assert((await enter('cd dir1')).endsWith('8:\\DIR1>'));
    await check('remote future','Program: 0:\\remote.com','CWD: \\dir1','Logical: 8:\\dir1\\future');
    await enter('subst 9: 8:\\dir1');
    await enter('copy 8:\\pathinfo.com 9:view.com');
    await check('8:\\driveinfo 9','Drive 9 -> 8 SUBST','Filesystem: 1581',
        'Supports: files directories',' blocks');
    await check('9:view 9:..\\new','Program: 9:\\view.com','Logical: 9:\\new','Backing: 8:\\dir1\\new');
    await enter('cls');
    const guardResult = await enter('8:\\guard',160);
    assert(guardResult.includes('Path guard OK'),await enter('echo STEP=%ERRORLEVEL%'));
    console.log(guardResult);
    await enter('9:');
    await check('view 8:','CWD: \\\n','Logical: 8:\\dir1','Backing: 8:\\dir1');
    await enter('mode drv ids=dos');
    await check('run B:view.com "x y"','Program: B:\\view.com','Logical: B:\\x y','Backing: A:\\dir1\\x y');
    await enter('view ..\\*.txt >0:report');
    await check('type 0:report','Logical: B:\\*.txt','Backing: A:\\dir1\\*.txt');
    console.log('PASS program, logical and backing paths, boundaries and live streams');
},undefined,{drive:1581}).catch(e=>{console.error(e);process.exitCode=1;});
