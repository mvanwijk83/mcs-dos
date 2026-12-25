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
        '-D','__STACKSIZE__=25',file + '.o','-o',file + '.com']);
    args.push('-write',file + '.com',name + '.com,p');
}
for (const name of ['status','hello','versions','tail','limit','leave','probe','argprobe']) assemble(name);
for (const name of ['chello','crc16','ctest','sysstat','outtest','info','hash','filetest','iotest','xdir','pathinfo','driveinfo','optest','dirpage']) {
    const {file} = buildC('sdk/' + name + '.c',{out});
    args.push('-write',file,name + '.com,p');
}
args.push('-write',buildC('sdk/envtest.c',{out,workspace:true}).file,'envtest.com,p');
args.push('-write',require('../apps/marc/build'),'marc.com,p');
require('./tsr-examples')(out);
for (const name of ['atsr','ctsr','events','rread','rwrite','view']) args.push('-write',out+'/'+name+'.com',name+'.com,p');
args.push('-write',require('../apps/snap/build'),'snap.com,p');
args.push('-write',require('../apps/clock/build'),'clock.com,p');
// Interactive programs live on the disk but do not interrupt DEMO.BAT.
args.push('-write',require('../apps/nibbles64/build'),'nibbles.com,p');
args.push('-write',require('../apps/fileman/build'),'fileman.com,p');
args.push('-write',require('../apps/batedit/build'),'batedit.com,p');
fs.writeFileSync(out + '/demo.bat',petscii([
    '@echo off','status.com','echo STATUS=%ERRORLEVEL%','hello.com','versions.com',
    'tail.com "two words" /X','limit.com','probe.com TEST','echo PROBE=%ERRORLEVEL%',
    'leave.com','echo EXIT=%ERRORLEVEL%','chello.com','echo CHELLO=%ERRORLEVEL%',
    'crc16.com 123456789','ctest.com exit','echo CEXIT=%ERRORLEVEL%',
    'argprobe.com TEST','sysstat.com','echo DEMO-DONE',''
].join('\r')));
args.push('-write',out + '/demo.bat','demo.bat,s');
assemble('stage');
run(tool('vice','c1541'),args);
module.exports = disk;
