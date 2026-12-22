// Expected US-format report from the linked RAM boundaries, independent of MEM.
const assert = require('assert/strict');
module.exports = function report(layout, allocated = 0, first = layout.workspace.end) {
    const {workspace, romWindow, bssEnd} = layout;
    const parts = [
        ['Resident shell', bssEnd - 0x0a00],
        ['DOS workspace', 2624 + 2656 + 2048 + 5184],
        ['ROM window (shared)', romWindow.end - romWindow.start],
        ['Reserved for C64', 6432],
        ['User space', workspace.end - workspace.start],
        ['Unused', workspace.start - bssEnd]
    ];
    assert.equal(parts.reduce((sum, [, size]) => sum + size, 0), 65536);
    const row = (label, n) => '  ' + label.padEnd(20) + ' ' + n.toLocaleString('en-US').padStart(6);
    return ['Memory summary:', '', ...parts.map(([label, n]) => row(label, n)),
        '  -------------------- ------', row('Total memory', 65536) + ' bytes',
        '', 'User space:', '', row('Total user space', layout.freeRam), row('Allocated', allocated),
        row('Free', layout.freeRam - allocated),
        row('Largest program size', Math.max(0, first - workspace.start - 25)) + ' bytes'].join('\n');
};
