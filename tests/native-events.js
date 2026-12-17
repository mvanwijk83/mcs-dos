// Run after node sdk/examples.js. Modify only a disposable copy of the disk.
const {tool}=require('./setup');
const fs=require('fs'), assert=require('assert/strict'), {execFileSync}=require('child_process');
require('./shell')('native-events',async ({command,enter,keys,until,disk,memory})=>{
    await command('detach 8');
    fs.copyFileSync('build/native-examples/native.d64',disk);
    // BASIC SYS 2061, store marker, RTS.
    fs.writeFileSync('build/events-return.prg',Buffer.from([
        1,8,11,8,10,0,0x9e,50,48,54,49,0,0,0,0xa9,65,0x8d,0xf0,0xc2,0x60]));
    fs.writeFileSync('build/events-test.bat',Buffer.from('@ECHO OFF\rECHO A!#B\rSTATUS\rEXIT 42\r'));
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write','build/events-return.prg','return,p',
        '-write','build/events-test.bat','job.bat,s'],{windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    async function run(line) {
        const s=await enter(line,240);
        console.log(s.split('\n').slice(-6).join('\n'));
        return s;
    }
    const report=s=>[...s.matchAll(/ID (\d+) +Prompt (\d+) +Timer (\d+)\s+Idle (\d+) +Keys (\d+)/g)]
        .map(m=>m.slice(1).map(Number));
    const mask=parseInt(fs.readFileSync('build/easyflash/shell.map','utf8')
        .match(/^([a-f0-9]+) - \w+ : resident_events,/m)[1],16);
    const active=async expected=>assert.equal((await memory(mask))[0],expected);
    await run('events');
    await active(62);
    await command('x');
    await new Promise(resolve=>setTimeout(resolve,2200));
    const first=report(await run('events check')).pop();
    assert(first && first[1]===1 && first[2]>0 && first[3]>0 && first[4]===12,JSON.stringify(first));
    const filtered=await run('echo a!#b');
    assert(/\na\?b\n/i.test(filtered),filtered);
    const batch=await run('job');
    assert(/\na!#b\n/i.test(batch),batch);
    assert((await run('echo RC=%ERRORLEVEL%')).includes('RC=42'));
    await run('run missing.prg');
    await active(62);
    await run('events timer');
    await active(62);
    await run('cls');
    const both=report(await run('events check'));
    assert.equal(both.length,2);
    assert(both[0][0]===2 && !both[0][1] && !both[0][3] && !both[0][4]);
    assert(both[1][0]===1 && both[1][1]>first[1] && both[1][4]>first[4]);
    await run('unload /i:1');
    await active(36);
    assert(/\na!#b\n/i.test(await run('echo a!#b')));
    await run('unload /a');
    await active(0);
    await run('events');
    await command('> c2f0 00');
    await run('run return');
    assert.equal((await memory(0xc2f0))[0],65);
    await active(0);
    await run('events');
    await active(62);
    await keys('basic\\x0d',3500);
    await until(s=>s.endsWith('ready.'));
    await keys('shell\\x0d',3500);
    await until(s=>s.endsWith('8:\\>'));
    await active(0);
    await run('events');
    await active(62);
    await run('reboot');
    await active(0);
    assert((await run('8:limit')).includes('Exclusive limit $9FE7'));
    console.log('PASS prompt, timer, idle, key, batch, failed launch, unload, PRG, BASIC and reboot');
}).catch(e=>{console.error(e);process.exitCode=1;});
