/* CRC-16/CCITT-FALSE of a complete binary stream, including PRG header. */
#include <mcsdos.h>

static char path[128];
static unsigned char data[257];

int main(void)
{
    unsigned char f, err;
    unsigned int n, crc = 0xffff;
    char result[] = "CRC16=0000\n";
    if (dosgetargc()!=2 || dosgetarg(1,path,sizeof(path))) return doswrite("HASH filename\n");
    err = dosfopen(path,DOSREAD,DOSAUTO,&f);
    if (err) { dosprintfileerror(); return err; }
    for (;;) {
        err = dosfread(f,data,sizeof(data),&n);
        if (err) { dosprintfileerror(); return err; }
        if (!n) break;
        for (unsigned int i=0; i<n; ++i) {
            crc ^= (unsigned int)data[i] << 8;
            for (unsigned char bit=0; bit<8; ++bit)
                crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
        }
        if (dosabortcheck()) return 1;
    }
    if (dosfclose(f)) { dosprintfileerror(); return 1; }
    for (unsigned char i=10; i>6;) {
        result[--i] = "0123456789ABCDEF"[crc & 15];
        crc >>= 4;
    }
    return doswrite(result);
}
