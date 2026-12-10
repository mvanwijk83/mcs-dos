/* CMD DOS wire protocol shared by CMD HD/FD, SD2IEC and partitioned SoftIEC.
 * Transport ownership and filesystem policy remain with their backends. */
#include "core.h"
#pragma code(host_code)
#pragma data(host_data)

/* $=P ends with two zero bytes, without an ordinary free-block footer. */
__noinline unsigned char bank_dos_partition(unsigned char lfn, struct DirectoryEntry *entry)
{
    unsigned char h[2], c, quoted = 0, n = 0;
    if (channel_read(lfn, h, 2) != 2)
        return 1;
    if (!h[0] && !h[1])
        return 2;
    if (channel_read(lfn, h, 2) != 2)
        return 1;
    entry->size = h[0] | ((unsigned int)h[1] << 8);
    do {
        if (channel_read(lfn, &c, 1) != 1)
            return 1;
        if (c == '"') quoted = !quoted;
        else if (quoted && n < 16) entry->name[n++] = c;
    } while (c);
    while (n && (entry->name[n-1] == ' ' || (unsigned char)entry->name[n-1] == 160)) --n;
    entry->name[n] = 0;
    entry->type = CBM_T_DIR; entry->access = CBM_A_RO; entry->remainder = 1;
    return 0;
}

/* Open in the selected physical directory. Selection itself may use this
 * reader, so opening must never trigger another location change. */
unsigned char dos_begin(unsigned char dev, unsigned char lfn, const char *request)
{
    struct DirectoryEntry header;
    unsigned char address[2];
    if (!channel_open(lfn, dev, 0, request)) {
        channel_buffer(lfn, 1);
        if (channel_read(lfn, address, 2) == 2 && !directory_read(lfn, &header))
            return 1;
    }
    channel_close(lfn);
    error(SYSOUT_ERR_READING_BANK_DIR);
    return 0;
}

__noinline unsigned char bank_dos_partopen(unsigned char dev, unsigned char lfn)
{
    return dos_begin(dev, lfn, "$=p");
}

/* 1=found, 2=absent, 0=protocol failure. Keeping absence separate lets modern
 * SoftIEC discover storage in its wrapper without emitting a premature error.
 * fold selects host name matching; CMD names retain exact PETSCII spelling. */
__noinline unsigned char bank_dos_partfind(unsigned char dev, const char *name,
                                         PartitionInfo *info, unsigned char fold)
{
    struct DirectoryEntry entry;
    unsigned char number = 0, r;
    unsigned int value = 0;
    const char *s = name + 1;
    /* Oscar64 must materialize the result on every failure epilogue. */
    static volatile unsigned char result;
    result = 2;
    if (name[0] == '@') {
        if (!*s) goto finished;
        while (isdigit(*s)) {
            value = value * 10 + *s++ - '0';
            if (value > 254) goto finished;
        }
        if (*s || !value) goto finished;
        number = value;
    } else {
        if (!*name || (!fold && (strpbrk(name, "\\:,\"*?/@") ||
            !strcmp(name, ".") || !strcmp(name, "..")))) goto finished;
        result = 0;
        if (!dos_begin(dev, 6, "$=p")) goto finished;
        while (!(r = bank_dos_partition(6, &entry)))
            if (entry.size && entry.size <= 254 &&
                !(fold ? stricmp(entry.name, name) : strcmp(entry.name, name))) {
                if (number) {
                    channel_close(6);
                    error(fold ? SYSOUT_AMBIGUOUS_PARTITION : SYSOUT_PARTITION_NOT_FOUND);
                    goto finished;
                }
                number = entry.size;
            }
        channel_close(6);
        if (r != 2) { error(SYSOUT_ERR_READING_BANK_DIR); goto finished; }
        result = 2;
        if (!number) goto finished;
    }
    result = 0;
    if (!partition_info(dev, number, info)) goto finished;
    result = info->type && info->type != 255 ? 1 : 2;
finished:
    return result;
}

/* Callers already resolved and validated the target. CMD verifies G-P(255);
 * host implementations need only CP and retain their own current-root rules. */
__noinline unsigned char bank_dos_partselect(unsigned char dev, PartitionInfo *info,
                                           unsigned char verify)
{
    unsigned char number = info->number;
    char request[8];
    cachevalid = 0;
    snprintf(request, sizeof(request), "cp%u", number);
    if (!command(dev, request)) return 0;
    if (verify) {
        if (!partition_info(dev, 255, info)) return 0;
        if (info->number != number) {
            error(SYSOUT_PARTITION_SELECT_FAILED);
            return 0;
        }
    }
    return 1;
}

#pragma code(code)
#pragma data(data)
