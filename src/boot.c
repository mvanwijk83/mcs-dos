/* Startup, settings and hardware reporting. Hardware probes restore registers they borrow. */
#include "core.h"
#pragma code(boot_code)
#pragma data(boot_data)
#include "bootsplash.h"
#include "../build/easyflash/build-number.h"
__noinline void bank_setcmd(const char *s);
__noinline void bank_bootstart(void);
__noinline unsigned char bank_setcharset(const char *value);
__noinline void bank_bootsplash(unsigned char wait);
__noinline void bank_sysinfo(unsigned char probe14);
__noinline const char *bank_kernalname(void);
__noinline unsigned char bank_romtext(unsigned int address, const char *text);
__noinline unsigned char bank_romcode(unsigned int address, const char *code);
__noinline const char *bank_ultimate(void);
__noinline unsigned char bank_victype(void);
__noinline unsigned char bank_vicalias(unsigned char first, unsigned char second);
__noinline unsigned char bank_kawari(void);

unsigned char startupdevice;

/* -psci encodes uppercase literals with bit 7 set. ROM banners use $41-$5A.
 * Only compare the short supplied prefix; never search the ROM.
 *
 * Compare a fixed ROM address with a short banner, accounting for compiler PETSCII literals.
 *
 * address: Address of the first ROM byte.
 * text: Prefix to compare; return nonzero if every byte matches. */
__noinline unsigned char bank_romtext(unsigned int address, const char *text)
{
    while (*text)
        if (PEEK(address++) != ((unsigned char)*text++ & 127))
            return 0;
    return 1;
}

/* Eight exact code bytes, including zeroes and bytes with bit 7 set. */
__noinline unsigned char bank_romcode(unsigned int address, const char *code)
{
    unsigned char i;
    for (i = 0; i < 8; ++i)
        if (PEEK(address + i) != (unsigned char)code[i])
            return 0;
    return 1;
}

/* Fixed ROM fingerprints, not a ROM scan. Code identifies customized banners;
 * only the known standard name/version field earns a version suffix.
 *
 * Return a known replacement KERNAL name, or null when fingerprints do not identify it. */
__noinline const char *bank_kernalname(void)
{
    /* Numeric data avoids -psci translating opcode operand $50 to $D0. */
    static const char jaffycode[] = {0xa3, 0x50, 0x11, 0xad, 0x15, 0xd0, 0xf0, 0x1f};
    /* Jaffy's replacement IRQ entry precedes the broader Jiffy fingerprint.
     * Source: Jani's v1.3 patcher, ROM template at $2000. */
    if (bank_romcode(0xfc00, jaffycode) ||
        bank_romtext(0xe49c, "JAFFYDOS"))
        return bank_romtext(0xe49c, "JAFFYDOS V1.3 ") ? "JaffyDOS 1.3" : "JaffyDOS";
    /* EXOS v3/v4 share the CTRL-key handler; PAL/NTSC loader patches do not
     * change it. Only an intact standard banner supplies the version. */
    if (bank_romcode(0xfc00, "\x20\x06\xfc\xa9\x00\x60\xc9\x0f"))
        return bank_romtext(0xe48d, "EXOS V3 ") ? "EXOS 3"
             : bank_romtext(0xe49b, "EXOS V4.0 ") ? "EXOS 4.0" : "EXOS";
    /* The shared PLUS entry covers the different 35/40-track banner layouts
     * and survives customized startup text. */
    if (bank_romcode(0xfc00, "\xf4\xee\x03\xdd\xa5\xaf\xc9\x08"))
        return bank_romtext(0xe49b, "SPEEDDOS PLUS + ") ? "SpeedDOS PLUS+"
             : bank_romtext(0xe49c, "SPEEDDOS + V1.1 ") ? "SpeedDOS PLUS 1.1"
                                                         : "SpeedDOS PLUS";
    if (bank_romcode(0xfc00, "\x60\x8d\x8b\x07\xa9\x24\x8d\x5e") ||
        bank_romtext(0xe49b, "SPEEDDOS"))
        return "SpeedDOS";
    unsigned char jiffyname = bank_romtext(0xe47c, "JIFFYDOS");
    if (jiffyname || (PEEK(0xfc00) == 0xa3 && PEEK(0xe4ee) == 0x44))
        return jiffyname && bank_romtext(0xe484, " V6.01 ") ? "JiffyDOS 6.01" : "JiffyDOS";
    if ((PEEK(0xfc00) == 0xa2 && PEEK(0xfc01) == 0x02 && PEEK(0xfc02) == 0x20 &&
         PEEK(0xfc03) == 0x13 && PEEK(0xfc04) == 0xee && PEEK(0xfc05) == 0xa5 &&
         PEEK(0xfc06) == 0x90 && PEEK(0xfc07) == 0xd0) ||
        bank_romtext(0xe49b, "DOLPHINDOS"))
        return bank_romtext(0xe49b, "DOLPHINDOS 2.0 ") ? "DolphinDOS 2.0" : "DolphinDOS";
    return 0;
}

