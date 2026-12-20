#ifndef MCS_CORE_H
#define MCS_CORE_H
/* Persistent state and the shell API. Banked services use the resident gates
 * declared here; bank_ implementations are private to their module/gate. */
#include "c64-support.h"

#include "cart.h"
#include "banking.h"
#include "memory.h"
#include "session.h"
#include "storage.h"
#include "host.h"
#include "mount.h"
#include "dir-filter.h"
#include "device-name.h"
#include "datetime.h"
extern unsigned char resume_requested;
#include <conio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <time.h>

/* Record RUN/STOP even when a command consumes it in a prompt or PAUSE. */
int shell_getch(void);
#define getch() shell_getch()
void batchcheck(void);
extern unsigned char batchstop;

/* Classic DOS limits include the terminating byte. */
#define LINE 128
#define INPUT_COPY_CON 2
#define PATHSIZE 128
#define ABS_PATH_SIZE (PATHSIZE + 3) /* 30:\\ plus 126 bytes and NUL */
#define LOCATIONCOUNT 24
#define MAXARGS 33
#define ENVVALUE 32
#define ENVSIZE 256
#define KEYBUFSIZE 256
#define FUNCTIONKEYS 7
#define VERSION "2.3"
#include "sysout.h"

#define MAXFILES 296
#define COMMAND_SCRATCH_SIZE 960

typedef struct Path {
    unsigned char dev; /* 0 is cartridge storage; disk devices are 8-30. */
    char name[17];     /* Native filename bytes, at most 16 plus a terminator. */
    char dir[PATHSIZE]; /* Absolute parent directory; empty means the root. */
    unsigned char logical; /* Original shell drive; dev/dir are resolved for I/O. */
} Path;
void copy_datetime(const Path *source, DateTime *dt);

/* A substituted drive's working path contains its immutable target prefix,
 * followed by its independent current directory. No second path buffer is needed. */
#define SUBST_COUNT 5
typedef struct Substitution {
    unsigned char dev, target, length;
} Substitution;
extern Substitution substitutions[SUBST_COUNT];
extern unsigned char subst_validating;
void subst_diagnostic(const char *message);
Substitution *subst_find(unsigned char dev);
Substitution *subst_check(unsigned char dev);
void subst_begin(void);
void subst_remove(unsigned char dev);
void subst_cwd(unsigned char dev, char *dst);
unsigned char subst_resolve(Path *p);
unsigned char subst_guard(const Path *p, const char *message);
unsigned char subst_root(const Path *p);
const char *pathdir(const Path *p);
void pathdisplay(const Path *p, char *dst);
void substcmd(void);

typedef struct Entry {
    char name[17];
    unsigned int blocks; /* Allocated disk blocks; not an exact byte count. */
    unsigned char type;  /* CBM_T_* value, also used by cartridge entries. */
} Entry;

extern Entry directory_entries[MAXFILES];
typedef char CartLengthsFit[sizeof(directory_entries) >=
    CART_DIR_LIMIT * sizeof(Entry) + (CART_DIR_LIMIT + 1) * sizeof(unsigned int) ? 1 : -1];
/* The bridge starts at $0880 and is limited to 255 bytes by the build.
 * The bridge tail at $0980-$09BF includes the 37-byte directory lock bitmap.
 * Every published cache fills its bits; no startup initialization is needed. */
