// Real ROMH/hidden RAM, disk publication, media swaps and both stack margins.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process'), {tool} = require('./setup');
require('./shell')('maintenance', async ({disk, command, memory, enter, keys, until}) => {
    async function contents(name) {
        await enter('cls');
        return enter('type ' + name);
    }
    const layout = JSON.parse(fs.readFileSync('build/easyflash/layout.json'));
    const registers = await command('r');
    const sp = registers.match(/\.;[\da-f]{4}\s+[\da-f]{2}\s+[\da-f]{2}\s+[\da-f]{2}\s+([\da-f]{2})/i);
    assert(sp, registers);
    const csp = await memory(0x23, 0x24), top = csp[0] | csp[1] << 8;
    assert(top >= layout.stack.start && top < layout.stack.end);
    await command(`f 100 ${(0x100 + parseInt(sp[1], 16) - 1).toString(16)} aa`);
    await command(`f ${layout.stack.start.toString(16)} ${(top - 1).toString(16)} aa`);

    // 1581 subpartition VOL/DIR must restore the selected path after reading
    // root metadata. This traverses the actual bank_rootmetadata cartridge code.
    await enter('md part /size:240');
    await enter('cd part');
    for (const cmd of ['vol', 'dir']) {
        const out = await enter(cmd);
        assert(out.endsWith('8:\\PART>'), out);
        assert(!out.includes('Disk error'), out);
        assert(out.includes('Disk ID is MC'), out);
    }
    console.log('PASS real 1581 subpartition VOL/DIR restores the selected path');
    await enter('echo new contents >source.txt');
    await enter('echo old contents >target.txt');
    let out = await enter('copy source.txt target.txt /p');
    assert(out.includes('1 file(s) copied.'), out);
    out = await contents('target.txt'); assert(out.includes('new contents'), out);
    out = await enter('dir /b');
    assert.deepEqual(out.toUpperCase().split('\n').map(s=>s.trim()).filter(s=>s.startsWith('TARGET.TX')),
        ['TARGET.TXT'],'no recognizable spare names remain');
    // Same-device cross-directory COPY goes through append/reopen and staging.
    await enter('copy source.txt 8:\\root.txt /p');
    out = await contents('8:\\root.txt'); assert(out.includes('new contents'), out);
    await enter('type source.txt >8:\\redirect.txt');
    out = await contents('8:\\redirect.txt'); assert(out.includes('new contents'), out);
    await enter('copy source.txt+target.txt target.txt /p');
    // COPY onto an input is rejected before staging or altering that input.
    out = await contents('target.txt'); assert(out.includes('new contents'),out);
    out = await enter('copy source.txt+target.txt joined.txt /p');
    assert(out.includes('1 file(s) copied.'),out);
    out = await contents('joined.txt'); assert.equal((out.match(/new contents/g)||[]).length,2,out);
    await enter('cd\\');
    await enter('copy root.txt 0:root.txt /p');
    await enter('type 0:root.txt');
    await enter('mem /c');
    await enter('chkdsk 0:');
    console.log('PASS same-directory and cross-directory staged disk copies');

    // Same label AND disk ID: identity-only invalidation would still be stale.
    const second = 'build/test-maintenance-second.d81';
    const child = 'build/maintenance-child.txt';
    const outer = 'build/maintenance-outer.txt';
    const deep = 'build/maintenance-deep.txt';
    fs.writeFileSync(child, require('../scripts/petscii')('@echo off\recho SWAP-NEW\r'));
    fs.writeFileSync(outer, require('../scripts/petscii')('@echo off\rfor %%a in (A B) do call deep.bat\r'));
    fs.writeFileSync(deep, require('../scripts/petscii')('@echo off\rtype 0:root.txt >>0:stack.txt\r'));
    execFileSync(tool('vice','c1541'), ['-format','test,mc','d81',second,'-attach',second,'-write',child,'child.bat,s',
        '-write',outer,'outer.bat,s','-write',deep,'deep.bat,s'],
        {stdio:'pipe',windowsHide:true});
    await enter('echo @echo off >child.bat');
    await enter('echo echo SWAP-OLD >>child.bat');
    await enter('echo @echo off >0:swap.bat');
    await enter('echo call 8:child.bat >>0:swap.bat');
    await enter('echo pause SWAP-NOW >>0:swap.bat');
    await enter('echo call 8:child.bat >>0:swap.bat');
    await enter('echo echo SWAP-DONE >>0:swap.bat');
    await enter('cls');
    await keys('0:swap.bat\\x0d');
    out = await until(s => s.includes('SWAP-NOW'));
    assert(out.includes('SWAP-OLD'), out);
    await command('detach 8');
    await command(`attach "${require('path').resolve(second).replaceAll('\\','/')}" 8`);
    await keys('\\x20');
    out = await until(s => s.includes('SWAP-DONE') && s.endsWith('8:\\>'));
    assert(out.includes('SWAP-NEW'), out);
    console.log('PASS 1581 subpartition metadata, staged overwrites and same-ID physical disk swap during CALL');

    // Include nested CALL/FOR/redirection and cartridge writes in the watermark.
    out = await enter('outer.bat');
    assert(!out.includes('Syntax error'),out);
    const hw = await memory(0x100,0x1ff), cs = await memory(layout.stack.start,layout.stack.end-1);
    const hwFree = hw.findIndex(v => v !== 0xaa), cFree = cs.findIndex(v => v !== 0xaa);
    assert(hwFree >= 48, '6502 stack headroom: ' + hwFree);
    assert(cFree >= 48, 'Dynamic C stack headroom: ' + cFree);
    console.log(`Measured stack headroom: hardware ${hwFree} bytes, dynamic C ${cFree} bytes`);
    await enter('cls');
    out = await enter('type 0:stack.txt');
    assert.equal((out.match(/new contents/g)||[]).length,2,out);
}, undefined, {drive:1581}).catch(error => {console.error(error);process.exitCode=1;});