/* Official VIC generation detection: try GS (VIC-IV) before A5/96 (VIC-III).
 * In GO64 these are a sprite register and its mirror; after a successful
 * unlock $D100 is a palette register. Restore both and return to C64 I/O.
 * Use one assembly block: this compiler reorders even volatile accesses.
 * https://github.com/MEGA65/mega65-user-guide/blob/master/appendix-viciv-registers.tex */
#pragma optimize(push, 0)
__noinline unsigned char bank_vicalias(unsigned char first, unsigned char second)
{
    unsigned char sprite, palette;
    return __asm {
        lda $d000
        sta sprite
        lda first
        sta $d02f
        lda second
        sta $d02f
        lda $d100
        sta palette
        lda sprite
        eor #$ff
        sta $d100
        lda $d000
        cmp sprite
        beq distinct
        ldy #0
        jmp restore
    distinct:
        ldy #1
    restore:
        lda palette
        sta $d100
        lda #0
        sta $d02f
        sta $d02f
        sty accu
    };
}
#pragma optimize(pop)

/* Kawari's VIC2 overlay signature, version and 16-byte variant field.
 * Borrow only the overlay selector and port A low address. Overlay reads ignore
 * the high address/index. Restore flags, address and the original activation
 * state, including when extensions were already enabled. Never write data/SPI.
 * Keep bus ordering explicit, as for the VIC-III/IV probe above.
 * https://github.com/randyrossi/vicii-kawari/blob/main/disks/util/common/util.c
 * https://github.com/randyrossi/vicii-kawari/blob/main/hdl/registers_ram.vi */
#pragma optimize(push, 0)
__noinline unsigned char bank_kawari(void)
{
    static const unsigned char magic[] = {86, 73, 67, 50};
    unsigned char original, flags, address, found;
    return __asm {
        php
        sei
        lda #0
        sta found
        lda $d03f
        sta original
        bpl enabled
        // Reset a partial/previous activation sequence before VIC2.
        lda #0
        sta $d03f
        ldx #0
    unlock:
        lda magic,x
        sta $d03f
        inx
        cpx #4
        bne unlock
    enabled:
        lda $d03f
        bmi done
        sta flags
        lda $d039
        sta address
        lda #$20
        sta $d03f
        ldx #0
    signature:
        stx $d039
        lda $d03b
        cmp magic,x
        bne restore
        inx
        cpx #4
        bne signature
        lda #$83
        sta $d039
        lda $d03b
        sta io
        lda #$84
        sta $d039
        lda $d03b
        sta io+1
        ldx #0
    variant:
        txa
        ora #$90
        sta $d039
        lda $d03b
        sta io+2,x
        inx
        cpx #16
        bne variant
        inc found
    restore:
        lda address
        sta $d039
        lda original
        and #$80
        ora flags
        sta $d03f
    done:
        plp
        lda found
        sta accu
    };
}
#pragma optimize(pop)

__noinline unsigned char bank_victype(void)
{
    if (bank_vicalias(0x47, 0x53))
        return 4;
    return bank_vicalias(0xa5, 0x96) ? 3 : 2;
}

