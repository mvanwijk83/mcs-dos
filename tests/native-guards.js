const fs=require('fs'), assert=require('assert/strict');
const {execFileSync}=require('child_process');
const {tool}=require('./setup');
const out='build/test-native-guards';
const app=require('../sdk/oscar64/build')('tests/fileguards.c',{out});
require('./shell')('native-guards',async ({command,enter,disk})=>{
    await command('detach 8');
    const drive=(...args)=>execFileSync(tool('vice','c1541'),args,{windowsHide:true,stdio:'pipe'});
    const blocks=Math.ceil(fs.statSync(app.file).size/254);
    fs.writeFileSync(out+'/fill',Buffer.alloc((662-blocks)*254-1,65));
    fs.writeFileSync(out+'/original','original');
    drive('-format','full,23','d64',disk,'-attach',disk,
        '-write',app.file,'guard.com,p','-write',out+'/original','locked,s',
        '-write',out+'/original','keep,s','-write',out+'/fill','fill,s');
    const image=fs.readFileSync(disk);
    // Track 18 sector 1, entry 1, type byte. Set the lock bit.
    const pos=(17*21+1)*256+32+2;
    assert.equal(image[pos],0x81);
    image[pos]|=0x40;
    fs.writeFileSync(disk,image);
    await command('attach "'+disk+'" 8');
    await enter('cls');
    const text=await enter('guard.com');
    console.log(text);
    const status=await enter('echo GUARD=%ERRORLEVEL%');
    assert(text.includes('Guards OK'),status);
    await command('detach 8');
    for(const name of ['locked','keep']) {
        drive('-attach',disk,'-read',name+',s',out+'/'+name);
        assert.equal(fs.readFileSync(out+'/'+name,'utf8'),'original');
    }
    console.log('PASS executable, lock, malformed requests and full-media preservation');
}).catch(e=>{console.error(e);process.exitCode=1;});
