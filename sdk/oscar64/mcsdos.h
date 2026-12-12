#ifndef MCSDOS_H
#define MCSDOS_H

/* Native API 1.0. Versions are major << 8 | minor. */
unsigned int mcs_getversion(void);
unsigned int mcs_getapi(void);
unsigned int mcs_getmem(void); /* exclusive limit */
unsigned char mcs_getcmdline(char *buffer); /* supply 128 bytes */
/* argc includes the invoked program at index zero. Capacities include NUL.
 * String queries return 0 on success, 1 for bounds, 2 for missing entries. */
unsigned char mcs_getargc(void);
unsigned char mcs_getarg(unsigned char index, char *buffer, unsigned char capacity);
unsigned char mcs_getenv(const char *name, char *buffer, unsigned char capacity);
unsigned char mcs_getdrive(void);
unsigned char mcs_getcwd(char *buffer, unsigned char capacity); /* 129 bytes */
unsigned char mcs_abortcheck(void);
unsigned char mcs_write(const char *text); /* NUL-terminated PETSCII */
unsigned char mcs_putchar(unsigned char c);
unsigned char mcs_writebuf(const char *text, unsigned int count);
unsigned char mcs_newline(void);
unsigned char mcs_conwrite(const char *text);
unsigned char mcs_isredirected(void);
void mcs_exit(unsigned char status);

#pragma compile("mcsdos.c")
#endif
