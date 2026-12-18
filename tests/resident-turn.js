// A prompt can already be visible during an IEC stall. Wait for the
// banked FILEIO call to finish before feeding another command.
const fs=require('fs');
const asm=fs.readFileSync('build/easyflash/shell.asm','utf8');
// Oscar64 can preload the operation before hiding the sprite. A no
// longer contains $40 when we reach the banked call.
const pc=parseInt(asm.match(/^05:.*JSR .*\(caret_hide\..*\r?\n05:(\w+) : .*JSR .*\(resident_service\./m)[1],16);

module.exports=function turn({command,screen,until,memory}) {
    async function stop(addr) {
        const id=(await command('break exec '+addr.toString(16))).match(/BREAK:\s*(\d+)/i)[1];
        for(let i=0;i<240;i++) {
            await command('x');
            const r=(await command('r')).match(/\.;([\da-f]{4})\s+([\da-f]{2})/i);
            if(parseInt(r?.[1],16)===addr && (await memory(0x7f5))[0]===5) {
                await command('delete '+id);
                return;
            }
        }
        throw Error('Missed '+addr.toString(16)+'\n'+await screen());
    }
    return async function(line) {
        await command('keybuf '+line+'\\x0d');
        await stop(pc);
        if((await memory(0xd015))[0]&1) throw Error('Cursor sprite enabled during FILEIO');
        await command('stopwatch reset');
        await stop(pc+3);
        const cycles=Number((await command('stopwatch')).match(/Stopwatch:\s*(\d+)/i)[1]);
        console.log(line,cycles,Math.round(cycles/985.248)+' ms');
        await until(s=>s.endsWith('8:\\>'));
    };
};
module.exports.filePC=pc;
