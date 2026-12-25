/* Shell-wide percent expansion and batch services in a separate ROM bank. */
#include "core.h"
#ifndef MCS_BUILD_NUMBER
#include "../build/easyflash/build-number.h"
#endif
#pragma code(expand_code)
#pragma data(expand_data)

static unsigned char append(char *dst, unsigned int *used, unsigned int capacity, const char *value)
{
    while (*value) {
        if (*used + 1 >= capacity) return 0;
        dst[(*used)++] = *value++;
    }
    return 1;
}

/* Share named lookup without invoking the batch parser from GETENV. */
enum { IO_BUSY = 3, IO_BLOCKED = 4 };
static __noinline const char *variable(const char *name, char *value, unsigned char saved,
    DateTime *dt, unsigned char *clockread)
{
    const char *v = "";
    if (!strcmp(name, "ERRORLEVEL")) {
        snprintf(value, PATHSIZE + 8, "%u", saved); v = value;
    } else if (!strcmp(name, "DRIVE")) v = (char *)drivename(drive);
    else if (!strcmp(name, "BOOTDRIVE")) v = drivename(startupdevice);
    else if (!strcmp(name, "COUNTRY")) v = locale_code;
    else if (!strcmp(name, "BUILD")) v = MCS_BUILD_NUMBER;
    else if (!strcmp(name, "CWD")) {
        value[0] = 0x5c;
        subst_cwd(drive, value + 1);
        v = value;
    } else if (!strcmp(name, "VER")) v = VERSION;
    else if (!strcmp(name, "CD")) {
        strcpy(value, drivename(drive)); strcat(value, ":\\");
        v = value + strlen(value);
        subst_cwd(drive, (char *)v);
        if (subst_find(drive)) uppername(v, (char *)v);
        else if (*clockread == IO_BUSY && *v == '@') { *clockread = IO_BLOCKED; return 0; }
        else displaypath(drive, v, (char *)v);
        v = value;
    } else if (!strcmp(name, "BOOTDATE") || !strcmp(name, "BOOTTIME")) {
        if (boot_time.year) {
            if (name[4] == 'D') date_format(&boot_time, value); else time_format(&boot_time, value);
            v = value;
        }
    } else if (!strcmp(name, "DATE") || !strcmp(name, "TIME")) {
        if (*clockread == IO_BUSY) { *clockread = IO_BLOCKED; return 0; }
        if (!*clockread) *clockread = clock_snapshot(dt) ? 1 : 2;
        if (*clockread == 1) {
            if (name[0] == 'D') date_format(dt, value); else time_format(dt, value);
            v = value;
        }
    } else {
        v = envget(name);
    }
    return v;
}

__noinline unsigned char bank_shell_expand(const char *src, unsigned int length, char *dst, unsigned int capacity)
{
    unsigned int p = 0, end, used = 0;
    unsigned char c, clockread = 0, saved = errorlevel;
    char name[11], value[PATHSIZE + 8];
    const char *v;
    DateTime dt;
    /* GETENV shares the gateway and local buffers. Device probes can
     * overwrite io. Return only RAM data and leave batchraw intact. */
    if (!src) {
        strcpy(name, io);
        clockread = length ? IO_BUSY : 0;
        v = variable(name, value, previous_status, &dt, &clockread);
        errorlevel = saved;
        if (!v) return clockread == IO_BLOCKED ? 8 : 2;
        strcpy(io, v);
        return 0;
    }
    memset(batchraw, 0, sizeof(batchraw));
    while (p < length) {
        c = src[p++];
        if (c == '%' && p < length) {
            c = src[p];
            if (c == '%' && p + 1 < length && isalpha(src[p + 1])) {
                if (used + 2 >= capacity) return 0;
                dst[used++] = FORMARK; dst[used++] = src[p + 1]; p += 2;
                continue;
            }
            if (c >= '0' && c <= '9') {
                v = batching ? batchargs + batchparam[c - '0'] : "";
                ++p;
            } else if (c == '%') {
                ++p; v = "%";
            } else {
                end = p;
                while (end < length && src[end] != '%' && src[end] != 13 && src[end] != 10) ++end;
                if (end == length || src[end] != '%') {
                    c = '%';
                    goto literal;
                }
                v = "";
                if (end - p <= 10) {
                    memcpy(name, src + p, end - p); name[end - p] = 0;
                    uppername(name, name);
                    v = variable(name, value, saved, &dt, &clockread);
                    if (!v) v = "";
                }
                p = end + 1;
            }
            if (!append(dst, &used, capacity, v)) return 0;
            continue;
        }
literal:
        if (used + 1 >= capacity) return 0;
        if (src == line && rawget(rawline, p - 1)) batchraw[used >> 3] |= 1 << (used & 7);
        dst[used++] = c;
    }
    dst[used] = 0;
    errorlevel = saved;
    return 1;
}

