/* Keep outlining local: global -Oo leaks suffix trees in Oscar64 1.32.273. */
#pragma optimize(push)
#pragma optimize(outline)
/* Resident shell state and services. Command banks share these buffers and
 * call back here for output, parsing and I/O while their ROM bank is visible. */
#include "core.h"
#include "ultimate.h"
#include "memory.h"
#include "../build/easyflash/build-number.h"
Entry directory_entries[MAXFILES];
#pragma bss(dir_cache)
unsigned char directory_locks[(MAXFILES + 7) / 8];
#pragma bss(bss)
unsigned int count;
unsigned char cachedev, cachevalid, drive;
#pragma bss(hidden_state)
char working[LOCATIONCOUNT][PATHSIZE];
char cachedir[PATHSIZE];
#pragma bss(bss)
unsigned int freeblocks;
char volume[17], diskid[3];
unsigned char ox, oy, fg = 15, bg = 0, bd = 0, quit, reboot, echoon = 1, batching;
volatile unsigned char skipautoexec;
unsigned char copysuppress;
unsigned int ultimatebase;
/* Optional DIR disk-ID lookup must not turn an otherwise valid listing into errors. */
unsigned char optionalheader;
/* Zero outside COPY/MOVE, one while running, two after a reported error.
 * Probes may distinguish a file from a directory only while no error occurred. */
unsigned char transfer_errors;
unsigned char pagelines, aborted, editprompt;
unsigned int screenbase = 0x0400;
char environment[ENVSIZE];
unsigned int envused;
/* Seven terminated strings, in F1..F7 order, packed into one 256-byte buffer. */
#pragma bss(hidden_state)
char keybindings[KEYBUFSIZE];
#pragma bss(bss)
/* Behavioral settings remain inactive until AUTOEXEC has unwound. */
unsigned char envready;
char line[LINE];
char prompttext[ENVVALUE + 1];
char activecharset[17];
unsigned char driveids;
/* Completed bytes live in the command itself, never as cache indices. */
unsigned char rawline[RAWMAP];
#pragma bss(history_ram)
History history;
#pragma bss(bss)
unsigned char rawparse[(LINE + MAXARGS + 7) / 8];
unsigned char histcount, histnext;
/* Formatting and disk command construction never overlap. */
char fmtbuf[160], statusbuf[64];
unsigned char io[256];
unsigned char eof[16];
unsigned char cmddev[2], cmdslot;
/* Current raw operation's geometry; refreshed from the medium, never cached. */
unsigned char headertrack, labeloff, idoff, disktracks;
char *batch;
/* Commands execute one at a time. DIR, FIND and REL COPY use EDIT's idle
 * workspace; EDIT initializes it before use. Keep batch storage separate:
 * a batch can invoke any of these commands and must survive their return. */
#pragma bss(command_scratch)
char workspace[COMMAND_SCRATCH_SIZE];
/* The native file table has a separate size check in native-state.h.
 * The upper bound and gateway location are enforced by the linker/build. */
#if COMMAND_SCRATCH_SIZE < KEYBUFSIZE || COMMAND_SCRATCH_SIZE < ENVVALUE + 1 || COMMAND_SCRATCH_SIZE < PATHSIZE
#error Command scratch too small for KEY, SET or navigation
#endif
#if COMMAND_SCRATCH_SIZE < 512 + LINE || COMMAND_SCRATCH_SIZE < 2 * MAXFILES
#error Command scratch too small for FIND or directory sort indices
#endif
#if COMMAND_SCRATCH_SIZE < 768 + PATHSIZE || COMMAND_SCRATCH_SIZE < 512 + 447 + 1
#error Preserve recursive directory state and the full SoftIEC path reply
#endif
#if COMMAND_SCRATCH_SIZE < TAPE_DIRECTORY_ADDRESS - 0xc300 + TAPE_DIRECTORY_SIZE
#error TAPECOPY directory exceeds command scratch
#endif
typedef char ScratchStatusFits[832 + sizeof(statusbuf) <= sizeof(workspace) ? 1 : -1];
#pragma bss(bss)
unsigned int batchpos, batchlen;
unsigned char batchstop;
unsigned char errorlevel;
char *args[MAXARGS];
char parsebuf[LINE + MAXARGS];
unsigned char argc;
unsigned char argquoted[MAXARGS];
Path p1;
CommandTarget command_target;
Path outputpath;
unsigned char outputkind, outputfailed, outputused, outputcol, outputmode, outputstarted;
unsigned char default_printer;
unsigned char outputbuf[128];
/* Loader parameters consumed before the shell is overwritten. */
char launchname[17];
unsigned char launchdevice, launchlength, launchabsolute;
unsigned int launchaddress;

unsigned char noseparators;
unsigned char resume_requested;
LocaleFormat locale;
char locale_code[7];
unsigned char dir_dates;
unsigned char clockkind, clockdevice;
DateTime boot_time;

/* Both copies run in low RAM while KERNAL and the editor bank are hidden. */
__noinline void history_recall(char *buf, unsigned char slot)
{
    __asm { php
            sei }
    POKE(1, 0x34);
    strcpy(buf, history.text[slot]);
    memcpy(rawline, history.raw[slot], RAWMAP);
    POKE(1, 0x36);
    __asm { plp }
}

