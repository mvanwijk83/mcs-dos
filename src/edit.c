/* Keep outlining local: global -Oo leaks suffix trees in Oscar64 1.32.273. */
#pragma optimize(push)
#pragma optimize(outline)
/* Full-screen text editing and command-line input. EDIT owns the shared
 * workspace only while active; other commands may reuse it between edits. */
#include "core.h"
#pragma code(edit_code)
#pragma data(edit_data)
__noinline unsigned char bank_input(char *buf, unsigned int max, unsigned char mode);
__noinline void bank_rawedit(unsigned char pos, unsigned char len, unsigned char deleting);
__noinline void bank_editstatus(void);
__noinline void bank_editsaving(void);
__noinline void bank_editnumber(unsigned int address, unsigned char n);
__noinline void bank_renderedit(void);
__noinline void bank_editcmd(void);

/* Locate one string in the packed F1..F7 table. */
__noinline char *bank_keytext(char *table, unsigned char key)
{
    while (--key)
        table += strlen(table) + 1;
    return table;
}

/* Recognize KEY's option boundaries without splitting commands such as DIR/W. */
__noinline unsigned char bank_keyswitch(const char *s)
{
    return *s == '/' && ((toupper(s[1]) == 'F' && s[2] >= '0' && s[2] <= '9') ||
                         !strnicmp(s, "/CLEAR", 6));
}

/* Display only bound keys, using the same layout for lists and individual queries. */
__noinline void bank_keyshow(char *table, unsigned char key)
{
    char *text = bank_keytext(table, key);
    if (*text)
        print("  F%u  %s\n", (unsigned int)key, text);
}

/* Apply a complete KEY request to a scratch copy before publishing any changes.
 * Commands remain unparsed so spaces, quotes and filename switches survive. */
__noinline void bank_keycmd(const char *s)
{
    char *table = workspace, *old, *last;
    const char *text, *end, *next;
    unsigned int used, before, size, length;
    unsigned char key, quoted, clearing;
    while (*s == ' ')
        ++s;
    ram_read(table, keybindings, KEYBUFSIZE);
    if (!*s) {
        for (key = 1; key <= FUNCTIONKEYS; ++key)
            bank_keyshow(table, key);
        return;
    }
    while (*s) {
        clearing = 0;
        if (!strnicmp(s, "/CLEAR", 6)) {
            s += 6;
            if (!*s || *s == ' ') {
                memset(table, 0, KEYBUFSIZE);
                while (*s == ' ')
                    ++s;
                continue;
            }
            if (*s++ != ':' || *s < '1' || *s > '7' || (s[1] && s[1] != ' '))
                goto invalid;
            key = *s++ - '0';
            clearing = 1;
            text = end = s;
        } else {
            if (*s != '/' || toupper(s[1]) != 'F' || s[2] < '1' || s[2] > '7' ||
                (s[3] && s[3] != ':' && s[3] != ' '))
                goto invalid;
            key = s[2] - '0';
            s += 3;
            if (*s == ':')
                ++s;
            while (*s == ' ')
                ++s;
            if (!*s || bank_keyswitch(s)) {
                bank_keyshow(table, key);
                continue;
            }
            text = end = s;
            quoted = 0;
            while (*end) {
                if (*end == '"')
                    quoted = !quoted;
                if (*end == ' ' && !quoted) {
                    next = end;
                    while (*next == ' ')
                        ++next;
                    if (bank_keyswitch(next))
                        break;
                }
                ++end;
            }
            s = end;
            while (end > text && end[-1] == ' ')
                --end;
        }
        length = clearing ? 0 : end - text;
        if (length >= LINE) {
            error(SYSOUT_KEY_TOO_LONG);
            return;
        }
        old = bank_keytext(table, key);
        last = bank_keytext(table, FUNCTIONKEYS);
        used = last - table + strlen(last) + 1;
        before = old - table;
        size = strlen(old) + 1;
        if (used - size + length + 1 > KEYBUFSIZE) {
            error(SYSOUT_KEY_FULL);
            return;
        }
        memmove(old + length + 1, old + size, used - before - size);
        memcpy(old, text, length);
        old[length] = 0;
        while (*s == ' ')
            ++s;
    }
    memcpy(keybindings, table, KEYBUFSIZE);
    return;
invalid:
    error(SYSOUT_INVALID_SWITCH);
}

