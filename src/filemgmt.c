/* Directory-based file commands. There is one shared directory cache, so
 * reading another device replaces it; retain names rather than stale indices. */
#include "core.h"
#pragma code(filemgmt_code)
#pragma data(filemgmt_data)
__noinline unsigned char bank_directory(unsigned char dev);
__noinline int bank_findfile(const Path *p);
__noinline int bank_preparewrite(const Path *p);
__noinline unsigned char bank_openreadtype(const Path *p, unsigned char lfn, unsigned char type);
__noinline unsigned char bank_openread(const Path *p, unsigned char lfn);
__noinline int bank_openwrite(const Path *p, unsigned char type);
__noinline unsigned char bank_scratch(const Path *p);
__noinline unsigned char bank_diroption(const char *s, unsigned char *flags);
__noinline unsigned char bank_dirdefaults(const char *s, unsigned char *flags);
__noinline int bank_dircompare(unsigned int a, unsigned int b, unsigned char flags);
__noinline void bank_dircmd(void);
__noinline void bank_copycmd(unsigned char moving);
__noinline int bank_deletable(const Path *p);
__noinline void bank_delcmd(void);
__noinline void bank_attribcmd(void);
__noinline void bank_concatcmd(void);
__noinline void bank_renamecmd(void);
static int write_target(const Path *p);
static unsigned char transfer_parent(const Path *p);

#pragma code(ultdir_code)
#pragma data(ultdir_data)
/* Native filters borrow the idle second Path; parent paths remain DOS paths. */
static unsigned char dirpath(const char *text, unsigned char native)
{
    const char *leaf = strrchr(text, 0x5c);
    unsigned int prefix;
    if (!native) return path(text, &p1);
    if (!leaf) leaf = strchr(text, ':');
    leaf = leaf ? leaf + 1 : text;
    prefix = leaf - text;
    memcpy(io, text, prefix); io[prefix] = 0;
    if (!path(io, &p1)) return 0;
    if ((drivemodel(p1.dev, 0) != DRIVE_SOFTIEC && drivemodel(p1.dev, 0) != DRIVE_SOFTIEC_PART)) return path(text, &p1);
    if (strlen(leaf) <= 16 && !strpbrk(leaf, ",\"/")) {
        if (!path(text, &p1)) return 0;
        path_directory(&p1);
        strcpy(p2.dir, p1.name[0] ? p1.name : "*");
    } else {
        if (strlen(leaf) >= sizeof(p2.dir) || strpbrk(leaf, ":\"/")) { error(SYSOUT_INVALID_FILE_NAME); return 0; }
        strcpy(p2.dir, leaf); strcpy(p1.name, "*");
    }
    return 1;
}

/* Compare cached entries without disturbing physical directory order.
 *
 * Compare cached directory entries for sorting; return negative, zero or positive.
 *
 * a: First entry index.
 * b: Second entry index.
 * flags: DIR sort flags, including reverse order. */
__noinline int bank_dircompare(unsigned int a, unsigned int b, unsigned char flags)
{
    int result = 0;
    if (flags & 16)
        result = strcmp(imagetype(directory_entries[a].name, directory_entries[a].type),
                        imagetype(directory_entries[b].name, directory_entries[b].type));
    else if (flags & 32) {
        unsigned int left = DIR_AMOUNT(p1.dev, directory_entries, a);
        unsigned int right = DIR_AMOUNT(p1.dev, directory_entries, b);
        if (left != right) result = left < right ? -1 : 1;
    }
    if (!result)
        result = strcmp(directory_entries[a].name, directory_entries[b].name);
    return flags & 64 ? -result : result;
}

