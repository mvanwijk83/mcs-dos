/* Draw the two protected rows only at a new interactive prompt.
 * Direct screen access is independent of the DOS console viewport. */
#include <resident.h>

unsigned char resident(void)
{
    unsigned char *screen=(unsigned char *)((unsigned int)*(volatile unsigned char *)0x288 << 8);
    unsigned char *color=(unsigned char *)0xd800;
    unsigned char i;
    for (i=0;i<40;++i) {
        screen[i]=screen[960+i]=64;
        color[i]=7;
        color[960+i]=3;
    }
    return 0;
}
