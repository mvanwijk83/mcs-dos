// Verify the linker's minimum with exactly that much room under a real
// batch allocation, then move the same boundary down by a single byte.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const build = require('../sdk/oscar64/build');
const petscii = require('../scripts/petscii');
const messages = require('./output');
const out = 'build/test-native-c';
const app = build('sdk/ctest.c',{out});
const bytes = fs.readFileSync(app.file);
assert.equal(bytes.readUInt16LE(13),bytes.length-2);
assert.equal(bytes.readUInt16LE(15),app.fixedEnd-0x8000+app.stack);
assert.equal(app.heap,256);
assert(app.frames >= 128);
const small = build('sdk/chello.c',{out});
// Each wrapper must work as the only service linked. A larger application
// can mask a truncated final helper or a missing minimum API declaration.
for (const call of ['getarg(0, b, 129)', 'getcwd(b, 129)', 'getenv("x", b, 129)',
                    'getargc()', 'getdrive()', 'abortcheck()', 'getcmdline(b)',
                    'write(b)', 'writebuf(b, 5)', 'conwrite(b)', 'newline()', 'putchar(33)',
                    'isredirected()', 'fopen(b,0,0,(unsigned char *)b)',
                    'fread(1,b,8,(unsigned int *)(b+8))','fwrite(1,b,8,(unsigned int *)(b+8))',
                    'fclose(1)','fabort(1)','fstat(b,(DosStat *)(b+8))',
                    'getfileerror((DosError *)b)','printfileerror()']) {
    const name = call.split('(')[0].slice(0,12), source = out+'/'+name+'.c';
    fs.writeFileSync(source,'#include <mcsdos.h>\nstatic char b[129];\n'+
        'int main(void) { return dos'+call+'; }\n');
    const binary = fs.readFileSync(build(source,{out}).file);
    assert.deepEqual([...binary.subarray(10,12)],[1,0],call);
    assert(binary.subarray(18).includes(Buffer.from([0x20,0xfc,0x09])),call);
}
const custom = build('sdk/chello.c',{out:out+'/custom',heap:128,stack:512});
assert.equal(custom.minimum,small.minimum+128+256);
assert.throws(() => build('sdk/ctest.c',{out:out+'/reject',heap:0}), /require a heap/);
assert.throws(() => build('sdk/ctest.c',{out:out+'/reject',stack:8192}), /maximum is/);

require('./shell')('native-c-boundary', async ({disk,command,enter}) => {
    await command('detach 8');
    const args = ['-attach',disk,'-write',app.file,'ctest.exe,p',
        '-write',out+'/getcwd.exe','getcwd.exe,p','-write',out+'/getarg.exe','getarg.exe,p'];
    const body = '@echo off\rctest.exe\recho CODE=%ERRORLEVEL%\recho BATCH-INTACT\rexit /b 0\r';
    const padding = 8192 - 25 - app.minimum - 31 - body.length;
    for (const [name,n] of [['fit',padding],['short',padding+1]]) {
        const path = out+'/'+name+'.bat';
        fs.writeFileSync(path,petscii(body+'REM\r'.repeat(Math.floor(n/4))+' '.repeat(n%4)));
        args.push('-write',path,name+'.bat,s');
    }
    execFileSync(tool('vice','c1541'),args,{windowsHide:true,stdio:'pipe'});
    await command(`attach "${disk}" 8`);
    for (const name of ['getcwd','getarg']) {
        await enter('cls');
        await enter(name+'.exe');
        const status = await enter('echo MINIMAL=%ERRORLEVEL%');
        assert(status.includes('MINIMAL=0'),status);
    }
    console.log('PASS standalone C wrappers and minimum API declarations');
    for (const name of ['fit','short','fit']) {
        await enter('cls');
        const text = await enter(name+'.bat');
        console.log(text);
        assert(text.includes('BATCH-INTACT'),text);
        if (name === 'fit') {
            assert(text.includes('C runtime passed') && text.includes('CODE=0'),text);
        } else {
            assert(text.includes(messages.SYSOUT_OUT_OF_MEMORY) && text.includes('CODE=1'),text);
            assert(!text.includes('Nested calls OK'),text);
        }
    }
    console.log('PASS Oscar64 minimum, exact fit, one-byte shortage and recovery');
}).catch(error => { console.error(error); process.exitCode = 1; });
