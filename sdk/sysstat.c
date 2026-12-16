/* A shell-aware utility. No KERNAL calls or assumptions about screen RAM. */
#include <mcsdos.h>
#include <stdlib.h>
#include <ctype.h>

static char text[129], number[8];

static void decimal(unsigned int n)
{
    utoa(n, number, 10);
    doswrite(number);
}

static void version(unsigned int v)
{
    decimal(v >> 8);
    doswrite(".");
    decimal(v & 255);
}

int main(void)
{
    unsigned char count = dosgetargc();
    if (count > 1) {
        if (dosgetarg(1, text, sizeof(text))) return 1;
        unsigned char option = text[0] == '/' && text[1] && !text[2] ? toupper(text[1]) : 0;
        if (count == 3 && option == 'E') {
            if (dosgetarg(2, text, sizeof(text))) return 1;
            if (dosgetenv(text, text, sizeof(text))) {
                doswrite("Variable not found\n");
                return 2;
            }
            doswrite(text);
            doswrite("\n");
            return 0;
        }
        if (count == 4 && option == 'S') {
            unsigned char r;
            if (dosgetarg(2, text, 9) || dosgetarg(3, text+9, 33)) r = DOSINVALID;
            else r = dossetenv(text, text+9);
            if (r) doswrite(r == DOSFULL ? "Environment full\n" : "Invalid name or value\n");
            else doswrite(text[9] ? "Variable set\n" : "Variable removed\n");
            return r;
        }
        if (option != 'V') {
            doswrite("SYSSTAT /V ... | /E name | /S name value\n");
            return 1;
        }
    }
    doswrite("MCS-DOS ");
    version(dosgetversion());
    doswrite("  API ");
    version(dosgetapi());
    doswrite("\nLogical drive: ");
    decimal(dosgetdrive());
    doswrite("\nDirectory: ");
    if (dosgetcwd(text, sizeof(text))) return 1;
    doswrite(text);
    doswrite("\nAllocation: ");
    decimal(dosgetmem() - 0x8000);
    doswrite(" bytes\n");
    if (count > 1) {
        for (unsigned char i = 0; i < count; ++i) {
            if (dosabortcheck()) return 3;
            if (dosgetarg(i, text, sizeof(text))) return 1;
            doswrite("Arg ");
            decimal(i);
            doswrite("=[");
            doswrite(text);
            doswrite("]\n");
        }
    }
    return 0;
}