/* UCI can use IO2 or IO1 when EasyFlash occupies IO2. Verify the read-only ID before
 * pushing a command: ordinary EasyFlash RAM must be restored, not queried.
 * Only our own bounded request is accepted/aborted; leave a busy UCI alone.
 *
 * Query an idle Ultimate interface with a bounded wait; return a recognized cart/board name or null. */
__noinline const char *bank_ultimate(void)
{
    unsigned char n, c, ok, started;
    unsigned int base = 0xdf1c;
    ultimatebase = 0;
    if (PEEK(base + 1) != 0xc9)
        base = 0xde1c;
    /* DATA_ACC can remain set after an earlier reply; it is not a busy flag. */
    if (PEEK(base + 1) != 0xc9 || (PEEK(base) & 0xfd))
        return 0;
    POKE(base + 1, 4);
    if (PEEK(base + 1) != 0xc9) {
        POKE(base + 1, 0xc9);
        return 0;
    }
    POKE(base + 1, 0x28);
    POKE(base + 1, 0);
    POKE(base, 1);
    started = clock();
    while (!(PEEK(base) & 0x20))
        if ((unsigned char)(clock() - started) >= CLOCKS_PER_SEC / 4) {
            POKE(base, 4);
            return 0;
        }
    ok = (PEEK(base) & 0x30) == 0x20;
    for (n = 0; n < 20 && (PEEK(base) & 128); ++n) {
        c = PEEK(base + 2);
        io[n] = c >= 97 && c <= 122 ? c - 32 : c;
    }
    io[n] = 0;
    if (n == 20)
        ok = 0;
    c = n;
    for (n = 0; n < 5; ++n)
        if (!(PEEK(base) & 64) || PEEK(base + 3) != ("00,OK"[n] & 127))
            ok = 0;
    if (PEEK(base) & 64)
        ok = 0;
    POKE(base, ok ? 2 : 4);
    if (!ok)
        return 0;
    ultimatebase = base;
    if (bank_romtext((unsigned int)io, "ULTIMATE 64")) {
        if (c == 11)
            return "Ultimate 64";
        if (c == 17 && bank_romtext((unsigned int)io + 11, " ELITE"))
            return "Ultimate 64 Elite";
        if (c == 14 && bank_romtext((unsigned int)io + 11, "-II"))
            return "Ultimate 64 Elite-II";
    }
    if (c == 12 && bank_romtext((unsigned int)io, "C64 ULTIMATE"))
        return "Commodore 64 Ultimate";
    return 0;
}

/* VIC-IIe keyboard register exists in C64 mode. Restore its scan selection;
 * the VDC status revision identifies DCR without changing VDC registers.
 *
 * Report computer, video timing, KERNAL and attached drive models using bounded hardware probes. */
