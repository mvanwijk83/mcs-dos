#include <mcsdos.h>
typedef unsigned char Byte;
typedef unsigned int Word;
enum { TEXT, ACCENT, BLINK, OPTIONS, UNCHANGED=255 };
typedef struct ClockSeed {
    DosDateTime time;
    DosCountry country;
    Byte option[OPTIONS];
    Word elapsedHours;
    Byte minutes, seconds;
} ClockSeed;
/* One table for both callers. Match the first letter to select a
 * keyword, then verify every character, folding PETSCII letter case. */
static Byte option(const char *p, Byte *values)
{
    static const char names[]="text:accent:blink:quit";
    Byte i,j=0,n;
    if (*p++!='/') return DOSBADARGS;
    if (*p=='?' && !p[1]) return DOSPASSTHROUGH;
    n=(Byte)*p & 127;
    if (n=='q' && !p[1]) return DOSTERMINATE;
    for (i=0;n!=names[j];++i) {
        if (i==OPTIONS) return DOSBADARGS;
        while (names[j++]!=':') {}
    }
    while (names[j] && names[j]!=':') {
        if (((Byte)*p++ & 127)!=names[j++]) return DOSBADARGS;
    }
    if (i==OPTIONS) return *p ? DOSBADARGS : DOSTERMINATE;
    if (values[i]!=UNCHANGED || *p++!=':' || *p<'0' || *p>'9') return DOSBADARGS;
    n=*p++-'0';
    if (*p) {
        if (i==BLINK || n!=1 || *p<'0' || *p>'5' || p[1]) return DOSBADARGS;
        n=10+*p-'0';
    }
    if (i==BLINK && n>1) return DOSBADARGS;
    values[i]=n;
    return DOSHANDLED;
}

typedef char ClockSeedSize[sizeof(ClockSeed)==27 ? 1 : -1];
