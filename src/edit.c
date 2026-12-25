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

/* EDIT has its own bank; CALL needs headroom for source/cache handling. */
#pragma code(editor_code)
#pragma data(editor_data)
#define EDIT_COLUMNS 38
#define EDIT_ROWS 22
/* Clear and select the cyan reverse-video editor status line. */
__noinline void bank_editstatus(void)
{
    ox = 0;
    oy = 24;
    gotoxy(0, 24);
    textcolor(3);
    screen_reverse(1);
    screen_clear(40);
    POKE(screenbase + 960, 245);
    POKE(screenbase + 999, 246);
    ox = 1;
    gotoxy(1, 24);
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

/* Packed text: CR alone terminates a logical line. Scratch is used first;
 * overflow remains a single tracked allocation in user RAM. */
static MemoryBlock *editextra;
static unsigned int editlen, editcap, editpos, editline, editview;
static unsigned int editrownum, editviewrow, editleft;

static __noinline char *editaddress(unsigned int pos)
{
    return pos < sizeof(editbuf) ? editbuf + pos :
        (char *)memory_start(editextra) + pos - sizeof(editbuf);
}

/* A transfer may straddle scratch and RAM underneath cartridge ROM. */
static __noinline void editread(char *dst, unsigned int pos, unsigned int n)
{
    unsigned int first = pos < sizeof(editbuf) ? sizeof(editbuf) - pos : n;
    if (first > n) first = n;
    if (first) ram_read(dst, editaddress(pos), first);
    if (n > first) ram_read(dst + first, editaddress(pos + first), n - first);
}

static __noinline void editwrite(unsigned int pos, const char *src, unsigned int n)
{
    unsigned int first = pos < sizeof(editbuf) ? sizeof(editbuf) - pos : n;
    if (first > n) first = n;
    if (first) memcpy(editaddress(pos), src, first);
    if (n > first) memcpy(editaddress(pos + first), src + first, n - first);
}

static __noinline unsigned char editgrow(unsigned int needed)
{
    if (needed > editcap) return 0;
    if (needed <= sizeof(editbuf) || editextra) return 1;
    editextra = memory_alloc(editcap - sizeof(editbuf), "EDIT", MEMORY_TEMP);
    return editextra != 0;
}

/* Reserve before moving anything, so refusal never loses a byte. */
static __noinline unsigned char editsplice(unsigned int pos, unsigned int remove,
                                         const char *src, unsigned int add)
{
    unsigned int from = pos + remove, to = pos + add, n = editlen - from, size;
    char text[40];
    if (!editgrow(editlen - remove + add)) return 0;
    if (to > from) {
        while (n) {
            size = n > sizeof(text) ? sizeof(text) : n;
            n -= size;
            editread(text, from + n, size);
            editwrite(to + n, text, size);
        }
    } else if (to < from) {
        while (n) {
            size = n > sizeof(text) ? sizeof(text) : n;
            editread(text, from, size);
            editwrite(to, text, size);
            from += size; to += size; n -= size;
        }
    }
    if (add) editwrite(pos, src, add);
    editlen = editlen - remove + add;
    return 1;
}

/* Scan in chunks instead of switching the RAM mapping for every character. */
static __noinline unsigned int editend(unsigned int pos)
{
    char text[40];
    unsigned int n;
    unsigned char i;
    while (pos < editlen) {
        n = editlen - pos;
        if (n > sizeof(text)) n = sizeof(text);
        editread(text, pos, n);
        for (i = 0; i < n; ++i)
            if (text[i] == 13) return pos + i;
        pos += n;
    }
    return editlen;
}

static __noinline unsigned int editprev(unsigned int pos)
{
    char text[40];
    unsigned int n;
    if (pos) --pos; /* Skip the delimiter ending the previous line. */
    while (pos) {
        n = pos > sizeof(text) ? sizeof(text) : pos;
        pos -= n;
        editread(text, pos, n);
        while (n)
            if (text[--n] == 13) return pos + n + 1;
    }
    return 0;
}

static __noinline void editdrawline(unsigned int start, unsigned int end, unsigned char row)
{
    static const unsigned char codes[8] = {128, 32, 0, 64, 192, 96, 64, 96};
    char text[EDIT_COLUMNS];
    unsigned int n, address = screenbase + row * 40;
    unsigned char c, ch;
    memset(text, ' ', sizeof(text));
    if (end - start > editleft) {
        n = end - start - editleft;
        if (n > sizeof(text)) n = sizeof(text);
        editread(text, start + editleft, n);
    }
    POKE(address++, 93);
    POKE(0xd800 + row * 40, 14);
    memset((void *)(0xd801 + row * 40), 15, EDIT_COLUMNS);
    for (c = 0; c < EDIT_COLUMNS; ++c) {
        ch = (unsigned char)text[c];
        if (ch == 96) ch = ' ';
        POKE(address++, codes[ch >> 5] + (ch & 31));
    }
    c = end - start > editleft + EDIT_COLUMNS;
    POKE(address, c ? 62 : 93);
    POKE(0xd827 + row * 40, c ? 3 : 14);
}

__noinline void bank_renderedit(void)
{
    unsigned int pos = editview, end;
    unsigned char r;
    for (r = 1; r <= EDIT_ROWS; ++r) {
        end = editend(pos);
        editdrawline(pos, end, r);
        pos = end < editlen ? end + 1 : editlen;
    }
}

/* Move only the document cells, keeping the title, status and sprite pointers.
 * One non-overlapping row per RAM gate also handles screens beneath ROM. */
static __noinline void editscroll(unsigned char down)
{
    unsigned char r;
    if (down) {
        for (r = 1; r < EDIT_ROWS; ++r) {
            ram_read((void *)(screenbase + r * 40),
                     (void *)(screenbase + (r + 1) * 40), 40);
            POKE(0xd827 + r * 40, PEEK(0xd827 + (r + 1) * 40));
        }
        editdrawline(editline, editend(editline), EDIT_ROWS);
    } else {
        for (r = EDIT_ROWS; r > 1; --r) {
            ram_read((void *)(screenbase + r * 40),
                     (void *)(screenbase + (r - 1) * 40), 40);
            POKE(0xd827 + r * 40, PEEK(0xd827 + (r - 1) * 40));
        }
        editdrawline(editview, editend(editview), 1);
    }
}

/* Compose the final cells before writing. Keep the divider at column 24,
 * shortening Free only when the coordinates leave fewer than nine cells. */
static __noinline void editposition(unsigned int row, unsigned int col)
{
    char text[18], space[11];
    unsigned char i, c, n, start, count;
    n = snprintf(text, sizeof(text), SYSOUT_EDIT_POSITION, row, col);
    start = n > 14 ? n : 14;
    count = snprintf(space, sizeof(space), n > 14 ? SYSOUT_EDIT_FREE_SHORT : SYSOUT_EDIT_FREE,
                     editcap - editlen);
    for (i = 1; i < 24; ++i) {
        c = i < n ? text[i] : ' ';
        if (i >= start && i - start < count) c = space[i - start];
        /* Convert mixed-case PETSCII to screen codes. */
        if (c >= 64 && c < 96) c -= 64;
        POKE(screenbase + 960 + i, c | 128);
    }
}

/* Return 0 for cursor-only movement, 1 for a line redraw, 2 for the viewport,
 * 3 for a typed character, or 4/5 for a one-line viewport move down/up. */
static __noinline unsigned char editkey(unsigned char c)
{
    unsigned int col = editpos - editline, pos, end;
    unsigned int oldview = editviewrow, oldleft = editleft, r;
    unsigned char redraw = 0, ch;
    if (c == CH_CURS_LEFT) {
        if (editpos) {
            --editpos;
            if (!col) { editline = editprev(editline); --editrownum; }
        }
    } else if (c == CH_CURS_RIGHT) {
        if (editpos < editlen) {
            if (ram_byte(editaddress(editpos)) == 13) {
                editline = editpos + 1; ++editrownum;
            }
            ++editpos;
        }
    } else if (c == CH_CURS_UP) {
        if (editrownum) {
            pos = editprev(editline); end = editline - 1;
            editpos = pos + (col < end - pos ? col : end - pos);
            editline = pos; --editrownum;
        }
    } else if (c == CH_CURS_DOWN) {
        end = editend(editline);
        if (end < editlen) {
            pos = end + 1; end = editend(pos);
            editpos = pos + (col < end - pos ? col : end - pos);
            editline = pos; ++editrownum;
        }
    } else if (c == CH_HOME) {
        editpos = editline = editrownum = 0;
    } else if (c == CH_ENTER) {
        ch = 13;
        if (editsplice(editpos, 0, (char *)&ch, 1)) {
            editline = ++editpos; ++editrownum; redraw = 2;
        }
    } else if (!c) {
        ch = 13;
        if (editsplice(editline, 0, (char *)&ch, 1)) {
            editpos = editline; redraw = 2;
        }
    } else if (c == CH_DEL) {
        if (editpos) {
            if (!col) {
                editline = editprev(editline); --editrownum; redraw = 2;
            } else redraw = 1;
            editsplice(editpos - 1, 1, (char *)0, 0);
            --editpos;
        }
    } else if (c == CH_INS) {
        ch = ' ';
        if (editsplice(editpos, 0, (char *)&ch, 1)) redraw = 1;
    } else if (c >= 32 && (c < 128 || c >= 160)) {
        if (editpos < editlen && ram_byte(editaddress(editpos)) != 13) {
            editwrite(editpos, (char *)&c, 1); ++editpos; redraw = 3;
        } else if (editsplice(editpos, 0, (char *)&c, 1)) {
            ++editpos; redraw = 3;
        }
    }
    if (editrownum < editviewrow) editviewrow = editrownum;
    if (editrownum >= editviewrow + EDIT_ROWS) editviewrow = editrownum - (EDIT_ROWS - 1);
    if (redraw == 2 || (oldview != editviewrow &&
        editviewrow != oldview + 1 && oldview != editviewrow + 1)) {
        editview = editline;
        for (r = editrownum; r > editviewrow; --r) editview = editprev(editview);
    } else if (editviewrow == oldview + 1) {
        editview = editend(editview) + 1;
    } else if (oldview == editviewrow + 1) {
        editview = editprev(editview);
    }
    col = editpos - editline;
    if (col < editleft) editleft = col / 8 * 8;
    if (col >= editleft + EDIT_COLUMNS) editleft = (col - (EDIT_COLUMNS - 8)) / 8 * 8;
    if (oldleft != editleft) redraw = 2;
    else if (oldview != editviewrow && redraw != 2)
        redraw = editviewrow == oldview + 1 ? 4 :
                 oldview == editviewrow + 1 ? 5 : 2;
    return redraw;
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

/* Normalize CR/LF while retaining explicit returns, spaces and final EOF. */
static __noinline unsigned char editload(void)
{
    unsigned char c, prevcr = 0, overflow = 0;
    int n = 0, i, exists;
    editextra = (MemoryBlock *)0;
    /* No other owner can grow while EDIT runs. Count the largest usable
     * gap once, but only claim it when the scratch buffer fills. */
    editcap = sizeof(editbuf) + memory_largest();
    editlen = editpos = editline = editview = editrownum = editviewrow = editleft = 0;
    if (p1.name[0] && !reserved_device(p1.name)) {
        cachevalid = 0;
        exists = findfile(&p1);
        if (exists == -2) return 0;
        if (exists >= 0) {
            if (directory_entries[exists].type != CBM_T_SEQ) {
                say(SYSOUT_UNSUPPORTED_FILE_TYPE); return 0;
            }
            if (!openreadtype(&p1, 2, CBM_T_SEQ)) return 0;
            while (!overflow && (n = readio(2, io, sizeof(io))) > 0) {
                for (i = 0; i < n; ++i) {
                    c = io[i];
                    if (c == 10 && prevcr) { prevcr = 0; continue; }
                    prevcr = c == 13;
                    if (c == 10) c = 13;
                    if (!editgrow(editlen + 1)) { overflow = 1; break; }
                    *editaddress(editlen++) = c == 13 ||
                        (c >= 32 && (c < 128 || c >= 160)) ? c : '.';
                }
            }
            channel_close(2);
            if (overflow || n < 0) {
                error(SYSOUT_FILE_TOO_LARGE_OR_UNREADABLE);
                if (editextra) memory_release(editextra);
                editextra = (MemoryBlock *)0;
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
    /* Petmate frame: light-blue rails, a 16-cell reverse title and a
     * bottom rail above the cyan status bar. Document rows own side rails. */
    memset((void *)screenbase, 64, 40);
    memset((void *)0xd800, 14, 40);
    POKE(screenbase, 112);
    POKE(screenbase + 39, 110);
    memset((void *)(screenbase + 12), 160, 16);
    memset((void *)0xd80c, 15, 16);
    memset((void *)(screenbase + 920), 64, 40);
    memset((void *)0xdb98, 14, 40);
    POKE(screenbase + 920, 109);
    POKE(screenbase + 959, 125);
    if (p1.name[0])
        uppername(p1.name, statusbuf);
    else
        strcpy(statusbuf, SYSOUT_UNTITLED);
    gotoxy((40 - strlen(statusbuf)) / 2, 0);
    screen_puts(statusbuf);
    bank_editstatus();
    ox = 26;
    outs(SYSOUT_RUN_STOP_QUIT);
    POKE(screenbase + 984, 221);
    editposition(editrownum + 1, editpos - editline + 1);
    screen_reverse(0);
    textcolor(fg);
}

/* Save the packed document exactly, including spaces and explicit CR endings.
 * Return nonzero only when the user chooses to continue editing. */
static __noinline unsigned char editsave(void)
{
    char original[17];
    unsigned int pos, filled;
    unsigned char r, approved = 0, suppress;
    int n;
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
    if (editspace(&p1, editlen) == 0)
        return yesno(SYSOUT_EDIT_DISK_FULL);
    for (;;) {
        errorlevel = 0;
        editprompt = 1;
        bank_editsaving();
        suppress = copysuppress;
        if (approved)
            copysuppress = 1;
        n = stagewrite(&p1, original);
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
                n = 1;
                for (pos = 0; pos < editlen; pos += filled) {
                    filled = editlen - pos;
                    if (filled > sizeof(io)) filled = sizeof(io);
                    editread(io, pos, filled);
                    if (channel_write(3, io, filled) != (int)filled) { n = -1; break; }
                }
                if (n < 0 && !p1.dev)
                    channel_abort(3);
                else
                    channel_close(3);
                cachevalid = 0;
                if (diskstatus(p1.dev, 1) >= 20)
                    n = -1;
                if (finishwrite(&p1, original, n >= 0)) {
                    errorlevel = 0;
                    return 0;
                }
                error(SYSOUT_WRITE_FAULT_ERR);
            } else
                finishwrite(&p1, original, 0);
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
    unsigned char savefg, savebg, savebd;
    unsigned char c, redraw;
    int i;
    clock_t blink;
    unsigned char visible, insertheld = 0, insertdown;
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
    view_top = 0;
    view_bottom = 24;
    savefg = fg;
    savebg = bg;
    savebd = bd;
    fg = 15;
    bg = bd = 6;
    colors();
    textcursor(0);
    caret_init();
    editframe();
    for (;;) {
        caret_show(1 + editpos - editline - editleft, editrownum - editviewrow + 1);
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
                    caret_show(1 + editpos - editline - editleft, editrownum - editviewrow + 1);
                else
                    caret_hide();
            }
        }
        caret_hide();
        if (c == CH_STOP) {
            if (!editsave())
                break;
            editprompt = 0;
            editframe();
            continue;
        }
        redraw = editkey(c);
        if (redraw >= 4) editscroll(redraw == 4);
        else if (redraw == 2) bank_renderedit();
        else if (redraw == 1)
            editdrawline(editline, editend(editline), editrownum - editviewrow + 1);
        else if (redraw == 3) {
            gotoxy(editpos - editline - editleft, editrownum - editviewrow + 1);
            displayc(c);
        }
        editposition(editrownum + 1, editpos - editline + 1);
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
    viewport(VIEW_RESTORE);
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
    /* Only the interactive prompt runs completion. It owns the command
     * paths until execution, and FILEIO waits for completion to end.
     * EDIT and COPY CON input must leave these buffers alone. */
    char *token = workspace, *lead = p1.dir;
    char prefix[17], shown[40];
    unsigned char mod, quoted;
    clock_t blink;
    unsigned char visible = 1, accept = 0, control, recall = mode == 1;
    /* Only the interactive prompt owns both scratch buffers. Recheck
     * elapsed time on the first quiet poll after a command or completion. */
    unsigned char hooks = recall && !editprompt ? resident_events : 0;
    if (hooks & TSR_PERIODIC) resident_delay = 0;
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
        /* At an empty prompt let a KEY subscriber see C= chords before
         * completion borrows the directory cache. A tap completes on release. */
        if (mod && !len && !comp && (hooks & TSR_KEY))
            oldmod = kbhit() || oldmod == 2 ? 2 : 1;
        if (recall && ((mod && !oldmod) || (!mod && oldmod == 1))) {
            oldmod = mod;
            if (hooks & TSR_PERIODIC) resident_delay = 0;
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
                if (!path(token, &p2)) {
                    dirty = 1;
                    continue;
                }
                strcpy(prefix, p2.name);
                lead[0] = 0;
                for (i = 0; token[i]; ++i)
                    if (token[i] == 0x5c || token[i] == ':') {
                        memcpy(lead, token, i + 1);
                        lead[i + 1] = 0;
                    }
                ci = 0;
                if (!host_device(p2.dev) && (!cachevalid || cachedev != p2.dev || !ram_equal(cachedir, p2.dir))) {
                    caret_hide();
                    /* Successful directory reads are silent: keep this row. */
                    ox = 0;
                    oy = y;
                    if (!location_list(p2.dev, p2.dir)) {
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
            if (host_device(p2.dev)) {
                caret_hide();
                if (host_complete(&p2, prefix, &ci) &&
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
        else if (kbhit()) {
            c = getch();
            if ((hooks & TSR_KEY) && c != CH_STOP && c != CH_ENTER) {
                workspace[157] = PEEK(197);
                workspace[158] = (PEEK(653) & 7) | (!len && !comp ? 128 : 0);
                workspace[159] = c;
                resident_service(TSR_KEY);
                c = workspace[159];
                if (!c) continue;
            }
        } else {
            c = recall && !editprompt ? bank_controlkey() : 0;
            if (!c) {
                /* Check again after each callback, including queued input.
                 * Never borrow the editor's live line or completion cache. */
                if ((resident_events & TSR_PENDING) && (hooks & TSR_FILEIO) &&
                    !len && !comp && !mod) {
                    /* Keep sprite DMA out of KERNAL IEC transfers, just as
                     * for foreground commands and filename completion. */
                    caret_hide();
                    resident_service(TSR_FILEIO);
                    if (visible) caret_show(x + pos - view, y);
                } else if ((hooks & TSR_PERIODIC) &&
                    (unsigned char)(PEEK(162) - resident_tick) >= resident_delay)
                    resident_service(TSR_PERIODIC);
                continue;
            }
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

/* Pending native output is separate from the live stream during loading. */
unsigned char previous_status, native_redirect, native_destination, native_append;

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
    unsigned char quote = 0, append = 0, helping, kind, modifies = 0, native = 0;
    int id, i;
    aborted = 0;
    previous_status = errorlevel;
    errorlevel = 0;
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
    /* Implicit programs own /? themselves. RUN /? remains shell help. */
    if (id < 0) helping = 0;
    if (id < 0 || (id == 19 && !helping && argc > 1)) {
        /* Defer the decision until lookup has selected a file. A drive
         * change never enters the loader and cannot own a stream. */
        end = args[id == 19];
        i = strlen(end);
        native = i && end[i - 1] != ':';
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
    if (!native && !helping && (!can_redirect(id, kind) || (modifies && kind == OUTPUT_FILE))) {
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
    if (native) {
        /* The loader claims the destination only after closing the PRG. */
        native_redirect = 1;
        native_destination = kind;
        native_append = append;
        executecommand(s);
        native_redirect = 0;
    } else if (output_open(kind, append)) {
        executecommand(s);
        output_finish();
    }
}

#pragma code(code)
#pragma data(data)

#pragma optimize(pop)