__noinline void bank_sysinfo(unsigned char probe14)
{
    static const char *const drives[] = {"",
                                         "1541",
                                         "1571",
                                         "1581",
                                         "1541-II",
                                         "1570",
                                         "CMD HD Hard Disk Drive",
                                         "CMD FD Floppy Disk Drive",
                                         "Software IEC Interface",
                                         "SD2IEC Mass Storage Device"};
    unsigned char saved = PEEK(0xd02f), c128, revision = PEEK(0xff80);
    unsigned char dev, model, pal = 0, raster, previous, vic = 2, iskawari = 0;
    const char *kernal, *ultimate = bank_ultimate();
    /* An already active Kawari maps $D02F to a math operand, so identify it
     * before borrowing the C128 keyboard register or trying VIC unlocks. */
    if (!ultimate && !(PEEK(0xd03f) & 128))
        iskawari = bank_kawari();
    c128 = 0;
    if (!iskawari) {
        POKE(0xd02f, 0xf8);
        c128 = PEEK(0xd02f) == 0xf8;
        POKE(0xd02f, saved);
    }
    if (ultimate)
        c128 = 0;
    else if (!c128 && !iskawari) {
        vic = bank_victype();
        if (vic == 2)
            iskawari = bank_kawari();
    }
    /* Observe the high raster region through its wrap. PAL reaches low-byte
     * 32 (line 288), whereas both NTSC variants wrap before that. */
    while (!(PEEK(0xd011) & 128)) {
    }
    previous = PEEK(0xd012);
    while (PEEK(0xd011) & 128) {
        raster = PEEK(0xd012);
        if (raster < previous)
            break;
        if (raster >= 32)
            pal = 1;
        previous = raster;
    }
    if (vic == 4)
        say("MEGA65 personal computer");
    else
        print("Commodore %s %s computer\n",
          c128                         ? ((PEEK(0xd600) & 7) == 2 ? "128DCR" : "128")
          : vic == 3                   ? "65"
          : !ultimate && revision == 0x43 ? "SX-64"
                                       : "64",
          !ultimate && !c128 && vic == 2 && revision == 0x43 ? "portable" : "personal");
    print("%u KB RAM\n", c128 || vic == 3 ? 128 : 64);
    newline();
    if (ultimate)
        print("CPU:      MOS 6510 (FPGA)\nBoard:    %s\n", ultimate);
    else
        say(vic == 4           ? "CPU:      45GS02 (FPGA)"
            : vic == 3         ? "CPU:      CSG 4510"
            : c128             ? "CPU:      MOS 8502"
            : revision == 0x43 ? "CPU:      MOS 6510"
                               : "CPU:      MOS 6510/8500");
    kernal = bank_kernalname();
    if (kernal)
        print("KERNAL:   %s\n", kernal);
    else if (revision == 0 || revision == 3)
        print("KERNAL:   Revision %u\n", revision == 0 ? 2 : 3);
    else if (revision == 0x43)
        say("KERNAL:   SX-64 (ROM ID 67)");
    else if (revision == 0xaa)
        say("KERNAL:   Revision 1");
    else
        print("KERNAL:   ROM ID %u\n", revision);
    print("Video:    VIC-%s (%s)\n",
          iskawari ? "II (Kawari)" : c128 ? "II E" : vic == 4 ? "IV" : vic == 3 ? "III" : "II",
          pal ? "PAL" : "NTSC");
    if (iskawari) {
        print("          Firmware: %u.%u\n", io[0], io[1]);
        for (dev = 2; dev < 18 && io[dev]; ++dev) {
            /* Variant names are PETSCII. Keep the report to printable text. */
            model = io[dev] & 127;
            io[dev] = model >= 32 && model <= 126 ? model : '?';
        }
        io[dev] = 0;
        if (dev > 2)
            print("          Variant: %s\n", io + 2);
    }
    for (dev = 8; dev <= 30; ++dev) {
        if (!drivepresent(dev))
            continue;
        subst_remove(dev);
        /* Xetec printer interfaces on 14 may hang on M-R. Keep this safeguard
         * in automatic enumeration; explicitly targeted disk commands work on 14. */
        model = dev == 14 && !probe14 ? 0 : drivemodel(dev, 0);
        if (model == DRIVE_SOFTIEC_PART) model = DRIVE_SOFTIEC;
        if (model >= sizeof(drives) / sizeof(drives[0])) model = 0;
        if (!model) {
            print("Drive %s: %sUnknown device\n", drivename(dev),
                  dosdrives() || dev < 10 ? " " : "");
            continue;
        }
        print("Drive %s: %s%s%s\n", drivename(dev),
              dosdrives() || dev < 10 ? " " : "", drives[model],
              model < DRIVE_CMD_HD ? " Floppy Disk Drive" : "");
        if (model >= DRIVE_CMD_HD)
            continue;
        say(model == 3   ? "          3.5\" 800K DS/DD"
            : model == 2 ? "          5.25\" 340K DS/DD"
                         : "          5.25\" 170K SS/DD");
    }
}

#pragma code(storage_code)
#pragma data(storage_data)

/* Apply all three colors after validation and recolor the visible screen.
 *
 * s: COLOR value, or an empty string for defaults. Return zero if not applied. */
