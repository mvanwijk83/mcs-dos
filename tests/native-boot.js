// VICE has no Ultimate. The development batch must try the mount and
// still return control to the shell when drive 8 cannot accept an image.
const assert = require('assert/strict');
const layout = require('../build/easyflash/layout.json');
require('./shell')('native-boot',async ({screen,enter})=>{
    const boot = await screen();
    assert.equal(boot.includes('Cannot mount NATIVE.D64'),!!layout.nativeDev,boot);
    await enter('cls');
    const help = await enter('mount /?');
    assert(help.includes('MOUNT image [drive:] [/P]'),help);
    assert(help.includes('Suppresses the confirmation prompt to\nmount a disk image.'),help);
    await enter('cls');
    const invalid = await enter('mount /p');
    assert(invalid.includes('Syntax: MOUNT'),invalid);
    console.log('PASS startup, MOUNT help and missing image validation');
}).catch(e=>{console.error(e);process.exitCode=1;});