const char *const commands[] = {
    "BEEP",  "CHKDSK", "CLS",    "COPY",   "DEL",   "DIR",      "DISKCOPY", "ECHO",
    "EDIT",  "BASIC",  "FORMAT", "HELP",   "LABEL", "MEM",      "MOVE",     "PAUSE",
    "PRINT", "REM",    "REN",    "RUN",    "TYPE",  "VOL",      "VER",      "SET",
    "REBOOT", "ATTRIB", "FIND", "DISKINIT", "TAPECOPY", "SYSINFO", "KEY", "CD",
    "MD", "RD", "MOUNT", "UNMOUNT", "MAKEDISK", "DATE", "TIME", "NLSFUNC",
    "CHCP", "PROMPT", "MODE", "SUBST", "IF", "FOR", "GOTO", "CHOICE", "EXIT", "CALL", "UNLOAD", "UCTRL", "UPTIME"};

/* A foreground viewport is temporary. Only a successful KEEPVIEWPORT
 * commits the bounds restored on return to the shell. Rows are inclusive
 * internally, so the common newline needs just one comparison. */
unsigned char view_top, view_bottom = 24, view_owner, home_top, home_bottom = 24;

#pragma code(memory_code)
static void blank_rows(unsigned int start, unsigned int size)
{
    if (!size) return;
    memset((void *)(screenbase + start), 32, size);
    memset((void *)(0xd800 + start), fg, size);
}

__noinline void bank_viewport(unsigned char op)
{
    unsigned int start, size;
    if (op == VIEW_RELEASE) {
        /* Erase only the strips that belonged to the departing widget. */
        blank_rows(0, 40U * home_top);
        blank_rows(40U * (home_bottom + 1), 40U * (24 - home_bottom));
        view_owner = home_top = 0;
        home_bottom = 24;
        op = VIEW_RESTORE;
    }
    if (op == VIEW_RESTORE) {
        view_top = home_top;
        view_bottom = home_bottom;
    }
    if (op == VIEW_RESTORE || op == VIEW_FIT) {
        if (oy >= view_top && oy <= view_bottom) return;
        ox = 0;
        if (oy < view_top) {
            oy = view_top;
            gotoxy(0, oy);
            return;
        }
        /* The old prompt was below the new bottom. Make room for it. */
        oy = view_bottom;
        op = VIEW_SCROLL;
    }
    start = 40U * view_top;
    size = 40U * (view_bottom - view_top);
    if (op == VIEW_CLEAR) {
        blank_rows(start, size + 40);
        ox = 0;
        oy = view_top;
    } else {
        if (size == 960) {
            if (screenbase == 0x0400)
                memmove((void *)0x0400, (void *)0x0428, 960);
            else
                charset_scroll();
            charset_colorscroll();
        } else {
            /* Forward row copies never overlap. Reveal RAM under KERNAL
             * for just 40 bytes at a time so IRQs can run between rows. */
            unsigned int p;
            for (p=start; p<start+size; p+=40) {
                ram_read((void *)(screenbase+p), (void *)(screenbase+p+40), 40);
                memcpy((void *)(0xd800+p), (void *)(0xd828+p), 40);
            }
        }
        blank_rows(start + size, 40);
    }
    gotoxy(ox, oy);
}
#pragma code(code)

void clear(void)
{
    if (view_top || view_bottom != 24)
        viewport(VIEW_CLEAR);
    else {
        clrscr();
        ox = oy = 0;
    }
}

void consoleline(void)
{
    ox = 0;
    if (oy < view_bottom)
        gotoxy(0, ++oy);
    else
        viewport(VIEW_SCROLL);
}

/* End a text line on the current standard output. */
void newline(void)
{
    if (redirected) {
        outputbyte(13);
        outputcol = 0;
    } else
        consoleline();
}

/* Screen-only compatibility: external byte 96 remains an ordinary space.
 * PETSCII $5c (the pound key) displays backslash at screen slot 28.
 *
 * Display one file character, treating byte 96 as a space for font compatibility.
 *
 * c: PETSCII character to display. */
void displayc(unsigned char c)
{
    screen_putc(c == 96 ? ' ' : c);
}

/* Render one console character and wrap at 40 columns. */
static void consolec(unsigned char c)
{
    if (c == 10 || c == 13) {
        consoleline();
        return;
    }
    /* File contents may not issue arbitrary PETSCII screen controls. */
    if (c < 32 || (c >= 128 && c < 160))
        c = '.';
    if (wherex() != ox || wherey() != oy)
        gotoxy(ox, oy);
    displayc(c);
    if (++ox == 40)
        consoleline();
}

/* Write a prompt or other text directly to the screen. */
void consoleout(const char *s)
{
    while (*s)
        consolec(*s++);
}

/* Write text to standard output, normalizing newlines for stream destinations. */
void outc(unsigned char c)
{
    if (!redirected)
        consolec(c);
    else if (c == 10 || c == 13)
        newline();
    else {
        outputbyte(c);
        outputcol = 1;
    }
}

