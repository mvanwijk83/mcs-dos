const assert = require('assert/strict');
const {hiddenReads, driverZeroPage} = require('../scripts/linked-checks');
const layout = '#pragma region(volume_bank, 0xa000, 0xc000, , 15, {volume_code, volume_data})';
const map = 'a200 - a280 : cachedir, DATA:hidden_state\na300 - a310 : text, DATA:volume_data';
const read = 'bank_rootmetadata: ; test\n0f:acee : b9 00 a2 LDA $a200,y';
assert.equal(hiddenReads(read, map, layout).length, 1);
assert.equal(hiddenReads(read.replace('b9 00 a2 LDA $a200,y', '99 00 a2 STA $a200,y'), map, layout).length, 0);
assert.equal(hiddenReads(read.replaceAll('a200', 'a300'), map, layout).length, 0);
assert.equal(hiddenReads(read.replace('0f:', '00:'), map, layout).length, 0);
const loop = 'dispatch: ; test\n8000 : a2 14 __ LDX #$14\n8002 : b5 53 __ LDA T0 + 0,x\n8004 : 9d 00 c7 STA $c700,x\n8007 : ca __ __ DEX\n8008 : 10 f8 __ BPL $8002';
assert.deepEqual(driverZeroPage(loop), {start: 2, end: 0x67, bytes: 102});
assert.throws(() => driverZeroPage(loop.replace('a2 14', 'a2 40')), /save budget/);
assert.throws(() => driverZeroPage(loop.replace('a2 14 __ LDX', 'a6 14 __ LDX')), /Unknown/);
assert.equal(driverZeroPage('dispatch: ; test\n8000 : b1 67 __ LDA (T0),y').end, 0x68,
    'include both bytes of an indirect pointer');
console.log('PASS hidden-RAM read detection and fail-closed indexed zero-page accounting');
