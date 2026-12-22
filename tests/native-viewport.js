// Real console, editor, RAM under KERNAL and color RAM on a disposable disk.
const fs=require('fs'), assert=require('assert/strict');
const {execFileSync}=require('child_process'), {tool}=require('./setup');
const out='build/view-test';
require('../sdk/tsr-examples')(out,['view']);
require('./shell')('viewport-session',async ({command,disk,keys,until,memory,enter})=>{
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',out+'/view.com','view.com,p'],
        {stdio:'pipe',windowsHide:true});
    await command('attach "'+disk+'" 8');
    const rail='@'.repeat(40);
    const prompt=s=>s.split('\n').slice(0,24).join('\n').trimEnd().endsWith('8:\\>') &&
        s.startsWith(rail) && s.endsWith(rail);
    async function run(line) {
        await keys(line+'\\x0d');
        const text=await until(prompt,60);
        console.log('PASS '+line);
        return text.split('\n');
    }
    const colors=async row=>(await memory(0xd800+40*row,0xd827+40*row)).map(v=>v&15);
    async function bounds(top,bottom) {
        const map=fs.readFileSync('build/easyflash/shell.map','utf8');
        for (const [name,n] of [['view_top',top],['view_bottom',bottom]]) {
            const addr=parseInt(map.match(new RegExp('^(\\w+) - \\w+ : '+name+',','m'))[1],16);
            assert.equal((await memory(addr))[0],n,name);
        }
    }
    await bounds(0,24);
    const baseline=await enter('cls');
    assert.equal(baseline.trim(),'8:\\>');
    await run('view');
    await bounds(1,23);
    assert((await run('view')).includes('Viewport already owned'));
    await run('cls');
    await run('ver');
    await keys('mem /c\\x0d');
    const listing=await until(s=>s.includes('Press any key to continue'));
    assert(listing.toLowerCase().includes('view.com'),listing);
    await keys('\\x20');
    assert((await until(prompt)).includes('Largest program size'));
    const image=require('path').resolve('build/view-test/viewport.png').replaceAll('\\','/');
    await command('screenshot "'+image+'" 2');
    await run('cls');
    const rows=await run('view test');
    assert.deepEqual(rows.slice(6,11),['4','5','6','7','Viewport OK'],rows.join('\n'));
    assert.equal(rows[4],'One row');
    for(let i=0;i<4;i++) assert.equal((await colors(6+i))[0],5+i);
    await bounds(1,23);
    await run('cls');
    // Scroll until the prompt is on the last console row. A stray full
    // screen scroll would also pull the lower rail into the text.
    let last;
    for(let i=0;i<9;i++) last=await run('echo line'+i);
    assert.equal(last[23],'8:\\>',last.join('\n'));
    assert(!last.slice(1,24).join('').includes('@'));
    assert(last.includes('line8'));
    assert((await colors(0)).every(n=>n===7));
    assert((await colors(24)).every(n=>n===3));
    await keys('echo errox\\x14r\\x0d');
    assert((await until(prompt)).includes('\nerror\n'));
    await keys('edit\\x0d');
    await until(s=>!s.startsWith(rail) && s.split('\n').length===25);
    await bounds(0,24);
    await keys('\\x03n');
    await until(prompt);
    await bounds(1,23);
    await enter('view drop',200);
    await bounds(0,24);
    await run('view');
    await enter('unload /a');
    await bounds(0,24);
    const clean=await enter('cls');
    assert.equal(clean,baseline);
    console.log('PASS protected rows, cursor, scroll colors, EDIT and foreground/owner restoration');
}).catch(e=>{console.error(e);process.exitCode=1;});