static unsigned char setcolor(const char *s)
{
    unsigned char values[3], i, n;
    if (!*s)
        s = "15,0,0";
    for (i = 0; i < 3; ++i) {
        while (*s == ' ')
            ++s;
        if (!isdigit(*s))
            goto invalid;
        n = 0;
        do {
            n = n * 10 + *s++ - '0';
            if (n > 15)
                goto invalid;
        } while (isdigit(*s));
        values[i] = n;
        while (*s == ' ')
            ++s;
        if (i < 2) {
            if (*s++ != ',')
                goto invalid;
        } else if (*s)
            goto invalid;
    }
    /* Keep the shell readable; leave every color untouched without reporting an error. */
    if (values[0] == values[1])
        return 0;
    fg = values[0];
    bg = values[1];
    bd = values[2];
    colors();
    memset((void *)0xd800, fg, 1000);
    return 1;
invalid:
    error(SYSOUT_INVALID_COLOR);
    return 0;
}

/* Stage MCPI v1 patches on a fresh copy of the default font. Commit only after
 * validation, so switching fonts never carries over glyphs from the previous font.
 *
 * value: CPI path, or an empty string to restore the ROM font. Return zero on failure. */
#pragma code(storage_code)
#pragma data(storage_data)
__noinline unsigned char bank_setcharset(const char *value)
{
    char name[17];
    unsigned char count, i, j, code, previous = 0;
    unsigned int sum = 0, address;
    if (!*value) {
        charset_prepare();
        charset_commit();
        activecharset[0] = 0;
        return 1;
    }
    if (!path(value, &p1))
        return 0;
    uppername(p1.name, name);
    i = strlen(name);
    if (i < 5 || stricmp(name + i - 4, ".CPI") || strchr(name, '*') || strchr(name, '?')) {
        error(SYSOUT_INVALID_CHARSET_NAME);
        return 0;
    }
    if (!openread(&p1, 2))
        goto failed;
    if (readio(2, io, 6) != 6 || io[0] != 77 || io[1] != 67 || io[2] != 80 || io[3] != 73 ||
        io[4] != 1 || !io[5] || io[5] > 89)
        goto failed;
    charset_prepare();
    count = io[5];
    for (i = 0; i < count; ++i) {
        if (readio(2, io, 9) != 9)
            goto failed;
        code = io[0];
        if ((i && code <= previous) || !(code <= 29 || code == 31 || (code >= 32 && code <= 63) ||
                                         (code >= 65 && code <= 90) || code == 96))
            goto failed;
        previous = code;
        address = 0xf000 + (unsigned int)(code == 96 ? 28 : code) * 8;
        sum += code;
        for (j = 0; j < 8; ++j) {
            sum += io[j + 1];
            POKE(address + j, io[j + 1]);
            POKE(address + 1024 + j, io[j + 1] ^ 255);
        }
    }
    if (readio(2, io, 2) != 2 || sum != ((unsigned int)io[1] * 256 + io[0]) ||
        readio(2, io, 1) != 0)
        goto failed;
    channel_close(2);
    charset_commit();
    strcpy(activecharset, name);
    return 1;
failed:
    channel_close(2);
    uppername(name, name);
    snprintf(fmtbuf, sizeof(fmtbuf), SYSOUT_CANNOT_LOAD, name);
    error(fmtbuf);
    return 0;
}

#pragma code(boot_code)
#pragma data(boot_data)

/* Use the ROM font for the startup artwork.
 *
 * Display the startup logo and manage the temporary screen and NMI state.
 *
 * wait: 1=timed startup, 4=SYSINFO, 5=SYSINFO with device 14 probing. */