/* Parse DIR options, build a bounded directory order, and print the selected listing. */
__noinline void bank_dircmd(void)
{
    unsigned char bare = 0, lower = 0, sort = 0, wide = 0, col = 0, recursive = 0;
    unsigned int i, j, total = 0, dirs = 0, tmp;
    unsigned int *order = (unsigned int *)workspace;
    unsigned int usedsize = 0;
    char shown[17];
    unsigned char flags = 0, explicit = 0, filter = 255, type, soft, headerlines = 5, native = 0;
    char *defaults = envready ? envget("DIRCMD") : (char *)0;
    for (i = 1; i < argc; ++i)
        if (args[i][0] == '/')
            explicit = 1;
    if (defaults) {
        native = bank_dirdefaults(defaults, &flags) & 2;
        if (explicit) { flags = 0; dir_dates = 0; }
    }
    if (!path("", &p1))
        return;
    strcpy(p2.dir, "*");
    for (i = 1; i < argc; ++i) {
        if (args[i][0] == '/') {
            if (toupper(args[i][1]) == 'T' && args[i][2] && !args[i][3]) {
                type = toupper(args[i][2]);
                if (type == 'I')
                    type = DIR_IMAGES;
                else if (type == 'P')
                    type = CBM_T_PRG;
                else if (type == 'S')
                    type = CBM_T_SEQ;
                else if (type == 'U')
                    type = CBM_T_USR;
                else if (type == 'R')
                    type = CBM_T_REL;
                else if (type == 'D')
                    type = CBM_T_DEL;
                else {
                    error(SYSOUT_INVALID_SWITCH);
                    return;
                }

                filter = (filter == 255 ? 0 : filter & 224) | type;
            } else if (toupper(args[i][1]) == 'A') {
                const char *attr = args[i] + 2;
                unsigned char selection = 0;
                if (*attr == '-') {
                    selection = DIR_ATTR_NOT;
                    ++attr;
                }
                if (toupper(*attr) == 'D')
                    selection |= DIR_ATTR_D;
                else if (toupper(*attr) == 'L')
                    selection |= DIR_ATTR_L;
                else if (*attr || selection) {
                    error(SYSOUT_INVALID_SWITCH);
                    return;
                }
                if (*attr && *++attr) {
                    error(SYSOUT_INVALID_SWITCH);
                    return;
                }
                filter = (filter & DIR_TYPE_MASK) | selection;
                if (filter == DIR_TYPE_MASK)
                    filter = 255;
            } else if (!stricmp(args[i], "/N"))
                native = 1;
            else if (!stricmp(args[i], "/S"))
                recursive = 1;
            else if (!bank_diroption(args[i], &flags)) {
                error(SYSOUT_INVALID_SWITCH);
                return;
            }
        }
    }
    for (i = 1; i < argc; ++i)
        if (args[i][0] != '/' && !dirpath(args[i], native)) return;
    bare = flags & 1;
    lower = flags & 2;
    sort = flags & 4;
    wide = flags & 8;
    if (bare || wide || native || recursive) dir_dates = 0;
    if (!mount_guard(&p1)) return;
    path_directory(&p1);
    if (!p1.name[0])
        strcpy(p1.name, "*");
    if (native && (drivemodel(p1.dev, 0) == DRIVE_SOFTIEC || drivemodel(p1.dev, 0) == DRIVE_SOFTIEC_PART)) {
        if (flags & (1 | 8)) { error(SYSOUT_INVALID_SWITCH); return; }
        host_dir(flags, filter, HOST_DIR_NATIVE | recursive); return;
    }
    if (host_device(p1.dev)) {
        host_dir(flags, filter, recursive);
        return;
    }
    if (recursive) {
        dirwalk(flags, filter);
        return;
    }
    if (!location_list(p1.dev, p1.dir))
        return;
    soft = location_root(p1.dev, p1.dir) || host_device(p1.dev);
    if (!bare) {
        if (!location_root(p1.dev, p1.dir))
            volumeheader(p1.logical);
        if (!p1.dev)
            --headerlines;
        headerlines += partitionheader(p1.dev);
        pathdisplay(&p1, io);
        print(SYSOUT_DIR_HEADER, drivename(p1.logical), 0x5c, io);
    }
    /* Sort an index rather than the shared entries, preserving lookup and completion order. */
    for (i = 0; i < count; ++i)
        order[i] = i;
    if (sort)
        for (i = 1; i < count; ++i) {
            tmp = order[i];
            j = i;
            while (j > 0 && bank_dircompare(order[j - 1], tmp, flags) > 0) {
                order[j] = order[j - 1];
                --j;
            }
            order[j] = tmp;
        }
    pagelines = headerlines;
    /* These are display entries, never cached files or traversal targets. */
    if (*pathdir(&p1) && DIR_MATCH(filter, ".", CBM_T_DIR, CBM_A_RW)) {
        for (j = 0; j < 2; ++j) {
            const char *dot = j ? ".." : ".";
            if (!match(p1.name, dot))
                continue;
            ++dirs;
            if (bare)
                say(dot);
            else if (wide) {
                print(SYSOUT_DIR_WIDE_ENTRY, dot);
                ++col;
                if (col == 2) {
                    newline();
                    col = 0;
                }
            } else {
                print(SYSOUT_DIR_SUBDIR_ENTRY, dot);
                newline();
            }
        }
    }
    for (i = 0; i < count; ++i) {
        j = order[i];
        if (!DIR_MATCH(filter, directory_entries[j].name, directory_entries[j].type,
                       DIR_ACCESS(j)) ||
            !match(p1.name, directory_entries[j].name))
            continue;
        if (directory_entries[j].type == CBM_T_DIR)
            ++dirs;
        else {
            ++total;
            usedsize += DIR_AMOUNT(p1.dev, directory_entries, j);
        }
        if (lower)
            strcpy(shown, directory_entries[j].name);
        else
            uppername(directory_entries[j].name, shown);
        if (bare)
            say(shown);
        else if (wide) {
            print(SYSOUT_DIR_WIDE_ENTRY, shown);
            if (++col == 2) {
                newline();
                col = 0;
            }
        } else
            direntry(j, shown, soft);
        if ((!wide || bare || !col) && !page())
            break;
    }
    if (col)
        newline();
    if (!bare && !aborted)
        dirfooter(total, dirs, usedsize, soft);
}

#pragma code(filemgmt_code)
#pragma data(filemgmt_data)
#include "overwrite-name.h"
/* COPY CON defers approval until input ends; its existing original and staged
 * file are excluded by the directory lookup when choosing the recovery name. */
