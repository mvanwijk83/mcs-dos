/* Keep outlining local: global -Oo leaks suffix trees in Oscar64 1.32.273. */
#pragma optimize(push)
#pragma optimize(outline)
#include "core.h"
#include "session.h"
/* Changing these sizes requires a new on-flash format and matching offsets. */
#if LINE != 128 || ENVSIZE != 256 || ENVVALUE != 32 || RAWMAP != 16 || KEYBUFSIZE != 256 || \
    FUNCTIONKEYS != 7
#error Update the session format before changing persistent buffer sizes
#endif
typedef char HistorySessionSize[
    sizeof(History) == SESSION_PROMPT_OFFSET - SESSION_HISTORY_OFFSET ? 1 : -1];
typedef char SubstSessionSize[
    sizeof(boot_time) == SESSION_FONT_OFFSET - SESSION_BOOT_OFFSET &&
    sizeof(substitutions) == SESSION_BOOT_OFFSET - SESSION_SUBST_OFFSET ? 1 : -1];
/* Session validation/persistence has its own bank, leaving RUN/TYPE headroom. */
#pragma code(session_code)
#pragma data(session_data)
#include "../build/easyflash/wedge.h"

/* Call the private session service through the shared mailbox; return nonzero on success.
 *
 * op: Session operation number.
 * n: Bytes in this transfer, at most the mailbox capacity. */
static unsigned char transfer(unsigned char op, unsigned char n)
{
    CART_MAILBOX[0] = op;
    CART_MAILBOX[3] = n;
    __asm { jsr 0x0880 }
    return !CART_MAILBOX[4];
}

/* Encode one visible shell-state byte. History and font RAM are copied separately.
 *
 * i: Byte offset in the serialized state, before the font data. */
static unsigned char statebyte(unsigned int i)
{
    if (i < SESSION_ENV_OFFSET) {
        switch (i) {
        case 0:
            return fg;
        case 1:
            return bg;
        case 2:
            return bd;
        case 3:
            return drive;
        case 4:
            return echoon;
        case 5:
            return histcount;
        case 6:
            return histnext;
        case 7:
            return envused;
        case 8:
            return envused >> 8;
        case 9:
            return envready;
        case 10:
            return default_printer;
        case 11:
            return driveids;
        case 12:
            return errorlevel;
        default:
            return 0;
        }
    }
    if (i < SESSION_HISTORY_OFFSET)
        return environment[i - SESSION_ENV_OFFSET];
    if (i < SESSION_KEYS_OFFSET)
        return prompttext[i - SESSION_PROMPT_OFFSET];
    if (i < SESSION_LOCATIONS_OFFSET)
        return ram_byte(keybindings + i - SESSION_KEYS_OFFSET);
    if (i < SESSION_MOUNTS_OFFSET)
        return ram_byte((const char *)working + i - SESSION_LOCATIONS_OFFSET);
    if (i < SESSION_MOUNTS_OFFSET + sizeof(mounts))
        return ram_byte((const char *)mounts + i - SESSION_MOUNTS_OFFSET);
    if (i >= SESSION_BOOT_OFFSET)
        return ((char *)&boot_time)[i - SESSION_BOOT_OFFSET];
    if (i >= SESSION_SUBST_OFFSET)
        return ((char *)substitutions)[i - SESSION_SUBST_OFFSET];
    if (i >= SESSION_CHARSET_OFFSET)
        return activecharset[i - SESSION_CHARSET_OFFSET];
    if (i >= SESSION_LOCALE_OFFSET) {
        i -= SESSION_LOCALE_OFFSET;
        if (i < 6) return ((char *)&locale)[i];
        if (i < 13) return locale_code[i - 6];
        return i == 13 ? clockkind : clockdevice;
    }
    return ram_byte(mount_hostdir + i - SESSION_MOUNTS_OFFSET - sizeof(mounts));
}

/* Decode one serialized byte into shell state or the saved font RAM.
 *
 * i: Byte offset in the complete session payload.
 * value: Saved byte to restore. */
