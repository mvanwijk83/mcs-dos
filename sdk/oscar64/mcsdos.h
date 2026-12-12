#ifndef MCSDOS_H
#define MCSDOS_H

/* Native API 1.0. Versions are major << 8 | minor. */
unsigned int mcs_getversion(void);
unsigned int mcs_getapi(void);
unsigned int mcs_getmem(void); /* exclusive limit */
unsigned char mcs_getcmdline(char *buffer); /* supply 128 bytes */
unsigned char mcs_write(const char *text); /* NUL-terminated PETSCII */
void mcs_exit(unsigned char status);

#pragma compile("mcsdos.c")
#endif