static unsigned char console_temp(Path *p)
{
    return spare_name(p, p2.name, (const char *)0);
}

/* Rename an exact file in the directory already selected by COPY CON. */
static unsigned char console_rename(const char *from, const char *to)
{
    snprintf(diskcmd, sizeof(diskcmd), "r0:%s=%s", to, from);
    return command(p2.dev, diskcmd);
}

/* Publish the staged file. Keep the original under a spare name until the
 * new file is in place, and restore it if publication fails. */
static unsigned char console_replace(void)
{
    char staged[17], backup[17];
    strcpy(staged, p1.name);
    if (!bank_deletable(&p2) || !console_temp(&p1)) {
        strcpy(p1.name, staged);
        bank_scratch(&p1);
        return 0;
    }
    strcpy(backup, p1.name);
    if (console_rename(p2.name, backup)) {
        if (console_rename(staged, p2.name))
            return bank_scratch(&p1);
        if (!console_rename(backup, p2.name)) {
            print(SYSOUT_COPY_CON_RECOVER, backup, staged);
            return 0;
        }
    }
    strcpy(p1.name, staged);
    bank_scratch(&p1);
    return 0;
}

/* Start writing a long entry. Only an existing disk file needs a staging
 * name because cartridge writers remain unpublished until close. */
static const Path *console_spill(unsigned char replacing)
{
    const Path *out = &p2;
    if (replacing && p2.dev) {
        if (strchr(p2.name, '=')) {
            error(SYSOUT_INVALID_DEST);
            return 0;
        }
        p1 = p2;
        if (!console_temp(&p1))
            return 0;
        out = &p1;
    }
    return bank_openwrite(out, CBM_T_SEQ) ? out : (const Path *)0;
}

/* Discard an open, unpublished or failed console copy. */
static void console_discard(const Path *out)
{
    if (!out->dev)
        channel_abort(3);
    else {
        channel_close(3);
        bank_scratch(out);
    }
    cachevalid = 0;
}

/* Keep short entries in the editor workspace. Stream longer entries in
 * chunks and defer overwrite confirmation until RUN/STOP. */
static void copy_console(const char *destination)
{
    unsigned char more, device;
    unsigned int size, used = 0;
    int found;
    const Path *out = 0;
    if (!destination) {
        error(SYSOUT_SYNTAX_COPY_CON);
        return;
    }
    device = reserved_device(destination);
    if (device) {
        error(device == DEVICE_CON ? SYSOUT_FILE_COPY_ON_SELF :
              SYSOUT_INVALID_FILE_NAME);
        return;
    }
    if (!path(destination, &p2) || !transfer_parent(&p2) ||
        (found = write_target(&p2)) == -2)
        return;
    do {
        more = input(line, LINE, INPUT_COPY_CON);
        size = strlen(line);
        if (!more && !size)
            break;
        line[size++] = 13;
        if (size > sizeof(workspace) - used) {
            if (!out && !(out = console_spill(found >= 0)))
                return;
            if (channel_write(3, workspace, used) != (int)used)
                goto write_failed;
            used = 0;
        }
        memcpy(workspace + used, line, size);
        used += size;
    } while (more);
    if (found >= 0 && !copysuppress && !yesno(SYSOUT_OVERWRITE_FILE)) {
        if (out)
            console_discard(out);
        return;
    }
    if (!out) {
        /* Short console input deserves the same staging as spilled input. */
        out = console_spill(found >= 0);
        if (!out)
            return;
    }
    if (used && channel_write(3, workspace, used) != (int)used)
        goto write_failed;
    channel_close(3);
    cachevalid = 0;
    if (diskstatus(p2.dev, 1) >= 20) {
        if (out == &p1)
            bank_scratch(out);
        return;
    }
    if (out != &p1 || console_replace())
        say(SYSOUT_ONE_FILE_COPIED);
    return;

write_failed:
    console_discard(out);
    error(SYSOUT_WRITE_FAULT_ERR);
}

/* Validate parents before probing destination names or changing any files.
 * Backend selection errors are replaced by one DOS path diagnostic. */
static unsigned char transfer_parent(const Path *p)
{
    unsigned char quiet = optionalheader, ok;
    optionalheader = 1;
    ok = location_select(p->dev, p->dir);
    optionalheader = quiet;
    if (!ok)
        error(SYSOUT_PATH_NOT_FOUND);
    return ok;
}

/* Execute COPY or MOVE, including wildcard expansion and concatenation handling.
 *
 * moving: Nonzero selects MOVE; zero selects COPY. */
