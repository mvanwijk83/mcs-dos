// VICE only. Keep the snapshot and the copy loop inside the RAM gate.
// Return success in A and in Oscar64's zero-page accumulator.
module.exports = (gate, dt, data) => {
    const src = gate + 16;
    return [
        0xa2, 6,                     // LDX #6
        0xbd, src & 255, src >> 8,   // LDA snapshot,X
        0x9d, dt & 255, dt >> 8,     // STA dt,X
        0xca, 0x10, 0xf7,            // DEX / BPL back to LDA
        0xa9, 1, 0x85, 0x1b, 0x60,  // LDA #1 / STA ACCU / RTS
        ...data
    ];
};
