// Time the linked command resolver, stopping before opening the executable.
// The same STATUS.COM returns 42 on both media. Only disposable images change.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const map = fs.readFileSync('build/easyflash/shell.map','utf8');
const address = (name,end=false) => {
    const m = map.match(new RegExp('^([0-9a-f]+) - ([0-9a-f]+) : '+name+',','m'));
    return end ? parseInt(m[2],16)-1 : parseInt(m[1],16);
};
const hz = 985248;
const log = {build:require('../build/easyflash/layout.json').buildNumber,hz,settings:{},rows:[]};
const file = 'build/native-lookup-benchmark.json';
const hex = n => n.toString(16);
require('./shell')('lookup-benchmark',async ({command,memory,disk,enter,screen})=>{
    for (const key of ['Drive8Type','Drive8TrueEmulation','MachineVideoStandard','TrapDevice8'])
        log.settings[key] = (await command('resourceget "'+key+'"')).trim().split('\n')[0];
    console.log(log.settings);
    assert(log.settings.Drive8TrueEmulation.includes('=1'));
    assert(log.settings.Drive8Type.includes('=1541'));
    assert(log.settings.TrapDevice8.includes('=0'));
    assert.equal((await memory(0x02a6))[0],1,'PAL KERNAL timing');
    // Both directories have ten entries, with STATUS.COM ninth.
    await command('detach 8');
    const status = 'build/bench-status.com';
    fs.writeFileSync(status,Buffer.from([0,128,76,16,128,77,67,83,68,1,0,0,0,19,0,19,0,0,169,42,96]));
    const args = ['-format','bench,23','d64',disk,'-attach',disk];
    for (let i=0;i<8;i++) args.push('-write',status,'f'+i+',p');
    args.push('-write',status,'status.com,p','-write',status,'last,p');
    execFileSync(tool('vice','c1541'),args,{windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    await enter('copy status.com 0:status.com');
    await enter('copy status.com 0:remote.com');
    const points = {};
    for (const key of ['runcmd','findfile','openreadtype','input','error']) {
        const reply = await command('break exec '+hex(address(key)));
        points[key] = reply.match(/BREAK:\s*(\d+)/i)[1];
    }
    async function reach(key, end=address(key)) {
        for (let i=0;i<160;i++) {
            await command('x');
            const r = await command('r');
            const pc = parseInt(r.match(/\.;([\da-f]{4})/i)?.[1],16);
            if (pc === end) return r;
            if (Object.keys(points).some(k=>address(k)===pc))
                assert.fail('Expected '+key+' at '+r+'\n'+await screen());
        }
        assert.fail('Timeout reaching '+key);
    }
    async function cycles() {
        const watch = await command('stopwatch');
        const n = Number(watch.match(/Stopwatch:\s*(\d+)/i)?.[1]);
        assert(n>0,watch);
        return n;
    }
    // Banked callers can share a return PC with unrelated code in another
    // bank. Stop on the resident gate's own RTS, before the six-cycle return.
    async function onReturn(name) {
        const pc = address(name,true);
        assert(pc<0x8000 && (await memory(pc))[0]===0x60,name+' gate must end in RTS');
        const id = (await command('break exec '+hex(pc))).match(/BREAK:\s*(\d+)/i)[1];
        return async ()=>{
            await reach('return',pc);
            await command('delete '+id);
            return cycles();
        };
    }
    // nav_finish invalidates the directory between commands. Split out the
    // directory read so disk rotation cannot swamp the cost of cached retries.
    async function sample(medium,cmd) {
        await command('keybuf '+cmd+'\\x0d');
        await reach('runcmd');
        assert.equal((await memory(address('cachevalid')))[0],0);
        await command('stopwatch reset');
        await reach('findfile');
        const before = await cycles();
        const probeEnd = await onReturn('findfile');
        await command('disable '+points.findfile);
        const bp = (await command('break exec '+hex(address('location_list')))).match(/BREAK:\s*(\d+)/i)[1];
        await reach('location_list');
        const listEnd = await onReturn('location_list');
        const start = await cycles();
        await command('delete '+bp);
        const listed = await listEnd();
        const first = await probeEnd();
        assert(listed-start > 10000 && first-listed < 10000,'expected a directory read then a RAM scan');
        assert.equal((await memory(address('cachevalid')))[0],1);
        assert.equal((await memory(address('count')))[0],10);
        await reach('openreadtype');
        const lookup = await cycles();
        await command('enable '+points.findfile);
        await reach('input');
        const total = await cycles();
        assert.equal((await memory(address('errorlevel')))[0],42);
        const row = {medium,cmd,before,firstProbe:first-before,after:lookup-first,
            list:listed-start,scan:lookup-listed,lookup,total};
        log.rows.push(row);
        fs.writeFileSync(file,JSON.stringify(log,null,2));
        console.log(row);
    }
    for (const medium of ['disk','cart']) {
        if (medium==='cart') {
            await command('keybuf 0:\\x0d');
            await reach('input');
        }
        for (let i=0;i<3;i++) {
            await sample(medium,'status.com');
            await sample(medium,'status');
            if (medium==='disk') {
                await sample('fallback','remote');
                await sample('fallback','0:remote.com');
            }
        }
    }
    for (const id of Object.values(points)) await command('delete '+id);
    const summary = [];
    for (const key of new Set(log.rows.map(r=>r.medium+' '+r.cmd))) {
        const rows = log.rows.filter(r=>r.medium+' '+r.cmd===key);
        assert.equal(rows.length,3);
        const ms = (field,exclude) => +(rows.map(r=>r[field]-(exclude?r[exclude]:0))
            .sort((a,b)=>a-b)[1]*1000/hz).toFixed(3);
        summary.push({key,lookupMs:ms('lookup'),scanMs:ms('scan'),withoutListMs:ms('lookup','list'),
            afterMs:ms('after'),totalMs:ms('total')});
    }
    console.table(summary);
    console.log('PASS',log.rows.length,'timed launches',file);
},undefined,{drive:1541,viceArgs:['-pal','-drive8truedrive','+trapdevice8']}).catch(e=>{console.error(e);process.exitCode=1;});
