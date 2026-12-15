/* Phase 8A smoke test. Build with --workspace. */
#include <mcsdos.h>
#include <stdlib.h>
#include <string.h>

static DosCountry country;
static DosDateTime dt;
static char text[136], number[8];

static void decimal(unsigned int n)
{
    utoa(n, number, 10);
    doswrite(number);
}

static unsigned char show(const char *key)
{
    unsigned char r = dosgetenv(key, text, sizeof(text));
    doswrite(key);
    doswrite("=");
    doswrite(r == DOSBUSY ? "(busy)" : r ? "(missing)" : text);
    dosnewline();
    return r;
}

static unsigned char check(void)
{
    unsigned char *p = dosgetworkspace();
    unsigned int n = dosgetworkspacesize(), done;
    unsigned char r, h;
    if (dosgetimagesize() > dosgetminimum() || (unsigned int)p + n != dosgetmem()) return 1;
    if (n) {
        p[0] = 123;
        p[n-1] = 42;
    }
    if (show("ERRORLEVEL") || show("VER") || show("BUILD") ||
        show("BOOTDRIVE") || show("DRIVE") || show("CWD") ||
        show("CD") || show("COUNTRY")) return 2;
    if (dosgetcountry(&country) || strcmp(country.code, text) ||
        country.order > 2 || country.hours > 1) return 3;
    doswrite("Date order: ");
    doswrite(country.order == 2 ? "YMD" : country.order ? "DMY" : "MDY");
    doswrite(country.hours ? "  24h\n" : "  12h\n");
    r = dosgetdatetime(&dt);
    if (!r) {
        doswrite("RTC: ");
        decimal(dt.year); doswrite("-"); decimal(dt.month); doswrite("-"); decimal(dt.day);
        doswrite(" "); decimal(dt.hour); doswrite(":"); decimal(dt.minute);
        doswrite(":"); decimal(dt.second); dosnewline();
    } else if (r == 2 || r == DOSBUSY) doswrite(r == 2 ? "RTC unavailable\n" : "RTC busy\n");
    else return 4;
    show("DATE");
    show("TIME");
    strcpy(text, "ver");
    if (dosgetenv(text, text, 1) != 1 || strcmp(text, "ver")) return 5;
    if (dosgetenv(text, text, sizeof(text)) || !*text) return 6;
    if (dosgetcountry((DosCountry *)(dosgetmem()-12)) != 1 ||
        dosgetdatetime((DosDateTime *)(dosgetmem()-6)) != 1) return 7;
    if (dosgetargc() > 1) {
        if (dosgetarg(1, text, sizeof(text)) || dosfopen(text, DOSREAD, DOSAUTO, &h)) return 8;
        if (dosgetdatetime(&dt) != DOSBUSY ||
            dosgetenv("DATE", text, sizeof(text)) != DOSBUSY ||
            dosgetenv("VER", text, sizeof(text)) ||
            dosfread(h, text, 1, &done) || done != 1 || dosfclose(h)) return 9;
        doswrite("Stream OK\n");
    }
    doswrite("Workspace: "); decimal(n); dosnewline();
    if (n && (p[n-1] != 42 || (n > 1 && p[0] != 123))) return 10;
    return 0;
}

int main(void)
{
    unsigned char result = check();
    if (result) { doswrite("Failed step "); decimal(result); dosnewline(); }
    else doswrite("ENVTEST passed\n");
    return result;
}