extern unsigned char directory_locks[(MAXFILES + 7) / 8];
typedef char DirectoryLocksFit[(MAXFILES + 7) / 8 <= 128 ? 1 : -1];
extern unsigned int count;
extern unsigned char cachedev, cachevalid, drive;
extern unsigned char optionalheader;
extern unsigned char transfer_errors;
/* Scratch ownership: commands are sequential, but banked helpers and output
 * flushing are nested calls. A bank switch does NOT preserve shared contents.
 *
 * io[256]              Current file/sector chunk, prompt path or metadata probe.
 *                      Copy a live chunk before invoking another raw/probe/prompt
 *                      helper. Raw readers accumulate in rawresult, not io.
 * fmtbuf == diskcmd    One formatted message or DOS request. Nested print/DOS
 *                      construction invalidates it. output_append uses a local
 *                      request so flushing print() cannot overwrite its text.
 * statusbuf[64]        diskstatus, uppercase display names and diagnostics;
 *                      retain no pointer across another status/display call.
 * workspace == editbuf EDIT/COPY CON own live text until completion; DIR/FIND,
 *                      sorting and REL transfers may borrow it only when idle.
 *                      Prompt completion, KEY, shell SET and SUBST validation
 *                      each borrow the start for the duration of their operation.
 *                      Native frame owns 0..303, file state uses the tail to 959.
 *                      EDIT capacity/metadata helpers must not borrow this RAM.
 * line[LINE]           Current input or sub-prompt (FORMAT, COPY CON, save-as).
 *                      execute copies tokens into parsebuf before sub-prompts.
 * parsebuf / args      One execute invocation. CALL saves its parser/arguments
 *                      before a child can replace them; never retain args across
 *                      nested execution without an owned snapshot.
 * rawline / rawparse   Literal-byte attributes for line / parsebuf respectively.
 *                      Their lifetimes end with the associated text.
 * p1 / p2              Command-owned resolved paths; helpers may borrow p2 when
 *                      documented by their caller. Transfer staging temporarily
 *                      replaces the destination name, then restores it.
 * outputpath/outputbuf Dedicated redirection state across nested output calls;
 *                      only outputflush/finish consumes the buffered bytes.
 * CART_TEXT[120]       One private driver request/reply; the next CART_* call
 *                      invalidates its contents. Copy replies before other I/O.
 * rawresult[256]       Raw-reader chunk under KERNAL, written during raw reads
 *                      and consumed with ram_read; never read it directly.
 * cartridge_read_cache Private 64-byte flash cache at $c6c0-$c6ff, below the
 *                      driver stack. It expires at each dispatch and is never
 *                      borrowed by the shell or EDIT. $0400-$06ff belongs to
 *                      live EasyAPI code for the entire shell session.
 *
 * Persistent batch images/continuations and EDIT overflow belong to arena
 * allocations, never a borrowed scratch buffer. Resident gates copy ROM string
 * arguments before changing banks when the callee needs their contents.
 */
extern unsigned char location_models[LOCATIONCOUNT]; /* zero until path resolution */
extern char working[LOCATIONCOUNT][PATHSIZE], cachedir[PATHSIZE];
extern unsigned int freeblocks;
extern char volume[17], diskid[3];
extern unsigned char ox, oy, fg, bg, bd, quit, reboot, echoon, batching;
extern volatile unsigned char skipautoexec;
extern unsigned char copysuppress;
extern unsigned int ultimatebase;
extern unsigned char pagelines, aborted, editprompt;
extern unsigned int screenbase;
extern char environment[ENVSIZE];
extern unsigned int envused;
extern char keybindings[KEYBUFSIZE];
extern unsigned char envready;
extern char line[LINE];
extern char prompttext[ENVVALUE + 1];
extern char activecharset[17];
extern unsigned char driveids;
#define RAWMAP ((LINE + 7) / 8)
typedef struct History {
    char text[10][LINE];
    unsigned char raw[10][RAWMAP];
} History;
extern History history;
extern unsigned char rawline[RAWMAP];
void history_recall(char *buf, unsigned char slot);
extern unsigned char rawparse[(LINE + MAXARGS + 7) / 8];
extern unsigned char histcount, histnext;
extern char fmtbuf[160], statusbuf[64];
#define diskcmd fmtbuf
extern unsigned char io[256];
extern unsigned char eof[16];
extern unsigned char cmddev[2], cmdslot;
extern unsigned char headertrack, labeloff, idoff, disktracks;
extern char *batch;
extern char workspace[COMMAND_SCRATCH_SIZE];
#define editbuf workspace
extern unsigned int batchpos, batchlen;
extern char *args[MAXARGS];
extern char parsebuf[LINE + MAXARGS];
extern unsigned char argc;
extern unsigned char argquoted[MAXARGS];
extern Path p1;
/* One command owns this storage at a time. CD, MD and RD only need
 * the path arm. MOUNT uses p1 for the source and the other arm for
 * staging or rollback. Its helpers must leave p2 alone until commit. */
