// Run once per medium. Only disposable copies of both images are writable.
const fs=require('fs'), assert=require('assert/strict');
const dev=process.argv.includes('--1541')?8:0;
const file=dev+':trial';
require('./shell')('native-rwrite-'+dev,async session=>{
    const {command,memory,disk,enter}=session;
    assert.equal((await memory(0x2a6))[0],1);
    for(const [k,v] of Object.entries({Drive8Type:1541,Drive8TrueEmulation:1,TrapDevice8:0}))
        assert((await command('resourceget "'+k+'"')).includes('='+v),k);
    await command('detach 8');
    fs.copyFileSync('build/native-examples/native.d64',disk);
    await command('attach "'+disk+'" 8');
    async function run(line,expected) {
        const s=await enter(line,300);
        const start=s.lastIndexOf('8:\\>'+line);
        assert(start>=0,s);
        const result=s.slice(start+4+line.length);
        console.log(line,result);
        if(expected) assert(result.includes(expected),s);
    }
    const turn=require('./resident-turn')(session);
    async function request(op,expected,content) {
        await turn('0:rwrite '+op+' '+file);
        await run('0:rwrite check',expected);
        if(content) await run('type '+file,'\n'+content+'\n');
    }
    await run('copy rwrite.com 0:rwrite.com');
    await run('0:rwrite');
    await request('new','Committed.','one');
    await request('new','DOS 5','one');
    await request('replace','Committed.','two');
    await request('append','Committed.','two\nadd');
    await request('abort','Aborted.','two\nadd');
    await request('leak','Left open.','two\nadd');
    await request('seek','Offset 4: a  Offset 0: t');
    await run('unload rwrite');
    await run('limit','Exclusive limit $9FE7');
    console.log('PASS create, conflict, replace, append, abort, automatic rollback, seek and unload on',dev);
},undefined,{drive:1541,viceArgs:['-pal','-drive8truedrive','+trapdevice8']})
.catch(e=>{console.error(e);process.exitCode=1;});
