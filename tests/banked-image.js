require('./setup');
// Check the assembled artifact, independently of the builder's linker checks.
const fs = require('fs'), assert = require('assert/strict');
const base = 'build/easyflash/', layout = JSON.parse(fs.readFileSync(base + 'layout.json'));
function packets(file) {
    const b = fs.readFileSync(file), result = new Map();
    for (let p = b.readUInt32BE(16); p < b.length; p += b.readUInt32BE(p + 4)) {
        assert.equal(b.toString('ascii', p, p + 4), 'CHIP');
        result.set(b.readUInt16BE(p + 10) + ':' + b.readUInt16BE(p + 12),
            b.subarray(p + 16, p + 16 + b.readUInt16BE(p + 14)));
    }
    return result;
}
const image = packets(base + 'MCS-DOS.crt'), linked = packets(base + 'shell-crt.crt');
assert.equal(fs.readFileSync(base + 'MCS-DOS.crt')[0x1a], 1,
    'REU-aware EasyFlash subtype must keep Ultimate UCI enabled when loading');
assert(fs.readFileSync(base + 'shell-prg.asm').equals(fs.readFileSync(base + 'shell-crt.asm')));
// MMIO ordering is essential: Oscar64 can move palette accesses across the
// unlock even for volatile pointers. Check the linked probe, not just its C.
const assembly = fs.readFileSync(base + 'shell-prg.asm', 'utf8');
require('./kawari-linked')(image, assembly);
const megaProbe = assembly.split('bank_vicalias:')[1].split('--------------------------------------------------------------------')[0];
const accesses = [...megaProbe.matchAll(/\b(LDA|LDX|LDY|STA|STX|STY) \$(d000|d100|d02f)\b/g)]
    .map(m => (m[1].startsWith('ST') ? 'write ' : 'read ') + m[2]);
assert.deepEqual(accesses, [
    'read d000', 'write d02f', 'write d02f', 'read d100', 'write d100',
    'read d000', 'write d100', 'write d02f', 'write d02f'
], 'MEGA65 probe must unlock before borrowing palette and relock after restoration');
// Execute the actual linked helper against VIC-II/III/IV bus models. This also
// catches a constant-folded C return that an inline assembly block can cause.
const probeStart = parseInt(megaProbe.match(/^09:([\da-f]+) :/m)[1], 16);
const p0 = parseInt(megaProbe.match(/: a5 ([\da-f]{2}) __ LDA P0/)[1], 16);
const p1 = parseInt(megaProbe.match(/: a5 ([\da-f]{2}) __ LDA P1/)[1], 16);
for (const generation of [2, 3, 4]) {
    for (const [first, second] of [[0x47, 0x53], [0xa5, 0x96]]) {
        const ram = new Uint8Array(65536);
        ram.set(image.get('9:40960'), 0xa000);
        ram[p0] = first; ram[p1] = second;
        let pc = probeStart, a = 0, y = 0, zero = false;
        let sprite = 17, palette = 23, key = 0, unlocked = false, returned = false;
        const read = address => address === 0xd000 ? sprite : address === 0xd100
            ? (unlocked ? palette : sprite) : ram[address];
        const write = (address, value) => {
            if (address === 0xd02f) {
                unlocked = generation === 4 && key === 0x47 && value === 0x53 ||
                           generation >= 3 && key === 0xa5 && value === 0x96;
                key = value;
            } else if (address === 0xd100) {
                if (unlocked) palette = value;
                else sprite = value;
            } else ram[address] = value;
        };
        const word = () => { const value = ram[pc] | ram[pc + 1] << 8; pc += 2; return value; };
        for (let steps = 0; steps < 100 && !returned; ++steps) {
            const op = ram[pc++];
            switch (op) {
            case 0xa9: a = ram[pc++]; zero = a === 0; break;
            case 0xa5: a = read(ram[pc++]); zero = a === 0; break;
            case 0xad: a = read(word()); zero = a === 0; break;
            case 0x85: write(ram[pc++], a); break;
            case 0x8d: write(word(), a); break;
            case 0xa0: y = ram[pc++]; zero = y === 0; break;
            case 0x84: write(ram[pc++], y); break;
            case 0x49: a ^= ram[pc++]; zero = a === 0; break;
            case 0xc5: zero = a === read(ram[pc++]); break;
            case 0xcd: zero = a === read(word()); break;
            case 0xf0: case 0xd0: {
                const relative = ram[pc++] << 24 >> 24;
                if (op === 0xf0 ? zero : !zero) pc += relative;
                break;
            }
            case 0x4c: pc = word(); break;
            case 0x60: returned = true; break;
            default: assert.fail('Unexpected VIC probe opcode: ' + op.toString(16));
            }
        }
        const expected = generation === 4 || generation === 3 && first === 0xa5;
        assert(returned, 'VIC helper must return');
        assert.equal(a, +expected, 'compiled VIC alias result');
        assert.equal(sprite, 17, 'sprite restored');
        assert.equal(palette, 23, 'palette restored');
        assert.equal(key, 0, 'C64 I/O restored');
        assert.equal(unlocked, false, 'extended registers hidden again');
    }
}
assert.deepEqual(
    layout.commandBanks.map(b => b.name), ['edit', 'fileutil', 'filemgmt', 'disk', 'boot', 'storage', 'nav', 'transfer', 'volume', 'host', 'hostdir', 'mount', 'ultdir', 'softiec', 'nativedir', 'fatdir', 'clock', 'locale', 'timestamp', 'batch', 'expand', 'call', 'overwrite', 'editor', 'session', 'memory', 'services', 'files', 'mutate','ultimate','uctrl','relocate']);
