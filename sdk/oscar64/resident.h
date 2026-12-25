#ifndef DOS_RESIDENT_H
#define DOS_RESIDENT_H
/* A writable pointer slot. List its symbol in the TSR builder's pointers
 * option and pass the generated offsets to doskeepmove. */
#define DOSPERSIST(type) __export type *
/* Only DOSFILEIO may call dosgetenv, dosgetcountry, dosgetdatetime, dosgetbootdatetime
 * and the DOS file subset in mcsdos.h.
 * For DOSKEY return a key or zero. */
#define DOSINIT 1
#define DOSPROMPT 2
#define DOSTIMER 4
#define DOSIDLE 8
#define DOSKEY 16
#define DOSMESSAGE 32
#define DOSFILEIO 64
#define DOSREQUESTIO 64
#define DOSINVOKE 128
#define DOSHANDLED 0
#define DOSBADARGS 253
#define DOSTERMINATE 254
#define DOSPASSTHROUGH 255
extern unsigned char dosevent, dosid, doscommand;
#define dosmsgptr (*(unsigned char **)0xc39c)
#define dosmsglen (*(unsigned char *)0xc39e)
/* DOSINVOKE only. Borrowed PETSCII tokens including the command at [0]. */
#define dosinvargc dosmsglen
#define dosinvargv ((const char * const *)dosmsgptr)
/* DOSKEY only. Set doskeyio to DOSREQUESTIO when consuming a shortcut. */
#define doskeyio (*(unsigned char *)0xc39c)
#define doskeyscan (*(unsigned char *)0xc39d)
#define doskeyflags (*(unsigned char *)0xc39e)
#define DOSKEYEMPTY 128
unsigned char resident(void);
#endif
