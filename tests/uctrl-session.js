// Exercise the linked commands on an ordinary C64 with no UCI.
const assert=require('assert/strict');
require('./shell')('uctrl',async({enter,keys,until})=>{
    async function run(s){
        const prompt=text=>text.endsWith("8:\\>") && text.includes(s);
        let text=await keys(s+"\\x0d",500);
        if(!prompt(text))text=await until(prompt);
        return text.slice(text.lastIndexOf(s));
    }
    for(const s of ['uctrl /?', 'help uctrl']){
        await keys('cls\\x0d');
        const text=await enter(s);
        assert(text.includes('Controls Ultimate hardware.') && text.includes('WASD2'),text);
        assert(text.includes('/B:9,1571') && !text.includes('DISPLAY'),text);
    }
    for(const s of ['uctrl','uctrl /a','uctrl /b:off','uctrl /j:swap','uctrl /t:20',
        'uctrl /s:on,11','uctrl /b:on,9,1541','uctrl /b:1571','uctrl /a:1581,9,on','uctrl /s:uci','uctrl /s:11','uctrl /s:on,uci']){
        const text=await run(s);
        assert(text.includes('Ultimate UCI unavailable'),text);
        if(s==='uctrl')assert((await enter('echo RC=%ERRORLEVEL%')).includes('RC=1'));
    }
    for(const s of ['uctrl /save','uctrl /b:on,,1571','uctrl /a:on,off','uctrl /s:11,uci','uctrl /a:on,12','uctrl /reset /j','uctrl /display','uctrl /display:ntsc',
        'uctrl /off:1','uctrl /reboot /save','uctrl /j:bad','uctrl /t:xyz']){
        const text=await run(s);
        assert(text.includes('Invalid parameter'),text);
    }
    console.log('PASS UCTRL help, parsing, missing interface and ERRORLEVEL');
}).catch(e=>{console.error(e);process.exitCode=1;});
