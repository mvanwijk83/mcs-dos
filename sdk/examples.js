// Build a candidate disk. tests/native-examples.js promotes it after VICE passes.
const fs = require('fs'), path = require('path');
const {execFileSync} = require('child_process');
const {setup, tool} = require('../scripts/toolchain');
const petscii = require('../scripts/petscii');
const buildC = require('./oscar64/build');
setup();
const out = 'build/native-examples';
fs.mkdirSync(out, {recursive:true});
const disk = path.resolve(out, 'native.d64').replaceAll('\\','/');
const args = ['-format','mcs native,23','d64',disk,'-attach',disk];
function run(cmd, params) {
    execFileSync(cmd, params, {windowsHide:true,stdio:'inherit'});
}
function cc65(name) {
    return process.env.CC65_HOME ? path.join(process.env.CC65_HOME,'bin',name) : name;
}
function assemble(name) {
    const file = out + '/' + name;
    run(cc65('ca65'), ['sdk/' + name + '.s','-o',file + '.o']);
    run(cc65('ld65'), ['-t','none','--start-addr','32766','-D','__STACKSTART__=40960',
        '-D','__STACKSIZE__=25',file + '.o','-o',file + '.exe']);
    args.push('-write',file + '.exe',name + '.exe,p');
}
for (const name of ['status','hello','versions','tail','limit','leave','probe','argprobe']) assemble(name);
for (const name of ['chello','crc16','ctest','sysstat','outtest','info','hash','filetest','iotest','xdir','pathinfo','driveinfo','optest','dirpage']) {
    const {file} = buildC('sdk/' + name + '.c',{out});
    args.push('-write',file,name + '.exe,p');
}
args.push('-write',buildC('sdk/envtest.c',{out,workspace:true}).file,'envtest.exe,p');
args.push('-write',require('../apps/marc/build'),'marc.exe,p');
require('./tsr-examples')(out);
for (const name of ['atsr','ctsr','events','rread','rwrite','view']) args.push('-write',out+'/'+name+'.exe',name+'.exe,p');
args.push('-write',require('../apps/snap/build'),'snap.exe,p');
args.push('-write',require('../apps/clock/build'),'clock.exe,p');
// Interactive programs live on the disk but do not interrupt DEMO.BAT.
args.push('-write',require('../apps/nibbles64/build'),'nibbles.exe,p');
args.push('-write',require('../apps/fileman/build'),'fileman.exe,p');
args.push('-write',require('../apps/batedit/build'),'batedit.exe,p');
fs.writeFileSync(out + '/demo.bat',petscii([
    '@echo off','status.exe','echo STATUS=%ERRORLEVEL%','hello.exe','versions.exe',
    'tail.exe "two words" /X','limit.exe','probe.exe TEST','echo PROBE=%ERRORLEVEL%',
    'leave.exe','echo EXIT=%ERRORLEVEL%','chello.exe','echo CHELLO=%ERRORLEVEL%',
    'crc16.exe 123456789','ctest.exe exit','echo CEXIT=%ERRORLEVEL%',
    'argprobe.exe TEST','sysstat.exe','echo DEMO-DONE',''
].join('\r')));
args.push('-write',out + '/demo.bat','demo.bat,s');
assemble('stage');
run(tool('vice','c1541'),args);
module.exports = disk;
