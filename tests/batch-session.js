// Real ROM-bank integration, command status, file loops and interactive CHOICE.
const assert = require('assert/strict'), fs = require('fs');
const {execFileSync} = require('child_process'), {tool} = require('./setup');
require('./shell')('batch-language', async ({disk, command, enter, keys, until}) => {
    const fixtures = {
        'args.bat': '@echo off\recho PARAM0=%0\recho PARAM1=%1\recho PARAM2=%2\recho PARAM9=%9\rexit 17\r',
        'blocks.bat': '@echo off\rset V=before\rif x==x (\rset V=after\recho FROZEN=%V%\r) else (\recho WRONG\r)\recho LIVE=%V%\rfor %%a in (1 2) do echo LOOP=%%a\rfor %%b in (X Y) do echo LOOP=%%b\rif x==x if y==z (echo WRONG) else (echo INNER-ELSE)\rif x==x echo LITERAL ELSE TEXT\rexit 23\r',
        'files.bat': '@echo off\rfor %%f in (*.txt) do (\rdir /b\recho FILE=%%f\rtype %%f\r)\rexit 31\r',
        'jumps.bat': '@echo off\rgoto answer%ERRORLEVEL%\recho WRONG\r:answer0\rif not errorlevel 1 goto LONGNAME1\recho WRONG\r:LONGNAME2\rexit 44\r',
        'choose.bat': '@echo off\rchoice /c:ABC Which option\rgoto answer%ERRORLEVEL%\r:answer2\rexit 72\r:answer1\rexit 71\r:answer3\rexit 73\r',
        'a.txt': 'A\r', 'b.txt': 'B\r', 'two words.dat': 'QUOTED\r',
        'exists.bat': '@echo off\rif exist a.txt echo EXISTS\rif not exist absent echo ABSENT\rif exist *.txt (echo WILD) else (echo BAD)\rif exist %1 echo QUOTED\rfor %%f in (a.txt b.txt) do if exist %%f echo CHECK=%%f\rif not exist 8:\\missing\\foo echo PATH-MISSING\rmissing\rif exist absent echo BAD\rif not errorlevel 1 goto bad\rif exist a.txt goto found\r:bad\recho BAD\rexit 1\r:found\rif not errorlevel 1 goto bad\recho STATUS-KEPT\rexit 81\r'
    };
    const prefix = 'IF x==x (\rREM ', suffix = '\rECHO LIMIT-OK\r)';
    const block = prefix + 'X'.repeat(256 - prefix.length - suffix.length) + suffix;
    fixtures['limit.bat'] = '@echo off\r' + block + '\rexit 51\r';
    fixtures['wide.bat'] = '@echo off\r' + block + ' \recho LIMIT-BAD\r';
    fixtures['nest.bat'] = '@echo off\rfor %%a in (1) do for %%b in (2) do echo NEST-BAD\recho NEST-BAD\r';
    await command('detach 8');
    const args = ['-attach', disk];
    let i = 0;
    for (const [name, text] of Object.entries(fixtures)) {
        const file = 'build/batch-session-' + i++;
        fs.writeFileSync(file, require('../scripts/petscii')(text));
        args.push('-write', file, name + ',s');
    }
    execFileSync(tool('vice', 'c1541'), args, {stdio:'pipe', windowsHide:true});
    await command(`attach "${disk}" 8`);
    await enter('cls');
    let text = await enter('echo CD=%CD% DRV=%DRIVE% VER=%VER%');
    const version = require('./source').header.match(/^#define VERSION "([^"]+)"/m)[1];
    assert(text.split('\n').includes('CD=8:\\ DRV=8 VER=' + version), text);
    await enter('mode drv ids=dos');
    text = await enter('echo CD=%CD% DRV=%DRIVE%');
    assert(text.includes('CD=A:\\ DRV=A'), text);
    await enter('mode drv ids=c64');
    await enter('set V=example');
    assert((await enter('echo VALUE=%V%')).toUpperCase().includes('VALUE=EXAMPLE'));
    await enter('set V=');
    assert((await enter('if "%V%"=="" echo EMPTY-VALUE')).includes('EMPTY-VALUE'));
    await enter('missing');
    text = await enter('echo STATUS=%ERRORLEVEL%');
    assert(text.includes('STATUS=1'), text);
    text = await enter('goto missing');
    assert(!text.includes('Syntax error') && !text.includes('Label not found'), text);
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=1'));
    await enter('missing');
    text = await enter('exit');
    assert(!text.includes('Syntax error'), text);
    text = await enter('exit 19');
    assert(!text.includes('Syntax error'), text);
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=1'));
    text = await enter('echo DATE=[%DATE%] TIME=[%TIME%]');
    assert(text.includes('DATE=[] TIME=[]') && !text.includes('No clock'), text);
    text = await enter('echo STATUS=%ERRORLEVEL%');
    assert(text.includes('STATUS=0'), text);
    await enter('cls');
    text = await enter('args.bat one "two words"');
    for (const expected of ['PARAM0=args.bat', 'PARAM1=one', 'PARAM2="two words"', 'PARAM9='])
        assert(text.toUpperCase().includes(expected.toUpperCase()), expected + '\n' + text);
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=17'));
    await enter('cls');
    text = await enter('blocks.bat');
    for (const expected of ['FROZEN=before', 'LIVE=after', 'LOOP=1', 'LOOP=2', 'LOOP=X', 'LOOP=Y', 'INNER-ELSE', 'LITERAL ELSE TEXT'])
        assert(text.toUpperCase().includes(expected.toUpperCase()), text);
    assert(!text.includes('WRONG'), text);
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=23'));
    await enter('cls');
    text = await enter('limit.bat');
    assert(text.includes('LIMIT-OK'), text);
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=51'));
    await enter('cls');
    text = await enter('wide.bat');
    assert(text.includes('Batch command too long') && !text.includes('LIMIT-OK') && !text.includes('LIMIT-BAD'), text);
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=1'));
    await enter('cls');
    text = await enter('nest.bat');
    assert(text.includes('Too many nested FOR commands') && !text.includes('NEST-BAD'), text);
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=1'));
    await enter('cls');
    text = await enter('files.bat');
    assert(text.toUpperCase().includes('FILE=A.TXT') && text.toUpperCase().includes('FILE=B.TXT'), text);
    assert(text.includes('\nA\n') && text.includes('\nB\n'), text);
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=31'));
    await enter('cls');
    text = await enter('jumps.bat');
    assert(!text.includes('WRONG'), text);
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=44'));
    await enter('cls');
    text = await enter('exists.bat "two words.dat"');
    for (const expected of ['EXISTS', 'ABSENT', 'WILD', 'QUOTED', 'CHECK=A.TXT', 'CHECK=B.TXT', 'PATH-MISSING', 'STATUS-KEPT'])
        assert(text.toUpperCase().includes(expected), expected + '\n' + text);
    assert(!text.includes('\nBAD\n'), text);
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=81'));
    await enter('cls');
    text = await enter('if exist 0:config.sample echo CART-FOUND');
    assert(text.includes('CART-FOUND'), text);
    await enter('cls');
    await keys('choose.bat\\x0d');
    await until(s => s.includes('Which option [A,B,C]?'));
    await keys('z');
    text = await until(s => s.includes('Which option [A,B,C]?'));
    assert(!text.trimEnd().endsWith('8:\\>'), text);
    await keys('b');
    await until(s => s.endsWith('8:\\>'));
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=72'));
    await enter('choice /c:');
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=255'));
    await keys('choice /n Pick\\x0d');
    await until(s => s.trimEnd().endsWith('Pick'));
    await keys('\\x03');
    await until(s => s.endsWith('8:\\>'));
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=0'));
    await enter('cls');
    await keys('choice /c:A /s Upper\\x0d');
    await until(s => s.includes('Upper [A]?'));
    text = await keys('a');
    assert(text.trimEnd().endsWith('Upper [A]?'), text);
    await keys('A');await until(s => s.endsWith('8:\\>'));
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=1'));
    await enter('cls');
    await keys('choice /c:a /s Lower\\x0d');
    await until(s => s.includes('Lower [a]?'));
    text = await keys('A');
    assert(text.trimEnd().endsWith('Lower [a]?'), text);
    await keys('a');await until(s => s.endsWith('8:\\>'));
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=1'));
    await enter('cls');
    await keys('choice /c:aA /s Mixed\\x0d');
    await until(s => s.includes('Mixed [a,A]?'));
    await keys('A');await until(s => s.endsWith('8:\\>'));
    assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=2'));
    console.log('PASS ROM batch blocks, parameters, global status/variables, file loops, label jumps and CHOICE');
}).catch(error => {console.error(error); process.exitCode=1;});