/* Write a terminated string through the current output destination.
 *
 * s: Text to write. */
void outs(const char *s)
{
    if (!redirected) {
        consoleout(s);
        return;
    }
    while (*s)
        outc(*s++);
}

/* Write a message and newline to standard output.
 *
 * s: Message text. */
void say(const char *s)
{
    outs(s);
    newline();
}

/* Show an error on screen even while normal output is redirected.
 *
 * s: Error message. */
void error(const char *s)
{
    if (subst_validating) {
        subst_diagnostic(s);
        return;
    }
    if (optionalheader)
        return;
    errorlevel = 1;
    if (transfer_errors) {
        if (!strcmp(s, SYSOUT_PARTITION_NOT_FOUND) || !strcmp(s, SYSOUT_DIRECTORY_NOT_FOUND))
            s = SYSOUT_PATH_NOT_FOUND;
        transfer_errors = 2;
    }
    if (editprompt) {
        editprompt = 0;
        screen_reverse(0);
        clear();
    }
    consoleout(s);
    consoleline();
}

/* Write buffered redirected output; a short write aborts the current command. */
void outputflush(void)
{
    if (outputused && !outputfailed) {
        if (!output_append()) {
            outputfailed = aborted = 1;
            error(SYSOUT_WRITE_FAULT_ERR);
        }
    }
    outputused = 0;
}

/* Discard NUL output or queue a byte for the file or printer stream.
 *
 * c: Byte to append. */
void outputbyte(unsigned char c)
{
    if (outputkind == OUTPUT_NUL || outputfailed)
        return;
    outputbuf[outputused++] = c;
    if (outputused == sizeof(outputbuf))
        outputflush();
}

/* Format a bounded message in the shared scratch buffer and write it.
 *
 * s: Format string supported by the local vsnprintf routine.
 * ...: Values used by the format string. */
void print(const char *s, ...)
{
    va_list ap;
    va_start(ap, s);
    vsnprintf(fmtbuf, sizeof(fmtbuf), s, ap);
    va_end(ap);
    outs(fmtbuf);
}

/* Apply the current foreground, background and border settings to the display. */
void colors(void)
{
    textcolor(fg);
    bgcolor(bg);
    bordercolor(bd);
}

#pragma code(volume_code)
#pragma data(volume_data)

/* Format a byte count with optional thousands separators in static storage.
 * Subtract decimal place values instead of invoking the generic 32-bit divider
 * for every digit. This also avoids the old unoptimized-division workaround.
 *
 * bytes: Unsigned count to format. */
/* Small persistent formatting buffers share the bridge's reserved RAM tail. */
#pragma bss(dir_cache)
__noinline char *bank_decimal(unsigned long bytes)
{
    static char number[14];
    static const unsigned long places[] = {
        1000000000UL, 100000000UL, 10000000UL, 1000000UL, 100000UL,
        10000UL, 1000UL, 100UL, 10UL, 1UL
    };
    unsigned char i, digit, used = 0;
    unsigned long place;
    /* Skip leading groups for the small counts common in directory rows. */
    i = bytes < 10UL ? 9 : bytes < 1000UL ? 7 :
        bytes < 1000000UL ? 4 : bytes < 1000000000UL ? 1 : 0;
    for (; i < 10; ++i) {
        place = places[i];
        digit = 0;
        if (i >= 6) {
            /* Earlier places leave a remainder below 10,000. Starting at
             * place 7/9 also guarantees this bound; use word arithmetic. */
            unsigned int remainder = (unsigned int)bytes;
            unsigned int small = (unsigned int)place;
            while (remainder >= small) {
                remainder -= small;
                ++digit;
            }
            bytes = remainder;
        } else {
            while (bytes >= place) {
                bytes -= place;
                ++digit;
            }
        }
        if (digit || used || i == 9) {
            if (used && !noseparators && locale.thousands && (i == 1 || i == 4 || i == 7))
                number[used++] = locale.thousands;
            number[used++] = '0' + digit;
        }
    }
    number[used] = 0;
    return number;
}
#pragma bss(bss)

#pragma code(code)
#pragma data(data)

/* Format allocated disk space, counting the full 256 bytes of each block.
 *
 * blocks: Number of allocated disk blocks. */
char *allocated(unsigned int blocks)
{
    return decimal((unsigned long)blocks * 256);
}

/* A single-color sprite supplies a true eight-pixel underscore without
 * changing the ROM font or the character under the cursor. Cassette RAM
 * $0340-$037f is no longer needed when the launch trampoline overwrites it.
 *
 * Hide the underscore cursor sprite without disturbing other sprites. */
void caret_hide(void)
{
    POKE(0xd015, PEEK(0xd015) & 254);
}

/* Create the cursor sprite and select its location for the current screen bank. */
#pragma code(editor_code)
__noinline void bank_caret_init(void)
{
    memset((void *)0x0340, 0, 64);
    POKE(0x0340 + 21, 255);
    if (screenbase != 0x0400)
        memcpy((void *)0xe400, (void *)0x0340, 64);
    POKE(screenbase + 1016, screenbase == 0x0400 ? 13 : 144);
    POKE(0xd017, PEEK(0xd017) & 254);
    POKE(0xd01d, PEEK(0xd01d) & 254);
    POKE(0xd01b, PEEK(0xd01b) & 254);
    POKE(0xd01c, PEEK(0xd01c) & 254);
    caret_hide();
}
#pragma code(code)

