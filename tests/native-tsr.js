// Use a disposable cartridge and the freshly built example disk. Run after sdk/examples.js.
const assert=require('assert/strict'),path=require('path');
require('./shell')('native-tsr',async ({command,enter,keys,until})=>{
    const disk=path.resolve('build/native-examples/native.d64').replaceAll('\\','/');
    await command('detach 8');
    await command('attach "'+disk+'" 8');
    async function check(line,...expected) {
        // CLS sets ERRORLEVEL. Preserve the immediately preceding INIT result.
        if (!line.startsWith('echo ')) await enter('cls');
        let text;
        if (line==='mem /c' && expected.length===3) {
            await keys('mem /c\\x0d');
            text=await until(s=>s.includes('Press any key to continue'));
            await keys('\\x20');
            assert((await until(s=>s.endsWith('8:\\>'))).includes('Largest program size'));
        } else text=await enter(line,100);
        console.log(text);
        for (const part of expected) assert(text.includes(part),text);
        return text;
    }
    await check('atsr');
    await check('mem /c','  1 ATSR.EXE','RES');
    await check('ctsr check','ASM ID 1 count 1','Check complete');
    await check('ctsr');
    await check('ctsr');
    const before=await check('mem /c','  1 ATSR.EXE','  2 CTSR.EXE','  3 CTSR.EXE');
    await check('ctsr check','ASM ID 1 count 2','C ID 2 count 1','C ID 3 count 1');
    await check('unload ctsr','Multiple residents');
    await check('ctsr fail');
    await check('echo INIT=%ERRORLEVEL%','INIT=77');
    await check('ctsr bad','Install refused');
    await check('marc','Out of memory');
    await check('ctsr check','ASM ID 1 count 3','C ID 2 count 2','C ID 3 count 2');
    await check('unload /i:2');
    await check('ctsr');
    const after=await check('mem /c','  1 ATSR.EXE','  4 CTSR.EXE','  3 CTSR.EXE');
    assert.equal(after.replace('  4 CTSR.EXE','  2 CTSR.EXE'),before);
    await check('unload atsr.exe');
    await check('ctsr drop');
    await check('ctsr check','C ID 4 count 1');
    await check('unload ctsr');
    await check('limit','Exclusive limit $9FE7');
    await check('atsr');
    await check('ctsr');
    await check('unload /a');
    await check('unload /a');
    await check('limit','Exclusive limit $9FE7');
    console.log('PASS INIT, relocation, duplicate instances, messages, rollback, hole reuse, unload and full recovery');
}).catch(error=>{console.error(error);process.exitCode=1;});
