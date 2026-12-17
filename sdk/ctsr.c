#include <resident.h>
/* Each instance keeps an independent counter and remembers its INIT ID. */
static unsigned char owner, counter;
unsigned char resident(void)
{
    if (dosevent==DOSINIT) {
        owner=dosid;
        counter=0;
        return 0;
    }
    if (dosevent!=DOSMESSAGE || dosid!=owner || dosmsglen!=1) return 255;
    *dosmsgptr=owner;
    counter+=doscommand;
    return counter;
}
