// Editor UI, save/reload and IRQ restoration on the release cartridge.
const fs = require('fs'), path = require('path'), assert = require('assert/strict');
const messages = require('./output');
const {files} = require('./disk-image');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
// First screen row from the Petmate export; keep the test independent of local assets.
const rail = Array(12).fill(100);
const mockupTitle = [...rail,
    160, 160, 160, 160, 213, 142, 148, 137, 148, 140, 133, 132, 160, 160, 160, 160,
    ...rail];
require('./shell')('editor-session', async session => {
    const {command, memory} = session;
    const screen = async () => (await session.screen()).split('\n');
    const keys = async (text, ms) => (await session.keys(text.replaceAll(' ', '\\x20'), ms)).split('\n');
    const shell = await memory(0xd020, 0xd021), vector = await memory(0x314, 0x315),
          mask = await memory(0xd01a);
    const foreground = (await memory(0x286))[0] & 15;
    function status(row, coords = messages.SYSOUT_EDIT_INITIAL_POS.trim()) {
        assert.equal(row.slice(0, 24), (' ' + coords).padEnd(24));
        assert.equal(row.slice(26), messages.SYSOUT_RUN_STOP_QUIT.trim());
    }
    function title(row, name) {
        assert.equal(row.slice(12, 28), name.padStart(Math.floor((16 + name.length) / 2)).padEnd(16));
    }
    // Wait for each injected batch to finish before replacing VICE's key queue.
    async function moveToRow(row) {
        await keys('\\x13');
        let current = 1;
        while (current < row) {
            const count = Math.min(20, row - current);
            await keys('\\x11'.repeat(count));
            current += count;
            const coords = ' Ln ' + current + ' Col 1';
            await session.until(text => text.split('\n')[24]?.startsWith(coords));
        }
    }
    let initial = await keys('edit\\x0d');
    status(initial[24]);
    title(initial[0], messages.SYSOUT_UNTITLED.trim());
    const base = (await memory(0x288))[0] * 256;
    assert.deepEqual(await memory(base, base + 39), mockupTitle,
        'title rails and fixed 16-cell reverse area match the Petmate export');
    assert.deepEqual((await memory(0xd020, 0xd021)).map(v => v & 15), [6, 6]);
    assert.deepEqual(await memory(0x314, 0x315), vector);
    assert.deepEqual(await memory(0xd01a), mask);
    assert((await memory(0xd800, 0xdbbf)).every(v => (v & 15) === 15));
    assert.deepEqual((await memory(0xdbc0, 0xdbe7)).map(v => v & 15), Array(40).fill(3),
        'cyan status bar matches the Petmate export');
    await keys('abcdefghijklmnopqrstuvwxyz');
    await keys('\\x0d'.repeat(23));
    await keys('last row');
    await keys(' '.repeat(31));
    status((await screen())[24], 'Ln 24 Col 40');
    assert((await memory(0xd828, 0xdbbf)).every(v => (v & 15) === 15),
        'typing and scrolling retain light-grey document text');
    await command(
        'screenshot "' + path.resolve('build/editor-status.png').replaceAll('\\', '/') + '" 2');
    await keys('\\x03');
    assert.equal((await screen())[24], 'Save changes (Y/N)?');
    assert((await memory(0xdbc0, 0xdbe7)).every(v => (v & 15) === 3),
        'status prompts retain cyan');
    await keys('n');
    const wide = 'a'.repeat(39) + ' ' + 'b'.repeat(40);
    await keys('edit\\x0d');
    await keys(wide.slice(0, 40));
    await keys(wide.slice(40));
    status((await screen())[24], 'Ln 1 Col 81');
    assert.equal((await screen())[1], 'b'.repeat(32));
    await keys('\\x0d');
    status((await screen())[24], 'Ln 2 Col 1');
    await keys('next\\x0d\\x0d tail ');
    await keys('\\x03y');
    await keys('wide.seq\\x0d', 2200);
    await session.until(s => s.endsWith('8:\\>'));
    await keys('edit wide.seq\\x0d', 1800);
    assert.equal((await screen())[1], 'a'.repeat(39));
    assert.equal((await screen())[2], 'next');
    assert.equal((await screen())[3], '');
    assert.equal((await screen())[4], ' tail');
    for (let i = 0; i < 4; ++i) await keys('\\x1d'.repeat(20));
    status((await screen())[24], 'Ln 1 Col 81');
    assert.equal((await screen())[1], 'b'.repeat(32));
    await keys('\\x03n');
    status((await keys('edit abcdefghijklmnop\\x0d', 1600))[24]);
    title((await screen())[0], 'ABCDEFGHIJKLMNOP');
    await keys('saved document\\x03y', 2500);
    await session.until(text => text.endsWith('8:\\>'));
    let out = await keys('edit abcdefghijklmnop\\x0d', 1600);
    assert.equal(out[1], 'saved document');
    title(out[0], 'ABCDEFGHIJKLMNOP');
    status(out[24]);
    await keys('x'); // Make a change before exercising overwrite refusal.
    await keys('\\x03y', 1500);
    assert.equal((await screen())[24], 'Overwrite existing file (Y/N)?');
    await keys('n');
    assert.equal((await screen())[24], 'File name:');
    // Another existing name must ask again; a new name saves the same document.
    await keys('abcdefghijklmnop\\x0d', 1800);
    await session.until(s => s.includes(messages.SYSOUT_OVERWRITE_FILE));
    await keys('n');
    assert.equal((await screen())[24], 'File name:');
    await keys('renamed.seq\\x0d', 2200);
    await session.until(s => s.endsWith('8:\\>'));
    await keys('edit renamed.seq\\x0d', 1800);
    assert.equal((await screen())[1], 'xaved document');
    await keys('\\x03n');
    await keys('edit abcdefghijklmnop\\x0d', 1800);
    assert.equal((await screen())[1], 'saved document', 'declining overwrite preserves the original');
    await keys('\\x03y', 1800);
    await session.until(s => s.includes(messages.SYSOUT_OVERWRITE_FILE));
    await keys('n');
    assert.equal((await screen())[24], 'File name:');
    await keys('\\x03'); // Cancel the reused save-as prompt.
    await session.until(s => s.endsWith('8:\\>'));
    await keys('edit\\x0d');
    await keys('hello\\x03y');
    out = await keys('bad,name\\x0d');
    assert(out.some(s => s.includes(messages.SYSOUT_INVALID_FILE_NAME.trim())));
    await keys('edit\\x0d');
    await keys('\\x03y');
    await keys('\\x03');
    assert.deepEqual(await memory(0xd020, 0xd021), shell);
    assert.deepEqual(await memory(0x314, 0x315), vector);
    assert.deepEqual(await memory(0xd01a), mask);
    out = await keys('edit /modern\\x0d');
    assert(out.some(s => s.includes(messages.SYSOUT_INVALID_SWITCH.trim())));
    out = await keys('help edit\\x0d');
    assert(!out.some(s => s.includes('/MODERN')));
    // Load well beyond scratch RAM, edit after scrolling, and verify persisted bytes.
    const lines = Array.from({length: 180}, (_, i) => 'row' + String(i + 1).padStart(3, '0'));
    const encoded = require('../scripts/petscii');
    const fixtures = {
        'long.seq': lines.join('\r\n') + '\r\n',
        'huge.seq': 'x'.repeat(10000),
        'edit.bat': '@echo off\redit long.seq\recho EDIT-BATCH-RESUMED\r'
    };
    await command('detach 8');
    for (const [name, text] of Object.entries(fixtures)) {
        fs.writeFileSync('build/editor-' + name, encoded(text));
        execFileSync(tool('vice', 'c1541'),
            ['-attach', session.disk, '-write', 'build/editor-' + name, name + ',s'],
            {stdio: 'pipe', windowsHide: true});
    }
    await command('attach "' + session.disk + '" 8');
    await session.enter('cls');
    await keys('edit huge.seq\\x0d', 2000);
    await session.until(s => s.includes(messages.SYSOUT_FILE_TOO_LARGE_OR_UNREADABLE.trim()));
    assert(!(await session.enter('mem /c')).includes('EDIT'), 'oversize load releases RAM');
    await session.enter('mode con color=1,0,0');
    await keys('edit.bat\\x0d', 2500);
    title((await screen())[0], 'LONG.SEQ');
    assert.deepEqual((await memory(0xd020, 0xd021)).map(v => v & 15), [6, 6]);
    await moveToRow(160);
    await keys('z');
    await session.until(text => text.split('\n')[24]?.startsWith(' Ln 160 Col 2'));
    out = await screen();
    status(out[24], 'Ln 160 Col 2');
    assert.equal(out[23], 'zow160');
    await keys('\\x13');
    assert.equal((await screen())[1], 'row001');
    await keys('\\x03y', 1600);
    await session.until(s => s.includes(messages.SYSOUT_OVERWRITE_FILE));
    await keys('y', 2500);
    // Preserve the shell's existing RUN/STOP batch-interruption prompt.
    await session.until(s => s.includes(messages.SYSOUT_TERMINATE_BATCH));
    await keys('n');
    await session.until(s => s.includes('EDIT-BATCH-RESUMED') && s.endsWith('8:\\>'));
    assert.deepEqual((await memory(0xd020, 0xd021)).map(v => v & 15), [0, 0]);
    await keys('edit long.seq\\x0d', 1800);
    await moveToRow(160);
    assert.equal((await screen())[23], 'zow160');
    await keys('\\x03n');
    assert(!(await session.enter('mem /c')).includes('EDIT'), 'editor exit releases RAM');
    await session.enter('mode con color=' + foreground + ',0,0');
    status((await keys('edit con\\x0d'))[24]);
    title((await screen())[0], 'CON');
    await keys('do not save\\x03y');
    await session.until(text => text.includes(messages.SYSOUT_OVERWRITE_FILE));
    await keys('y');
    await session.until(text => text.includes(messages.SYSOUT_INVALID_FILE_NAME));
    await keys('edit\\x0d');
    await keys('do not save\\x03y');
    await keys('8:prn\\x0d');
    await session.until(text => text.includes(messages.SYSOUT_OVERWRITE_FILE));
    await keys('y');
    await session.until(text => text.includes(messages.SYSOUT_INVALID_FILE_NAME));
    status((await keys('edit nul:\\x0d'))[24]);
    title((await screen())[0], 'NUL');
    await keys('do not save\\x03y');
    await session.until(text => text.includes(messages.SYSOUT_OVERWRITE_FILE));
    await keys('y');
    await session.until(text => text.includes(messages.SYSOUT_INVALID_FILE_NAME));
    await command('detach 8');
    const entries = files(session.disk);
    lines[159] = 'zow160';
    assert.deepEqual(entries.get('LONG.SEQ').data, encoded(lines.join('\r') + '\r'));
    assert.deepEqual(entries.get('WIDE.SEQ').data, encoded(wide + '\rnext\r\r tail '));
    assert.deepEqual(entries.get('RENAMED.SEQ').data, encoded('xaved document'));
    assert(!entries.has('CON') && !entries.has('PRN') && !entries.has('NUL'));
    console.log('PASS editor theme, scrolling, save/reload and reserved-name protection');
    // Fill the disposable disk to exercise the real drive's capacity footer.
    const image = fs.readFileSync(session.disk), bam = 17 * 21 * 256;
    let free = 0;
    for (let t = 1; t <= 35; ++t) if (t !== 18) free += image[bam + 4 * t];
    fs.writeFileSync('build/editor-filler.seq', Buffer.alloc(free * 254, 65));
    execFileSync(tool('vice', 'c1541'),
        ['-attach', session.disk, '-write', 'build/editor-filler.seq', 'filler,s'],
        {stdio: 'pipe', windowsHide: true});
    await command('attach "' + session.disk + '" 8');
    await keys('edit nofit.seq\\x0d', 1800);
    await keys('x\\x03y', 1800);
    await session.until(s => s.includes('Disk full. Continue editing (Y/N)?'));
    await keys('n');
    await session.until(s => s.endsWith('8:\\>'));
    await keys('edit long.seq\\x0d', 1800);
    await moveToRow(160);
    for (let i = 0; i < 6; ++i) {
        if (i) {
            await keys('\\x9d'.repeat(20));
            await keys('\\x9d'.repeat(20));
            await keys('\\x11');
        }
        await keys('z'.repeat(40));
    }
    await session.until(s => s.split('\n')[24]?.startsWith(' Ln 165 Col 41'));
    await keys('\\x03y', 1800);
    await session.until(s => s.includes('Disk full. Continue editing (Y/N)?'));
    await keys('y');
    status((await screen())[24], 'Ln 165 Col 41');
    assert.equal((await screen())[22], 'z'.repeat(32));
    assert((await memory(0xd828, 0xdbbf)).every(v => (v & 15) === 15));
    // Free space, but leave the drive empty for the next save attempt.
    await command('detach 8');
    assert(!files(session.disk).has('NOFIT.SEQ'));
    assert.deepEqual(files(session.disk).get('LONG.SEQ').data, entries.get('LONG.SEQ').data,
        'preflight refusal must not scratch or partially overwrite the original');
    console.log('PASS editor disk-full continuation preserves the original');
    execFileSync(tool('vice', 'c1541'), ['-attach', session.disk, '-delete', 'filler'],
        {stdio: 'pipe', windowsHide: true});
    await keys('\\x03y', 1800);
    await session.until(s => s.includes('Write failure. (R)etry or (Q)uit?'));
    await command('attach "' + session.disk + '" 8');
    await keys('r', 1800);
    await session.until(s => s.includes(messages.SYSOUT_OVERWRITE_FILE));
    await keys('y', 2500);
    await session.until(s => s.endsWith('8:\\>'));
    await command('detach 8');
    for (let i = 159; i < 165; ++i) lines[i] = 'z'.repeat(40);
    assert.deepEqual(files(session.disk).get('LONG.SEQ').data, encoded(lines.join('\r') + '\r'));
    await command('attach "' + session.disk + '" 8');
    // Start with an untitled buffer: this case tests failed-save Quit, not
    // directory loading while the reinserted drive is becoming ready.
    await keys('edit\\x0d', 1800);
    await keys('unsaved');
    await command('detach 8');
    await keys('\\x03y', 1800);
    await keys('quit.seq\\x0d');
    await session.until(s => s.includes('Write failure. (R)etry or (Q)uit?'));
    await keys('q');
    await session.until(s => s.endsWith('8:\\>'));
    assert(!(await session.enter('mem /c')).includes('EDIT'));
    console.log(
        'PASS editor theme, title/status bars, vertical scrolling, shell/IRQ restoration, save/reload, disk-full continuation and write-failure retry/quit');
}).catch(error => {
    console.error(error);
    process.exitCode = 1;
});
