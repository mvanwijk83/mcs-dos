// Exercise the distributed COM on a 1541 with the complete example disk.
const assert=require('assert/strict');
const {root}=require('./setup');
async function fileman({command,keys,memory,until,screen}) {
    const snapshot=name=>command('screenshot "'+root.replaceAll('\\','/')+'/build/fileman/'+name+'.png" 2');
    const regs=async()=>[...await memory(0xd020,0xd021),...await memory(0xd018),...await memory(0x286)];
    const before=await regs();
    const ready=part=>until(s=>s.includes(part)&&!s.includes('Reading...'),300);
    await keys('fileman\\x0d');
    const left=await ready('status.com');
    assert(left.includes('8:\\') && !left.includes('0:\\') && left.match(/Name/g).length===1,left);
    assert(left.includes('pathinfo.com') && left.includes('CRSRNav1Drive'),left);
    assert(left.includes('<none>'),left);
    // Petmate row 21, including the two T junctions above the status bar.
    const rule=Array(18).fill(64);
    assert.deepEqual(await memory(0xe348,0xe36f),[107,...rule,113,113,...rule,115]);
    assert.deepEqual(await memory(0xe01b,0xe020),[60,14,15,14,5,62]);
    const legend=JSON.parse(require('fs').readFileSync('assets/fileman1.petmate')).framebufs[0].framebuf[24];
    assert.deepEqual(await memory(0xe3c0,0xe3e7),legend.map(c=>c.code));
    assert.deepEqual((await memory(0xdbc0,0xdbe7)).map(c=>c&15),legend.map(c=>c.color));
    await snapshot('startup');
    await keys('\\x20');
    const info=await ready('1 BL');
    assert(!info.includes('*status.com'),info);
    const hidden=await keys('\\x20');
    assert(!hidden.includes('1 BL')&&!hidden.includes('Reading...'),hidden);
    await keys('\\x20');
    await ready('1 BL');
    await keys('\\x11');
    const moved=await screen();
    assert(!moved.includes('*status.com') && !moved.includes('1 BL'),moved);
    await command('bank ram');
    const cells=await memory(0xe050,0xe08f);
    await command('bank cpu');
    assert.equal(cells[0],93);
    assert(cells[41]&128);
    await keys('\\x1d');
    assert.deepEqual(await memory(0xe01b,0xe020),[188,142,143,142,133,190]);
    const empty=await screen();
    assert.equal(await keys('\\x86\\x87\\x8b\\x20'),empty);
    await snapshot('empty');
    await keys('\\x85');
    const picker=await ready('Select drive');
    assert(picker.includes('0: 8:'),picker);
    await snapshot('picker');
    assert((await keys('\\x20')).includes('Select drive'));
    const cancelled=await keys('\\x03');
    assert(cancelled.includes('<none>') && !cancelled.includes('1 BL') && !cancelled.includes('Select drive'),cancelled);
    await keys('\\x85');
    await ready('Select drive');
    await keys('\\x0d');
    await ready('autoexec.bat');
    await keys('\\x20');
    const both=await until(t=>/autoexec.bat +\d+/.test(t));
    assert(!both.includes('*status.com') && /autoexec.bat +\d+/.test(both),both);
    await snapshot('panes');
    const switched=await keys('\\x9d');
    assert(!switched.includes('*autoexec.bat') && !/autoexec.bat +\d+/.test(switched),switched);
    await keys('\\x91\\x20');
    const leftAgain=await ready('1 BL');
    assert(!leftAgain.includes('*autoexec.bat') && leftAgain.includes('1 BL'),leftAgain);
    await keys('\\x11');
    await keys('\\x11'.repeat(9));
    await keys('\\x11'.repeat(9));
    const second=await ready('fileman.com');
    assert(second.includes('driveinfo.com') && second.includes('demo.bat') && !second.includes('1 BL'),second);
    await snapshot('page2');
    await keys('\\x91');
    const first=await ready('status.com');
    assert(first.includes('pathinfo.com') && !first.includes('demo.bat'),first);
    await keys('\\x03');
    const end=await until(s=>s.endsWith('8:\\>'));
    await snapshot('exit');
    const banner=['FILEMAN v1.0 - File manager for MCS-DOS','(C)2026 MCS Labs'];
    assert.equal(end,[...banner,'','8:\\>'].join('\n'));
    const ink=await memory(0xd800,0xd84f);
    for (const [row,line] of banner.entries())
        for (let i=0;i<line.length;++i)
            assert.equal(ink[40*row+i]&15,before[3]&15,'restored shell ink');
    assert.deepEqual(await regs(),before);
    console.log('PASS FILEMAN panes, drive picker, Petmate legend, on-demand info, page boundaries, exit banner and shell colours');
}
module.exports=fileman;
if (require.main===module) {
    const disk=require('../sdk/examples');
    require('./shell')('fileman',async session=>{
        await session.command('detach 8');
        await session.command('attach "'+disk+'" 8');
        await fileman(session);
    }).catch(e=>{console.error(e);process.exitCode=1;});
}