static void stateput(unsigned int i, unsigned char value)
{
    if (i < SESSION_ENV_OFFSET) {
        switch (i) {
        case 0:
            fg = value;
            break;
        case 1:
            bg = value;
            break;
        case 2:
            bd = value;
            break;
        case 3:
            drive = value;
            break;
        case 4:
            echoon = value;
            break;
        case 5:
            histcount = value;
            break;
        case 6:
            histnext = value;
            break;
        case 7:
            envused = value;
            break;
        case 8:
            envused |= (unsigned int)value << 8;
            break;
        case 9:
            envready = value;
            break;
        case 10:
            /* Older sessions store zero in this reserved byte. */
            default_printer = value == 5 ? 5 : 4;
            break;
        case 11:
            driveids = value != 0;
            break;
        case 12:
            errorlevel = value;
            break;
        }
    } else if (i < SESSION_HISTORY_OFFSET)
        environment[i - SESSION_ENV_OFFSET] = value;
    else if (i < SESSION_PROMPT_OFFSET)
        ((char *)&history)[i - SESSION_HISTORY_OFFSET] = value;
    else if (i < SESSION_KEYS_OFFSET)
        prompttext[i - SESSION_PROMPT_OFFSET] = value;
    else if (i < SESSION_LOCATIONS_OFFSET)
        keybindings[i - SESSION_KEYS_OFFSET] = value;
    else if (i < SESSION_MOUNTS_OFFSET)
        ((char *)working)[i - SESSION_LOCATIONS_OFFSET] = value;
    else if (i < SESSION_MOUNTS_OFFSET + MOUNT_COUNT * MOUNT_RECORD_SIZE)
        ((char *)mounts)[i - SESSION_MOUNTS_OFFSET] = value;
    else if (i < SESSION_LOCALE_OFFSET)
        mount_hostdir[i - SESSION_MOUNTS_OFFSET - MOUNT_COUNT * MOUNT_RECORD_SIZE] = value;
    else if (i < SESSION_CHARSET_OFFSET) {
        i -= SESSION_LOCALE_OFFSET;
        if (i < 6) ((char *)&locale)[i] = value;
        else if (i < 13) locale_code[i - 6] = value;
        else if (i == 13) clockkind = value;
        else clockdevice = value;
    }
    else if (i < SESSION_SUBST_OFFSET)
        activecharset[i - SESSION_CHARSET_OFFSET] = value;
    else if (i < SESSION_BOOT_OFFSET)
        ((char *)substitutions)[i - SESSION_SUBST_OFFSET] = value;
    else if (i < SESSION_FONT_OFFSET)
        ((char *)&boot_time)[i - SESSION_BOOT_OFFSET] = value;
    else
        POKE(0xe800 + i - SESSION_FONT_OFFSET, value);
}

/* Save shell state and font to flash; publish a resume token only after commit.
 * Return nonzero on success, or zero when the save cannot be completed. */
__noinline unsigned char bank_session_save(void)
{
    unsigned int pos = 0;
    unsigned char n, i;
    /* Clear validity before writing: an interrupted save must not publish a new resume token. */
    RESUME[1] = 0;
    if (!transfer(CART_SESSION_BEGIN, 0))
        return 0;
    while (pos < SESSION_SIZE) {
        n = SESSION_SIZE - pos > CART_TRANSFER_MAX ? CART_TRANSFER_MAX : SESSION_SIZE - pos;
        /* History and font bytes are read from RAM beneath KERNAL in chunks. */
        if (pos >= SESSION_FONT_OFFSET) {
            session_ramread((const void *)(0xe800 + pos - SESSION_FONT_OFFSET), n);
        } else if (pos >= SESSION_HISTORY_OFFSET && pos < SESSION_PROMPT_OFFSET) {
            if (n > SESSION_PROMPT_OFFSET - pos)
                n = SESSION_PROMPT_OFFSET - pos;
            session_ramread((const char *)&history + (pos - SESSION_HISTORY_OFFSET), n);
        } else if (pos >= SESSION_KEYS_OFFSET && pos < SESSION_LOCALE_OFFSET) {
            const char *source;
            unsigned int end;
            if (pos < SESSION_LOCATIONS_OFFSET) {
                source = keybindings + pos - SESSION_KEYS_OFFSET;
                end = SESSION_LOCATIONS_OFFSET;
            } else if (pos < SESSION_MOUNTS_OFFSET) {
                source = (const char *)working + pos - SESSION_LOCATIONS_OFFSET;
                end = SESSION_MOUNTS_OFFSET;
            } else if (pos < SESSION_MOUNTS_OFFSET + sizeof(mounts)) {
                source = (const char *)mounts + pos - SESSION_MOUNTS_OFFSET;
                end = SESSION_MOUNTS_OFFSET + sizeof(mounts);
            } else {
                source = mount_hostdir + pos - SESSION_MOUNTS_OFFSET - sizeof(mounts);
                end = SESSION_LOCALE_OFFSET;
            }
            if (n > end - pos) n = end - pos;
            ram_read(io, source, n);
        } else {
            unsigned int end = pos < SESSION_HISTORY_OFFSET ? SESSION_HISTORY_OFFSET :
                pos < SESSION_KEYS_OFFSET ? SESSION_KEYS_OFFSET : SESSION_FONT_OFFSET;
            if (n > end - pos)
                n = end - pos;
            for (i = 0; i < n; ++i)
                io[i] = statebyte(pos + i);
        }
        memcpy(CART_TEXT, io, n);
        if (!transfer(CART_SESSION_WRITE, n))
            return 0;
        pos += n;
    }
    if (!transfer(CART_SESSION_COMMIT, 0))
        return 0;
    /* Copy the slot, generation and checksum only after flash verification succeeds. */
    for (i = 0; i < 5; ++i)
        RESUME[2 + i] = CART_MAILBOX[5 + i];
    RESUME[1] = 1;
    return 1;
}

