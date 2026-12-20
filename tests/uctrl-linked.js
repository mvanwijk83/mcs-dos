// Run linked UCTRL with strict scripted UCI requests, RAM gates and mock peripherals.
require('./setup');
const fs=require('fs'),assert=require('assert/strict');
const {steps,cases}=require('./uctrl-fixtures');
const dir='build/easyflash/',map=fs.readFileSync(dir+'shell.map','utf8');
const sym=name=>parseInt(map.match(new RegExp('^([0-9a-f]{4}) - .... : '+name+', ','m'))[1],16);
const crt=fs.readFileSync(dir+'MCS-DOS.crt'),banks=[];
for(let p=64;p<crt.length;p+=crt.readUInt32BE(p+4))
 if(crt.readUInt16BE(p+12)===40960)banks[crt.readUInt16BE(p+10)]=crt.subarray(p+16,p+8208);
const prg=fs.readFileSync(dir+'shell.prg');
let step=0;
for(const test of cases){
const m=Buffer.alloc(65536);prg.copy(m,prg.readUInt16LE(),2);
let output='';let off=0x8000,argc=0;
for(let arg of ['uctrl',...test.args.split(' ').filter(Boolean)]){
 m.writeUInt16LE(off,sym('args')+2*argc++);
 m.write(arg,off);off+=arg.length+1;
}
m[sym('argc')]=argc;m.writeUInt16LE(0xde1c,sym('ultimatebase'));m.writeUInt16LE(0xc9a0,0x23);
let pc=sym('uctrlcmd'),a=0,x=0,y=0,c=0,z=false,n=false,v=false,sp=255,bank=5,request=[],pending=false,body,status,di,si,done=false;
m[0x7f5]=bank;
const read=p=>{
 if(p>=0xa000&&p<0xc000)return banks[bank][p-0xa000];
 if(p===0xde1d)return 201;
 if(p===0xde1c)return pending?32|(di<body.length?128:0)|(si<status.length?64:0):0;
 if(p===0xde1e)return body[di++];
 if(p===0xde1f)return status[si++];
 return m[p];
};
const write=(p,b)=>{
 b&=255;
 if(p===0xde00)bank=b;
 if(p===0xde1d)request.push(b);
 if(p===0xde1c){
   if(b===1){
     assert(!pending);const expected=steps[step];
     assert.deepEqual(request,expected.command,'step '+step+' '+test.args+' '+Buffer.from(request).toString('ascii'));
     body=Buffer.from(expected.body);status=Buffer.from(expected.status);di=si=0;pending=true;
   }else{
     assert.equal(b,2,[step,test.args,di,si,pc.toString(16)].join(" "));assert(pending);assert.equal(di,body.length);assert.equal(si,status.length);
     pending=false;step++;request=[];
   }
 }
 m[p]=b;
};
const next=()=>read(pc++),word=()=>next()|next()<<8,ptr=p=>read(p)|read((p+1)&255)<<8;
const push=b=>m[256+sp--]=b,pop=()=>m[256+(++sp)];
const ret=()=>{if(sp===255)done=true;else pc=1+(pop()|pop()<<8);};
const flags=t=>{t&=255;z=t===0;n=t>=128;return t};
const cmp=(l,r)=>{c=+(l>=r);flags(l-r)};
const adc=t=>{const r=a+t+c;v=!!(~(a^t)&(r^a)&128);c=+(r>255);a=flags(r)};
const addr=(op,idx=x)=>{
 switch((op>>2)&7){
 case 0:return ptr((next()+x)&255);
 case 1:return next();
 case 2:return pc++;
 case 3:return word();
 case 4:return (ptr(next())+y)&65535;
 case 5:return (next()+idx)&255;
 case 6:return (word()+y)&65535;
 case 7:return (word()+idx)&65535;
 }};
// Run the linked parser, formatter, bank gates, UCI/HTTP driver and error
// reporting. Supply a clock, output sink, and IEC and cache maintenance stubs.
const skip=[sym('clock'),sym('outc'),sym('consoleout'),sym('drivepresent'),sym('batch_cache_clear'),sym('nav_invalidate'),sym('working_clear'),sym('newline'),sym('consoleline')];
for(let i=0;i<500000&&!done;i++){
 if(skip.includes(pc)){
   if(pc===skip[2]){
     let ptr=m.readUInt16LE(parseInt(map.match(/^([0-9a-f]{4}) - .... : SSTACK, sstack$/m)[1],16));
     for(let j=0;j<200&&read(ptr);j++){
       const ch=read(ptr++);
       output+=String.fromCharCode(ch>=193&&ch<=218?ch-128:ch>=65&&ch<=90?ch+32:ch);
     }
   }
   if(pc===skip[7]||pc===skip[8])output+='\n';
   a=pc===skip[3]&&test.occupied?1:0;m.writeUInt16LE(a,27);ret();continue;
 }
 let at=pc,op=next(),p,t,b,fn=op>>5;
 if((op&3)===1){
  p=addr(op);
  if(fn===4){write(p,a);continue}
  t=read(p);
  switch(fn){
  case 0:a=flags(a|t);break;case 1:a=flags(a&t);break;case 2:a=flags(a^t);break;
  case 3:adc(t);break;case 5:a=flags(t);break;case 6:cmp(a,t);break;case 7:adc(t^255);break;
  }continue;
 }
 if((op&31)===16){t=(next()<<24)>>24;if([!n,n,!v,v,!c,c,!z,z][fn])pc+=t;continue}
 switch(op){
 case 0x20:p=word();push((pc-1)>>8);push(pc-1);pc=p;break;
 case 0x60:ret();break;case 0x4c:pc=word();break;case 0x6c:pc=m.readUInt16LE(word());break;
 case 0x08:push(c|z<<1|v<<6|n<<7);break;case 0x28:b=pop();c=b&1;z=!!(b&2);v=!!(b&64);n=!!(b&128);break;
 case 0x48:push(a);break;case 0x68:a=flags(pop());break;
 case 0x18:c=0;break;case 0x38:c=1;break;case 0x78:case 0x58:case 0xea:break;
 case 0xaa:x=flags(a);break;case 0x8a:a=flags(x);break;case 0x98:a=flags(y);break;case 0xa8:y=flags(a);break;
 case 0xba:x=flags(sp);break;case 0x9a:sp=x;break;
 case 0xca:x=flags(x-1);break;case 0xe8:x=flags(x+1);break;case 0xc8:y=flags(y+1);break;case 0x88:y=flags(y-1);break;
 case 0xa0:y=flags(next());break;case 0xa2:x=flags(next());break;
 case 0xa4:case 0xac:case 0xb4:case 0xbc:y=flags(read(addr(op)));break;
 case 0xa6:case 0xae:case 0xb6:case 0xbe:x=flags(read(addr(op,y)));break;
 case 0x84:case 0x94:case 0x8c:write(addr(op),y);break;case 0x86:case 0x96:case 0x8e:write(addr(op,y),x);break;
 case 0xc0:cmp(y,next());break;case 0xe0:cmp(x,next());break;
 case 0xc4:case 0xcc:cmp(y,read(addr(op)));break;case 0xe4:case 0xec:cmp(x,read(addr(op)));break;
 case 0x24:case 0x2c:t=read(addr(op));v=!!(t&64);n=t>=128;z=!(t&a);break;
 default:
   if((op&3)!==2)throw Error('opcode '+op.toString(16)+' at '+at.toString(16));
   p=(op&31)===10?-1:addr(op);t=p<0?a:read(p);b=c;
   if(fn===6)t--;else if(fn===7)t++;else if(fn<2){c=t>>7;t=t*2+(fn?b:0)}else{c=t&1;t=(t>>1)+(fn===3?128*b:0)}
   if(p<0)a=flags(t);else write(p,flags(t));break;
 }
}
assert(done&&bank===5&&!pending,test.args+' '+pc.toString(16));assert.equal(step,test.stop,test.args);assert.equal(!!m[sym('errorlevel')],test.fail,test.args);
if(test.occupied)assert.equal(output.trim(),'IEC bus ID '+test.occupied+' already assigned.');
if(test.fail && !test.occupied && test.args==='/B:ON')assert.equal(output.trim(),'Drive setting not applied');
if(test.args==='/A')assert.equal(output.trim(),'Drive A: 1541, IEC bus ID 8');
if(test.args==='/B')assert.equal(output.trim(),'Drive B: 1571, IEC bus ID 9 (disabled)');
if(test.args==='/S')assert.equal(output.trim(),'SoftIEC enabled (UCI only).');
if(test.args==='/J'&&!test.fail)assert.equal(output.trim(),'Joystick ports: Normal');
if(!test.args)assert.equal(output.trim(),[
 'Drive A: 1541, IEC bus ID 8','Drive B: 1571, IEC bus ID 9 (disabled)',
 'Turbo disabled, 1 MHz','SoftIEC enabled on bus 11.',
 'Joystick ports: Normal'].join('\n'));
if(test.args==='/T')assert.match(output.trim(),/^Turbo (enabled, 8|software-controlled, 20) MHz$/);
if(!test.fail && test.args && !['/T','/B','/J','/A','/S'].includes(test.args))assert.equal(output,'');
}
console.log('PASS linked UCTRL',cases.length,step);
