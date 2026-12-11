// Actual COPY command timing on a stock, true-drive-emulated PAL 1541.
// Run against separately built artifacts; every operation resets its D64 fixture.
const fs = require('fs'), path = require('path'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const withShell = require('./shell');
const arg = (name, fallback) => process.argv.find(a => a.startsWith('--'+name+'='))?.slice(name.length+3) || fallback;
const artifact = arg('artifact', 'build/easyflash');
const output = arg('output', 'build/replacement-benchmark.json');
const repeats = Number(arg('repeats', '3'));
const filter = arg('filter', '');
const target = arg('target', 'target');
const operations = arg('operations', 'all');
assert(Number.isInteger(repeats)&&repeats>0,'Positive integer --repeats required');
assert(['all','replace','new'].includes(operations),'Invalid --operations');
const tag = arg('tag', path.basename(path.dirname(artifact)));
const map = fs.readFileSync(path.join(artifact,'shell.map'),'utf8');
const address = name => {
    const m = map.match(new RegExp('^([\\da-f]+) - [\\da-f]+ : '+name+',','m'));
    assert(m,name); return parseInt(m[1],16);
};
const payload = size => Buffer.from(Array.from({length:size},(_,i)=>(i*73+19)&255));
const fixtures = new Map(), results = [];
fs.mkdirSync('build/replacement-fixtures',{recursive:true});
for (const size of [256,16384]) {
    fs.writeFileSync('build/SOURCE'+size,payload(size));
    fs.utimesSync('build/SOURCE'+size,new Date('2026-01-01Z'),new Date('2026-01-01Z'));
    fs.writeFileSync('build/replacement-fixtures/old'+size,Buffer.alloc(size,0x55));
    fs.writeFileSync('build/replacement-fixtures/filler',Buffer.from([42]));
    for (const crowded of [false,true]) for (const overwrite of [false,true]) {
        const key = [size,crowded,overwrite].join('-');
        const disk = 'build/replacement-fixtures/'+key+'.d64';
        if (!fs.existsSync(disk)) {
            const args = ['-format','bench,mc','d64',disk,'-attach',disk];
            for(let i=0;i<(crowded?100:2);++i)
                args.push('-write','build/replacement-fixtures/filler','f'+String(i).padStart(3,'0')+',s');
            args.push('-write','build/SOURCE'+size,'source,s');
            if(overwrite)args.push('-write','build/replacement-fixtures/old'+size,'target,s');
            execFileSync(tool('vice','c1541'),args,{stdio:'pipe',windowsHide:true});
        }
        fixtures.set(key,disk);
    }
}
withShell('replacement-'+tag,async ({command,memory,until,disk,enter,screen}) => {
    const settings = {};
    for (const resource of ['Drive8Type','Drive8TrueEmulation','TrapDevice8','MachineVideoStandard'])
        settings[resource] = await command('resourceget "'+resource+'"');
    assert(settings.Drive8TrueEmulation.includes('=1'), 'true drive emulation required');
    console.log(JSON.stringify({settings}));
    const registers = async () => {
        const r = await command('r');
        const m = r.match(/\.;([\da-f]{4})\s+[\da-f]{2}\s+[\da-f]{2}\s+[\da-f]{2}\s+([\da-f]{2})/i);
        assert(m,r);return {pc:parseInt(m[1],16),sp:parseInt(m[2],16)};
    };
    const breakpoint = async pc => {
        const response=await command('break exec '+pc.toString(16));
        assert(!/ERROR|syntax/i.test(response),response);
        const m=response.match(/BREAK:\s*(\d+)/i);
        assert(m); return m[1];
    };
    async function reach(pc) {
        for(let i=0;i<1000;++i){
            await command('x');
            const r=await registers();
            if(r.pc===pc)return r;
            if(i%100===99) console.log(JSON.stringify({waitingFor:pc.toString(16),pc:r.pc.toString(16),screen:await screen()}));
        }
        assert.fail('COPY did not reach '+pc.toString(16));
    }
    await enter('set page=off');
    for(const mode of ['disk-copy','cartridge-write']) for(const size of [256,16384])
    for(const crowded of [false,true]) for(const overwrite of [false,true]) {
        if(filter && ![mode,size,crowded?'crowded':'sparse',overwrite?'replace':'new'].join('-').includes(filter))continue;
        if(operations==='replace'&&!overwrite || operations==='new'&&overwrite)continue;
        assert(target==='target'||!overwrite,'Custom target names require new-file cases');
        const cycles=[];
        for(let run=0;run<repeats;++run){
            console.log(JSON.stringify({running:{tag,mode,size,crowded,overwrite,run}}));
            await command('detach 8');
            fs.copyFileSync(fixtures.get([size,crowded,overwrite].join('-')),disk);
            await command('attach "'+disk+'" 8');
            await enter('diskinit 8:');
            await command('> '+address('cachevalid').toString(16)+' 00');
            const pc=address('execute');
            const entry=await breakpoint(pc);
            const source=mode==='disk-copy'?'source':'0:source'+size;
            await command('keybuf copy '+source+' '+target+' /p\\x0d');
            await reach(pc);
            await command('delete '+entry);
            const end=address('input');
            const exit=await breakpoint(end);
            await command('stopwatch reset');
            await reach(end);
            const watch=await command('stopwatch');
            cycles.push(Number(watch.match(/Stopwatch:\s*(\d+)/i)?.[1]));
            assert(cycles.at(-1)>0,watch);
            await command('delete '+exit);
            await command('x');
            await until(s=>s.endsWith('8:\\>'));
            await command('detach 8');
            const files=require('./disk-image').files(disk);
            assert.deepEqual(files.get(target.toUpperCase())?.data,payload(size),'persisted replacement is byte-exact');
            assert.deepEqual(files.get('SOURCE')?.data,payload(size),'disk source remains intact');
            assert.equal(files.size,(crowded?100:2)+2,'no temporary/backup files remain');
        }
        const median=[...cycles].sort((a,b)=>a-b)[Math.floor(cycles.length/2)];
        const row={mode,size,directoryFillers:crowded?100:2,overwrite,cycles,median,seconds:median/985248};
        results.push(row);console.log(JSON.stringify(row));
        fs.writeFileSync(output,JSON.stringify({artifact,tag,drive:1541,settings,palCyclesPerSecond:985248,repeats,results},null,2));
    }
},crt=>{
    fs.copyFileSync(path.join(artifact,'MCS-DOS.crt'),crt);
    const {image}=require('../scripts/journal-image')(['SOURCE256','SOURCE16384']);
    const bytes=fs.readFileSync(crt);
    for(let at=64;at<bytes.length;at+=bytes.readUInt32BE(at+4)){
        const bank=bytes.readUInt16BE(at+10),side=bytes.readUInt16BE(at+12);
        if(bank>=56&&bank<=63){
            const start=(bank-56)*8192;
            (side===0x8000?image:Buffer.alloc(65536,255)).copy(bytes,at+16,start,start+8192);
        }
    }
    fs.writeFileSync(crt,bytes);
},{drive:1541,viceArgs:['-pal','-drive8truedrive','+trapdevice8']}).catch(e=>{console.error(e);process.exitCode=1;});
