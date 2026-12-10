// Run the compiled host backend against real CMD DOS's compatible file/directory
// commands. Model detection and the legacy absolute-root spelling are adapted:
// this is not SD2IEC emulation.
require('./setup');
const fs=require('fs'),assert=require('assert/strict'),{execFileSync}=require('child_process');
const {tool}=require('./setup'),{fixture,start,monitorPath}=require('./cmd-hd-session');
const decode=require('./directory-image');
const messages=require('./output');
async function main(){
    const sd=process.argv.includes('--sd2iec'),base='build/host-session'+(sd?'-sd':'');
    const hd=base+'.dhd',disk=base+'.d64',parts=await fixture(hd);
    const bytes=fs.readFileSync(hd),first=parts[0],native=parts.find(p=>p.type===1);
    bytes.copy(bytes,first.offset,native.offset,native.offset+native.bytes);
    const table=384*512+65536+32;bytes[table+2]=1;bytes.writeUInt16BE(native.bytes/512,table+30);
    fs.writeFileSync(hd,bytes);
    execFileSync(tool('vice','c1541'),['-format','source,hs','d64',disk],{stdio:'pipe',windowsHide:true});
    if(process.argv.includes('--overflow')){
        const batch=base+'-many.bat';
        fs.writeFileSync(batch,require('../scripts/petscii')(Array.from({length:90},(_,i)=>'@echo x > f'+String(i).padStart(3,'0')).join('\r')+'\r@echo overflow ready\r'));
        execFileSync(tool('vice','c1541'),['-attach',disk,'-write',batch,'many.bat'],{stdio:'pipe',windowsHide:true});
    }
    const s=await start(hd,disk,true);let prompt='9:\\>';
    async function run(line,expected,next=prompt){
        if(sd){line=line.replaceAll('\\usb1','\\@1\\usb1');if(expected)expected=expected.replaceAll('\\USB1','\\1541\\USB1');if(!next.includes('\\1541'))next=next.replaceAll('\\USB1','\\1541\\USB1');}
        await s.enter('cls',prompt);const out=await s.enter(line,expected||next);await s.wait(next);prompt=next;
        console.log('PASS '+line);return out;
    }
    try{
        await run('cd \\@1',null,'9:\\1541>');await run('md usb1');await run('0:',null,'0:\\>');
        const crt=fs.readFileSync('build/easyflash/MCS-DOS.crt');
        const address=parseInt(fs.readFileSync('build/easyflash/shell.lbl','utf8').match(/^al ([\da-f]+) \.bank_drivemodel$/m)[1],16);
        let patched=false;
        for(let at=64;at<crt.length;at+=crt.readUInt32BE(at+4))
            if(crt.readUInt16BE(at+10)===12&&crt.readUInt16BE(at+12)===0xa000){
                // Keep real device 8 a 1541 when it supplies the overflow BAT.
                // The linked ABI's first byte argument is at SP+2 on entry.
                const stub=process.argv.includes('--overflow')?
                    [0xa0,2,0xb1,0x23,0xc9,8,0xd0,5,0xa9,1,0x85,0x1b,0x60,0xa9,8,0x85,0x1b,0x60]:
                    [0xa9,sd?9:8,0x85,0x1b,0x60];
                Buffer.from(stub).copy(crt,at+16+address-0xa000);patched=true;
            }
        assert(patched);
        if(sd){
            const hidden=crt.indexOf(Buffer.from('$*=H\0'));assert(hidden>=0);
            Buffer.from('$\0\0\0\0').copy(crt,hidden);
        }else{
            const legacyRoot=crt.indexOf(Buffer.from('CD:/\0'));
            assert(legacyRoot>=0,'legacy SoftIEC absolute-root command is present');
            Buffer.from('CD//\0').copy(crt,legacyRoot);
        }
        if(process.argv.includes('--native')){
            const labels=fs.readFileSync('build/easyflash/shell.lbl','utf8');
            for(const name of ['bank_ultimate_drive','bank_softiec_long_mount']){
                const addr=parseInt(labels.match(new RegExp('^al ([\\da-f]+) \\.'+name+'$','m'))[1],16);
                let found=false;
                for(let at=64;at<crt.length;at+=crt.readUInt32BE(at+4))
                    if(crt.readUInt16BE(at+10)===20&&crt.readUInt16BE(at+12)===0xa000){
                        Buffer.from([0xa9,1,0x85,0x1b,0x60]).copy(crt,at+16+addr-0xa000);found=true;
                    }
                assert(found);
            }
        }
        fs.writeFileSync(base+'.crt',crt);
        await s.command('attach "'+monitorPath(base+'.crt')+'" $20');await s.command('reset 1');await s.wait('0:\\>');
        await run('9:',null,'9:\\>');let out=await run('dir');assert(out.includes(sd?'<FAT>':'USB1'),out);
        await run('md forbidden',messages.SYSOUT_VIRTUAL_ROOT_NO_FILES);
        if(sd)await run('cd \\@1',null,'9:\\1541>');
        await run('cd usb1',null,'9:\\USB1>');await run('echo original > note');
        await require('./path-failures')(run,s.command,hd,9,'0:readme.txt',
            ['9:\\doesnotexist\\readme.txt', '9:\\usb1\\utilss\\readme.txt',
             ...(sd ? ['9:\\@254\\readme.txt', '9:\\@254'] : [])]);
        await require('./path-failures')(run,s.command,hd,9,'note',
            ['missing\\note', 'missing\\']);
        await require('./path-failures')(run,s.command,hd,9,'n*', ['missing\\'], ['copy']);
        await require('./path-failures')(run,s.command,hd,9,'missing\\note', ['note']);
        if(process.argv.includes('--path-failures')) return;
        if(process.argv.includes('--listing')){
            if(process.argv.includes('--native')){
                out=await run('dir /n',messages.SYSOUT_ULTIMATE_DOS_FAILED);
                assert(out.includes('Directory of')&&!out.includes('NOTE'),out);
                await s.enter('mount "Last Ninja 2, the [Side B].d64" 8:',messages.SYSOUT_REPLACE_MOUNT);
                await s.enter('y',prompt);
                const addr=parseInt(fs.readFileSync('build/easyflash/shell.lbl','utf8').match(/^al ([\da-f]+) \.mounts$/m)[1],16)+149;
                await s.command('bank ram');const saved=await require('./monitor').memory(s.command,addr,addr+148);await s.command('bank cpu');
                assert.equal(saved[0],8);assert.equal(saved[1],9);assert(saved[3]&128);
                const shown=String.fromCharCode(...saved.slice(4,132)).split('\0')[0].replace(/[\xc1-\xda]/g,c=>String.fromCharCode(c.charCodeAt(0)-128)).toUpperCase();
                assert.equal(shown,'USB1\\LAST NINJA 2, THE [SIDE B].D64');
                await s.enter('basic','ready.');await s.enter('shell',prompt);
                await s.command('bank ram');const restored=await require('./monitor').memory(s.command,addr,addr+148);await s.command('bank cpu');
                assert.deepEqual(restored,saved);
                console.log('PASS linked DIR /N dispatch, long comma-containing MOUNT and BASIC mount-record restoration (UCI mount boundary stubbed)');
            }
            if(process.argv.includes('--overflow')){
                await s.keys('8:many.bat\\x0d');
                await s.wait('overflow ready',180000); await s.wait(prompt);
                await run('dir /on /b > 0:overflow-list');
                out=await run('type 0:overflow-list /t:8');
                assert(out.includes('F089')&&out.includes('NOTE'),out);
                console.log('PASS linked buffered listing overflow beyond 86 records');
                return;
            }
            out=await run('dir');assert(out.includes('NOTE')&&!out.includes('~'),out);
            if(sd){
                out=await run('dir /n /l');assert(out.includes('note'),out);
                await run('set dircmd=/n');
                out=await run('dir /on');assert(out.includes('NOTE'),out);
                await run('set dircmd=');
                console.log('PASS linked unsupported /N fallback and DIRCMD with explicit switches');
            }
            out=await run('dir /on');assert(out.includes('NOTE'),out);
            await run('dir > 0:host-list');await run('type 0:host-list','NOTE');
            await run('md child');await run('cd child',null,'9:\\USB1\\CHILD>');
            await run('cd..',null,'9:\\USB1>');
            console.log('PASS buffered linked host DIR, sorted DIR, redirected DIR and directory lookup');
            return;
        }
        await run('md source');await run('cd source',null,'9:\\USB1\\SOURCE>');
        await run('echo alpha > one.txt');await run('echo beta > two.txt');
        // CMD DOS cannot stand in for the Ultimate UCI rename workaround.
        // Its original DOS-target protocol is covered by softiec-rename.
        const target=sd?'target':'renamed';
        await run('cd..',null,'9:\\USB1>');await run('md '+target);
        await run('copy source\\*.txt '+target+' /p','2 file(s) copied.');
        await run('type '+target+'\\one.txt','alpha');
        if(sd)await run('move target renamed');
        await run('cd renamed',null,'9:\\USB1\\RENAMED>');
        await run('type two.txt','beta');await run('copy \\usb1\\note',messages.SYSOUT_ONE_FILE_COPIED.trim());
        await run('copy note 0:host-note /p',messages.SYSOUT_ONE_FILE_COPIED.trim());
        await run('type 0:host-note','original');
        await run('copy 0:host-note copiedback /p',messages.SYSOUT_ONE_FILE_COPIED.trim());
        await run('type copiedback','original');
        await s.enter('basic','ready.');
        await s.enter('open15,9,15,"cd//":close15','ready.');
        await s.enter('shell',prompt);
        console.log('PASS BASIC return restores host directory after external CD');
        out=await run('dir /on');assert(out.includes('NOTE')&&out.includes('ONE.TXT')&&out.includes('TWO.TXT'),out);
        await run('dir /s > \\usb1\\listing');
        out=await run('type \\usb1\\listing','ONE.TXT');
        // Recursive file paths retain canonical partition aliases; prompts
        // expand them to display names. Check the stored listing itself.
        assert(out.includes(sd?'9:\\@1\\USB1\\RENAMED\\ONE.TXT':
            '9:\\USB1\\RENAMED\\ONE.TXT'),out);
        await run('type one.txt > \\usb1\\copied');await run('type \\usb1\\copied','alpha');
        await run('dir > 0:host-list');await run('type 0:host-list','ONE.TXT');
        await run('cd..',null,'9:\\USB1>');
        await run('echo image > image.d81');await run('cd image.d81',messages.SYSOUT_DIRECTORY_NOT_FOUND);
        await run('rd renamed',messages.SYSOUT_DIRECTORY_NOT_EMPTY);
        await run('rd renamed /s /p');await run('rd source /s /p');
        await run('del *.txt /p',messages.SYSOUT_FILE_NOT_FOUND);
        await run('chkdsk',messages.SYSOUT_UNSUPPORTED_DRIVE_TYPE);
        await run('diskinit',messages.SYSOUT_UNSUPPORTED_DRIVE_TYPE);
        await run('dir /s');await s.command('detach 9');
        const b=fs.readFileSync(hd).subarray(first.offset,first.offset+native.bytes),root=decode(b,256,1,1);
        const u=root.get('USB1'),files=decode(b,256,u.track,u.sector);
        assert(!files.has('RENAMED')&&!files.has('SOURCE'));
        assert.equal(files.get('NOTE').data.toString(),'ORIGINAL\r');
        assert.equal(files.get('COPIED').data.toString(),'ALPHA\r');
        require('./native-allocation')(b);
        console.log('PASS linked streaming host backend, directory commands, same-device file copies, redirection, root protection and no implicit mounting');
    }finally{await s.stop();}
}
main().catch(e=>{console.error(e);process.exitCode=1;});
