const {tool} = require('./setup');
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const messages = require('./output');

// Exercise the real linked gate, including compiler zero page and the upper bound.
function program(minimum) {
    const bytes = Buffer.from([
        0,128, 0x4c,16,128, 77,67,83,68, 1,0,0,0, 0,0,0,0,0,
        0x86,2, 0x84,3,       // save exclusive limit in $02/$03
        0xc6,3, 0xa0,255,     // subtract 256, index by 255
        0xa9,42, 0x91,2,      // write last owned byte
        0x85,0x23, 0x85,0x24, // clobber Oscar64 stack pointer
        0x20,0xfc,9,          // unsupported service
        0x90,8,               // fail on clear carry
        0xad,0x80,128,        // BSS must start zeroed
        0xd0,3,
        0xa9,42,0x60,
        0xa9,99,0x60
    ]);
    bytes.writeUInt16LE(bytes.length - 2, 13);
    bytes.writeUInt16LE(minimum, 15);
    return bytes;
}

require('./shell')('native', async ({disk,command,enter}) => {
    const ok = program(256), bad = program(256), version = program(256), invalid = program(256);
    invalid.writeUInt16LE(0x8000 + invalid.length - 2,3);
    bad[5] = 0;
    version[10] = 2;
    const future = program(256), invalidMinor = program(256);
    future[10] = 1;
    future[11] = 1;
    invalidMinor[11] = 1;
    const batch = '@echo off\rok.com\recho SMALL=%ERRORLEVEL%\rfull.com\recho LARGE=%ERRORLEVEL%\recho STILL-HERE\r';
    const fixtures = {
        'ok.com': ok, 'full.com': program(8192 - 25), 'bad.com': bad,
        'short.com': ok.subarray(0,-1), 'extra.com': Buffer.concat([ok,ok]),
        'version.com': version, 'seq.com': ok, 'entry.com': invalid,
        'future.com': future, 'invalidminor.com': invalidMinor,
        'status.com': Buffer.from([0,128,76,16,128,77,67,83,68,1,0,0,0,19,0,19,0,0,169,42,96]),
        'live.bat': require('../scripts/petscii')(batch)
    };
    await command('detach 8');
    const args = ['-attach',disk];
    for (const [name,bytes] of Object.entries(fixtures)) {
        const path = 'build/native-' + name;
        fs.writeFileSync(path,bytes);
        args.push('-write',path,name + (name.endsWith('.bat') || name === 'seq.com' ? ',s' : ',p'));
    }
    execFileSync(tool('vice','c1541'),args,{windowsHide:true,stdio:'pipe'});
    await command(`attach "${disk}" 8`);
    await enter('cls');
    const text = await enter('live.bat');
    for (const expected of ['SMALL=42',messages.SYSOUT_OUT_OF_MEMORY,'LARGE=1','STILL-HERE'])
        assert(text.includes(expected),text);
    for (const name of ['bad','short','extra','version','future','invalidminor','seq','entry']) {
        await enter('cls');
        const output = await enter(name + '.com');
        assert(output.includes(['version','future','invalidminor'].includes(name) ? messages.SYSOUT_COM_VERSION : messages.SYSOUT_BAD_COM),output);
    }
    await enter('copy ok.com 0:ok.com');
    for (const cmd of ['run full.com','0:ok.com','ok.com','status.com']) {
        await enter('cls');
        await enter(cmd);
        const status = await enter('echo RESULT=%ERRORLEVEL%');
        assert(status.includes('RESULT=42'),cmd + '\n' + status);
    }
    console.log('PASS native disk and cartridge execution, batch ownership, exact fit, invalid images and cleanup');
}).catch(error => { console.error(error); process.exitCode = 1; });
