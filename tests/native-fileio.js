// EVENTS IO counts turns without accessing storage during the callback.
const fs=require('fs'), assert=require('assert/strict');
require('./shell')('native-fileio',async ({command,enter,keys,disk,memory})=>{
    await command('detach 8');
    fs.copyFileSync('build/native-examples/native.d64',disk);
    await command('attach "'+disk+'" 8');
    const address=parseInt(fs.readFileSync('build/easyflash/shell.map','utf8')
        .match(/^([a-f0-9]+) - \w+ : resident_events,/m)[1],16);
    const mask=async ()=>(await memory(address))[0];
    const report=s=>[...s.matchAll(/ID (\d+) +Prompt (\d+) +Timer (\d+)\s+Idle (\d+) +Keys (\d+) +IO (\d+)/g)]
        .map(m=>m.slice(1).map(Number));
    async function pause() {
        await command('x');
        await new Promise(resolve=>setTimeout(resolve,2200));
    }
    await enter('events io',240);
    await pause();
    await keys('e');
    await pause();
    assert.equal(await mask(),102|128);
    const first=report(await enter('vents check',240)).pop();
    console.log('after typing',first);
    assert(first && first[1]===1 && first[2]>first[5] && first[5]>0);
    await enter('events io',240);
    await enter('cls');
    await pause();
    const both=report(await enter('events check',240));
    console.log('after resuming',both);
    assert.equal(both.length,2);
    assert(both[0][0]===2 && both[0][5]>0 && both[1][0]===1 && both[1][5]>first[5]);
    await keys('u');
    await pause();
    assert.equal(await mask(),102|128);
    await enter('nload /a');
    assert.equal(await mask(),0);
    console.log('PASS deferred delivery, two instances, typed input and cancellation');
}).catch(e=>{console.error(e);process.exitCode=1;});