__noinline void bank_copycmd(unsigned char moving)
{
    unsigned int i, limit, total = 0;
    int found;
    char *source = 0, *destination = 0;
    char pattern[17];
    char *defaults = envready ? envget("COPYCMD") : (char *)0;
    copysuppress = defaults && !stricmp(defaults, "/P");
    for (i = 1; i < argc; ++i) {
        if (!stricmp(args[i], "/P"))
            copysuppress = 1;
        else if (!stricmp(args[i], "/-P"))
            copysuppress = 0;
        else if (args[i][0] == '/' || (source && destination))
            break;
        else if (!source)
            source = args[i];
        else
            destination = args[i];
    }
    if (i < argc || !source || (!destination && (moving || strchr(source, '+')))) {
        error(moving ? SYSOUT_SYNTAX_MOVE : SYSOUT_SYNTAX_COPY);
        return;
    }
    if (!moving && reserved_device(source) == DEVICE_CON) {
        copy_console(destination);
        return;
    }
    if (!moving && destination && reserved_device(destination) == DEVICE_PRN) {
        args[1] = source;
        args[2] = destination;
        argc = 3;
        typecmd(1);
        return;
    }
    if (!destination) {
        /* Keep the default in RAM: path() switches ROM banks. */
        pattern[0] = 0;
        destination = pattern;
    }
    args[1] = source;
    args[2] = destination;
    if (!moving && strchr(source, '+')) {
        bank_concatcmd();
        return;
    }
    if (!path(source, &p1) || !path(destination, &p2))
        return;
    if (moving && subst_root(&p1)) { error(SYSOUT_INVALID_DEST); return; }
    if (!transfer_parent(&p1) || !transfer_parent(&p2))
        return;
    if (moving) {
        found = findfile(&p1);
        if (found == -2)
            return;
        if (found >= 0 && (directory_entries[found].type == CBM_T_DIR ||
                           directory_entries[found].type == CBM_T_CBM)) {
            /* REN consumes exactly two operands; prompt switches have already been parsed. */
            i = argc;
            argc = 3;
            renamecmd();
            argc = i;
            return;
        }
    }
    path_directory(&p2);
    /* A failed directory/partition probe must never become a filename target. */
    if (transfer_errors == 2)
        return;
    if (!moving && strpbrk(p1.name, "*?")) {
        if (host_device(p1.dev)) {
            host_wildcopy();
            return;
        }
        if (p2.name[0]) {
            error(SYSOUT_WILDCARDS_DEST_DRV);
            return;
        }
        if (sameplace(&p1, &p2)) {
            say(SYSOUT_FILE_COPY_ON_SELF);
            return;
        }
        strcpy(pattern, p1.name);
        if (!location_list(p1.dev, p1.dir))
            return;
        limit = count;
        /* Destination checks replace the shared bank_directory cache. Reload the
         * unchanged source before using the next source bank_directory index. */
        for (i = 0; i < limit && !aborted; ++i) {
            if (!cachevalid || cachedev != p1.dev || !ram_equal(cachedir, p1.dir))
                if (!location_list(p1.dev, p1.dir))
                    return;
            if (i >= count)
                break;
            if (!match(pattern, directory_entries[i].name))
                continue;
            if (directory_entries[i].type != CBM_T_PRG && directory_entries[i].type != CBM_T_SEQ &&
                directory_entries[i].type != CBM_T_USR && directory_entries[i].type != CBM_T_REL)
                continue;
            strcpy(p1.name, directory_entries[i].name);
            strcpy(p2.name, p1.name);
            if (!copyfile(0))
                return;
            ++total;
            if (stop())
                break;
        }
        if (!total && !aborted) {
            error(SYSOUT_FILE_NOT_FOUND);
            return;
        }
        print(SYSOUT_FILES_COPIED, total);
    } else if (copyfile(moving))
        say(moving ? SYSOUT_ONE_FILE_MOVED : SYSOUT_ONE_FILE_COPIED);
}

/* Check every match before scratching: DOS silently skips locked files.
 *
 * Check a file can be deleted; return zero for an unreadable or read-only file.
 *
 * p: Path or wildcard selection to inspect. */
__noinline int bank_deletable(const Path *p)
{
    struct DirectoryEntry ent;
    unsigned char r, model;
    char address[2];
    if (!mount_guard(p) || !location_file(p->dev, p->dir))
        return 0;
    /* Stock 1541 DOS can return just the exact entry. Keep wildcard and
     * other-backend enumeration unchanged, including DOS filter metacharacters. */
    model = drivemodel(p->dev, 0);
    if (p->name[0] && !strpbrk(p->name, "*?=:,") &&
        (model == DRIVE_1541 || model == DRIVE_1541II)) {
        snprintf(diskcmd, sizeof(diskcmd), "$0:%s", p->name);
        r = channel_open(2, p->dev, 0, diskcmd);
        if (!r && channel_read(2, address, 2) != 2)
            r = 1;
    } else
        r = directory_open(2, p->dev);
    if (r != 0) {
        channel_close(2);
        error(SYSOUT_DRIVE_NOT_READY);
        return 0;
    }
    r = directory_read(2, &ent);
    if (!r)
        while (!(r = directory_read(2, &ent))) {
            if (ent.type != CBM_T_DIR && ent.type != CBM_T_CBM &&
                ent.access == CBM_A_RO && match(p->name, ent.name)) {
                channel_close(2);
                error(SYSOUT_FILE_IS_LOCKED);
                return 0;
            }
        }
    channel_close(2);
    if (r != 2) {
        error(SYSOUT_ERR_READING_BANK_DIR);
        return 0;
    }
    return 1;
}

