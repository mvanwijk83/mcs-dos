// Compare real command handlers in disposable cartridges and 1581 images.
const fs = require('fs'), path = require('path'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const withShell = require('./shell');
const artifact = process.argv.find(a => a.startsWith('--artifact='))?.slice(11) || 'build/easyflash';
const output = process.argv.find(a => a.startsWith('--output='))?.slice(9) || 'build/maintenance-benchmark.json';
const compare = process.argv.find(a => a.startsWith('--compare='))?.slice(10);
const tag = path.basename(artifact);
const map = fs.readFileSync(path.join(artifact, 'shell.map'), 'utf8');
const layout = JSON.parse(fs.readFileSync(path.join(artifact, 'layout.json')));
const address = name => {
    const m = map.match(new RegExp('^([\\da-f]+) - [\\da-f]+ : ' + name + ',', 'm'));
    assert(m, name); return parseInt(m[1], 16);
};
const payload = Buffer.from(Array.from({length:24000}, (_,i)=>(i*73+19)&255));
const text = Buffer.from(Array.from({length:4096}, (_,i)=>i%73===72?13:32+(i*19)%224));
const results = {};
withShell('maintenance-bench-'+tag, async ({command, memory, enter, until, disk}) => {
    const registers = async () => {
        const r = await command('r');
        const m = r.match(/\.;([\da-f]{4})\s+[\da-f]{2}\s+[\da-f]{2}\s+[\da-f]{2}\s+([\da-f]{2})/i);
        assert(m,r); return {pc:parseInt(m[1],16),sp:parseInt(m[2],16)};
    };
    async function breakpoint(at) {
        const b = (await command('break exec '+at.toString(16))).match(/BREAK:\s*(\d+)/i);
        assert(b); return b[1];
    }
    async function reach(pc,bank) {
        for(let i=0;i<500;++i) {
            await command('x');
            const r = await registers();
            if(r.pc===pc && (bank===undefined || (await memory(0x7f5))[0]===bank))return r;
        }
        assert.fail('command did not reach $'+pc.toString(16));
    }
    async function timed(cmd,name,bankName) {
        const pc=address(name), bank=layout.commandBanks.find(b=>b.name===bankName).bank;
        const entry=await breakpoint(pc);
        await command('keybuf '+cmd.replaceAll('\\','\\x5c')+'\\x0d');
        const r=await reach(pc,bank);
        await command('delete '+entry);
        const stack=await memory(0x100+r.sp+1,0x100+r.sp+2);
        const end=(stack[0]|stack[1]<<8)+1;
        assert(end<0x8000,'handler returns to resident gate');
        const exit=await breakpoint(end);
        await command('stopwatch reset');
        await reach(end);
        const watch=await command('stopwatch');
        await command('delete '+exit);
        const cycles=Number(watch.match(/Stopwatch:\s*(\d+)/i)?.[1]);
        assert(cycles>0,watch);
        await command('x'); await until(s=>s.endsWith('8:\\>'));
        return cycles;
    }
    await enter('set page=off');
    await enter('cls');
    results.typeCycles=await timed('type 0:console.txt','bank_typecmd','fileutil');
    results.screen=await memory(0xe000,0xe3e7);
    results.colors=(await memory(0xd800,0xdbe7)).map(v=>v&15);
    const cursor=await memory(0xd1,0xd6);
    assert.equal(cursor[0]|cursor[1]<<8,0xe000+40*cursor[5],'KERNAL row pointer follows cursor');
    results.cursor={x:cursor[2],y:cursor[5]};

    // Load the deterministic source through the host before partition creation.
    await command('detach 8');
    const source='build/maintenance-bench-'+tag+'.bin';
    fs.writeFileSync(source,payload);
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',source,'big,s'],{stdio:'pipe',windowsHide:true});
    await command('attach "'+disk+'" 8');
    await enter('md part /size:240');
    results.copyCycles=await timed('copy big part\\copied /p','bank_copyfile','transfer');
    // Decode the physical destination independently, with no shell read-back.
    await command('detach 8');
    const bytes=fs.readFileSync(disk), decode=require('./directory-image');
    const root=decode(bytes,40,40), part=root.get('PART');
    assert(part,'partition was created');
    const files=decode(bytes,40,part.track,part.sector);
    assert.deepEqual(files.get('COPIED')?.data,payload,'cross-directory copy is byte-exact');
    assert(![...files.keys()].some(n=>/^MCS\d\d\.TMP$/.test(n)),'no staging files remain');
    const ptr=await memory(address('memory_blocks'),address('memory_blocks')+1);
    assert.deepEqual(ptr,[0,0],'COPY releases temporary arena allocation');
    results.payloadSha256=require('crypto').createHash('sha256').update(payload).digest('hex');
    results.textSha256=require('crypto').createHash('sha256').update(text).digest('hex');
    if(compare){
        const before=JSON.parse(fs.readFileSync(compare));
        for(const key of ['screen','colors','cursor','textSha256','payloadSha256'])
            assert.deepEqual(results[key],before[key],key+' agrees with baseline');
        results.typeSpeedup=before.typeCycles/results.typeCycles;
        results.copySpeedup=before.copyCycles/results.copyCycles;
    }
    fs.writeFileSync(output,JSON.stringify({artifact,...results},null,2));
    console.log(JSON.stringify({artifact,typeCycles:results.typeCycles,copyCycles:results.copyCycles}));
}, crt => {
    fs.copyFileSync(path.join(artifact,'MCS-DOS.crt'),crt);
    const name='CONSOLE.TXT';fs.writeFileSync('build/'+name,text);
    fs.utimesSync('build/'+name,new Date('2026-01-01T00:00:00Z'),new Date('2026-01-01T00:00:00Z'));
    const image=require('../scripts/journal-image')([name]).image;
    const b=fs.readFileSync(crt);
    for(let p=64;p<b.length;p+=b.readUInt32BE(p+4)) {
        const bank=b.readUInt16BE(p+10),side=b.readUInt16BE(p+12);
        if(bank>=56&&bank<=63) {
            const start=(bank-56)*8192;
            (side===0x8000?image:Buffer.alloc(65536,255)).copy(b,p+16,start,start+8192);
        }
    }
    fs.writeFileSync(crt,b);
}, {drive:1581}).catch(e=>{console.error(e);process.exitCode=1;});
