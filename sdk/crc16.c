/* CRC-16/CCITT-FALSE of the expanded PETSCII command tail. */
#include <mcsdos.h>

int main(void)
{
    char text[128], result[] = "CRC16=0000\n";
    unsigned int crc = 0xffff;
    if (mcs_getcmdline(text)) return 1;
    for (const char *p = text; *p; ++p) {
        crc ^= (unsigned int)(unsigned char)*p << 8;
        for (unsigned char bit = 0; bit < 8; ++bit)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
    }
    for (unsigned char i = 10; i > 6;) {
        result[--i] = "0123456789ABCDEF"[crc & 15];
        crc >>= 4;
    }
    return mcs_write(result);
}