/* Position and show the underscore cursor in the current text color.
 *
 * x: Zero-based text column.
 * y: Zero-based text row. */
void caret_show(unsigned char x, unsigned char y)
{
    unsigned int sx = 24 + (unsigned int)x * 8;
    POKE(0xd000, sx);
    POKE(0xd001, 50 + y * 8);
    /* Extract the ninth X bit directly (also avoids a cc65 boolean/OR
     * optimization that incorrectly retained sx's low byte). */
    POKE(0xd010, (PEEK(0xd010) & 254) | (unsigned char)(sx >> 8));
    POKE(0xd027, fg);
    POKE(0xd015, PEEK(0xd015) | 1);
}

/* Remember a consumed RUN/STOP until the batch loop can ask after command cleanup. */
#undef getch
int shell_getch(void)
{
    int c = getch();
    if (batching && c == CH_STOP)
        batchstop = 1;
    return c;
}
#define getch() shell_getch()

/* Confirm a batch interruption once; No resumes at the next command. */
void batchcheck(void)
{
    if (!batching || !batchstop)
        return;
    batchstop = 0;
    if (yesno(SYSOUT_TERMINATE_BATCH))
        batching = batchdepth = 0;
    else
        aborted = 0;
    batchstop = 0;
}

/* Poll for RUN/STOP, setting the command abort flag when pressed; return nonzero on abort. */
unsigned char stop(void)
{
    if (kbhit() && getch() == CH_STOP) {
        aborted = 1;
        return 1;
    }
    return 0;
}

/* Ask for confirmation; RUN/STOP counts as No. Return nonzero only for Yes.
 *
 * s: Question to display before the Yes/No suffix. */
unsigned char yesno(const char *s)
{
    unsigned char c;
    if (editprompt)
        editstatus();
    consoleout(s);
    consoleout(SYSOUT_YES_NO_SUFFIX);
    do {
        c = getch();
    } while (toupper(c) != 'Y' && toupper(c) != 'N' && c != CH_STOP);
    if (c == CH_STOP)
        c = 'N';
    consolec(toupper(c));
    if (!editprompt)
        consoleline();
    return toupper(c) == 'Y';
}

/* Pause after a screenful unless PAGE=OFF; return zero if the user aborts. */
unsigned char page(void)
{
    unsigned char c;
    char *setting = !redirected && envready ? envget("PAGE") : (char *)0;
    if (redirected || (setting && !stricmp(setting, "OFF")))
        return !aborted && !stop();
    if (++pagelines + 2 < view_bottom - view_top)
        return !stop();
    outs(SYSOUT_PRESS_ANY_KEY);
    c = getch();
    gotoxy(0, oy);
    screen_clear(40);
    ox = 0;
    pagelines = 0;
    if (c == CH_STOP)
        aborted = 1;
    return !aborted;
}

/* Copy a terminated name in uppercase; source and destination may be the same buffer.
 *
 * s: Original text.
 * d: Destination with room for the text and its terminator. */
void uppername(const char *s, char *d)
{
    while (*s)
        *d++ = toupper(*s++);
    *d = 0;
}

/* Test whether a character must retain its exact original filename byte.
 *
 * map: Packed flags, one bit per character.
 * pos: Character offset; must be within the map. */
unsigned char rawget(const unsigned char *map, unsigned char pos)
{
    return map[pos >> 3] & (1 << (pos & 7));
}

/* Update the exact-byte flag for a character in a packed map.
 *
 * map: Writable packed flags.
 * pos: Character offset; must be within the map.
 * value: Nonzero sets the flag; zero clears it. */
void rawset(unsigned char *map, unsigned char pos, unsigned char value)
{
    unsigned char bit = 1 << (pos & 7);
    if (value)
        map[pos >> 3] |= bit;
    else
        map[pos >> 3] &= ~bit;
}

/* Copy a native filename, converting typed letters while preserving completed raw bytes.
 *
 * s: Terminated source, optionally within parsebuf.
 * d: Destination with room for the name and terminator. */
void filename(const char *s, char *d)
{
    unsigned char c, exact;
    while ((c = *s++) != 0) {
        exact = 0;
        if ((unsigned int)(s - 1) >= (unsigned int)parsebuf &&
            (unsigned int)(s - 1) < (unsigned int)(parsebuf + sizeof(parsebuf)))
            exact = rawget(rawparse, (s - 1) - parsebuf);
        if (!exact && c >= 193 && c <= 218)
            c -= 128;
        *d++ = c;
    }
    *d = 0;
}

/* Packed NAME=value strings; absent entries use shell defaults.
 *
 * Find a packed environment value; return a pointer into environment or null if absent.
 *
 * name: Exact uppercase variable name without an equals sign. */