typedef struct CommandTarget {
    union {
        Path path;
        MountRecord mount;
    } slot;
} CommandTarget;
extern CommandTarget command_target;
#define p2 (command_target.slot.path)
#define OUTPUT_CONSOLE 0
#define OUTPUT_FILE 1
#define OUTPUT_NUL 2
#define OUTPUT_CHANNEL 5
/* Printer streams use their IEC device number as the kind. */
extern unsigned char outputkind;
extern unsigned char native_redirect, native_destination, native_append;
extern unsigned char default_printer;
#define redirected (outputkind != OUTPUT_CONSOLE)
extern Path outputpath;
extern unsigned char outputfailed, outputused, outputcol, outputmode, outputstarted;
extern unsigned char outputbuf[128];
extern char launchname[17];
extern unsigned char launchdevice, launchlength, launchabsolute;
extern unsigned int launchaddress;
extern unsigned char noseparators;
#define COMMANDCOUNT 52
#include "batch.h"
extern unsigned char errorlevel, previous_status, startupdevice;
/* A null source selects single-name lookup in the existing expansion gate. */
#define native_variable(busy) shell_expand(0, busy, 0, 0)
#include "tape.h"
extern const char *const commands[COMMANDCOUNT];
/* Display and loader services implemented in resident RAM or generated code. */
void launch(void);
void charset_prepare(void);
void charset_commit(void);
void charset_enable(void);
void charset_default(void);
extern unsigned char view_top, view_bottom, view_owner, home_top, home_bottom;
enum { VIEW_CLEAR, VIEW_SCROLL, VIEW_FIT, VIEW_RESTORE, VIEW_RELEASE };
#define VALID_VIEW(top,height) ((top) < 25 && (height) && (height) <= 25 - (top))
__noinline void bank_viewport(unsigned char op);
__noinline void viewport(unsigned char op);
void charset_scroll(void);
void charset_colorscroll(void);
unsigned int splash_nmi_address(void);
void clear(void);
void newline(void);
void consoleline(void);
void consoleout(const char *s);
void displayc(unsigned char c);
void outc(unsigned char c);
void outs(const char *s);
void say(const char *s);
void error(const char *s);
void outputflush(void);
void outputbyte(unsigned char c);
void print(const char *s, ...);
void colors(void);
char *decimal(unsigned long bytes);
char *allocated(unsigned int blocks);
void volumeheader(unsigned char dev);
void caret_hide(void);
void caret_init(void);
void caret_show(unsigned char x, unsigned char y);
unsigned char stop(void);
void editstatus(void);
void editsaving(void);
unsigned char yesno(const char *s);
unsigned char page(void);
/* Filename byte tracking, environment lookup and path parsing. */
void uppername(const char *s, char *d);
unsigned char rawget(const unsigned char *map, unsigned char pos);
void rawset(unsigned char *map, unsigned char pos, unsigned char value);
void rawedit(unsigned char pos, unsigned char len, unsigned char deleting);
void filename(const char *s, char *d);
char *envget(const char *name);
unsigned char dosdrives(void);
const char *drivename(unsigned char dev);
void showprompt(void);
unsigned char diroption(const char *s, unsigned char *flags);
unsigned char dirdefaults(const char *s, unsigned char *flags);
void settingscmd(unsigned char kind, const char *s);
void setcmd(const char *s);
int output_append(void);
unsigned char output_open(unsigned char kind, unsigned char append);
void output_finish(void);
unsigned char printer_device(const char *name);
unsigned char printer_open(unsigned char channel, unsigned char device);
extern unsigned char rawreadmask, rawreading;
unsigned char raw_reader_open(const Path *p, unsigned char lfn);
int raw_reader_read(unsigned char lfn, void *buffer, unsigned int size);
void raw_reader_clone(void);
int deletable(const Path *p);
int copyfile(unsigned char moving);
unsigned char path(const char *s, Path *p);
/* Channel services and shared file helpers. Success is nonzero unless a
 * routine explicitly returns a count, status code or directory index. */
