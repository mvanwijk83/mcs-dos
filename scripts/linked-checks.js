// Checks on linked Oscar64 listings. These complement execution tests; indirect
// pointers and runtime index values still require real-cartridge scenarios.
const assert = require('assert/strict');

function instructions(listing) {
    let name = '';
    const result = [];
    for (const line of listing.split(/\r?\n/)) {
        const label = line.match(/^(\w+): ;/);
        if (label) name = label[1];
        const m = line.match(/^(?:([\da-f]{2}):)?([\da-f]{4}) : ((?:[\da-f_]{2} ){3})([A-Z]{3})\b(.*)/);
        if (m && m[4] !== 'BYT' && m[4] !== 'BSS')
            result.push({name, bank: m[1] === undefined ? null : parseInt(m[1], 16),
                pc: parseInt(m[2], 16), bytes: m[3].trim().split(' ').filter(b => b !== '__').map(b => parseInt(b, 16)),
                op: m[4], operand: m[5].trim(), line});
    }
    return result;
}

function hiddenReads(listing, map, layout) {
    const banks = new Map([...layout.matchAll(/#pragma region\((\w+)_bank, [^\n]*?,\s*(\d+),/g)]
        .map(m => [+m[2], m[1]]));
    assert(banks.size, 'Missing command bank layout');
    const objects = [...map.matchAll(/^([\da-f]{4}) - ([\da-f]{4}) : (\S+), DATA:(\w+)$/gm)]
        .map(m => ({start: parseInt(m[1], 16), end: parseInt(m[2], 16), name: m[3], section: m[4]}));
    const hidden = objects.filter(o => o.section === 'hidden_state');
    assert(hidden.length, 'Missing hidden-state objects');
    const reads = new Set(['LDA','LDX','LDY','CMP','CPX','CPY','ADC','SBC','AND','ORA','EOR','BIT',
        'INC','DEC','ASL','LSR','ROL','ROR']);
    const hits = [];
    const code = instructions(listing);
    for (let index = 0; index < code.length; ++index) {
        const ins = code[index];
        if (!banks.has(ins.bank) || !reads.has(ins.op)) continue;
        const operand = ins.operand.match(/^\$([\da-f]{4})(?:,[xy])?(?:\s|$)/);
        if (!operand) continue;
        const address = parseInt(operand[1], 16);
        if (!hidden.some(o => o.start <= address && address < o.end)) continue;
        const section = banks.get(ins.bank) + '_data';
        const own = objects.filter(o => o.section === section || o.section === banks.get(ins.bank) + '_code');
        if (own.some(o => o.start <= address && address < o.end)) continue;
        // memcpy can become LDX #count; LDA table-1,X; ...; DEX; BNE.
        // Prove X is in 1..count; the base operand itself is never read.
        if (ins.bytes[0] === 0xbd) {
            let start = index;
            while (start > 0 && index-start < 6 && code[start].bytes[0] !== 0xa2) --start;
            let stop = index;
            while (stop < code.length && stop-index < 8 && code[stop].op !== 'DEX') ++stop;
            const first = code[start], dex = code[stop], branch = code[stop+1];
            const count = first?.bytes[1];
            if (first?.bytes[0] === 0xa2 && count > 0 && first.name === ins.name &&
                dex?.op === 'DEX' && branch?.bytes[0] === 0xd0 &&
                branch.pc+2+(branch.bytes[1]<<24>>24) === code[start+1].pc &&
                code.slice(start+1,stop).every(x => x.name === ins.name &&
                    !['LDX','INX','DEX','TAX','TSX','JSR','JMP','RTS','RTI','BRK'].includes(x.op) && !x.op.startsWith('B')) &&
                own.some(o => o.start === address+1 && address+count < o.end)) continue;
        }
        // Oscar64 folds days[month-1] into (days-1),X after month was checked
        // in 1..12. Scope this exception to the function, opcode and table.
        if (ins.name === 'bank_datetime_valid' && ins.bytes[0] === 0xbd &&
            own.some(o => o.name === 'days' && o.end - o.start === 12 && o.start === address + 1)) continue;
        hits.push(ins.line + ' in ' + ins.name);
    }
    return hits;
}

// Compute the inclusive compiler workspace from every native instruction,
// including runtime and indexed register-copy loops. Reject unknown indexed
// forms instead of guessing that their base operand is their highest address.
function driverZeroPage(listing) {
    const code = instructions(listing);
    assert(code.length, 'Missing filesystem instructions');
    const direct = new Set([0x05,0x06,0x24,0x25,0x26,0x45,0x46,0x65,0x66,
        0x84,0x85,0x86,0xa4,0xa5,0xa6,0xc4,0xc5,0xc6,0xe4,0xe5,0xe6]);
    const indexed = new Set([0x15,0x16,0x35,0x36,0x55,0x56,0x75,0x76,
        0x94,0x95,0x96,0xb4,0xb5,0xb6,0xd5,0xd6,0xf5,0xf6]);
    const indirect = new Set([0x01,0x11,0x21,0x31,0x41,0x51,0x61,0x71,0x81,0x91,0xa1,0xb1,0xc1,0xd1,0xe1,0xf1]);
    // The pinned EasyAPI uses $4b/$4c. The byte-read bridge saves $fb/$fc
    // itself. Include SP ($23/$24), which dispatch initializes before entry.
    let end = 0x4c;
    for (let i = 0; i < code.length; ++i) {
        const ins = code[i], [op, base] = ins.bytes;
        if (direct.has(op)) end = Math.max(end, base);
        if (indirect.has(op)) {
            assert((op & 0x10) !== 0, 'Unbounded indexed-indirect workspace: ' + ins.line);
            end = Math.max(end, base + 1);
        }
        if (ins.bytes.length === 3 && !['JSR','JMP'].includes(ins.op)) {
            const address = base | ins.bytes[2] << 8;
            if (address < 256) {
                assert(!/,[xy]/.test(ins.operand), 'Unbounded absolute zero-page index: ' + ins.line);
                end = Math.max(end, address);
            }
        }
        if (!indexed.has(op)) continue;
        assert(![0x96,0xb6].includes(op), 'Unbounded Y-indexed workspace: ' + ins.line);
        let start = i;
        while (start > 0 && i - start < 5 && code[start].bytes[0] !== 0xa2) --start;
        assert(code[start].bytes[0] === 0xa2 && code[start].name === ins.name,
            'Unknown register-copy loop: ' + ins.line);
        const tail = code.slice(i + 1, i + 5);
        const dex = tail.findIndex(x => x.bytes[0] === 0xca);
        const branch = tail[dex + 1];
        assert(dex >= 0 && branch?.bytes[0] === 0x10 &&
            branch.pc + 2 + (branch.bytes[1] << 24 >> 24) === code[start + 1].pc,
            'Unknown register-copy loop termination: ' + ins.line);
        const body = code.slice(start + 1, i + dex + 1);
        assert(body.every(x => !['LDX','INX','DEX','TAX','TSX','JSR','JMP'].includes(x.op)),
            'Register-copy loop changes X: ' + ins.line);
        end = Math.max(end, base + code[start].bytes[1]);
    }
    assert(end < 0x90, 'Filesystem workspace no longer fits its bridge save budget');
    return {start: 2, end, bytes: end - 1};
}

module.exports = {instructions, hiddenReads, driverZeroPage};