/* Expand DEL wildcards and confirm the complete selection before deleting files. */
__noinline void bank_delcmd(void)
{
    unsigned char i, suppress = 0;
    unsigned int entry, matches = 0;
    char *name = 0;
    char pattern[17], shown[17], request[24];
    char *defaults = envready ? envget("DELCMD") : (char *)0;
    suppress = defaults && !stricmp(defaults, "/P");
    for (i = 1; i < argc; ++i) {
        if (!stricmp(args[i], "/P"))
            suppress = 1;
        else if (!stricmp(args[i], "/-P"))
            suppress = 0;
        else if (args[i][0] == '/' || name)
            break;
        else
            name = args[i];
    }
    if (i < argc || !name || !path(name, &p1) || !p1.name[0]) {
        error(SYSOUT_SYNTAX_DEL);
        return;
    }
    if (!bank_deletable(&p1))
        return;
    if (!strpbrk(p1.name, "*?")) {
        int found = bank_findfile(&p1);
        if (found < 0)
            return;
        if (directory_entries[found].type == CBM_T_DIR || directory_entries[found].type == CBM_T_CBM) {
            error(SYSOUT_USE_RD_FOR_DIRECTORIES);
            return;
        }
    }
    if (strpbrk(p1.name, "*?")) {
        if (host_device(p1.dev)) {
            host_delete(suppress);
            return;
        }
        strcpy(pattern, p1.name);
        if (!location_list(p1.dev, p1.dir))
            return;
        /* Scratch invalidates the cache but does not replace its entries.
         * Keep this snapshot so deleted entries cannot shift later matches. */
        for (entry = 0; entry < count && !aborted; ++entry) {
            if (directory_entries[entry].type == CBM_T_DIR ||
                directory_entries[entry].type == CBM_T_CBM ||
                !match(pattern, directory_entries[entry].name))
                continue;
            ++matches;
            strcpy(p1.name, directory_entries[entry].name);
            uppername(p1.name, shown);
            snprintf(request, sizeof(request), SYSOUT_DELETE_FILE, shown);
            if ((suppress || yesno(request)) && !bank_scratch(&p1))
                return;
        }
        if (!matches)
            error(SYSOUT_FILE_NOT_FOUND);
        return;
    }
    if (suppress || yesno(SYSOUT_DELETE_THIS_FILE))
        bank_scratch(&p1);
}

/* Native lock bit: preserve every other directory byte.
 *
 * Display disk lock bits from directory metadata; mutations use raw entries. */
__noinline void bank_attribcmd(void)
{
    unsigned char a = 1, mode = 0, n, found = 0;
    unsigned int offset;
    char shown[17];
    if (argc > 1 && (!stricmp(args[1], "+L") || !stricmp(args[1], "-L"))) {
        mode = args[1][0] == '+' ? 1 : 2;
        ++a;
    }
    if (argc > a + 1 ||
        (argc > a && (args[a][0] == '/' || args[a][0] == '+' || args[a][0] == '-'))) {
        error(SYSOUT_INVALID_PARAM);
        return;
    }
    if (!path(argc > a ? args[a] : "", &p1))
        return;
    if (!p1.name[0])
        strcpy(p1.name, "*");
    if (host_device(p1.dev)) {
        error(SYSOUT_UNSUPPORTED_DRIVE_TYPE);
        return;
    }
    if (!p1.dev) {
        if (!bank_directory(0))
            return;
        for (offset = 0; offset < count; ++offset)
            if (match(p1.name, directory_entries[offset].name)) {
                found = 1;
                n = cart_attribute(directory_entries[offset].name, mode);
                if (diskstatus(0, 1) >= 20)
                    break;
                /* Swapping a disk with an open output file would write to the wrong disk. */
                if (!mode) {
                    uppername(directory_entries[offset].name, shown);
                    print(SYSOUT_ATTR_ENTRY, n ? 'L' : ' ', shown);
                }
            }
        cachevalid = 0;
        if (!found)
            error(SYSOUT_FILE_NOT_FOUND);
        return;
    }
    {
        unsigned int index = 0, limit;
        char pattern[17];
        unsigned char locked;
        strcpy(pattern, p1.name);
        if (!location_file(p1.dev, p1.dir) || !location_list(p1.dev, p1.dir))
            return;
        limit = count;
        while (index < limit && !aborted) {
            /* Display from one fresh directory snapshot, including its DOS
             * lock bits. Only mutations need to refresh after a prior write. */
            if (mode && (!location_list(p1.dev, p1.dir) || index >= count))
                break;
            strcpy(p1.name, directory_entries[index].name);
            n = directory_entries[index++].type;
            if ((n != CBM_T_PRG && n != CBM_T_SEQ && n != CBM_T_USR && n != CBM_T_REL) ||
                !match(pattern, p1.name))
                continue;
            found = 1;
            if (!mode) {
                locked = DIR_ACCESS(index - 1) == CBM_A_RO;
                uppername(p1.name, shown);
                print(SYSOUT_ATTR_ENTRY, locked ? 'L' : ' ', shown);
            } else {
                if (!fileentry(&p1))
                    return;
                if (mode == 1)
                    io[entryoffset + 2] |= 64;
                else
                    io[entryoffset + 2] &= 191;
                if (!rawopen(p1.dev))
                    return;
                n = blockio(p1.dev, entrytrack, entrysector, 1);
                channel_close(2);
                if (!n)
                    return;
                cachevalid = 0;
            }
            if (stop())
                break;
        }
        if (!found)
            error(SYSOUT_FILE_NOT_FOUND);
    }
}