/* Share CALL's spare ROM space; keep shell input in its original bank. */
#pragma code(call_code)
#pragma data(call_data)
/* Clear and select the cyan reverse-video editor status line. */
__noinline void bank_editstatus(void)
{
    ox = 0;
    oy = 24;
    gotoxy(0, 24);
    textcolor(3);
    screen_reverse(1);
    screen_clear(40);
}

/* Show the saving message in the editor status line. */
__noinline void bank_editsaving(void)
{
    bank_editstatus();
    outs(SYSOUT_SAVING);
}

/* Update a two-digit counter directly in reverse-video screen cells.
 *
 * address: Screen address of the first digit.
 * n: Value to display as two digits (0-99). */
__noinline void bank_editnumber(unsigned int address, unsigned char n)
{
    POKE(address, 176 + n / 10);
    POKE(address + 1, 176 + n % 10);
}

/* Keep the first 24 rows in scratch; acquire tracked user RAM on overflow.
 * Resident reads hide cartridge ROM without executing banked code underneath it. */
static MemoryBlock *editextra;
static unsigned int editrows, editview;

/* Return the writable backing address of one padded 40-column row. */
static __noinline char *editrow(unsigned int row)
{
    return row < EDITROWS ? editbuf + row * 40 :
        (char *)memory_start(editextra) + (row - EDITROWS) * 40;
}

/* Acquire overflow once, without evicting a calling batch or other allocations. */
static __noinline unsigned char editgrow(unsigned int row)
{
    unsigned int bytes;
    if (row < editrows)
        return 1;
    if (!editextra) {
        bytes = memory_largest() / 40 * 40;
        if (bytes) {
            editextra = memory_alloc(bytes, "EDIT", MEMORY_TEMP);
            if (editextra) {
                memset((void *)memory_start(editextra), ' ', bytes);
                editrows += bytes / 40;
            }
        }
    }
    return row < editrows;
}

/* Insert a blank row; refuse to discard text at the capacity boundary. */
static __noinline unsigned char editinsert(unsigned int row)
{
    unsigned int r;
    unsigned char c;
    char text[40];
    ram_read(text, editrow(editrows - 1), 40);
    for (c = 0; c < 40 && text[c] == ' '; ++c) {
    }
    if (c != 40 && !editgrow(editrows))
        return 0;
    for (r = editrows - 1; r > row; --r) {
        ram_read(text, editrow(r - 1), 40);
        memcpy(editrow(r), text, 40);
    }
    memset(editrow(row), ' ', 40);
    return 1;
}

/* Draw only text cells; clear() has already set their light-grey color.
 * Match screen_putc's PETSCII conversion without 920 KERNAL cursor moves per
 * scroll. Writes also reach screen RAM beneath KERNAL with a custom font. */
__noinline void bank_renderedit(void)
{
    static const unsigned char codes[8] = {128, 32, 0, 64, 192, 96, 64, 96};
    unsigned int address = screenbase + 40;
    unsigned char r, c, ch;
    char text[40];
    for (r = 0; r < 23; ++r) {
        ram_read(text, editrow(editview + r), 40);
        for (c = 0; c < 40; ++c) {
            ch = (unsigned char)text[c];
            if (ch == 96)
                ch = ' ';
            POKE(address++, codes[ch >> 5] + (ch & 31));
        }
    }
}

/* Three row digits and two column digits occupy fixed reverse-video cells. */
static __noinline void editposition(unsigned int row, unsigned char col)
{
    POKE(screenbase + 963, 176 + row / 100);
    bank_editnumber(screenbase + 964, row % 100);
    bank_editnumber(screenbase + 970, col);
}

/* Treat a device as an existing target without opening a disk file. */
static unsigned char editpath(const char *name)
{
    if (!reserved_device(name))
        return path(name, &p1);
    memcpy(p1.name, name, 3);
    p1.name[3] = 0;
    return 1;
}

