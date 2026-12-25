// PAL emulated cycles from dispatch to native_enter, excluding app execution.
// Run after tests/native-examples.js builds the candidate NATIVE.D64.
const fs=require('fs'), assert=require('assert/strict');
const map=fs.readFileSync('build/easyflash/shell.map','utf8');
const hz=985248, rows=[];
const transfer=process.argv.includes('--transfer');
const drive=process.argv.includes('--1541ii')?1542:1541;
const name='native-launch'+(drive===1542?'-1541ii':'')+(transfer?'-transfer':'');
const app=fs.readFileSync('apps/marc/marc.exe');
const bodyBytes=app.length-18;
if (transfer) {
    const {execFileSync}=require('child_process'),path=require('path');
    const cc=(tool,args)=>execFileSync(process.env.CC65_HOME?
        path.join(process.env.CC65_HOME,'bin',tool):tool,args,{windowsHide:true});
    cc('ca65',['tests/native-transfer.s','-o','build/native-transfer.o']);
    cc('ld65',['-t','none','build/native-transfer.o','-o','build/native-transfer.bin']);
}
const address=(name,end=false)=>{
    const m=map.match(new RegExp('^([0-9a-f]+) - ([0-9a-f]+) : '+name+', (?:NATIVE_CODE:code|DATA:bss)$','m'));
    assert(m,name);
    return parseInt(m[end?2:1],16)-(end?1:0);
};
require('./shell')(name,async ({command,disk,memory,enter,screen})=>{
    for (const [key,value] of Object.entries({Drive8Type:drive,Drive8TrueEmulation:1,TrapDevice8:0}))
        assert((await command('resourceget "'+key+'"')).includes('='+value),key);
    assert.equal((await memory(0x02a6))[0],1);
    await command('detach 8');
    fs.copyFileSync('build/native-examples/native.d64',disk);
    await command('attach "'+disk+'" 8');
    if (!transfer) console.log(await enter('copy marc.exe 0:marc.exe',300));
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
    for (const cmd of transfer?['marc']:['marc','marc.exe','status','0:marc']) {
        for(let i=0;i<3;i++) {
            await command('keybuf '+cmd+'\\x0d');
            await stop(address('runcmd'));
            await command('stopwatch reset');
            const cart=cmd.startsWith('0:');
            const list=await stop(address(cart?'location_list':'location_file'));
            const listed=await stop(cart?listEnd:address('channel_close'));
            assert.equal((await memory(address('cachevalid')))[0],cart?1:0);
            const open=await stop(address('openreadtype'));
            // Header, body and EOF check are three calls to readio.
            const read=address('readio');
            const header=await stop(read);
            const body=await stop(read);
            if (transfer) {
                // Compare a bounded body reader in disposable VICE RAM only.
                // Assert the Oscar64 call ABI before substituting the loop.
                await stop(address('krnio_read'));
                assert.deepEqual(await memory(0x0e,0x12),[2,16,128,bodyBytes&255,bodyBytes>>8]);
                const loop=fs.readFileSync('build/native-transfer.bin');
                assert(loop.length<192);
                await command('> 0334 '+loop.toString('hex').match(/../g).join(' '));
                await command('r pc=0334');
            }
            const eof=await stop(read);
            const total=await stop(address('native_enter'));
            assert(body>header && eof>body);
            if (transfer) {
                for (let i=0;i<bodyBytes;i+=512) {
                    const chunk=app.subarray(18+i,18+i+512);
                    assert.deepEqual(await memory(0x8010+i,0x800f+i+chunk.length),[...chunk]);
                }
            }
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
},undefined,{drive,viceArgs:['-pal','-drive8truedrive','+trapdevice8']})
    .catch(e=>{console.error(e);process.exitCode=1;});
