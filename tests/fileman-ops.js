// Real keys, a disposable development cartridge and a fresh 1581 disk.
const assert=require('assert/strict');
const {execFileSync}=require('child_process');
const {tool}=require('./setup');
const file=require('../apps/fileman/build');
require('./shell')('fileman-ops-d81',async ({command,disk,keys,until,enter})=>{
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-format','ops,mc','d81',disk,'-attach',disk,
        '-write','build/AUTOEXEC.SAMPLE','testfile.sample,s','-write',file,'fileman.exe,p'],
        {windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    const ready=async (part,absent='Reading...')=>{
        console.log('Waiting for',part,'without',absent);
        return until(t=>t.includes(part)&&!t.includes(absent)&&!t.includes('Reading...')&&!t.includes('Copying...'),200);
    };
    const f3='\\x86',f5='\\x87',f6='\\x8b',f7='\\x88',ret='\\x0d',stop='\\x03',down='\\x11';
    await keys('fileman'+ret);
    await ready('fileman.exe');
    await keys('\\x1d\\x85');
    await ready('Select drive');
    await keys(ret);
    await ready('autoexec.bat');
    await keys('\\x9d');
    for (const [exists,choice] of [[false,'n'],[false,'y'],[true,'n'],[true,'y']]) {
        await keys(f3);
        await ready('Copy file (Y/N)?');
        assert.equal(await hasCopy(),exists);
        if(choice==='n' && !exists) {
            await keys('n');
            assert(!await hasCopy());
            continue;
        }
        await keys('y');
        if(exists) {
            await ready('Overwrite file (Y/N)?');
            await keys(choice);
        }
        await until(t=>!t.includes('(Y/N)?') && !t.includes('Reading...') && !t.includes('Copying...') &&
            t.split('\n').slice(2,21).some(l=>l.slice(20).includes('testfile.sample  s')),160);
        assert(await hasCopy());
    }
    async function hasCopy() {
        const text=await until(t=>t.includes('Name'));
        return text.split('\n').slice(2,21).some(l=>l.slice(20).includes('testfile.sample'));
    }
    async function focus(name,col) {
        const text=await until(t=>t.includes(name));
        const i=text.split('\n').slice(2,21).findIndex(l=>l.slice(col,col+20).includes(name));
        assert(i>=0,text);
        for(let n=0;n<i;++n) await keys(down);
    }
    await keys('\\x1d');
    await focus('testfile.sample',20);
    await keys(f5+ret);
    await ready('testfile.sample','Name:');
    await keys(f5);
    await ready('Name:');
    await keys('demx\\x14o'+ret);
    await ready('demo             s');
    await keys(f6);
    await ready('Delete file (Y/N)?');
    await keys(stop);
    await ready('demo','(Y/N)?');
    await keys(f6+'y');
    await ready('fileman.exe','demo');
    await keys('\\x9d'+f7);
    await ready('Name:');
    await keys('folder'+ret);
    await ready('Sectors:');
    await keys('400'+ret);
    await ready('folder           D');
    await focus('folder',0);
    await keys(f5+'moved'+ret);
    await ready('moved            D');
    await keys(f6);
    await ready('Delete folder (Y/N)?');
    await keys('y');
    await ready('fileman.exe','moved');
    await keys(stop);
    await until(t=>t.endsWith('8:\\>'));
    await enter('cls');
    const listing=await enter('dir');
    assert(!listing.includes('MOVED') && !listing.includes('FOLDER'),listing);
    console.log('PASS FILEMAN direct cursor copy, overwrite, cancellation, editing, rename, delete and 1581 directories');
},undefined,{drive:1581}).catch(e=>{console.error(e);process.exitCode=1;});
