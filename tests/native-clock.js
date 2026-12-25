// Start with an unmodified VICE clock, then supply RTC snapshots only in
// this disposable machine. The resident and shell jiffy timer remain live.
const fs=require('fs'), assert=require('assert/strict'), path=require('path');
const {tool}=require('./setup');
const file=process.argv.includes('--built')?'apps/clock/clock.com':require('../apps/clock/build');
const map=fs.readFileSync('build/easyflash/shell.map','utf8');
const range=name=>map.match(new RegExp('^(\\w+) - (\\w+) : '+name,'m')).slice(1).map(s=>parseInt(s,16));
const [gate,end]=range('clock_snapshot,'),[dt]=range('dt, BSS:system_query@stack');
const [owner]=range('view_owner,'),[bottom]=range('view_bottom,');
require('./shell')('native-clock',async ({command,memory,disk,keys,until,screen})=>{
    await command('detach 8');
    require('child_process').execFileSync(tool('vice','c1541'),['-attach',disk,'-write',file,'clock.com,p',
        '-write','apps/snap/snap.com','snap.com,p'],
        {stdio:'pipe',windowsHide:true});
    await command('attach "'+disk+'" 8');
    const poke=(p,b)=>command('> '+p.toString(16)+' '+b.map(x=>x.toString(16).padStart(2,'0')).join(' '));
    const read=async p=>(await memory(p))[0];
    const [floor]=range('move_floor,');
    async function maps(){ const [lo,hi]=await memory(floor,floor+1);return 0xc000-lo-256*hi; }
    const saved=await memory(gate,end-1);
    async function rtc(data) {
        const stub=require('./rtc-stub')(gate,dt,data);
        assert(stub.length<=end-gate);
        await poke(gate,stub);
    }
    const bar=s=>s.split('\n')[24]||'';
    const prompt=s=>s.split('\n').slice(0,24).join('\n').trimEnd().match(/(?:0|8):\\>$/) || s.endsWith('8:\\>') || s.endsWith('0:\\>');
    async function run(line,expected) {
        console.log('Running '+line);
        await keys(line+'\\x0d');
        const s=await until(prompt,65);
        if(expected)assert(s.includes(expected),s);
        return s;
    }
    async function modules(cancel=false) {
        await run('cls');
        await keys('mem /c\\x0d');
        const first=await until(s=>s.includes('Press any key to continue'));
        assert(first.includes('CLOCK.COM') && !first.includes('Memory summary:'),first);
        assert(bar(first).includes('Uptime'),first);
        await keys(cancel?'\\x03':'\\x20');
        const last=await until(prompt);
        assert.equal(last.includes('Largest program size'),!cancel,last);
        assert(bar(last).includes('Uptime'),last);
        return first;
    }
    async function sizes(free,largest) {
        const text=(await run('mem')).split('User space:').pop().replace(/[,.]/g,'');
        assert.equal(Number(text.match(/Free +(\d+)/)?.[1]),free,text);
        assert.equal(Number(text.match(/Largest program size +(\d+) bytes/)?.[1]),largest,text);
        console.log('Free',free,'largest',largest);
    }
    async function skip(n) {
        const [h,m,l]=await memory(160,162);
        const t=((h<<16)+(m<<8)+l+60*n)%5184000;
        await poke(160,[t>>16,(t>>8)&255,t&255]);
    }
    const ink=async i=>(await read(0xdbc0+i))&15;
    await run('copy clock.com 0:clock.com');
    await run('0:');
    await run('clock /?','Clock widget for MCS-DOS');
    await run('clock /blink:2','Invalid option');
    await run('clock','No clock available');
    assert.equal(await read(owner),0);
    await run('nlsfunc nl');
    await rtc([0xea,7,12,17,22,39,0]);
    await run('cls');
    const first=await run('clock /text:1 /accent:7','Thu 17-12-2026');
    assert.match(bar(first),/22:39 +Uptime 0h00m/);
    const id=await read(owner);
    assert(id);assert.equal(await read(bottom),23);
    assert.equal(await ink(1),1);assert.equal(await ink(20),7);
    await modules();
    await skip(9360);
    await until(s=>bar(s).includes('Uptime 2h36m') && bar(s).includes('22:39'));
    await command('screenshot "'+path.resolve('build/clock/clock.png').replaceAll('\\','/')+'" 2');
    await run('clock /blink:1 /accent:3');
    assert.equal(await read(owner),id);
    assert.equal(await ink(1),1);assert.equal(await ink(20),3);
    await until(s=>bar(s)[20]===' ');
    await until(s=>bar(s)[20]===':');
    await run('clock /blink:0');
    assert.equal(bar(await screen())[20],':');
    await run('clock');
    assert.equal(await read(owner),id);
    await run('clock /?','Clock widget for MCS-DOS');
    assert.equal(await read(owner),id);
    await rtc([0xe8,7,2,29,0,5,0]);
    await run('nlsfunc us');
    await skip(300);
    await until(s=>/Thu 02\/29\/2024 +12:0\da/.test(bar(s)));
    await run('clock /q');
    assert.equal(await read(owner),0);assert.equal(await read(bottom),24);
    const normal=await read(646);
    await run('clock','Thu 02/29/2024');
    assert.equal(await ink(1),normal);assert.equal(await ink(20),normal);
    // CLOCK first. Quitting it must slide SNAP up. Reinstall CLOCK and
    // remove the relocated SNAP to force CLOCK to move as well.
    const clockMap=await maps();
    console.log('CLOCK relocation bytes',clockMap);
    assert(clockMap>0 && clockMap<300);
    await run('8:snap','SNAP.COM: Installed');
    await sizes(3431,3406);
    assert((await modules(true)).includes('SNAP.COM'));
    await run('set page=off');
    await run('mem /c','Largest program size');
    await run('set page=on');
    await run('clock /quit');
    assert.equal(await read(owner),0);
    await sizes(5578,5553);
    const snapMap=await maps();
    console.log('SNAP relocation bytes',snapMap);
    assert(snapMap>0 && snapMap<300);
    await run('cls');
    assert.match(bar(await run('clock')),/Thu 02\/29\/2024/);
    const movedOwner=await read(owner);
    assert(movedOwner);
    assert.equal(await maps(),clockMap+snapMap);
    await run('snap /quitt','Invalid parameter');
    assert.equal(await maps(),clockMap+snapMap);
    await run('snap /q');
    await sizes(6045,6020);
    assert.equal(await maps(),clockMap);
    assert.equal(await read(owner),movedOwner);
    await run('clock /accent:3');
    assert.equal(await ink(20),3);
    await run('clock /q');
    assert.equal(await read(owner),0);
    assert.equal(await maps(),0);
    await sizes(8192,8167);
    // Load at a second origin, with SNAP already occupying the high end.
    await run('8:snap','SNAP.COM: Installed');
    assert.match(bar(await run('clock')),/Thu 02\/29\/2024/);
    const together=await read(owner);
    assert(together);
    assert((await modules()).includes('SNAP.COM'));
    // Too little room for a second CLOCK.COM here. Successful dispatch
    // must operate on the original instance without reloading the image.
    await run('cls');
    await run('clock /?','Clock widget for MCS-DOS');
    await run('cls');
    await run('clock /? > 0:manual');
    await run('type 0:manual','Clock widget for MCS-DOS');
    assert.equal(await read(owner),together);
    await run('clock.com /text:15/ACCENT:2');
    assert.equal(await read(owner),together);
    assert.equal(await ink(1),15);assert.equal(await ink(20),2);
    await run('clock /text:3 /blink:2');
    assert.equal(await ink(1),15);
    await run('clock /q');
    assert.equal(await read(owner),0);
    await sizes(5578,5553);
    assert.match(bar(await run('clock')),/Thu 02\/29\/2024/);
    await sizes(3431,3406);
    await run('clock /q');
    assert.equal(await read(owner),0);
    // SNAP.COM is only on drive 8. Its listener must handle QUIT on 0:.
    await run('snap /quit');
    const [mask]=range('resident_events,');
    assert.equal(await read(mask),0);
    await poke(gate,saved);
    console.log('PASS CLOCK startup, no RTC, viewport, timer, resync, INVOKE, colors, blink and co-resident removal');
}).catch(e=>{console.error(e);process.exitCode=1;});