/* Load complete padded rows before changing the display; reject overflow intact. */
static __noinline unsigned char editload(void)
{
    unsigned int pos = 0;
    unsigned char c, prevcr = 0, overflow = 0, wrapped = 0, x;
    int n = 0, i, exists;
    editextra = (MemoryBlock *)0;
    editrows = EDITROWS;
    editview = 0;
    memset(editbuf, ' ', sizeof(editbuf));
    if (p1.name[0] && !reserved_device(p1.name)) {
        cachevalid = 0;
        exists = findfile(&p1);
        if (exists == -2)
            return 0;
        if (exists >= 0) {
            if (directory_entries[exists].type != CBM_T_SEQ) {
                say(SYSOUT_UNSUPPORTED_FILE_TYPE);
                return 0;
            }
            if (!openreadtype(&p1, 2, CBM_T_SEQ))
                return 0;
            while (!overflow && (n = readio(2, io, 256)) > 0)
                for (i = 0; i < n; ++i) {
                    c = io[i];
                    if (c == 10 && prevcr) {
                        prevcr = 0;
                        continue;
                    }
                    prevcr = c == 13;
                    if (c == 10 || c == 13) {
                        /* A full row has already advanced to the next row. */
                        if (!wrapped) {
                            pos = (pos / 40 + 1) * 40;
                            x = 0;
                        }
                        wrapped = 0;
                        if (pos > editrows * 40 && !editgrow((pos - 1) / 40)) {
                            overflow = 1;
                            break;
                        }
                    } else {
                        if (!editgrow(pos / 40)) {
                            overflow = 1;
                            break;
                        }
                        *(editrow(pos / 40) + pos % 40) =
                            (c >= 32 && (c < 128 || c >= 160)) ? c : '.';
                        ++pos;
                        x = pos % 40;
                        wrapped = !x;
                    }
                }
            channel_close(2);
            if (overflow || n < 0) {
                error(SYSOUT_FILE_TOO_LARGE_OR_UNREADABLE);
                if (editextra)
                    memory_release(editextra);
                return 0;
            }
        }
    }
    return 1;
}

/* Repaint after a prompt or a device error cleared the screen. */
static __noinline void editframe(void)
{
    screen_reverse(0);
    textcolor(fg);
    clear();
    bank_renderedit();
    screen_reverse(1);
    /* Petmate screen code 100 rails flank a 16-cell reverse title. */
    memset((void *)screenbase, 100, 40);
    memset((void *)(screenbase + 12), 160, 16);
    if (p1.name[0])
        uppername(p1.name, statusbuf);
    else
        strcpy(statusbuf, SYSOUT_UNTITLED);
    gotoxy((40 - strlen(statusbuf)) / 2, 0);
    screen_puts(statusbuf);
    bank_editstatus();
    outs(SYSOUT_EDIT_INITIAL_POS);
    ox = 26;
    outs(SYSOUT_RUN_STOP_QUIT);
    POKE(screenbase + 984, 221);
    editposition(1, 1);
    screen_reverse(0);
    textcolor(fg);
}

/* Save trimmed rows with CR endings, including rows outside the viewport.
 * Return nonzero only when the user chooses to continue editing. */
static __noinline unsigned char editsave(void)
{
    unsigned int last, filled, row, bytes = 0;
    unsigned char r, end, approved = 0, suppress;
    int n;
    char text[40];
    editprompt = 1;
    if (!yesno(SYSOUT_SAVE_CHANGES))
        return 0;
saveas:
    if (!p1.name[0]) {
        bank_editstatus();
        outs(SYSOUT_FILE_NAME);
        if (!input(line, LINE, 0) || !editpath(line) || !p1.name[0])
            return 0;
    }
    if (reserved_device(p1.name)) {
        if (yesno(SYSOUT_OVERWRITE_FILE))
            error(SYSOUT_INVALID_FILE_NAME);
        return 0;
    }
    bytes = 0;
    last = editrows;
    while (last) {
        ram_read(text, editrow(last - 1), 40);
        for (r = 0; r < 40 && text[r] == ' '; ++r) {
        }
        if (r != 40)
            break;
        --last;
    }
    for (row = 0; row < last; ++row) {
        ram_read(text, editrow(row), 40);
        end = 40;
        while (end && text[end - 1] == ' ')
            --end;
        bytes += end + 1;
    }
    if (editspace(&p1, bytes) == 0)
        return yesno(SYSOUT_EDIT_DISK_FULL);
    for (;;) {
        errorlevel = 0;
        editprompt = 1;
        bank_editsaving();
        suppress = copysuppress;
        if (approved)
            copysuppress = 1;
        n = preparewrite(&p1);
        copysuppress = suppress;
        if (!n && !errorlevel) {
            /* Declining replacement enters the existing save-as flow. */
            p1.name[0] = 0;
            approved = 0;
            goto saveas;
        }
        if (n) {
            approved = 1;
            if (openwrite(&p1, CBM_T_SEQ)) {
                /* Keep the existing trimmed-line/CR format, batching serial writes. */
                n = 1;
                filled = 0;
                for (row = 0; row < last; ++row) {
                    ram_read(text, editrow(row), 40);
                    end = 40;
                    while (end && text[end - 1] == ' ')
                        --end;
                    if (filled + end + 1 > sizeof(io)) {
                        if (channel_write(3, io, filled) != (int)filled) {
                            n = -1;
                            break;
                        }
                        filled = 0;
                    }
                    memcpy(io + filled, text, end);
                    filled += end;
                    io[filled++] = 13;
                }
                if (n >= 0 && filled && channel_write(3, io, filled) != (int)filled)
                    n = -1;
                channel_close(3);
                cachevalid = 0;
                if (diskstatus(p1.dev, 1) < 20) {
                    if (n >= 0) {
                        errorlevel = 0;
                        return 0;
                    }
                    error(SYSOUT_WRITE_FAULT_ERR);
                }
            }
        }
        editframe();
        editprompt = 1;
        bank_editstatus();
        outs(SYSOUT_EDIT_WRITE_FAILURE);
        do {
            r = toupper(getch());
        } while (r != 'R' && r != 'Q' && r != CH_STOP);
        if (r != 'R')
            return 0;
        /* Reopen and serialize from byte zero, replacing any partial copy. */
    }
}