/* Check restored alias fields before any alias lookup, device indexing or
 * mount restoration. Targets may be cartridge drive zero or physical 8..30.
 * Working paths already have a bounded terminator when this runs. */
static unsigned char subst_state_valid(void)
{
    unsigned char i, j, dev, target, length, c;
    const char *text;
    for (i = 0; i < SUBST_COUNT; ++i) {
        dev = substitutions[i].dev;
        if (!dev) continue;
        target = substitutions[i].target;
        length = substitutions[i].length;
        if (dev < 8 || dev > 30 || (target && (target < 8 || target > 30)) ||
            target == dev || length >= PATHSIZE)
            return 0;
        for (j = 0; j < i; ++j)
            if (substitutions[j].dev == dev) return 0;
        text = working[location_index(dev)];
        for (j = 0; j < length; ++j)
            if (!ram_byte(text + j)) return 0;
        c = ram_byte(text + length);
        if (length && c && c != 0x5c)
            return 0;
    }
    return 1;
}

/* Restore the exact saved session, validate field bounds, and rebuild display state.
 * Return nonzero on success, or zero for an invalid token or unreadable session. */
__noinline unsigned char bank_session_restore(void)
{
    unsigned int pos = 0;
    unsigned char n, i;
    if (RESUME[1] != 1)
        return 0;
    for (i = 0; i < 5; ++i)
        CART_MAILBOX[5 + i] = RESUME[2 + i];
    /* The driver checks the whole checksum before any live shell state is changed. */
    if (!transfer(CART_SESSION_RESTORE, 0))
        return 0;
    while (pos < SESSION_SIZE) {
        n = SESSION_SIZE - pos > CART_TRANSFER_MAX ? CART_TRANSFER_MAX : SESSION_SIZE - pos;
        if (!transfer(CART_SESSION_READ, n))
            return 0;
        for (i = 0; i < n; ++i)
            stateput(pos + i, CART_TEXT[i]);
        pos += n;
    }
    /* CRC was checked before modifying state; bounds also guard format misuse. */
    if (fg > 15 || bg > 15 || bd > 15 || (drive && (drive < 8 || drive > 30)) || histcount > 10 ||
        histnext >= 10 || envused > ENVSIZE)
        return 0;
    ram_read(workspace, keybindings, KEYBUFSIZE);
    pos = 0;
    for (i = 0; i < FUNCTIONKEYS; ++i) {
        n = 0;
        while (pos < KEYBUFSIZE && workspace[pos] && n < LINE) {
            ++pos;
            ++n;
        }
        if (pos >= KEYBUFSIZE || n >= LINE)
            return 0;
        ++pos;
    }
    prompttext[ENVVALUE] = 0;
    activecharset[16] = 0;
    locale_code[6] = 0;
    if (locale.order > 2 || locale.hours > 1 || clockkind > 3 ||
        (clockdevice && (clockdevice < 8 || clockdevice > 30))) return 0;
    for (i = 0; i < 10; ++i)
        history.text[i][LINE - 1] = 0;
    for (i = 0; i < LOCATIONCOUNT; ++i)
        working[i][PATHSIZE - 1] = 0;
    if (!subst_state_valid()) return 0;
    nav_invalidate();
    mount_hostdir[127] = 0;
    mount_restore();
    nav_finish();
    colors();
    clear();
    caret_init();
    return 1;
}

/* Install the shared BASIC return image and clear its handoff request.
 * Both BASIC and RUN use this image; colors are supplied only for BASIC. */
static __noinline void installwedge(void)
{
    memcpy((void *)0xc000, wedge_image, sizeof(wedge_image));
    RESUME[0] = 0;
}

/* Install the return wedge and leave the shell for BASIC; this handoff does not return. */
__noinline void bank_session_basic(void)
{
    installwedge();
    RESUME[16] = fg;
    RESUME[17] = bg;
    RESUME[18] = bd;
    __asm { jmp 0xc000 }
}

/* Install only the RAM image here. The low-RAM loaders initialize BASIC and
 * hook $0302 through $C003 once execution has left the shell permanently.
 *
 * Save the session and install the program return wedge; return zero if the user cancels. */
__noinline unsigned char bank_session_run(void)
{
    if (!bank_session_save() && !yesno(SYSOUT_SHELL_SAVE_WARNING_RUN))
        return 0;
    installwedge();
    return 1;
}

#pragma code(code)
#pragma data(data)

/* Copy bytes beneath KERNAL into io while preserving the interrupt state.
 *
 * source: Address in RAM beneath KERNAL.
 * size: Bytes to copy, at most the mailbox transfer limit. */
__noinline void session_ramread(const void *source, unsigned char size)
{
    __asm { php
 sei }
    POKE(1, 0x34);
    memcpy(io, source, size);
    POKE(1, 0x36);
    __asm { plp }
}

#pragma optimize(pop)