/* FOR replacements are deliberately later than ordinary percent expansion.
 * Caret-escaped output operators retain literal-byte provenance for execute(). */
__noinline unsigned char bank_batch_leaf(unsigned int begin, unsigned int end)
{
    unsigned int used = 0, start, mark;
    unsigned char c, i;
    const char *value;
    memset(rawline, 0, sizeof(rawline));
    while (begin < end) {
        unsigned char raw = batchraw[begin >> 3] & (1 << (begin & 7));
        c = batchtext[begin++];
        if (c == FORMARK && begin < end) {
            c = batchtext[begin++]; value = (const char *)0;
            for (i = BATCHLOOPS; i; --i)
                if (batchloops[i - 1].active && batchloops[i - 1].variable == c) {
                    value = batchloops[i - 1].value; break;
                }
            if (value) {
                start = used + strlen(value);
                if (start >= LINE) return 0;
                /* Mark before append changes used through its pointer. Oscar64
                 * can otherwise reload a saved pre-append position afterward. */
                if (batchloops[i - 1].wildcard) {
                    start -= batchloops[i - 1].quoted;
                    for (mark = used + batchloops[i - 1].prefix; mark < start; ++mark)
                        rawset(rawline, mark, 1);
                }
                if (!append(line, &used, LINE, value)) return 0;
                continue;
            }
            if (used + 2 >= LINE) return 0;
            line[used++] = '%';
        } else if (c == '^' && begin < end) {
            c = batchtext[begin++];
            rawset(rawline, used, 1);
        }
        if (used + 1 >= LINE) return 0;
        if (raw) rawset(rawline, used, 1);
        line[used++] = c;
    }
    line[used] = 0;
    return 1;
}

/* Wildcards enumerate files only. A command may overwrite the directory cache;
 * resume by name in a fixed resolved location, never by retained cache index. */