/* Run EDIT: load bounded text, handle editing keys, and save only after confirmation. */
__noinline void bank_editcmd(void)
{
    unsigned int idx, y = 0, oldy, row;
    char text[40];
    unsigned char savefg, savebg, savebd;
    unsigned char x = 0, c, r, redraw;
    int i;
    clock_t blink;
    unsigned char visible, oldx, insertheld = 0, insertdown;
    p1.dev = drive;
    p1.name[0] = 0;
    for (i = 1; i < argc; ++i) {
        if (args[i][0] == '/') {
            error(SYSOUT_INVALID_SWITCH);
            return;
        } else if (p1.name[0]) {
            error(SYSOUT_TOO_MANY_PARAMS);
            return;
        } else if (!editpath(args[i]))
            return;
    }
    if (!editload())
        return;
    savefg = fg;
    savebg = bg;
    savebd = bd;
    fg = 15;
    bg = bd = 6;
    colors();
    x = y = 0;
    textcursor(0);
    caret_init();
    editframe();
    for (;;) {
        caret_show(x, y - editview + 1);
        visible = 1;
        blink = clock();
        for (;;) {
            /* KERNAL suppresses CTRL+INST/DEL ($FF in its control table).
             * Read the scanned key index instead; trigger once per press. */
            insertdown = (PEEK(197) == 0 && (PEEK(653) & 4));
            if (insertdown && !insertheld) {
                insertheld = 1;
                c = 0;
                break;
            }
            insertheld = insertdown;
            if (kbhit()) {
                c = getch();
                break;
            }
            if ((clock_t)(clock() - blink) >= CLOCKS_PER_SEC / 2) {
                visible = !visible;
                blink = clock();
                if (visible)
                    caret_show(x, y - editview + 1);
                else
                    caret_hide();
            }
        }
        caret_hide();
        idx = x;
        ram_read(text, editrow(y), 40);
        redraw = 0;
        if (c == CH_STOP) {
            if (!editsave())
                break;
            editprompt = 0;
            editframe();
            editposition(y + 1, x + 1);
            continue;
        }
        oldx = x;
        oldy = y;
        if (c == CH_CURS_LEFT) {
            if (x)
                --x;
            else if (y) {
                --y;
                x = 39;
            }
        } else if (c == CH_CURS_RIGHT) {
            if (x < 39)
                ++x;
            else if (editgrow(y + 1)) {
                ++y;
                x = 0;
            }
        } else if (c == CH_CURS_UP) {
            if (y)
                --y;
        } else if (c == CH_CURS_DOWN) {
            if (editgrow(y + 1))
                ++y;
        } else if (c == CH_HOME)
            x = y = 0;
        else if (c == CH_ENTER) {
            x = 0;
            if (editgrow(y + 1))
                ++y;
        } else if (c == 0) {
            if (editinsert(y)) {
                x = 0;
                bank_renderedit();
            }
        } else if (c == CH_DEL) {
            if (x) {
                --x;
                --idx;
                memmove(text + idx, text + idx + 1, 39 - x);
                text[39] = ' ';
                redraw = 1;
            }
        } else if (c == CH_INS) {
            memmove(text + idx + 1, text + idx, 39 - x);
            text[idx] = ' ';
            redraw = 1;
        } else if (c >= 32 && (c < 128 || c >= 160)) {
            *(editrow(y) + x) = c;
            gotoxy(x, y - editview + 1);
            displayc(c);
            if (x < 39)
                ++x;
            else if (editgrow(y + 1)) {
                x = 0;
                ++y;
            }
        }
        if (redraw) {
            memcpy(editrow(y), text, 40);
            gotoxy(0, y - editview + 1);
            for (r = 0; r < 40; ++r)
                displayc(text[r]);
        }
        row = editview;
        if (y < editview)
            editview = y;
        if (y >= editview + 23)
            editview = y - 22;
        if (row != editview)
            bank_renderedit();
        if (y != oldy || x != oldx)
            editposition(y + 1, x + 1);
    }
    caret_hide();
    if (editextra)
        memory_release(editextra);
    fg = savefg;
    bg = savebg;
    bd = savebd;
    colors();
    memset((void *)0xd800, fg, 1000);
    screen_reverse(0);
    if (editprompt)
        clear();
    editprompt = 0;
}

