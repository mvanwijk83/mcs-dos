// Check stored metadata through listings, copies, metadata edits and compaction.
require('./setup');
const fs = require('fs'), assert = require('assert/strict');
const {readImage} = require('./easyflash-image');
require('./shell')('cartridge-timestamps', async ({enter, command, crt}) => {
    await enter('0:');
    const original = readImage(crt).files.get('AUTOEXEC.SAMPLE').modified;
    assert(original);
    const year = original[0] + original[1] * 256;
    const date = `${year}-${String(original[2]).padStart(2,'0')}-${String(original[3]).padStart(2,'0')}`;
    await enter('cls');
    let screen = await enter('dir autoexec.sample /d');
    assert(screen.includes(date), screen);
    assert(!screen.includes('Disk ID'), screen);
    await enter('copy autoexec.sample dated.txt');
    await enter('ren dated.txt renamed.txt');
    await enter('attrib +l renamed.txt');
    await enter('echo undated user file >user.txt');
    await enter('copy 8:autoexec.sample imported.txt');
    await enter('copy imported.txt duplicate.txt');
    await enter('cls');
    screen = await enter('dir imported.txt /d');
    assert(/^IMPORTED.TXT\s+SEQ\s*$/m.test(screen), screen);
    await enter('cls');
    screen = await enter('dir imported.txt /c');
    assert(/^IMPORTED.TXT\s+S\s+\d+\s*$/m.test(screen), screen);
    await enter('chkdsk /c');
    await enter('reboot');
    await enter('cls');
    screen = await enter('dir renamed.txt /c');
    assert(screen.includes(String(year).slice(-2)), screen);
    await command('detach $20');
    const files = readImage(crt).files;
    assert.deepEqual(files.get('RENAMED.TXT').modified, original);
    assert.equal(files.get('RENAMED.TXT').readonly, 1);
    for (const name of ['USER.TXT','IMPORTED.TXT','DUPLICATE.TXT'])
        assert.equal(files.get(name).modified, null, name);
    console.log('PASS persisted cartridge dates, copies, missing dates, DIR /D /C, rename, attributes, compaction and reboot');
}).catch(error => { console.error(error); process.exitCode = 1; });