/* Build a bounded device-side concatenation command from COPY arguments. */
__noinline void bank_concatcmd(void)
{
    unsigned char len, first = 1;
    char *source = args[1], *next;
    char request[41], original[17];
    if (!path(args[2], &p1) || !transfer_parent(&p1))
        return;
    if (!p1.name[0] || strpbrk(p1.name, "*?=@")) {
        error(SYSOUT_INVALID_DEST);
        return;
    }
    strcpy(request, "c0:");
    strcat(request, p1.name);
    strcat(request, "=");
    do {
        next = strchr(source, '+');
        if (next)
            *next++ = 0;
        if (!path(source, &p2) || !transfer_parent(&p2))
            return;
        if (!sameplace(&p1, &p2)) {
            error(SYSOUT_FILES_SAME_DISK);
            return;
        }
        if (!p2.name[0] || strpbrk(p2.name, "*?=")) {
            error(SYSOUT_INVALID_FILE_NAME);
            return;
        }
        if (!strcmp(p1.name, p2.name)) {
            say(SYSOUT_FILE_COPY_ON_SELF);
            return;
        }
        len = strlen(request);
        if (len + strlen(p2.name) + !first > 40) {
            error(SYSOUT_FILE_LIST_TOO_LONG);
            return;
        }
        if (!first)
            strcat(request, ",");
        strcat(request, p2.name);
        first = 0;
        source = next;
    } while (source);
    if (p1.dev) {
        if (!stagewrite(&p1, original)) return;
        /* Staging names never exceed the original destination's length. */
        next = strchr(request, '=');
        len = strlen(p1.name);
        memmove(request + 3 + len, next, strlen(next) + 1);
        memcpy(request + 3, p1.name, len);
        if (!finishwrite(&p1, original, command(p1.dev, request))) return;
    } else {
        if (!bank_preparewrite(&p1)) return;
        cachevalid = 0;
        if (cart_concat(request)) {
            error(SYSOUT_CRT_OP_FAILED);
            return;
        }
    }
    say(SYSOUT_ONE_FILE_COPIED);
}

/* Validate two paths and rename within one device, checking the destination first. */
#pragma code(volume_code)
#pragma data(volume_data)
__noinline void bank_renamecmd(void)
{
    int found;
    unsigned char native_directory, directory;
    if (argc != 3) {
        error(SYSOUT_SYNTAX_REN);
        return;
    }
    if (!path(args[1], &p1) || !path(args[2], &p2))
        return;
    if (subst_root(&p1)) { error(SYSOUT_INVALID_DEST); return; }
    if (reserved_device(p2.name)) {
        error(SYSOUT_INVALID_FILE_NAME);
        return;
    }
    if (!strchr(args[2], ':') && !strchr(args[2], 0x5c)) {
        p2.dev = p1.dev;
        p2.logical = p1.logical;
        strcpy(p2.dir, p1.dir);
    }
    if (!mount_guard(&p1) || !mount_guard(&p2)) return;
    if (!sameplace(&p1, &p2)) {
        error(SYSOUT_CANNOT_RENAME_ACROSS_DRIVES);
        return;
    }
    if (!strcmp(p1.name, p2.name))
        return;
    cachevalid = 0;
    found = findfile(&p1);
    if (found < 0) {
        error(SYSOUT_FILE_NOT_FOUND);
        return;
    }
    directory = directory_entries[found].type == CBM_T_DIR || directory_entries[found].type == CBM_T_CBM;
    native_directory = directory_entries[found].type == CBM_T_DIR && location_kind() == 1 && !mount_active(p1.dev);
    if (directory) {
        found = findfile(&p2);
        if (found >= 0) {
            error(SYSOUT_FILE_OR_DIRECTORY_EXISTS);
            return;
        }
        if (found == -2)
            return;
    } else if (!preparewrite(&p2))
        return;
    if (!location_file(p1.dev, p1.dir))
        return;
    if (directory && drivemodel(p1.dev, 0) == DRIVE_SOFTIEC) {
        softiec_rename(&p1, workspace);
        return;
    }
    snprintf(diskcmd, sizeof(diskcmd), "r0:%s=%s", p2.name, p1.name);
    if (command(p1.dev, diskcmd) && native_directory) {
        /* R updates the parent's entry; R-H updates the child's own header. */
        snprintf(diskcmd, sizeof(diskcmd), "r-h/%s/:%s", p2.name, p2.name);
        command(p1.dev, diskcmd);
    }
    return;
}

#pragma code(filemgmt_code)
#pragma data(filemgmt_data)
/* Replace the shared directory cache; publish it only after a complete successful read.
 *
 * dev: Device to enumerate; return nonzero on success. */
