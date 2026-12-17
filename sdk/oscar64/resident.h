#ifndef DOS_RESIDENT_H
#define DOS_RESIDENT_H
/* Leaf callbacks. Do not call DOS. For DOSKEY return a key or zero. */
#define DOSINIT 1
#define DOSPROMPT 2
#define DOSTIMER 4
#define DOSIDLE 8
#define DOSKEY 16
#define DOSMESSAGE 32
extern unsigned char dosevent, dosid, doscommand;
#define dosmsgptr (*(unsigned char **)0xc39c)
#define dosmsglen (*(unsigned char *)0xc39e)
unsigned char resident(void);
#endif
