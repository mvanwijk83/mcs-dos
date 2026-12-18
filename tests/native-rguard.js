const fs=require('fs'), assert=require('assert/strict');
const {execFileSync}=require('child_process'), {tool}=require('./setup');
const out='build/rguard';
const c=require('../sdk/tsr').build('tests/resident-read.c','MCSLABS.RGUARD',{out});
fs.writeFileSync(out+'/rguard.c',[
    '#define CSIG '+c.signature+'UL',
    'static const unsigned char payload[]={'+c.image.join(',')+'};',
    'static const unsigned char fixups[]={'+c.fixups.join(',')+'};',
    fs.readFileSync('sdk/rread-install.c','utf8')
].join('\n'));
require('../sdk/oscar64/build')(out+'/rguard.c',{out});
if (process.argv.includes('--build')) process.exit(0);
require('./shell')('native-rguard',async ({command,memory,disk,enter,until,screen})=>{
    await command('detach 8');
    fs.copyFileSync('build/native-examples/native.d64',disk);
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',out+'/rguard.com','rguard.com,p'],
        {windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    async function run(cmd,expected) {
        const s=await enter(cmd,240);
        console.log(s.split('\n').slice(-6).join('\n'));
        if(expected) assert(s.includes(expected),s);
    }
    const turn=require('./resident-turn')({command,screen,until,memory});
    await run('set testvar=9');
    await turn('rguard');
    await turn('status');
    await run('echo RC=%ERRORLEVEL%','RC=42');
    await run('rguard check','Bytes 2 first 0 last 0');
    const n=(await memory(0x98))[0];
    if(n) assert(!(await memory(0x259,0x259+n-1)).some(f=>f===3 || f===4));
    await run('unload /a');
    await run('filetest 0:pattern','Verified 513 bytes');
    console.log('PASS resident bounds, GETENV with live streams, denied mutations, errors, cleanup and foreground file service');
}).catch(e=>{console.error(e);process.exitCode=1;});
