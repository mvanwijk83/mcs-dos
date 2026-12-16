// Start FILEMAN on a non-root working directory. Exercise real 1581
// partitions and a SUBST root without changing either shell directory.
const assert=require('assert/strict');
const {execFileSync}=require('child_process');
const {tool}=require('./setup');
const file=require('../apps/fileman/build');
require('./shell')('fileman-dirs',async ({command,disk,keys,enter,until})=>{
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',file,'fileman.com,p'],
        {windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    await enter('md dir1 /size:400');
    await enter('subst 9: 8:\\dir1');
    const cd=await enter('cd dir1');
    assert(cd.includes('8:\\DIR1>'),cd);
    await enter('mode drv ids=dos');
    await keys('a:\\x5cfileman\\x0d');
    const first=await until(t=>t.includes('Name') && !t.includes('Reading...'),300);
    console.log(first);
    assert(first.includes('A:\\dir1') && first.includes('..               D'),first);
    // The parent link must never trigger a file action.
    const guarded=await keys('\\x86\\x87\\x8b\\x20');
    assert.equal(guarded,first);
    await keys('\\x0d');
    const parent=await until(t=>t.includes('dir1             D')&&!t.includes('Reading...'),160);
    console.log(parent);
    const index=parent.split('\n').findIndex(line=>line.includes('dir1             D'))-2;
    assert(index>=0);
    for(let i=0;i<index;++i) await keys('\\x11');
    await keys('\\x0d');
    await until(t=>t.includes('..               D') && !t.includes('Reading...'),160);
    await keys('\\x1d\\x85');
    const picker=await until(t=>t.includes('Select drive'),80);
    assert(picker.includes('0: A: B:'),picker);
    await keys('\\x1d\\x1d\\x0d');
    const alias=await until(t=>t.includes('B:\\') && !t.includes('Reading...'),160);
    assert.equal(alias.split('..               D').length,2,alias);
    await keys('\\x03');
    const end=await until(t=>t.endsWith('A:\\DIR1>'));
    assert.equal(end,'FILEMAN v1.0 - File manager for MCS-DOS\n(C)2026 MCS Labs\n\nA:\\DIR1>');
    console.log(end,'PASS 1581 parent, child, drive letters and SUBST root');
},undefined,{drive:1581}).catch(e=>{console.error(e);process.exitCode=1;});
