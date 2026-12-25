// Measure only the editor's banked FILEIO call, excluding foreground launches.
const fs=require('fs'), assert=require('assert/strict');
require('./shell')('native-rread',async ({command,memory,disk,screen,enter,until})=>{
    assert.equal((await memory(0x2a6))[0],1);
    for (const [k,v] of Object.entries({Drive8Type:1541,Drive8TrueEmulation:1,TrapDevice8:0}))
        assert((await command('resourceget "'+k+'"')).includes('='+v),k);
    await command('detach 8');
    fs.copyFileSync('build/native-examples/native.d64',disk);
    await command('attach "'+disk+'" 8');
    async function run(line,expected) {
        const s=await enter(line,240);
        const result=s.slice(s.lastIndexOf('8:\\>'+line));
        console.log(result);
        if(expected) assert(result.includes(expected),s);
    }
    const turn=require('./resident-turn')({command,screen,until,memory});
    async function request(arg,expected) {
        await turn('rread '+arg);
        await run('rread check',expected);
    }
    await run('copy status.exe 0:sample');
    await run('rread');
    const data=fs.readFileSync('build/native-examples/status.exe');
    const sample='Bytes 16 first '+data[0]+' last '+data[15];
    await request('0:sample',sample);
    await request('8:status.exe',sample);
    await request('stat 8:status.exe','Type 17 blocks 1');
    await request('0:absent','DOS 3');
    await run('echo RC=%ERRORLEVEL%','RC=3');
    await request('status.exe',sample);
    await run('unload rread');
    await run('limit','Exclusive limit $9FE7');
    console.log('PASS cartridge and 1541 reads, stat, missing file and recovery');
},undefined,{drive:1541,viceArgs:['-pal','-drive8truedrive','+trapdevice8']}).catch(e=>{console.error(e);process.exitCode=1;});
