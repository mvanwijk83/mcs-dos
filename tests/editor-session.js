// Editor UI, save/reload and IRQ restoration on the release cartridge.
const fs = require('fs'), path = require('path'), assert = require('assert/strict');
const messages = require('./output');
const {files} = require('./disk-image');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
// First screen row from the Petmate export; keep the test independent of local assets.
const rail = Array(11).fill(64);
const mockupTitle = [112, ...rail,
    160, 160, 160, 160, 213, 142, 148, 137, 148, 140, 133, 132, 160, 160, 160, 160,
    ...rail, 110];
const mockup = require('./editor-frame.json').chars;
const frameOnly = process.argv.includes('--frame-only');
// Text assertions exclude frame cells; raw code/color assertions below verify
// those independently, including while the status bar contains a prompt.
function editorRows(text) {
    const rows=text.split('\n');
    if(rows[0]?.[0]==='p'&&rows[0]?.[39]==='n'&&rows[23]?.[0]==='m'&&rows[23]?.[39]==='}'){
        for(let y=1;y<=22;++y)rows[y]=rows[y].slice(1,39).trimEnd();
        const status=rows[24].slice(1,39).trimEnd();
        rows[24]=(status.startsWith('Ln ')?' ':'')+status;
    }
    return rows;
}
require('./shell')(frameOnly?'editor-frame':'editor-session', async session => {
    const {command, memory} = session;
    const screen = async () => editorRows(await session.screen());
    const keys = async (text, ms) => editorRows(await session.keys(text.replaceAll(' ', '\\x20'), ms));
    const shell = await memory(0xd020, 0xd021), vector = await memory(0x314, 0x315),
          mask = await memory(0xd01a);
    const foreground = (await memory(0x286))[0] & 15;
    const capacity = require('./source').constant('COMMAND_SCRATCH_SIZE') + 8167;
    function status(row, coords = messages.SYSOUT_EDIT_INITIAL_POS.trim(), free) {
        const prefix = (' '+coords).padEnd(14)+' Free:';
        assert(row.startsWith(prefix),row);
        assert(/^\d+ *$/.test(row.slice(prefix.length,24)),row);
        if(free!==undefined) assert.equal(Number(row.slice(prefix.length,24)), free);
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
            await session.until(text => editorRows(text)[24]?.startsWith(coords));
        }
    }
    const base = (await memory(0x288))[0] * 256;
    async function palette(){
        const colors=(await memory(0xd800,0xdbe7)).map(v=>v&15);
        const codes=await memory(base,base+999);
        for(let x=0;x<40;++x){
            assert.equal(colors[x],x>=12&&x<28?15:14,'title palette');
            assert.equal(colors[920+x],14,'bottom rail palette');
            assert.equal(colors[960+x],3,'status palette');
        }
        for(let y=1;y<=22;++y){
            assert.equal(colors[y*40],14,'left rail palette');
            assert(colors.slice(y*40+1,y*40+39).every(c=>c===15),'document palette');
            assert.equal(colors[y*40+39],codes[y*40+39]===62?3:14,'overflow/rail palette');
        }
    }
    // Reconstruct the document behind the mockup, adding one hidden character
    // wherever Petmate shows a clipped line. Keep the fixture in the test tree:
    // the author's assets directory is intentionally ignored by Git.
    const document=mockup.slice(1,23).map(row=>{
        const chars=row.slice(1,39).map(c=>c<32?c+64:c<64?c:c+32);
        if(row[39]===62)chars.push(65);
        else while(chars.at(-1)===32)chars.pop();
        return Buffer.from(chars);
    });
    const mockText=Buffer.concat(document.flatMap(row=>[row,Buffer.from([13])]));
    // The historic mockup predates the live counter. Insert its reverse screen codes.
    mockup[24].splice(15,9,198,18+128,5+128,5+128,58+128,
        ...[...String(capacity-mockText.length)].map(c=>c.charCodeAt(0)+128));
    fs.writeFileSync('build/editor-mockup.seq',mockText);
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',session.disk,'-write','build/editor-mockup.seq','readme.txt,s'],
        {stdio:'pipe',windowsHide:true});
    await command('attach "'+session.disk+'" 8');
    await keys('edit readme.txt\\x0d',1800);
    assert.deepEqual(await memory(base,base+999),mockup.flat(),'full screen matches newedit2b screen codes');
    await palette();
    assert.equal((await memory(0xd000))[0],32,'caret starts inside the frame');
    const sprite=(await memory(0xd015))[0];
    await command('> d015 '+(sprite&254).toString(16));
    await command('screenshot "'+path.resolve('build/editor-frame.png').replaceAll('\\','/')+'" 2');
    await command('> d015 '+sprite.toString(16));
    await keys('\\x11'.repeat(8));
    assert.equal((await memory(base+9*40+39))[0],62);
    await keys('\\x1d'.repeat(38));
    await session.until(s=>editorRows(s)[24]?.startsWith(' Ln 9 Col 39'));
    assert.equal((await memory(base+9*40+39))[0],93,'panning removes the right overflow marker');
    await palette();
    await keys('\\x13');
    await keys('\\x11'.repeat(20));await keys('\\x11'.repeat(2));
    await session.until(s=>editorRows(s)[24]?.startsWith(' Ln 23 Col 1'));
    assert.equal((await memory(base+8*40+39))[0],62,'scroll moves the overflow marker with its line');
    assert.deepEqual(await memory(base+920,base+959),mockup[23],'scroll preserves the bottom rail');
    await palette();
    await keys('\\x13');
    assert.deepEqual(await memory(base,base+999),mockup.flat(),'HOME restores the complete mockup');
    await keys('\\x03n');
    console.log('PASS newedit2b screen codes, frame palette, caret, horizontal overflow and marker scrolling');
    if(frameOnly)return;
    let initial = await keys('edit\\x0d');
    status(initial[24],undefined,capacity);
    title(initial[0], messages.SYSOUT_UNTITLED.trim());
    assert.deepEqual(await memory(base, base + 39), mockupTitle,
        'title rails and fixed 16-cell reverse area match the Petmate export');
    assert.deepEqual((await memory(0xd020, 0xd021)).map(v => v & 15), [6, 6]);
    assert.deepEqual(await memory(0x314, 0x315), vector);
    assert.deepEqual(await memory(0xd01a), mask);
    await palette();
    assert.deepEqual((await memory(0xdbc0, 0xdbe7)).map(v => v & 15), Array(40).fill(3),
        'cyan status bar matches the Petmate export');
    await keys('abcdefghijklmnopqrstuvwxyz');
    await keys('\\x0d'.repeat(23));
    await keys('last row');
    await keys(' '.repeat(31));
    status((await screen())[24], 'Ln 24 Col 40',capacity-88);
    await palette();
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
    status((await screen())[24], 'Ln 2 Col 1',capacity-81);
    await keys('next\\x0d\\x0d tail ');
    await keys('\\x03y');
    await keys('wide.seq\\x0d', 2200);
    await session.until(s => s.endsWith('8:\\>'));
    await keys('edit wide.seq\\x0d', 1800);
    assert.equal((await screen())[1], 'a'.repeat(38));
    assert.equal((await memory(base+79))[0],62,'long line has a cyan right overflow marker');
    await palette();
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
    status(out[24],undefined,capacity-14);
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
    await session.until(text => editorRows(text)[24]?.startsWith(' Ln 160 Col 2'));
    out = await screen();
    status(out[24], 'Ln 160 Col 2');
    assert.equal(out[22], 'zow160');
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
    status((await screen())[24],undefined,capacity-180*7);
    await moveToRow(160);
    assert.equal((await screen())[22], 'zow160');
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
    await session.until(s => editorRows(s)[24]?.startsWith(' Ln 165 Col 41'));
    await keys('\\x03y', 1800);
    await session.until(s => s.includes('Disk full. Continue editing (Y/N)?'));
    await keys('y');
    status((await screen())[24], 'Ln 165 Col 41');
    assert.equal((await screen())[22], 'z'.repeat(32));
    await palette();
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
