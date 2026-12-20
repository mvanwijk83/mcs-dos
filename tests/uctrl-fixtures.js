const steps=[],cases=[];
const ok='00,OK',http='HTTP/1.1 200 OK\r\nConnection: close\r\n';
const send=(command,body=[],status=ok)=>steps.push({command,body,status});
let connected=false;
function rest(path,body,put=false,status=http){
    if(!connected){
        send([6,1],'HTTP','000 OK');
        send([3,2],[1]);
        send([3,5,0],[192,168,0,9,...Array(8).fill(0)]);
        connected=true;
    }
    send([6,17,put?2:1,...Buffer.from('192.168.0.9/v1/'+path)],[5],'000 OK');
    send([6,50,5,255],JSON.stringify({...body,errors:body.errors||[]}),status);
    send([6,18,5],[],'000 OK');
}
const u64='U64 Specific Settings',soft='SoftIEC Drive Settings',a='Drive A Settings';
const path=(cat,key)=>'configs/'+encodeURIComponent(cat)+'/'+encodeURIComponent(key);
const get=(cat,key,current,values)=>rest(path(cat,key),{[cat]:{[key]:{current,values}}});
const put=(cat,key,value)=>rest(path(cat,key)+'?value='+encodeURIComponent(value),{},true);
const drives=()=>send([4,41,1],[3,0,8,1,1,9,0,15,11,1]);
const assigned=(type,id,power)=>send([4,41,0],[3,type,id,power,1,9,0,15,11,1]);
function check(args,fail=false,occupied=0){
    cases.push({args,fail,occupied,stop:steps.length});
    connected=false;
}
check('/SAVE',true);
check('/A:ON,,1541 /ID:8 /SAVE',true);
check('/RESET /OFF',true);
check('/A:ON,8 /ID:9',true);
check('/MODEL:1541',true);
check('/T:2x',true);
check('/S:ON,12',true);
drives();assigned(0,8,1);get(a,'Drive Bus ID',8);check('/A:ON,10',true,10);
drives();check('/B');
drives();send([4,49]);assigned(0,8,0);check('/A:OFF');
drives();assigned(0,8,1);get(a,'Drive Type','1541',['1541','1571','1581']);get(a,'Drive Bus ID',8);
put(a,'Drive Bus ID',10);get(a,'Drive Bus ID',10);
put(a,'Drive Type','1581');get(a,'Drive Type','1581');assigned(2,10,1);check('/A:ON,10,1581');
drives();drives();get(u64,'Turbo Control','Off');
get(soft,'IEC Drive','Enabled');get(soft,'Soft Drive Bus ID',11);get(u64,'Joystick Swapper','Normal');check('');
// Invalid switches and fields must fail before touching UCI.
for(const option of ['/DISPLAY','/DISPLAY:NTSC','/DRIVE:A','/TURBO','/JOY','/SOFTIEC',
    '/A:ON,0','/B:ON,12','/A:ON,','/B:OFF,9,','/B:OFF,,1541,9','/B:ON,9,1234',
    '/A:ON,,1541','/A:OFF,9 /J','/A:,,1581','/S:ON,9,1541','/S:OFF,UCI','/S:ON,0',
    '/S:','/S:UCI,11','/S:UCI,OFF','/S:ON,OFF','/S:UCI,UCI','/S:11,10',
    '/A:ON,ON','/A:ON,OFF','/B:1541,1571','/B:9,10','/A:1541,1541','/A:UCI','/S:1581','/A:,ON','/B:9,,OFF','/S:ON,','/B:','/T:2,3','/J:OFF','/OFF,9'])check(option,true);
