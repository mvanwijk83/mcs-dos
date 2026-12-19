/* Recoverable disk replacement. No command may retain an open writer across
 * these calls. Spare files are always in the destination's selected directory. */
#include "core.h"
#pragma code(overwrite_code)
#pragma data(overwrite_data)

/* One replacement at a time, like p1/p2 and the channel writers. Reserve the
 * backup before opening a writer, using the same fresh directory as approval. */
static char reserved_backup[17];
#include "overwrite-name.h"

static unsigned char rename_file(unsigned char dev, const char *from, const char *to)
{
    snprintf(diskcmd, sizeof(diskcmd), "r0:%s=%s", to, from);
    return command(dev, diskcmd);
}

static unsigned char bank_stagewrite(Path *p, char *original)
{
    int approved;
    original[0] = 0;
    reserved_backup[0] = 0;
    /* CBM R uses '=' as a separator and cannot publish this exact name. */
    if (p->dev && strchr(p->name, '=')) {
        error(SYSOUT_INVALID_DEST);
        return 0;
    }
    approved = approvewrite(p);
    if (!approved)
        return 0;
    if (!p->dev)
        return 1;
    strcpy(original, p->name);
    if (approved == 2) {
        if (!spare_name(p, original, (const char *)0)) {
            strcpy(p->name, original);
            return 0;
        }
        strcpy(reserved_backup, p->name);
    }
    /* Both spare names are distinct from the final name and each other. */
    if (spare_name(p, original, reserved_backup))
        return 1;
    strcpy(p->name, original);
    return 0;
}

/* Keep the old file under a spare name until the new name is published. If
 * rollback also fails, retain BOTH spare files and print their recovery names.
 * A power loss can leave spare files; never delete them merely because they exist. */
static unsigned char bank_finishwrite(Path *p, const char *original, unsigned char ok)
{
    char staged[17];
    unsigned char result = 0;
    if (!p->dev)
        return ok;
    strcpy(staged, p->name);
    if (!location_file(p->dev, p->dir))
        goto restore_path;
    if (!ok)
        goto discard;
    strcpy(p->name, original);
    if (!reserved_backup[0]) {
        result = rename_file(p->dev, staged, original);
        if (!result) goto discard;
        goto restore_path;
    }
    if (!deletable(p))
        goto discard;
    strcpy(p->name, reserved_backup);
    if (rename_file(p->dev, original, reserved_backup)) {
        if (rename_file(p->dev, staged, original)) {
            /* Report failed cleanup, retaining MOVE's source as well as the
             * published replacement and recoverable original backup. */
            result = scratch(p);
            goto restore_path;
        }
        if (!rename_file(p->dev, reserved_backup, original)) {
            print(SYSOUT_COPY_CON_RECOVER, reserved_backup, staged);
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

/* Native files and COPY CON borrow only the spare-name search. Their
 * backup storage and approval/rollback rules belong to the caller. */
__noinline unsigned char bank_write_action(Path *p, char *name, const char *avoid, unsigned char action)
{
    if (action == WRITE_SPARE) return spare_name(p, name, avoid);
    if (action == WRITE_STAGE) return bank_stagewrite(p, name);
    return bank_finishwrite(p, name, action == WRITE_COMMIT);
}
