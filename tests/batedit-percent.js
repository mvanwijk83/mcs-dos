// Check the actual colour RAM for a line wider than EDIT's 38 columns.
const fs=require('fs'),assert=require('assert/strict');
const {tool}=require('./setup');
const petscii=require('../scripts/petscii');
const message='ECHO Do you have disks in both %1 and %2?';
require('./shell')('batedit-percent',async ({command,disk,keys,until,memory,enter})=>{
    fs.mkdirSync('build/batedit',{recursive:true});
    await command('detach 8');
    const args=[];
    if(process.env.NATIVE_TEST_DISK) fs.copyFileSync(process.env.NATIVE_TEST_DISK,disk);
    else args.push('-write','apps/batedit/batedit.exe','batedit.exe,p');
    fs.writeFileSync('build/batedit/params.bat',petscii('@echo off\r'+message+'\recho Joined %1%2 and %1%CD%\r'));
    require('child_process').execFileSync(tool('vice','c1541'),['-attach',disk,...args,
        '-write','build/batedit/params.bat','params.bat,s'],{stdio:'pipe',windowsHide:true});
    await command('attach "'+disk+'" 8');
    const result=await enter('params.bat 8 9',120);
    console.log(result.split('\n').slice(-7).join('\n'));
    assert(result.includes('Do you have disks in both 8 and 9?'),result);
    assert(result.includes('Joined 89 and 88:\\'),result);
    const status=label=>until(s=>s.split('\n')[24]?.includes(label),90);
    const open=async arg=>{await keys('batedit'+arg+'\\x0d');await status('Ln 1 Col 1')};
    const quit=async()=>{await keys('\\x03n');await until(s=>s.endsWith('8:\\>'))};
    const expected=[1,1,15,15,15,15,15,1,1,15];
    async function check(row) {
        await status('Ln '+row+' Col '+(message.length+1));
        const address=0xd800+40*row+1+message.indexOf('%')-8;
        const ink=(await memory(address,address+expected.length-1)).map(n=>n&15);
        console.log('Ink for %1 and %2?',ink);
        return ink;
    }
    await open(' params');
    await keys('\\x11'+'\\x1d'.repeat(message.length));
    const loaded=await check(2);
    await quit();
    await open('');
    await keys([...petscii(message)].map(n=>'\\x'+n.toString(16).padStart(2,'0')).join(''));
    const typed=await check(1);
    await keys('\\x0decho %1%2 %1%cd% %%f %1 and %2');
    await status('Ln 2 Col 31');
    const adjacent=(await memory(0xd800+86,0xd800+110)).map(n=>n&15);
    assert.deepEqual(adjacent,'1111.111111.111.11.....11'.split('').map(v=>v==='1'?1:15));
    await quit();
    assert.deepEqual(loaded,expected);
    assert.deepEqual(typed,expected);
    console.log('PASS BATEDIT percent boundaries on load and while typing');
},process.env.NATIVE_TEST_CRT ? crt=>fs.copyFileSync(process.env.NATIVE_TEST_CRT,crt) : undefined).catch(e=>{console.error(e);process.exitCode=1;});