#pragma code(edit_code)
#pragma data(edit_data)
/* The KERNAL's CTRL table maps function keys to $ff, so GETIN never
 * receives them. Use its physical scan index instead, once per key press.
 * Keep the latch across prompts so a held shortcut cannot execute twice. */
__noinline unsigned char bank_controlkey(void)
{
    static unsigned char down;
    unsigned char key = PEEK(197), mod = PEEK(653), c;
    if (!(mod & 4))
        key = 64;
    if (key == down)
        return 0;
    down = key;
    if (key < 3 || key > 6)
        return 0;
    c = key == 3 ? 136 : 133 + key - 4;
    if (mod & 1)
        c += 4;
    return c;
}

/* One-row horizontal viewport, with a 127-character command behind it.
 *
 * Read an editable line; return nonzero on RETURN or zero on RUN/STOP.
 *
 * buf: Destination buffer, including space for a terminator.
 * max: Total buffer capacity.
 * mode: 1 enables history and completion, INPUT_COPY_CON keeps text on RUN/STOP. */
__noinline unsigned char bank_input(char *buf, unsigned int max, unsigned char mode)
{
    unsigned int len = 0, pos = 0, view = 0, start = 0, i, n;
    unsigned char x = ox, y = oy, w = 39 - ox, c, oldmod = 0;
    unsigned char h = histcount, dirty = 1, comp = 0;
    unsigned int ci = 0;
    static char token[LINE];
    char prefix[17], shown[40], lead[PATHSIZE];
    unsigned char mod, quoted;
    Path cp;
    clock_t blink;
    unsigned char visible = 1, accept = 0, control, recall = mode == 1;
    /* Leave room for one bank_input character and its caret after a long prompt. */
    if (!w) {
        newline();
        x = ox;
        y = oy;
        w = 39;
    }
    buf[0] = 0;
    memset(rawline, 0, sizeof(rawline));
    textcursor(0);
    caret_init();
    blink = clock();
    for (;;) {
        if (dirty) {
            len = strlen(buf);
            if (pos < view)
                view = pos;
            if (pos >= view + w)
                view = pos - w + 1;
            memset(shown, ' ', w);
            shown[w] = 0;
            n = len - view;
            if (n > w)
                n = w;
            memcpy(shown, buf + view, n);
            for (i = 0; i < n; ++i) {
                c = shown[i];
                if (rawget(rawline, view + i))
                    c = toupper(c);
                if (c == 96)
                    c = ' ';
                if (c < 32 || (c >= 128 && c < 160))
                    c = '.';
                shown[i] = c;
            }
            gotoxy(x, y);
            screen_puts(shown);
            gotoxy(x + pos - view, y);
            caret_show(x + pos - view, y);
            visible = 1;
            blink = clock();
            dirty = 0;
        }
        if ((clock_t)(clock() - blink) >= CLOCKS_PER_SEC / 2) {
            visible = !visible;
            blink = clock();
            if (visible)
                caret_show(x + pos - view, y);
            else
                caret_hide();
        }
        mod = PEEK(653) & 2;
        if (recall && mod && !oldmod) {
            oldmod = mod;
            if (!comp) {
                /* Complete a filename in the first token too. A complete built-in
                 * command still starts completion of its first argument. */
                start = 0;
                quoted = 0;
                for (i = 0; i < pos; ++i) {
                    if (buf[i] == '"')
                        quoted = !quoted;
                    if (buf[i] == ' ' && !quoted)
                        start = i + 1;
                }
                if (!start && commandid(buf) >= 0) {
                    if (!pos || pos != len || len + 1 >= max)
                        continue;
                    buf[pos++] = ' ';
                    buf[pos] = 0;
                    start = pos;
                    dirty = 1;
                }
                n = 0;
                for (i = start; i < pos; ++i)
                    if (buf[i] != '"')
                        token[n++] = buf[i];
                token[n] = 0;
                if (!path(token, &cp)) {
                    dirty = 1;
                    continue;
                }
                strcpy(prefix, cp.name);
                lead[0] = 0;
                for (i = 0; token[i]; ++i)
                    if (token[i] == 0x5c || token[i] == ':') {
                        memcpy(lead, token, i + 1);
                        lead[i + 1] = 0;
                    }
                ci = 0;
                if (!host_device(cp.dev) && (!cachevalid || cachedev != cp.dev || !ram_equal(cachedir, cp.dir))) {
                    caret_hide();
                    /* Successful directory reads are silent: keep this row. */
                    ox = 0;
                    oy = y;
                    if (!location_list(cp.dev, cp.dir)) {
                        nav_finish();
                        showprompt();
                        if (ox == 39)
                            newline();
                        x = ox;
                        y = oy;
                        w = 39 - x;
                        dirty = 1;
                        continue;
                    }
                    nav_finish();
                    dirty = 1;
                }
                comp = 1;
            }
            if (host_device(cp.dev)) {
                caret_hide();
                if (host_complete(&cp, prefix, &ci) &&
                    start + strlen(directory_entries[0].name) + strlen(lead) + 2 < max) {
                    snprintf(buf + start, max - start, "\"%s%s\"", lead, directory_entries[0].name);
                    for (i = start; i < LINE; ++i) rawset(rawline, i, 0);
                    for (i = start + 1 + strlen(lead); i < strlen(buf) - 1; ++i) rawset(rawline, i, 1);
                    pos = strlen(buf);
                }
                nav_finish(); dirty = 1;
                continue;
            }
            for (i = 0; i < count; ++i) {
                n = ci++;
                if (ci >= count)
                    ci = 0;
                if (!strncmp(directory_entries[n].name, prefix, strlen(prefix))) {
                    if (start + strlen(directory_entries[n].name) + strlen(lead) + 2 < max) {
                        snprintf(buf + start, max - start, "\"%s%s\"", lead,
                                 directory_entries[n].name);
                        for (i = start; i < LINE; ++i)
                            rawset(rawline, i, 0);
                        for (i = start + 1 + strlen(lead); i < strlen(buf) - 1; ++i)
                            rawset(rawline, i, 1);
                        pos = strlen(buf);
                        dirty = 1;
                    }
                    break;
                }
            }
            continue;
        }
        oldmod = mod;
        control = 0;
        if (accept)
            c = CH_ENTER;
        else if (kbhit())
            c = getch();
        else {
            c = recall && !editprompt ? bank_controlkey() : 0;
            if (!c)
                continue;
            control = 1;
        }
        accept = 0;
        comp = 0;
        if (recall && !editprompt && c >= 133 && c <= 139) {
            const char *binding;
            n = c <= 136 ? (c - 133) * 2 + 1 : (c - 137) * 2 + 2;
            ram_read(workspace, keybindings, KEYBUFSIZE);
            binding = bank_keytext(workspace, n);
            if (*binding) {
                strcpy(buf, binding);
                memset(rawline, 0, sizeof(rawline));
                pos = strlen(buf);
                view = 0;
                h = histcount;
                dirty = 1;
                accept = control || (PEEK(653) & 4) != 0;
            }
            continue;
        }
        if (c == CH_STOP && recall && !editprompt) {
            buf[0] = 0;
            memset(rawline, 0, sizeof(rawline));
            pos = view = 0;
            h = histcount;
            dirty = 1;
            continue;
        }
        if (c == CH_ENTER || c == CH_STOP) {
            caret_hide();
            ox = 0;
            oy = y;
            if (mode == INPUT_COPY_CON)
                consoleline();
            else if (!editprompt)
                newline();
            if (c == CH_STOP) {
                if (mode != INPUT_COPY_CON)
                    buf[0] = 0;
                return 0;
            }
            return 1;
        }
        if (recall && (c == CH_CURS_UP || c == CH_CURS_DOWN)) {
            if (h == histcount && (c == CH_CURS_DOWN || !h))
                continue;
            if (c == CH_CURS_UP && h)
                --h;
            if (c == CH_CURS_DOWN && h < histcount)
                ++h;
            if (h == histcount) {
                buf[0] = 0;
                memset(rawline, 0, sizeof(rawline));
            } else {
                i = (histnext + 10 - histcount + h) % 10;
                history_recall(buf, i);
            }
            pos = strlen(buf);
            dirty = 1;
            continue;
        }
        if (c == CH_CURS_LEFT) {
            if (pos)
                --pos;
        } else if (c == CH_CURS_RIGHT) {
            if (pos < len)
                ++pos;
        } else if (c == CH_HOME)
            pos = 0;
        else if (c == CH_DEL) {
            if (pos) {
                bank_rawedit(pos - 1, len, 1);
                memmove(buf + pos - 1, buf + pos, len - pos + 1);
                --pos;
            }
        } else if (c >= 32 && (c < 128 || c >= 160) && len < max - 1) {
            bank_rawedit(pos, len, 0);
            memmove(buf + pos + 1, buf + pos, len - pos + 1);
            buf[pos++] = c;
        }
        dirty = 1;
    }
}

