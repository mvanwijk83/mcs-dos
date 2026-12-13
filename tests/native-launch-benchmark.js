// PAL emulated cycles from dispatch to native_enter, excluding app execution.
// Run after tests/native-examples.js builds the candidate NATIVE.D64.
const fs=require('fs'), assert=require('assert/strict');
const map=fs.readFileSync('build/easyflash/shell.map','utf8');
const hz=985248, rows=[];
const filtered=process.argv.includes('--filtered');
const name=filtered?'native-launch-filtered':'native-launch';
const address=(name,end=false)=>{
    const m=map.match(new RegExp('^([0-9a-f]+) - ([0-9a-f]+) : '+name+', (?:NATIVE_CODE:code|DATA:bss)$','m'));
    assert(m,name);
    return parseInt(m[end?2:1],16)-(end?1:0);
};
require('./shell')(name,async ({command,disk,memory,enter,screen})=>{
    for (const [key,value] of Object.entries({Drive8Type:1541,Drive8TrueEmulation:1,TrapDevice8:0}))
        assert((await command('resourceget "'+key+'"')).includes('='+value),key);
    assert.equal((await memory(0x02a6))[0],1);
    await command('detach 8');
    fs.copyFileSync('build/native-examples/native.d64',disk);
    await command('attach "'+disk+'" 8');
    if (!filtered) console.log(await enter('copy marc.com 0:marc.com',300));
    const listEnd=address('location_list',true);
    assert.equal((await memory(listEnd))[0],0x60);
    async function stop(pc) {
        const id=(await command('break exec '+pc.toString(16))).match(/BREAK:\s*(\d+)/i)[1];
        for(let i=0;i<300;i++) {
            await command('x');
            if (parseInt((await command('r')).match(/\.;([\da-f]{4})/i)?.[1],16)===pc) {
                const cycles=Number((await command('stopwatch')).match(/Stopwatch:\s*(\d+)/i)[1]);
                await command('delete '+id);
                return cycles;
            }
        }
        throw Error('Missed '+pc.toString(16)+'\n'+await screen());
    }
    for (const cmd of filtered?['marc']:['marc','marc.com','status','0:marc']) {
        for(let i=0;i<3;i++) {
            await command('keybuf '+cmd+'\\x0d');
            await stop(address('runcmd'));
            await command('stopwatch reset');
            const list=await stop(address('location_list'));
            if (filtered) {
                // In this disposable session only, substitute $0:MARC* at
                // SETNAM. Scratch at $8000 is free until the loader runs.
                await stop(address('directory_open'));
                await stop(0xffbd);
                const regs=await command('r');
                assert(/\.;ffbd\s+01\s/i.test(regs),regs);
                await command('> 8000 24 30 3a 4d 41 52 43 2a');
                await command('r a=08');
                await command('r x=00');
                await command('r y=80');
            }
            const listed=await stop(listEnd);
            if (filtered) assert.equal((await memory(address('count')))[0],1);
            const open=await stop(address('openreadtype'));
            // Header, body and EOF check are three calls to readio.
            const read=address('readio');
            const header=await stop(read);
            const body=await stop(read);
            const eof=await stop(read);
            const total=await stop(address('native_enter'));
            assert(body>header && eof>body);
            const row={cmd,list:listed-list,lookup:open,open:header-open,
                header:body-header,body:eof-body,finish:total-eof,total};
            console.log(row);
            rows.push(row);
            await stop(address('input'));
        }
    }
    fs.writeFileSync('build/'+name+'.json',JSON.stringify({hz,rows},null,2));
    console.table([...new Set(rows.map(r=>r.cmd))].map(cmd=>{
        const values=rows.filter(r=>r.cmd===cmd), result={cmd};
        for(const k of Object.keys(values[0]).slice(1))
            result[k]=+(values.map(r=>r[k]).sort((a,b)=>a-b)[1]/hz).toFixed(4);
        return result;
    }));
},undefined,{drive:1541,viceArgs:['-pal','-drive8truedrive','+trapdevice8']})
    .catch(e=>{console.error(e);process.exitCode=1;});
