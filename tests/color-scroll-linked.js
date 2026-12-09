// Execute the linked color-RAM loop with nonuniform rows and boundary guards.
const assert=require('assert/strict');
module.exports=(prg,map)=>{
    const start=map.match(/^([\da-f]+) - [\da-f]+ : cs_colorscroll,/m);
    assert(start,'linked color scroll exists');
    const ram=new Uint8Array(65536);ram.set(prg.subarray(2),prg.readUInt16LE());
    for(let i=0xd7ff;i<=0xdc00;++i)ram[i]=(i*73+(i>>8)*19)&255;
    const expected=ram.slice(0xd7ff,0xdc01);expected.copyWithin(1,41,1001);
    let pc=parseInt(start[1],16),x=0,a=0,z=false,done=false,writes=0,reads=0;
    const byte=()=>ram[pc++],word=()=>byte()|byte()<<8;
    for(let n=0;n<8000&&!done;++n){
        switch(byte()){
        case 0xa2:x=byte();z=x===0;break;
        case 0xbd:{const at=word()+x;assert(at>=0xd828&&at<=0xdbe7);a=ram[at];++reads;break;}
        case 0x9d:{const at=word()+x;assert(at>=0xd800&&at<=0xdbbf);ram[at]=a;++writes;break;}
        case 0xe8:x=(x+1)&255;z=x===0;break;
        case 0xe0:z=x===byte();break;
        case 0xd0:{const offset=byte()<<24>>24;if(!z)pc+=offset;break;}
        case 0x60:done=true;break;
        default:assert.fail('unexpected color-scroll instruction');
        }
    }
    assert(done);assert.equal(reads,960);assert.equal(writes,960);
    assert.deepEqual(ram.slice(0xd7ff,0xdc01),expected,'exact forward scroll with bottom row and surrounding RAM preserved');
    console.log('PASS linked color-RAM scroll, overlapping rows, exact bounds and bottom-row guards');
};