char *envget(const char *name)
{
    unsigned int p = 0, n = strlen(name);
    while (p < envused) {
        if (!strncmp(environment + p, name, n) && environment[p + n] == '=')
            return environment + p + n + 1;
        p += strlen(environment + p) + 1;
    }
    return 0;
}

/* Return nonzero when MODE DRV selects DOS drive letters. */
unsigned char dosdrives(void)
{
    return driveids;
}

/* Format a device using the current drive naming setting; result uses static storage.
 *
 * dev: Device number (0 for cartridge storage, 8-30 for disks). */
#pragma bss(dir_cache)
const char *drivename(unsigned char dev)
{
    static char text[4];
    if (dosdrives() && dev >= 8 && dev <= 30) {
        text[0] = 'A' + dev - 8;
        text[1] = 0;
    } else
        snprintf(text, sizeof(text), "%u", dev);
    return text;
}
#pragma bss(bss)

/* Expand the configured dollar codes and display the command prompt. */
#pragma code(editor_code)
#pragma data(editor_data)
__noinline void bank_showprompt(void)
{
    const char *s = prompttext;
    unsigned char c;
    while (*s) {
        c = *s++;
        if (c == '$' && *s) {
            switch (toupper(*s)) {
            case 'B':
                c = 0xdd;
                break; /* PETSCII vertical line */
            case 'C':
                c = ':';
                break;
            case 'D':
                if (drive >= 8 && drive <= 30)
                    outc('A' + drive - 8);
                ++s;
                continue;
            case 'G':
                c = '>';
                break;
            case 'H':
                c = 0x5c;
                break; /* Pound-key screen slot 28 */
            case 'N':
                print(SYSOUT_DRIVE_NUMBER, drive);
                ++s;
                continue;
            case 'P':
                outs(drivename(drive));
                outc(':');
                outc(0x5c);
                subst_cwd(drive, io);
                if (subst_find(drive)) uppername(io, io);
                else displaypath(drive, io, io);
                outs(io);
                ++s;
                continue;
            case 'I':
                outs(drivename(drive));
                ++s;
                continue;
            case 'Q':
                c = '=';
                break;
            case 'R':
                c = 13;
                break;
            case 'S':
                c = ' ';
                break;
            case 'V':
                outs(VERSION);
                ++s;
                continue;
            case '$':
                c = '$';
                break;
            default:
                outc(c);
                continue;
            }
            ++s;
        }
        outc(c);
    }
}
#pragma code(code)
#pragma data(data)

/* Closing a 1541 command channel also closes its data channels. Keep two
 * command channels resident so two-drive copying never closes a live file.
 *
 * Reuse or open a drive command channel; return its logical file number, or zero on failure.
 *
 * dev: Device number; cartridge status uses the private service instead. */
unsigned char statuschannel(unsigned char dev)
{
    unsigned char i;
    if (!dev)
        return 13;
    for (i = 0; i < 2; ++i)
        if (cmddev[i] == dev)
            return 14 + i;
    i = cmdslot;
    cmdslot ^= 1;
    if (cmddev[i])
        channel_close(14 + i);
    cmddev[i] = 0;
    if (channel_open(14 + i, dev, 15, "") != 0) {
        channel_close(14 + i);
        return 0;
    }
    cmddev[i] = dev;
    return 14 + i;
}

/* Read the current device error code; return 255 if the disk cannot be reached.
 *
 * dev: Device to query.
 * report: Nonzero displays errors of code 20 or higher. */
unsigned char diskstatus(unsigned char dev, unsigned char report)
{
    int n;
    unsigned char code, lfn = statuschannel(dev);
    if (!dev) {
        code = cart_status();
        if (code >= 20 && report)
            error(SYSOUT_CRT_FILE_OP_FAILED);
        return code;
    }
    if (!lfn) {
        if (report)
            error(SYSOUT_NOT_READY_READING);
        return 255;
    }
    POKE(144, 0);
    n = channel_read(lfn, statusbuf, 63);
    POKE(144, 0);
    if (n <= 0) {
        if (report)
            error(SYSOUT_DRIVE_NOT_READY);
        return 255;
    }
    statusbuf[n] = 0;
    code = atoi(statusbuf);
    if (code >= 20 && report) {
        error(SYSOUT_DISK_ERR);
        error(statusbuf);
    }
    return code;
}

/* KERNAL ST belongs to the current serial operation, not to a file.
 * Preserve EOF per logical file while switching data/status channels.
 *
 * Read a file while tracking EOF separately for each channel; return bytes read or -1 on error.
 *
 * lfn: Open logical file number, within the eof array.
 * buf: Destination buffer.
 * size: Maximum number of bytes to read. */
int readio(unsigned char lfn, void *buf, unsigned int size)
{
    int n;
    unsigned char st;
    /* KERNAL has one status byte for all channels; this array preserves each file EOF independently. */
    if (eof[lfn])
        return 0;
    if (!rawreading && lfn >= 2 && lfn <= 3 && (rawreadmask & (1 << lfn)))
        return raw_reader_read(lfn, buf, size);
    if (!rawreading && outputkind == OUTPUT_FILE && (lfn == 2 || lfn == 3) &&
        !location_select(p1.dev, p1.dir))
        return -1;
    POKE(144, 0);
    n = channel_read(lfn, buf, size);
    st = PEEK(144);
    if (st & 64)
        eof[lfn] = 1;
    if (st & 0xbf)
        return -1;
    return n;
}

