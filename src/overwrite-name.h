#ifndef MCS_OVERWRITE_NAME_H
#define MCS_OVERWRITE_NAME_H

/* base and avoid must not alias p->name. Keep the destination's length so
 * temporary names also fit DOS C: requests already at their 40-byte limit.
 * Callers select the destination directory first; retain its cache between probes. */
static unsigned char spare_name(Path *p, const char *base, const char *avoid)
{
    unsigned int i, suffix;
    unsigned char length = strlen(base), digit;
    int found;
    if (!length)
        return 0;
    /* 36 one-character choices, followed by 36 * 36 two-character choices. */
    for (i = 0; i < (length > 1 ? 1332U : 36U); ++i) {
        strcpy(p->name, base);
        suffix = i;
        if (i >= 36) {
            suffix -= 36;
            digit = suffix / 36;
            p->name[length - 2] = digit < 10 ? '0' + digit : 'a' + digit - 10;
            suffix %= 36;
        }
        digit = suffix;
        p->name[length - 1] = digit < 10 ? '0' + digit : 'a' + digit - 10;
        if (!strcmp(p->name, base) || (avoid && !strcmp(p->name, avoid)))
            continue;
        found = findfile(p);
        if (found < 0)
            return found == -1;
    }
    error(SYSOUT_COPY_NOT_COMPLETED);
    return 0;
}

#endif
