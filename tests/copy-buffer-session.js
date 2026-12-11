// A live batch fills the arena: cross-directory COPY must use scratch without
// damaging the batch, publishing partial data or retaining a temporary block.
const fs=require('fs'), assert=require('assert/strict');
const {execFileSync}=require('child_process'), {tool}=require('./setup');
require('./shell')('copy-buffer',async({disk,command,memory,enter,keys,until})=>{
    const map=fs.readFileSync('build/easyflash/shell.map','utf8');
    const head=parseInt(map.match(/^([\da-f]+) - [\da-f]+ : memory_blocks,/m)[1],16);
    const payload=Buffer.from(Array.from({length:1021},(_,i)=>(i*79+23)&255));
    let body='@echo off\rcopy small part\\inside /p\rpause COPY-BUFFER-PAUSED\recho COPY-BUFFER-DONE\r';
    while(body.length<7600)body+='rem '+ 'padding '.repeat(8)+'\r';
    const source=require('../scripts/petscii')(body);
    fs.writeFileSync('build/copy-buffer-small.bin',payload);
    fs.writeFileSync('build/copy-buffer-large.bat',source);
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,
        '-write','build/copy-buffer-small.bin','small,s',
        '-write','build/copy-buffer-large.bat','large.bat,s'],{stdio:'pipe',windowsHide:true});
    await command('attach "'+disk+'" 8');
    await enter('md part /size:240');
    await enter('echo old contents >part\\inside');
    await enter('cls');
    await keys('large.bat\\x0d');
    const out=await until(s=>s.includes('COPY-BUFFER-PAUSED'));
    assert(out.includes('1 file(s) copied.'),out);
    const pointer=await memory(head,head+1), p=pointer[0]|pointer[1]<<8;
    assert(p,'paused batch owns its source');
    await command('bank ram');
    const descriptor=await memory(p,p+24),size=descriptor[2]|descriptor[3]<<8,start=p+25-size;
    assert.deepEqual(descriptor.slice(0,2),[0,0],'COPY temporary block released');
    assert.equal(descriptor[23],1,'only the batch allocation remains');
    assert(start-0x8000<960,'arena gap forces scratch fallback');
    assert.deepEqual(Buffer.from(await memory(start+5,start+4+source.length)),source,'live batch bytes unchanged');
    await command('bank cpu');
    await keys('\\x20');
    const done=await until(s=>s.includes('COPY-BUFFER-DONE')&&s.endsWith('8:\\>'));
    assert(!done.includes('Syntax error'),done);
    assert.deepEqual(await memory(head,head+1),[0,0],'EOF releases the batch');
    await command('detach 8');
    const bytes=fs.readFileSync(disk),decode=require('./directory-image');
    const root=decode(bytes,40,40),part=root.get('PART'),files=decode(bytes,40,part.track,part.sector);
    assert.deepEqual(files.get('INSIDE').data,payload,'fallback copy is byte-exact');
    assert.deepEqual([...files.keys()],['INSIDE'],'no temporary or backup names remain');
    console.log('PASS cross-directory staged COPY with a full batch arena, scratch fallback, live source preservation and complete cleanup');
},undefined,{drive:1581}).catch(e=>{console.error(e);process.exitCode=1;});