/* Send a device command and invalidate cached directory data; return nonzero on success.
 *
 * dev: Target device.
 * s: Terminated Commodore DOS command. */
unsigned char command(unsigned char dev, const char *s)
{
    unsigned char lfn = statuschannel(dev);
    if (!dev) {
        cachevalid = 0;
        if (cart_command(s)) {
            error(SYSOUT_CRT_OP_FAILED);
            return 0;
        }
        return 1;
    }
    if (!lfn) {
        error(SYSOUT_DRIVE_NOT_READY);
        return 0;
    }
    POKE(144, 0);
    if (channel_write(lfn, s, strlen(s)) != (int)strlen(s)) {
        error(SYSOUT_DRIVE_NOT_READY);
        return 0;
    }
    cachevalid = 0;
    return diskstatus(dev, 1) < 20;
}

/* Match a complete filename against * and ? wildcards; return nonzero for a match.
 *
 * p: Wildcard pattern.
 * s: Native filename, compared byte for byte. */
__noinline unsigned char match(const char *p, const char *s)
{
    const char *star = 0, *retry = 0;
    while (*s) {
        if (*p == '*') { star = ++p; retry = s; }
        else if (*p && (*p == '?' || *p == *s)) { ++p; ++s; }
        else if (star) { p = star; s = ++retry; }
        else return 0;
    }
    while (*p == '*') ++p;
    return !*p;
}

/* Return the display label for a Commodore file type.
 *
 * t: CBM_T_* file type. */
const char *typename(unsigned char t)
{
    switch (t) {
    case CBM_T_DEL:
        return SYSOUT_TYPE_DEL;
    case CBM_T_PRG:
        return SYSOUT_TYPE_PRG;
    case CBM_T_SEQ:
        return SYSOUT_TYPE_SEQ;
    case CBM_T_USR:
        return SYSOUT_TYPE_USR;
    case CBM_T_REL:
        return SYSOUT_TYPE_REL;
    case CBM_T_DIR:
        return SYSOUT_TYPE_DIR;
    case CBM_T_CBM:
        return SYSOUT_TYPE_CBM;
    default:
        return SYSOUT_TYPE_UNKNOWN;
    }
}

#pragma code(hostdir_code)
#pragma data(hostdir_data)
/* Shared SID implementation for BEEP and CHOICE's invalid-key warning. */
__noinline void bank_shell_beep(unsigned int ms)
{
    clock_t until;
    POKE(0xd418, 15);
    POKE(0xd400, 220);
    POKE(0xd401, 28);
    POKE(0xd402, 0);
    POKE(0xd403, 8);
    POKE(0xd405, 0);
    POKE(0xd406, 0xf0);
    POKE(0xd404, 0x41);
    until = clock() + ((unsigned long)ms * CLOCKS_PER_SEC + 999) / 1000;
    while (clock() < until)
        if (stop()) break;
    POKE(0xd404, 0);
}


#pragma code(memory_code)
#pragma data(memory_data)
/* Count logical rows, including blank lines and auto-wrapped 40-column
 * module rows. Reserve a line for the command and one for the prompt.
 * Start the summary on a fresh page if it fits there as a unit. */
static unsigned char memory_row(unsigned char group)
{
    unsigned char height = view_bottom - view_top;
    if (redirected) return 1;
    if (group >= height) group = 1;
    if (pagelines && pagelines + group >= height) {
        pagelines = height;
        if (!page()) return 0;
        pagelines = 0;
    }
    ++pagelines;
    return 1;
}

static unsigned char memory_text(const char *s)
{
    while (*s) {
        if (!memory_row(1)) return 0;
        do {
            outc(*s);
        } while (*s++ != '\n' && *s);
    }
    return 1;
}

static unsigned char memory_amount(const char *label, unsigned int bytes)
{
    if (!memory_row(1)) return 0;
    print(SYSOUT_MEM_ROW, label, decimal(bytes));
    return 1;
}

static void memory_address(unsigned int value, char *text)
{
    /* Keep the decrement in the test. Oscar64 can branch on the digit
     * instead of the index when pre-decrementing inside the subscript. */
    unsigned char i = 5;
    text[4] = 0;
    while (--i) {
        text[i - 1] = "0123456789ABCDEF"[value & 15];
        value >>= 4;
    }
}

