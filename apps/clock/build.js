const fs=require('fs'), path=require('path'), assert=require('assert/strict');
const out='build/clock';
const c=require('../../sdk/tsr').build('apps/clock/resident.c','MCSLABS.CLOCK',{out});
// Locate the initializer in the final measured link, independent of its
// probe origin. Only this BSS range is filled by the foreground program.
const map=fs.readFileSync(out+'/resident-resident.map','utf8');
const base=parseInt(map.match(/^([a-f0-9]{4}) - \w+ : DATA, startup$/m)[1],16);
const [seed,end]=map.match(/^(\w+) - (\w+) : seed, DATA:bss$/m).slice(1).map(x=>parseInt(x,16));
assert(end-seed===27 && seed>=base && end<=base+c.image.length);
fs.writeFileSync(out+'/clock.c',[
    '#define CSIG '+c.signature+'UL',
    '#define SEED_OFFSET '+(seed-base),
    '#include "../../apps/clock/clock.h"',
    '#define CLOCK_WRAP',
    'typedef DosDateTime DateTime;',
    '#include "../../src/elapsed.h"',
    '#define PAYLOAD_SIZE '+c.image.length,
    '#define FIXUP_COUNT '+c.fixups.length/3,
    fs.readFileSync(path.join(__dirname,'install.c'),'utf8')
].join('\n'));
const {file,minimum}=require('../../sdk/oscar64/build')(out+'/clock.c',{
    out,stack:128,deferred:Buffer.concat([c.image,c.fixups])
});
assert(minimum<=5553,'CLOCK must still install alongside SNAP');
const program=path.join(__dirname,'clock.exe');
fs.copyFileSync(file,program);
module.exports=program;
