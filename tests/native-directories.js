// Exercise 1581 partition allocation and deletion only on a fresh D81.
const {execFileSync} = require('child_process');
const assert = require('assert/strict');
const {tool} = require('./setup');
const app = require('../sdk/oscar64/build')('sdk/optest.c',{out:'build/native-directories'});
require('./shell')('native-directories',async ({disk,command,enter})=>{
    await command('detach 8');
    execFileSync(tool('vice','c1541'),['-attach',disk,'-write',app.file,'optest.com,p'],
        {windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    async function test(args,code=0) {
        await enter('cls');
        const text=await enter('8:\\optest '+args,200);
        console.log(text);
        assert(text.includes(code?'DOS '+code+'\n':'OPTEST OK'),text);
    }
    await test('md test',1);
    await test('md test 121',1);
    await test('md test 400');
    await test('md test 400',5);
    await enter('subst 10: 8:\\test');
    await test('rd test',8);
    await test('ren test moved',8);
    await test('rd 10:',1);
    await enter('subst 10: /d');
    await enter('copy optest.com test\\inner.com');
    await test('ren test optest.com',8); // active executable
    await test('ren test config.sample',5);
    await test('ren test moved');
    await test('ren moved test');
    await test('rd test',7);
    await test('del test\\inner.com');
    await test('rd test');
    await test('rd test',3);
    console.log('PASS native 1581 directory creation, protection and empty removal');
},undefined,{drive:1581}).catch(error=>{console.error(error);process.exitCode=1;});
