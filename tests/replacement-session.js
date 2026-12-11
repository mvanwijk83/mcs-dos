// Real 1541 publication: short/16-character names, lookalikes, MOVE and DOS limits.
const fs=require('fs'), assert=require('assert/strict');
const {execFileSync}=require('child_process'), {tool}=require('./setup');
const {files}=require('./disk-image');
const payload=Buffer.from(Array.from({length:256},(_,i)=>(i*73+19)&255));
const moved=Buffer.from('MOVE REPLACEMENT\r');
const keeper=Buffer.from('KEEP THIS FILE\r');
require('./shell')('replacement',async({disk,command,enter})=>{
    await command('detach 8');
    const expected=new Map([...files(disk)].map(([name,e])=>[name,e.data]));
    const additions=new Map([
        ['source',payload],['moving',moved],['1',keeper],['2',keeper],
        ['abcdefghijklmno0',keeper],['abcdefghijklmno1',keeper],
        ['firstparta',Buffer.from('FIRST\r')],['secondprt',Buffer.from('SECOND\r')]
    ]);
    const args=['-attach',disk];
    let i=0;
    for(const [name,bytes] of additions){
        const file='build/replacement-fixture-'+(i++)+'.bin';fs.writeFileSync(file,bytes);
        args.push('-write',file,name+',s');expected.set(name.toUpperCase(),bytes);
    }
    execFileSync(tool('vice','c1541'),args,{stdio:'pipe',windowsHide:true});
    await command('attach "'+disk+'" 8');
    await enter('diskinit 8:');
    async function copied(cmd){
        await enter('cls');const out=await enter(cmd);
        assert(out.includes('1 file(s) copied.'),out);
    }
    for(const target of ['0','abcdefghijklmnop']){
        await copied('copy source '+target+' /p');
        await copied('copy source '+target+' /p');
        expected.set(target.toUpperCase(),payload);
    }
    // Exactly 40 bytes after staging: preserve all 16 destination characters.
    assert.equal('c0:abcdefghijklmnop=firstparta,secondprt'.length,40);
    await copied('copy firstparta+secondprt abcdefghijklmnop /p');
    expected.set('ABCDEFGHIJKLMNOP',Buffer.from('FIRST\rSECOND\r'));
    await enter('attrib +l abcdefghijklmnop');
    for(const cmd of ['copy source abcdefghijklmnop /p','move moving abcdefghijklmnop /p',
                     'del abcdefghijklmnop /p']){
        await enter('cls');const out=await enter(cmd);assert(out.includes('File is locked'),out);
    }
    await enter('attrib -l abcdefghijklmnop');
    await enter('cls');const out=await enter('move moving abcdefghijklmnop /p');
    assert(out.includes('1 file(s) moved.'),out);
    expected.delete('MOVING');expected.set('ABCDEFGHIJKLMNOP',moved);
    await command('detach 8');
    const actual=files(disk);
    assert.deepEqual([...actual.keys()].sort(),[...expected.keys()].sort(),'exact directory: no spare files remain');
    for(const [name,bytes] of expected)assert.deepEqual(actual.get(name).data,bytes,name+' persisted unchanged or replaced exactly');
    console.log('PASS 1541 numeric/16-character replacements, occupied lookalikes, exact 40-byte concatenation, locked COPY/MOVE/DEL, MOVE source cleanup and persisted directory');
},undefined,{drive:1541,viceArgs:['-pal','-drive8truedrive','+trapdevice8']})
    .catch(e=>{console.error(e);process.exitCode=1;});
