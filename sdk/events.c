/* Count interactive events and illustrate key replacement and consumption.
 * No screen writes, KERNAL calls or DOS requests inside the resident. */
#include <resident.h>

static unsigned int prompts, timers, idle, keys, files;

unsigned char resident(void)
{
    switch (dosevent) {
    case DOSPROMPT: ++prompts; return DOSREQUESTIO;
    case DOSTIMER: ++timers; return DOSREQUESTIO;
    case DOSFILEIO: ++files; break;
    case DOSIDLE: ++idle; break;
    case DOSKEY:
        ++keys;
        if (doscommand=='!') return '?';
        if (doscommand=='#') return 0;
        return doscommand;
    case DOSMESSAGE:
        if (dosmsglen!=8 && dosmsglen!=10) return 1;
        ((unsigned int *)dosmsgptr)[0]=prompts;
        ((unsigned int *)dosmsgptr)[1]=timers;
        ((unsigned int *)dosmsgptr)[2]=idle;
        ((unsigned int *)dosmsgptr)[3]=keys;
        if (dosmsglen==10) ((unsigned int *)dosmsgptr)[4]=files;
        break;
    }
    return 0;
}
