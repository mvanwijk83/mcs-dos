/* Standard text can go to a file. The coloured heading always stays on CON. */
#include <mcsdos.h>
#include <ctype.h>

#define TEXT_COLOR (*(volatile unsigned char *)0x0286)

int main(void)
{
    char arg[16];
    unsigned char mode = 0;
    if (dosgetargc() > 1 && !dosgetarg(1, arg, sizeof(arg)))
        mode = toupper(arg[0]);
    TEXT_COLOR = 0x03;
    dosconwrite("Console: ");
    TEXT_COLOR = 0x0d;
    dosconwrite(dosisredirected() ? "redirected\n" : "local\n");
    /* A rejected span must not emit a partial line. */
    if (doswritebuf("test", 0xffff) != 1) return 2;
    TEXT_COLOR = 0x07;
    if (doswrite("Standard ") || doswritebuf("output only", 6) ||
        dosputchar('!') || dosnewline()) return 3;
    if (mode == 'L') {
        for (unsigned char i = 0; i < 10; ++i)
            if (doswrite("0123456789abcdef0123456789abcdef\n")) {
                dosconwrite("Write failed\n");
                return 3;
            }
    }
    if (mode == 'E') dosexit(37);
    return 0;
}