/* Editing a completed name relinquishes exact-byte handling for that name.
 * Other completed arguments retain their provenance as the line shifts.
 *
 * Shift exact-byte flags to follow inserted or deleted command characters.
 *
 * pos: Edit position in the command line.
 * len: Command length before the edit.
 * deleting: Nonzero deletes a flag; zero inserts a clear flag. */
__noinline void bank_rawedit(unsigned char pos, unsigned char len, unsigned char deleting)
{
    unsigned char a = pos, b = pos, i;
    if (a && rawget(rawline, a - 1))
        --a;
    while (a && rawget(rawline, a - 1))
        --a;
    while (b < len && rawget(rawline, b))
        ++b;
    for (i = a; i < b; ++i)
        rawset(rawline, i, 0);
    if (deleting) {
        for (i = pos; i < len; ++i)
            rawset(rawline, i, rawget(rawline, i + 1));
    } else {
        for (i = len; i > pos; --i)
            rawset(rawline, i, rawget(rawline, i - 1));
        rawset(rawline, pos, 0);
    }
}

/* Resolve a command or alias; return its commands index, or -1 if unknown.
 *
 * s: Terminated command name, compared without case sensitivity. */
__noinline int bank_commandid(const char *s)
{
    unsigned char i;
    if (!stricmp(s, "DELETE") || !stricmp(s, "ERASE"))
        return 4;
    if (!stricmp(s, "CHDIR"))
        return 31;
    if (!stricmp(s, "MKDIR"))
        return 32;
    if (!stricmp(s, "RMDIR"))
        return 33;
    if (!stricmp(s, "RENAME"))
        return 18;
    for (i = 0; i < COMMANDCOUNT; ++i)
        if (!stricmp(s, commands[i]))
            return i;
    return -1;
}