for (const b of layout.commandBanks) {
    assert(b.used > 0 && b.used <= 8192);
    assert.equal(b.used + b.free, 8192);
    const key = b.bank + ':40960';
    assert(image.has(key) && linked.has(key), key);
    assert.deepEqual(
        image.get(key).subarray(0, b.used), linked.get(key).subarray(0, b.used), b.name);
}
const prg = fs.readFileSync(base + 'shell.prg');
require('./softiec-linked')(image, assembly, prg);
assert.equal(prg.length, layout.payload + 2);
assert.equal(
    layout.executableBytes, prg.length + layout.commandBanks.reduce((n, b) => n + b.used, 0));
assert.deepEqual(
    Buffer.concat([image.get('10:32768'), image.get('10:40960')]).subarray(0, layout.helpBytes), fs.readFileSync(base + 'help.bin'));
assert.equal(layout.tapeBank, 11);
assert.equal(layout.tapeBufferBytes, 45056);
assert.deepEqual(
    image.get('11:40960').subarray(0, layout.tapeBytes), fs.readFileSync(base + 'tape.bin'));
assert.equal(layout.filesystemVersion, 4);
assert.deepEqual(layout.commandScratch, {start:0xc300, end:0xc6c0});
assert.equal(layout.commandScratch.end-layout.commandScratch.start,
    require('./source').constant('COMMAND_SCRATCH_SIZE'));
const shellMap = fs.readFileSync(base+'shell.map','utf8');
assert.doesNotMatch(shellMap,/^\w+ - \w+ : (?:token|value|subst_error), DATA:bss$/m,
    'completion, SET and SUBST must share command scratch');
assert.equal(layout.residentBytes, layout.workspace.start - 0x801 + 0xa000 - layout.workspace.end +
    960 + layout.hiddenStateBytes + 1440 + 256 + (layout.flashCache.end-layout.flashCache.start));
