// Link twice. Oscar64 addresses nonrecursive local frames absolutely, so
// they must be packed below the run-time stack, even under a large batch.
const fs = require('fs'), path = require('path');
const {execFileSync} = require('child_process');
const {tool} = require('../../scripts/toolchain');
const base = 0x8000, limit = 0xa000 - 25;
const align = n => Math.ceil(n / 8) * 8;

function range(map, name) {
    const m = map.match(new RegExp('^([0-9a-f]+) - ([0-9a-f]+) : ' + name + '$', 'm'));
    if (!m) throw Error('Missing Oscar64 section ' + name);
    return [parseInt(m[1],16), parseInt(m[2],16)];
}

function build(source, {out = 'build/native-c', heap, stack = 256, workspace = false, codeStart = 0x8021} = {}) {
    if (!Number.isInteger(codeStart) || codeStart < 0x8021 || codeStart >= limit)
        throw Error('Invalid start of persistent code');
    const name = path.parse(source).name;
    if (!/^[a-z0-9_-]{1,12}$/i.test(name)) throw Error('Use a 1–12 character CBM program name');
    if (!Number.isInteger(stack) || stack < 16 || stack > 8192 ||
        (heap !== undefined && (!Number.isInteger(heap) || heap < 0 || heap > 8192)))
        throw Error('Invalid stack or heap size');
    const exe = tool('oscar64','oscar64');
    const compiler = path.isAbsolute(exe) ? exe : process.env.PATH.split(path.delimiter)
        .map(dir => path.resolve(dir,exe)).find(file => fs.existsSync(file));
    if (!compiler) throw Error('Set OSCAR64_HOME or add Oscar64 to PATH');
    fs.mkdirSync(out,{recursive:true});
    const prefix = path.join(out,name);
    // Keep the installed compiler's arithmetic and malloc runtime. As in the
    // cartridge build, rename the stock startup and install our own instead.
    const runtime = fs.readFileSync(path.resolve(path.dirname(compiler),'../include/crt.c'),'utf8');
    if (!runtime.includes('#pragma startup(startup)')) throw Error('Unknown Oscar64 startup');
    const crt = prefix + '-crt.c';
    fs.writeFileSync(crt,runtime.replace('#pragma startup(startup)','').replace(/\bstartup\b/g,'runtime_startup'));
    function link(end, frames) {
        const sp = end + stack - 2;
        execFileSync(compiler,['-n','-Os','-psci','-tf=bin','-rt='+crt,'-i='+__dirname,
            ...(workspace ? ['-dDOSWORKSPACE=1','-dDOSSTACKLO='+(sp&255),'-dDOSSTACKHI='+(sp>>8)] : []),
            ...(codeStart===0x8021?[]:['-dDOSCODESTART='+codeStart]), '-dDOSFIXEDEND='+end, '-dDOSFRAMES='+frames, '-o='+prefix+'.bin',
            path.join(__dirname,'startup.c'),path.resolve(source)],{windowsHide:true,stdio:'inherit'});
        return fs.readFileSync(prefix+'.map','utf8');
    }

    // The measuring link has an entire 8 KiB for static frames above the
    // normal workspace. No bytes from that link are installed on the C64.
    const probe = link(0xc000,8192);
    const [heapStart] = range(probe,'HEAP, heap');
    const usesHeap = / : (?:crt_malloc|crt_free),/m.test(probe);
    if (heap === undefined) heap = usesHeap ? 256 : 0;
    if (usesHeap && heap < 8) throw Error('malloc/free require a heap of at least 8 bytes');
    heap = align(heap);
    const frames = align(0xc000 - range(probe,'STACK, stack')[1] + 8);
    const fixedEnd = heapStart + heap + frames;
    const minimum = fixedEnd + stack - base;
    if (base + minimum > limit)
        throw Error(name+' needs '+minimum+' bytes, maximum is '+(limit-base));
    const map = link(fixedEnd, frames);
    const [first, last] = range(map,'HEAP, heap');
    const [bottom, top] = range(map,'STACK, stack');
    if (first !== heapStart || last !== first + heap || bottom !== last || top < bottom || top > fixedEnd)
        throw Error('Oscar64 changed the measured memory layout');
    if (/ : (?:exit|abort), NATIVE_CODE:/m.test(map)) throw Error('Use dosexit() or return from main');
    // The native entry saves compiler registers, but does not initialize
    // Oscar64's optional user zero-page section at $F7.
    const [zpStart,zpEnd] = range(map,'ZEROPAGE, zeropage');
    if (zpEnd !== zpStart) throw Error('Application zero-page globals are unsupported');
    const binary = fs.readFileSync(prefix+'.bin');
    const image = 16 + binary.length;
    // Check individual code objects. A tail-merged helper may fall outside
    // the reported code section and be omitted from the emitted binary.
    for (const [,end,name] of map.matchAll(/^[0-9a-f]+ - ([0-9a-f]+) : (.+), (?:NATIVE_CODE|DATA):code$/gm))
        if (parseInt(end,16) > base + image)
            throw Error('Oscar64 truncated linked code at '+name);
    if (base + image > heapStart || !/^8010 - 8021 : startup, NATIVE_CODE:startup$/m.test(map))
        throw Error('Unexpected image or startup layout');
    const header = Buffer.from([0,128,0x4c,16,128,77,67,83,68,1,1,0,0,0,0,0,0,0]);
    header.writeUInt16LE(image,13);
    header.writeUInt16LE(minimum,15);
    const file = prefix+'.com';
    fs.writeFileSync(file,Buffer.concat([header,binary]));
    console.log(`${file}: image ${image}, BSS/padding ${heapStart-base-image}, heap ${heap}, frames/padding ${frames}, stack ${stack}, minimum ${minimum}`);
    return {file,image,minimum,heap,frames,stack,fixedEnd};
}

if (require.main === module) {
    const {values,positionals} = require('util').parseArgs({allowPositionals:true,options:{
        workspace:{type:'boolean'},heap:{type:'string'},stack:{type:'string'},out:{type:'string'}
    }});
    if (positionals.length !== 1) throw Error('Usage: node sdk/oscar64/build.js file.c [--heap N] [--stack N] [--workspace] [--out directory]');
    for (const key of ['heap','stack']) if (values[key] !== undefined) values[key] = Number(values[key]);
    build(positionals[0],values);
}
module.exports = build;
