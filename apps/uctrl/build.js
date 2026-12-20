// Standalone probe image for testing without changing the native demo disk.
const fs=require('fs'), path=require('path'), assert=require('assert/strict');
const {execFileSync}=require('child_process');
const {setup,tool}=require('../../scripts/toolchain');
setup();
const {file}=require('../../sdk/oscar64/build')(path.join(__dirname,'resttest.c'),{out:'build/resttest'});
const disk='build/resttest/resttest.d64';
execFileSync(tool('vice','c1541'),['-format','rest probe,23','d64',disk,
    '-attach',disk,'-write',file,'resttest.com,p'],{stdio:'pipe',windowsHide:true});
assert.deepEqual(require('../../tests/disk-image').files(disk).get('RESTTEST.COM').data,fs.readFileSync(file));
fs.copyFileSync(file,path.join(__dirname,'resttest.com'));
fs.copyFileSync(disk,'dev/resttest.d64');
