// Compare quiet prompt polling and the complete banked dispatch in PAL VICE.
// Pass a saved file prefix (.asm + .crt) to measure an earlier build's poll.
const fs=require('fs'), assert=require('assert/strict');
const prior=process.argv[2], prefix=prior || 'build/easyflash/shell';
const asm=fs.readFileSync(prefix+'.asm','utf8');
const readPC=pattern=>parseInt(asm.match(pattern)[1],16);
const poll=readPC(/^05:(\w+) : .*JSR .*\(bank_controlkey\./m);
const call=prior?0:readPC(/^05:(\w+) : .*JSR .*\(resident_service\./m);
require('./shell')(prior?'poll-old':'poll-current',async ({command,enter,disk,memory})=>{
    assert.equal((await memory(0x2a6))[0],1);
    async function point(pc) {
        const response=await command('break exec '+pc.toString(16));
        return response.match(/BREAK:\s*(\d+)/i)[1];
    }
    async function stop(pc,op) {
        for(let tries=0;tries<40;++tries) {
            await command('x');
            const regs=(await command('r')).match(/\.;([\da-f]{4})\s+([\da-f]{2})/i);
            if(parseInt(regs?.[1],16)===pc && (!op || parseInt(regs[2],16)===op)) return;
        }
        throw Error('Missed '+pc.toString(16));
    }
    async function measure(pc,span,n,op) {
        const start=await point(pc),end=span?await point(pc+span):0;
        const samples=[];
        for(let i=0;i<n;++i) {
            await stop(pc,op);
            await command('stopwatch reset');
            await stop(pc+span);
            samples.push(Number((await command('stopwatch')).match(/Stopwatch:\s*(\d+)/i)[1]));
        }
        await command('delete '+start);
        if(end) await command('delete '+end);
        return samples;
    }
    console.log(prefix,'empty poll',await measure(poll,0,5));
    if(prior) return;
    await command('detach 8');
    fs.copyFileSync('build/native-examples/native.d64',disk);
    await command('attach "'+disk+'" 8');
    for(let i=1;i<=3;i++) {
        await enter('events',200);
        if(i===2) continue;
        console.log(i,'residents: poll',await measure(poll,0,5),'periodic dispatch',await measure(call,3,7,12));
    }
    await enter('unload /a');
    await enter('events io',200);
    console.log('one deferred callback',await measure(require('./resident-turn').filePC,3,7));
},prior?crt=>fs.copyFileSync(prefix+'.crt',crt):undefined)
.catch(e=>{console.error(e);process.exitCode=1;});