get(u64,'Joystick Swapper','Normal',['Normal','WASD Port 2']);put(u64,'Joystick Swapper','WASD Port 2');get(u64,'Joystick Swapper','WASD Port 2');check('/J:WASD2');
get(u64,'Turbo Control','Off',['Manual','Off']);get(u64,'CPU Speed',' 1',[' 1',' 8','10']);check('/T:5',true);
get(u64,'Turbo Control','Off',['Manual','Off']);get(u64,'CPU Speed',' 1',[' 1',' 8','10']);
put(u64,'CPU Speed',' 8');get(u64,'CPU Speed',' 8');put(u64,'Turbo Control','Manual');get(u64,'Turbo Control','Manual');check('/T:8');
get(soft,'IEC Drive','Enabled',['UCI Only','Enabled','Disabled']);get(soft,'Soft Drive Bus ID',11);
put(soft,'IEC Drive','UCI Only');get(soft,'IEC Drive','UCI Only');check('/S:ON,UCI');
rest(path(u64,'Joystick Swapper'),{},false,'HTTP/1.1 503 Failure');check('/J',true);
rest(path(u64,'Joystick Swapper'),{errors:['missing']});check('/J',true);
rest('machine:reset',{},true);check('/RESET');
rest('machine:poweroff',{},true);check('/OFF');
send([4,6]);check('/REBOOT');
// Power cycling B resets the drive CPU. Require GET_DRVINFO flag 0 for
// verification, even when drive RAM would still report an effective ID of 0.
send([4,41,1],[3,0,8,1,1,9,1,15,11,1]);send([4,51]);assigned(0,8,1);check('/B:OFF');
drives();assigned(0,8,1);send([4,50]);send([4,41,0],[3,0,8,1,1,9,1,15,11,1]);check('/B:ON');
// Genuine address and power mismatches must still fail.
drives();assigned(0,8,1);send([4,50]);send([4,41,0],[3,0,8,1,1,10,1,15,11,1]);check('/B:ON',true);
drives();assigned(0,8,1);send([4,50]);assigned(0,8,1);check('/B:ON',true);
drives();assigned(0,8,1);check('/A:ON,8');
drives();assigned(0,8,1);get(a,'Drive Type','1541',['1541','1571']);check('/A:1581',true);
get(u64,'Turbo Control','Manual',['Manual','Off']);put(u64,'Turbo Control','Off');get(u64,'Turbo Control','Off');check('/T:0');
get(u64,'Turbo Control','Manual');get(u64,'CPU Speed',' 8');check('/T');
get(soft,'IEC Drive','Enabled',['Enabled','Disabled']);get(soft,'Soft Drive Bus ID',11);check('/S:ON,8',true,8);
get(soft,'IEC Drive','Disabled',['Enabled','Disabled']);get(soft,'Soft Drive Bus ID',11);
put(soft,'Soft Drive Bus ID',10);get(soft,'Soft Drive Bus ID',10);
put(soft,'IEC Drive','Enabled');get(soft,'IEC Drive','Enabled');check('/S:ON,10');
get(u64,'Joystick Swapper','Normal',['Normal','Swapped']);put(u64,'Joystick Swapper','Swapped');get(u64,'Joystick Swapper','Normal');check('/J:SWAP',true);
check('/REU:512',true);
check('/OFF:1',true);
check('/DRIVE:C',true);
check('/DISPLAY:',true);

