// Optional argument: an unmodified single-stage CLOCK.COM for comparison.
const fs=require('fs'),assert=require('assert/strict'),{execFileSync}=require('child_process');
const {tool}=require('./setup');
const map=fs.readFileSync('build/easyflash/shell.map','utf8');
const address=name=>parseInt(map.match(new RegExp('^(\\w+) - \\w+ : '+name+', NATIVE_CODE:code$','m'))[1],16);
const files={clock:'apps/clock/clock.com'};
if(process.argv[2])files.prior=process.argv[2];
require('./shell')('preload-time',async ({command,disk,enter,screen})=>{
    await command('detach 8');
    const args=['-attach',disk];
    for(const [name,file] of Object.entries(files))args.push('-write',file,name+'.com,p');
    execFileSync(tool('vice','c1541'),args,{windowsHide:true,stdio:'pipe'});
    await command('attach "'+disk+'" 8');
    for(const name of Object.keys(files))await enter('copy '+name+'.com 0:'+name+'.com',300);
    async function stop(pc) {
        const id=(await command('break exec '+pc.toString(16))).match(/BREAK:\s*(\d+)/i)[1];
        for(let i=0;i<300;++i) {
            await command('x');
            if(parseInt((await command('r')).match(/\.;([\da-f]{4})/i)?.[1],16)===pc) {
                const cycles=Number((await command('stopwatch')).match(/Stopwatch:\s*(\d+)/i)[1]);
                await command('delete '+id);
                return cycles;
            }
        }
        throw Error('Missed '+pc.toString(16)+'\n'+await screen());
    }
    for(const drive of ['0:','8:'])for(const [name,file] of Object.entries(files)) {
        const image=fs.readFileSync(file);
        for(const tail of image[12]?[' /?','']:[' /?']) {
            const cmd=drive+name+tail;
            await command('keybuf '+cmd+'\\x0d');
            await stop(address('runcmd'));
            await command('stopwatch reset');
            const total=await stop(image.readUInt16LE(3));
            console.log(cmd,total,(total/985248).toFixed(3)+'s');
            await stop(address('input'));
        }
    }
},undefined,{drive:1541,viceArgs:['-pal','-drive8truedrive','+trapdevice8']})
    .catch(e=>{console.error(e);process.exitCode=1;});
