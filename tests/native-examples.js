const fs = require('fs'), assert = require('assert/strict');
const disk = require('../sdk/examples');
const entries = require('./disk-image').files(disk);
const programs = [...entries.keys()].filter(name=>name.endsWith('.COM')).length;
assert(entries.has('VIEW.COM') && entries.has('CLOCK.COM') && entries.has('STAGE.COM'));
assert(!entries.has('UPTIME.COM'));
assert.deepEqual(entries.get('CLOCK.COM').data,fs.readFileSync('apps/clock/clock.com'));
for (const name of ['hello','chello','sysstat','argprobe','outtest','info','hash','filetest','iotest','xdir','envtest','pathinfo','driveinfo','optest','dirpage'])
    assert.deepEqual([...fs.readFileSync('build/native-examples/'+name+'.com').subarray(10,12)],[1,0],name);
require('./shell')('native-examples', async session => {
    const {command,enter} = session;
    await command('detach 8');
    await command(`attach "${disk}" 8`);
    async function check(cmd,...expected) {
        await enter('cls');
        // IOTEST rescans the directory for every match on a real 1541.
        const text = await enter(cmd,cmd.startsWith('iotest ') ? 300 : 160);
        console.log(cmd, text);
        for (const part of expected) assert(text.includes(part),text);
        return text;
    }
    await check('ver','2.3');
    await enter('cls');
    await enter('status');
    const info = await enter('envtest status.com');
    console.log(info);
    const spare = 8167 - fs.readFileSync('build/native-examples/envtest.com').readUInt16LE(15);
    for (const part of ['ERRORLEVEL=42','VER=2.3','BUILD=','BOOTDRIVE=0','DRIVE=8',
        'Stream OK','Workspace: '+spare,'ENVTEST passed']) assert(info.includes(part),info);
    await check('pathinfo tmp\\..\\new.txt','Program: 8:\\pathinfo.com',
        'Logical: 8:\\new.txt','Backing: 8:\\new.txt');
    await check('driveinfo','Drive 8 -> 8','Filesystem: 1541',' blocks');
    await check('driveinfo 0','Drive 0 -> 0','Filesystem: Cartridge',' bytes');
    await check('dirpage /d','Drives: 0 8');
    await check('dirpage 8: 19','Entries: '+Math.min(19,entries.size-19));
    await check('optest copy status.com 0:trial','OPTEST OK');
    await check('optest ren 0:trial saved.com','OPTEST OK');
    await check('optest stamp 0:saved.com','OPTEST OK');
    await enter('run 0:saved.com');
    assert((await enter('echo COPIED=%ERRORLEVEL%')).includes('COPIED=42'));
    await check('optest del 0:saved.com','OPTEST OK');
    await check('hello','Hello from MCS-DOS!');
    // Keep the candidate disk pristine by writing only on the disposable CRT.
    await check('filetest 0:pattern','Verified 513 bytes');
    await check('info 0:pattern','SEQ  Blocks: 3  Bytes: 513');
    await check('hash 0:pattern','CRC16=D433');
    await check('iotest 0:pattern 0:sample *.com','I/O passed, matches '+programs);
    await check('marc /?','MARC v1.0','Usage:','MARC [/]a archive source [option]',
        'MARC [/]t archive','LZSS compression, 2 KB dictionary');
    await check('marc a 0:pack 0:pattern','Done.');
    await check('marc t 0:pack','Tested 1 file: archive OK.');
    // ARGPROBE.COM ends with a short input block that flushes the writer.
    // Exercise the real wildcard and all subsequent member boundaries.
    for (const [cmd,summary,success] of [
        ['marc a 0:backup *.com','Archived '+programs+' files','Done.'],
        ['marc l 0:backup','xdir.com         ',programs+' files         '],
        ['marc t 0:backup','xdir.com         OK','Tested '+programs+' files: archive OK.']
    ]) {
        await enter('cls');
        const text = await enter(cmd,600);
        console.log(cmd,text);
        if (cmd==='marc l 0:backup') {
            const totals = text.split('\n').find(line=>line.startsWith(programs+' files'));
            assert(totals && /^ *\d+ +\d+$/.test(totals.slice(17)) && totals.length===30,text);
        }
        assert(text.includes(summary) && text.includes(success),text);
    }
    await check('xdir','XDIR SETUP  BASE  READ  WRITE  CHECK');
    await check('xdir read','Failed step 10');
    await check('versions.com','2.3 MCS-DOS','1.0 API');
    await check('outtest.com','Console: local','Standard output!');
    await check('sysstat.com','MCS-DOS 2.3  API 1.0','Logical drive: 8','Directory: \\', 'Allocation: 8167 bytes');
    await check('run "sysstat" /v "two  words" "" /a/b','Arg 0=[sysstat]',
        'Arg 1=[/v]','Arg 2=[two  words]','Arg 3=[]','Arg 4=[/a]','Arg 5=[/b]');
    await check('sysstat /s testvar "native value"','Variable set');
    await check('echo BATCH=%TESTVAR%','BATCH=native value');
    await check('sysstat /s testvar ""','Variable removed');
    await check('sysstat /e testvar','Variable not found');
    await enter('set TESTVAR=abc def');
    await check('sysstat.com /e testvar','abc def');
    await check('sysstat.com /e missing','Variable not found');
    assert((await enter('echo MISSING=%ERRORLEVEL%')).includes('MISSING=2'));
    await check('argprobe.com test','test argument checks passed');
    await check('limit.com','Exclusive limit $9FE7');
    await check('tail.com','Tail=[]');
    await check('run "tail"  "two  words" /x','Tail=["two  words" /x]');
    await check('probe.com test','Probe passed');
    await check('chello.com','Hello from Oscar64!');
    await check('crc16.com','CRC16=FFFF');
    await check('run crc16.com 123456789','CRC16=29B1');
    await check('ctest.com','Nested calls OK','C runtime passed');
    await check('echo CSTATUS=%ERRORLEVEL%','CSTATUS=0');
    const demo = await check('demo','STATUS=42','Hello from MCS-DOS!','2.3 MCS-DOS',
        '1.0 API','Tail=["two words" /X]','Probe passed','PROBE=0','EXIT=37',
        'Hello from Oscar64!','CHELLO=23','CRC16=29B1','Nested calls OK',
        'C runtime passed','CEXIT=73','argument checks passed','Logical drive: 8','DEMO-DONE');
    const limit = demo.match(/Exclusive limit \$([0-9A-F]{4})/);
    assert(limit && parseInt(limit[1],16) < 0x9fe7,demo);
    await check('limit.com','Exclusive limit $9FE7');
    await enter('atsr');
    await enter('ctsr');
    await check('ctsr check','ASM ID 1 count 1','C ID 2 count 1','Check complete');
    await enter('unload /a');
    await check('limit.com','Exclusive limit $9FE7');
    await require('./fileman')(session);
    await require('./nibbles')(session,false);
    await check('limit.com','Exclusive limit $9FE7');
}).then(() => {
    if (process.argv.includes('--publish')) {
        fs.mkdirSync('dev',{recursive:true});
        fs.copyFileSync(disk,'dev/native.d64');
    }
    console.log('PASS native example disk and batch demo');
}).catch(error => { console.error(error); process.exitCode = 1; });
