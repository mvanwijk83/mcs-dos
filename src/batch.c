/* Bounded batch interpreter. Never execute shell commands while holding parser
 * scratch: return one RAM command to the main loop, then resume from offsets. */
#include "core.h"
#pragma code(batch_code)
#pragma data(batch_data)
char batchtext[BATCHTEXT + 1];
unsigned char batchraw[(BATCHTEXT + 7) / 8];
unsigned char batchparam[10], batchdepth, batchio;
BatchFrame batchframes[BATCHDEPTH];
char batchargs[LINE];
#pragma bss(bss)
BatchLoop batchloops[BATCHLOOPS];

static unsigned int spaces(unsigned int p, unsigned int end)
{
    while (p < end && (batchtext[p] == ' ' || batchtext[p] == 9)) ++p;
    return p;
}

static unsigned char keyword(unsigned int p, unsigned int end, const char *word)
{
    unsigned char n = strlen(word);
    return p + n <= end && !strnicmp(batchtext + p, word, n) &&
        (p + n == end || batchtext[p + n] == ' ' || batchtext[p + n] == 9 || batchtext[p + n] == '(');
}

/* Comment lines may contain unmatched quotes and parentheses. */
static unsigned char comment(const char *s, unsigned int p, unsigned int end)
{
    while (p < end && (s[p] == ' ' || s[p] == 9 || s[p] == '@')) ++p;
    return p < end && (s[p] == ':' || (p + 3 <= end && !strnicmp(s + p, "REM", 3) &&
        (p + 3 == end || s[p + 3] == ' ' || s[p + 3] == 9 || s[p + 3] == 13 || s[p + 3] == 10)));
}

static unsigned char batch_error(const char *message)
{
    if (message) error(message);
    if (!message && batching && batchstop)
        batchcheck();
    else
        batching = 0;
    batchdepth = 0;
    memset(batchloops, 0, sizeof(batchloops));
    return 0;
}

__noinline void bank_batch_reset(void)
{
    batchdepth = 0;
    memset(batchloops, 0, sizeof(batchloops));
    memset(batchparam, 0, sizeof(batchparam));
    batchargs[0] = 0;
    /* AUTOEXEC has no invocation line. */
    strcpy(batchargs + 1, p1.name);
    batchparam[0] = 1;
}

/* Save original spelling and quotes, independently of generic slash/switch
 * tokenization. Offset zero denotes an absent argument. */
__noinline void bank_batch_parameters(unsigned char implicit)
{
    char *s, *start;
    unsigned char quote, i = 0;
    strcpy(batchargs, line);
    s = batchargs;
    while (*s == ' ' || *s == '@') ++s;
    if (!implicit) {
        while (*s && *s != ' ') ++s;
        while (*s == ' ') ++s;
    }
    memset(batchparam, 0, sizeof(batchparam));
    while (*s && i < 10) {
        start = s;
        quote = 0;
        while (*s && (quote || (*s != ' ' && *s != 9))) {
            if (*s == '"') quote ^= 1;
            ++s;
        }
        batchparam[i++] = start - batchargs;
        if (*s) *s++ = 0;
        while (*s == ' ' || *s == 9) ++s;
    }
    /* A valid first token can start at byte zero; the parameter count is
     * implicit in its guaranteed presence. Missing arguments use byte 127. */
    while (i < 10) batchparam[i++] = LINE - 1;
    batchargs[LINE - 1] = 0;
}

/* Return the byte after a matching ')' or zero for unbalanced input. */
static unsigned int closing(unsigned int p, unsigned int end)
{
    unsigned int depth = 0, start = p;
    unsigned char quote = 0, c, ignored = 0;
    for (; p < end; ++p) {
        c = batchtext[p];
        if (p > start && (batchtext[p - 1] == 13 || batchtext[p - 1] == 10))
            ignored = comment(batchtext, p, end);
        if (ignored) continue;
        if (c == '^' && p + 1 < end) { ++p; continue; }
        if (c == '"') quote ^= 1;
        if (quote) continue;
        if (c == '(') ++depth;
        if (c == ')' && !--depth) return p + 1;
    }
    return 0;
}

