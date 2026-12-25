// Use a disposable CRT and replace only the clock read in VICE.
const fs=require('fs'), assert=require('assert/strict'), {tool}=require('./setup');
const map=fs.readFileSync('build/easyflash/shell.map','utf8');
const addr=name=>parseInt(map.match(new RegExp('^(\\w+) - \\w+ : '+name,'m'))[1],16);
const boot=addr('boot_time,'),gate=addr('clock_snapshot,');
const dt=addr('dt, BSS:system_query@stack'),sample=addr('sample, BSS:bank_clockcmd@stack');
require('./shell')('uptime',async ({command,memory,disk,keys,until,enter})=>{
    await command('detach 8');
    if(process.env.NATIVE_TEST_DISK) fs.copyFileSync(process.env.NATIVE_TEST_DISK,disk);
    else require('child_process').execFileSync(tool('vice','c1541'),['-attach',disk,
        '-write','apps/clock/clock.com','clock.com,p'],
        {stdio:'pipe',windowsHide:true});
    const poke=(p,b)=>command('> '+p.toString(16)+' '+b.map(x=>x.toString(16).padStart(2,'0')).join(' '));
    const rtc=(dst,data)=>poke(gate,require('./rtc-stub')(gate,dst,data));
    async function check(line,...expected) {
        console.log('Checking '+line);
        const s=await enter(line,180);
        for (const part of expected) assert(s.includes(part),s);
    }
    await check('echo [%bootdate%][%boottime%]','[][]');
    await check('help uptime','Shows MCS-DOS uptime.');
    await check('uptime 1','Invalid parameter');
    await check('uptime /?','Shows MCS-DOS uptime.');
    await check('uptime','Boot time unavailable');
    await check('set bootdate=x','Invalid variable name');
    await check('echo clock=sd2iec,9 >0:config.sys');
    const first=[0xe8,7,2,28,23,55,50];
    await rtc(boot,first);
    await check('reboot');
    assert.deepEqual(await memory(boot,boot+6),first);
    assert.equal((await memory(addr('clockdevice,')))[0],9);
    await check('0:');
    await check('echo %bootdate% %boottime%','2024-02-28 23:55');
    await check('nlsfunc us');
    await check('echo %bootdate% %boottime%','02/28/2024 11:55p');
    await check('nlsfunc nl');
    const current=[0xe8,7,3,1,1,0,15];
    await rtc(sample,current);
    await check('uptime','System booted on 28-02-2024 at 23:55','Uptime: 1 day, 1 hour, 4 minutes');
    await check('uptime >0:report');
    await check('cls');
    await check('type 0:report','System booted on 28-02-2024 at 23:55','Uptime: 1 day, 1 hour, 4 minutes');
    await command('attach "'+disk+'" 8');
    await check('8:');
    await rtc(dt,current);
    await keys('clock\\x0d');
    await until(s=>s.split('\n')[24]?.includes('Uptime 25h04m'),180);
    await check('clock /q');
    await rtc(sample,[0xe8,7,2,28,23,55,49]);
    await check('uptime','Current time precedes boot time');
    assert.deepEqual(await memory(boot,boot+6),first);
    console.log('PASS boot timestamp, locale, leap day, seconds, CLOCK and backwards RTC');
},process.env.NATIVE_TEST_CRT ? crt=>fs.copyFileSync(process.env.NATIVE_TEST_CRT,crt) : undefined)
.catch(e=>{console.error(e);process.exitCode=1;});
