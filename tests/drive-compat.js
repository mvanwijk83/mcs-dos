const messages = require('./output');
const {tool} = require('./setup');
// Owns VICE and disposable images only. Run after node scripts/build.js.
const fs = require('fs'), net = require('net'), path = require('path'),
      assert = require('assert/strict');
const {spawn, execFileSync} = require('child_process');
const root = path.resolve('.').replaceAll('\\', '/');
const delay = ms => new Promise(r => setTimeout(r, ms));
let child, socket, launchError, monitorPort;
const command = require('./vice-command')(() => socket);
const monitor = require('./monitor');
async function memory(first, last = first) {
    return monitor.memory(command, first, last);
}
async function screen() {
    const base = (await memory(0x288))[0] * 256;
    await command('bank ram');
    const bytes = await memory(base, base + 999);
    await command('bank cpu');
    return monitor.rows(bytes).join('\n');
}

async function enter(s, ms = 500) {
    await command('keybuf ' + s + '\\x0d');
    await command('x');
    await delay(ms);
    return screen();
}
async function check(cmd, text, ms = 500) {
    await enter('cls');
    let out = await enter(cmd, ms);
    const matches = () => text === '8:\\>' ? out.trimEnd().endsWith(text) : out.includes(text);
    for (let i = 0; i < 80 && !matches(); i++) {
        await command('x');
        await delay(1000);
        out = await screen();
    }
    assert(matches(), cmd + '\n' + out);
    console.log('PASS ' + cmd + ' => ' + text);
    return out;
}
async function waitFor(text, timeout = 120000) {
    const deadline = Date.now() + timeout;
    let out;
    do {
        await command('x');
        await delay(250);
        out = await screen();
        if (out.includes(text))
            return out;
    } while (Date.now() < deadline);
    assert.fail('Timed out waiting for ' + text + '\n' + out);
}
function image(file, type) {
    execFileSync(tool('vice', 'c1541'), ['-format', 'compat,ct', type, file], {stdio: 'pipe'});
}
const {files} = require('./disk-image');

