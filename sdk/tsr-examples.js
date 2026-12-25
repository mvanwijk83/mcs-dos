const fs=require('fs'),path=require('path'),{execFileSync}=require('child_process');
const {build}=require('./tsr'), buildC=require('./oscar64/build');
module.exports=function examples(out, names=['ctsr','events','rread','rwrite','view']) {
    const asm=build('sdk/atsr.s','MCSLABS.ATSR',{out});
    const ca=name=>process.env.CC65_HOME ? path.join(process.env.CC65_HOME,'bin',name) : name;
    const run=(cmd,args)=>execFileSync(cmd,args,{stdio:'inherit',windowsHide:true});
    const prefix=out+'/atsr';
    fs.writeFileSync(prefix+'.inc',[
        '.dword $'+asm.signature.toString(16),
        '.word payload, '+asm.image.length+', 0, fixes, '+asm.fixups.length/3,
        '.byte DOSINIT | DOSMESSAGE',
        'payload: .byte '+asm.image.join(','),
        'fixes: .byte '+asm.fixups.join(','),''
    ].join('\n'));
    run(ca('ca65'),['-I',out,'sdk/atsr-install.s','-o',prefix+'.o']);
    run(ca('ld65'),['-t','none','--start-addr','32766','-D','__STACKSTART__=40960',
        '-D','__STACKSIZE__=25',prefix+'.o','-o',prefix+'.exe']);
    for (const name of names) {
        const c=build('sdk/'+name+'.c','MCSLABS.'+name.toUpperCase(),{out});
        fs.writeFileSync(out+'/'+name+'.c',[
            '#define ASIG '+asm.signature+'UL',
            '#define CSIG '+c.signature+'UL',
            'static const unsigned char payload[]={'+c.image.join(',')+'};',
            'static const unsigned char fixups[]={'+c.fixups.join(',')+'};',
            fs.readFileSync('sdk/'+name+'-install.c','utf8')
        ].join('\n'));
        buildC(out+'/'+name+'.c',{out});
    }
};
