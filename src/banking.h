#ifndef MCS_BANKING_H
#define MCS_BANKING_H

#define BANK_EDIT 5
#define BANK_FILEUTIL 6
#define BANK_FILEMGMT 7
#define BANK_DISK 8
#define BANK_BOOT 9
#define BANK_STORAGE 12
#define BANK_NAV 13
#define BANK_TRANSFER 14
#define BANK_VOLUME 15
#define BANK_HOST 16
#define BANK_HOSTDIR 17
#define BANK_MOUNT 18
#define BANK_ULTDIR 19
#define BANK_SOFTIEC 20
#define BANK_NATIVEDIR 21
#define BANK_FATDIR 22
#define BANK_CLOCK 23
#define BANK_LOCALE 24
#define BANK_TIMESTAMP 25
#define BANK_BATCH 26
#define BANK_EXPAND 27
#define BANK_CALL 28
#define BANK_OVERWRITE 29
#define BANK_EDITOR 30
#define BANK_SESSION 31
#define BANK_MEMORY 32
#define BANK_SERVICES 33
#define BANK_NONE 255
/* Shared with the low-RAM filesystem bridge. Hardware bank registers cannot
 * be read back. This byte describes the caller's mapping, even during I/O. */
#define BANK_CURRENT (*(volatile unsigned char *)0x07f5)

unsigned char bank_enter(unsigned char bank);
void bank_leave(unsigned char bank);
/* Assembly entry only. A holds the bank number. Preserves X, Y, ZP and IRQ state. */
void bank_map(void);

#define BANK_FILES 34
#define BANK_MUTATE 35
#define BANK_ULTIMATE 36
#define BANK_UCTRL 37
#define BANK_RELOCATE 38
#endif