static unsigned char push(unsigned int start, unsigned int end, unsigned char loop)
{
    BatchFrame *f;
    if (batchdepth == BATCHDEPTH) return batch_error("Batch nesting too deep");
    f = &batchframes[batchdepth++];
    f->pos = f->body = start;
    f->end = end;
    f->loop = loop;
    return 1;
}

__noinline void bank_batch_begin(void)
{
    batchdepth = 0;
    memset(batchloops, 0, sizeof(batchloops));
    push(0, strlen(batchtext), 0);
}

/* Read a complete logical statement before expanding any of it. A block's
 * environment values are consequently frozen until that statement finishes.
 * Return 0 for EOF, 1 for a statement, and 2 for a fatal error. */
static unsigned char load_statement(void)
{
    unsigned int start, n, depth;
    unsigned char quote, c, compound;
    while (batchpos < batchlen) {
        start = batchpos;
        while (batchpos < batchlen && (batch[batchpos] == 13 || batch[batchpos] == 10)) ++batchpos;
        start = batchpos;
        while (start < batchlen && (batch[start] == ' ' || batch[start] == 9)) ++start;
        if (start == batchlen) break;
        if (batch[start] == ':') {
            while (batchpos < batchlen && batch[batchpos] != 13 && batch[batchpos] != 10) ++batchpos;
            continue;
        }
        depth = 0; quote = 0;
        n = start + (batch[start] == '@');
        while (n < batchlen && (batch[n] == ' ' || batch[n] == 9)) ++n;
        compound = (!strnicmp(batch + n, "IF ", 3) || !strnicmp(batch + n, "IF\t", 3) ||
                    !strnicmp(batch + n, "FOR ", 4) || !strnicmp(batch + n, "FOR\t", 4) || batch[n] == '%');
        c = comment(batch, batchpos, batchlen);
        for (; batchpos < batchlen; ++batchpos) {
            unsigned char ch = batch[batchpos];
            /* Ordinary command text keeps its existing quoting/parenthesis
             * rules. Only compound statements require structural collection. */
            if (!compound) {
                if (ch == 13 || ch == 10) break;
                continue;
            }
            if (batchpos > start && (batch[batchpos - 1] == 13 || batch[batchpos - 1] == 10))
                c = comment(batch, batchpos, batchlen);
            if (c) {
                if ((ch == 13 || ch == 10) && !depth) break;
                continue;
            }
            if (ch == '^' && batchpos + 1 < batchlen) { ++batchpos; continue; }
            if (ch == '"') quote ^= 1;
            if (!quote && !c) {
                if (ch == '(') ++depth;
                if (ch == ')') {
                    if (!depth) {
                        batch_error(SYSOUT_SYNTAX_ERR);
                        return 2;
                    }
                    --depth;
                }
            }
            if ((ch == 13 || ch == 10) && !depth) break;
        }
        n = batchpos - start;
        if (depth || quote) {
            batch_error(SYSOUT_SYNTAX_ERR);
            return 2;
        }
        if (!shell_expand(batch + start, n, batchtext, sizeof(batchtext))) {
            batch_error(SYSOUT_BATCH_CMD_TOO_LONG);
            return 2;
        }
        bank_batch_begin();
        return 1;
    }
    batching = 0;
    return 0;
}

static unsigned char number(unsigned int *pos, unsigned int end, unsigned char *value)
{
    unsigned int p = *pos, v = 0;
    const char *s;
    while (p < end && batchtext[p] != ' ' && batchtext[p] != 9) ++p;
    if (!batch_leaf(*pos, p)) return 0;
    s = line;
    if (*s < '0' || *s > '9') return 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + *s++ - '0';
        if (v > 255) return 0;
    }
    if (*s) return 0;
    *pos = spaces(p, end);
    *value = v;
    return 1;
}

/* A predicate must not report missing files or disturb the previous status.
 * Stream metadata through existing channels, without allocating another cache
 * or retaining pointers into the command/FOR workspaces. DOS 6 tests files;
 * directories and partition entries do not satisfy EXIST. */
