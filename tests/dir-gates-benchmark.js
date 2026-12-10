// Actual DIR handlers and decimal gate/body timings in an owned 1581 session.
const fs=require('fs'),path=require('path'),assert=require('assert/strict');
const {execFileSync}=require('child_process'),{tool}=require('./setup');
const artifact=process.argv.find(a=>a.startsWith('--artifact='))?.slice(11)||'build/easyflash';
const output=process.argv.find(a=>a.startsWith('--output='))?.slice(9)||'build/dir-gates-benchmark.json';
const compare=process.argv.find(a=>a.startsWith('--compare='))?.slice(10);
const renderOnly=process.argv.includes('--render-only');
const tag=path.basename(artifact),map=fs.readFileSync(path.join(artifact,'shell.map'),'utf8');
const assembly=fs.readFileSync(path.join(artifact,'shell.asm'),'utf8');
const address=name=>{
    const m=map.match(new RegExp('^([\\da-f]+) - [\\da-f]+ : '+name+',','m'));
    assert(m,name);return parseInt(m[1],16);
};
const hash=bytes=>require('crypto').createHash('sha256').update(bytes).digest('hex');
const result={artifact,decimal:[],hostRows:[]};
require('./shell')('dir-gates-'+tag,async({disk,command,memory,enter,until})=>{
    const poke=(p,bytes)=>command('> '+p.toString(16)+' '+[...bytes].map(b=>b.toString(16).padStart(2,'0')).join(' '));
    const breakpoint=async p=>{
        const m=(await command('break exec '+p.toString(16))).match(/BREAK:\s*(\d+)/i);assert(m);return m[1];
    };
    async function registers(){
        const r=await command('r'),m=r.match(/\.;([\da-f]{4})\s+[\da-f]{2}\s+[\da-f]{2}\s+[\da-f]{2}\s+([\da-f]{2})/i);
        assert(m,r);return {pc:parseInt(m[1],16),sp:parseInt(m[2],16)};
    }
    async function reach(pc,bank){
        for(let i=0;i<500;++i){
            await command('x');const r=await registers();
            if(r.pc===pc&&(bank===undefined||(await memory(0x7f5))[0]===bank))return r;
        }
        assert.fail('did not reach '+pc.toString(16));
    }
    async function cyclesTo(end){
        const point=await breakpoint(end);await command('stopwatch reset');await reach(end);
        const watch=await command('stopwatch');await command('delete '+point);
        const cycles=Number(watch.match(/Stopwatch:\s*(\d+)/i)?.[1]);assert(cycles>0,watch);return cycles;
    }
    if(!renderOnly){
    await command('detach 8');
    const args=['-attach',disk];
    for(let i=0;i<4;++i){
        const name='build/p5-payload-'+tag+'-'+i;
        fs.writeFileSync(name,Buffer.alloc([1,256,4096,16384][i],65+i));
        for(let j=0;j<24;++j)args.push('-write',name,'f'+String(i*24+j).padStart(3,'0')+',s');
    }
    execFileSync(tool('vice','c1541'),args,{stdio:'pipe',windowsHide:true});
    result.diskSha256=hash(fs.readFileSync(disk));
    await command('attach "'+disk+'" 8');await enter('set page=off');
    for(const cmd of ['dir','dir >nul']){
        await enter('cls');
        const pc=address('bank_dircmd'),point=await breakpoint(pc);
        const body=assembly.split('\nbank_dircmd:')[1].split('--------------------------------------------------------------------')[0];
        const bank=parseInt(body.match(/^([\da-f]{2}):[\da-f]{4} :/m)[1],16);
        await command('keybuf '+cmd+'\\x0d');const r=await reach(pc,bank);
        await command('delete '+point);
        const stack=await memory(0x101+r.sp,0x102+r.sp),end=(stack[0]|stack[1]<<8)+1;
        assert(end<0x8000);const cycles=await cyclesTo(end);
        await command('x');const text=await until(s=>s.endsWith('8:\\>'));
        if(cmd==='dir'){
            assert(text.includes('99 File(s)'),text);
            result.screen=await memory(0xe000,0xe3e7);
            result.colors=(await memory(0xd800,0xdbe7)).map(v=>v&15);
        }
        result[cmd==='dir'?'dirCycles':'nulCycles']=cycles;
        console.log(cmd+': '+cycles+' cycles');
    }
    }
    // Isolate rendering from IEC latency using the actual host-row gate,
    // compiled formatter and screen output. Records are already fetched RAM
    // entries, as they are when an Ultimate/SD2IEC caller reaches host_row().
    const rowGate=assembly.split('\nhost_row:')[1].split('--------------------------------------------------------------------')[0];
    const loads=[...rowGate.matchAll(/: (?:ad|bd) [^\n]*?LDA \$([\da-f]{4})[^\n]*\(sstack/g)]
        .map(m=>parseInt(m[1],16));
    const rowArgs=Math.min(...loads);
    assert(rowArgs>=0xc800&&rowArgs+7<=0xd000);
    assert(/LDX #\$03/.test(rowGate),'known seven-byte specialized host-row argument frame');
    const entry=Buffer.alloc(29);Buffer.from('SAMPLE.BIN').copy(entry);
    entry[19]=16;entry[20]=3;entry[21]=2;
    await poke(0xc300,entry);await poke(0xc350,[0]);
    await poke(address('noseparators'),[0]);await poke(address('locale')+1,[44]);
    await poke(address('dir_dates'),[0]);await poke(address('outputkind'),[0]);
    for(const value of [512,1048576,1073741824]){
        await poke(0xc340,[(value>>>0)&255,(value>>>8)&255,(value>>>16)&255,(value>>>24)&255,1,0]);
        await poke(address('ox'),[0]);await poke(address('oy'),[0]);
        await command('bank ram');await command('f e000 e3e7 20');await command('f d800 dbe7 07');await command('bank cpu');
        await command('> de02 07');await command('> de00 11');await poke(0x7f5,[17]);
        const code=[],pushCall=name=>{const p=address(name);code.push(0x20,p&255,p>>8);};
        pushCall('consoleline');code.push(0xa9,64,0x8d,0x7f,0x03);
        const loop=0x334+code.length;
        for(const [i,v]of [0,0xc3,0,0x50,0xc3,0x40,0xc3].entries())
            code.push(0xa9,v,0x8d,(rowArgs+i)&255,(rowArgs+i)>>8);
        pushCall('host_row');code.push(0xce,0x7f,0x03,0xd0,(loop-(0x334+code.length+2))&255);
        const end=0x334+code.length;code.push(0xea,0x4c,end&255,end>>8);
        assert(end<0x37f);
        await poke(0x334,code);await command('r pc=0334');
        const cycles=await cyclesTo(end);
        const row={value,cycles,screen:await memory(0xe000,0xe3e7),colors:(await memory(0xd800,0xdbe7)).map(v=>v&15)};
        assert(require('./monitor').rows(row.screen).join('\n').includes('SAMPLE.BIN'));
        result.hostRows.push(row);console.log('64 host rows, '+value+' bytes: '+cycles+' cycles');
    }
    // Nothing resumes the shell after these probes: calls may clobber its ZP.
    // Discover the gate's argument registers from its linked forwarding loop.
    const gate=assembly.split('\ndecimal:')[1].split('--------------------------------------------------------------------')[0];
    const arg=gate.match(/: b5 ([\da-f]{2}) __ LDA P\d+,x[^\n]*\(bytes \+ 0\)/i);
    assert(arg,'decimal gate argument forwarding');
    const gateArg=parseInt(arg[1],16);
    // Keep bad-line/sprite DMA out of the isolated helper cycle counts too.
    // Full DIR and host-row rendering above retain the ordinary live display.
    await command('> d011 0b');await command('> d015 00');
    // DEN is latched per frame. Run past two frames before timing helpers.
    await poke(0x334,[0x78,0xa0,32,0xa2,0,0xca,0xd0,0xfd,0x88,0xd0,0xf8,0xea,0x4c,0x3f,3]);
    await command('r pc=0334');await cyclesTo(0x33f);
    await poke(address('noseparators'),[0]);await poke(address('locale')+1,[44]);
    for(const value of [0,1,123,999,1000,65535,65536,16776960,4294967295]){
        const row={value};
        for(const [name,param]of [['decimal',gateArg],['bank_decimal',0x0d]]){
            await command('> de02 07');await command('> de00 0f');await poke(0x7f5,[15]);
            // Separate helper/gate costs from incidental KERNAL IRQ work.
            // The owned session is discarded after these isolated probes.
            const code=[0x78];
            for(let i=0;i<4;++i)code.push(0xa9,(value>>>i*8)&255,0x85,param+i);
            const target=address(name);code.push(0x20,target&255,target>>8);
            const end=0x334+code.length;code.push(0xea,0x4c,end&255,end>>8);
            await poke(0x334,code);await command('r pc=0334');
            row[name]=await cyclesTo(end);
            const acc=await memory(0x1b,0x1c),p=acc[0]|acc[1]<<8;
            const bytes=await memory(p,p+13),endText=bytes.indexOf(0);
            assert(endText>=0);
            const shown=Buffer.from(bytes.slice(0,endText)).toString('latin1');
            assert.equal(shown,value.toLocaleString('en-US'),name+' output');
        }
        result.decimal.push(row);
    }
    if(!renderOnly)assert.equal(hash(fs.readFileSync(disk)),result.diskSha256,'read-only benchmark');
    if(compare){
        const before=JSON.parse(fs.readFileSync(compare));
        if(!renderOnly){
            for(const key of ['diskSha256','screen','colors'])assert.deepEqual(result[key],before[key],key);
            result.dirSpeedup=before.dirCycles/result.dirCycles;result.nulSpeedup=before.nulCycles/result.nulCycles;
        }
        for(let i=0;i<result.hostRows.length;++i){
            for(const key of ['value','screen','colors'])assert.deepEqual(result.hostRows[i][key],before.hostRows[i][key],key);
            result.hostRows[i].speedup=before.hostRows[i].cycles/result.hostRows[i].cycles;
        }
    }
    fs.writeFileSync(output,JSON.stringify(result,null,2));
    console.log(JSON.stringify({artifact,dirCycles:result.dirCycles,nulCycles:result.nulCycles,decimal:result.decimal}));
},crt=>fs.copyFileSync(path.join(artifact,'MCS-DOS.crt'),crt),{drive:1581})
    .catch(e=>{console.error(e);process.exitCode=1;});
