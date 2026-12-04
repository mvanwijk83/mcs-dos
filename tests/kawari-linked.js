// Execute the actual cartridge probe, including MMIO order and restoration.
const assert = require('assert/strict');
module.exports = (image, assembly) => {
    const body = assembly.split('bank_kawari:')[1].split('--------------------------------------------------------------------')[0];
    const start = parseInt(body.match(/^09:([\da-f]+) :/m)[1], 16);
    const output = parseInt(body.match(/STA \$([\da-f]+) ; \(io\[0\] \+ 0\)/)[1], 16);
    for (const kind of ['absent', 'locked', 'bad-signature', 'inactive', 'active']) {
        for (const irq of [false, true]) {
            const ram = new Uint8Array(65536);
            ram.set(image.get('9:40960'), 0xa000);
            const present = kind !== 'absent', locked = kind === 'locked';
            let active = kind === 'active', flags = 0x4b, address = 0x53, activation = 3;
            const signature = [86, 73, 67, 50];
            const variant = Buffer.from('MAINLG-DVI-29MHZ'); // All sixteen bytes, no terminator.
            const initial = {active, flags, address};
            const writes = [], reads = [];
            const read = at => {
                if (at === 0xd03f) return present && active ? flags : 255;
                if (at === 0xd039) return active ? address : 255;
                if (at === 0xd03b) {
                    reads.push(address);
                    assert(active && (flags & 32), 'read only through enabled overlay');
                    if (address < 4) return signature[address] ^ (kind === 'bad-signature' && address === 3 ? 1 : 0);
                    if (address === 0x83) return 1;
                    if (address === 0x84) return 20;
                    if (address >= 0x90 && address <= 0x9f) return variant[address - 0x90];
                    assert.fail('Unexpected overlay read');
                }
                return ram[at];
            };
            const write = (at, value) => {
                if (at >= 0xd000 && at <= 0xdfff) {
                    writes.push(at);
                    assert([0xd03f, 0xd039].includes(at), 'never write video memory, settings, math or SPI');
                    if (!present) return;
                    if (at === 0xd03f) {
                        if (active) { flags = value & 127; if (value & 128) active = false; }
                        else if (value === signature[activation]) {
                            if (++activation === 4) { activation = 3; if (!locked) active = true; }
                        } else activation = 0;
                    } else { assert(active); address = value; }
                } else ram[at] = value;
            };
            // Repeat to catch an activation sequence left over from a previous probe.
            for (let invocation = 0; invocation < 2; ++invocation) {
                let pc = start, a = 0, x = 0, sp = 255, p = irq ? 4 : 0, returned = false;
                const nz = value => { p = (p & ~130) | (value === 0 ? 2 : 0) | (value & 128); return value; };
                const word = () => { const at = ram[pc] | ram[pc + 1] << 8; pc += 2; return at; };
                for (let steps = 0; steps < 1000 && !returned; ++steps) {
                    const op = ram[pc++];
                    switch (op) {
                    case 0x08: ram[0x100 + sp--] = p; break;
                    case 0x28: p = ram[0x100 + ++sp]; break;
                    case 0x78: p |= 4; break;
                    case 0xa9: a = nz(ram[pc++]); break;
                    case 0xa5: a = nz(read(ram[pc++])); break;
                    case 0xad: a = nz(read(word())); break;
                    case 0xbd: a = nz(read(word() + x)); break;
                    case 0xa2: x = nz(ram[pc++]); break;
                    case 0x85: write(ram[pc++], a); break;
                    case 0x8d: write(word(), a); break;
                    case 0x9d: write(word() + x, a); break;
                    case 0x8e: write(word(), x); break;
                    case 0xe8: x = nz((x + 1) & 255); break;
                    case 0xe6: { const at = ram[pc++]; write(at, nz((read(at) + 1) & 255)); break; }
                    case 0xe0: nz((x - ram[pc++]) & 255); break;
                    case 0xdd: nz((a - read(word() + x)) & 255); break;
                    case 0x8a: a = nz(x); break;
                    case 0x29: a = nz(a & ram[pc++]); break;
                    case 0x09: a = nz(a | ram[pc++]); break;
                    case 0x05: a = nz(a | read(ram[pc++])); break;
                    case 0x10: case 0x30: case 0xd0: {
                        const offset = ram[pc++] << 24 >> 24;
                        if (op === 0x10 ? !(p & 128) : op === 0x30 ? p & 128 : !(p & 2)) pc += offset;
                        break;
                    }
                    case 0x60: returned = true; break;
                    default: assert.fail('Unexpected Kawari opcode: ' + op.toString(16));
                    }
                }
                assert(returned, 'probe must finish');
                const detected = kind === 'inactive' || kind === 'active';
                assert.equal(a, +detected, kind);
                assert.equal(!!(p & 4), irq, 'interrupt state restored');
                assert.equal(sp, 255, 'stack balanced');
                assert.equal(active, initial.active, 'activation state restored');
                assert.equal(flags, initial.flags, 'port functions, persistence and overlay restored');
                assert.equal(address, initial.address, 'port address restored');
                if (detected) assert.deepEqual([...ram.subarray(output, output + 18)], [1, 20, ...variant]);
                else assert(!reads.includes(0x83), 'reject before reading firmware fields');
            }
        }
    }
    console.log('PASS linked Kawari signature, bounded version/variant reads, repeated probes and register/IRQ restoration');
};
