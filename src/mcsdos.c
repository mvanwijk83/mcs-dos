#define MCS_DEFINE_LAYOUT
#include "core.h"
#include "memory.h"
#include "bank-layout.h"
#pragma compile("core.c")
#pragma compile("memory.c")
#pragma compile("tsr.c")
#pragma compile("relocate.c")
#pragma compile("call.c")
#pragma compile("banking.c")
#pragma compile("bank-gates.c")
#pragma compile("edit.c")
#pragma compile("fileutil.c")
#pragma compile("native.c")
#pragma compile("native-files.c")
#pragma compile("filemgmt.c")
#pragma compile("disk.c")
#pragma compile("storage.c")
#pragma compile("storage-cbm.c")
#pragma compile("storage-cmd.c")
#pragma compile("navigation.c")
#pragma compile("subst.c")
#pragma compile("transfer.c")
#pragma compile("overwrite.c")
#pragma compile("volume.c")
#pragma compile("dos-protocol.c")
#pragma compile("host.c")
#pragma compile("softiec.c")
#pragma compile("nativedir.c")
#pragma compile("fatdir.c")
#pragma compile("hostdir.c")
#pragma compile("ultdir.c")
#pragma compile("mount.c")
#pragma compile("boot.c")
#pragma compile("ultimate.c")
#pragma compile("uctrl.c")
#pragma compile("session.c")
#pragma compile("tape.c")
#pragma compile("locale.c")
#pragma compile("clock.c")
#pragma compile("timestamp.c")
#pragma compile("batch.c")
#pragma compile("expand.c")

/* Initialize the shell, then alternate between batch commands and interactive input until exit. */
int main(void)
{
    unsigned char tape_resume;

    /* Keep KERNAL available and read PETSCII without library translation. */
    POKE(1, 0x36);
    BANK_CURRENT = BANK_NONE;
    giocharmap = IOCHM_TRANSPARENT;
    textcursor(false);
    POKE(207, 0);
    tape_resume = RESUME[0] == 0x54 && TAPE_PENDING == 0x54;
    resume_requested = RESUME[0] == 0xa5 || tape_resume;
    RESUME[0] = 0;
    /* Native programs can overwrite spare descriptor bytes. Only the tape
     * bridge's distinct resume request may consume a tape result. */
    if (!tape_resume)
        TAPE_PENDING = 0;
    if (!resume_requested)
        bootsplash(1);
restart:
    memory_reset();
    nav_reset();
    bootstart();
    if (resume_requested) {
        if (!session_restore()) {
            /* A structurally invalid but CRC-valid snapshot may have already
             * populated aliases/mounts. Discard them before restarting defaults. */
            nav_reset();
            bootstart();
            if (!clock_snapshot(&boot_time)) boot_time.year = 0;
            say(SYSOUT_SHELL_RESTORE_FAILED);
        }
        resume_requested = 0;
        if (tape_resume)
            tapecopy_report();
    }
again:
    while (!quit) {
        if (!batching) batch_release();
        /* No callback, command or foreground allocation is live here. */
        if (compact_pending) resident_move(0,0);
        if (batching || batchdepth) {
            memset(rawline, 0, sizeof(rawline));
            stop();
            batchcheck();
            if (!batching && !batchdepth) {
                newline();
                continue;
            }
            if (!batch_next()) {
                if (!batching && !quit) newline();
                continue;
            }
        } else {
            if (resident_events & TSR_PROMPT) resident_service(TSR_PROMPT);
            showprompt();
            if (!input(line, LINE, 1))
                continue;
            if (line[0]) {
                strcpy(history.text[histnext], line);
                memcpy(history.raw[histnext], rawline, RAWMAP);
                histnext = (histnext + 1) % 10;
                if (histcount < 10)
                    ++histcount;
            }
            if (shell_expand(line, strlen(line), batchtext, sizeof(batchtext))) {
                batch_begin();
                if (!batch_next()) continue;
            } else {
                error(SYSOUT_BATCH_CMD_TOO_LONG);
                continue;
            }
        }
        execute(line);
        nav_finish();
        batchio = 0;
        if (!batching) batch_release();
        /* Unwind the old batch before restarting startup processing. */
        if (reboot)
            goto restart;
        batchcheck();
        if (aborted)
            batching = batchdepth = 0;
        if (!batching && !batchdepth && !quit)
            newline();
    }
    if (session_save() || yesno(SYSOUT_SHELL_SAVE_WARNING_BASIC))
        session_basic();
    quit = 0;
    goto again;
}

#include "../build/oscar64/hardware.h"
