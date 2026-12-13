// Read the actual LHA bytes back from the disk independently of MARC.
// MSB-first LZS tokens reference absolute positions in a sliding window.
const assert=require('assert/strict');
function expand(data,size) {
    let bit=0;
    function take(n) {
        let v=0;
        while (n--) {
            assert(bit<data.length*8);
            v=2*v+((data[bit>>3]>>(7-(bit&7)))&1);
            ++bit;
        }
        return v;
    }
    const result=[];
    while (result.length<size) {
        if (take(1)) result.push(take(8));
        else {
            const distance=((result.length-18-take(11))&2047)+1;
            for (let n=take(4)+2;n;--n)
                result.push(result.at(-distance)??32);
        }
    }
    assert.equal(Math.ceil(bit/8),data.length);
    return Buffer.from(result);
}
function crc(data) {
    let value=0;
    for (const byte of data) {
        value^=byte;
        for(let i=0;i<8;i++) value=(value>>>1)^((value&1)?0xa001:0);
    }
    return value;
}
function verify(data,entries) {
    for (const [name,type,method,bytes] of entries) {
        const h=data.subarray(0,data[0]+2);
        assert.equal(h[0],27+name.length);
        assert.equal(h[1],h.subarray(2).reduce((a,b)=>a+b,0)&255);
        assert.equal(h.toString('latin1',2,7),method);
        assert.equal(h[20],0);
        assert.equal(h[21],name.length);
        assert.equal(h.toString('latin1',22,22+name.length),name);
        assert.deepEqual([...h.subarray(-5)],[0,77,67,83,type]);
        assert.equal(h.readUInt16LE(h.length-7),crc(bytes));
        assert.equal(h.readUInt32LE(11),bytes.length);
        const packed=h.readUInt32LE(7);
        const member=data.subarray(h.length,h.length+packed);
        assert.deepEqual(method==='-lh0-'?member:expand(member,bytes.length),bytes);
        data=data.subarray(h.length+packed);
    }
    assert.deepEqual([...data],[0]);
}
module.exports={verify,crc};