/* Commands that transfer control or change media need special ownership.
 * Keep file-mutating operations out of file streams until they can check
 * their operands against the active destination. Help bypasses these checks. */
static unsigned char can_redirect(int id, unsigned char kind)
{
    switch (id) {
    case -1: /* Implicit RUN */
    case 19: /* RUN */
        return 0;
    case 8:  /* EDIT */
    case 10: /* FORMAT */
    case 12: /* LABEL */
    case 16: /* PRINT already owns a printer stream */
    case 28: /* TAPECOPY */
    case 32: /* MD can ask for a partition size */
    case 34: /* MOUNT */
    case 36: /* MAKEDISK */
    case 47: /* CHOICE always owns the console */
        return kind == OUTPUT_CONSOLE;
    case 3:  /* COPY */
    case 4:  /* DEL */
    case 6:  /* DISKCOPY */
    case 14: /* MOVE */
    case 18: /* REN */
    case 27: /* DISKINIT */
    case 33: /* RD */
    case 35: /* UNMOUNT */
        return kind != OUTPUT_FILE;
    }
    return 1;
}

/* Separate a redirection suffix and remove the spaces before it. */
static void trim_redirect(char *s, char *op)
{
    *op = 0;
    while (op > s && op[-1] == ' ')
        *--op = 0;
}

/* Own the output stream across all command handler returns.
 *
 * s: Writable command line; redirection markers may be replaced with terminators. */