// Check a full status FIFO and a JSON body spanning several pages.
rest(path(u64,'Joystick Swapper'),{pad:'x'.repeat(510),[u64]:{'Joystick Swapper':{current:'Normal'}}},false,http.padEnd(256,' '));
check('/J');
get(u64,'Joystick Swapper','Normal',['Normal','Swapped']);check('/J:NORMAL');
get(soft,'IEC Drive','UCI Only');check('/S');
get(u64,'Turbo Control','TurboEnable Bit');get(u64,'CPU Speed','20');check('/T');
drives();assigned(0,8,1);get(a,'Drive Type','1541',['1541','1571']);put(a,'Drive Type','1571');
get(a,'Drive Type','1571');assigned(1,8,0);send([4,48]);assigned(1,8,1);check('/A:1571');
drives();check('/A');
drives();check('/A:ON');
drives();check('/B:OFF');
// Powered-off drive RAM may still report a stale IEC address. Check the
// configured destination before a plain power-on, even without an ID field.
drives();send([4,41,0],[3,0,8,1,1,10,0,15,11,1]);check('/B:ON',true,10);
drives();send([4,41,0],[3,0,8,1,1,10,0,15,11,1]);
send([4,50]);send([4,41,0],[3,0,8,1,1,10,1,15,11,1]);check('/B:ON');
drives();assigned(0,8,1);check('/B:ON,9,1571',true,9);
drives();assigned(0,8,1);send([4,50]);send([4,41,0],[3,0,8,1,1,9,1,15,11,1]);check('/B:ON,9,1571');
// Changing a model may power on a disabled drive. Restore OFF explicitly.
const b='Drive B Settings';
drives();assigned(0,8,1);get(b,'Drive Type','1571',['1541','1571']);
put(b,'Drive Type','1541');get(b,'Drive Type','1541');send([4,41,0],[3,0,8,1,0,9,1,15,11,1]);
send([4,51]);send([4,41,0],[3,0,8,1,0,9,0,15,11,1]);check('/B:OFF,9,1541');
const softState=state=>{get(soft,'IEC Drive',state,['Enabled','Disabled','UCI Only']);get(soft,'Soft Drive Bus ID',11);};
softState('Disabled');check('/S:ON',true,11);
softState('Disabled');put(soft,'IEC Drive','Enabled');get(soft,'IEC Drive','Enabled');check('/S:ON');
softState('Enabled');put(soft,'IEC Drive','Disabled');get(soft,'IEC Drive','Disabled');check('/S:OFF');
softState('Enabled');put(soft,'IEC Drive','Disabled');get(soft,'IEC Drive','Disabled');
put(soft,'Soft Drive Bus ID',10);get(soft,'Soft Drive Bus ID',10);check('/S:OFF,10');

// All six orders of power, ID and model must have the same effect.
for(const values of ['ON,9,1571','ON,1571,9','1571,ON,9','1571,9,ON','9,1571,ON','9,ON,1571']){
    drives();assigned(0,8,1);send([4,50]);send([4,41,0],[3,0,8,1,1,9,1,15,11,1]);
    check('/B:'+values);
}
drives();check('/A:1541');
drives();check('/A:ON,1541');
drives();assigned(0,8,1);get(a,'Drive Bus ID',8);
put(a,'Drive Bus ID',9);get(a,'Drive Bus ID',9);assigned(0,9,1);check('/A:9');
drives();assigned(0,8,1);get(a,'Drive Type','1541',['1541','1581']);get(a,'Drive Bus ID',8);
put(a,'Drive Bus ID',10);get(a,'Drive Bus ID',10);
put(a,'Drive Type','1581');get(a,'Drive Type','1581');assigned(2,10,1);check('/A:1581,10');
// Model-only and address-only writes must leave B off, even if firmware wakes it.
drives();assigned(0,8,1);get(b,'Drive Type','1571',['1571','1581']);
put(b,'Drive Type','1581');get(b,'Drive Type','1581');send([4,41,0],[3,0,8,1,2,9,1,15,11,1]);
send([4,51]);send([4,41,0],[3,0,8,1,2,9,0,15,11,1]);check('/B:1581');
drives();assigned(0,8,1);get(b,'Drive Bus ID',9);
put(b,'Drive Bus ID',10);get(b,'Drive Bus ID',10);send([4,41,0],[3,0,8,1,1,10,0,15,11,1]);check('/B:10');
drives();assigned(0,8,1);get(b,'Drive Bus ID',9);check('/B:8',true,8);
for(const mode of ['Enabled','Disabled','UCI Only']){
    softState(mode);put(soft,'Soft Drive Bus ID',10);get(soft,'Soft Drive Bus ID',10);check('/S:10');
}
softState('Enabled');check('/S:8',true,8);
for(const val of ['UCI','UCI,ON']){
    softState('Enabled');put(soft,'IEC Drive','UCI Only');get(soft,'IEC Drive','UCI Only');check('/S:'+val);
}
softState('Disabled');put(soft,'IEC Drive','Enabled');get(soft,'IEC Drive','Enabled');check('/S:11,ON');
module.exports={steps,cases};
