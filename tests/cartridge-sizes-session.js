// Compare DIR with the source binary and the actual live cartridge records.
const {tool} = require('./setup');
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {readImage} = require('./easyflash-image');
require('./shell')('cartridge-sizes', async ({enter, command, disk, crt}) => {
    const source = 'apps/fileman/fileman.com', data = fs.readFileSync(source);
    await command('detach 8');
    execFileSync(tool('vice','c1541'), ['-attach', disk, '-write', source, 'fileman.com,p'],
        {stdio:'pipe', windowsHide:true});
    await command('attach "' + disk + '" 8');
    await enter('copy fileman.com 0:fileman.com', 400);
    async function listing(line) {
        await enter('cls');
        return (await enter(line)).replace(/,(?=\d)/g, '');
    }
    const normal = await listing('dir 0:fileman.com');
    console.log(normal);
    const row = /^FILEMAN\.COM\s+PRG\s+(\d+) \( *(\d+) bl\)/m.exec(normal);
    assert(row, normal);
    assert.equal(+row[1], data.length);
    assert.equal(+row[2], Math.ceil(data.length / 254));
    assert(normal.includes(data.length + ' bytes'), normal);
    const compact = await listing('dir 0:fileman.com /c');
    assert(compact.split('\n').some(line => line.startsWith('FILEMAN.COM ') &&
        line.includes(String(data.length))), compact);
    await enter('echo long name >0:aa.tst');
    await enter('echo z >0:zz.tst');
    const sorted = await listing('dir 0:*.tst /os');
    assert(/^ZZ\.TST .*[\s\S]+^AA\.TST /m.test(sorted), sorted);
    await command('detach $20');
    const files = readImage(crt).files;
    assert.deepEqual(files.get('FILEMAN.COM').data, data);
    const sum = names => names.reduce((n, name) => n + files.get(name).data.length, 0);
    assert(sorted.includes(sum(['AA.TST','ZZ.TST']) + ' bytes\n'), sorted);
    assert(sorted.includes((64000 - sum([...files.keys()])) + ' bytes free'), sorted);
    console.log('PASS cartridge lengths, logical blocks, compact rows, size sort, filtered totals and free bytes');
}).catch(error => { console.error(error); process.exitCode = 1; });
