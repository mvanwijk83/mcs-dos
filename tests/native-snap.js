// Simulate KERNAL scan state at the editor's GETIN return. Only the
// disposable images attached by shell.js are changed.
const fs=require('fs'), assert=require('assert/strict');
const asm=fs.readFileSync('build/easyflash/shell.asm','utf8');
const read=parseInt(asm.match(/^05:(\w+) : .*JSR .*\(shell_getch\./m)[1],16)+3;
const io=require('./resident-turn').filePC;
const hex=n=>n.toString(16);
const floppy=process.argv.includes('--1541'), configured=process.argv.includes('--path');
assert(!(configured && floppy));
require('./shell')('native-snap-'+(configured?'path':floppy?8:0),async ({command,memory,screen,enter,until,disk})=>{
    await command('detach 8');
    fs.copyFileSync(process.env.NATIVE_TEST_DISK || 'build/native-examples/native.d64',disk);
    await command('attach "'+disk+'" 8');
    async function stop(addr) {
        const id=(await command('break exec '+hex(addr))).match(/BREAK:\s*(\d+)/i)[1];
        for(let i=0;i<60;++i) {
            await command('x');
            const r=(await command('r')).match(/\.;([\da-f]{4})/i);
            if(parseInt(r?.[1],16)===addr && (await memory(0x7f5))[0]===5) {
                await command('delete '+id);
                return;
            }
        }
        throw Error('Missed '+hex(addr)+'\n'+await screen());
    }
    async function chord(key,mod,scan,view=false) {
        await command('> 277 '+hex(key));
        await command('> c6 01');
        await stop(read);
        await command('> c5 '+hex(scan));
        await command('> 28d '+hex(mod));
        await stop(io);
        assert.equal((await memory(0xd015))[0]&1,0);
        if (!view) await stop(io+3);
    }
    async function run(cmd,expect) {
        const s=await enter(cmd,200);
        console.log(s.split('\n').slice(-5).join('\n'));
        if(expect) assert(s.includes(expect),s);
    }
    const cells=()=>memory(0xe000,0xe3e7);
    async function dismiss() {
        await command('> 277 03');
        await command('> c6 01');
        await stop(io+3);
    }
    // Release a fixed neighbour first. SNAP must still handle keys and
    // deferred file operations after moving to the top of the arena.
    await run('atsr');
    await run('snap','SNAP.COM: Installed');
    await run('unload atsr');
    await run('limit','Exclusive limit $95B1');
    await run('snap','Already installed');
    if(configured) {
        await run('set snappath=7:');
        await chord(19,4,13,true);
        await until(s=>s.includes('SNAP: DOS 04'),30);
        await dismiss();
        await run('set snappath=0:\\');
    } else if(!floppy) await run('0:');
    await run('echo SNAP-ONE');
    const before=await cells();
    await chord(19,4,13);
    assert.deepEqual(await cells(),before);
    if(floppy) {
        // Check the actual SEQ bytes independently of SNAP's own decoder.
        await command('detach 8');
        const out=disk+'.snp';
        require('child_process').execFileSync(require('./setup').tool('vice','c1541'),
            ['-attach',disk,'-read','1.snp,s',out],{windowsHide:true,stdio:'pipe'});
        assert.deepEqual(fs.readFileSync(out),Buffer.from(before.map(cell=>{
            const c=cell&127;
            return c+[64,0,128,64][c>>5];
        })));
        await command('attach "'+disk+'" 8');
    }
    if(configured) {
        await run('info 0:1.snp','Bytes: 1000');
        await run('set snappath=');
        // Current drive 8 has no slot 1. Neither key may touch drive 0.
        await chord(0x90,4,56);
        await chord(0x81,2,56);
        await run('set snappath=0:');
    }
    await run('echo SNAP-TWO');
    const after=await cells();
    await chord(0x90,4,56,true);
    await until(s=>!s.includes('SNAP-TWO') && s.includes('SNAP-ONE'),30);
    assert.deepEqual(await cells(),before.map(c=>c&127));
    await dismiss();
    assert.deepEqual(await cells(),after);
    await chord(0x81,2,56);
    await chord(0x90,4,56);
    assert.deepEqual(await cells(),after);
    if(process.argv.includes('--rollover')) {
        for(let i=2;i<=12;i++) {
            await run('echo FRAME-'+i);
            await chord(19,4,13);
        }
        for(const [key,scan,frame] of [[0x92,35,10],[0x90,56,11],[5,59,12]]) {
            await chord(key,4,scan,true);
            await until(s=>s.includes('FRAME-'+frame) && (frame===12 || !s.includes('FRAME-'+(frame+1))),30);
            await dismiss();
        }
    }
    await run('8:snap /quit');
    await run('8:limit','Exclusive limit $9FE7');
    await run('8:snap','SNAP.COM: Installed');
    await run('8:snap quit');
    await run('8:limit','Exclusive limit $9FE7');
    await run('8:snap','SNAP.COM: Installed');
    await run('snap q');
    await run('8:limit','Exclusive limit $9FE7');
    console.log('PASS SNAP save, view, STOP, delete, missing file and Q/QUIT');
},undefined,floppy?{drive:1541,viceArgs:['-pal','-drive8truedrive','+trapdevice8']}:{}).catch(e=>{console.error(e);process.exitCode=1;});
