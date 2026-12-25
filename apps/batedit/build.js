const fs=require('fs'), path=require('path');
require('../../scripts/toolchain').setup();
const out='build/batedit';
fs.mkdirSync(out,{recursive:true});
// Commands with special argument rules come first. The high bit ends a word.
const commands=fs.readFileSync('src/core.c','utf8').split('const char *const commands[] = {')[1].split('};')[0];
const aliases=fs.readFileSync('src/edit.c','utf8').split('bank_commandid(const char *s)')[1].split('return -1;')[0];
const names=[...new Set(['ECHO','REM','PAUSE','CHOICE','IF','FOR','SET','COPY',
    'ECHO.','ELSE','IN','DO','NOT','ON','OFF',...Array.from((commands+aliases).matchAll(/"([A-Z]+)"/g),m=>m[1])])];
const bytes=names.flatMap(s=>Array.from(s,(c,i)=>c.charCodeAt(0)|(i===s.length-1?128:0)));
fs.writeFileSync(out+'/words.h','enum { '+names.map(n=>'K_'+n.replace('.','_DOT')).join(', ')+' };\n'+
    'static const Byte words[]={'+bytes.join(',')+',0};\n');
const program=path.join(__dirname,'batedit.exe');
const {file,minimum}=require('../../sdk/oscar64/build')(path.join(__dirname,'batedit.c'),
    {out,workspace:true,stack:32});
console.log('Text capacity without other allocations:',8167-minimum);
fs.copyFileSync(file,program);
module.exports=program;
