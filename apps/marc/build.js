const fs = require('fs'), path = require('path');
require('../../scripts/toolchain').setup();
const out = 'build/marc';
const {file} = require('../../sdk/oscar64/build')(path.join(__dirname,'marc.c'),
    {out,codeStart:0x8821,stack:128});
const map = fs.readFileSync(out+'/marc.map','utf8');
if (!/^8021 - 8[0-7].. : parse, NATIVE_CODE:once_code$/m.test(map) ||
    !/^8821 - .* : main, NATIVE_CODE:code$/m.test(map))
    throw Error('Unexpected MARC overlay layout');
const program = path.join(__dirname,'marc.exe');
fs.copyFileSync(file,program);
module.exports = program;
