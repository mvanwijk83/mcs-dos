/* Keep outlining local: global -Oo leaks suffix trees in Oscar64 1.32.273. */
#pragma optimize(push)
#pragma optimize(outline)
/* Resident entry points for banked services. Keep the signatures explicit:
 * Oscar64 allocates a shared call stack and registers for these direct calls.
 * Each returning gate restores the caller's mapping, including nested calls. */
#include "core.h"
#include "ultimate.h"

/* Keep the saved mapping on the CPU stack: a C local held across the banked
 * call otherwise makes Oscar64 spill registers to its software stack in many
 * gates. Each balanced pair uses one CPU-stack byte, including nested gates.
 * $07F5 is BANK_CURRENT. Typed calls still expose the full call graph, and
 * bank_map changes the mapping with interrupts masked and leaves the
 * compiler's return registers in zero page intact across the pop. */
#define BANK_PUSH(bank) __asm { lda 0x07f5; pha; lda #0+bank; jsr bank_map }
#define BANK_POP() __asm { pla; jsr bank_map }

__noinline unsigned char bank_resident_move(unsigned int address, unsigned char id);
__noinline unsigned char resident_move(unsigned int address, unsigned char id)
{
    BANK_PUSH(BANK_RELOCATE);
    unsigned char result = bank_resident_move(address,id);
    BANK_POP();
    return result;
}

__noinline int bank_ultimate_service(UByte op);
__noinline int ultimate_service(UByte op)
{
    BANK_PUSH(BANK_ULTIMATE);
    int result = bank_ultimate_service(op);
    BANK_POP();
    return result;
}

__noinline void bank_uctrlcmd(void);
__noinline void uctrlcmd(void)
{
    BANK_PUSH(BANK_UCTRL);
    bank_uctrlcmd();
    BANK_POP();
}

__noinline unsigned char files_dispatch(unsigned char op);
__noinline unsigned char native_files(unsigned char op)
{
    BANK_PUSH(BANK_FILES);
    unsigned char result = files_dispatch(op);
    BANK_POP();
    return result;
}

/* The input is already normalized in io. The query never probes a device. */
__noinline unsigned char bank_query_path(void);
__noinline unsigned char query_path(void)
{
    BANK_PUSH(BANK_NAV);
    unsigned char result = bank_query_path();
    BANK_POP();
    return result;
}

__noinline unsigned char softiec_reply(unsigned char *data, unsigned int capacity,
                                      unsigned int *length, unsigned char *more);
__noinline unsigned char uci_reply(unsigned char *data, unsigned int capacity,
                                  unsigned int *length, unsigned char *more)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = softiec_reply(data, capacity, length, more);
    BANK_POP();
    return result;
}

__noinline void bank_resident_service(unsigned char operation);
__noinline void resident_service(unsigned char operation)
{
    BANK_PUSH(BANK_MEMORY);
    bank_resident_service(operation);
    BANK_POP();
}

__noinline void viewport(unsigned char op)
{
    BANK_PUSH(BANK_MEMORY);
    bank_viewport(op);
    BANK_POP();
}

__noinline void bank_caret_init(void);
__noinline void caret_init(void)
{
    BANK_PUSH(BANK_EDITOR);
    bank_caret_init();
    BANK_POP();
}

/* Allocator metadata and payloads are always RAM. Copy the only argument
 * which may point into the caller's ROM before selecting the memory bank. */
__noinline MemoryBlock *bank_memory_alloc(unsigned int size, const char *name, unsigned char kind);
__noinline MemoryBlock *memory_alloc(unsigned int size, const char *name, unsigned char kind)
{
    char text[17];
    strncpy(text, name, 16);
    text[16] = 0;
    BANK_PUSH(BANK_MEMORY);
    MemoryBlock *result = bank_memory_alloc(size, text, kind);
    BANK_POP();
    return result;
}

__noinline void bank_memory_release(MemoryBlock *block);
__noinline void memory_release(MemoryBlock *block)
{
    BANK_PUSH(BANK_MEMORY);
    bank_memory_release(block);
    BANK_POP();
}

__noinline unsigned int bank_memory_free(void);
__noinline unsigned int memory_free(void)
{
    BANK_PUSH(BANK_MEMORY);
    unsigned int result = bank_memory_free();
    BANK_POP();
    return result;
}

__noinline unsigned int bank_memory_largest(void);
__noinline unsigned int memory_largest(void)
{
    BANK_PUSH(BANK_MEMORY);
    unsigned int result = bank_memory_largest();
    BANK_POP();
    return result;
}

__noinline void bank_memory_shrink(MemoryBlock *block, unsigned int size);
__noinline void memory_shrink(MemoryBlock *block, unsigned int size)
{
    BANK_PUSH(BANK_MEMORY);
    bank_memory_shrink(block, size);
    BANK_POP();
}

__noinline void bank_batch_release(void);
__noinline void batch_release(void)
{
    BANK_PUSH(BANK_MEMORY);
    bank_batch_release();
    BANK_POP();
}

__noinline void bank_batch_reset(void);
__noinline void batch_reset(void)
{
    BANK_PUSH(BANK_BATCH);
    bank_batch_reset();
    BANK_POP();
}

__noinline void bank_batch_begin(void);
__noinline void batch_begin(void)
{
    BANK_PUSH(BANK_BATCH);
    bank_batch_begin();
    BANK_POP();
}

__noinline void bank_batch_parameters(unsigned char implicit);
__noinline void batch_parameters(unsigned char implicit)
{
    BANK_PUSH(BANK_BATCH);
    bank_batch_parameters(implicit);
    BANK_POP();
}

__noinline unsigned char bank_batch_next(void);
__noinline unsigned char batch_next(void)
{
    BANK_PUSH(BANK_BATCH);
    unsigned char result = bank_batch_next();
    BANK_POP();
    /* Enumeration can end, jump or fail without yielding a command. */
    if (!result && batchio) {
        nav_finish();
        batchio = 0;
    }
    return result;
}