unsigned char statuschannel(unsigned char dev);
unsigned char diskstatus(unsigned char dev, unsigned char report);
int readio(unsigned char lfn, void *buf, unsigned int size);
unsigned char setcharset(const char *value);
unsigned char command(unsigned char dev, const char *s);
unsigned char directory(unsigned char dev);
int findfile(const Path *p);
unsigned char match(const char *p, const char *s);
const char *typename(unsigned char t);
unsigned char scratch(const Path *p);
int preparewrite(const Path *p);
/* Approval without deletion: 0=cancel/error, 1=new file, 2=replacement. */
int approvewrite(const Path *p);
/* Disk writers use a spare name until close succeeds. Both calls restore the
 * original path on failure; finishwrite must follow every successful stagewrite.
 * Only one replacement may be active: stagewrite reserves its publication names. */
enum { WRITE_DISCARD, WRITE_COMMIT, WRITE_STAGE, WRITE_SPARE };
unsigned char write_action(Path *p, char *name, const char *avoid, unsigned char action);
#define stagewrite(p,name) write_action(p,name,(const char *)0,WRITE_STAGE)
#define finishwrite(p,name,ok) write_action(p,name,(const char *)0,(ok) ? WRITE_COMMIT : WRITE_DISCARD)
#define write_spare(p,name,avoid) write_action(p,name,avoid,WRITE_SPARE)
unsigned char openreadtype(const Path *p, unsigned char lfn, unsigned char type);
unsigned char openread(const Path *p, unsigned char lfn);
int openwrite(const Path *p, unsigned char type);
unsigned char input(char *buf, unsigned int max, unsigned char mode);
/* Command entry points consume args/argc and use the shared workspaces. */
void dircmd(void);
void copycmd(unsigned char moving);
void typecmd(unsigned char printer);
void findcmd(void);
void editcmd(void);
/* 1: fits, 0: insufficient space, -1: capacity unknown. */
int editspace(const Path *p, unsigned int bytes);
int runbatch(unsigned char type);
void runcmd(unsigned char implicit, char *command);
void keycmd(const char *s);
unsigned char blockio(unsigned char dev, unsigned char track, unsigned char sector,
                      unsigned char writing);
unsigned char rawopen(unsigned char dev);
/* report=128 returns the model rather than the raw-operation family. */
unsigned char drivetype(unsigned char dev, unsigned char report);
unsigned char tracksectors(unsigned char track, unsigned char tracks);
unsigned char bam(unsigned char dev);
unsigned char copyrel(void);
void delcmd(void);
void volcmd(unsigned char stats);
void labelcmd(void);
void formatcmd(void);
void diskinitcmd(void);
void diskcopycmd(void);
void attribcmd(void);
/* Parsing and dispatch remain resident so a command can safely switch banks. */
int commandid(const char *s);
void help(int id);
unsigned char tokenize(char *s);
void executecommand(char *s);
void execute(char *s);
void bootsplash(unsigned char wait);
void renamecmd(void);
void direntry(unsigned int index, const char *shown, unsigned char soft);
void dirfooter(unsigned int files, unsigned int dirs, unsigned int blocks, unsigned char soft);

void bootstart(void);
unsigned char findoptions(unsigned char *flags, char **needle);
unsigned char typeoptions(unsigned char *mode, unsigned long *limit);
#endif
