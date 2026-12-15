#ifndef MCSDOS_H
#define MCSDOS_H

/* Native API 1.0. Versions are major << 8 | minor. */
unsigned int dosgetversion(void);
unsigned int dosgetapi(void);
unsigned int dosgetmem(void); /* exclusive limit */
/* Header sizes include the 16-byte header. Extra bytes normally belong
 * to the stack. Only --workspace makes them available to the program. */
#define dosgetimagesize() (*(const unsigned int *)0x800b)
#define dosgetminimum() (*(const unsigned int *)0x800d)
#define dosgetextrasize() (dosgetmem() - 0x8000u - dosgetminimum())
#ifdef DOSWORKSPACE
#define dosgetworkspace() ((unsigned char *)(0x8000u + dosgetminimum()))
#define dosgetworkspacesize() dosgetextrasize()
#endif

typedef struct DosCountry {
    char code[7];
    unsigned char order, thousands, decimal, datesep, timesep, hours;
} DosCountry;
typedef struct DosDateTime {
    unsigned int year;
    unsigned char month, day, hour, minute, second;
} DosDateTime;
unsigned char dosgetcountry(DosCountry *country);
unsigned char dosgetdatetime(DosDateTime *dt); /* 2 unavailable, DOSBUSY during I/O */
unsigned char dosgetcmdline(char *buffer); /* supply 128 bytes */
/* argc includes the invoked program at index zero. Capacities include NUL.
 * String queries return 0 on success, 1 for bounds, 2 for missing entries,
 * DOSBUSY if a device probe would interfere with an open stream. */
unsigned char dosgetargc(void);
unsigned char dosgetarg(unsigned char index, char *buffer, unsigned char capacity);
unsigned char dosgetenv(const char *name, char *buffer, unsigned char capacity);
unsigned char dosgetdrive(void);
unsigned char dosgetcwd(char *buffer, unsigned char capacity); /* 129 bytes */
/* Absolute PETSCII paths include the drive, root and terminator.
 * No disk access. TRUENAME expands SUBST. Source and output may alias. */
#define DOSPATHSIZE 131
unsigned char dosgetprogram(char *buffer, unsigned char capacity);
unsigned char dosresolvepath(const char *path, char *buffer, unsigned char capacity);
unsigned char dostruename(const char *path, char *buffer, unsigned char capacity);
unsigned char dosabortcheck(void);
unsigned char doswrite(const char *text); /* NUL-terminated PETSCII */
unsigned char dosputchar(unsigned char c);
unsigned char doswritebuf(const char *text, unsigned int count);
unsigned char dosnewline(void);
unsigned char dosconwrite(const char *text);
unsigned char dosisredirected(void);
void dosexit(unsigned char status);


#define DOSREAD 0
#define DOSCREATE 1
#define DOSREPLACE 2
#define DOSAPPEND 3
#define DOSAUTO 0
#define DOSSEQ 16
#define DOSPRG 17
#define DOSUSR 18
#define DOSREL 19
#define DOSDIR 20
#define DOSCBM 21
#define DOSREADONLY 1
#define DOSEXACT 2
#define DOSDATED 4
#define DOSDIRECTORY 8
#define DOSSTATLEN 15
#define DOSERRORLEN 5
#define DOSOK 0
#define DOSINVALID 1
#define DOSBADHANDLE 2
#define DOSMISSING 3
#define DOSBADPATH 4
#define DOSEXISTS 5
#define DOSBADTYPE 6
#define DOSDENIED 7
#define DOSBUSY 8
#define DOSUNSUPPORTED 9
#define DOSNODEVICE 10
#define DOSFULL 11
#define DOSREADERR 12
#define DOSWRITEERR 13
#define DOSPUBLISH 14
#define DOSEND 15
#define DOSRANGE 16
#define DOSFINDLEN 21

typedef struct DosFind {
    char name[17];
    unsigned char type, flags;
    unsigned int blocks;
} DosFind;

typedef struct DosStat {
    unsigned char type, flags; /* 0,1 */
    unsigned int blocks;       /* 2 */
    unsigned long bytes;       /* 4, valid with DOSEXACT */
    unsigned int year;         /* 8, valid with DOSDATED */
    unsigned char month, day, hour, minute, second;
} DosStat;
typedef struct DosError {
    unsigned char code, device, status, track, sector;
} DosError;

/* Return a DOS error code, zero for success. Counts include partial I/O. */
unsigned char dosfopen(const char *path, unsigned char mode, unsigned char type, unsigned char *handle);
unsigned char dosfread(unsigned char handle, void *data, unsigned int size, unsigned int *done);
unsigned char dosfwrite(unsigned char handle, const void *data, unsigned int size, unsigned int *done);
unsigned char dosfclose(unsigned char handle);
unsigned char dosfabort(unsigned char handle);
unsigned char dosfstat(const char *path, DosStat *info);
/* Absolute byte positions on readers. One separate search per invocation. */
unsigned char dosftell(unsigned char handle, unsigned long *offset);
unsigned char dosfseek(unsigned char handle, unsigned long offset);
unsigned char dosfindfirst(const char *pattern, DosFind *entry);
unsigned char dosfindnext(DosFind *entry);
unsigned char dosfindclose(void);
unsigned char dosgetfileerror(DosError *info);
unsigned char dosprintfileerror(void);

#pragma compile("mcsdos.c")
#endif