#define EXIST_CHANNEL 4 /* Cartridge channels are 0..5; host streams also accept 4. */
static unsigned char file_exists(void)
{
    HostCursor cursor;
    struct DirectoryEntry entry;
    unsigned char found = 0, host, quiet = optionalheader, saved = errorlevel;
    /* A new interactive predicate must not inherit a previous command's
     * RUN/STOP flag; interruptions during this probe are handled below. */
    aborted = 0;
    if (!args[0][0]) goto finished;
    optionalheader = 1;
    batchio = 1;
    if (!path(args[0], &p1) || !p1.name[0]) goto finished;
    host = host_device(p1.dev);
    if (host) {
        if (!host_open(&p1, &cursor, EXIST_CHANNEL, 1)) goto finished;
    } else {
        if (drivemodel(p1.dev, 0) == DRIVE_1571 && !drivemode(p1.dev, 1)) goto finished;
        if (!location_select(p1.dev, p1.dir)) goto finished;
        if (directory_open(EXIST_CHANNEL, p1.dev) || directory_read(EXIST_CHANNEL, &entry)) {
            channel_close(EXIST_CHANNEL);
            goto finished;
        }
    }
    while (!(host ? host_next(&cursor, &entry) : directory_read(EXIST_CHANNEL, &entry))) {
        if (stop()) break;
        if (entry.type >= CBM_T_SEQ && entry.type <= CBM_T_REL && match(p1.name, entry.name)) {
            found = 1;
            break;
        }
    }
    if (!host || !cursor.done) channel_close(EXIST_CHANNEL);
finished:
    optionalheader = quiet;
    errorlevel = saved;
    return found;
}

static unsigned char conditional(unsigned int p, unsigned int end)
{
    unsigned int lhs, rhs, a, b, after, yesend, no = end, noend = end;
    unsigned char negate = 0, value, result, quote = 0;
    char left[LINE];
    p = spaces(p, end);
    if (keyword(p, end, "NOT")) { negate = 1; p = spaces(p + 3, end); }
    if (keyword(p, end, "ERRORLEVEL")) {
        p = spaces(p + 10, end);
        if (!number(&p, end, &value)) return batch_error(SYSOUT_SYNTAX_ERR);
        result = errorlevel >= value;
    } else if (keyword(p, end, "EXIST")) {
        lhs = p = spaces(p + 5, end);
        while (p < end && (quote || (batchtext[p] != ' ' && batchtext[p] != 9))) {
            if (batchtext[p] == '"') quote ^= 1;
            ++p;
        }
        if (quote || p == lhs) return batch_error(SYSOUT_SYNTAX_ERR);
        if (!batch_leaf(lhs, p)) return batch_error(SYSOUT_BATCH_CMD_TOO_LONG);
        if (!tokenize(line) || argc != 1) return batch_error(SYSOUT_SYNTAX_ERR);
        result = file_exists();
        if (batchstop || aborted) return batch_error(0);
        p = spaces(p, end);
    } else {
        lhs = p;
        while (p + 1 < end) {
            if (batchtext[p] == '"') quote ^= 1;
            if (!quote && batchtext[p] == '=' && batchtext[p + 1] == '=') break;
            ++p;
        }
        if (p + 1 >= end || quote) return batch_error(SYSOUT_SYNTAX_ERR);
        a = p;
        while (a > lhs && (batchtext[a - 1] == ' ' || batchtext[a - 1] == 9)) --a;
        rhs = p = spaces(p + 2, end);
        while (p < end && (quote || (batchtext[p] != ' ' && batchtext[p] != 9))) {
            if (batchtext[p] == '"') quote ^= 1;
            ++p;
        }
        b = p;
        if (quote || lhs == a || rhs == b) return batch_error(SYSOUT_SYNTAX_ERR);
        if (!batch_leaf(lhs, a)) return batch_error(SYSOUT_BATCH_CMD_TOO_LONG);
        strcpy(left, line);
        if (!batch_leaf(rhs, b)) return batch_error(SYSOUT_BATCH_CMD_TOO_LONG);
        result = !strcmp(left, line);
        p = spaces(p, end);
    }
    if (p == end) return batch_error(SYSOUT_SYNTAX_ERR);
    if (batchtext[p] == '(') {
        after = closing(p, end);
        if (!after) return batch_error(SYSOUT_SYNTAX_ERR);
        yesend = after - 1;
        ++p;
        after = spaces(after, end);
        if (after < end) {
            if (!keyword(after, end, "ELSE")) return batch_error(SYSOUT_SYNTAX_ERR);
            no = spaces(after + 4, end);
            noend = end;
            if (no == end) return batch_error(SYSOUT_SYNTAX_ERR);
            if (batchtext[no] == '(') {
                after = closing(no, end);
                if (!after || spaces(after, end) != end) return batch_error(SYSOUT_SYNTAX_ERR);
                ++no; noend = after - 1;
            }
        }
    } else {
        /* CMD hands an ungrouped command its complete remaining text. ECHO,
         * for example, prints a following ELSE literally; a nested IF owns
         * any ELSE associated with its own parenthesized branch. */
        yesend = end;
    }
    return (result != negate) ? push(p, yesend, 0) : no < noend ? push(no, noend, 0) : 1;
}

