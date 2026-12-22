// Build a small leaf resident and its relocation records. Run on the host only.
const fs=require('fs'), path=require('path'), {execFileSync}=require('child_process');
const {setup,tool}=require('../scripts/toolchain');
const run=(exe,args)=>execFileSync(exe,args,{stdio:'inherit',windowsHide:true});
const ca=name=>process.env.CC65_HOME ? path.join(process.env.CC65_HOME,'bin',name) : name;
function signature(text) {
    if (!/^[A-Z0-9._-]+$/.test(text)) throw Error('Use a stable uppercase vendor.product ID');
    let crc=-1;
    for (const byte of Buffer.from(text)) {
        crc^=byte;
        for (let i=0;i<8;i++) crc=(crc>>>1)^((crc&1)?0xedb88320:0);
    }
    return (~crc)>>>0;
}
function relocate(link) {
    const cache=new Map();
    function probe(delta) {
        if (!cache.has(delta)) cache.set(delta,link(0x8000+delta));
        const buf=cache.get(delta);
        if (buf.length!==cache.get(0).length) throw Error('Layout changed with origin');
        return buf;
    }
    const image=probe(0), page=probe(256), one=probe(1), records=[];
    for (let i=0;i<image.length;i++) {
        if (page[i]!==image[i]) {
            // Find the first origin causing a carry, even for an isolated #>label.
            let lo=0, hi=256;
            while (hi-lo>1) {
                const mid=(lo+hi)>>1;
                if (probe(mid)[i]===image[i]) lo=mid;
                else hi=mid;
            }
            records.push(i&255,(i>>8)|128,256-hi);
        } else if (one[i]!==image[i]) records.push(i&255,i>>8,0);
    }
    for (const delta of [0x127,0x3ad,0x700,0xcfe]) probe(delta);
    for (const [d,linked] of cache) {
        const actual=Buffer.from(image);
        for (let i=0;i<records.length;i+=3) {
            const index=records[i]+((records[i+1]&127)<<8);
            actual[index]+=records[i+1]&128 ? (d+records[i+2])>>8 : d;
        }
        if (!actual.equals(linked)) {
            const i=actual.findIndex((v,i)=>v!==linked[i]);
            throw Error('Non-relocatable link at delta '+d+', offset '+i+
                ', expected '+linked[i]+', got '+actual[i]);
        }
    }
    return {image,fixups:Buffer.from(records)};
}
function build(source,identifier,{out='build/native-examples',stack=64,pointers=[]}={}) {
    setup();
    fs.mkdirSync(out,{recursive:true});
    const prefix=path.join(out,path.parse(source).name+'-resident');
    let link, offsets;
    if (pointers.length>255) throw Error('Too many persistent pointers');
    if (source.endsWith('.s')) {
        if (pointers.length) throw Error('Supply assembly pointer offsets in the installer');
        run(ca('ca65'),[source,'-o',prefix+'.o']);
        link=base=>{
            run(ca('ld65'),['-t','none','--start-addr',''+base,'-D','__STACKSTART__=40960',
                '-D','__STACKSIZE__=25',prefix+'.o','-o',prefix+'.bin']);
            return fs.readFileSync(prefix+'.bin');
        };
    } else {
        const cc=tool('oscar64','oscar64');
        const compiler=path.isAbsolute(cc)?cc:process.env.PATH.split(path.delimiter)
            .map(d=>path.resolve(d,cc)).find(f=>fs.existsSync(f));
        const crt=prefix+'-crt.c';
        fs.writeFileSync(crt,fs.readFileSync(path.resolve(path.dirname(compiler),'../include/crt.c'),'utf8')
            .replace('#pragma startup(startup)','').replace(/\bstartup\b/g,'runtime_startup'));
        const compile=(base,end,frames,sp)=>{
            run(cc,['-n','-Os','-psci','-tf=bin','-rt='+crt,'-i=sdk/oscar64',
                '-dDOSBASE='+base,'-dDOSCODE='+(base+24),'-dDOSRESEND='+end,'-dDOSFRAMES='+frames,
                '-dDOSPAYLOADEND='+(sp+2),'-dDOSSTACKLO='+(sp&255),'-dDOSSTACKHI='+(sp>>8),'-o='+prefix+'.bin',
                'sdk/oscar64/resident.c',source]);
            return fs.readFileSync(prefix+'.map','utf8');
        };
        const map=compile(32768,49152,8192,49152);
        const first=(map,section)=>parseInt(map.match(new RegExp('^([0-9a-f]+) - [0-9a-f]+ : '+section+',','m'))[1],16);
        const frames=49152-parseInt(map.match(/^[0-9a-f]+ - ([0-9a-f]+) : STACK, stack/m)[1],16)+8;
        const end=first(map,'HEAP')-32768+frames+8;
        if (!Number.isInteger(stack)||stack<16||end+stack>8167) throw Error('Invalid resident size');
        link=base=>{
            const map=compile(base,base+end,frames,base+end+stack-2);
            const slots=pointers.map(name=>{
                if (!/^[a-zA-Z_]\w*$/.test(name)) throw Error('Invalid pointer name: '+name);
                const match=map.match(new RegExp('^([0-9a-f]+) - ([0-9a-f]+) : '+name+', DATA:bss$','m'));
                if (!match || parseInt(match[2],16)-parseInt(match[1],16)!==2)
                    throw Error('Expected a two-byte BSS pointer: '+name);
                return parseInt(match[1],16)-base;
            }).sort((a,b)=>a-b);
            if (slots.some((n,i)=>n<0 || n+2>end || (i && n<slots[i-1]+2)) ||
                (offsets && offsets.join()!==slots.join())) throw Error('Invalid or unstable pointer offsets');
            offsets=slots;
            const bin=fs.readFileSync(prefix+'.bin');
            if (bin.length>end || first(map,'STACK')<base+bin.length ||
                / : (?:crt_malloc|crt_free|exit|abort),/.test(map)) throw Error('Unsupported runtime layout');
            return Buffer.concat([bin,Buffer.alloc(end+stack-bin.length)]);
        };
    }
    const result=relocate(link);
    console.log(source+': '+result.image.length+' bytes, '+result.fixups.length/3+' fixups');
    return {...result,signature:signature(identifier),pointers:offsets||[]};
}
module.exports={build,signature,relocate};