__noinline unsigned char bank_shell_expand(const char *src, unsigned int length, char *dst, unsigned int capacity);
__noinline unsigned char shell_expand(const char *src, unsigned int length, char *dst, unsigned int capacity)
{
    BANK_PUSH(BANK_EXPAND);
    unsigned char result = bank_shell_expand(src, length, dst, capacity);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_batch_leaf(unsigned int begin, unsigned int end);
__noinline unsigned char batch_leaf(unsigned int begin, unsigned int end)
{
    BANK_PUSH(BANK_EXPAND);
    unsigned char result = bank_batch_leaf(begin, end);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_batch_for_next(unsigned char slot);
__noinline unsigned char batch_for_next(unsigned char slot)
{
    BANK_PUSH(BANK_EXPAND);
    unsigned char result = bank_batch_for_next(slot);
    BANK_POP();
    return result;
}

__noinline void bank_choicecmd(const char *text);
__noinline void choicecmd(const char *text)
{
    BANK_PUSH(BANK_EXPAND);
    bank_choicecmd(text);
    BANK_POP();
}

__noinline void bank_shell_beep(unsigned int ms);
__noinline void shell_beep(unsigned int ms)
{
    BANK_PUSH(BANK_HOSTDIR);
    bank_shell_beep(ms);
    BANK_POP();
}

__noinline unsigned char bank_clock_snapshot(DateTime *dt);
__noinline unsigned char clock_snapshot(DateTime *dt)
{
    BANK_PUSH(BANK_CLOCK);
    unsigned char result = bank_clock_snapshot(dt);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_imagekind(const char *name);
/* Filename callers supply RAM-backed command, directory or UCI buffers. */
__noinline unsigned char imagekind(const char *name)
{
    BANK_PUSH(BANK_MOUNT);
    unsigned char result = bank_imagekind(name);
    BANK_POP();
    return result;
}
__noinline char *bank_decimal(unsigned long bytes);
__noinline char *decimal(unsigned long bytes)
{
    BANK_PUSH(BANK_VOLUME);
    char *result = bank_decimal(bytes);
    BANK_POP(); return result;
}
__noinline void bank_native_dir(unsigned char flags, unsigned char filter, unsigned char recursive);
__noinline unsigned int bank_fat_dir(unsigned char flags, unsigned char filter, unsigned char mode);
static __noinline unsigned char fat_dir(unsigned char flags, unsigned char filter, unsigned char mode)
{
    BANK_PUSH(BANK_FATDIR);
    unsigned char result = bank_fat_dir(flags, filter, mode);
    BANK_POP();
    return result;
}
__noinline unsigned char bank_ultimate_dir(unsigned char flags, unsigned char filter, unsigned char recursive);
__noinline unsigned char ultimate_dir(unsigned char flags, unsigned char filter, unsigned char recursive)
{
    if (!(flags & 32)) {
        unsigned int result = fat_dir(flags, filter, recursive);
        if (result != 2) return result;
    }
    /* Modern timestamp rows must retain their dates before output can change
     * the selected IEC partition. Let the streamed host backend own fallback. */
    if (dir_dates && drivemodel(p1.dev, 0) == DRIVE_SOFTIEC_PART) return 2;
    BANK_PUSH(BANK_ULTDIR);
    unsigned char result = bank_ultimate_dir(flags, filter, recursive);
    BANK_POP(); return result;
}
__noinline unsigned char bank_softiec_list(const Path *p, HostRecord *records, unsigned char count, char *names);
__noinline unsigned char softiec_list(const Path *p, HostRecord *records, unsigned char count, char *names)
{
    BANK_PUSH(BANK_SOFTIEC);
    unsigned char result = bank_softiec_list(p, records, count, names);
    BANK_POP(); return result;
}
__noinline void bank_host_row(const struct DirectoryEntry *entry, unsigned char model, unsigned char flags,
                             unsigned char partitions, unsigned char *col, const HostInfo *info);
__noinline void host_row(const struct DirectoryEntry *entry, unsigned char model, unsigned char flags,
                        unsigned char partitions, unsigned char *col, const HostInfo *info)
{
    BANK_PUSH(BANK_HOSTDIR);
    bank_host_row(entry, model, flags, partitions, col, info); BANK_POP();
}
__noinline void bank_host_footer(unsigned int files, unsigned int dirs, unsigned long total, unsigned char summary);
__noinline void host_footer(unsigned int files, unsigned int dirs, unsigned long total, unsigned char summary)
{
    BANK_PUSH(BANK_HOSTDIR);
    bank_host_footer(files, dirs, total, summary); BANK_POP();
}
__noinline void bank_mountcmd(unsigned char unmount);
__noinline void mountcmd(unsigned char unmount)
{
    BANK_PUSH(BANK_MOUNT);
    bank_mountcmd(unmount); BANK_POP();
}

__noinline void bank_makediskcmd(void);
__noinline void makediskcmd(void)
{
    BANK_PUSH(BANK_MOUNT);
    bank_makediskcmd();
    BANK_POP();
}

__noinline unsigned char bank_softiec_makedisk(const Path *p, unsigned char kind, const ImageLabel *label);
__noinline unsigned char softiec_makedisk(const Path *p, unsigned char kind, const ImageLabel *label)
{
    BANK_PUSH(BANK_SOFTIEC);
    unsigned char result = bank_softiec_makedisk(p, kind, label);
    BANK_POP();
    return result;
}
__noinline unsigned char bank_mount_select(unsigned char dev, const char *dir);
__noinline unsigned char mount_select(unsigned char dev, const char *dir)
{
    BANK_PUSH(BANK_MOUNT);
    unsigned char result = bank_mount_select(dev, dir);
    BANK_POP(); return result;
}
__noinline unsigned char bank_mount_guard(const Path *p);
__noinline unsigned char mount_guard(const Path *p)
{
    BANK_PUSH(BANK_MOUNT);
    unsigned char result = bank_mount_guard(p);
    BANK_POP(); return result;
}
__noinline void bank_mount_restore(void);
__noinline void mount_restore(void)
{
    BANK_PUSH(BANK_MOUNT);
    bank_mount_restore(); BANK_POP();
}
__noinline unsigned char bank_softiec_mount(const Path *p, unsigned char dev, unsigned char unmount);
__noinline unsigned char softiec_mount(const Path *p, unsigned char dev, unsigned char unmount)
{
    BANK_PUSH(BANK_SOFTIEC);
    unsigned char result = bank_softiec_mount(p, dev, unmount);
    BANK_POP(); return result;
}
__noinline unsigned char bank_ultimate_drive(unsigned char dev);
__noinline unsigned char bank_softiec_metadata(const Path *p, const char *name, char *work);
__noinline unsigned char softiec_metadata(const Path *p, const char *name, char *work)
{
    BANK_PUSH(BANK_SOFTIEC);
    unsigned char result = bank_softiec_metadata(p, name, work);
    BANK_POP(); return result;
}
__noinline unsigned char ultimate_drive(unsigned char dev)
{
    BANK_PUSH(BANK_SOFTIEC);
    unsigned char result = bank_ultimate_drive(dev);
    BANK_POP(); return result;
}
__noinline unsigned char bank_disk_location(const Path *p);
__noinline unsigned char disk_location(const Path *p)
{
    BANK_PUSH(BANK_NAV);
    unsigned char result = bank_disk_location(p);
    BANK_POP();
    return result;
}
__noinline void bank_executecommand(char *s);
__noinline void executecommand(char *s)
{
    BANK_PUSH(BANK_HOSTDIR);
    bank_executecommand(s);
    BANK_POP();
}
__noinline void bank_host_volume(const Path *p);
__noinline void host_volume(const Path *p)
{
    BANK_PUSH(BANK_HOSTDIR);
    bank_host_volume(p);
    BANK_POP();
}
__noinline unsigned char bank_host_select(unsigned char dev, const char *dir, unsigned char model);
__noinline unsigned char host_select(unsigned char dev, const char *dir, unsigned char model)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = bank_host_select(dev, dir, model);
    BANK_POP();
    return result;
}

__noinline int bank_makedisk_title(const char *label, const char *id, ImageLabel *title);
__noinline int makedisk_title(const char *label, const char *id, ImageLabel *title)
{
    BANK_PUSH(BANK_STORAGE);
    int result = bank_makedisk_title(label, id, title);
    BANK_POP();
    return result;
}

__noinline unsigned int bank_image_metadata(unsigned char kind, unsigned char index,
                                            const ImageLabel *label, unsigned char *data);
__noinline unsigned int image_metadata(unsigned char kind, unsigned char index,
                                       const ImageLabel *label, unsigned char *data)
{
    BANK_PUSH(BANK_MOUNT);
    unsigned int length = bank_image_metadata(kind, index, label, data);
    BANK_POP();
    return length;
}

__noinline unsigned char bank_host_partfind(unsigned char dev, const char *name, PartitionInfo *info);
__noinline unsigned char host_partfind(unsigned char dev, const char *name, PartitionInfo *info)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = bank_host_partfind(dev, name, info);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_host_open(const Path *p, HostCursor *cursor, unsigned char lfn, unsigned char hidden);
__noinline unsigned char host_open(const Path *p, HostCursor *cursor, unsigned char lfn, unsigned char hidden)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = bank_host_open(p, cursor, lfn, hidden);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_host_next(HostCursor *cursor, struct DirectoryEntry *entry);
__noinline unsigned char host_next(HostCursor *cursor, struct DirectoryEntry *entry)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = bank_host_next(cursor, entry);
    BANK_POP();
    return result;
}

__noinline int bank_host_find(const Path *p);
__noinline int host_find(const Path *p)
{
    BANK_PUSH(BANK_HOST);
    int result = bank_host_find(p);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_host_complete(const Path *p, const char *prefix, unsigned int *index);
__noinline unsigned char host_complete(const Path *p, const char *prefix, unsigned int *index)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = bank_host_complete(p, prefix, index);
    BANK_POP();
    return result;
}

__noinline void bank_host_dir(unsigned char flags, unsigned char filter, unsigned char recursive);
__noinline void host_dir(unsigned char flags, unsigned char filter, unsigned char recursive)
{
    /* The modern device root lists partitions, which have no FAT names. */
    if (!p1.dir[0] && drivemodel(p1.dev, 0) == DRIVE_SOFTIEC_PART)
        recursive &= 1;
    if ((recursive & HOST_DIR_NATIVE) && !(recursive & 1) && !(flags & 32))
        if (fat_dir(flags, filter, HOST_DIR_NATIVE) != 2) return;
    if (recursive & HOST_DIR_NATIVE) {
        BANK_PUSH(BANK_NATIVEDIR);
        bank_native_dir(flags, filter, recursive & 1);
    } else {
        BANK_PUSH(BANK_HOSTDIR);
        bank_host_dir(flags, filter, recursive);
    }
    BANK_POP();
}

__noinline void bank_host_wildcopy(void);
__noinline void host_wildcopy(void)
{
    BANK_PUSH(BANK_HOST);
    bank_host_wildcopy();
    BANK_POP();
}

__noinline void bank_host_delete(unsigned char suppress);
__noinline void host_delete(unsigned char suppress)
{
    BANK_PUSH(BANK_HOST);
    bank_host_delete(suppress);
    BANK_POP();
}

__noinline unsigned char bank_host_remove(Path *p, unsigned char recursive);
__noinline unsigned char host_remove(Path *p, unsigned char recursive)
{
    BANK_PUSH(BANK_HOSTDIR);
    unsigned char result = bank_host_remove(p, recursive);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_softiec_target(void);
__noinline unsigned char bank_softiec_rename(const Path *source, char *work);
__noinline unsigned char softiec_rename(const Path *source, char *work)
{
    BANK_PUSH(BANK_SOFTIEC);
    unsigned char ok = bank_softiec_rename(source, work);
    BANK_POP();
    return ok;
}
__noinline unsigned char softiec_target(void)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = bank_softiec_target();
    BANK_POP();
    return result;
}
__noinline void bank_tapecopycmd(void);
__noinline void bank_tapecopy_report(void);

/* Validate TAPECOPY search and destination arguments, save the session and hand off to the
 * copier.
 * Resident gate: restore the previous bank after the service returns. */
void tapecopycmd(void)
{
    BANK_PUSH(BANK_BOOT);
    bank_tapecopycmd();
    BANK_POP();
}

/* Report the previous tape transfer result and optionally start another transfer.
 * Resident gate: restore the previous bank after the service returns. */
void tapecopy_report(void)
{
    BANK_PUSH(BANK_BOOT);
    bank_tapecopy_report();
    BANK_POP();
}

__noinline unsigned char bank_session_save(void);
__noinline unsigned char bank_session_restore(void);
__noinline void bank_session_basic(void);
__noinline unsigned char bank_session_run(void);

/* Save the session and install the program return wedge; return zero if the user cancels.
 * Resident gate: restore the previous bank after the service returns. */
unsigned char session_run(void)
{
    BANK_PUSH(BANK_SESSION);
    unsigned char result = bank_session_run();
    BANK_POP();
    return result;
}

/* Save shell state and font to flash; return nonzero only after a committed save.
 * Resident gate: restore the previous bank after the service returns. */
unsigned char session_save(void)
{
    BANK_PUSH(BANK_SESSION);
    unsigned char result = bank_session_save();
    BANK_POP();
    return result;
}

/* Restore the exact saved session and display; return zero if the saved state is invalid.
 * Resident gate: restore the previous bank after the service returns. */
unsigned char session_restore(void)
{
    BANK_PUSH(BANK_SESSION);
    unsigned char result = bank_session_restore();
    BANK_POP();
    return result;
}

/* Install the return wedge and leave the shell for BASIC; this handoff does not return. */
void session_basic(void)
{
    bank_enter(BANK_SESSION);
    bank_session_basic();
}

/* Typed resident gates: one linked program shares stack/register allocation. */
__noinline void bank_editstatus(void);

/* Clear and select the reverse-video editor status line.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void editstatus(void)
{
    BANK_PUSH(BANK_EDITOR);
    bank_editstatus();
    BANK_POP();
}

__noinline void bank_editsaving(void);

/* Show the saving message in the editor status line.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void editsaving(void)
{
    BANK_PUSH(BANK_EDITOR);
    bank_editsaving();
    BANK_POP();
}

__noinline void bank_editcmd(void);

/* Run EDIT: load bounded text, handle editing keys, and save only after confirmation.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void editcmd(void)
{
    BANK_PUSH(BANK_EDITOR);
    bank_editcmd();
    BANK_POP();
}

__noinline unsigned char bank_typeoptions(unsigned char *mode, unsigned long *limit);

/* Validate TYPE arguments before any redirected destination is opened.
 * Resident gate: restore the previous bank after the service returns.
 *
 * mode: Output: 0=text, 1=head, 2=tail, 3=hex.
 * limit: Output line count for head/tail; return nonzero on success. */
__noinline unsigned char typeoptions(unsigned char *mode, unsigned long *limit)
{
    BANK_PUSH(BANK_FILEUTIL);
    unsigned char result = bank_typeoptions(mode, limit);
    BANK_POP();
    return result;
}

__noinline void bank_typecmd(unsigned char printer);

/* Stream TYPE output or PRINT data, handling line limits, wrapping and cleanup.
 * Resident gate: restore the previous bank after the service returns.
 *
 * printer: Nonzero selects PRINT and parses its printer destination. */
__noinline void typecmd(unsigned char printer)
{
    BANK_PUSH(BANK_FILEUTIL);
    bank_typecmd(printer);
    BANK_POP();
}

__noinline unsigned char bank_findoptions(unsigned char *flags, char **needle);

/* Validate FIND arguments and set p1 to its source path before opening any output.
 * Resident gate: restore the previous bank after the service returns.
 *
 * flags: Output: /V=1, /C=2, /N=4, /I=8.
 * needle: Output pointer to the search text; return nonzero on success. */
__noinline unsigned char findoptions(unsigned char *flags, char **needle)
{
    BANK_PUSH(BANK_FILEUTIL);
    unsigned char result = bank_findoptions(flags, needle);
    BANK_POP();
    return result;
}

__noinline void bank_findcmd(void);

/* Search lines with a sliding window; a second reader reproduces selected lines without storing
 * them.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void findcmd(void)
{
    BANK_PUSH(BANK_FILEUTIL);
    bank_findcmd();
    BANK_POP();
}

__noinline void bank_runcmd(unsigned char implicit, char *command);

/* Validate explicit RUN or an implicit PRG/batch name, then reuse the existing launch path.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void runcmd(unsigned char implicit, char *command)
{
    BANK_PUSH(BANK_FILEUTIL);
    bank_runcmd(implicit, command);
    BANK_POP();
}

__noinline void bank_help(int id);

/* Show one command help topic or an alphabetically sorted command overview.
 * Resident gate: restore the previous bank after the service returns.
 *
 * id: Command index; a negative value selects the overview. */
__noinline void help(int id)
{
    BANK_PUSH(BANK_OVERWRITE);
    bank_help(id);
    BANK_POP();
}

__noinline void bank_dircmd(void);

/* Parse DIR options, build a bounded directory order, and print the selected listing.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void dircmd(void)
{
    BANK_PUSH(BANK_ULTDIR);
    bank_dircmd();
    BANK_POP();
}

__noinline void bank_copycmd(unsigned char moving);

/* Execute COPY or MOVE, including wildcard expansion and concatenation handling.
 * Resident gate: restore the previous bank after the service returns.
 *
 * moving: Nonzero selects MOVE; zero selects COPY. */
__noinline void copycmd(unsigned char moving)
{
    transfer_errors = 1;
    BANK_PUSH(BANK_FILEMGMT);
    bank_copycmd(moving);
    BANK_POP();
    transfer_errors = 0;
}

__noinline void bank_delcmd(void);

/* Expand DEL wildcards and confirm the complete selection before deleting files.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void delcmd(void)
{
    BANK_PUSH(BANK_FILEMGMT);
    bank_delcmd();
    BANK_POP();
}

__noinline void bank_attribcmd(void);

/* Read or change cartridge file attributes for the selected names.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void attribcmd(void)
{
    BANK_PUSH(BANK_FILEMGMT);
    bank_attribcmd();
    BANK_POP();
}

__noinline void bank_renamecmd(void);

/* Validate two paths and rename within one device, checking the destination first.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void renamecmd(void)
{
    BANK_PUSH(BANK_VOLUME);
    bank_renamecmd();
    BANK_POP();
}

__noinline void bank_direntry(unsigned int index, const char *shown, unsigned char soft);
__noinline void direntry(unsigned int index, const char *shown, unsigned char soft)
{
    BANK_PUSH(BANK_VOLUME);
    bank_direntry(index, shown, soft);
    BANK_POP();
}

__noinline void bank_dirfooter(unsigned int files, unsigned int dirs, unsigned int blocks, unsigned char soft);
__noinline void dirfooter(unsigned int files, unsigned int dirs, unsigned int blocks, unsigned char soft)
{
    BANK_PUSH(BANK_VOLUME);
    bank_dirfooter(files, dirs, blocks, soft);
    BANK_POP();
}

__noinline unsigned char bank_blockio(unsigned char dev, unsigned char track, unsigned char sector,
                                      unsigned char writing);

/* Transfer one sector using the standard direct-access logical file 2.
 * Resident gate: restore the previous bank after the service returns.
 *
 * dev: Target disk device.
 * track: One-based track number.
 * sector: Zero-based sector number.
 * writing: Nonzero writes io; zero reads into io. Return nonzero on success. */
__noinline unsigned char blockio(unsigned char dev, unsigned char track, unsigned char sector,
                                 unsigned char writing)
{
    BANK_PUSH(BANK_DISK);
    unsigned char result = bank_blockio(dev, track, sector, writing);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_rawopen(unsigned char dev);

/* Open the standard direct-access buffer on logical file 2.
 * Resident gate: restore the previous bank after the service returns.
 *
 * dev: Disk device; return nonzero on success. */
__noinline unsigned char rawopen(unsigned char dev)
{
    BANK_PUSH(BANK_DISK);
    unsigned char result = bank_rawopen(dev);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_drivetype(unsigned char dev, unsigned char report);

/* Return a supported geometry family, or the precise model when requested.
 * Resident gate: restore the previous bank after the service returns.
 *
 * dev: Disk device.
 * report: 0=quiet, 1=report errors, 128=return precise model instead of geometry. */
__noinline unsigned char drivetype(unsigned char dev, unsigned char report)
{
    BANK_PUSH(BANK_STORAGE);
    unsigned char result = bank_drivetype(dev, report);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_tracksectors(unsigned char track, unsigned char tracks);

/* Return the sector count for a track in the detected disk geometry.
 * Resident gate: restore the previous bank after the service returns.
 *
 * track: One-based track number.
 * tracks: Total tracks: 35, 70 or 80. */
__noinline unsigned char tracksectors(unsigned char track, unsigned char tracks)
{
    BANK_PUSH(BANK_DISK);
    unsigned char result = bank_tracksectors(track, tracks);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_bam(unsigned char dev);

/* Read and validate the disk header into io, updating shared geometry and label offsets.
 * Resident gate: restore the previous bank after the service returns.
 *
 * dev: Disk device; return nonzero for a supported readable format. */
__noinline unsigned char bam(unsigned char dev)
{
    BANK_PUSH(BANK_DISK);
    unsigned char result = bank_bam(dev);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_copyrel(void);

/* Copy a REL file record by record from p1 to p2, letting DOS create destination side sectors.
 * Resident gate: restore the previous bank after the service returns. */
__noinline unsigned char copyrel(void)
{
    BANK_PUSH(BANK_TRANSFER);
    unsigned char result = bank_copyrel();
    BANK_POP();
    return result;
}

__noinline void bank_volcmd(unsigned char stats);

/* Display volume information, optionally including CHKDSK allocation checks.
 * Resident gate: restore the previous bank after the service returns.
 *
 * stats: Nonzero selects CHKDSK; zero selects VOL. */
__noinline void volcmd(unsigned char stats)
{
    BANK_PUSH(BANK_DISK);
    bank_volcmd(stats);
    BANK_POP();
}

__noinline void bank_labelcmd(void);

/* Validate LABEL and update the volume name or disk ID.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void labelcmd(void)
{
    BANK_PUSH(BANK_DISK);
    bank_labelcmd();
    BANK_POP();
}

__noinline void bank_formatcmd(void);

/* Validate FORMAT, confirm with the user, and format the selected disk.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void formatcmd(void)
{
    BANK_PUSH(BANK_STORAGE);
    bank_formatcmd();
    BANK_POP();
}

__noinline void bank_diskinitcmd(void);

/* Execute DISKINIT to initialize a disk through its command channel.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void diskinitcmd(void)
{
    BANK_PUSH(BANK_DISK);
    bank_diskinitcmd();
    BANK_POP();
}

__noinline void bank_diskcopycmd(void);

/* Copy compatible disk geometries sector by sector, with optional verification.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void diskcopycmd(void)
{
    BANK_PUSH(BANK_DISK);
    bank_diskcopycmd();
    BANK_POP();
}

__noinline unsigned char bank_setcharset(const char *value);

/* Validate and stage a .CPI font before replacing the active RAM charset.
 * Resident gate: restore the previous bank after the service returns.
 *
 * value: CPI path, or an empty string to restore the ROM font. Return zero on failure. */
__noinline unsigned char setcharset(const char *value)
{
    BANK_PUSH(BANK_STORAGE);
    unsigned char result = bank_setcharset(value);
    BANK_POP();
    return result;
}

__noinline void bank_bootsplash(unsigned char wait);

/* Display the startup logo and manage the temporary screen and NMI state.
 * Resident gate: restore the previous bank after the service returns.
 *
 * wait: 1=timed startup, 4=SYSINFO, 5=SYSINFO with device 14 probing. */
__noinline void bootsplash(unsigned char wait)
{
    BANK_PUSH(BANK_BOOT);
    bank_bootsplash(wait);
    BANK_POP();
}

__noinline unsigned char bank_input(char *buf, unsigned int max, unsigned char mode);

/* Read an editable command line with completion and optional history; return zero on
 * cancellation.
 * Resident gate: restore the previous bank after the service returns.
 *
 * buf: Destination buffer, including space for a terminator.
 * max: Total buffer capacity.
 * mode: 1 enables history and completion, INPUT_COPY_CON keeps text on RUN/STOP. */
__noinline unsigned char input(char *buf, unsigned int max, unsigned char mode)
{
    BANK_PUSH(BANK_EDIT);
    unsigned char result = bank_input(buf, max, mode);
    BANK_POP();
    return result;
}

__noinline void bank_rawedit(unsigned char pos, unsigned char len, unsigned char deleting);

/* Shift exact-byte flags to follow inserted or deleted command characters.
 * Resident gate: restore the previous bank after the service returns.
 *
 * pos: Edit position in the command line.
 * len: Command length before the edit.
 * deleting: Nonzero deletes a flag; zero inserts a clear flag. */
__noinline void rawedit(unsigned char pos, unsigned char len, unsigned char deleting)
{
    BANK_PUSH(BANK_EDIT);
    bank_rawedit(pos, len, deleting);
    BANK_POP();
}

__noinline void bank_setcmd(const char *s);

/* List, validate, replace or remove a packed environment variable.
 * Resident gate: restore the previous bank after the service returns.
 *
 * s: Unparsed text following SET; an empty string lists all variables. */
__noinline void setcmd(const char *s)
{
    BANK_PUSH(BANK_BOOT);
    bank_setcmd(s);
    BANK_POP();
}

__noinline void bank_bootstart(void);

/* Reset shell state, mount cartridge storage and search configured devices for AUTOEXEC.
 * Resident gate: restore the previous bank after the service returns. */
__noinline void bootstart(void)
{
    BANK_PUSH(BANK_BOOT);
    bank_bootstart();
    BANK_POP();
}

__noinline unsigned char bank_directory(unsigned char dev);

/* Replace the shared directory cache; publish it only after a complete successful read.
 * Resident gate: restore the previous bank after the service returns.
 *
 * dev: Device to enumerate; return nonzero on success. */
__noinline unsigned char directory(unsigned char dev)
{
    BANK_PUSH(BANK_FILEMGMT);
    unsigned char result = bank_directory(dev);
    BANK_POP();
    return result;
}

__noinline int bank_findfile(const Path *p);

/* Find an exact cached filename, refreshing the directory when needed.
 * Resident gate: restore the previous bank after the service returns.
 *
 * p: File path; return its index, -1 if absent, or -2 if directory reading fails. */
__noinline int findfile(const Path *p)
{
    BANK_PUSH(BANK_FILEMGMT);
    int result = bank_findfile(p);
    BANK_POP();
    return result;
}

__noinline int bank_preparewrite(const Path *p);
__noinline int bank_approvewrite(const Path *p);
__noinline int approvewrite(const Path *p)
{
    BANK_PUSH(BANK_FILEMGMT);
    int result = bank_approvewrite(p);
    BANK_POP();
    return result;
}

/* Keep the search loop and both publication operations behind one gate. */
__noinline unsigned char bank_write_action(Path *p, char *name, const char *avoid, unsigned char action);
__noinline unsigned char write_action(Path *p, char *name, const char *avoid, unsigned char action)
{
    BANK_PUSH(BANK_OVERWRITE);
    unsigned char result = bank_write_action(p, name, avoid, action);
    BANK_POP();
    return result;
}

/* Validate a destination and ask before replacement; disks scratch the old file first.
 * Resident gate: restore the previous bank after the service returns.
 *
 * p: Exact destination path; return nonzero when writing may proceed. */
/* Use a word result across the gate: Oscar64 can miscompile the byte return. */
__noinline int preparewrite(const Path *p)
{
    BANK_PUSH(BANK_FILEMGMT);
    int result = bank_preparewrite(p);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_openreadtype(const Path *p, unsigned char lfn, unsigned char type);

/* Open a file using already-known metadata and clear its per-channel EOF state.
 * Resident gate: restore the previous bank after the service returns.
 *
 * p: Source path.
 * lfn: Logical file number to open.
 * type: Supported CBM_T_SEQ, CBM_T_PRG or CBM_T_USR type; return nonzero on success. */
__noinline unsigned char openreadtype(const Path *p, unsigned char lfn, unsigned char type)
{
    BANK_PUSH(BANK_FILEMGMT);
    unsigned char result = bank_openreadtype(p, lfn, type);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_openread(const Path *p, unsigned char lfn);

/* Look up the file type and open a read channel; return nonzero on success.
 * Resident gate: restore the previous bank after the service returns.
 *
 * p: Source path.
 * lfn: Logical file number to open. */
__noinline unsigned char openread(const Path *p, unsigned char lfn)
{
    BANK_PUSH(BANK_FILEMGMT);
    unsigned char result = bank_openread(p, lfn);
    BANK_POP();
    return result;
}

__noinline int bank_openwrite(const Path *p, unsigned char type);

/* Open the destination on logical file 3; replacement must already be approved.
 * Resident gate: restore the previous bank after the service returns.
 *
 * p: Destination path.
 * type: Commodore file type; return nonzero on success. */
__noinline int openwrite(const Path *p, unsigned char type)
{
    BANK_PUSH(BANK_FILEMGMT);
    int result = bank_openwrite(p, type);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_scratch(const Path *p);

/* Delete the specified native filename through its device command interface.
 * Resident gate: restore the previous bank after the service returns.
 *
 * p: Path to scratch; return nonzero on success. */
__noinline unsigned char scratch(const Path *p)
{
    BANK_PUSH(BANK_FILEMGMT);
    unsigned char result = bank_scratch(p);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_diroption(const char *s, unsigned char *flags);

/* Apply one DIR switch to the accumulated flags; return zero for an invalid switch.
 * Resident gate: restore the previous bank after the service returns.
 *
 * s: Terminated switch beginning with a slash.
 * flags: Input/output listing and sort flags. */
__noinline unsigned char diroption(const char *s, unsigned char *flags)
{
    BANK_PUSH(BANK_ULTDIR);
    unsigned char result = bank_diroption(s, flags);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_dirdefaults(const char *s, unsigned char *flags);

/* Parse the DIRCMD switch string into listing flags; return zero for invalid input.
 * Resident gate: restore the previous bank after the service returns.
 *
 * s: Terminated defaults, with optional spaces between switches.
 * flags: Input/output listing and sort flags. */
__noinline unsigned char dirdefaults(const char *s, unsigned char *flags)
{
    BANK_PUSH(BANK_ULTDIR);
    unsigned char result = bank_dirdefaults(s, flags);
    BANK_POP();
    return result;
}

__noinline void bank_showprompt(void);
__noinline void showprompt(void)
{
    BANK_PUSH(BANK_EDITOR);
    bank_showprompt();
    BANK_POP();
}

__noinline unsigned char bank_tokenize(char *s);

/* Parse arguments in the boot bank and restore the caller's mapping. */
__noinline unsigned char tokenize(char *s)
{
    BANK_PUSH(BANK_BOOT);
    unsigned char result = bank_tokenize(s);
    BANK_POP();
    return result;
}

__noinline void bank_keycmd(const char *s);

/* Store or display function-key bindings; restore the caller's bank. */
__noinline void keycmd(const char *s)
{
    BANK_PUSH(BANK_EDIT);
    bank_keycmd(s);
    BANK_POP();
}

__noinline int bank_commandid(const char *s);

/* Resolve built-ins and aliases in the editor bank. */
__noinline int commandid(const char *s)
{
    BANK_PUSH(BANK_EDIT);
    int result = bank_commandid(s);
    BANK_POP();
    return result;
}

__noinline void bank_execute(char *s);

/* Parse output routing in the editor bank and restore the caller's mapping. */
__noinline void execute(char *s)
{
    BANK_PUSH(BANK_EDIT);
    bank_execute(s);
    BANK_POP();
}

__noinline unsigned char bank_drivemodel(unsigned char dev, unsigned char report);
__noinline unsigned char bank_drivepresent(unsigned char dev);
/* Test for an IEC listener without relying on an empty-name OPEN. */
__noinline unsigned char drivepresent(unsigned char dev)
{
    BANK_PUSH(BANK_STORAGE);
    unsigned char result = bank_drivepresent(dev);
    BANK_POP();
    return result;
}

/* Identify the physical device without assuming its current partition geometry. */
__noinline unsigned char drivemodel(unsigned char dev, unsigned char report)
{
    BANK_PUSH(BANK_STORAGE);
    unsigned char result = bank_drivemodel(dev, report);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_drivemode(unsigned char dev, unsigned char doublesided);
/* Dispatch mode preparation to the physical device backend. */
__noinline unsigned char drivemode(unsigned char dev, unsigned char doublesided)
{
    BANK_PUSH(BANK_STORAGE);
    unsigned char result = bank_drivemode(dev, doublesided);
    BANK_POP();
    return result;
}


/* Location services live in separate ROM banks. Typed resident gates keep
 * the caller's ROM visible until its arguments have been copied to RAM. */
__noinline unsigned char bank_path(const char *s, Path *p);
__noinline unsigned char path(const char *s, Path *p)
{
    char text[ABS_PATH_SIZE];
    unsigned char result;
    if (strlen(s) >= sizeof(text)) {
        error(SYSOUT_PATH_TOO_LONG);
        return 0;
    }
    /* Preserve completed native bytes before leaving the tokenizer's bank. */
    filename(s, text);
    BANK_PUSH(BANK_NAV);
    result = bank_path(text, p);
    BANK_POP();
    return result;
}

__noinline void bank_location_select(unsigned char dev, const char *dir);
extern volatile unsigned char location_success;
__noinline unsigned char location_select(unsigned char dev, const char *dir)
{
    BANK_PUSH(BANK_NAV);
    bank_location_select(dev, dir);
    BANK_POP();
    return location_success;
}

__noinline unsigned char bank_location_file(unsigned char dev, const char *dir);
__noinline unsigned char location_file(unsigned char dev, const char *dir)
{
    BANK_PUSH(BANK_NAV);
    unsigned char result = bank_location_file(dev, dir);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_location_root(unsigned char dev, const char *dir);
__noinline unsigned char location_root(unsigned char dev, const char *dir)
{
    BANK_PUSH(BANK_NAV);
    unsigned char result = bank_location_root(dev, dir);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_location_list(unsigned char dev, const char *dir);
__noinline unsigned char location_list(unsigned char dev, const char *dir)
{
    BANK_PUSH(BANK_NAV);
    unsigned char result = bank_location_list(dev, dir);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_path_directory(Path *p);
__noinline unsigned char path_directory(Path *p)
{
    BANK_PUSH(BANK_NAV);
    unsigned char result = bank_path_directory(p);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_path_join(Path *p);
__noinline unsigned char path_join(Path *p)
{
    BANK_PUSH(BANK_NAV);
    unsigned char result = bank_path_join(p);
    BANK_POP();
    return result;
}

__noinline void bank_displaypath(unsigned char dev, const char *dir, char *dst);
__noinline void displaypath(unsigned char dev, const char *dir, char *dst)
{
    BANK_PUSH(BANK_NAV);
    bank_displaypath(dev, dir, dst);
    BANK_POP();
}

__noinline void bank_native_mkdir(void);
__noinline void native_mkdir(void)
{
    BANK_PUSH(BANK_NAV);
    bank_native_mkdir();
    BANK_POP();
}

__noinline void bank_navcmd(unsigned char operation);
__noinline void navcmd(unsigned char operation)
{
    BANK_PUSH(BANK_NAV);
    bank_navcmd(operation);
    BANK_POP();

}

__noinline void bank_nav_finish(void);
__noinline void nav_finish(void)
{
    BANK_PUSH(BANK_VOLUME);
    bank_nav_finish();
    BANK_POP();

}

__noinline void bank_substcmd(void);
__noinline void substcmd(void)
{
    BANK_PUSH(BANK_VOLUME);
    bank_substcmd();
    BANK_POP();
}

/* Directory decoding and batch loading share volume ROM to keep the resident
 * load image within the compiler's cartridge bootstrap limit. */
__noinline unsigned char bank_directory_open(char f, char d);
__noinline unsigned char directory_open(char f, char d)
{
    BANK_PUSH(BANK_VOLUME);
    unsigned char result = bank_directory_open(f, d);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_directory_read(char f, struct DirectoryEntry *e);
__noinline unsigned char directory_read(char f, struct DirectoryEntry *e)
{
    BANK_PUSH(BANK_VOLUME);
    unsigned char result = bank_directory_read(f, e);
    BANK_POP();
    return result;
}

__noinline int bank_runbatch(unsigned char type);
__noinline int runbatch(unsigned char type)
{
    BANK_PUSH(BANK_CALL);
    int result = bank_runbatch(type);
    BANK_POP();
    return result;
}

__noinline unsigned char cmd_root(unsigned char dev);
__noinline unsigned char bank_dos_partition(unsigned char lfn, struct DirectoryEntry *entry);
__noinline unsigned char dos_partition(unsigned char lfn, struct DirectoryEntry *entry)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = bank_dos_partition(lfn, entry);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_dos_partopen(unsigned char dev, unsigned char lfn);
__noinline unsigned char dos_partopen(unsigned char dev, unsigned char lfn)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = bank_dos_partopen(dev, lfn);
    BANK_POP();
    return result;
}

__noinline unsigned char dos_partfind(unsigned char dev, const char *name, PartitionInfo *info, unsigned char fold)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = bank_dos_partfind(dev, name, info, fold);
    BANK_POP();
    return result;
}

__noinline unsigned char dos_partselect(unsigned char dev, PartitionInfo *info, unsigned char verify)
{
    BANK_PUSH(BANK_HOST);
    unsigned char result = bank_dos_partselect(dev, info, verify);
    BANK_POP();
    return result;
}

__noinline unsigned char partition_root(unsigned char dev)
{
    BANK_PUSH(BANK_STORAGE);
    unsigned char result = cmd_root(dev);
    BANK_POP();
    return result;
}

__noinline unsigned char cmd_lookup(unsigned char dev, const char *name, PartitionInfo *info);
__noinline unsigned char partition_lookup(unsigned char dev, const char *name, PartitionInfo *info)
{
    BANK_PUSH(BANK_STORAGE);
    unsigned char result = cmd_lookup(dev, name, info);
    BANK_POP();
    return result;
}

__noinline int bank_copyfile(unsigned char moving);
__noinline void bank_dirwalk(unsigned char flags, unsigned char filter);
__noinline void dirwalk(unsigned char flags, unsigned char filter)
{
    BANK_PUSH(BANK_TRANSFER);
    bank_dirwalk(flags, filter);
    BANK_POP();
}

__noinline int copyfile(unsigned char moving)
{
    BANK_PUSH(BANK_TRANSFER);
    int result = bank_copyfile(moving);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_disk_entry(const Path *p, unsigned char mode);
__noinline unsigned char disk_entry(const Path *p, unsigned char mode)
{
    BANK_PUSH(BANK_TRANSFER);
    unsigned char result = bank_disk_entry(p, mode);
    BANK_POP();
    return result;
}

__noinline int bank_deletable(const Path *p);
__noinline int deletable(const Path *p)
{
    BANK_PUSH(BANK_FILEMGMT);
    int result = bank_deletable(p);
    BANK_POP();
    return result;
}

__noinline int bank_output_append(void);
__noinline int output_append(void)
{
    BANK_PUSH(BANK_TRANSFER);
    int result = bank_output_append();
    BANK_POP();
    return result;
}

__noinline unsigned char bank_output_open(unsigned char kind, unsigned char append);
__noinline unsigned char output_open(unsigned char kind, unsigned char append)
{
    if (kind == OUTPUT_FILE) batch_cache_clear();
    BANK_PUSH(BANK_TRANSFER);
    unsigned char result = bank_output_open(kind, append);
    BANK_POP();
    return result;
}

__noinline void bank_output_finish(void);
__noinline void output_finish(void)
{
    BANK_PUSH(BANK_TRANSFER);
    bank_output_finish();
    BANK_POP();
}

__noinline unsigned char bank_printer_device(const char *name);
__noinline unsigned char printer_device(const char *name)
{
    BANK_PUSH(BANK_TRANSFER);
    unsigned char result = bank_printer_device(name);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_printer_open(unsigned char channel, unsigned char device);
__noinline unsigned char printer_open(unsigned char channel, unsigned char device)
{
    BANK_PUSH(BANK_TRANSFER);
    unsigned char result = bank_printer_open(channel, device);
    BANK_POP();
    return result;
}

__noinline unsigned char cmd_partition(unsigned char dev, unsigned char number, PartitionInfo *info);
__noinline unsigned char partition_info(unsigned char dev, unsigned char number, PartitionInfo *info)
{
    BANK_PUSH(BANK_STORAGE);
    unsigned char result = cmd_partition(dev, number, info);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_startup_path(Path *p);
__noinline unsigned char startup_path(Path *p)
{
    BANK_PUSH(BANK_NAV);
    unsigned char result = bank_startup_path(p);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_raw_reader_open(const Path *p, unsigned char lfn);
__noinline unsigned char raw_reader_open(const Path *p, unsigned char lfn)
{
    BANK_PUSH(BANK_TRANSFER);
    unsigned char result = bank_raw_reader_open(p, lfn);
    BANK_POP();
    return result;
}
__noinline int bank_raw_reader_read(unsigned char lfn, void *buffer, unsigned int size);
__noinline int raw_reader_read(unsigned char lfn, void *buffer, unsigned int size)
{
    BANK_PUSH(BANK_TRANSFER);
    int result = bank_raw_reader_read(lfn, buffer, size);
    BANK_POP();
    return result;
}

__noinline void bank_volumeheader(unsigned char dev);
__noinline void volumeheader(unsigned char dev)
{
    BANK_PUSH(BANK_VOLUME);
    bank_volumeheader(dev);
    BANK_POP();
}
__noinline unsigned char bank_partitionheader(unsigned char dev);
__noinline unsigned char partitionheader(unsigned char dev)
{
    BANK_PUSH(BANK_VOLUME);
    unsigned char result = bank_partitionheader(dev);
    BANK_POP();
    return result;
}
__noinline unsigned char bank_validate_disk(unsigned char dev);
__noinline unsigned char validate_disk(unsigned char dev)
{
    BANK_PUSH(BANK_VOLUME);
    unsigned char result = bank_validate_disk(dev);
    BANK_POP();
    return result;
}

/* Calendar and locale services always exchange RAM-backed values. */
__noinline void bank_locale_startup(void);
__noinline void locale_startup(void)
{
    BANK_PUSH(BANK_LOCALE);
    bank_locale_startup();
    BANK_POP();
}

__noinline void bank_nlscmd(void);
__noinline void nlscmd(void)
{
    BANK_PUSH(BANK_LOCALE);
    bank_nlscmd();
    BANK_POP();
}

__noinline void bank_clockcmd(unsigned char time, const char *tail);
__noinline void clockcmd(unsigned char time, const char *tail)
{
    BANK_PUSH(BANK_CLOCK);
    bank_clockcmd(time, tail);
    BANK_POP();
}

__noinline void bank_clock_config(const char *value);
__noinline void clock_config(const char *value)
{
    BANK_PUSH(BANK_CLOCK);
    bank_clock_config(value);
    BANK_POP();
}

__noinline unsigned char bank_datetime_valid(const DateTime *dt);
__noinline unsigned char datetime_valid(const DateTime *dt)
{
    BANK_PUSH(BANK_LOCALE);
    unsigned char result = bank_datetime_valid(dt);
    BANK_POP(); return result;
}

__noinline unsigned char bank_date_parse(const char *s, DateTime *dt);
__noinline unsigned char date_parse(const char *s, DateTime *dt)
{
    BANK_PUSH(BANK_LOCALE);
    unsigned char result = bank_date_parse(s, dt);
    BANK_POP(); return result;
}

__noinline unsigned char bank_time_parse(const char *s, DateTime *dt);
__noinline unsigned char time_parse(const char *s, DateTime *dt)
{
    BANK_PUSH(BANK_LOCALE);
    unsigned char result = bank_time_parse(s, dt);
    BANK_POP(); return result;
}

__noinline void bank_date_format(const DateTime *dt, char *out);
__noinline void date_format(const DateTime *dt, char *out)
{
    BANK_PUSH(BANK_LOCALE);
    bank_date_format(dt, out);
    BANK_POP();
}

__noinline void bank_time_format(const DateTime *dt, char *out);
__noinline void time_format(const DateTime *dt, char *out)
{
    BANK_PUSH(BANK_LOCALE);
    bank_time_format(dt, out);
    BANK_POP();
}

__noinline unsigned char bank_cmd_datetime(const char *s, DateTime *dt, unsigned char seconds);
__noinline unsigned char cmd_datetime(const char *s, DateTime *dt, unsigned char seconds)
{
    BANK_PUSH(BANK_LOCALE);
    unsigned char result = bank_cmd_datetime(s, dt, seconds);
    BANK_POP(); return result;
}

__noinline unsigned char bank_date_weekday(const DateTime *dt);
__noinline unsigned char date_weekday(const DateTime *dt)
{
    BANK_PUSH(BANK_LOCALE);
    unsigned char result = bank_date_weekday(dt);
    BANK_POP(); return result;
}

__noinline unsigned char bank_cart_gettime(const char *name, DateTime *dt);
__noinline unsigned char cart_gettime(const char *name, DateTime *dt)
{
    BANK_PUSH(BANK_TIMESTAMP);
    unsigned char result = bank_cart_gettime(name, dt);
    BANK_POP();
    return result;
}

__noinline void bank_cart_settime(char f, const DateTime *dt);
__noinline void cart_settime(char f, const DateTime *dt)
{
    BANK_PUSH(BANK_TIMESTAMP);
    bank_cart_settime(f, dt);
    BANK_POP();
}

__noinline void bank_cart_touch(char f);
__noinline void cart_touch(char f)
{
    BANK_PUSH(BANK_TIMESTAMP);
    bank_cart_touch(f);
    BANK_POP();
}

__noinline unsigned char bank_cart_concat(const char *text);
__noinline unsigned char cart_concat(const char *text)
{
    BANK_PUSH(BANK_TIMESTAMP);
    unsigned char result = bank_cart_concat(text);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_cart_command(const char *text);
__noinline unsigned char cart_command(const char *text)
{
    BANK_PUSH(BANK_TIMESTAMP);
    unsigned char result = bank_cart_command(text);
    BANK_POP();
    return result;
}

__noinline unsigned char bank_cart_directory(char f, unsigned char first, struct DirectoryEntry *e);
__noinline unsigned char cart_directory(char f, unsigned char first, struct DirectoryEntry *e)
{
    BANK_PUSH(BANK_TIMESTAMP);
    unsigned char result = bank_cart_directory(f, first, e);
    BANK_POP();
    return result;
}

__noinline void bank_copy_datetime(const Path *source, DateTime *dt);
__noinline void copy_datetime(const Path *source, DateTime *dt)
{
    BANK_PUSH(BANK_TIMESTAMP);
    bank_copy_datetime(source, dt);
    BANK_POP();
}

__noinline void bank_file_timestamp(const char *name, unsigned char native);
__noinline unsigned char bank_fat_datetime(const unsigned char *reply, DateTime *dt);
__noinline unsigned char fat_datetime(const unsigned char *reply, DateTime *dt)
{
    BANK_PUSH(BANK_TIMESTAMP);
    unsigned char result = bank_fat_datetime(reply, dt);
    BANK_POP();
    return result;
}

__noinline void bank_timestamp_entry(const char *name, unsigned char type, unsigned char kind,
                                    unsigned long bytes, unsigned char known);
__noinline void timestamp_entry(const char *name, unsigned char type, unsigned char kind,
                               unsigned long bytes, unsigned char known)
{
    BANK_PUSH(BANK_TIMESTAMP);
    bank_timestamp_entry(name, type, kind, bytes, known);
    BANK_POP();
}

__noinline unsigned char bank_timestamp_read(unsigned char lfn, struct DirectoryEntry *entry);
__noinline unsigned char timestamp_read(unsigned char lfn, struct DirectoryEntry *entry)
{
    BANK_PUSH(BANK_TIMESTAMP);
    unsigned char result = bank_timestamp_read(lfn, entry);
    BANK_POP(); return result;
}

__noinline void bank_timestamp_print(const DateTime *dt);
__noinline void timestamp_print(const DateTime *dt)
{
    BANK_PUSH(BANK_TIMESTAMP);
    bank_timestamp_print(dt);
    BANK_POP();
}

__noinline void file_timestamp(const char *name, unsigned char native)
{
    BANK_PUSH(BANK_TIMESTAMP);
    bank_file_timestamp(name, native);
    BANK_POP();
}

__noinline void bank_settingscmd(unsigned char kind, const char *s);

/* Apply shell settings in the storage bank; restore the caller's bank on return. */
__noinline void settingscmd(unsigned char kind, const char *s)
{
    BANK_PUSH(BANK_STORAGE);
    bank_settingscmd(kind, s);
    BANK_POP();
}

__noinline void bank_callcmd(void);
__noinline void callcmd(void)
{
    BANK_PUSH(BANK_CALL);
    bank_callcmd();
    BANK_POP();
}

__noinline int bank_batch_return(void);
__noinline int batch_return(void)
{
    BANK_PUSH(BANK_CALL);
    int result = bank_batch_return();
    BANK_POP();
    return result;
}

__noinline void bank_batch_cache_clear(void);
__noinline void batch_cache_clear(void)
{
    BANK_PUSH(BANK_CALL);
    bank_batch_cache_clear();
    BANK_POP();
}

__noinline int bank_editspace(const Path *p, unsigned int bytes);
__noinline int editspace(const Path *p, unsigned int bytes)
{
    BANK_PUSH(BANK_VOLUME);
    int result = bank_editspace(p, bytes);
    BANK_POP();
    return result;
}

#pragma optimize(pop)
