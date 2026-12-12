/* Standard text can go to a file. The coloured heading always stays on CON. */
#include <mcsdos.h>
#include <ctype.h>

#define TEXT_COLOR (*(volatile unsigned char *)0x0286)

int main(void)
{
    char arg[16];
    unsigned char mode = 0;
    if (mcs_getargc() > 1 && !mcs_getarg(1, arg, sizeof(arg)))
        mode = toupper(arg[0]);
    TEXT_COLOR = 0x03;
    mcs_conwrite("Console: ");
    TEXT_COLOR = 0x0d;
    mcs_conwrite(mcs_isredirected() ? "redirected\n" : "local\n");
    /* A rejected span must not emit a partial line. */
    if (mcs_writebuf("test", 0xffff) != 1) return 2;
    TEXT_COLOR = 0x07;
    if (mcs_write("Standard ") || mcs_writebuf("output only", 6) ||
        mcs_putchar('!') || mcs_newline()) return 3;
    if (mode == 'L') {
        for (unsigned char i = 0; i < 10; ++i)
            if (mcs_write("0123456789abcdef0123456789abcdef\n")) {
                mcs_conwrite("Write failed\n");
                return 3;
            }
    }
    if (mode == 'E') mcs_exit(37);
    return 0;
}
