// Measure GETIN through next GETIN in the linked application.
const fs=require('fs'),assert=require('assert/strict');
const {tool}=require('./setup');
const getin=fs.readFileSync('build/batedit/batedit.asm','utf8').match(/^(\w+) : .*JSR \$ffe4/m)[1];
require('./shell')('batedit-cycles',async ({command,disk,keys,until,memory})=>{
    fs.writeFileSync('build/batedit/time.bat',require('../scripts/petscii')(
        'if errorlevel 1 goto start\r'+'echo Press a key to continue\r'.repeat(22)));
    await command('detach 8');
    require('child_process').execFileSync(tool('vice','c1541'),['-attach',disk,
        '-write','apps/batedit/batedit.exe','batedit.exe,p','-write','build/batedit/time.bat','time.bat,s'],{stdio:'pipe',windowsHide:true});
    await command('attach "'+disk+'" 8');
    await keys('batedit time\\x0d');
    await until(s=>s.includes('Ln 1 Col 1'),140);
    // A final screenshot cannot detect an intermediate blank during a redraw.
    const watch=(await command('watch store e3cf')).match(/WATCH:\s*(\d+)/i)[1];
    await keys('\\x1d');
    assert.equal((await memory(0xe3cf))[0],70,'Free label must never be cleared');
    await command('delete '+watch);
    await until(s=>s.includes('Ln 1 Col 2'));
    await keys('\\x13');
    await until(s=>s.includes('Ln 1 Col 1'));
    console.log('PASS direct status update');
    async function probe(seq,values) {
        if(seq)await keys(seq);
        const id=(await command('break exec '+getin)).match(/BREAK:\s*(\d+)/i)[1];
        await command('x');
        for(const [label,key] of values) {
            await command('> 277 '+key.toString(16));
            await command('> c6 01');
            await command('stopwatch reset');
            await command('x');
            const r=await command('r');
            assert.equal(r.match(/\.;([\da-f]{4})/i)?.[1].toLowerCase(),getin,r);
            console.log(label,(await command('stopwatch')).match(/Stopwatch:\s*(\d+)/i)[1]);
        }
        await command('delete '+id);
    }
    await probe('',[['move',29],['if line',70],['next',17],['echo line',72],['split',13]]);
    await probe('\\x13'+'\\x11'.repeat(21),[['scroll',17],['HOME',19]]);
}).catch(e=>{console.error(e);process.exitCode=1;});

