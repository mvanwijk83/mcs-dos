// Deterministic PAL CPU-cycle measurements of the actual filesystem bridge.
// Every run owns a disposable CRT. No source-extracted timing surrogate is used.
const fs = require('fs'), path = require('path'), assert = require('assert/strict');
const {readImage} = require('./easyflash-image');
const withShell = require('./shell');
const artifact = process.argv.find(a => a.startsWith('--artifact='))?.slice(11) || 'build/easyflash';
const output = process.argv.find(a => a.startsWith('--output='))?.slice(9) || 'build/cartridge-benchmark.json';
const fixtureSource = process.argv.find(a => a.startsWith('--fixture='))?.slice(10) || path.join(artifact,'MCS-DOS.crt');
const results = [];

async function main() {
    for (const large of [false, true]) {
        const profile = large ? '64000-bytes' : 'bundled';
        let fixture;
        await withShell('cart-bench-' + profile, async ({command, memory}) => {
            async function poke(address, bytes) {
                await command('> ' + address.toString(16) + ' ' + [...bytes].map(b => b.toString(16).padStart(2,'0')).join(' '));
            }
            // Reuse the now-idle loader below the caret fragment at $0380.
            // Unlike $8000-$bfff, it remains RAM during a filesystem call.
            async function run(bytes, end, timed = true) {
                await poke(0x0334, bytes);
                const bp = (await command('break exec ' + end.toString(16))).match(/BREAK:\s*(\d+)/i);
                assert(bp);
                await command('r pc=0334');
                if (timed) await command('stopwatch reset');
                let reached = false;
                for (let i=0;i<100;++i) {
                    await command('x');
                    const r = await command('r');
                    if (parseInt(r.match(/\.;([\da-f]{4})/i)?.[1],16) === end) { reached=true; break; }
                }
                assert(reached, 'bridge benchmark did not return');
                const watch = await command('stopwatch');
                await command('delete ' + bp[1]);
                assert.equal((await memory(0x804))[0],0,'filesystem operation must succeed');
                const m = watch.match(/Stopwatch:\s*(\d+)/i);
                assert(m,watch);
                return Number(m[1]);
            }
            const call = op => [0xa9,op,0x8d,0,8,0x20,0x80,8,0xea,0x4c,0x3c,0x03];
            const mount = [];
            for(let i=0;i<3;++i) mount.push(await run(call(0),0x033c));
            const [name,file] = [...fixture.files].sort((a,b)=>b[1].data.length-a[1].data.length)[0];
            await poke(0x801,[2,2]);
            await poke(0x808,Buffer.concat([Buffer.from('0:'+name,'latin1'),
                require('../scripts/petscii')(',s,r'),Buffer.from([0])]));
            await run(call(1),0x033c,false);
            const chunks = Math.min(32,Math.floor(file.data.length/120));
            assert(chunks>0);
            await poke(0x801,[2,0,120]);
            // Repeat CART_READ without emulating console output or IEC traffic.
            const read = [0xa9,2,0x8d,0,8,0xa9,chunks,0x8d,0x7f,0x03,
                0x20,0x80,8,0xce,0x7f,0x03,0xd0,0xf8,0xea,0x4c,0x46,0x03];
            const readCycles = await run(read,0x0346);
            const expected = [...file.data.subarray(chunks*120-120,chunks*120)];
            assert.deepEqual(await memory(0x808,0x87f),expected,'last read chunk is byte-exact');
            const result = {profile,fixtureSha256:require('crypto').createHash('sha256').update(fixture.sides[0]).update(fixture.sides[1]).digest('hex'),
                files:fixture.files.size,payloadBytes:[...fixture.files.values()].reduce((s,f)=>s+f.data.length,0),
                mountCycles:mount,readBytes:chunks*120,readCycles,cyclesPerReadByte:readCycles/(chunks*120)};
            results.push(result);console.log(JSON.stringify(result));
        }, crt => {
            fs.copyFileSync(path.join(artifact,'MCS-DOS.crt'),crt);
            let sides;
            if(large) {
                fs.writeFileSync('build/BENCH.BIN',Buffer.from(Array.from({length:64000},(_,i)=>(i*73+19)&255)));
                fs.utimesSync('build/BENCH.BIN',new Date('2026-01-01T00:00:00Z'),new Date('2026-01-01T00:00:00Z'));
                const image = require('../scripts/journal-image')(['BENCH.BIN']).image;
                sides=[image,Buffer.alloc(65536,255)];
            } else sides=readImage(fixtureSource).sides;
            const b=fs.readFileSync(crt);
            for(let at=64;at<b.length;at+=b.readUInt32BE(at+4)) {
                const bank=b.readUInt16BE(at+10),address=b.readUInt16BE(at+12);
                if(bank>=56&&bank<=63) {
                    sides[address===0x8000?0:1].copy(b,at+16,(bank-56)*8192,(bank-55)*8192);
                }
            }
            fs.writeFileSync(crt,b);
            fixture=readImage(crt);
        });
    }
    fs.writeFileSync(output,JSON.stringify({artifact,fixtureSource,results},null,2));
}
main().catch(e=>{console.error(e);process.exitCode=1;});
