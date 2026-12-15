const fs=require('fs'), assert=require('assert/strict');
const {execFileSync}=require('child_process');
const {tool}=require('./setup');
const app=require('../apps/marc/build');
const out='build/marc/';
const {verify}=require('./marc-format');
const data=Buffer.from('abcabc abcabc '.repeat(155));
// 65 literals, then a long run. With the 37-byte header, an output
// flush lands in the final 94-byte input block in both encoding modes.
const edge=Buffer.concat([Buffer.from(Array.from({length:65},(_,i)=>i)),Buffer.alloc(149,255)]);
const raw=Buffer.from(Array.from({length:257},(_,i)=>i));
require('./shell')('marc',async ({disk,command,enter})=>{
    const drive=(...args)=>execFileSync(tool('vice','c1541'),['-attach',disk,...args],
        {windowsHide:true,stdio:'pipe'});
    await command('detach 8');
    drive('-write',app,'marc.com,p');
    for (const [name,bytes] of [['edge.dat,s',edge],['one.dat,s',data],['two.dat,p',raw],['usr123456789.dat,u',Buffer.from([1,2,3])]]) {
        fs.writeFileSync(out+'input',bytes);
        drive('-write',out+'input',name);
    }
    await command('attach "'+disk+'" 8');
    async function run(cmd,match) {
        await enter('cls');
        const text=await enter('marc '+cmd);
        console.log(cmd,text);
        assert(text.includes(match),text);
        return text;
    }
    await run('a test *.dat','Done.');
    await run('x test 0:','Done.');
    const list=await run('/l test','4 files');
    assert(list.includes('4 files'.padEnd(17)+'  2644    889'),list);
    const test=await run('t test','Tested 4 files: archive OK.');
    for (const name of ['edge.dat','one.dat','two.dat','usr123456789.dat'])
        assert(test.includes(name.padEnd(17)+'OK'),test);
    await run('a plain.lzh 0:*.dat lh0','Done.');
    await command('detach 8');
    for (const name of ['test.lha','plain.lzh']) drive('-read',name+',s',out+name);
    for (const name of ['test.lha','plain.lzh']) {
        verify(fs.readFileSync(out+name),[
            ['edge.dat',16,name==='test.lha'?'-lzs-':'-lh0-',edge],
            ['one.dat',16,name==='test.lha'?'-lzs-':'-lh0-',data],
            ['two.dat',17,'-lh0-',raw],
            ['usr123456789.dat',18,'-lh0-',Buffer.from([1,2,3])]
        ]);
    }
    console.log('PASS MARC round trip, independent LZS, headers, CRC, bytes and CBM types');
}).catch(e=>{console.error(e);process.exitCode=1;});
