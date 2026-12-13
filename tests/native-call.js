// A suspended CALL owner must be protected even through a drive alias.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const probe = require('../sdk/oscar64/build')('tests/fileprobe.c',{out:'build/test-native-call'});
const petscii = require('../scripts/petscii');
require('./shell')('native-call',async ({command,enter,disk})=>{
    const parent = petscii('@echo off\rfor %%f in (*.txt) do (\rcall child.bat %%f\recho PARENT=%%f\r)\r');
    const child = petscii('@echo off\rquiet.com >9:parent.bat\recho GUARD=%ERRORLEVEL%\rprobe.com p 9:parent.bat\recho LOCK=%ERRORLEVEL%\r');
    const files = {'parent.bat':parent,'child.bat':child,'a.txt':Buffer.of(65),'c.txt':Buffer.of(67)};
    await command('detach 8');
    const args = ['-attach',disk];
    for (const [name,data] of Object.entries(files)) {
        const path = 'build/native-call-'+name;
        fs.writeFileSync(path,data);
        args.push('-write',path,name+',s');
    }
    const quiet = 'build/native-call-quiet.com';
    fs.writeFileSync(quiet,Buffer.from([0,128,76,16,128,77,67,83,68,1,0,0,0,19,0,19,0,0,169,42,96]));
    args.push('-write',quiet,'quiet.com,p','-write',probe.file,'probe.com,p');
    execFileSync(tool('vice','c1541'),args,{windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    await enter('subst 9: 8:\\');
    await enter('cls');
    const result = await enter('parent.bat');
    console.log(result);
    assert.equal(result.split('GUARD=1').length,3,result);
    assert.equal(result.split('LOCK=8').length,3,result);
    for (const name of ['A.TXT','C.TXT']) assert(result.toUpperCase().includes('PARENT='+name),result);
    await command('detach 8');
    const copy = 'build/native-call-after.bat';
    execFileSync(tool('vice','c1541'),['-attach',disk,'-read','parent.bat,s',copy],{windowsHide:true,stdio:'pipe'});
    assert.deepEqual(fs.readFileSync(copy),parent);
    console.log('PASS wildcard CALL, suspended parent protection via SUBST and loop restoration');
}).catch(e=>{console.error(e);process.exitCode=1;});
