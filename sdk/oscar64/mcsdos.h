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

#ifdef DOSPRELOAD
#define DOSLOADSHORT 0
#define DOSLOADFULL 1
/* Read-only token vector during preload(), including the program name. */
#define dospreargc (*(const unsigned char *)0xc39e)
#define dospreargv (*(const char * const * const *)0xc39c)
/* Only use deferred data from main() after testing dosloaded(). */
#define dosloaded() (dosgetimagesize() > *(const unsigned int *)0x8010)
#define dosdeferred() ((unsigned char *)(0x8000u + *(const unsigned int *)0x8010))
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
unsigned char dosgetbootdatetime(DosDateTime *dt); /* 2 unavailable at boot, no I/O */
unsigned char dosgetcmdline(char *buffer); /* supply 128 bytes */
/* argc includes the invoked program at index zero. Capacities include NUL.
 * String queries return 0 on success, 1 for bounds, 2 for missing entries,
 * DOSBUSY if a device probe would interfere with an open stream. */
unsigned char dosgetargc(void);
unsigned char dosgetarg(unsigned char index, char *buffer, unsigned char capacity);
/* Also available in DOSFILEIO. DATE, TIME and CD needing a device
 * probe return DOSBUSY while a stream is open. Missing name returns 2. */
unsigned char dosgetenv(const char *name, char *buffer, unsigned char capacity);
/* Update the calling shell's environment. Empty string removes a name.
 * Returns DOSOK, DOSINVALID or DOSFULL. No percent expansion. */
unsigned char dossetenv(const char *name, const char *value);
unsigned char dosgetdrive(void);
/* Query the remembered directory on logical drive 0 or 8..30.
 * Model 0 means no identified IEC model. Check flags before using counts. */
#define DOSMODEL_UNKNOWN 0
#define DOSMODEL_1541 1
#define DOSMODEL_1571 2
#define DOSMODEL_1581 3
#define DOSMODEL_1541II 4
#define DOSMODEL_1570 5
#define DOSMODEL_CMDHD 6
#define DOSMODEL_CMDFD 7
#define DOSMODEL_SOFTIEC 8
#define DOSMODEL_SD2IEC 9
#define DOSMODEL_SOFTIECPART 10
#define DOSFS_UNKNOWN 0
#define DOSFS_NATIVE 1
#define DOSFS_1541 2
#define DOSFS_1571 3
#define DOSFS_1581 4
#define DOSFS_HOST 5
#define DOSFS_CART 6
#define DOSFS_ROOT 7
#define DOSVOL_FILES 1
#define DOSVOL_DIRS 2
#define DOSVOL_BLOCKS 4
#define DOSVOL_BYTES 8
#define DOSVOL_ALIAS 16
#define DOSVOL_IMAGE 32
#define DOSFREE_BLOCKS 1
#define DOSFREE_BYTES 2
typedef struct DosDriveInfo {
    unsigned char logical, device, model, filesystem, flags;
} DosDriveInfo;
typedef struct DosDiskFree {
    unsigned char flags;
    unsigned int blocks;
    unsigned long bytes;
} DosDiskFree;
/* Probe 8..upper (0 defaults to 15), include cartridge and known aliases. */
unsigned char dosgetdrives(unsigned char upper, unsigned long *mask);
unsigned char dosgetdriveinfo(unsigned char drive, DosDriveInfo *info);
unsigned char dosgetdiskfree(unsigned char drive, DosDiskFree *space);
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
typedef struct DosViewport {
    unsigned char top, height;
} DosViewport;
void dosgetviewport(DosViewport *view);
unsigned char dossetviewport(unsigned char top, unsigned char height);
unsigned char doscls(void); /* clear console and home the shell cursor */
void dosexit(unsigned char status);


#define DOSREAD 0
#define DOSCREATE 1
#define DOSREPLACE 2
#define DOSAPPEND 3
#define DOSAUTO 0
#define DOSDEL 0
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
#define DOSPAGEKEEP 1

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
/* Filesystem order, including DEL. Flags: 0 or DOSPAGEKEEP (reserves host LFN 6 until another service or exit). Count is valid on success. */
unsigned char dosreaddir(const char *path, unsigned int offset, DosFind *entries,
                        unsigned char capacity, unsigned char flags, unsigned char *count);
unsigned char dosgeterrortext(unsigned char code, char *buffer, unsigned char capacity);
/* Exact names only. Close streams before changing files or directories.
 * A bare new name stays in the source directory. FCOPY preserves type.
 * MKDIR requires a sector count for 1581 media and zero elsewhere. */
unsigned char dosfdelete(const char *path);
unsigned char dosfrename(const char *path, const char *newname);
unsigned char dosmkdir(const char *path, unsigned int sectors);
unsigned char dosrmdir(const char *path);
unsigned char dosfcopy(const char *source, const char *destination, unsigned char mode);
unsigned char dosfsetattr(const char *path, unsigned char readonly);
unsigned char dosfsettime(const char *path, const DosDateTime *time);
unsigned char dosgetfileerror(DosError *info);
unsigned char dosprintfileerror(void);

/* KEEP consumes the installer on success. FIND starts with previous=0. */
typedef struct DosKeep {
    unsigned long signature;
    const unsigned char *image;
    unsigned int length, entry;
    const unsigned char *fixups;
    unsigned int count;
    unsigned char events;
    unsigned char interval; /* 1..255 KERNAL ticks, read only for DOSTIMER */
} DosKeep;
typedef struct DosKeepViewport {
    DosKeep keep;
    DosViewport view;
} DosKeepViewport;
unsigned char doskeepviewport(const DosKeepViewport *request);
/* Opt in to movement between callbacks. Set both view fields to zero
 * for no viewport. Offsets identify writable words in the payload. */
typedef struct DosKeepMove {
    DosKeep keep;
    DosViewport view;
    const unsigned int *pointers;
    unsigned char count, required;
} DosKeepMove;
unsigned char doskeepmove(const DosKeepMove *request);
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
unsigned char doskeep(const DosKeep *request);
unsigned char dosfindtsr(unsigned long signature, unsigned char previous);
unsigned char dosremovetsr(unsigned char id);
unsigned char doscalltsr(unsigned char id, unsigned char command,
                        void *buffer, unsigned char length, unsigned char *reply);

#pragma compile("mcsdos.c")
#endif