__noinline void bank_execute(char *s)
{
    char *r, *op = 0, *input_op = 0, *target, *end;
    unsigned char quote = 0, append = 0, helping, kind, modifies = 0;
    int id, i;
    errorlevel = 0;
    aborted = 0;
    subst_begin();
    /* KEY stores redirection text rather than opening its future destination. */
    r = s;
    while (*r == ' ' || *r == '@')
        ++r;
    if (!strnicmp(r, "KEY ", 4)) {
        executecommand(s);
        return;
    }
    for (r = s; *r; ++r) {
        if (rawget(rawline, r - line))
            continue;
        if (*r == '"')
            quote = !quote;
        else if (*r == '>' && !quote) {
            if (op) {
                error(SYSOUT_MULTIPLE_REDIR);
                return;
            }
            op = r;
            if (r[1] == '>') {
                append = 1;
                ++r;
            }
        } else if (*r == '<' && !quote && !input_op)
            input_op = r;
    }
    /* CON is already the input device. Accept it explicitly alongside an
     * output redirect, with either operator first. */
    if (input_op) {
        end = op && input_op < op ? op : (char *)0;
        if (end)
            *end = 0;
        kind = tokenize(input_op + 1) && argc == 1 ? reserved_device(args[0]) : 0;
        if (end)
            *end = '>';
        if (kind == DEVICE_CON)
            trim_redirect(s, input_op);
        else if (kind) {
            error(SYSOUT_INVALID_FILE_NAME);
            return;
        }
    }
    if (!op) {
        executecommand(s);
        return;
    }
    if (quote) {
        error(SYSOUT_SYNTAX_ERR);
        return;
    }
    target = op + 1 + append;
    trim_redirect(s, op);
    while (*s == ' ' || *s == '@')
        ++s;
    if (!tokenize(s) || !argc) {
        error(SYSOUT_SYNTAX_ERR);
        return;
    }
    id = commandid(args[0]);
    if (!stricmp(args[0], "ECHO."))
        id = 7;
    helping = id == 11;
    for (i = 1; i < argc; ++i) {
        if (!argquoted[i] && !strcmp(args[i], "/?"))
            helping = 1;
        if ((id == 1 && (!stricmp(args[i], "/V") || !stricmp(args[i], "/C"))) ||
            (id == 25 && (!stricmp(args[i], "+L") || !stricmp(args[i], "-L"))))
            modifies = 1;
    }
    /* Resolve file inputs before opening/truncating any destination. */
    if (!helping && (id == 20 || id == 26)) {
        unsigned char mode;
        unsigned long limit;
        char *needle;
        if (id == 26) {
            if (!findoptions(&mode, &needle))
                return;
        } else {
            if (!typeoptions(&mode, &limit)) {
                error(SYSOUT_SYNTAX_TYPE);
                return;
            }
            if (!path(args[1], &p1))
                return;
        }
        i = findfile(&p1);
        if (i < 0) {
            if (i == -1)
                error(SYSOUT_FILE_NOT_FOUND);
            return;
        }
        if (directory_entries[i].type != CBM_T_SEQ && directory_entries[i].type != CBM_T_PRG &&
            directory_entries[i].type != CBM_T_USR) {
            error(SYSOUT_UNSUPPORTED_FILE_TYPE);
            return;
        }
    }
    if (!tokenize(target) || argc != 1) {
        error(SYSOUT_INVALID_DEST);
        return;
    }
    kind = reserved_device(args[0]);
    if (kind == DEVICE_CON)
        kind = OUTPUT_CONSOLE;
    else if (kind == DEVICE_NUL)
        kind = OUTPUT_NUL;
    else {
        kind = printer_device(args[0]);
        if (!kind)
            kind = OUTPUT_FILE;
    }
    if (kind != OUTPUT_FILE && append) {
        error(SYSOUT_DEVICE_APPEND);
        return;
    }
    if (!helping && (!can_redirect(id, kind) || (modifies && kind == OUTPUT_FILE))) {
        error(SYSOUT_REDIR_NOT_SUPPORTED);
        return;
    }
    if (kind == OUTPUT_FILE) {
        if (!path(args[0], &outputpath))
            return;
        if (!outputpath.name[0] || strchr(outputpath.name, '*') || strchr(outputpath.name, '?')) {
            error(SYSOUT_INVALID_DEST);
            return;
        }
        if (!helping && (id == 20 || id == 26) && sameplace(&p1, &outputpath) &&
            !strcmp(p1.name, outputpath.name)) {
            error(id == 20 ? SYSOUT_CANNOT_REDIR_TYPE_ON_SELF : SYSOUT_CANNOT_REDIR_FIND_ON_SELF);
            return;
        }
    }
    if (output_open(kind, append)) {
        executecommand(s);
        output_finish();
    }
}

#pragma code(code)
#pragma data(data)

#pragma optimize(pop)