async function start(type, source, target, other = type) {
    launchError = undefined;
    const server = net.createServer();
    await new Promise(r => server.listen(0, '127.0.0.1', r));
    const port = server.address().port;
    monitorPort = port;
    await new Promise(r => server.close(r));
    child = spawn(tool('vice', 'x64sc'),
        [
            '-console', '-default', '-sounddev', 'dummy', '-speed', '1000', '-warp', '-drive8type',
            String(type), '-drive9type', String(other), '-8', source, '-9', target,
            '-remotemonitoraddress', '127.0.0.1:' + port, '-remotemonitor'
        ],
        {windowsHide: true, stdio: ['ignore', 'pipe', 'pipe']});
    child.stdout.on('data', d => fs.appendFileSync('build/compat-vice-' + type + '.log', d));
    child.stderr.on('data', d => fs.appendFileSync('build/compat-vice-' + type + '.log', d));
    child.on('error', error => { launchError = error; });
    for (let i = 0; i < 300; i++) {
        if (launchError)
            throw launchError;
        if (child.exitCode !== null)
            throw Error('VICE exited before monitor startup (' + child.exitCode +
                        '); see build/compat-vice-' + type + '.log');
        try {
            socket = net.connect(port, '127.0.0.1');
            await new Promise((r, j) => {
                socket.once('connect', r);
                socket.once('error', j)
            });
            break;
        } catch (e) {
            socket.destroy();
            socket = null;
            await delay(100);
        }
    }
    assert(socket, 'VICE did not start');
    socket.on('error', () => {});
    await command('x');
    await delay(1500);
    if (process.argv.includes('--rel')) {
        for (const line of ['new', '10 open 15,8,15:print#15,"u0>m1"',
                 '20 open 2,8,2,"records,l,"+chr$(100)', '30 for r=1 to 7',
                 '40 print#15,"p"+chr$(98)+chr$(r)+chr$(0)+chr$(1)', '50 a$="":for i=1 to 100',
                 '60 a$=a$+chr$((r*37+i)and 255)', '70 next i:print#2,a$;:next r',
                 '80 close 2:close 15:print "rel-";"fixture-ready"'])
            await enter(line, 100);
        await enter('run', 5000);
        // A fixed delay can reset BASIC before its final sector is flushed,
        // especially when other emulator tests are running. The concatenated
        // marker cannot be mistaken for the echoed BASIC program line.
        await waitFor('rel-fixture-ready');
    }
    const crt = root + '/build/compat-' + type + '.crt';
    fs.copyFileSync('build/easyflash/MCS-DOS.crt', crt);
    await command('attach "' + crt + '" $20');
    await command('reset 1');
    await command('x');
    await delay(6500);
    await check('8:', '8:\\>');
}
function stop() {
    socket?.destroy();
    if (child && child.exitCode === null)
        child.kill();
}
async function run() {
    for (const type of (process.argv[2] ? [Number(process.argv[2])] : [1541, 1571, 1581])) {
        const ext = type === 1541 || process.argv.includes('--single') ? 'd64'
                    : type === 1571                                    ? 'd71'
                                                                       : 'd81',
              mode = process.argv.find(a => a.startsWith('--')) || 'basic',
              source = root + '/build/compat-' + mode + '-source.' + ext,
              target = root + '/build/compat-' + mode + '-target.' + ext;
        console.log('Preparing ' + type + ' ' + mode);
        image(source, ext);
        image(target, ext);
        const marked = fs.readFileSync(source);
        marked.fill(0x5a, marked.length - 32);
        fs.writeFileSync(source, marked);
        if (process.argv.includes('--badformat')) {
            marked[357 * 256 + 3] = 128;
            fs.writeFileSync(source, marked);
        }
        if (process.argv.includes('--large')) {
            const payload = root + '/build/compat-payload';
            fs.writeFileSync(payload, 'last file\r');
            const args = ['-attach', source];
            for (let i = 295; i >= 0; i--)
                args.push('-write', payload, 'f' + String(i).padStart(3, '0') + ',s');
            execFileSync(tool('vice', 'c1541'), args, {stdio: 'pipe'});
        }
        if (process.argv.includes('--rel') && type === 1571) {
            fs.writeFileSync('build/compat-filler', Buffer.alloc(175000, 0x55));
            execFileSync(tool('vice', 'c1541'),
                ['-attach', source, '-write', root + '/build/compat-filler', 'filler,s'],
                {stdio: 'pipe'});
        }
        try {
            const mismatch = process.argv.includes('--mismatch');
            let otherTarget = target;
            if (mismatch) {
                otherTarget = root + '/build/compat-mismatch.d64';
                image(otherTarget, 'd64');
            }
            const before = fs.readFileSync(otherTarget);
            console.log('Starting VICE ' + type + ' ' + mode);
            await start(type, source, otherTarget, mismatch ? 1541 : type);
            if (mismatch) {
                await check('diskcopy 8: 9:', messages.SYSOUT_INCOMPATIBLE_DRIVE.trim());
                await command('detach 9');
                assert.deepEqual(fs.readFileSync(otherTarget), before);
                console.log('PASS incompatible destination unchanged');
                continue;
            }
            if (process.argv.includes('--badformat')) {
                await check('diskcopy 8: 9:', messages.SYSOUT_UNSUPPORTED_DISK_FORMAT.trim());
                await command('detach 9');
                assert.deepEqual(fs.readFileSync(target), before);
                console.log('PASS invalid source leaves destination unchanged');
                continue;
            }
            if (process.argv.includes('--large')) {
                // Oscar64 places its dynamic stack at the region's low end and
                // static frames at the high end. Guard the unused gap, not live frames.
                const map = fs.readFileSync('build/easyflash/shell.map', 'utf8');
                const stackEnd = parseInt(map.match(/^[0-9a-f]+ - ([0-9a-f]+) : STACK, stack$/m)[1], 16);
                const staticStart = parseInt(map.match(/^([0-9a-f]+) - [0-9a-f]+ : SSTACK, sstack$/m)[1], 16);
                assert(staticStart - stackEnd >= 256, '256-byte gap between compiler stacks');
                await command(`f ${stackEnd.toString(16)} ${(stackEnd + 255).toString(16)} a5`);
                // Reverse directory order puts F000 at index 295, beyond both old limits.
                await check('type f000', 'LAST FILE');
                await enter('cls');
                await command('keybuf type f000');
                await command('x');
                await delay(500);
                await require('./modifier-key')(monitorPort);
                const completed = await waitFor('"F000"');
                assert(completed.includes('"F000"'), 'completion at index 295\n' + completed);
                await enter('');
                await check('dir f00* /o', '10 File(s)');
                await check('chkdsk', '296 files');
                await check('copy f000* 9:', messages.SYSOUT_ONE_FILE_COPIED.trim(), 3000);
                await check('dir /b /o >9:listing', '8:\\>', 5000);
                const margin = await memory(stackEnd, stackEnd + 255);
                assert(margin.every(b => b === 0xa5),
                    '256-byte unused stack gap; first modified offset ' + margin.findIndex(b => b !== 0xa5));
                await command('detach 9');
                const lines =
                    files(target).get('LISTING').data.toString('latin1').trim().split(/\r+/);
                assert.equal(files(target).get('F000').data.toString(), 'last file\r');
                assert.deepEqual(lines,
                    Array.from({length: 296}, (_, i) => '\xc6' + String(i).padStart(3, '0')));
                console.log('PASS all 296 sorted entries and lookup at index 295');
                continue;
            }
            if (process.argv.includes('--rel')) {
                await check('copy records same', messages.SYSOUT_ONE_FILE_COPIED.trim(), 3000);
                await check('copy records 9:across', messages.SYSOUT_ONE_FILE_COPIED.trim(), 3000);
                await check('copy records same /p', messages.SYSOUT_ONE_FILE_COPIED.trim(), 3000);
                await check('copy records 9:across /p', messages.SYSOUT_ONE_FILE_COPIED.trim(), 3000);
                await command('detach 8');
                await command('detach 9');
                const original = files(source).get('RECORDS');
                const expected = Buffer.from(Array.from({length: 700},
                    (_, i) => ((Math.floor(i / 100) + 1) * 37 + i % 100 + 1) & 255));
                assert.deepEqual(original.data, expected, 'BASIC fixture must finish before cartridge reset');
                if (type === 1571)
                    assert(original.tracks.some(t => t > 35), 'source must use side two');
                for (const [file, name] of [[source, 'SAME'], [target, 'ACROSS']]) {
                    const copy = files(file).get(name), data = copy.data;
                    assert.equal(copy.type, 0x84);
                    assert.equal(copy.recordLength, 100);
                    assert.deepEqual(data, expected);
                }
                console.log('PASS binary REL records and staged overwrites, same-drive and cross-drive');
                continue;
            }
            if (process.argv.includes('--format')) {
                await check('format 8:', messages.SYSOUT_PROCEED_WITH_FORMAT.trim());
                await command('keybuf y');
                await command('x');
                await waitFor(messages.SYSOUT_FORMAT_LABEL_PROMPT.trim());
                await enter('native');
                await waitFor(messages.SYSOUT_DISK_ID_PROMPT.trim());
                await enter('nf');
                const out = await waitFor(messages.SYSOUT_FORMAT_COMPLETE.trim());
                assert(out.includes(messages.SYSOUT_FORMAT_COMPLETE.trim()), out);
                const blocks = type === 1541 ? 664 : type === 1571 ? 1328 : 3160;
                await check('chkdsk', blocks + ' total blocks on disk');
                await command('detach 8');
                const bytes = fs.readFileSync(source);
                const header = type === 1581 ? 39 * 40 * 256 : 357 * 256;
                const label = header + (type === 1581 ? 4 : 144);
                const id = header + (type === 1581 ? 22 : 162);
                assert.equal(bytes.subarray(label, label + 16).toString('latin1').replace(/\xa0+$/, ''),
                    'NATIVE', 'prompted format label on disk');
                assert.equal(bytes.subarray(id, id + 2).toString('latin1'), 'NF',
                    'prompted format ID on disk');
                assert.equal(files(source).size, 0, 'formatted disk directory is empty');
                console.log('PASS native-capacity format');
                continue;
            }
            if (!process.argv.includes('--single')) {
                await check('vol', 'Disk ID is CT');
                await check('echo sample > sample', '8:\\>');
                await check('type sample', 'sample');
                await check('copy sample 9:sample', messages.SYSOUT_ONE_FILE_COPIED.trim());
                await check('type 9:sample', 'sample');
                await check('label renamed', messages.SYSOUT_VOL_LABEL_CHANGED.trim());
                await check('label /i xy', messages.SYSOUT_DISK_ID_CHANGED.trim());
                await check('vol', 'Disk ID is XY');
                await check('attrib +l sample', '8:\\>');
                await check('attrib sample', 'L    SAMPLE');
                await check('attrib -l sample', '8:\\>');
                await check('chkdsk /v', messages.SYSOUT_DISK_VALIDATION_COMPLETE.trim(), 5000);
            }
            await check('diskcopy 8: 9:', messages.SYSOUT_DISKCOPY_PROCEED.trim());
            let out = await enter('y', 1000);
            for (let i = 0; i < 180 && !out.includes(messages.SYSOUT_COPY_COMPLETE.trim()); i++) {
                await command('x');
                await delay(10000);
                out = await screen();
                console.log(out.split('\n')
                        .filter(
                            s => s.includes('track') || s.includes('copy') || s.includes('error'))
                        .slice(-2)
                        .join('\n'));
                if (out.includes('not completed'))
                    break;
            }
            assert(out.includes(messages.SYSOUT_COPY_COMPLETE.trim()), out);
            await command('detach 8');
            await command('detach 9');
            assert.deepEqual(
                fs.readFileSync(target), fs.readFileSync(source), 'whole-disk bytes ' + type);
            console.log('PASS ' + type + ' exact whole-disk copy');
        } finally {
            stop();
            await delay(400);
        }
    }
}
if (require.main === module)
    run()
        .catch(e => {
            console.error(e);
            process.exitCode = 1
        })
        .finally(stop);
module.exports = {files};