static unsigned char for_command(unsigned int p, unsigned int end)
{
    unsigned int set, after;
    unsigned char variable, slot, result;
    BatchLoop *loop;
    p = spaces(p, end);
    if (p + 2 > end || batchtext[p] != FORMARK || !isalpha(batchtext[p + 1]))
        return batch_error(SYSOUT_SYNTAX_ERR);
    variable = batchtext[p + 1];
    p = spaces(p + 2, end);
    if (!keyword(p, end, "IN")) return batch_error(SYSOUT_SYNTAX_ERR);
    p = spaces(p + 2, end);
    if (p == end || batchtext[p] != '(') return batch_error(SYSOUT_SYNTAX_ERR);
    set = p + 1;
    after = closing(p, end);
    if (!after) return batch_error(SYSOUT_SYNTAX_ERR);
    p = spaces(after, end);
    if (!keyword(p, end, "DO")) return batch_error(SYSOUT_SYNTAX_ERR);
    p = spaces(p + 2, end);
    if (p == end) return batch_error(SYSOUT_SYNTAX_ERR);
    for (slot = 0; slot < BATCHLOOPS && batchloops[slot].active; ++slot) ;
    if (slot == BATCHLOOPS) return batch_error("Too many nested FOR commands");
    loop = &batchloops[slot];
    memset(loop, 0, sizeof(*loop));
    loop->active = 1;
    loop->variable = variable;
    loop->next = set;
    loop->end = after - 1;
    if (batchtext[p] == '(') {
        after = closing(p, end);
        if (!after || spaces(after, end) != end) return batch_error(SYSOUT_SYNTAX_ERR);
        ++p; end = after - 1;
    }
    result = batch_for_next(slot);
    if (result == 2) return batch_error(0);
    if (!result) { loop->active = 0; return 1; }
    return push(p, end, slot + 1);
}

static unsigned char jump(unsigned int p, unsigned int end)
{
    unsigned int scan, stop, limit, n;
    unsigned char round;
    char label[9];
    /* DOS ignores GOTO outside a batch file. */
    if (!batching) return 1;
    if (!batch_leaf(p, end)) return batch_error(SYSOUT_SYNTAX_ERR);
    p = 0;
    while (line[p] == ' ') ++p;
    if (!line[p]) return batch_error(SYSOUT_SYNTAX_ERR);
    n = 0;
    while (line[p] && line[p] != ' ' && line[p] != 9 && line[p] != ';' && line[p] != '=') {
        if (n < 8) label[n++] = line[p];
        ++p;
    }
    label[n] = 0;
    /* Search from the next source line and wrap once, matching DOS duplicate
     * label behavior without a resident label index. */
    for (round = 0; round < 2; ++round) {
      scan = round ? 0 : batchpos;
      limit = round ? batchpos : batchlen;
      while (scan < limit) {
        stop = scan;
        while (scan < batchlen && batch[scan] != 13 && batch[scan] != 10) ++scan;
        p = stop;
        while (p < scan && (batch[p] == ' ' || batch[p] == 9)) ++p;
        if (p < scan && batch[p++] == ':') {
            stop = p;
            while (p < scan && batch[p] != ' ' && batch[p] != 9 && batch[p] != ';' && batch[p] != '=') ++p;
            if ((p - stop < 8 ? p - stop : 8) == n && !strnicmp(batch + stop, label, n)) {
                batchpos = scan;
                batchdepth = 0;
                memset(batchloops, 0, sizeof(batchloops));
                return 1;
            }
        }
        while (scan < batchlen && (batch[scan] == 13 || batch[scan] == 10)) ++scan;
      }
    }
    return batch_error("Label not found");
}

