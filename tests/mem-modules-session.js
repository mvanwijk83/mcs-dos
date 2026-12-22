// Report the active child, suspended caller, saved state and resumed parent.
const assert = require('assert/strict'), fs = require('fs');
const {execFileSync} = require('child_process'), {tool} = require('./setup');
require('./shell')('mem-modules', async ({disk, command, enter, keys, until}) => {
    const fixtures = {
        'parent.bat': '@echo off\rcall child.bat\rmem /c\rpause PARENT-HOLD\r',
        'child.bat': '@echo off\rmem /c >0:CHILD.TXT\r'
    };
    await command('detach 8');
    for (const [name, text] of Object.entries(fixtures)) {
        const file = 'build/mem-modules-' + name;
        fs.writeFileSync(file, require('../scripts/petscii')(text));
        execFileSync(tool('vice', 'c1541'), ['-attach', disk, '-write', file, name + ',s'],
            {stdio:'pipe', windowsHide:true});
    }
    await command(`attach "${disk}" 8`);
    await enter('cls');
    await keys('parent.bat\\x0d');
    let text = await until(s => s.includes('Press any key to continue'));
    assert(/PARENT\.BAT +[0-9A-F]{4}-[0-9A-F]{4} +[0-9,]+ RUN/.test(text), text);
    assert(/CHILD\.BAT +[0-9A-F]{4}-[0-9A-F]{4} +[0-9,]+ W/.test(text), text);
    assert(!text.includes('Call state'), text);
    await keys('\\x20');
    await until(s => s.includes('PARENT-HOLD'));
    await keys('\\x20');
    await until(s => s.endsWith('8:\\>'));
    await enter('cls');
    text = await enter('type 0:child.txt /h:8');
    assert(/PARENT\.BAT +[0-9A-F]{4}-[0-9A-F]{4} +[0-9,]+ W/.test(text), text);
    assert(/CHILD\.BAT +[0-9A-F]{4}-[0-9A-F]{4} +[0-9,]+ RUN/.test(text), text);
    assert(/Call state +[0-9A-F]{4}-[0-9A-F]{4} +[0-9,]+[ \t]*(?:\r?\n|$)/.test(text), text);
    assert(!text.includes('CALL STATE'), text);
    console.log('PASS MEM /C active child, suspended parent, mixed-case Call state and resumed parent/cache statuses');
}).catch(error => { console.error(error); process.exitCode = 1; });