__noinline unsigned char bank_directory(unsigned char dev)
{
    struct DirectoryEntry ent;
    unsigned char r;
    count = 0;
    cachevalid = 0;
    cachedev = dev;
    freeblocks = 0;
    if (drivemodel(dev, 0) == DRIVE_1571 && !drivemode(dev, 1))
        return 0;
    if (directory_open(2, dev) != 0) {
        channel_close(2);
        error(SYSOUT_DRIVE_NOT_READY);
        return 0;
    }
    r = directory_read(2, &ent);
    if (r) {
        channel_close(2);
        error(SYSOUT_ERR_READING_BANK_DIR);
        return 0;
    }
    strcpy(volume, ent.name);
    while (!(r = directory_read(2, &ent))) {
        if (count == MAXFILES || (!dev && count == CART_DIR_LIMIT)) {
            channel_close(2);
            error(SYSOUT_DIR_TOO_LARGE);
            return 0;
        }
        strcpy(directory_entries[count].name, ent.name);
        directory_entries[count].blocks = ent.size;
        if (!dev) CART_LENGTH(directory_entries, count) = CART_DIR_BYTES;
        if (ent.access == CBM_A_RO)
            directory_locks[count >> 3] |= 1 << (count & 7);
        else
            directory_locks[count >> 3] &= ~(1 << (count & 7));
        directory_entries[count].type = ent.type == CBM_T_CBM && ent.size >= 120 &&
            !(ent.size % 40) ? CBM_T_DIR : ent.type;
        ++count;
    }
    if (!dev && r == 2) CART_LENGTH(directory_entries, CART_DIR_LIMIT) = CART_DIR_BYTES;
    channel_close(2);
    if (r != 2) {
        error(SYSOUT_ERR_READING_BANK_DIR);
        return 0;
    }
    /* Publish a cache only after the free-block footer confirms complete enumeration. */
    freeblocks = ent.size;
    cachevalid = 1;
    return 1;
}

/* Find an exact cached filename, refreshing the directory when needed.
 *
 * p: File path; return its index, -1 if absent, or -2 if directory reading fails. */
__noinline int bank_findfile(const Path *p)
{
    unsigned int i;
    /* A complete directory already identifies its backend. Re-probing
     * the drive for each suffix costs an IEC round trip even on a hit.
     * Streaming host searches never publish a complete cache. */
    if (!cachevalid || cachedev != p->dev || !ram_equal(cachedir, p->dir)) {
        if (host_device(p->dev))
            return host_find(p);
        if (!location_list(p->dev, p->dir))
            return -2;
    }
    for (i = 0; i < count; ++i)
        if (!strcmp(directory_entries[i].name, p->name))
            return i;
    return -1;
}

/* Resolve a writable file destination, returning -2 on validation failure. */
static int write_target(const Path *p)
{
    int i;
    if (reserved_device(p->name)) {
        error(SYSOUT_INVALID_FILE_NAME);
        return -2;
    }
    if (!mount_guard(p)) return -2;
    if (!p->name[0] || strchr(p->name, '*') || strchr(p->name, '?')) {
        error(SYSOUT_INVALID_DEST);
        return -2;
    }
    if (!location_file(p->dev, p->dir))
        return -2;
    cachevalid = 0;
    i = bank_findfile(p);
    if (i >= 0 && (directory_entries[i].type == CBM_T_DIR || directory_entries[i].type == CBM_T_CBM)) {
        error(SYSOUT_INVALID_DEST);
        return -2;
    }
    return i;
}

/* Validate and approve without deleting the original. */
__noinline int bank_approvewrite(const Path *p)
{
    int i = write_target(p);
    if (i == -2)
        return 0;
    if (i >= 0) {
        if (!copysuppress && !yesno(SYSOUT_OVERWRITE_FILE))
            return 0;
        if (editprompt)
            editsaving();
        /* write_target just refreshed this exact entry, including host_find's
         * single-entry lock bit. Reuse it instead of transferring another DIR. */
        if (DIR_ACCESS(i) == CBM_A_RO) {
            error(SYSOUT_FILE_IS_LOCKED);
            return 0;
        }
    }
    return i >= 0 ? 2 : 1;
}

/* Legacy DOS operations (REN/concatenation) still require an absent target.
 *
 * p: Exact destination path; return nonzero when writing may proceed. */
__noinline int bank_preparewrite(const Path *p)
{
    int approved = bank_approvewrite(p);
    if (approved == 2 && p->dev)
        return bank_scratch(p);
    return approved != 0;
}

/* Reuse metadata already obtained during this operation.
 *
 * Open a file using already-known metadata and clear its per-channel EOF state.
 *
 * p: Source path.
 * lfn: Logical file number to open.
 * type: Supported CBM_T_SEQ, CBM_T_PRG or CBM_T_USR type; return nonzero on success. */