__noinline void bank_bootsplash(unsigned char wait)
{
    static const char product[] = SYSOUT_SPLASH_PRODUCT;
    static const char build[] = "Build " MCS_BUILD_NUMBER;
    static const char copyright[] = SYSOUT_COPYRIGHT;
    unsigned char x, y, oldlo, oldhi, remaining = 0, seconds;
    clock_t started;
    /* Reuse the boot bank gate for the shell's SYSINFO command. */
    if (wait >= 4) {
        bank_sysinfo(wait == 5);
        return;
    }
    charset_default();
    bgcolor(COLOR_BLACK);
    bordercolor(COLOR_BLACK);
    textcolor(COLOR_BLUE);
    screen_reverse(0);
    textcursor(0);
    clrscr();
    for (y = 0; y < LOGO_ROWS; ++y) {
        gotoxy((40 - LOGO_WIDTH) / 2, 2 + y);
        for (x = 0; x < LOGO_WIDTH; ++x)
            screen_putc(bootlogo[y][x]);
    }
    textcolor(COLOR_WHITE);
    gotoxy((40 - (sizeof(product) - 1)) / 2, 2 + LOGO_ROWS + 3);
    screen_puts(product);
    textcolor(COLOR_LT_GREY);
    gotoxy((40 - (sizeof(build) - 1)) / 2, 2 + LOGO_ROWS + 4);
    screen_puts(build);
    textcolor(COLOR_WHITE);
    gotoxy((40 - (sizeof(copyright) - 1)) / 2, 2 + LOGO_ROWS + 6);
    screen_puts(copyright);
    skipautoexec = 0;
    oldlo = PEEK(0x0318);
    oldhi = PEEK(0x0319);
    started = splash_nmi_address();
    POKE(0x0318, started & 255);
    POKE(0x0319, started >> 8);
    started = clock();
    while (!skipautoexec && (clock_t)(clock() - started) < 5 * CLOCKS_PER_SEC) {
        seconds = 5 - (clock_t)(clock() - started) / CLOCKS_PER_SEC;
        if (seconds != remaining) {
            remaining = seconds;
            textcolor(15);
            gotoxy(4, 23);
            screen_puts("Press RESTORE for safe boot (");
            screen_putc('0' + remaining);
            screen_putc(')');
        }
    }
    fg = 15;
    textcolor(fg);
    clear();
    bank_sysinfo(0);
    newline();
    say("Starting MCS-DOS...\n");
    POKE(0x0318, oldlo);
    POKE(0x0319, oldhi);
}

/* Shared SET/SETENV commit. Work holds a trimmed copy for validation.
 * Keep the original value intact, including spaces and embedded '='.
 * Return 1 for a bad name, 2 for a bad value and 11 for no space. */
static unsigned char env_assign(const char *s, char *value)
{
    char name[9], *old, *v;
    const char *eq;
    unsigned int n, len, pos, size;
    unsigned char flags = 0;
    eq = strchr(s, '=');
    if (!eq || strchr(s, '"')) return 2;
    n = eq - s;
    while (n && s[n - 1] == ' ')
        --n;
    len = strlen(eq + 1);
    if (!n || n > 8 || (*s >= '0' && *s <= '9')) return 1;
    memcpy(name, s, n);
    name[n] = 0;
    uppername(name, name);
    if (!strcmp(name, "CD") || !strcmp(name, "DRIVE") || !strcmp(name, "VER") ||
        !strcmp(name, "DATE") || !strcmp(name, "TIME") || !strcmp(name, "COUNTRY") ||
        !strcmp(name, "BOOTDATE") || !strcmp(name, "BOOTTIME") ||
        !strcmp(name, "BUILD") || !strcmp(name, "CWD")) return 1;
    if (len > ENVVALUE) return 2;
    strcpy(value, eq + 1);
    v = value;
    while (*v == ' ')
        ++v;
    size = strlen(v);
    while (size && v[size - 1] == ' ')
        v[--size] = 0;
    if (*v && !strcmp(name, "DIRCMD") && !dirdefaults(v, &flags)) return 2;
    /* Validate the replacement and available space before removing the old packed entry. */
    old = envget(name);
    size = old ? strlen(old) + strlen(name) + 2 : 0;
    if (envused - size + (len ? n + len + 2 : 0) > ENVSIZE) return 11;
    if (old) {
        pos = old - environment - n - 1;
        memmove(environment + pos, environment + pos + size, envused - pos - size);
        envused -= size;
    }
    if (len) {
        memcpy(environment + envused, name, n);
        environment[envused + n] = '=';
        strcpy(environment + envused + n + 1, eq + 1);
        envused += n + len + 2;
    }
    return 0;
}