static unsigned char memory_listing(void)
{
    MemoryBlock *block;
    unsigned int address;
    unsigned char listed = 0;
    char name[17], area[10], id[4];
    if (!memory_text(SYSOUT_MEM_MODULES) || !memory_row(1)) return 0;
    outs(SYSOUT_MEM_COLUMNS);
    if (redirected || ox) newline();
    if (!memory_row(1)) return 0;
    outs(SYSOUT_MEM_RULE);
    if (redirected || ox) newline();
    for (block = memory_blocks; block; block = block->next) {
        if (!memory_row(1)) return 0;
        listed = 1;
        address = memory_start(block);
        if (block->kind == MEMORY_BATCH || block->kind == MEMORY_NATIVE || block->kind == MEMORY_RESIDENT)
            uppername(block->name, name);
        else
            strcpy(name, block->name);
        memory_address(address, area);
        area[4] = '-';
        memory_address(address + block->size - 1, area + 5);
        id[0] = 0;
        if (block->kind == MEMORY_RESIDENT)
            strcpy(id, decimal(block->state));
        print(SYSOUT_MEM_MODULE, id, name, area, decimal(block->size),
            block->kind == MEMORY_RESIDENT ? SYSOUT_MEM_RES : block->kind == MEMORY_CONTEXT ? "" :
            block == batch_image || block->state == MEMORY_RUN ? SYSOUT_MEM_RUN : SYSOUT_MEM_WAIT);
        if (redirected || ox) newline();
    }
    if (!listed && !memory_text(SYSOUT_MEM_NONE)) return 0;
    return memory_text("\n");
}

__noinline void bank_memcmd(void)
{
    unsigned int end = (unsigned int)&BSSEnd, available;
    /* Fixed DOS reservations: driver/loader, scratch and stacks, screen,
     * caret and raw scratch, then font buffers and history under KERNAL. */
    unsigned int dos = (0x0a00U - 0x0400U) + (0xd000U - 0xc000U) +
        (0xe540U - 0xe000U) + (0xf800U - 0xe800U) + sizeof(History);
    /* Low system RAM, I/O and remaining RAM under KERNAL. */
    unsigned int system = 0x0400U + 0x1000U + (0xe800U - 0xe540U) +
        (0x0800U - sizeof(History));
    if (argc > 2 || (argc == 2 && stricmp(args[1], "/C"))) {
        error(SYSOUT_INVALID_PARAM);
        return;
    }
    pagelines = 0;
    if (argc == 2 && !memory_listing()) return;
    if (!memory_row(17)) return;
    outs(SYSOUT_MEM_SUMMARY);
    if (!memory_text("\n")) return;
    /* Hidden DOS state is already covered by this entire address window. */
    if (!memory_amount(SYSOUT_MEM_SHELL, end - 0x0a00U) ||
        !memory_amount(SYSOUT_MEM_DOS, dos) ||
        !memory_amount(SYSOUT_MEM_ROM_WINDOW, 0x2000U) ||
        !memory_amount(SYSOUT_MEM_SYSTEM, system) ||
        !memory_amount(SYSOUT_MEM_SPACE, WORKSPACE_SIZE) ||
        !memory_amount(SYSOUT_MEM_UNUSED, WORKSPACE_START - end) ||
        !memory_text(SYSOUT_MEM_SEPARATOR) || !memory_row(1)) return;
    print(SYSOUT_MEM_LAST, SYSOUT_MEM_TOTAL, decimal(65536UL));
    available = memory_free();
    if (!memory_text(SYSOUT_MEM_USER) ||
        !memory_amount(SYSOUT_MEM_USER_TOTAL, WORKSPACE_SIZE) ||
        !memory_amount(SYSOUT_MEM_ALLOCATED, WORKSPACE_SIZE - available) ||
        !memory_amount(SYSOUT_MEM_FREE, available) || !memory_row(1)) return;
    print(SYSOUT_MEM_LAST, SYSOUT_MEM_PROGRAM, decimal(memory_program_capacity()));
}

#pragma code(hostdir_code)
#pragma data(hostdir_data)
/* Validate and dispatch one command using the shared argument and path workspaces.
 *
 * s: Writable command text, including any switches. */