__noinline unsigned char bank_batch_for_next(unsigned char slot)
{
    BatchLoop *loop = &batchloops[slot];
    unsigned int p, start, n, i, best;
    unsigned char quote, saved = errorlevel;
    while (1) {
        if (loop->wildcard) {
            batchio = 1;
            if (!location_list(loop->location.dev, loop->location.dir)) return 2;
            best = count;
            for (i = 0; i < count; ++i) {
                if (directory_entries[i].type == CBM_T_DIR || directory_entries[i].type == CBM_T_CBM ||
                    directory_entries[i].type == CBM_T_DEL ||
                    (loop->started && strcmp(directory_entries[i].name, loop->last) <= 0) ||
                    !match(loop->location.name, directory_entries[i].name)) continue;
                if (best == count || strcmp(directory_entries[i].name, directory_entries[best].name) < 0) best = i;
            }
            if (best != count) {
                strcpy(loop->last, directory_entries[best].name);
                loop->started = 1;
                n = loop->prefix;
                if (n + strlen(loop->last) + loop->quoted >= LINE) {
                    error(SYSOUT_BATCH_CMD_TOO_LONG); return 2;
                }
                strcpy(loop->value + n, loop->last);
                n += strlen(loop->last);
                if (loop->quoted) loop->value[n++] = '"';
                loop->value[n] = 0;
                errorlevel = saved;
                return 1;
            }
            loop->wildcard = 0;
        }
        p = loop->next;
        while (p < loop->end && (batchtext[p] == ' ' || batchtext[p] == 9 ||
               batchtext[p] == 13 || batchtext[p] == 10)) ++p;
        if (p == loop->end) { errorlevel = saved; return 0; }
        start = p; quote = 0;
        while (p < loop->end && (quote || (batchtext[p] != ' ' && batchtext[p] != 9 &&
               batchtext[p] != 13 && batchtext[p] != 10))) {
            if (batchtext[p] == '"') quote ^= 1;
            ++p;
        }
        loop->next = p;
        if (quote || !batch_leaf(start, p)) { error(SYSOUT_SYNTAX_ERR); return 2; }
        if (!strpbrk(line, "*?")) {
            strcpy(loop->value, line);
            errorlevel = saved;
            return 1;
        }
        /* Remove enclosing quotes only for path resolution. */
        n = strlen(line);
        loop->quoted = n > 1 && line[0] == '"' && line[n - 1] == '"';
        if (loop->quoted) {
            line[n - 1] = 0; memmove(line, line + 1, n - 1);
        }
        batchio = 1;
        if (!path(line, &loop->location)) return 2;
        /* Preserve the supplied prefix instead of inventing an absolute path.
         * The resolved location remains separate from the displayed reference. */
        p = strlen(line);
        while (p && line[p - 1] != 0x5c && line[p - 1] != ':') --p;
        loop->prefix = p + loop->quoted;
        if (loop->quoted) loop->value[0] = '"';
        memcpy(loop->value + loop->quoted, line, p);
        loop->started = 0;
        loop->wildcard = 1;
    }
}

__noinline void bank_choicecmd(const char *text)
{
    char keys[LINE], prompt[LINE];
    unsigned char n = 2, hide = 0, sensitive = 0, i, c, quote = 0;
    strcpy(keys, "YN");
    while (*text == ' ' || *text == 9) ++text;
    while (*text == '/') {
        ++text; c = toupper(*text++);
        if (c == 'C') {
            if (*text == ':') ++text;
            n = 0;
            while (*text && *text != ' ' && *text != 9 && *text != '/') {
                if (n == LINE - 1) goto invalid;
                keys[n++] = *text++;
            }
            if (!n) goto invalid;
        } else if (c == 'N') hide = 1;
        else if (c == 'S') sensitive = 1;
        else goto invalid;
        if (*text && *text != ' ' && *text != 9 && *text != '/') goto invalid;
        while (*text == ' ' || *text == 9) ++text;
    }
    c = 0;
    while (*text) {
        if (*text == '"') { quote ^= 1; ++text; continue; }
        if (*text == '/' && !quote) goto invalid;
        if (c == LINE - 1) goto invalid;
        prompt[c++] = *text++;
    }
    if (quote) goto invalid;
    prompt[c] = 0;
    consoleout(prompt);
    if (!hide) {
        if (c) consoleout(" ");
        consoleout("[");
        for (i = 0; i < n; ++i) {
            if (i) consoleout(",");
            prompt[0] = sensitive ? keys[i] : toupper(keys[i]); prompt[1] = 0;
            consoleout(prompt);
        }
        consoleout("]?");
    }
    while (1) {
        c = getch();
        if (c == CH_STOP) { errorlevel = 0; consoleline(); return; }
        for (i = 0; i < n; ++i)
            if (sensitive ? c == keys[i] : toupper(c) == toupper(keys[i])) {
                prompt[0] = sensitive ? c : toupper(c); prompt[1] = 0;
                consoleout(prompt); consoleline(); errorlevel = i + 1; return;
            }
        shell_beep(200);
        /* BEEP polls RUN/STOP itself; do not lose an interruption consumed
         * during the warning tone while waiting for another choice key. */
        if (batchstop || aborted) { errorlevel = 0; consoleline(); return; }
    }
invalid:
    error(SYSOUT_SYNTAX_ERR);
    errorlevel = 255;
}
