/* Recoverable disk replacement. No command may retain an open writer across
 * these calls. Spare files are always in the destination's selected directory. */
#include "core.h"
#pragma code(overwrite_code)
#pragma data(overwrite_data)

static unsigned char spare_name(Path *p, unsigned char shortname)
{
    unsigned char i;
    int found;
    for (i = 0; i < 100; ++i) {
        if (shortname) {
            if (i == 36) break;
            p->name[0] = i < 10 ? '0' + i : 'a' + i - 10;
            p->name[1] = 0;
        } else
            snprintf(p->name, sizeof(p->name), "mcs%02u.tmp", (unsigned int)i);
        cachevalid = 0;
        found = findfile(p);
        if (found < 0)
            return found == -1;
    }
    error(SYSOUT_COPY_NOT_COMPLETED);
    return 0;
}

static unsigned char rename_file(unsigned char dev, const char *from, const char *to)
{
    snprintf(diskcmd, sizeof(diskcmd), "r0:%s=%s", to, from);
    return command(dev, diskcmd);
}

__noinline int bank_stagewrite(Path *p, char *original)
{
    original[0] = 0;
    /* CBM R uses '=' as a separator and cannot publish this exact name. */
    if (p->dev && strchr(p->name, '=')) {
        error(SYSOUT_INVALID_DEST);
        return 0;
    }
    if (!approvewrite(p))
        return 0;
    if (!p->dev)
        return 1;
    strcpy(original, p->name);
    /* Never lengthen a DOS C: request already at its 40-byte limit. */
    if (spare_name(p, strlen(original) < 9))
        return 1;
    strcpy(p->name, original);
    return 0;
}

/* Keep the old file under a spare name until the new name is published. If
 * rollback also fails, retain BOTH spare files and print their recovery names.
 * A power loss can leave spare files; never delete them merely because they exist. */
__noinline int bank_finishwrite(Path *p, const char *original, unsigned char ok)
{
    char staged[17], backup[17];
    int found;
    unsigned char result = 0;
    if (!p->dev)
        return ok;
    strcpy(staged, p->name);
    if (!location_file(p->dev, p->dir))
        goto restore_path;
    if (!ok)
        goto discard;
    strcpy(p->name, original);
    cachevalid = 0;
    found = findfile(p);
    if (found == -2)
        goto restore_path;
    if (found == -1) {
        result = rename_file(p->dev, staged, original);
        if (!result) goto discard;
        goto restore_path;
    }
    if (!deletable(p) || !spare_name(p, 0))
        goto discard;
    strcpy(backup, p->name);
    if (rename_file(p->dev, original, backup)) {
        if (rename_file(p->dev, staged, original)) {
            /* Report failed cleanup, retaining MOVE's source as well as the
             * published replacement and recoverable original backup. */
            result = scratch(p);
            goto restore_path;
        }
        if (!rename_file(p->dev, backup, original)) {
            print(SYSOUT_COPY_CON_RECOVER, backup, staged);
            goto restore_path;
        }
    }
discard:
    strcpy(p->name, staged);
    scratch(p);
restore_path:
    strcpy(p->name, original);
    cachevalid = 0;
    return result;
}
