// Run the actual low-RAM bridge against banked ROM, including cache-end guards.
const assert = require('assert/strict');
module.exports = bridge => {
    for (const page of [0x80,0x9f,0xa0,0xbf]) for (const bank of [10,56,63]) for (const bulk of [false,true])
    for (const offset of bulk?[0,64,128,192]:[241]) {
        const ram=new Uint8Array(65536);ram.fill(0xa5);ram.set(bridge,0x880);
        ram[0x7f0]=bank;ram[0x7f1]=offset;ram[0x7f2]=page;
        ram[0xfb]=0x12;ram[0xfc]=0x34;
        // A simulated JSR return to $1000, beneath the bridge's two saved bytes.
        ram[0x1fe]=0xff;ram[0x1ff]=0x0f;
        let pc=bulk?0x88f:0x883,sp=0xfd,a=0,x=0,y=0,z=false,selected=4;
        const pattern=(address,b=bank)=>(address*73+(address>>8)*19+b*31)&255;
        const read=p=>p>=0x8000&&p<0xc000?pattern(p,selected):ram[p];
        const write=(p,v)=>{if(p===0xde00)selected=v;else ram[p]=v;};
        const byte=()=>ram[pc++], word=()=>byte()|byte()<<8;
        const set=v=>{z=(v&255)===0;return v&255;};
        const push=v=>{ram[0x100+sp]=v;sp=(sp-1)&255;};
        const pop=()=>{sp=(sp+1)&255;return ram[0x100+sp];};
        for(let steps=0;pc!==0x1000&&steps<5000;++steps) {
            const op=byte();
            switch(op) {
            case 0x4c:pc=word();break;
            case 0xa2:x=set(byte());break;
            case 0xa0:y=set(byte());break;
            case 0xa9:a=set(byte());break;
            case 0xad:a=set(read(word()));break;
            case 0xa5:a=set(read(byte()));break;
            case 0x8d:write(word(),a);break;
            case 0x85:write(byte(),a);break;
            case 0x48:push(a);break;
            case 0x68:a=set(pop());break;
            case 0xe0:z=x===byte();break;
            case 0xc0:z=y===byte();break;
            case 0xb1:{const p=byte();a=set(read((ram[p]|ram[(p+1)&255]<<8)+y));break;}
            case 0x99:write(word()+y,a);break;
            case 0xc8:y=set(y+1);break;
            case 0xd0:case 0xf0:{const offset=byte()<<24>>24;if(op===0xd0?!z:z)pc+=offset;break;}
            case 0x60:pc=(pop()|pop()<<8)+1;break;
            default:assert.fail('Unexpected flash bridge opcode $'+op.toString(16));
            }
        }
        assert.equal(pc,0x1000,'bridge must return');
        assert.equal(selected,4,'filesystem ROM restored');
        assert.equal(sp,0xff,'all saved pointer bytes popped');
        assert.equal(ram[0xfb],0x12);assert.equal(ram[0xfc],0x34);
        assert.equal(ram[0xc6bf],0xa5);assert.equal(ram[0xc700],0xa5);
        assert(ram.subarray(0x400,0x700).every(b=>b===0xa5),'live EasyAPI code untouched');
        if(bulk) assert.deepEqual([...ram.subarray(0xc6c0,0xc700)],Array.from({length:64},(_,i)=>pattern(page*256+offset+i)));
        else {assert.equal(ram[0x7f3],pattern(page*256+offset));assert(ram.subarray(0xc6c0,0xc700).every(b=>b===0xa5));}
    }
    console.log('PASS linked byte/block bridge, ROML/ROMH bounds, EasyAPI/cache guards, bank and pointer restoration');
};