/* List, validate, replace or remove a packed environment variable.
 *
 * s: Unparsed text following SET; an empty string lists all variables. */
__noinline void bank_setcmd(const char *s)
{
    const char *eq;
    unsigned int pos;
    unsigned char result;
    /* The native frame occupies workspace. SETENV stages a bounded
     * NAME=value at io[0..41] and uses io[42..74] for validation. */
    if (!s) {
        io[0] = env_assign((char *)io, (char *)io + 42);
        return;
    }
    while (*s == ' ')
        ++s;
    if (!strcmp(s, "/?")) {
        say(SYSOUT_USE_HELP_SET);
        return;
    }
    if (!*s) {
        pos = 0;
        while (pos < envused) {
            say(environment + pos);
            pos += strlen(environment + pos) + 1;
        }
        return;
    }
    if (!strnicmp(s, "/ENV", 4)) {
        eq = s + 4;
        while (*eq == ' ')
            ++eq;
        if (!*eq) {
            print(SYSOUT_ENV_STATS, (unsigned int)ENVSIZE, envused,
                  (unsigned int)(ENVSIZE - envused));
            return;
        }
    }
    result = env_assign(s, workspace);
    if (result) error(result == 1 ? SYSOUT_ENV_INVALID_NAME :
                      result == 2 ? SYSOUT_ENV_INVALID_VALUE : SYSOUT_ENV_FULL);
}

#pragma code(storage_code)
#pragma data(storage_data)

/* Apply a literal prompt, select a CPI file, or configure/report a MODE device.
 * kind: command index; s: prompt text or parsed CHCP filename (MODE uses args). */
__noinline void bank_settingscmd(unsigned char kind, const char *s)
{
    unsigned char con, drv;
    const char *value;
    if (kind == 41) {
        if (strlen(s) > ENVVALUE) {
            error(SYSOUT_INVALID_PARAM);
            return;
        }
        strcpy(prompttext, *s ? s : "$p$g");
        return;
    }
    if (kind == 40) {
        if (argc > 2)
            error(SYSOUT_INVALID_PARAM);
        else
            setcharset(s);
        return;
    }
    con = argc == 1 || !stricmp(s, "CON") || !stricmp(s, "CON:");
    drv = argc == 1 || !stricmp(s, "DRV") || !stricmp(s, "DRV:");
    if ((!con && !drv) || argc > 3)
        goto invalid;
    if (argc < 3) {
        if (con) {
            say("Status for device CON:");
            say("----------------------");
            print("  Character set:     %s\n", *activecharset ? activecharset : "C64");
            print("  Text color:        %u\n", fg);
            print("  Background color:  %u\n", bg);
            print("  Border color:      %u\n", bd);
        }
        if (drv) {
            if (con)
                newline();
            say("Status for device DRV:");
            say("----------------------");
            print("  Identification:    %s\n", driveids ? "DOS" : "C64");
        }
        return;
    }
    value = strchr(args[2], '=');
    if (!value || !value[1])
        goto invalid;
    ++value;
    if (con && !strnicmp(args[2], "CP=", 3))
        setcharset(value);
    else if (con && !strnicmp(args[2], "COLOR=", 6))
        setcolor(value);
    else if (drv && !strnicmp(args[2], "IDS=", 4)) {
        if (stricmp(value, "DOS") && stricmp(value, "C64"))
            goto invalid;
        driveids = !stricmp(value, "DOS");
    } else {
invalid:
        error(SYSOUT_INVALID_PARAM);
    }
}

#pragma code(boot_code)
#pragma data(boot_data)