__noinline unsigned char bank_openreadtype(const Path *p, unsigned char lfn, unsigned char type)
{
    char t = 's';
    if (type == CBM_T_PRG)
        t = 'p';
    else if (type == CBM_T_USR)
        t = 'u';
    else if (type != CBM_T_SEQ) {
        error(SYSOUT_UNSUPPORTED_FILE_TYPE);
        return 0;
    }
    if (!location_file(p->dev, p->dir))
        return 0;
    if (outputkind == OUTPUT_FILE && p->dev && p->dev == outputpath.dev &&
        strcmp(p->dir, outputpath.dir) &&
        location_kind() == 4)
        return raw_reader_open(p, lfn);
    rawreadmask &= ~(1 << lfn);
    snprintf(diskcmd, sizeof(diskcmd), "0:%s,%c,r", p->name, t);
    if (channel_open(lfn, p->dev, 2, diskcmd) != 0) {
        channel_close(lfn);
        error(SYSOUT_FILE_NOT_FOUND);
        return 0;
    }
    if (diskstatus(p->dev, 1) >= 20) {
        channel_close(lfn);
        return 0;
    }
    eof[lfn] = 0;
    return 1;
}

/* Look up the file type and open a read channel; return nonzero on success.
 *
 * p: Source path.
 * lfn: Logical file number to open. */
__noinline unsigned char bank_openread(const Path *p, unsigned char lfn)
{
    int i = bank_findfile(p);
    if (i < 0) {
        if (i == -1)
            error(SYSOUT_FILE_NOT_FOUND);
        return 0;
    }
    return bank_openreadtype(p, lfn, directory_entries[i].type);
}

/* Word-sized bank results avoid Oscar64 byte-return epilogue miscompilation.
 * Open the destination on logical file 3; replacement must already be approved.
 *
 * p: Destination path.
 * type: Commodore file type; bit 7 preserves source metadata for a copy and skips RTC
 * probing (which can evict an IEC command channel and close its live reader).
 * Return nonzero on success. */
__noinline int bank_openwrite(const Path *p, unsigned char type)
{
    char t = 's';
    if (!mount_guard(p)) return 0;
    if ((type & 127) == CBM_T_PRG)
        t = 'p';
    else if ((type & 127) == CBM_T_USR)
        t = 'u';
    if (!location_file(p->dev, p->dir))
        return 0;
    snprintf(diskcmd, sizeof(diskcmd), "0:%s,%c,w", p->name, t);
    if (channel_open(3, p->dev, 3, diskcmd) != 0) {
        channel_close(3);
        error(SYSOUT_WRITE_FAULT_ERR);
        return 0;
    }
    if (diskstatus(p->dev, 1) >= 20) {
        channel_close(3);
        return 0;
    }
    if (!p->dev && !(type & 128)) cart_touch(3);
    return 1;
}

/* Delete the specified native filename through its device command interface.
 *
 * p: Path to scratch; return nonzero on success. */
__noinline unsigned char bank_scratch(const Path *p)
{
    if (!mount_guard(p)) return 0;
    if (!location_file(p->dev, p->dir))
        return 0;
    snprintf(diskcmd, sizeof(diskcmd), "s0:%s", p->name);
    return command(p->dev, diskcmd);
}

/* Apply one DIR switch to the accumulated flags; return zero for an invalid switch.
 *
 * s: Terminated switch beginning with a slash.
 * flags: Input/output listing and sort flags. */
#pragma code(ultdir_code)
#pragma data(ultdir_data)
__noinline unsigned char bank_diroption(const char *s, unsigned char *flags)
{
    if (!stricmp(s, "/B"))
        *flags |= 1;
    else if (!stricmp(s, "/L"))
        *flags |= 2;
    else if (!stricmp(s, "/D"))
        dir_dates = 1;
    else if (!stricmp(s, "/C"))
        dir_dates = 2;
    else if (s[0] == '/' && toupper(s[1]) == 'O') {
        unsigned char mode = 4;
        s += 2;
        if (*s == '-') {
            mode |= 64;
            ++s;
        }
        if (toupper(*s) == 'N')
            ++s;
        else if (toupper(*s) == 'T') {
            mode |= 16;
            ++s;
        } else if (toupper(*s) == 'S') {
            mode |= 32;
            ++s;
        } else if (*s || (mode & 64))
            return 0;
        if (*s)
            return 0;
        *flags = (*flags & 11) | mode;
    } else if (!stricmp(s, "/W"))
        *flags |= 8;
    else if (stricmp(s, "/P") && stricmp(s, "/N"))
        return 0;
    return 1;
}

/* Parse the DIRCMD switch string into listing flags; return zero for invalid input.
 *
 * s: Terminated defaults, with optional spaces between switches.
 * flags: Input/output listing and sort flags. */
__noinline unsigned char bank_dirdefaults(const char *s, unsigned char *flags)
{
    char option[6];
    unsigned char n, result = 1;
    while (*s) {
        while (*s == ' ')
            ++s;
        if (!*s)
            break;
        n = 0;
        if (*s != '/')
            return 0;
        option[n++] = *s++;
        while (*s && *s != ' ' && *s != '/') {
            if (n == 5)
                return 0;
            option[n++] = *s++;
        }
        option[n] = 0;
        if (!bank_diroption(option, flags))
            return 0;
        if (!stricmp(option, "/N")) result |= 2;
    }
    return result;
}

#pragma code(code)
#pragma data(data)
