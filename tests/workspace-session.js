// Real ROM, flash-backed command output, source >1 KiB, and allocation lifetime.
const assert = require('assert/strict'), fs = require('fs');
const {execFileSync} = require('child_process'), {tool} = require('./setup');
require('./shell')('workspace', async ({disk,command,enter,keys,until,memory}) => {
    const layout = JSON.parse(fs.readFileSync('build/easyflash/layout.json'));
    const map = fs.readFileSync('build/easyflash/shell.map','utf8');
    const address = name => parseInt(map.match(new RegExp(
        '^([0-9a-f]+) - [0-9a-f]+ : '+name+',','m'))[1],16);
    async function blocks() {
        const data = await memory(address('memory_blocks'),address('memory_blocks')+199);
        const result=[];
        for(let i=0;i<8;i++) {
            const p=i*25, size=data[p+2]|data[p+3]<<8;
            if(size) result.push({start:data[p]|data[p+1]<<8,size,
                bytes:data[p+4]|data[p+5]<<8,name:Buffer.from(data.slice(p+6,p+23)).toString('latin1').split('\0')[0]});
        }
        return result;
    }
    const body = '@echo off\r'+'REM padding for a larger batch image\r'.repeat(60)+
        'mem /c >0:ALLOC.TXT\rpause WORKSPACE-PAUSED\recho WORKSPACE-DONE\r';
    const fixtures = {
        'large.bat': body,
        'exit.bat':'@echo off\rexit 17\recho WRONG\r',
        'error.bat':'@echo off\rif x==x (\r',
        'stop.bat':'@echo off\rpause WORKSPACE-STOP\recho WRONG\r',
        'full.bat': 'REM\r'.repeat(Math.floor((layout.freeRam-1)/4))+
            ' '.repeat((layout.freeRam-1)%4),
        'oom.bat': 'x'.repeat(layout.freeRam)
    };
    await command('detach 8');
    for (const [name,text] of Object.entries(fixtures)) {
        const file='build/workspace-'+name;
        fs.writeFileSync(file,require('../scripts/petscii')(text));
        execFileSync(tool('vice','c1541'),['-attach',disk,'-write',file,name+',s'],
            {stdio:'pipe',windowsHide:true});
    }
    await command(`attach "${disk}" 8`);
    await enter('nlsfunc US');
    let text=await enter('mem');
    assert(text.includes(layout.freeRam.toLocaleString('en-US').padEnd(6)+' bytes free'),text);
    await keys('large.bat\\x0d');
    await until(s=>s.includes('WORKSPACE-PAUSED'));
    const active=await blocks();
    assert.equal(active.length,1);
    assert.equal(active[0].size,body.length+1);
    assert.equal(active[0].bytes,body.length);
    assert.equal(active[0].start,layout.workspace.end-body.length-1);
    assert.equal((await memory(active[0].start+body.length))[0],0);
    await keys('\\x20');
    await until(s=>s.endsWith('8:\\>'));
    assert.deepEqual(await blocks(),[],'EOF releases source');
    text=await enter('type 0:alloc.txt');
    assert(text.includes('LARGE.BAT') && text.includes('wait'),text);
    const first='$'+active[0].start.toString(16).toUpperCase();
    const last='$'+(layout.workspace.end-1).toString(16).toUpperCase();
    assert(text.includes(first+' '+last),text);
    for(const name of ['exit','error','full','oom']) {
        await enter('cls');text=await enter(name+'.bat');
        assert.deepEqual(await blocks(),[],name+' releases source');
        if(name==='oom')assert(text.includes('Out of memory'),text);
    }
    await keys('stop.bat\\x0d');await until(s=>s.includes('WORKSPACE-STOP'));
    await keys('\\x03');await until(s=>s.includes('Terminate batch job'));
    await keys('y');await until(s=>s.endsWith('8:\\>'));
    assert.deepEqual(await blocks(),[],'STOP releases source');
    text=await enter('mem /c');
    assert(text.includes('Modules using memory:\n\nStart End') && text.includes('None\n\nMemory summary:\n\n'),text);
    assert(!text.includes('LARGE.BAT') && text.includes(layout.freeRam.toLocaleString('en-US').padEnd(6)+' bytes free'),text);
    console.log('PASS contiguous workspace, large/exact-fit/OOM batches, MEM /C, flash output and allocation cleanup');
}).catch(error=>{console.error(error);process.exitCode=1;});
