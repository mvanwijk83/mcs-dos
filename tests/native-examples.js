const fs = require('fs'), assert = require('assert/strict');
const disk = require('../sdk/examples');
require('./shell')('native-examples', async ({command,enter}) => {
    await command('detach 8');
    await command(`attach "${disk}" 8`);
    async function check(cmd,...expected) {
        await enter('cls');
        const text = await enter(cmd);
        console.log(cmd, text);
        for (const part of expected) assert(text.includes(part),text);
        return text;
    }
    await check('ver','2.3');
    await check('hello.com','Hello from MCS-DOS!');
    await check('versions.com','2.3 MCS-DOS','1.0 API');
    await check('limit.com','Exclusive limit $9FE7');
    await check('tail.com','Tail=[]');
    await check('run "tail.com"  "two  words" /x','Tail=["two  words" /x]');
    await check('probe.com test','Probe passed');
    const demo = await check('demo.bat','STATUS=42','Hello from MCS-DOS!','2.3 MCS-DOS',
        '1.0 API','Tail=["two words" /X]','Probe passed','PROBE=0','EXIT=37','DEMO-DONE');
    const limit = demo.match(/Exclusive limit \$([0-9A-F]{4})/);
    assert(limit && parseInt(limit[1],16) < 0x9fe7,demo);
    await check('limit.com','Exclusive limit $9FE7');
}).then(() => {
    if (process.argv.includes('--publish')) {
        fs.mkdirSync('dev',{recursive:true});
        fs.copyFileSync(disk,'dev/native.d64');
    }
    console.log('PASS native example disk and batch demo');
}).catch(error => { console.error(error); process.exitCode = 1; });
