// Exercise the real gateway and inspect the resulting files independently.
const fs = require('fs'), assert = require('assert/strict');
const {execFileSync} = require('child_process');
const {tool} = require('./setup');
const out = 'build/test-native-files';
const build = require('../sdk/oscar64/build');
const files = ['info','hash','filetest'].map(name=>build('sdk/'+name+'.c',{out}).file);
files.push(build("tests/fileprobe.c",{out}).file);
const bytes = Buffer.from(Array.from({length:513},(_,i)=>i&255));
let crc = 65535;
for (const c of bytes) {
    crc ^= c<<8;
    for(let i=0;i<8;i++) crc = ((crc<<1)^((crc&32768)?0x1021:0))&65535;
}
const expected = 'CRC16='+crc.toString(16).toUpperCase().padStart(4,'0');
require('./shell')('native-files',async ({command,enter,disk})=>{
    const drive = (...args)=>execFileSync(tool('vice','c1541'),['-attach',disk,...args],
        {windowsHide:true,stdio:'pipe'});
    await command('detach 8');
    for (const file of files) drive('-write',file,require('path').basename(file)+',p');
    fs.writeFileSync(out+'/data',bytes);
    drive('-write',out+'/data','data,p');
    await command('attach "'+disk+'" 8');
    async function check(cmd,part) {
        if (!cmd.startsWith('echo ')) await enter('cls');
        const text = await enter(cmd);
        console.log(cmd,text.trim());
        if (part) assert(text.includes(part),text);
        return text;
    }
    await check('info data','PRG  Blocks: 3');
    await check('hash data',expected);
    await check('hash missing','File not found');
    await check('filetest 0:cartbin','Verified 513 bytes');
    await check('info 0:cartbin','Bytes: 513');
    await check('hash 0:cartbin',expected);
    await check('filetest binary >report');
    await check('type report','Verified 513 bytes');
    await check('hash binary',expected);
    await check('filetest binary','already exists');
    await check('hash binary >binary','busy');
    await check('hash binary >>binary','busy');
    await check('hash binary',expected);
    await check('fileprobe r binary','Bounds and locks OK');
    await check('fileprobe w binary','Poisoned write discarded');
    await check('fileprobe a binary');
    await check('echo STATUS=%ERRORLEVEL%','STATUS=1');
    await check('fileprobe e binary');
    await check('echo STATUS=%ERRORLEVEL%','STATUS=37');
    await check('fileprobe c binary >binary','Conflict caught');
    await check('echo STATUS=%ERRORLEVEL%','STATUS=1');
    await check('fileprobe c 0:cartbin >>0:cartbin','Conflict caught');
    await check('hash 0:cartbin',expected);
    await check('fileprobe z 0:empty','Zero created');
    await check('info 0:empty','Bytes: 0');
    await check('hash 0:empty','CRC16=FFFF');
    await check('fileprobe u userfile','USR created');
    await check('hash userfile','CRC16=29B1');
    await check('hash binary >sum');
    await check('type sum',expected);
    await command('detach 8');
    drive('-read','binary,s',out+'/readback');
    assert.deepEqual(fs.readFileSync(out+'/readback'),bytes);
    console.log('PASS native file services');
}).catch(e=>{console.error(e);process.exitCode=1;});