__noinline unsigned char bank_batch_next(void)
{
    BatchFrame *f;
    unsigned int p, end, next, depth;
    unsigned char quote, c, value, quiet, result;
    while (1) {
        if (!batchdepth) {
            if (!batching) return 0;
            result = load_statement();
            if (result != 1) {
                if (!result && batch_return()) continue;
                return 0;
            }
        }
        if (stop()) { batchcheck(); if (!batching) { batchdepth = 0; return 0; } }
        f = &batchframes[batchdepth - 1];
        p = spaces(f->pos, f->end);
        while (p < f->end && (batchtext[p] == 13 || batchtext[p] == 10)) p = spaces(p + 1, f->end);
        if (p == f->end) {
            if (f->loop) {
                result = batch_for_next(f->loop - 1);
                if (result == 2) return batch_error(0);
                if (result) { f->pos = f->body; continue; }
            }
            if (f->loop) batchloops[f->loop - 1].active = 0;
            --batchdepth;
            continue;
        }
        end = p; quote = 0; depth = 0;
        next = spaces(p + (batchtext[p] == '@'), f->end);
        c = comment(batchtext, p, f->end) ||
            (!keyword(next, f->end, "IF") && !keyword(next, f->end, "FOR"));
        while (end < f->end) {
            unsigned char ch = batchtext[end];
            if (end > p && (batchtext[end - 1] == 13 || batchtext[end - 1] == 10))
                c = comment(batchtext, end, f->end);
            if (c) {
                if ((ch == 13 || ch == 10) && !depth) break;
                ++end; continue;
            }
            if (ch == '^' && end + 1 < f->end) { end += 2; continue; }
            if (ch == '"') quote ^= 1;
            if (!quote && !c) {
                if (ch == '(') ++depth;
                if (ch == ')') {
                    if (!depth) return batch_error(SYSOUT_SYNTAX_ERR);
                    --depth;
                }
            }
            if ((ch == 13 || ch == 10) && !depth) break;
            ++end;
        }
        if (quote || depth) return batch_error(SYSOUT_SYNTAX_ERR);
        f->pos = end;
        while (end > p && (batchtext[end - 1] == ' ' || batchtext[end - 1] == 9)) --end;
        quiet = batchtext[p] == '@';
        if (quiet) p = spaces(p + 1, end);
        if (p == end || batchtext[p] == ':') continue;
        /* REM > file is an empty producer. A > inside comment text is inert. */
        if (keyword(p, end, "REM")) {
            next = spaces(p + 3, end);
            if (next == end || batchtext[next] != '>') continue;
        }
        /* Help belongs to ordinary dispatch, including batch-only commands. */
        next = p;
        while (next < end && batchtext[next] != ' ') ++next;
        next = spaces(next, end);
        if (end - next == 2 && !strncmp(batchtext + next, "/?", 2)) goto dispatch_leaf;
        if (keyword(p, end, "IF")) { if (!conditional(p + 2, end)) return 0; continue; }
        if (keyword(p, end, "FOR")) { if (!for_command(p + 3, end)) return 0; continue; }
        if (keyword(p, end, "GOTO")) { if (!jump(spaces(p + 4, end), end)) return 0; continue; }
        if (keyword(p, end, "EXIT")) {
            if (!batching) continue;
            next = spaces(p + 4, end);
            result = keyword(next, end, "/B");
            if (result) next = spaces(next + 2, end);
            if (next < end) {
                if (!number(&next, end, &value) || next != end)
                    return batch_error(SYSOUT_SYNTAX_ERR);
                errorlevel = value;
            }
            if (result && batch_return()) continue;
            batching = batchdepth = 0;
            memset(batchloops, 0, sizeof(batchloops));
            return 0;
        }
dispatch_leaf:
        if (!batch_leaf(p, end)) return batch_error(SYSOUT_BATCH_CMD_TOO_LONG);
        if (batching && echoon && !quiet) {
            showprompt(); say(line);
        }
        return 1;
    }
}
