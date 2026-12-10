#include "core.h"
#pragma code(storage_code)
#pragma data(storage_data)

/* CMD ROM identifiers documented by Maurice Randall / Doug Cotton and
 * Todd S. Elliott: https://codebase64.net/doku.php?id=base:detect_drives_on_iec_bus
 * Adapt the two-byte probe to our existing channel ownership, not its scanner. */
unsigned char cmd_model(unsigned char dev)
{
    unsigned char lfn = statuschannel(dev), signature[2];
    const unsigned char probe[7] = {'m', '-', 'r', 0xa4, 0xfe, 2, 13};
    if (!lfn)
        return 0;
    POKE(144, 0);
    if (channel_write(lfn, probe, 7) != 7 || channel_read(lfn, signature, 2) != 2)
        return 0;
    if (signature[1] != 'd')
        return 0;
    return signature[0] == 'h' ? DRIVE_CMD_HD : signature[0] == 'f' ? DRIVE_CMD_FD : 0;
}

/* G-P is binary: NUL and CR may occur anywhere in its 30 data bytes. Always
 * append CR to the request (notably for partition 13) and consume all 31 bytes.
 * number=255 queries the current partition, number=0 the system partition.
 * Protocol: CMD FD-Series User's Manual, "Getting Partition Information";
 * the HD uses the same response layout. */
unsigned char cmd_partition(unsigned char dev, unsigned char number, PartitionInfo *info)
{
    unsigned char request[5] = {'g', '-', 'p', 0, 13}, response[31], i;
    unsigned char lfn = statuschannel(dev);
    request[3] = number;
    POKE(144, 0);
    if (!lfn || channel_write(lfn, request, 5) != 5 ||
        channel_read(lfn, response, 31) != 31 || response[30] != 13 ||
        (number != 255 && response[2] != number)) {
        error(SYSOUT_PARTITION_INFO_FAILED);
        return 0;
    }
    info->type = response[0];
    /* Initial partition-capable SoftIEC releases put the native type in the
     * reserved byte. Accept that layout only for the verified UCI device. */
    if (!info->type && response[1] == 1 && ultimatebase &&
        PEEK(ultimatebase + 1) == 0xc9 && PEEK(ultimatebase - 1) == dev)
        info->type = 1;
    info->number = response[2];
    memcpy(info->name, response + 3, 16);
    info->name[16] = 0;
    for (i = 16; i && ((unsigned char)info->name[i - 1] == 160 || info->name[i - 1] == ' '); --i)
        info->name[i - 1] = 0;
    info->bytes = (((unsigned long)response[27] << 16) |
                   ((unsigned long)response[28] << 8) | response[29]) * 512;
    return 1;
}

/* Only CBM emulation partitions expose geometries understood by disk.c. */
void cmd_geometry(unsigned char dev, unsigned char report, unsigned char *geometry)
{
    PartitionInfo info;
    *geometry = 0;
    if (!cmd_partition(dev, 255, &info))
        return;
    if (info.type >= 2 && info.type <= 4)
        *geometry = info.type - 1;
    else if (report)
        error(SYSOUT_UNSUPPORTED_DISK_FORMAT);
}

/* Read the partition directory's own end marker, rather than treating it as
 * the ordinary free-block footer. Keep partition names and numbers together. */
__noinline unsigned char cmd_root(unsigned char dev)
{
    struct DirectoryEntry ent;
    unsigned char r;
    unsigned int number, i, j;
    count = 0;
    cachevalid = 0;
    if (!dos_partopen(dev, 2))
        return 0;
    strcpy(volume, SYSOUT_PARTITIONS_VOLUME);
    while (!(r = dos_partition(2, &ent))) {
        number = ent.size;
        if (!number || number > 254)
            continue;
        if (count == MAXFILES)
            goto failed;
        strcpy(directory_entries[count].name, ent.name);
        directory_entries[count].blocks = number;
        directory_locks[count >> 3] &= ~(1 << (count & 7));
        directory_entries[count++].type = CBM_T_DIR;
    }
    if (r != 2) goto failed;
    channel_close(2);
    /* Unsafe or ambiguous names remain accessible through their numeric alias. */
    for (i = 0; i < count; ++i) {
        unsigned char alias = !directory_entries[i].name[0] ||
            strpbrk(directory_entries[i].name, "\\:,\"*?/@") ||
            !strcmp(directory_entries[i].name, ".") || !strcmp(directory_entries[i].name, "..");
        for (j = 0; j < count; ++j)
            if (i != j && !strcmp(directory_entries[i].name, directory_entries[j].name)) {
                alias = 1;
                snprintf(directory_entries[j].name, 17, "@%u", directory_entries[j].blocks);
            }
        if (alias)
            snprintf(directory_entries[i].name, 17, "@%u", directory_entries[i].blocks);
    }
    freeblocks = 0;
    cachedev = dev;
    cachedir[0] = 0;
    cachevalid = 1;
    return 1;
failed:
    channel_close(2);
    error(SYSOUT_ERR_READING_BANK_DIR);
    return 0;
}

/* Resolve a displayed partition name or reserved @number alias. Partition zero
 * remains system storage and is never addressable through the virtual root. */
__noinline unsigned char cmd_lookup(unsigned char dev, const char *name, PartitionInfo *info)
{
    unsigned char result = dos_partfind(dev, name, info, 0);
    if (result == 2) error(SYSOUT_PARTITION_NOT_FOUND);
    return result == 1;
}

#pragma code(code)
#pragma data(data)
