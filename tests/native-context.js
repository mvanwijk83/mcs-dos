// Exercise logical paths and keyboard ownership on a disposable 1581.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const out = 'build/native-context';
const app = require('../sdk/oscar64/build')('sdk/sysstat.c',{out});
require('./shell')('native-context', async ({disk,command,enter,keys,until}) => {
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',app.file,'sysstat.com,p'],
        {windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    await enter('md dir1 /size:400');
    assert((await enter('cd dir1')).endsWith('8:\\DIR1>'));
    await enter('cls');
    const sub = await enter('8:\\sysstat.com');
    // GETCWD preserves the stored spelling. The prompt uppercases for display.
    assert(sub.includes('Directory: \\dir1'),sub);
    console.log('PASS 1581 current directory when launching from another path');
    await enter('subst 9: 8:\\dir1');
    await enter('copy 8:\\sysstat.com 9:stat.com');
    await enter('cls');
    const self = await enter('9:stat.com >8:\\dir1\\stat.com');
    assert(self.includes(require('./output').SYSOUT_INVALID_DEST),self);
    const redirected = await enter('9:stat.com >9:info');
    assert(!redirected.includes('Logical drive:'),redirected);
    const report = await enter('type 9:info');
    assert(report.includes('Logical drive: 8') && report.includes('Directory: \\dir1'),report);
    console.log('PASS SUBST source protection and redirected 1581 output');
    assert((await enter('9:')).endsWith('9:\\>'));
    await enter('mode drv ids=dos');
    await enter('cls');
    const alias = await enter('a:\\sysstat.com');
    assert(alias.includes('Logical drive: 9') && alias.includes('Directory: \\\n'),alias);
    console.log('PASS 1581 subdirectory and SUBST logical root in DOS mode');
    await enter('mode drv ids=c64');
    await enter('8:');
    await enter('cd\\');
    await enter('cls');
    const map = fs.readFileSync(out+'/sysstat.map','utf8');
    const addr = map.match(/^([0-9a-f]+) - .* : mcs_abortcheck, NATIVE_CODE:/m)[1];
    const id = (await command('break exec '+addr)).match(/(?:BREAK|WATCH):\s*(\d+)/i)[1];
    await keys('sysstat.com /v\\x0d');
    await until(t=>t.includes('Allocation: '));
    await command('delete '+id);
    // Queue "ver" with STOP between its letters. Only STOP belongs to SYSSTAT.
    await command('> 0277 56 03 45 52 0d');
    await command('> c6 05');
    const result = await until(t=>t.includes('MCS-DOS Version 2.3') && t.endsWith('8:\\>'));
    assert(!result.includes('Arg 0='),result);
    console.log('PASS RUN/STOP cancels verbose output and preserves queued VER');
}, undefined, {drive:1581}).catch(e=>{console.error(e);process.exitCode=1;});
