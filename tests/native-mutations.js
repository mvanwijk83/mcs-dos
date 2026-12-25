const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const build = require('../sdk/oscar64/build');
const out = 'build/native-mutations';
const guard = build('tests/opguard.c',{out});
const sample = build('sdk/optest.c',{out});
const bytes = Buffer.from(Array.from({length:513},(_,i)=>i&255));
fs.writeFileSync(out+'/data',bytes);
fs.writeFileSync(out+'/live.bat',require('../scripts/petscii')('@guard.exe\r'));
require('./shell')('native-mutations',async ({disk,command,enter})=>{
    const disktool = (...args)=>execFileSync(tool('vice','c1541'),['-attach',disk,...args],
        {windowsHide:true,stdio:'pipe'});
    await command('detach 8');
    disktool('-write',guard.file,'guard.exe,p','-write',sample.file,'optest.exe,p',
        '-write',out+'/data','data,p','-write',out+'/live.bat','live.bat,s');
    await command('attach "'+disk+'" 8');
    await enter('subst 10: 8:\\');
    await enter('cls');
    const text=await enter('live.bat',400);
    console.log(text);
    assert(text.includes('Mutation guard OK'),text);
    await enter('cls');
    assert((await enter('optest del 10:live.bat >8:live.bat')).includes('busy'));
    // Check both directions across a SUBST alias on a disposable disk.
    await enter('attrib +l result');
    await enter('cls');
    assert.match(await enter('optest del 10:result',160), /DOS 7\n/);
    await enter('cls');
    assert.match(await enter('optest unlock 10:result',160), /OPTEST OK/);
    await enter('cls');
    const unlocked = await enter('attrib result');
    assert.match(unlocked, /    RESULT/);
    assert.doesNotMatch(unlocked, /L    RESULT/);
    await enter('cls');
    assert.match(await enter('optest lock 10:result',160), /OPTEST OK/);
    assert.match(await enter('attrib result'), /L    RESULT/);
    await enter('attrib -l result');
    await command('detach 8');
    disktool('-read','result,p',out+'/result','-read','live.bat,s',out+'/saved.bat');
    assert.deepEqual(fs.readFileSync(out+'/result'),bytes);
    assert.deepEqual(fs.readFileSync(out+'/saved.bat'),fs.readFileSync(out+'/live.bat'));
    console.log('PASS native exact mutations, metadata, sharing, staged replacement and readback');
}).catch(error=>{console.error(error);process.exitCode=1;});
