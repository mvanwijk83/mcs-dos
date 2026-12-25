// Run after apps/batedit/build.js. All edits use disposable disk images.
const fs=require('fs'), assert=require('assert/strict'), path=require('path');
const {execFileSync}=require('child_process'), {tool}=require('./setup');
const petscii=require('../scripts/petscii'), rows=require('./monitor').rows;
const mock=JSON.parse(fs.readFileSync('assets/batedit-dark.petmate')).framebufs[0].framebuf;
const source=rows(mock.flat().map(p=>p.code)).slice(1,18).map(s=>s.slice(1,-1).trimEnd()+(s.endsWith('>')?'.':'')).join('\r')+'\r';
const app='apps/batedit/batedit.exe', cap=8167-fs.readFileSync(app).readUInt16LE(15);
assert(cap>=2048);
require('./shell')('batedit-editor',async ({command,disk,keys,until,memory,enter})=>{
    const diskcmd=(...args)=>execFileSync(tool('vice','c1541'),['-attach',disk,...args],{stdio:'pipe',windowsHide:true});
    const attach=()=>command('attach "'+disk+'" 8');
    await command('detach 8');
    const extra=['for %%f in (*.bat) do type %%f','if not "%1"=="a" goto done',
        'set x=%cd%','rem %x% /s','delete *.txt /p','external test /p',
        'echo '+'.'.repeat(40)+'%date%','echo %time%','uptime'];
    const args=[];
    if (process.env.NATIVE_TEST_DISK) fs.copyFileSync(process.env.NATIVE_TEST_DISK,disk);
    else args.push('-write',app,'batedit.exe,p');
    for (const [file,data] of Object.entries({'test.bat':petscii(source),'extra.seq':petscii(extra.join('\r')),
        'limit.bat':Buffer.alloc(cap,65),'big.bat':Buffer.alloc(cap+1,65)})) {
        const f='build/batedit/'+file;
        fs.writeFileSync(f,data);
        args.push('-write',f,file+',s');
    }
    diskcmd(...args);
    await attach();
    const shellColor=(await memory(0x286))[0]&15;
    const banner=['BATEDIT v1.0','Batch file editor for MCS-DOS','(C)2026 MCS Labs'];
    async function prompt() {
        const output=await until(s=>s.endsWith('8:\\>'),180);
        assert.equal(output,[...banner,'','8:\\>'].join('\n'));
        const ink=await memory(0xd800,0xd877);
        for (const [y,line] of banner.entries())
            assert(ink.slice(40*y,40*y+line.length).every(n=>(n&15)===shellColor));
    }
    const status=(s)=>until(t=>t.split('\n')[24]?.includes(s),180);
    async function open(arg='') {
        console.log('Opening',arg||'Untitled');
        await keys('batedit'+arg+'\\x0d');
        const t=await until(s=>s.split('\n')[24]?.includes('Ln 1 Col 1') || s.endsWith('8:\\>'),70);
        assert(t.includes('Ln 1 Col 1'),t);
    }
    const cells=()=>memory(0xe000,0xe3e7);
    const colors=async()=> (await memory(0xd800,0xdbe7)).map(n=>n&15);
    async function check(file,data) {
        await command('detach 8');
        diskcmd('-read',file+',s','build/batedit/saved.seq');
        assert.deepEqual(fs.readFileSync('build/batedit/saved.seq'),data);
    }
    await open(' test');
    const screen=await cells(),ink=await colors();
    console.log(rows(screen).join('\n'));
    assert.deepEqual((await memory(0xd020,0xd021)).map(v=>v&15),[0,0]);
    const free=cap-petscii(source).length;
    assert.equal(rows(screen)[24],' Ln 1 Col 1    Free:'+free+'  RUN/STOP:quit');
    const mismatches=[];
    mock.flat().forEach(({code,color},i)=>{
        if (i>=12 && i<28) return; // file title
        if (i===960) code=32; // plain black margin
        if (i===964 || i===970) code=49; // open at line 1, column 1
        if (i>=980 && i<984) code=String(free).charCodeAt(i-980);
        if (i>=408 && i<=411) color=5; // GOTO destination
        if (screen[i]!==code || (code!==32 && ink[i]!==color))
            mismatches.push([i,screen[i],code,ink[i],color]);
    });
    console.log('differences',mismatches.length,mismatches.slice(0,20));
    await command('screenshot "'+path.resolve('build/batedit/preview.png').replaceAll('\\','/')+'" 2');
    assert.equal(mismatches.length,0);
    await keys('\\x1dx');
    await status('Free:'+free); // overwrite
    assert.equal((await colors())[42],15);
    await keys('\\x9de');
    assert.equal((await colors())[42],7);
    await keys('\\x03n');await prompt();
    console.log('PASS exit banner, shell ink, Petmate and live recoloring');
    await open(' extra.seq');
    const cl=await colors();
    function color(r,s,k) {
        const i=extra[r].indexOf(s);
        assert(i>=0);
        const j=(r+1)*40+i+1;
        assert.deepEqual(cl.slice(j,j+s.length),Array(s.length).fill(k),s);
    }
    color(0,'for',7);color(0,'%%f',1);color(0,'do',7);color(0,'type',7);
    color(1,'goto',7);color(1,'%1',1);color(2,'%cd%',1);color(3,'%x%',15);
    color(4,'delete',7);color(4,'/p',10);color(5,'external',15);color(8,'uptime',7);
    await keys('\\x11'.repeat(6));
    await keys('\\x1d'.repeat(46));
    await status('Ln 7 Col 47');
    assert.equal((await colors())[7*40+31],1);
    await keys('\\x13\\x03n');await prompt();
    console.log('PASS batch syntax and horizontal scrolling');
    await open(' limit');
    await status('Free:0 ');
    await keys('\\x94');await status('Free:0 '); // full, insertion refused
    await keys('\\x1d\\x14');await status('Free:1 ');
    await keys('\\x94');await status('Free:0 ');
    await keys('\\x03n');await prompt();
    console.log('Testing oversized input');
    const err=await enter('batedit big',70);
    assert(err.includes('File too large'),err);
    console.log('PASS exact fit and oversize rejection',cap);
    await open();
    await status('Free:'+cap);
    assert.deepEqual((await cells()).slice(0,40),mock[0].map(p=>p.code));
    await keys('echo x\\x0d'.repeat(23));await status('Ln 24 Col 1');
    await status('Free:'+(cap-23*7));
    assert.equal((await colors())[41],7);
    await keys('\\x13\\x03y');await status('File name:');
    await keys('new\\x0d');await prompt();

    await open(' new');
    assert.equal(rows(await cells())[1].slice(1,7),'echo x');
    await keys('rem \\x03y');await status('Overwrite existing file');
    await keys('y');await prompt();
    await check('new.bat',petscii('rem  x\r'+'echo x\r'.repeat(22)));
    console.log('PASS new file, scrolling, extension and replacement');

}).catch(e=>{console.error(e);process.exitCode=1;});