__noinline void bank_executecommand(char *s)
{
    char *tail, *end;
    unsigned char i, c;
    unsigned long ms;
    int id;
    aborted = 0;
    copysuppress = 0;
    noseparators = 0;
    dir_dates = 0;
    while (*s == ' ')
        ++s;
    if (*s == '@')
        ++s;
    if (!*s)
        return;
    if (!stricmp(s, "ECHO.")) {
        newline();
        return;
    }
    /* Commands with literal text bypass tokenization. */
    tail = strchr(s, ' ');
    if (tail) {
        c = *tail;
        *tail = 0;
        id = commandid(s);
        *tail = c;
        if (id == 7 || id == 17 || id == 23 || id == 15 || id == 30 || id == 37 ||
            id == 38 || id == 41 || id == 47) {
            ++tail;
            if (!strcmp(tail, "/?")) {
                help(id);
                return;
            }
            if (id == 47) { choicecmd(tail); return; }
            if (id == 41) {
                settingscmd(41, tail);
                return;
            }
            if (id == 37 || id == 38) {
                clockcmd(id == 38, tail);
                return;
            }
            if (id == 30) {
                keycmd(tail);
                return;
            }
            if (id == 15) {
                while (*tail == ' ')
                    ++tail;
                consoleout(*tail ? tail : SYSOUT_PRESS_ANY_KEY);
                getch();
                consoleline();
                return;
            }
            if (id == 23) {
                setcmd(tail);
                return;
            }
            if (id == 17)
                return;
            if (!stricmp(tail, "OFF"))
                echoon = 0;
            else if (!stricmp(tail, "ON"))
                echoon = 1;
            else {
                end = tail + strlen(tail);
                if (end > tail && end[-1] == ';') {
                    end[-1] = 0;
                    if (end - tail > 1 && end[-2] == ';')
                        say(tail);
                    else
                        outs(tail);
                } else
                    say(tail);
            }
            return;
        }
    }
    if (!tokenize(s)) {
        error(SYSOUT_SYNTAX_ERR);
        return;
    }
    if (!argc)
        return;
    if (argc == 1 && strchr(args[0], ':') == args[0] + strlen(args[0]) - 1) {
        if (!path(args[0], &p1))
            return;
        if (!p1.name[0]) {
            drive = p1.logical;
            cachevalid = 0;
            return;
        }
    }
    id = commandid(args[0]);
    if (id < 0) {
        runcmd(1, s);
        return;
    }
    for (i = 1; i < argc; ++i)
        if (!argquoted[i] && !strcmp(args[i], "/?")) {
            help(id);
            return;
        }
    /* Idle images must not hide edits or media changes. */
    if (id == 1 || id == 3 || id == 4 || id == 6 || id == 8 || id == 10 || id == 12 || id == 14 ||
        id == 18 || id == 25 || id == 27 || id == 28 || (id >= 32 && id <= 36))
        batch_cache_clear();
    switch (id) {
    case 49:
        callcmd();
        break;
    case 47:
        args[0][0] = 0;
        choicecmd(args[0]);
        break;
    case 44:
    case 45:
    case 46:
    case 48:
        error(SYSOUT_SYNTAX_ERR);
        break;
    case 43:
        substcmd();
        break;
    case 40:
    case 41:
    case 42:
        if (argc == 1) args[0][0] = 0;
        settingscmd(id, argc > 1 ? args[1] : args[0]);
        break;
    case 37:
    case 38:
        args[0][0] = 0;
        clockcmd(id == 38, args[0]);
        break;
    case 39:
        nlscmd();
        break;
    case 31:
    case 32:
    case 33:
        navcmd(id - 31);
        break;
    case 34:
    case 35:
        mountcmd(id - 34);
        break;
    case 36:
        makediskcmd();
        break;
    case 30:
        args[0][0] = 0;
        keycmd(args[0]);
        break;
    case 0:
        ms = argc > 1 ? strtoul(args[1], &end, 10) : 200;
        if (argc > 2 || (argc > 1 && (!args[1][0] || *end)) || ms > 60000UL) {
            error(SYSOUT_INVALID_DURATION);
            break;
        }
        bank_shell_beep(ms);
        break;
    case 1:
        volcmd(1);
        break;
    case 2:
        clear();
        break;
    case 3:
        copycmd(0);
        break;
    case 4:
        delcmd();
        break;
    case 5:
        dircmd();
        break;
    case 6:
        diskcopycmd();
        break;
    case 7:
        say(echoon ? SYSOUT_ECHO_IS_ON : SYSOUT_ECHO_IS_OFF);
        break;
    case 8:
        editcmd();
        break;
    case 9:
        if (argc != 1)
            error(SYSOUT_SYNTAX_BASIC);
        else
            quit = 1;
        break;
    case 10:
        formatcmd();
        break;
    case 11:
        if (argc > 1) {
            id = commandid(args[1]);
            if (id < 0) {
                error(SYSOUT_INVALID_CMD);
                break;
            }
        } else
            id = -1;
        help(id);
        break;
    case 12:
        labelcmd();
        break;
    case 52:
        if (argc != 1) error(SYSOUT_INVALID_PARAM);
        else clockcmd(2, args[0]);
        break;
    case 51:
        uctrlcmd();
        break;
    case 50:
    case 13:
        resident_service(id == 13 ? 0 : 1);
        break;
    case 14:
        copycmd(1);
        break;
    case 15:
        consoleout(SYSOUT_PRESS_ANY_KEY);
        getch();
        consoleline();
        break;
    case 16:
        typecmd(1);
        break;
    case 17:
        break;
    case 18:
        renamecmd();
        break;
    case 19:
        runcmd(0, s);
        break;
    case 20:
        typecmd(0);
        break;
    case 21:
        volcmd(0);
        break;
    case 22:
        print(SYSOUT_BANNER, MCS_BUILD_NUMBER);
        break;
    case 23:
        if (argc > 2) {
            error(SYSOUT_INVALID_PARAM);
            break;
        }
        if (argc == 1) args[0][0] = 0;
        setcmd(argc == 2 ? args[1] : args[0]);
        break;
    case 24:
        if (argc != 1) {
            error(SYSOUT_INVALID_PARAM);
            break;
        }
        reboot = 1;
        break;
    case 26:
        findcmd();
        break;
    case 27:
        diskinitcmd();
        break;
    case 28:
        tapecopycmd();
        break;
    case 25:
        attribcmd();
        break;
    case 29:
        if (argc > 2 || (argc == 2 && stricmp(args[1], "/probe14"))) {
            error(SYSOUT_INVALID_PARAM);
            break;
        }
        bootsplash(argc == 2 ? 5 : 4);
        break;
    }
}

#pragma optimize(pop)
