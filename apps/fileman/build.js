const fs = require('fs'), path = require('path');
require('../../scripts/toolchain').setup();
const {file} = require('../../sdk/oscar64/build')(path.join(__dirname,'fileman.c'),
    {out:'build/fileman',stack:128});
const program = path.join(__dirname,'fileman.com');
fs.copyFileSync(file,program);
module.exports = program;
