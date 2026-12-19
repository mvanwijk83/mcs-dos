/* Both shell and native queries use the navigation bank. Native string queries use
 * the existing mappings without probing or changing any devices. */
/* Append one normalized component. Dot and parent syntax never reaches DOS. */
static unsigned char appendpart(char *dst, const char *part)
{
    char *last;
    unsigned int n = strlen(dst), size = strlen(part);
    if (!size || !strcmp(part, "."))
        return 1;
    if (!strcmp(part, "..")) {
        last = strrchr(dst, 0x5c);
        if (last)
            *last = 0;
        else
            *dst = 0;
        return 1;
    }
    if (n + (n != 0) + size + 1 >= PATHSIZE) {
        error(SYSOUT_PATH_TOO_LONG);
        return 0;
    }
    if (n) {
        dst[n++] = 0x5c;
        dst[n] = 0;
    }
    strcat(dst, part);
    return 1;
}

/* Parse DOS paths without changing the working directory. The final component
 * is kept separately for wildcard matching and native 16-byte OPEN names. */
static __noinline unsigned char parse_path(const char *s, Path *p, unsigned char probe)
{
    unsigned int device = 0, n;
    const char *q = s;
    char component[17];
    unsigned char trailing;
    if (reserved_device(s)) {
        error(SYSOUT_INVALID_FILE_NAME);
        return 0;
    }
    p->dev = drive;
    p->name[0] = 0;
    if (toupper(s[0]) >= 'A' && toupper(s[0]) <= 'W' && s[1] == ':') {
        p->dev = toupper(s[0]) - 'A' + 8;
        s += 2;
    } else {
        while (isdigit(*q)) {
            device = device * 10 + *q++ - '0';
            if (device > 30)
                break;
        }
        if (*q == ':' && q > s) {
            if (device && (device < 8 || device > 30)) {
                error(SYSOUT_INVALID_DRIVE_SPEC);
                return 0;
            }
            p->dev = device;
            s = q + 1;
        }
    }
    if (probe) subst_check(p->dev);
    subst_cwd(p->dev, p->dir);
    if ((unsigned char)*s == 0x5c) {
        p->dir[0] = 0;
        ++s;
    }
    trailing = !*s;
    while (*s) {
        n = 0;
        while (*s && (unsigned char)*s != 0x5c) {
            if (n == 16) {
                error(SYSOUT_FILE_NAME_TOO_LONG);
                return 0;
            }
            if (*s == ':' || *s == ',' || *s == '"') {
                error(SYSOUT_INVALID_FILE_NAME);
                return 0;
            }
            component[n++] = *s++;
        }
        component[n] = 0;

        if (*s || !strcmp(component, ".") || !strcmp(component, "..")) {
            if (strpbrk(component, "*?")) {
                error(SYSOUT_INVALID_FILE_NAME);
                return 0;
            }
            if (!appendpart(p->dir, component))
                return 0;
        } else
            strcpy(p->name, component);
        trailing = !!*s;
        if (*s)
            ++s;
    }
    if (trailing)
        p->name[0] = 0;
    if (strlen(p->dir) + strlen(p->name) + (p->dir[0] && p->name[0]) + 1 >= PATHSIZE) {
        error(SYSOUT_PATH_TOO_LONG);
        return 0;
    }
    return 1;
}
