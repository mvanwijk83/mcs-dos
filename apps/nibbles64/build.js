// Build with the same Oscar64 SDK as the other native programs.
const fs = require('fs'), path = require('path');
const build = require('../../sdk/oscar64/build');
require('../../scripts/toolchain').setup();
const {file} = build(path.join(__dirname,'nibbles.c'),{out:'build/nibbles64'});
const program = path.join(__dirname,'nibbles.com');
fs.copyFileSync(file,program);
module.exports = program;
