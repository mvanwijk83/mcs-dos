// Independent, untagged level-0 members. An unsuccessful extraction
// must leave the same name available to a subsequent clean extraction.
const fs=require('fs'), assert=require('assert/strict');
const {execFileSync}=require('child_process');
const {tool}=require('./setup');
const {crc}=require('./marc-format');
const app='apps/marc/marc.com';
const data=Buffer.from('123456789');
assert.equal(crc(data),0xbb3d);
function member(name,method='-lh0-') {
    const h=Buffer.alloc(24+name.length);
    h[0]=h.length-2;
    h.write(method,2);
    h[7]=h[11]=data.length;
    h[17]=33; h[19]=32; h[21]=name.length;
    h.write(name,22);
    h.writeUInt16LE(crc(data),h.length-2);
    h[1]=h.subarray(2).reduce((a,b)=>a+b,0);
    return Buffer.concat([h,data,Buffer.of(0)]);
}
require('./shell')('marc-errors',async ({disk,command,enter})=>{
    const drive=(...args)=>execFileSync(tool('vice','c1541'),['-attach',disk,...args],
        {windowsHide:true,stdio:'pipe'});
    await command('detach 8');
    drive('-write',app,'marc.com,p');
    const bad=member('check');
    bad[bad.length-2]^=1;
    for (const [name,bytes] of Object.entries({bad,good:member('check'),
        unsafe:member('0:other'),unknown:member('check','-lh5-'),short:bad.subarray(0,32)})) {
        fs.writeFileSync('build/marc-fixture',bytes);
        drive('-write','build/marc-fixture',name+'.lha,s');
    }
    await command('attach "'+disk+'" 8');
    async function run(cmd,match) {
        await enter('cls');
        const text=await enter('marc '+cmd);
        console.log(cmd,text);
        assert(text.includes(match),text);
        assert(text.includes('-'.repeat(40)+'\n') && !text.includes('-'.repeat(40)+'\n\n'));
    }
    await run('x bad 0:','Archive damaged.');
    await run('x good 0:','Done.');
    await run('x good 0:','already exists');
    await run('x unsafe 0:','Invalid filename.');
    await run('t unknown','Unsupported method.');
    await run('t short','Archive damaged.');
    await run('a empty','Usage:');
    await run('a empty *.xyz','No matching files.');
    await run('a empty 0:check','Done.');
    await command('detach 8');
    drive('-read','empty.lha,s','build/marc-check');
    require('./marc-format').verify(fs.readFileSync('build/marc-check'),[['check',16,'-lh0-',data]]);
    console.log('PASS MARC invalid inputs, CRC rollback, no overwrite and untagged SEQ');
}).catch(e=>{console.error(e);process.exitCode=1;});