assert.equal(layout.freeRam, layout.freeRanges.reduce((n, [a, b]) => n + b - a, 0));
assert.equal(layout.workspace.start, 0x8000, 'native program base stays fixed');
assert(layout.freeRam >= 4096, 'contiguous workspace must retain at least 4 KiB');
assert.equal(layout.freeRanges.length, 1);
assert(layout.bssEnd <= layout.workspace.start);
assert.equal(layout.workspace.end, 0xa000);
// Check the MEM reservations against the linked layout, including the
// exclusive BSS boundary used to separate resident code/data from headroom.
assert.equal(parseInt(shellMap.match(/^([0-9a-f]+) - \w+ : BSSEnd,/m)[1],16), layout.bssEnd);
assert.match(shellMap, /^f800 - fda0 : BSS, history_ram$/m);
assert.deepEqual(layout.rawScratch, {start:0xe440,end:0xe540});
require('./mem-report')(layout);
assert.equal(layout.freeRam, 8192);
assert.equal(layout.hiddenState.end-layout.hiddenState.start, layout.hiddenStateBytes);
assert(layout.hiddenState.end <= 0xc000);
const ramMap = fs.readFileSync(base + 'shell.map', 'utf8');
// Assembly callers depend on A as input and on an untouched Oscar64
// accumulator, X and Y. Reject compiler prologues and register spills.
{
    const match = ramMap.match(/^([0-9a-f]{4}) - ([0-9a-f]{4}) : bank_map, NATIVE_CODE:bank_switch$/m);
    assert(match);
    const offset = 2 - prg.readUInt16LE();
    const code = prg.subarray(offset+parseInt(match[1],16),offset+parseInt(match[2],16));
    assert.deepEqual(code,Buffer.from([
        0x08,0x78,0x8d,0xf5,0x07,0xc9,0xff,0xd0,0x04,0xa9,4,0xd0,5,
        0x8d,0x00,0xde,0xa9,7,0x8d,0x02,0xde,0xa9,0x36,0x85,1,0x28,0x60
    ]),'bank_map must preserve register and interrupt contracts');
    for (const [name,bank] of [['parse_path','nav'],['softiec_reply','host'],['file_path','files']]) {
        const entries = ramMap.split('\n').filter(l=>l.includes(' - ') && l.includes(' : '+name+', NATIVE_CODE:'));
        assert.equal(entries.length,1,name+' must have a single linked implementation');
        assert(entries[0].includes('NATIVE_CODE:'+bank+'_code'));
    }
}
// The second path and MOUNT staging must occupy a single 149-byte slot.
assert.match(ramMap,/^[0-7][0-9a-f]{3} \(0095\) : command_target, DATA:bss$/m);
assert.doesNotMatch(ramMap,/ : (?:p2|navpath|next), DATA:bss$/m);
assert.equal(layout.commandBanks.find(b=>b.name==='services').bank,33);
assert.equal(layout.commandBanks.find(b=>b.name==='files').bank,34);
assert.equal(layout.commandBanks.find(b=>b.name==='mutate').bank,35);
assert.equal(layout.commandBanks.find(b=>b.name==='ultimate').bank,36);
assert.equal(layout.commandBanks.find(b=>b.name==='uctrl').bank,37);
assert.match(ramMap,/^[ab][0-9a-f]{3} - [ab][0-9a-f]{3} : files_dispatch, NATIVE_CODE:files_code$/m);
assert.match(ramMap,/^09fc - 09ff : native_api_stub, DATA:native_api$/m);
assert.match(ramMap,/^[0-7][0-9a-f]{3} - [0-7][0-9a-f]{3} : native_enter, NATIVE_CODE:code$/m);
assert.match(ramMap,/^[ab][0-9a-f]{3} - [ab][0-9a-f]{3} : native_dispatch, NATIVE_CODE:services_code$/m);
// Oscar64 previously initialized &entry only after the first host_next.
// Verify that the linked helper sets both destination bytes before the call.
{
    const entry = parseInt(ramMap.match(/^([a-f0-9]+) - .* : entry, BSS:search_next@stack$/m)[1],16);
    const gate = assembly.split('\nhost_next: ;')[1].split('JSR $')[1];
    // Oscar64 can either copy the arguments at the gate or pass the
    // same stack slots straight through to bank_host_next.
    const copy = gate.match(/LDA \$([a-f0-9]+),x/);
    const callee = assembly.split('\nbank_host_next: ;')[1].split('----')[0];
    const slots = [...callee.matchAll(/LDA \$([a-f0-9]+) ; \(sstack /g)]
        .slice(0,4).map(m=>parseInt(m[1],16));
    if (!copy) {
        assert.match(gate, /bank_map\.s/);
        assert.deepEqual(slots,[0,1,2,3].map(i=>slots[0]+i),'host_next argument slots');
    }
    const args = copy ? parseInt(copy[1],16) : slots[0];
    const helper = assembly.split('\nsearch_next: ;')[1].split('(host_next.s')[0];
    const stores = new Map();
    for (const m of helper.matchAll(/LDA #\$([a-f0-9]{2})\r?\n[^\n]*STA \$([a-f0-9]{4})/g))
        stores.set(parseInt(m[2],16),parseInt(m[1],16));
    assert.equal(stores.get(args+2),entry & 255,'first host search destination low byte');
    assert.equal(stores.get(args+3),entry >> 8,'first host search destination high byte');
}
require('./color-scroll-linked')(fs.readFileSync(base+'shell-prg.prg'),ramMap);
const linkedChecks = require('../scripts/linked-checks');
assert.deepEqual(linkedChecks.hiddenReads(assembly, ramMap, fs.readFileSync('src/bank-layout.h','utf8')), []);
assert.deepEqual(linkedChecks.driverZeroPage(fs.readFileSync(base+'fs.asm','utf8')), layout.driverZp);
assert.deepEqual(layout.rawScratch, {start:0xe440,end:0xe540});
assert.deepEqual(layout.flashCache, {start:0xc6c0,end:0xc700});
const bridge = fs.readFileSync(base+'bridge.bin');
require('./flash-bridge-linked')(bridge);
assert(bridge.includes(Buffer.from([0xe0,layout.driverZp.end+1,0xd0])), 'save bound matches linked driver');
assert(bridge.includes(Buffer.from([0xa2,layout.driverZp.end,0x68,0x95,0])), 'restore bound matches linked driver');
for (const name of ['working', 'cachedir', 'selecteddir', 'keybindings', 'mounts', 'mount_hostdir', 'mount_cwd']) {
    const record = ramMap.match(new RegExp('^([0-9a-f]+) - ([0-9a-f]+) : ' + name + ',', 'm'));
    assert(record, name + ' allocation must be linked');
    assert(parseInt(record[1], 16) >= layout.hiddenState.start &&
        parseInt(record[2], 16) <= layout.hiddenState.end, name + ' must live under ROM');
}
assert(!/^.* : startupdir,/m.test(ramMap), 'unused startup directory must not consume RAM');

assert.deepEqual(layout.romWindow, {start: 0xa000, end: 0xc000});
assert(layout.wedge > 0 && layout.wedge <= 0x1e0, 'wedge must not overlap resume token');
assert.deepEqual(layout.sessionBanks, [48, 55]);
assert.equal(layout.sessionBytes, 7750);
assert.deepEqual(layout.freeRanges[0], [layout.workspace.start, layout.workspace.end]);
for (let bank = 48; bank <= 55; bank++)
    for (const address of [0x8000, 0xa000]) {
        const sector = image.get(bank + ':' + address);
        assert(sector && sector.every(b => b === 255), 'empty session journal');
    }
console.log('PASS linked command banks, resident payload, internal help and RAM accounting');

require('./easyflash-image').verifyDistribution(base + 'MCS-DOS.crt',layout.nativeDev);
