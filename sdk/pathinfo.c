/* PATHINFO [path] compares the program location with the caller's path. */
#include <mcsdos.h>

static char text[DOSPATHSIZE];

static void show(const char *label)
{
    doswrite(label);
    doswrite(text);
    dosnewline();
}

int main(void)
{
    unsigned char count = dosgetargc(), status;
    if (count > 2) {
        doswrite("Usage: PATHINFO [path]\n");
        return 1;
    }
    status = dosgetprogram(text, sizeof(text));
    if (status) return status;
    show("Program: ");
    status = dosgetcwd(text, sizeof(text));
    if (status) return status;
    show("CWD: ");
    text[0] = '.';
    text[1] = 0;
    if (count == 2 && dosgetarg(1, text, sizeof(text))) return 1;
    status = dosresolvepath(text, text, sizeof(text));
    if (!status) {
        show("Logical: ");
        status = dostruename(text, text, sizeof(text));
    }
    if (status) doswrite("Invalid path.\n");
    else show("Backing: ");
    return status;
}
