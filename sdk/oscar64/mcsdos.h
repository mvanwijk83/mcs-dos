#ifndef MCSDOS_H
#define MCSDOS_H

/* Native API 1.0. Versions are major << 8 | minor. */
unsigned int dosgetversion(void);
unsigned int dosgetapi(void);
unsigned int dosgetmem(void); /* exclusive limit */
unsigned char dosgetcmdline(char *buffer); /* supply 128 bytes */
/* argc includes the invoked program at index zero. Capacities include NUL.
 * String queries return 0 on success, 1 for bounds, 2 for missing entries. */
unsigned char dosgetargc(void);
unsigned char dosgetarg(unsigned char index, char *buffer, unsigned char capacity);
unsigned char dosgetenv(const char *name, char *buffer, unsigned char capacity);
unsigned char dosgetdrive(void);
unsigned char dosgetcwd(char *buffer, unsigned char capacity); /* 129 bytes */
unsigned char dosabortcheck(void);
unsigned char doswrite(const char *text); /* NUL-terminated PETSCII */
unsigned char dosputchar(unsigned char c);
unsigned char doswritebuf(const char *text, unsigned int count);
unsigned char dosnewline(void);
unsigned char dosconwrite(const char *text);
unsigned char dosisredirected(void);
void dosexit(unsigned char status);

#pragma compile("mcsdos.c")
#endif