/* Reset shell state, mount cartridge storage and search configured devices for AUTOEXEC. */
__noinline void bank_bootstart(void)
{
    unsigned char bootdevs[24], bi, bn = 0;
    unsigned char c, keepinfo = screenbase == 0x0400 && !resume_requested;
    for (c = 0; c < 2; ++c) {
        if (cmddev[c])
            channel_close(14 + c);
        cmddev[c] = 0;
    }
    view_top = home_top = view_owner = 0;
    view_bottom = home_bottom = 24;
    drive = startupdevice;
    quit = reboot = batching = batchstop = batchdepth = batchio = errorlevel = aborted = editprompt = pagelines = 0;
    envready = 1;
    envused = histcount = histnext = cachevalid = count = cmdslot = 0;
    environment[0] = line[0] = 0;
    memset(&history, 0, sizeof(history));
    memset(keybindings, 0, sizeof(keybindings));
    strcpy(prompttext, "$p$g");
    activecharset[0] = driveids = 0;
    batchpos = batchlen = 0;
    memset(eof, 0, sizeof(eof));
    echoon = 1;
    charset_default();
    screenbase = 0x0400;
    fg = 15;
    bg = bd = 0;
    POKE(657, 128); /* Disable Shift+Commodore font switching. */
    colors();
    /* Carry the cold-boot report into the relocated display. */
    if (!keepinfo)
        clear();
    charset_prepare();
    charset_commit();
    charset_enable();
    screenbase = 0xe000;
    gotoxy(ox, oy);
    c = cart_init();
    locale_startup();
    default_printer = 4;
    if (c)
        error(SYSOUT_CRT_FS_UNAVAILABLE);
    /* A restored session bypasses startup files, retaining the saved environment and history. */
    if (!c && !skipautoexec && !resume_requested) {
        bn = cart_config(bootdevs, &default_printer);
        if (cart_status())
            error(SYSOUT_INVALID_DIRECTIVE);
    }
    /* SYSINFO and CONFIG.SYS have selected the clock. A restored session
     * supplies its own timestamp, including an unavailable one. */
    if (!resume_requested && !clock_snapshot(&boot_time)) boot_time.year = 0;
    if (!c && !skipautoexec && !resume_requested) {
        startupdevice = drive = 0;
        for (bi = 0; bi < bn; ++bi) {
            p1.dev = bootdevs[bi];
            p1.dir[0] = 0;
            filename("AUTOEXEC.BAT", p1.name);
            if (p1.dev && !statuschannel(p1.dev))
                continue;
            if (!startup_path(&p1))
                continue;
            if (findfile(&p1) >= 0) {
                strcpy(working[location_index(p1.dev)], p1.dir);
                startupdevice = drive = p1.dev;
                runbatch(0);
                break;
            }
        }
    }
    skipautoexec = 0;
}

/* Split command arguments into parsebuf, preserving quoted text and exact filename flags.
 *
 * s: Command text within line; return zero for malformed quotes or too many arguments. */
__noinline unsigned char bank_tokenize(char *s)
{
    char *r = s, *w = parsebuf;
    unsigned char quote;
    argc = 0;
    memset(rawparse, 0, sizeof(rawparse));
    /* DOS accepts CD\\ and CD.. without spending a byte on a separator. */
    while (*r == ' ')
        ++r;
    quote = !strnicmp(r, "CHDIR", 5) ? 5 : !strnicmp(r, "CD", 2) ? 2 : 0;
    if (quote && (r[quote] == 0x5c || r[quote] == '.')) {
        args[argc] = w;
        argquoted[argc++] = 0;
        while (quote--)
            *w++ = *r++;
        *w++ = 0;
    }
    while (*r) {
        while (*r == ' ')
            ++r;
        if (!*r)
            break;
        if (argc == MAXARGS)
            return 0;
        argquoted[argc] = *r == '"';
        args[argc++] = w;
        /* Quotes protect spaces and slashes, while switches may otherwise be joined without spaces. */
        quote = 0;
        /* Keep the switch's leading slash, then split at the next one.
         * Separate output storage permits DIR/W/O without overwriting /W. */
        if (*r == '/')
            *w++ = *r++;
        while (*r && ((*r != ' ' && *r != '/') || quote)) {
            if (*r == '"') {
                quote = !quote;
                ++r;
            } else {
                rawset(rawparse, w - parsebuf, rawget(rawline, r - line));
                *w++ = *r++;
            }
        }
        if (quote)
            return 0;
        while (*r == ' ')
            ++r;
        *w++ = 0;
    }
    return 1;
}

#pragma code(code)
#pragma data(data)
