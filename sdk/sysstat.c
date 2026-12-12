/* A shell-aware utility. No KERNAL calls or assumptions about screen RAM. */
#include <mcsdos.h>
#include <stdlib.h>
#include <ctype.h>

static char text[129], number[8];

static void decimal(unsigned int n)
{
    utoa(n, number, 10);
    mcs_write(number);
}

static void version(unsigned int v)
{
    decimal(v >> 8);
    mcs_write(".");
    decimal(v & 255);
}

int main(void)
{
    unsigned char count = mcs_getargc();
    if (count > 1) {
        if (mcs_getarg(1, text, sizeof(text))) return 1;
        unsigned char option = text[0] == '/' && text[1] && !text[2] ? toupper(text[1]) : 0;
        if (count == 3 && option == 'E') {
            if (mcs_getarg(2, text, sizeof(text))) return 1;
            if (mcs_getenv(text, text, sizeof(text))) {
                mcs_write("Variable not found\n");
                return 2;
            }
            mcs_write(text);
            mcs_write("\n");
            return 0;
        }
        if (option != 'V') {
            mcs_write("SYSSTAT.COM [/V ... | /E name]\n");
            return 1;
        }
    }
    mcs_write("MCS-DOS ");
    version(mcs_getversion());
    mcs_write("  API ");
    version(mcs_getapi());
    mcs_write("\nLogical drive: ");
    decimal(mcs_getdrive());
    mcs_write("\nDirectory: ");
    if (mcs_getcwd(text, sizeof(text))) return 1;
    mcs_write(text);
    mcs_write("\nAllocation: ");
    decimal(mcs_getmem() - 0x8000);
    mcs_write(" bytes\n");
    if (count > 1) {
        for (unsigned char i = 0; i < count; ++i) {
            if (mcs_abortcheck()) return 3;
            if (mcs_getarg(i, text, sizeof(text))) return 1;
            mcs_write("Arg ");
            decimal(i);
            mcs_write("=[");
            mcs_write(text);
            mcs_write("]\n");
        }
    }
    return 0;
}
