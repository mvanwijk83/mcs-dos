const fs=require('fs'), path=require('path');
const out='build/snap';
const c=require('../../sdk/tsr').build('apps/snap/resident.c','MCSLABS.SNAP',{out});
fs.writeFileSync(out+'/snap.c',[
    '#define CSIG '+c.signature+'UL',
    '#include <mcsdos.h>',
    '#define IMAGE_SIZE '+c.image.length,
    'static unsigned char payload[IMAGE_SIZE+1+DOSPATHSIZE]={'+c.image.join(',')+'};',
    'static const unsigned char fixups[]={'+c.fixups.join(',')+'};',
    fs.readFileSync(path.join(__dirname,'install.c'),'utf8')
].join('\n'));
const {file}=require('../../sdk/oscar64/build')(out+'/snap.c',{out,stack:96});
const program=path.join(__dirname,'snap.com');
fs.copyFileSync(file,program);
module.exports=program;
