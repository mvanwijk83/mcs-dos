# Native programs in MCS-DOS 2.3

**Development log · executable format 1 · API 1.0**

For the consolidated SDK, executable, API and resident programming reference,
see [PROGRAMMERS.md](PROGRAMMERS.md). Earlier milestones below describe the
implementation as it evolved.

This is the working specification for the 2.3 branch. Update the examples,
service table, limitations and verification notes together when behaviour
changes. The ABI is provisional until release. The last section records
design directions separately from the features a program can use today.

## Running a program

Native MCS-DOS programs are CBM PRG files with a `.EXE` suffix. They run
in the shell's user memory and return directly to the prompt or calling
batch file. MCS-DOS stays in memory. An ordinary C64 PRG still uses the
existing session save, launch and return mechanism.

Starting with build 26359.3, the only native executable suffix is `.EXE`.
Rename earlier development `.COM` files and update any explicit references
in batch files. The MCSD header, API 1.0, fixed $8000 origin and resident
relocation rules are unchanged. The files are for MCS-DOS on the C64.

The hardware development build (`node scripts/build-easyflash.js --native-dev`)
includes a one-line AUTOEXEC.BAT on drive 0. Put the current `dev/native.d64`
at `11:\USB1\UTILS\NATIVE.D64` on the Ultimate. At boot the script runs
`@MOUNT 11:\USB1\UTILS\NATIVE.D64 8: /P`. This replaces any image in
drive 8 without asking. The current drive stays at 0. Safe boot skips
AUTOEXEC. The standard build omits this machine-specific script.

On VICE or a machine without SoftIEC, mount the disk manually as drive 8.
Try these commands individually or run `DEMO.BAT` for a tour.

```bat
8:
HELLO
RUN TAIL "two words" /X
STATUS
ECHO %ERRORLEVEL%
SYSSTAT /V "two words" /X
SET SAMPLE=Hello
SYSSTAT.EXE /E SAMPLE
ARGPROBE.EXE TEST
INFO STATUS.EXE
HASH STATUS.EXE
FILETEST FRESH.BIN
HASH FRESH.BIN
DEMO
BATEDIT DEMO
FILEMAN
NIBBLES
```

| File | What to look for |
|---|---|
| [EVENTS.EXE](sdk/events.c) | [Interactive callback demo](#phase-10c--interactive-events). EVENTS CHECK prints one set of counters per instance. |
| [SNAP.EXE](apps/snap/resident.c) | [Text screenshots](#phase-10f--snapcom) from an empty shell prompt. |
| [CLOCK.EXE](apps/clock/resident.c) | [Clock widget](#phases-11c11d--clockcom) with local date, time and uptime on row 25. |
| [RWRITE.EXE](sdk/rwrite.c) | [Deferred writes and seeks](#phase-10e3--resident-writes-and-seeking) on a disposable SEQ file. |
| [RREAD.EXE](sdk/rread.c) | [Read a sample or request file information](#phase-10e2--read-only-resident-file-services) from a deferred C callback. |
| [ATSR.EXE](sdk/atsr.s) | Installs a ca65 counter. See [resident programs](#resident-programs). |
| [CTSR.EXE](sdk/ctsr.c) | Installs an Oscar64 counter. [CTSR CHECK](sdk/ctsr-install.c) messages all instances of both examples. |
| [STATUS.EXE](sdk/status.s) | Returns 42 without printing. Check the exit code immediately. |
| [HELLO.EXE](sdk/hello.s) | Prints a greeting through standard output. |
| [VERSIONS.EXE](sdk/versions.s) | Queries and displays shell 2.3 and API 1.0 independently. |
| [TAIL.EXE](sdk/tail.s) | Shows the command tail in brackets, including quotes and interior spaces. |
| [LIMIT.EXE](sdk/limit.s) | Checks the entry registers against GETMEM and displays the first byte outside the allocation. |
| [PROBE.EXE](sdk/probe.s) | Run `PROBE.EXE TEST` to check bounds, unknown calls and zero-page preservation. With no argument it prints usage. |
| [LEAVE.EXE](sdk/leave.s) | Calls EXIT inside a subroutine. The caller receives 37. |
| [CHELLO.EXE](sdk/chello.c) | Prints a greeting from C and returns 23 from main. |
| [CRC16.EXE](sdk/crc16.c) | Computes CRC-16/CCITT-FALSE over the PETSCII tail. Try `CRC16.EXE 123456789` for `CRC16=29B1`. |
| [CTEST.EXE](sdk/ctest.c) | Exercises the C runtime. Returns zero on success, or 73 via nested EXIT with the lowercase argument `exit`. |
| [SYSSTAT.EXE](sdk/sysstat.c) | Shows versions, logical drive, current directory and total allocation. /V lists arguments. `/E name` reads a stored or system information variable. `/S name value` updates a stored variable. Use `""` to remove it. |
| [OPTEST.EXE](sdk/optest.c) | Exercises [single-file and directory changes](#file-and-directory-changes). Use disposable files. |
| [DIRPAGE.EXE](sdk/dirpage.c) | `DIRPAGE [directory [offset]]` prints up to 19 entries in filesystem order. `DIRPAGE /D [upper]` lists drive numbers. |
| [DRIVEINFO.EXE](sdk/driveinfo.c) | Reports one logical drive, its backing device, filesystem, capabilities and available space. Try `DRIVEINFO`, `DRIVEINFO 0` or `DRIVEINFO 11`. |
| [PATHINFO.EXE](sdk/pathinfo.c) | Shows the launched program, working directory and logical and backing paths for an optional argument (default dot). |
| [ENVTEST.EXE](sdk/envtest.c) | Displays system information, country, clock and workspace. Supply a nonempty file such as STATUS.EXE to test stream protection. |
| [ARGPROBE.EXE](sdk/argprobe.s) | With TEST, checks exact fit, short buffers, invalid addresses and missing argument handling from ca65. |
| [OUTTEST.EXE](sdk/outtest.c) | Demonstrates colour and separate console and standard output. LONG crosses buffer boundaries. EXIT returns 37. |
| DEMO.BAT | Runs twelve examples, displays exit codes and resumes after EXIT. |
| [INFO.EXE](sdk/info.c) | Show type, blocks, exact bytes when available and lock state. |
| [HASH.EXE](sdk/hash.c) | Compute CRC-16/CCITT-FALSE of a file. The FILETEST pattern gives D433. |
| [FILETEST.EXE](sdk/filetest.c) | Supply a fresh name on writable media. Creates a 513-byte SEQ, tests append, abort and independent readers, and leaves the verified file for inspection. |
| [IOTEST.EXE](sdk/iotest.c) | Supply a FILETEST pattern file, a fresh output name and a search mask. Tests positions, concurrent output and wildcard iteration. Leaves a verified four-byte SEQ. |
| [XDIR.EXE](sdk/xdir.c) | Cross-directory transfers and two-pass processing with the public API. Use disposable sibling directories. See [Phase 6C](#phase-6c-cross-directory-qualification). |
| [BATEDIT.EXE](apps/batedit/README.md) | Full-screen batch editor. Try `BATEDIT DEMO`, then RUN/STOP and N to leave the example unchanged. |
| [FILEMAN.EXE](apps/fileman/README.md) | Two-pane browser. Cursor keys navigate, F1 chooses a drive, RETURN enters a directory, SPACE selects and RUN/STOP exits. |
| [MARC.EXE](apps/marc/README.md) | Create, extract, list and test flat LHA archives. See [Phase 7](#phase-7-marc). |
| [NIBBLES.EXE](apps/nibbles64/README.md) | Single-player QBasic Nibbles adaptation. Use WASD or joystick port 2, Space or fire to start, P to pause and Q to exit. Run separately from DEMO.BAT. |

### BATEDIT.EXE

[Source](apps/batedit/batedit.c) and [build script](apps/batedit/build.js).
This standalone editor adapts EDIT's packed CR document to the Oscar64
workspace layout. The 5,814-byte image, 194 bytes of BSS and padding,
72 bytes of fixed frames and 32 bytes of stack reserve total 6,112 bytes.
After the 25-byte DOS descriptor the maximum document is 2,055 bytes.
GETMEM determines the actual limit on each launch. FOPEN and FREAD load
SEQ files into that buffer. A separate one-byte EOF probe distinguishes
an exact fit from overflow. FWRITE, FCLOSE and FABORT handle staged saves.
On exit the editor restores shell colours, clears the screen with DOSCLS
and writes the three-line version banner through DOSCONWRITE. The prompt
supplies the blank line that follows.

The dark Petmate layout uses a black background and border, dark gray
frame, light gray continuation marks and a white status line. The Free
counter shows workspace capacity minus the current normalized document
length. A CR costs one byte. Three- and four-digit line numbers reuse
the left margin to keep the quit hint fixed. Each key writes the final
characters and padding directly. Clearing the strip ahead of the redraw
can expose blank cells while the VIC-II scans the bottom row.

Built-in EDIT also displays free bytes, with its original cyan status
bar. It counts the 960-byte scratch area plus the largest available
payload at entry (9,127 bytes total on an empty system). It reserves
that payload only when needed. The label shortens to F: if the line
and column together require six or more digits.

The build packs command names and aliases into a PETSCII table with bit
7 marking each final letter. The scanner follows command positions in IF
and FOR, and computes attributes for only 38 visible cells per line.
[Percent tests](tests/batedit-percent.js) check positional parameters and
adjacent expansions both while typing and after loading a file.
Vertical scrolling copies screen and colour RAM one row at a time.
The KERNAL is hidden briefly to read screen RAM. Interrupts resume
between rows. No resident code, API extensions or cartridge changes
are needed.

[VICE layout and I/O checks](tests/batedit.js) derive their sample from
the Petmate sketch and expect green GOTO targets. The [timing test](tests/batedit-timing.js)
counts cycles from GETIN to the next GETIN. One run measured 14,096 for
an ECHO edit, 42,162 for IF, 96,309 for splitting a line, 50,022 for
scrolling one row and 297,237 for HOME with a full redraw. These are
sample costs and vary with the text, cursor position and interrupt timing.

### Finding programs and batch files

You can omit `.EXE` or `.BAT` at the prompt, in a batch file and after
`RUN`. For example, `SYSSTAT /V`, `8:SYSSTAT /V` and `RUN "SYSSTAT" /V`
can all run SYSSTAT.EXE. A built-in command always wins at the prompt.
Use `RUN VER` or `VER.EXE` to invoke a file that shares the name VER.

For `NAME` on drive 8 the shell tries the following candidates in order.

| Order | Candidate |
|---|---|
| 1 | Exact NAME in the current directory, preserving ordinary C64 program names |
| 2 | NAME.EXE in that directory |
| 3 | NAME.BAT in that directory |
| 4 | 0:NAME.EXE on the cartridge |
| 5 | 0:NAME.BAT on the cartridge |

An explicit drive or directory, including `8:`, `A:` and `.\`, confines
lookup to the specified location. A dot in the final component selects an
exact filename. For example, `SYSSTAT.EXE` never falls back to the
cartridge. Use `0:SYSSTAT` to request the cartridge copy directly. There
is no automatic search of other disk drives or PATH. Cartridge fallback
leaves the caller's current drive and directory in effect.

The first existing name ends the search. A data file can therefore shadow
an application, and a damaged local EXE never silently runs a BAT or a
cartridge copy. Directory errors stop lookup. The 16-byte filename limit
leaves up to 12 bytes for a stem when appending a suffix. Longer names
remain available as exact names. Wildcards never receive a suffix.

GETARG(0) reports the invoked spelling, including any drive or path.
GETCMDLINE retains the argument text. The shell adds no suffix to batch
parameter %0 either. CALL keeps its existing batch-only lookup rules.

The existing shell handles expansion, quoting, redirection syntax and the
33-token limit before launch. With explicit RUN, an unquoted `/?` requests
shell help and the C64 `/A address` form is rejected for EXE programs.

### Lookup timing

The [lookup benchmark](tests/native-lookup-benchmark.js) measures the
linked shell in PAL VICE with true 1541 emulation and IEC traps disabled.
Build 26347.1 ran the same 21-byte program three times per spelling on
each medium. STATUS.EXE was ninth in both ten-entry directories. Each
sample starts at runcmd and ends before openreadtype, excluding typing,
program loading and execution. All 18 launches returned 42.

| Medium and command | Median lookup | Median after directory read | Median excluding directory read |
|---|---:|---:|---:|
| Cartridge, STATUS.EXE | 159.32 ms | 2.31 ms | 10.82 ms |
| Cartridge, STATUS | 161.15 ms | 6.14 ms | 12.60 ms |
| 1541, STATUS.EXE | 4,228.82 ms | 2.32 ms | 356.46 ms |
| 1541, STATUS | 4,497.82 ms | 5.97 ms | 357.63 ms |

After the directory is available, searching the extra name costs about
3.8 ms on cartridge and 3.7 ms on the 1541. The shorter token saves some
processing earlier in dispatch. Excluding the directory read from each
sample gives a net difference of 1.8 ms and 1.2 ms respectively. The
1541 directory reads themselves varied from 3.87 to 4.14 seconds. Disk
timings depend on drive state and command order. These figures apply to
this directory size and the emulated devices.

From drive 8, REMOTE took 4.65 s to find a cartridge-only REMOTE.EXE.
An explicit 0:REMOTE.EXE took 160 ms. Use a drive prefix in batch jobs
when the intended location is known.

[findfile](src/filemgmt.c) reuses the directory for subsequent suffixes
on the same device and path. Moving drive identification into the cache
miss path reduced the 1541 interval from the first failed probe to opening
STATUS.EXE from about 177 ms to 3.9 ms. [nav_finish](src/navigation.c)
invalidates the cache between commands to allow disk swaps. Streaming
host backends do not populate this cache.

### Launch timing on NATIVE.D64

[The launch benchmark](tests/native-launch-benchmark.js) measures PAL
cycles from runcmd to native_enter, excluding typing, application code
and return to the prompt. Build 26347.12 used true 1541 emulation with
IEC traps disabled. Each column gives the median of three launches in
seconds. Lookup includes the directory operation. The body excludes
the 18-byte header. Totals include open, header, EOF, close and setup.

| Command from 8: | Directory | Lookup | Open | Body | Total |
|---|---:|---:|---:|---:|---:|
| MARC | 7.49 | 7.85 | 1.06 | 18.11 | 27.11 |
| MARC.EXE | 7.49 | 7.85 | 1.06 | 18.07 | 27.06 |
| STATUS | 7.33 | 7.69 | 0.65 | 0.01 | 8.41 |
| 0:MARC (cartridge copy) | 0.14 | 0.15 | 0.06 | 0.99 | 1.23 |
| MARC (experimental filter) | 1.95 | 2.31 | 1.06 | 18.11 | 21.57 |

MARC.EXE occupied 7,240 bytes on disk, STATUS.EXE 21. The candidate
disk contained 20 EXE files and DEMO.BAT. The loader reads the header
and body sequentially from one open file. It checks the header and
available space before reading the body. The observed body rate was
about 399 bytes/s for MARC on this emulated drive.

The experimental run substituted `$0:MARC*` for `$` at KERNAL SETNAM
in a disposable VICE session. Only one entry matched. This row
predates the buffered implementation below.

### Filtered 1541 command lookup

Build 26347.14 uses the physical model established by path resolution.
For 1541 and 1541-II root directories, [command_scan](src/fileutil.c)
requests `$0:NAME*` for an extensionless command or `$0:NAME.EXE` for
a literal EXE name. A valid cache, an unsupported model, a subdirectory
or a DOS filter metacharacter selects the general resolver.

The scan uses logical file 6, secondary address 0 and the existing
128-byte channel buffer. It consumes the directory load address,
header, matching records and free-block footer, then closes the
channel. Only names and file types go into the directory workspace.
The local match count expires with the lookup. The full-directory
cache remains invalid. A failed scan stops resolution, including
cartridge fallback. A successful scan still checks the exact PETSCII
name, EXE and BAT in that order, independent of directory order.
A cartridge fallback uses its own ordinary lookup. The batch loader
accepts the resolved file type to avoid another directory read.
Startup and CALL retain their own lookup paths.

On the same NATIVE.D64 and PAL VICE settings, the medians of three
launches per spelling were as follows. Lookup ends at openreadtype.
The filtered directory interval runs from location_file until the
start of channel_close. Totals use the same endpoints as 26347.12.

| Command | Lookup (s) | Body (s) | Total 26347.12 (s) | Total 26347.14 (s) |
|---|---:|---:|---:|---:|
| MARC | 1.305 | 18.115 | 27.109 | 20.546 |
| MARC.EXE | 1.406 | 18.118 | 27.056 | 20.657 |
| STATUS | 1.290 | 0.015 | 8.414 | 2.013 |
| 0:MARC | 0.148 | 0.987 | 1.231 | 1.232 |

A second run using the stock VICE 1541-II ROM (`--1541ii`) gave
20.553 seconds for MARC, 20.645 for MARC.EXE and 2.012 for STATUS.
These VICE measurements used stock ROMs.

On a C64 Ultimate running firmware 1.1.0, the developer hand-timed
one launch per program and KERNAL after the lookup optimization.

| Program | Standard KERNAL | DolphinDOS |
|---|---:|---:|
| MARC | About 22 s | About 5 s |
| STATUS.EXE | About 3 s | Under 2 s |

These approximate end-to-end times compare KERNALs on the same machine.
They do not isolate lookup time or measure the change from an earlier
build. JiffyDOS was unavailable. Retain the KERNAL loader for 2.3 and
the manual's recommendation to use a speeder KERNAL. A custom fastloader
is deferred.

Savings depend on the directory size, number of matching names and
drive state. On the separate ten-entry STATUS disk, lookup took
0.987 seconds for STATUS and 0.903 seconds for STATUS.EXE. Cartridge
fallback from drive 8 took 1.057 seconds for REMOTE and 0.160 seconds
for an explicit 0:REMOTE.EXE. The 18 launches all returned 42.

A [72-byte assembly experiment](tests/native-transfer.s) replaced
Oscar64's body reader only in disposable VICE memory. It retained
KERNAL CHKIN, CHRIN, READST and CLRCHN and checked all 7,222 loaded
bytes against MARC.EXE. On build 26347.13 the median body time changed
from 18.1125 to 18.0519 seconds. On 26347.14 the corresponding times
were 18.1145 and 18.1017 seconds. This small gain did not justify
maintaining a separate reader. The cartridge uses the existing
bounded loader and unchanged KERNAL calls.

### Redirecting native output

```bat
OUTTEST
OUTTEST > REPORT.TXT
RUN OUTTEST LONG >> REPORT.TXT
TYPE REPORT.TXT
SYSSTAT.EXE /V > 0:INFO.TXT
OUTTEST.EXE EXIT > NUL
ECHO %ERRORLEVEL%
```

The coloured heading always appears on the screen. Only the standard
output goes into REPORT.TXT. The last example discards that output and
returns 37. Use `>` for a new or replacement SEQ file and `>>` to append.
CON selects the console, NUL discards output and PRN selects the configured
printer. Devices accept only `>`. Input remains the application's responsibility.

The shell resolves the target during parsing but waits until the program
has loaded and passed all checks before preparing it for output. A missing,
malformed or oversized program leaves an existing target alone. After a
valid launch, `STATUS.EXE > EMPTY.TXT` has the same file effect as
`REM > EMPTY.TXT`, even though STATUS returns 42. A program that only
writes directly to the screen also produces an empty text file. On the
VICE 1541 a newly closed empty SEQ file contains one CR ($0D).
Only a bare REM followed by the operator requests redirection.
The line `REM a > b` remains an ordinary comment. Never redirect
onto the running program or a live batch source. MCS-DOS checks resolved
device, directory and filename including SUBST mappings.

Native output stays private until finalization. A conflicting file open
cancels the redirected output and keeps the original. A nonzero program
return alone still publishes output. Check ERRORLEVEL after redirection. A delayed write failure turns
a successful return into 1. A nonzero application status takes precedence.

### If a program does not start

If `CD \USB1` reports “Subdirectories not supported” on a C64 Ultimate,
check the CRT before investigating the disk. MCS-DOS sets the EasyFlash
subtype at file offset `$1A` to 1 to keep the Command Interface available.
VICE 3.10 EasyFlash write-back resets this byte to 0. On firmware 1.1.0
this can hide the interface even when the settings still show Enabled.
The shell then cannot identify SoftIEC or probe its legacy protocol.

Use the original build for hardware. Compare it with `SHA256SUMS.txt`
before copying. Run VICE with `+easyflashcrtwrite` to disable write-back,
or use a separate writable copy if you need to save cartridge changes.
For an already running session, reapply Enabled and run `SYSINFO`.
This restored legacy drive 11 and access to `\USB1\UTILS` without a reset.

| Message | Meaning and remedy |
|---|---|
| File not found | Check the drive, path and complete filename. |
| Invalid EXE executable | Check the CBM type, load address, signature, entry, sizes and file length. A short or failed read can also produce this message. |
| Unsupported EXE version | Check the format, required API, flags and reserved byte. |
| Out of memory | The contiguous space at $8000 is too small. Inspect MEM /C or try running outside the batch. |

A failed launch sets ERRORLEVEL to 1. A bad EXE file never falls through
to the C64 launcher. A live batch retains its allocation and can handle
the failure with `IF ERRORLEVEL 1`. As usual this comparison means
greater than or equal to 1. A successful application chooses its own
8-bit exit status.

## Writing a program

This complete ca65 example uses [mcsdos.inc](sdk/mcsdos.inc). The include
defines service numbers, emits the header and maps source text to the
mixed-case PETSCII used by the shell.

```asm
        .include "mcsdos.inc"
        native start, 0
start:  callptr DOSWRITE, greeting
        rts
greeting:
        .byte "Hello from MCS-DOS!",13,0
image_end:
```

The second argument to `native` is the extra zero-filled reservation.
The assembler calculates the image length from labels. [TAIL](sdk/tail.s)
reserves 128 bytes and uses `image_end` as its buffer. The buffer takes no
disk space. Keep the reservation large enough for all uninitialized data,
software stack and minimum heap required by your runtime.

### Writing a C program with Oscar64

The tested compiler is Oscar64 1.32.273.0. Include
[mcsdos.h](sdk/oscar64/mcsdos.h) and define `int main(void)`. The SDK
supplies the startup and links the wrappers used by your program.

```c
#include <mcsdos.h>

int main(void)
{
    char tail[128];
    if (dosgetcmdline(tail)) return 1;
    if (doswrite(tail)) return 1;
    return doswrite("\n");
}
```

Save this as `repeat.c` and run the following command at the project root.
Oscar64 must be on PATH or installed under OSCAR64_HOME. Node.js and
Oscar64 suffice for the C build.

```text
node sdk/oscar64/build.js repeat.c
```

Store `build/native-c/repeat.exe` as a PRG. Run `REPEAT.EXE Hello` to print
the tail. The builder accepts one source file and its Oscar64
`#pragma compile` dependencies. Use a basename of 1–12 letters, digits,
hyphens or underscores to leave room for the suffix. The output directory
also contains the binary, map and assembly listing for inspection.

| Wrapper | Return value or effect |
|---|---|
| `dosgetversion()` | Shell version as a 16-bit word, currently $0203 |
| `dosgetapi()` | API version as a 16-bit word, currently $0100 |
| `dosgetargc()` | Argument count including the program name |
| `dosgetarg(index, buffer, capacity)` | Copy one argument. Supply 128 bytes for any index. |
| `dossetenv(name, value)` | Update the parent shell's environment. Supply an empty string to remove a name. |
| `dosgetenv(name, buffer, capacity)` | Copy a stored or system information variable. Supply 33 bytes for SET values or 136 for all results. |
| `dosgetcountry(&country)` | Fill a DosCountry record. |
| `dosgetdatetime(&dt)` | Read one DosDateTime snapshot. |
| `dosgetbootdatetime(&dt)` | Read the DosDateTime captured at startup without accessing a device. |
| `dosgetprogram(buffer, capacity)` | Full logical executable path including .EXE |
| `dosresolvepath(path, buffer, capacity)` | Make an absolute logical path |
| `dostruename(path, buffer, capacity)` | Expand an absolute or relative path through SUBST |
| `dosgetdrive()` | Numeric logical drive, including a SUBST alias |
| `dosgetcwd(buffer, capacity)` | Logical path from the root, up to 129 bytes including NUL |
| `dosabortcheck()` | Nonzero after RUN/STOP |
| `dosgetmem()` | 16-bit exclusive limit address, not a byte count |
| `dosgetcmdline(char *buffer)` | Zero on success, otherwise a DOS error. Supply 128 writable bytes. |
| `doswrite(const char *text)` | Zero on success, otherwise a DOS error. Output uses the shell's PETSCII text path. |
| `dosputchar(unsigned char c)`, `dosnewline()` | Write one character or end a line. Return status. |
| `doswritebuf(const char *text, unsigned int count)` | Output exactly count bytes as text. Returns status. |
| `dosconwrite(const char *text)` | Write a terminated string directly to the console. Returns status. |
| `dosisredirected()` | 0 for console, 1 for any other destination. |
| `doscls()` | Clear the console and home the shell cursor. Returns status. |
| `dosexit(unsigned char status)` | Ends the application even from a nested function. |

The three string queries return zero on success or an error code. Pass
the actual capacity in bytes, including space for NUL. The compiler's
`-psci` option maps string literals to PETSCII. The wrappers do not redirect
standard C streams. Use `doswrite` for DOS output. Return from main or use
`dosexit`. The stock C64 exit and abort paths assume a different startup.

This example prints each argument on its own line. Starting at 1 skips
the program name. Cancellation returns 3 to the calling batch.

```c
#include <mcsdos.h>

int main(void)
{
    char arg[128];
    unsigned char count = dosgetargc();
    for (unsigned char i = 1; i < count; ++i) {
        if (dosabortcheck()) return 3;
        if (dosgetarg(i, arg, sizeof(arg))) return 1;
        if (doswrite(arg) || doswrite("\n")) return 1;
    }
    return 0;
}
```

#### Stack, heap and automatic sizing

The [builder](sdk/oscar64/build.js) measures the linked layout for each
program. It uses the installed Oscar64 runtime for arithmetic and allocation
and replaces the BASIC startup. A measuring link finds the aligned heap
start after code, data and BSS, and the space Oscar64 assigns at fixed
addresses for nonrecursive function frames. A second link packs those
frames immediately above the configured heap. This keeps all fixed
addresses inside the minimum even when a batch occupies high memory.
The builder checks the link map and emits the PRG prefix and format 1
header. It rejects the optional user zero-page section, which the startup
does not initialize. Leave the compiler's zero-page configuration at its
default and respect the system workspace when using inline assembly.

```text
$8000   header and JMP
$8010   Oscar64 startup, then code and initialized data
        BSS and alignment padding
        fixed heap for malloc/free
        compiler-assigned frames and padding
        guaranteed software stack space
        additional software stack space if available
limit   first byte owned by DOS
```

The [startup](sdk/oscar64/startup.c) initializes Oscar64's software stack
pointer at $23/$24 to the limit supplied in X/Y minus two. The stack grows
down. The low byte of main's return value becomes ERRORLEVEL. The loader
already cleared the uninitialized part of the minimum. No shell rebuild
or resident memory is needed to add a C program.

The default minimum stack reservation is 256 bytes. Programs linked with
malloc/free get a 256-byte heap by default. Others reserve no heap.
Override these settings when necessary. The heap is rounded up to eight
bytes and includes allocator overhead. Additional memory at launch extends
the stack space only in the default configuration. The builder rejects a minimum over 8,167 bytes.

```text
node sdk/oscar64/build.js sdk/chello.c --stack 512 --heap 128 --out build/custom
```

The map's STACK section describes the linker reservation beside the fixed
frames. The actual downward-growing stack starts at the runtime limit.
Neither compiler analysis nor the loader guarantees that recursive calls
fit the reserved stack. Budget for worst-case recursion and test with
less free memory. The hardware return stack on page one is also finite.

### Optional Oscar64 workspace

The preceding stack layout is the default. Build with `--workspace` or
`{workspace:true}` to cap the downward-growing stack at the declared
minimum. The initial software stack pointer then equals $8000 plus the
minimum minus two. The default stack budget remains 256 bytes.

```text
node sdk/oscar64/build.js sdk/envtest.c --workspace --stack 256
```

All builds can read `dosgetimagesize()` and `dosgetminimum()` from
the header. `dosgetextrasize()` subtracts the minimum from the current
allocation. Only workspace builds expose `dosgetworkspace()` and
`dosgetworkspacesize()`. This uninitialized range starts at $8000 plus
the minimum and ends immediately before GETMEM. Its size may be zero.
Use it only while the application owns the allocation. A calling batch
can reduce it. The heap and fixed frames remain below the stack.

### Full-screen C example

[Nibbles](apps/nibbles64/nibbles.c) exercises a real-time application
using the existing display, KERNAL keyboard input, joystick port 2 and
SID. It calls only EXIT. With Oscar64 1.32.273.0 the image occupies
5,060 bytes. BSS and alignment add 1,796 bytes, compiler frames and
padding 56, and minimum stack 256. The resulting 7,168-byte minimum
leaves 999 bytes at an otherwise empty prompt. Each step moves one
8×8 character across the 38×22 interior. The game uses standard text
mode and per-cell color RAM for walls, digits and Sammy.
This illustrates why a larger game can fit at the prompt yet fail to
launch inside a large batch. See the [port notes](apps/nibbles64/README.md)
for details on preserving shell resources.

### File layout

Offsets count from the first byte on disk. Words are unsigned and
little-endian. The loader removes the two-byte CBM prefix. The following
16 bytes remain in memory and count towards both size fields.

| File | RAM | Length | Field |
|---|---|---:|---|
| $00 | — | 2 | Load address $8000, bytes 00 80 |
| $02 | $8000 | 3 | Absolute JMP ($4C) to an address from $8010 through the final loaded byte |
| $05 | $8003 | 4 | Magic MCSD, literal bytes $4D $43 $53 $44, independent of character mapping |
| $09 | $8007 | 1 | Format version 1 |
| $0A | $8008 | 1 | Minimum API major |
| $0B | $8009 | 1 | Minimum API minor |
| $0C | $800A | 1 | Flags, zero for ordinary images or $01 for staged loading |
| $0D | $800B | 2 | Exact image length including header and excluding CBM prefix |
| $0F | $800D | 2 | Minimum allocation, at least the image length |
| $11 | $800F | 1 | Reserved, zero |
| $12 | $8010 | variable | Code and initialized data, or the [staged extension](#staged-executable-extension) followed by code and data |

#### Staged executable extension

Flag $01 adds three little-endian words. Both image lengths include the
22-byte extended header and exclude the two-byte CBM prefix.

| File | RAM | Field |
|---|---|---|
| $12 | $8010 | Initial image length |
| $14 | $8012 | Initial minimum allocation |
| $16 | $8014 | Selector entry address |

The initial image must be longer than 22 bytes and shorter than the full
image. Both entry addresses lie from $8016 through the last initial byte.
Each minimum covers its image. The initial minimum cannot exceed the full
minimum, and the full minimum cannot exceed 8,167 bytes. All other flag
bits and the reserved byte remain zero. Older loaders reject the flag.
See [STAGE.EXE](sdk/stage.s) for a complete ca65 example.


The only accepted API requirements today are 0.0 (service-free Phase 1
programs such as STATUS) and 1.0. All services under development for the
first public release belong to API 1.0. The Oscar64 builder and the ca65
`native` macro both request 1.0. Rebuild any earlier development binaries
that requested a higher minor version. Format, shell and service versions are
independent. The intended compatibility rule for future APIs is the same
major version with a supported minimum minor version.

### Memory and entry contract

MCS-DOS calls $8000 with A zero. X contains the low byte and Y the high
byte of the **exclusive upper limit**. Never write at or above that limit.
The loader clears the range from image end to minimum allocation. Remaining
space up to the limit has unspecified contents.

| Region | Ownership during a call |
|---|---|
| $02–$8F | Saved at entry and exchanged for shell context on API calls |
| $0100–$01FF | Shared 6510 hardware stack. Keep it balanced for RTS. |
| $09FC | Stable system call entry point |
| $8000 to limit minus one | Foreground application, including header, data and runtime |
| limit to $9FFF | Allocation records and other owners. Leave untouched. |
| $C300–$C42F | Shell command scratch reserved for the native call frame |
| $C430–$C6BF | DOS file table and reserved command scratch |
| $C800–$CFFF | Shell software stack and compiler frames |

The full workspace spans $8000–$9FFF, or 8,192 bytes. On an empty system
the current 25-byte allocation descriptor leaves **8,167 bytes** and an
exclusive limit of $9FE7. These last two values are examples. Always use
the limit supplied at launch. A batch or CALL context lowers it.

Only one foreground application can run. The allocator's first existing
block bounds the available prefix, even if a larger gap exists elsewhere.
The loader never evicts, moves or terminates an earlier allocation to make
room. This also applies to installed residents. The 6510 provides no isolation
against an application that disregards its bounds.

KERNAL and I/O are visible with $01=$36 and the cartridge hidden
($DE02=$04). Restore this mapping before calls and return. Do not call DOS
from an interrupt. Restore any changed interrupt vectors, display and
device state, and close only channels you own. The shell maintains open
channels of its own. Avoid CLALL. Applications can use KERNAL services
directly but must respect the shell's memory and channel ownership.

### Reading MEM and MEM /C

`MEM` accounts for 65,536 bytes once, by address range. The summary
describes the shell at the prompt, including fixed reservations even
when their buffers are empty.

| Category | RAM covered |
|---|---|
| Resident shell | $0A00 through the last byte before the linker's BSSEnd |
| DOS workspace | $0400–$09FF, $C000–$CFFF, $E000–$E53F and $E800–$FD9F. Includes cartridge support, stacks, scratch, display and history. |
| ROM window (shared) | $A000–$BFFF, including DOS state held in the RAM beneath the selected command bank |
| Reserved for C64 | $0000–$03FF, $D000–$DFFF and the remaining reservations beneath KERNAL ROM |
| User space | $8000–$9FFF, including both free and allocated bytes |
| Unused | BSSEnd through $7FFF. This space is available for shell growth only. |

The second section details the same user space. Allocated includes the
descriptor of each existing block. Free is total user space minus
Allocated, including every gap. Largest program size uses the same
[capacity calculation](src/memory.h) as the native loader, allowing for
one new descriptor. Free gaps above the first block can still hold other
allocations. They cannot extend a program starting at $8000.

`MEM /C` lists individual blocks before the same summary. The block
sizes add up to Allocated. MEM counts rows within the active viewport,
including blank lines and full-width module rows. It pauses between
the list and the 17-row summary when the summary fits on a new page
but would overflow the current one. Shorter viewports also paginate
within the summary. RUN/STOP cancels at the pause. `SET PAGE=OFF` and
output redirection suppress paging.

The module list uses the full 40 columns. With US number formatting,
CLOCK installed first and SNAP second, the rows look like this.

```
ID  Name             Area       Size St
--- ---------------- --------- ----- ---
  2 SNAP.EXE         8D67-979C 2,614 RES
  1 CLOCK.EXE        979D-9FFF 2,147 RES
```

Only residents have an ID. Area gives the inclusive hexadecimal address
range, including the block descriptor. Size is in bytes and uses the
current country's thousands separator. RES means resident, RUN means
running and W means waiting. Saved CALL state has no execution status.

For example, install CLOCK first, then SNAP. With the current movable
versions, removing CLOCK lets DOS move SNAP up by 2,147 bytes.
MEM reports 5,578 bytes free and a largest program size of 5,553 bytes.
CLOCK can now reinstall in either order. A fixed resident of the same
size in that position would leave only 3,406 bytes for a foreground program.

## API 1.0

The public SDK prefix is `dos` without a separator, so service names
can be entered using PETSCII. C uses `doswrite`, `dosgetarg` and `dosexit`.
The ca65 equivalents are `DOSWRITE`, `DOSGETARG` and `DOSEXIT`, with
`DOSAPI` for the gateway. Include filenames remain `mcsdos.h` and
`mcsdos.inc`. The source rename leaves service numbers and executable
bytes unchanged. The fourteen Phase 4 examples rebuilt into a byte-identical D64.

Load A with the service number and call `JSR $09FC`. For pointers and words,
X is low and Y high. For versions, X is major and Y minor in binary.
Returning services clear carry and set A to zero on success. On failure
they set carry and return an error in A. Test carry immediately. Treat
other flags and unspecified registers as volatile.

| A | Name | Input | Result |
|---|---|---|---|
| $00 | EXIT | X = status | Does not return. Discards application stack frames. |
| $01 | GETVERSION | — | X/Y = shell version, currently 2 and 3 |
| $02 | GETAPI | — | X/Y = API version, currently 1 and 0 |
| $03 | GETCMDLINE | X/Y = destination | Copies the expanded command tail, terminated by zero |
| $04 | GETARGC | — | X = argument count including the program |
| $05 | GETARG | X/Y = request | Copy argument by zero-based index |
| $06 | GETMEM | — | X/Y = exclusive limit, identical to the entry value |
| $07 | ABORTCHECK | — | X = cancellation flag |
| $10 | PUTCHAR | X = byte | Write one PETSCII character to standard output |
| $11 | WRITE | X/Y = source | Writes a zero-terminated PETSCII string through shell standard output |
| $12 | WRITEBUF | X/Y = request | Two little-endian words, source address followed by byte count |
| $13 | NEWLINE | — | End a line on standard output |
| $14 | CONWRITE | X/Y = source | Print a zero-terminated PETSCII string directly on screen |
| $15 | ISREDIRECTED | — | X = 0 for console, 1 for file, printer or NUL |
| $16 | CLS | — | Clear the viewport and home the cursor within it. Leaves redirected output alone. |
| $17 | GETVIEWPORT | — | X = top row, Y = height |
| $18 | SETVIEWPORT | X = top row, Y = height | Set a temporary full-width console viewport |
| $20 | GETENV | X/Y = request | Copy a stored or system information variable |
| $21 | GETCOUNTRY | X/Y = destination | Copy a 13-byte locale record |
| $22 | GETDATETIME | X/Y = destination | Copy one 7-byte binary clock snapshot |
| $23 | GETDRIVE | — | X = logical device number, Y = DOS drive-letter mode flag |
| $24 | GETCWD | X/Y = request | Copy the current logical directory without a drive prefix |
| $25 | GETPROGRAM | X/Y = request | Copy the logical executable path selected by the loader |
| $26 | RESOLVEPATH | X/Y = request | Normalize a logical path |
| $27 | TRUENAME | X/Y = request | Normalize and apply SUBST |
| $28 | GETDRIVEINFO | X/Y = request | Copy a five-byte [drive record](#storage-queries) |
| $29 | GETDISKFREE | X/Y = request | Copy a seven-byte [free-space record](#storage-queries) |
| $2A | SETENV | X/Y = request | [Set or remove a stored variable](#setting-environment-variables) |
| $2B | GETDRIVES | X/Y = request | Copy a four-byte availability bitmap |
| $2C | GETBOOTDATETIME | X/Y = destination | Copy the [7-byte boot timestamp](#boot-time-and-uptime) |
| $30 | KEEP | X/Y = installation request | [Install a resident](#resident-programs) and terminate |
| $31 | FINDTSR | X/Y = signature and previous ID | X = instance ID, zero when exhausted |
| $32 | REMOVETSR | X = instance ID, Y = 0 | Force removal |
| $33 | CALLTSR | X/Y = message request | X = resident reply |
| $34 | KEEPVIEWPORT | X/Y = 18-byte installation request | Install a resident with a persistent [viewport](#phase-11b--full-width-console-viewport) |
| $35 | KEEPMOVE | X/Y = 22-byte installation request | Install a [movable resident](#phase-13--movable-residents) with an optional viewport |
| $40–$55 | File services | See [requests and results](#native-file-services) | Streams, metadata, diagnostics, reader positioning, directory search and changes |

### Storage queries

`dosgetdrives(upper, &mask)` takes an unsigned long output. X/Y points
to the upper bound byte followed by the destination pointer. Zero selects
15. Other valid bounds are 8 through 30 inclusive. Bit 0 represents the
cartridge. Bits 8 through 30 include IEC listeners up to the bound and
all known logical SUBST mappings, including aliases above it. Other bits
are clear. This is a presence check. It does not open a disk, validate an
alias target or establish media readiness. An active stream or redirection
returns DOSBUSY. Invalid bounds and buffers return DOSINVALID.

Call `dosgetdriveinfo(drive, &info)` and `dosgetdiskfree(drive, &space)`
with a logical drive number (0 for cartridge, 8 through 30 for IEC).
Use `dosgetdrive()` for the current number. DOS drive-letter display mode
does not change these numbers. Both services take X/Y pointing to three
bytes, the logical number followed by a little-endian destination pointer.
The request and entire result must fit the application allocation. Both
calls snapshot the request before writing and leave the destination
unchanged on failure.

GETDRIVEINFO fills a five-byte `DosDriveInfo` record.

| Offset | Field | Meaning |
|---|---|---|
| 0 | logical | Number supplied by the caller |
| 1 | device | Backing device after SUBST resolution |
| 2 | model | IEC model, zero for cartridge or unidentified hardware |
| 3 | filesystem | Filesystem family at this logical drive's remembered directory |
| 4 | flags | Capabilities and mapping flags, combined with bitwise OR |

Model numbers 1 through 10 denote 1541, 1571, 1581, 1541-II, 1570,
CMD HD, CMD FD, legacy SoftIEC, SD2IEC and partitioned SoftIEC.
Filesystem values are 0 unknown, 1 native partition, 2 1541 family,
3 1571 family, 4 1581 family, 5 host directory, 6 cartridge and
7 virtual volume list. A drive family alone cannot establish the exact
geometry or write protection of an inserted disk.

| Mask | SDK constant | Meaning |
|---|---|---|
| $01 | DOSVOL_FILES | File operations at this location |
| $02 | DOSVOL_DIRS | Directory or volume navigation |
| $04 | DOSVOL_BLOCKS | Supports a free-block query |
| $08 | DOSVOL_BYTES | Supports an exact free-byte query |
| $10 | DOSVOL_ALIAS | SUBST mapping in use |
| $20 | DOSVOL_IMAGE | DOS-managed SD2IEC image in use |

For example, an SD2IEC root presents a volume list. A SUBST targeting
its first partition can expose files and directories on the same device.
After mounting a D64 on SD2IEC the device model stays SD2IEC while the
filesystem becomes 1541. A drive emulated by the Ultimate looks like
its IEC drive model. Query again after changing media or directories.
Operations can still fail, including on an empty drive or read-only disk.

GETDISKFREE fills a seven-byte `DosDiskFree` record. Byte 0 is a validity
mask. Bit 0 (`DOSFREE_BLOCKS`) validates the word at offset 1. Bit 1
(`DOSFREE_BYTES`) validates the unsigned long at offset 3. Counts are
little-endian. **Zero flags mean unknown. A valid zero count means full.**
Unused counts are zero.

The cartridge reports its logical live-byte budget minus live file data.
Journal overhead, file slots and staging can still limit a write. For
block filesystems DOS reads a fresh directory footer without retaining
the entries, even if an earlier directory is cached. This takes time on
IEC. A failed read returns DOSREADERR. Host directories and volume lists
return success with zero flags because DOS has no reliable free-space
count there. Never convert free blocks to an exact byte count.

The [services bank](src/native.c) uses the shell's temporary selection
and ordinary end-of-command restoration. Neither query changes the
logical working directory. Both return DOSBUSY during an open stream or
output redirection, including NUL. A directory search alone can stay
open. Other errors include DOSINVALID, DOSNODEVICE and DOSBADPATH.
Use GETFILEERROR for the result code and backing device when resolved.
See the [C header](sdk/oscar64/mcsdos.h) and [ca65 constants](sdk/mcsdos.inc).

### Native file services

All file operations are synchronous. API 1.0 uses little-endian words.
A request and its pointed-to buffers must fit in the application's
allocation. DOS checks the request before using it. FREAD and FWRITE
snapshot its fields so the request can overlap the data. A zero count
needs no buffer. No file function prompts for confirmation.

| A | Oscar64 call | Assembly input and result |
|---|---|---|
| $40 | `dosfopen(path, mode, type, &handle)` | X/Y → path pointer at 0, mode at 2, type at 3. Returns handle in X. |
| $41 | `dosfread(handle, data, size, &done)` | X/Y → handle at 0, buffer pointer at 1, count word at 3. Returns count in X/Y. |
| $42 | `dosfwrite(handle, data, size, &done)` | Same as FREAD. No character conversion. |
| $43 | `dosfclose(handle)` | X = handle. Close reader or commit writer. Check the result for late failures. |
| $44 | `dosfstat(path, &info)` | X/Y → path pointer at 0 and result pointer at 2. Uses no application handle. |
| $45 | `dosfabort(handle)` | X = writer. Abandon unpublished output. |
| $46 | `dosgetfileerror(&detail)` | X/Y → five-byte error record. |
| $47 | `dosprintfileerror()` | Display a short description on CON. |
| $48 | `dosftell(handle, &offset)` | X/Y → handle at 0, receives unsigned 32-bit position at 1. |
| $49 | `dosfseek(handle, offset)` | X/Y → handle at 0, unsigned 32-bit absolute byte offset at 1. |
| $4A | `dosfindfirst(pattern, &entry)` | X/Y → pattern pointer at 0, result pointer at 2. |
| $4B | `dosfindnext(&entry)` | X/Y → 21-byte result. |
| $4C | `dosfindclose()` | No arguments. Safe after exhaustion. |
| $4D | `dosfdelete(path)` | X/Y → NUL-terminated path |
| $4E | `dosfrename(path, newname)` | X/Y → source pointer at 0, destination pointer at 2 |
| $4F | `dosmkdir(path, sectors)` | X/Y → path pointer at 0, sector count word at 2 |
| $50 | `dosrmdir(path)` | X/Y → NUL-terminated path |
| $51 | `dosfcopy(source, destination, mode)` | X/Y → source pointer at 0, destination pointer at 2, mode byte at 4 |
| $52 | `dosfsetattr(path, readonly)` | X/Y → path pointer at 0, lock byte at 2 |
| $53 | `dosfsettime(path, &time)` | X/Y → path pointer at 0, seven inline date/time bytes at 2 |
| $54 | `dosreaddir(path, offset, entries, capacity, flags, &count)` | X/Y → directory pointer at 0, offset word at 2, result pointer at 4, capacity byte at 6, flags byte at 7. Returns count in X. |
| $55 | `dosgeterrortext(code, buffer, capacity)` | X/Y → output pointer at 0, capacity at 2, file error code at 3. |

The SDKs are [Oscar64](sdk/oscar64/mcsdos.h) and [ca65](sdk/mcsdos.inc).
C functions return the error code. Assembly returns the code in A with
carry set on error. Test the result before using output parameters.

#### File and directory changes

Close both native streams before calling these seven synchronous services.
A live FIND cursor can stay open. Its next step observes directory changes
under the ordinary FINDNEXT rules. Use exact paths ending in a leaf name.
A root, trailing separator or wildcard is invalid. File operations cover
SEQ, PRG and USR. DOS checks aliases, active executables, live batch files,
mounted image sources and reserved redirection names. A conflict with
the redirected file cancels publication of that output. Check A or the
C return value before continuing. GETFILEERROR reports the first failure
and device details where available.

* FDELETE removes one existing unlocked file. FRENAME takes either a
  bare new leaf in the same directory or a full path resolving to the
  same physical directory. An existing destination returns DOSEXISTS.
  No overwrite prompt or implicit move is available. FRENAME also accepts
  directories, including nonempty ones. The directory cannot contain a
  remembered working path, an alias target, a running program, live batch,
  redirected file or mounted source. Legacy SoftIEC uses the DOS target.
  Native directory renames update the child header after the parent entry.
  These are separate operations. Check the directory after a device error.
* MKDIR takes zero sectors for a native or host directory. On 1581
  filesystems supply 120 through 3200 sectors in multiples of 40. DOS
  uses the same allocation and selection checks as MD without prompting.
  RMDIR removes an empty directory only. It protects remembered working
  directories and their ancestors, including SUBST targets. The cartridge
  and ordinary 1541 filesystems do not support directory creation.
* FCOPY takes DOSCREATE or DOSREPLACE. It opens a reader and a staged
  writer using the ordinary FOPEN rules. Their IDs are private to the
  synchronous copy. FCOPY consumes no public handles and remains available
  after the last public ID is issued. A replacement must match the source type.
  DOS transfers binary data in 120-byte chunks and commits only after
  successful transfer. Locks are not copied. Cartridge destinations use
  the same modification time policy as shell COPY and MOVE. DOS preserves
  the source date when available, otherwise it samples the configured
  clock before opening the source. If neither supplies a time, the file
  remains undated. A live IEC output redirection inhibits the fallback
  probe because cycling command channels can close the redirected file.
  Other destinations retain their normal creation metadata.
* FSETATTR accepts 1 to lock and 0 to unlock. The cartridge journals
  the change. Block filesystems use the existing ATTRIB directory entry
  lookup and change only the lock bit. Host filesystems return DOSUNSUPPORTED.
* FSETTIME currently supports the cartridge. The request contains a local
  date and time in GETDATETIME format, including a year from 1900 to 2155.
  DOS validates it before appending a metadata record that references
  the existing data. FSTAT returns the new timestamp. Other backends
  return DOSUNSUPPORTED.

[OPTEST.EXE](sdk/optest.c) exercises one service per invocation. Use a
disposable volume with unused names. COPY uses DOSCREATE. STAMP sets
29 February 2024 at 12:34:56. DEL and RD act immediately.

```text
OPTEST COPY STATUS.EXE 0:TRIAL
OPTEST REN 0:TRIAL SAVED.EXE
OPTEST STAMP 0:SAVED.EXE
OPTEST LOCK 0:SAVED.EXE
OPTEST DEL 0:SAVED.EXE
OPTEST UNLOCK 0:SAVED.EXE
OPTEST DEL 0:SAVED.EXE
```

The first DEL must fail with DOS 7. The second removes the copy.
On a disposable 1581 disk try `OPTEST MD TEST 400` and `OPTEST RD TEST`.
For a writable host directory omit the size.

#### Names, modes and ownership

Supply a NUL-terminated literal PETSCII DOS path of up to 130 bytes.
The absolute path may contain 126 bytes after the drive and root prefix.
The shell command line retains its existing 127-byte limit.
The shell resolves the logical drive, current directory, mount, partition
and SUBST mapping. There is no command search, suffix insertion, wildcard
expansion, environment substitution or CBM mode suffix. Special device
names are unavailable. The staging protocol reserves the equals sign.
A host directory scan rejects duplicate matching aliases.

| Mode | Value | Behaviour |
|---|---|---|
| DOSREAD | 0 | Existing binary stream |
| DOSCREATE | 1 | New file only |
| DOSREPLACE | 2 | Create or replace |
| DOSAPPEND | 3 | Create or copy the existing stream and extend it |

Use DOSAUTO (0) to retain an existing type or create a SEQ by default.
DOSSEQ (16), DOSPRG (17) and DOSUSR (18) select or require a type.
A PRG includes its two load-address bytes. REL and directories are
metadata-only. Read until a successful nonzero request returns zero.
The final short read includes the EOI byte. A transfer error can return
partial progress. A writer that fails a transfer cannot commit.

Two opaque handles belong to the running application. Up to two readers
can have independent positions, including on the same file except on
the 1581, where a second open of that file returns DOSBUSY. Only one
application writer may be open. It excludes other opens on that file.
Handles expire at close or abort. This implementation issues at most
255 successful public opens per invocation to avoid recycling stale byte values.
No call waits for a lock. Switching directories on a device with an open
stream requires unmounted SoftIEC storage on the same resolved volume.
Other switches, a second cartridge writer or unavailable channels can
return DOSBUSY. The underlying device can impose additional limits.

#### Reader positions and directory searches

The position is the offset of the next byte, starting at zero. PRG load
bytes count. Both position calls reject writers with DOSDENIED. Seeking
to EOF succeeds. Seeking beyond EOF returns DOSRANGE and leaves the
reader at EOF. FTELL reports the actual offset. Rewind with FSEEK to zero.
The cartridge driver positions the open reader directly. IEC skips forward
in chunks of up to 120 bytes. Moving backwards reopens the same resolved
name and type on the same channel, retaining the handle and reservation.
If reopening fails, close the failed handle. Keep the medium unchanged.

FINDFIRST resolves the parent once and accepts shell wildcards in the
last component. It returns the first match. FINDNEXT resumes in PETSCII
byte order after the last returned name. Each DosFind contains a terminated
name at 0–16, type at 17, DOSREADONLY and DOSDIRECTORY flags at 18 and
blocks at 19–20. Use FSTAT for optional exact size or time. Join the name
to the original parent when opening it. Filter file types in the application.

One cursor is independent of both streams. DOS copies the pattern and
last name. It holds no caller pointer or directory channel between calls.
An active cursor rejects another FINDFIRST with DOSBUSY. DOSEND includes
an empty search and releases the cursor. FINDNEXT without a cursor returns
DOSBADHANDLE. On a transient FINDNEXT failure, retry or call FINDCLOSE.
The search reuses a valid regular directory cache or scans again, including
a fresh scan on streamed hosts. Large host searches can therefore be slow.
This is a live view. A new name after the cursor may appear. Active writer
and redirected output targets, stages and backups are omitted.

#### Directory pages

READDIR takes a directory path such as `.`, `8:\` or `11:\USB1`.
Wildcards are invalid. Supply 1–255 slots of 21 bytes each and flags of zero
or `DOSPAGEKEEP` (1). The complete buffer must fit in the application allocation. The offset is
a zero-based unsigned 16-bit position among visible entries. A successful
call yields zero to capacity records, using the DosFind layout. A short
page indicates end of directory. An exact multiple can require one more
call returning zero. Ignore the buffer and count on failure.

Entries retain filesystem order, including repeated names and zero-block
DEL records (type DOSDEL, 0). The ordinary DOS directory parser still
trims padding. This is a listing, not a byte-for-byte raw disk reader.
No synthetic parent, sorting, wildcard filtering or image detection is
applied. Private stage, target and backup names are hidden as with FIND.
A listing alone does not grant permission to open or change a file.

READDIR leaves any FIND cursor intact. With flags zero it reuses the ordinary cache or
streams from the start through the requested window, closing the channel
before returning. Each page is a live view. Restart after mutations.
The ordinary cached directory limit still applies. On partitioned SoftIEC,
volume discovery borrows invalidated directory cache space because the
native application holds the user arena.

Build 26350.3 adds the optional DOSPAGEKEEP flag for consecutive host
pages. DOS can retain logical file 6 and the last 256 visible records in
the invalidated directory cache. The application must leave the channel
and IEC state alone between these calls. Pass the same path spelling for
each page. A different path, a request before the retained window or a
zero flag starts a new scan. EOF closes the channel and retains the last
window. A read error discards the window. Any other DOS service or
program exit releases the listing. Use a zero flag to request a fresh
host listing after a media change. Streams, redirection and requests
that would overflow the 16-bit next position use independent scans.
Ordinary floppy and cartridge listings use the separate complete-directory
cache, with or without DOSPAGEKEEP. Build 26350.7 checks the physical
device and canonical directory through ram_equal before probing the
backend. The saved path is in RAM underneath cartridge ROM. READDIR
and FIND share the one cached directory. READDIR indexes directly by
ordinal unless private files need filtering. GETDRIVES invalidates the
snapshot so F1 can refresh a changed disk. A different listing or file
operation can also displace it.

GETERRORTEXT converts an explicit file status (0–16) to NUL-terminated
PETSCII without a newline, console output or changes to GETFILEERROR.
Success code 0 maps to the empty string. Capacity includes the terminator.
Unknown codes or insufficient space return DOSINVALID.

#### Stat and errors

`DosStat` occupies 15 bytes. Numbers are unsigned.

| Offset | Meaning |
|---|---|
| 0 | CBM type, including DOSREL (19), DOSDIR (20) and DOSCBM (21) |
| 1 | Flags, OR of DOSREADONLY (1), DOSEXACT (2), DOSDATED (4), DOSDIRECTORY (8) |
| 2–3 | Blocks as reported by the directory |
| 4–7 | Exact length if DOSEXACT, including zero |
| 8–14 | Local year word, month, day, hour, minute and second if DOSDATED |

The cartridge supplies a journal length and optional local time.
FILEMAN and shell DIR use this exact length on drive 0. FILEMAN v1.0
contains 6,101 bytes (6,099 plus the two-byte load address). DIR also
shows the 25 logical blocks reported by the cartridge at 254 bytes per
block. The normal and compact listings, filtered byte totals and /OS
ordering use the journal length. The free count shows the remaining
logical payload budget. Journal headers and the 40-file limit can still
constrain a write. On block-only IEC media DIR retains its allocation
estimate of 256 bytes per reported block.

The cartridge directory cache stores 40 length words and one free-byte
word after its 40 possible entries. This reuses RAM reserved for larger
IEC directories and needs no additional file lookups. A host listing
can supply a valid last-block remainder on an unsaturated count.
FSTAT requests the dated listing on partitioned SoftIEC. If a SoftIEC
file lacks either exact size or modification time, FSTAT resolves its
FAT name and asks the Ultimate DOS target for FILE_STAT ($08). On older
firmware this single query provides both fields. The first eight reply
bytes survive DOS path restoration in the caller's scratch buffer.
Only missing fields are filled. A zero-byte file can have DOSEXACT,
and only a valid local date and time set DOSDATED. Ambiguous names,
unavailable interfaces and failed queries leave the IEC result intact.
Ordinary 1541 listings provide blocks only. DOS never scans file data to
infer length. Always check the flags before using optional fields.

`DosError` contains code, physical device, device status, track and
sector at offsets 0 through 4. Code 72 maps to DOSFULL. A full drive reporting some other write fault can
return DOSWRITEERR instead. Zero status means no device detail was
captured. Query or print it before another file operation replaces it.
GETFILEERROR and PRINTFILEERROR leave the record intact. A recoverable
file error leaves the application in control of ERRORLEVEL.

| Code | SDK constant | Meaning |
|---|---|---|
| 0 | DOSOK | Success |
| 1 | DOSINVALID | Invalid request, pointer, count or name |
| 2 | DOSBADHANDLE | Unknown or expired handle |
| 3 | DOSMISSING | File missing |
| 4 | DOSBADPATH | Path resolution or directory lookup failed |
| 5 | DOSEXISTS | CREATE destination already exists |
| 6 | DOSBADTYPE | Type mismatch or unsupported type |
| 7 | DOSDENIED | Locked, ambiguous, protected or wrong access mode |
| 8 | DOSBUSY | Ownership or resource conflict |
| 9 | DOSUNSUPPORTED | Reserved for unavailable operations |
| 10 | DOSNODEVICE | Device unavailable |
| 11 | DOSFULL | Disk full |
| 12 | DOSREADERR | Read failed |
| 13 | DOSWRITEERR | Write or close failed |
| 14 | DOSPUBLISH | Publication or cleanup failed |
| 15 | DOSEND | No more matching directory entries |
| 16 | DOSRANGE | Requested reader position exceeds EOF |

#### Publication and recovery

[Bank 34](src/native-files.c) owns the file table. The cartridge journal
keeps a write unpublished until close. On disk, the writer uses a spare
name in the destination directory. APPEND copies the old file first.
At close, DOS moves the old file to a backup, renames the stage to the
destination, then scratches the backup. If publication fails DOS attempts
to roll back. A failed rollback leaves both files and prints their names
on CON. A cleanup failure can leave a backup alongside a published file.
This requires spare space and working device rename and scratch commands.
Power loss, media removal and direct KERNAL access can bypass the guarantees.

Both RTS and EXIT close readers and abandon unclosed writers. Forgetting
to close a writer turns an otherwise successful return into ERRORLEVEL 1.
An explicit FABORT is intentional. Existing nonzero exit codes survive.
The running executable, live batch chain and redirected target are protected.
A conflicting open on redirected stdout cancels publication even after
a flush. Built-in commands retain their existing redirection behaviour.

### Console colours and streams

Write the C64 colour number ($00–$0F) directly to $0286. No API call is
needed. The shell saves the current text colour before entry and
restores it on both RTS and EXIT. Colour changes affect subsequent console
characters, including CONWRITE. They never insert bytes into a stream.

```asm
        lda #$0d            ; light green
        sta $0286
        callptr DOSCONWRITE, heading
        callptr DOSWRITE, report
```

WRITEBUF checks the four-byte request and the entire source range before
emitting anything. Both must be in application memory. A zero count is
valid with an owned address. Embedded NUL is data. All four standard
output calls use the shell's text rules, including CR/LF conversion.
Use a single CR per line. A full buffer can fail during the call, returning
$03. Further standard writes report the failure. CONWRITE remains available.

Reserve logical files 2–6 and 14–15 for DOS. Application files use 3 and 4 with
matching secondary addresses. Directory and append helpers use 2 or 6.
Redirected file output uses logical file 5 and secondary
address 5, printer output uses 7, and drive command channels use 15.
Keep application data channels distinct on the same device. The cartridge
uses its own driver. Close only your own files, avoid CLALL, and restore
default KERNAL I/O before calling DOS. Closing a 1541 command channel
can close other data files. DOS closes the loader's file 2 before entry.

### Setting environment variables

Call `dossetenv(name, value)` or use DOSSETENV ($2A) with X/Y pointing
to four bytes. The first little-endian word points to the name and the
second points to the value. The request and both NUL-terminated PETSCII
strings must be inside the application's allocation. An empty value
removes the entry. Removing a missing name succeeds. A null pointer
is invalid.

Supply the bare name, for example `TEMP`. Percent signs are literal.
Names are case insensitive and 1 to 8 bytes long. SET and SETENV reject
a leading digit even for deletion. GETENV returns 2 for such names.
This reserves `%0` through `%9` for positional parameters. For example,
`%1%2` joins two arguments and `%1%CD%` appends the current directory
to the first argument. Digits after the first character are valid.
Surrounding spaces and equals signs are invalid in names. Values up to
32 bytes preserve spaces, equals signs and literal percent references. Quotes
and line breaks are invalid. The shell's system information variables
are read-only. All stored variables, including shell defaults, are
writable. DIRCMD must pass the same switch validation as SET.

The return code is DOSOK (0), DOSINVALID (1) for invalid input or
DOSFULL (11) for insufficient environment space. The packed environment
holds 256 bytes. Each entry uses the name length plus the value length
plus two bytes. A rejected replacement preserves the previous entry.
SETENV does not print, change the file diagnostic or access a drive.
It works with an open stream, directory search or redirected output.

The shell and calling batch file see the change immediately. Percent
references already expanded in a parenthesized batch block keep their
original values. The next separately expanded line sees the new value.
Changes last for the shell session. They are independent of CONFIG.SYS
and AUTOEXEC.BAT.

### String requests

| Offset | Size | Meaning |
|---|---|---|
| 0 | 2 | Destination address, low byte first |
| 2 | 1 | Writable capacity including NUL, 1–255 |
| 3 | 0, 1 or 2 | GETCWD and GETPROGRAM end before this field. GETARG adds a byte index. GETENV, RESOLVEPATH and TRUENAME add a little-endian pointer to a NUL-terminated string. |

On success X/Y returns the string length excluding NUL. The request,
the entire declared destination and any name must fit below the exclusive
limit in application memory. A failed query leaves the destination intact.
GETENV, RESOLVEPATH and TRUENAME allow in-place conversion.

GETARG uses the shell tokens. Argument zero is the invoked spelling,
including any path and excluding RUN. Quotes are removed, empty quoted
arguments survive and adjacent unquoted switches split. GETENV accepts
case-insensitive names without percent signs. System information variables
take precedence over stored SET names (1-8 characters). The shell and
GETENV share the same resolver. A query never expands text in the result.

| Name | Value |
|---|---|
| ERRORLEVEL | Status before dispatching this program. Shell expansion keeps its usual block timing. |
| VER, BUILD | Version and build strings |
| DRIVE, BOOTDRIVE | Current logical drive and startup drive in the selected drive naming mode, without a colon |
| COUNTRY | Selected country code |
| CWD | Same path as GETCWD |
| CD | Display path with drive prefix, including partition labels when available |
| DATE, TIME | Localized text, empty on an unavailable clock |
| BOOTDATE, BOOTTIME | Read-only startup date and time in the current locale. Both expand to empty strings if startup had no clock. |

GETCWD returns a leading backslash and the stored
logical path relative to the SUBST root. The stored spelling can differ
from the uppercase prompt. Partition components keep their
canonical @number form to avoid disk access during a query.

**Program and path queries.** Pass DOSPATHSIZE (131) bytes to cover a
two-digit drive, colon, root backslash, 126 bytes of path and the NUL.
Drive names follow MODE DRV. GETPROGRAM includes the drive and .EXE
suffix chosen by the loader. It preserves a SUBST drive. Pass that result
to TRUENAME to obtain its backing location. For example, from a disk
directory, a command typed as VIEWER may have GETARG(0) equal to VIEWER
and GETPROGRAM equal to `0:\viewer.exe` after cartridge fallback.

RESOLVEPATH and TRUENAME accept drive-relative and rooted paths. A drive
alone uses its remembered directory. Use a dot for the current directory.
Parents stop at the logical root before TRUENAME expands SUBST. With
`9:` mapped to `8:\games`, resolving `9:\..\next.dat` yields
`9:\next.dat` logically and `8:\games\next.dat` on the backing drive.

Both calls operate on strings and the current mappings. Neither probes
devices, verifies existence, resolves a partition label to a number,
or opens a file. Stored @number components remain usable. A final
wildcard pattern is preserved for FIND. Empty input, malformed paths,
reserved device names and paths exceeding the limits return $04. Invalid
pointers and insufficient destination capacity return $01. File error
details, working directories and open streams are unchanged.

GETCOUNTRY writes seven bytes of NUL-padded country code followed by six
bytes in COUNTRY.SYS order. The date order is 0 for MDY, 1 for DMY or 2
for YMD. The next four bytes are the thousands separator (zero disables
grouping), decimal mark, date separator and time separator. The last byte
is 0 for 12-hour or 1 for 24-hour time.

GETDATETIME returns the year as a little-endian word followed by month,
day, hour (0-23), minute and second as single bytes. Use this for a
consistent pair near midnight. Separate GETENV calls read independently.
An unavailable clock returns $02. The record services return $01 for
out-of-range destinations and leave the destination unchanged on failure.

Clock discovery can disturb IEC channels. While a native file is open or
standard output is redirected, GETDATETIME and GETENV for DATE or TIME
return $08 (DOSBUSY). CD also returns $08 if displaying a partition would
require probing the device. CWD works without probing. Read the clock
before opening files. These guards include redirection to NUL.

### Boot time and UPTIME

From build 26359.1, the shell stores one seven-byte local DateTime after
SYSINFO and CONFIG.SYS processing, before AUTOEXEC.BAT. CLOCK in CONFIG.SYS
selects the same RTC source as DATE and TIME. Safe boot uses automatic
selection. REBOOT and a fresh start after failed restoration sample again.
Successful shell restoration preserves the original sample, including the
absence of a clock. The version 10 session record adds seven bytes at
offset 5695 before the font, for 7,750 bytes total. No timer runs in DOS.

GETBOOTDATETIME ($2C, API 1.0) takes the same destination as GETDATETIME.
It returns 0 on success, $01 for an invalid buffer and $02 when no valid
time was obtained at boot. Failure leaves the buffer intact. Internally
year zero marks an unavailable timestamp. The binary query and both
GETENV strings work with open files, including during FILEIO. The strings
follow COUNTRY at lookup time. Use the record when seconds matter.

```text
ECHO Booted on %BOOTDATE% at %BOOTTIME%
UPTIME
System booted on 25-12-2026 at 09:42
Uptime: 2 days, 3 hours, 17 minutes
```

Since build 26359.2, [UPTIME](src/clock.c) is built into the clock bank. It needs
no disk or user space. Both `HELP UPTIME` and `UPTIME /?` show
"Shows MCS-DOS uptime." Other arguments produce an invalid parameter
error. Normal output supports shell redirection, e.g. `UPTIME >0:REPORT`.
The command displays the localized boot timestamp and the session age
in complete days, hours and minutes. A missing boot or live clock, or a
current time preceding boot, produces a diagnostic and status 1.
Changing DATE or TIME affects subsequent calculations. No time zone
or daylight-saving correction is attempted. UPTIME and the CLOCK
installer share [calendar arithmetic](src/elapsed.h) outside the SDK.
[VICE checks](tests/native-uptime.js) use a simulated RTC.
[Calendar tests](tests/uptime.js) cover century boundaries and both
counter widths.

### Cancellation

ABORTCHECK removes a queued RUN/STOP, preserves other typeahead and
latches cancellation for the command. The application decides when to
exit and what status to return. A batch retains its normal stop prompt.

**Errors** — $01 means an invalid pointer, insufficient space before the
limit, an invalid colour or a missing terminator. $02 means a missing argument
or invalid or absent environment name. $03 is a write failure. $FF means an unknown service. String
operations validate the complete range before copying or printing.
Validation covers the application allocation, not individual objects
inside it. Choose a destination with at least 128 bytes for GETCMDLINE.

GETCMDLINE skips RUN, the executable name and separator spaces. It keeps
quotes, embedded spaces and switches in the remaining text. An empty
tail produces one zero byte. WRITE accepts CR or LF as a line ending.
Use a single CR for each newline. Screen output follows normal shell
character filtering. Direct screen writes and KERNAL output bypass WRITE.

For normal termination, leave the status in A and execute RTS from the
top level. EXIT works at any stack depth that still permits the call.
Both paths restore the shell, release the allocation and set ERRORLEVEL.

## Inside the shell

1. [Command dispatch](src/core.c) passes the original expanded command
   alongside the parsed tokens to [bank_runcmd](src/fileutil.c).
   command_lookup searches using the resolved path in p1. It converts
   suffixes to native filename bytes and reuses the successful directory
   index. Only a definite miss (-1) permits the next candidate. The
   EXE branch runs before conventional PRG validation and session saving.
   The [parser](src/edit.c) defers output setup until the loader knows
   which type won. A BAT or conventional PRG refuses redirection even if
   another search candidate would have accepted it.
   The tail comes from the original text so tokenization cannot lose quotes
   or split a URL into switches. The pointer is valid only for this launch.
2. The loader checks the directory type and reads the 18-byte header
   plus six more bytes for a staged image before allocating. It validates the JMP using an offset comparison,
   computes capacity from the first block in the [sorted list](src/memory.c),
   then reserves the entire free prefix as MEMORY_NATIVE. On a full load,
   it reads the declared body and probes for one excess byte. A staged
   selector may request a short load without checking the unread tail.
   The executable channel closes before the normal entry point runs.
   The loader checks active batch images and the executable against the
   pending destination, then initializes the file table and stages redirection.
3. [native_enter](src/native.c) runs in resident RAM. It hides the
   cartridge, saves flags, records the hardware stack pointer, installs a
   service vector and saves the shell's zero page before calling $8000.
4. The [fixed gateway](src/memory.h) at $09FC is a JMP indirect through
   $C390. Only the public address is stable. EXIT resets the stack pointer
   and joins the RTS cleanup path. Other calls save the application's
   registers and zero page, restore shell zero page and select bank 33.
   The dispatcher runs with RAM at $8000 and cartridge ROM at $A000.
   The bridge hides the cartridge and restores application zero page before
   returning status and results. The original shell snapshot survives
   every call.
5. KEEP can also unwind the installer through the saved hardware SP.
   Cleanup restores shell flags, zero page and the file utility bank.
   The loader restores text colour, cleans up handles, finishes redirection
   and releases the allocation unless converted to a resident. IEC stdout flushes in closed 128-byte
   chunks under a staging name. The ordinary bank gate restores its caller.

### Shared shell and API services

The shell and the native dispatcher call shared routines directly through
internal bank gates. The public $09FC gateway assumes a live application,
its zero page and its memory bounds. A command may already be using the
same scratch area for its own data. Keep argument validation, prompting
and reporting in the caller and place common work with the data it uses.

- GETENV uses shell expansion, SETENV uses SET's silent path, and both
  shell and native clock reads use `clock_snapshot`. Directory creation
  on a 1581 and directory renaming on SoftIEC also share implementations.
- [Overwrite handling](src/overwrite.c) owns the spare-name search for
  ordinary writes, COPY CON and native writers. One bank switch covers
  the search, however many names collide. Shell writes share the same
  gate for staging, committing and discarding a replacement. COPY CON
  delays approval until input ends. Native writers retain their own
  reservations, redirection checks and error handling.
- [Disk entry access](src/transfer.c) handles the raw lock bit for
  ATTRIB and FSETATTR. It distinguishes lookup and write failures and
  invalidates the directory cache after a write attempt. Validation
  uses the read-only mode. Cartridge attributes use the cartridge driver.
- CHKDSK, EDIT and GETDISKFREE use one private [CART_STATS](src/cart-protocol.h)
  reply per query. At CART_TEXT the driver returns capacity and live bytes
  as two little-endian words followed by the file count as one byte.
  Consume the reply before any further cartridge call, including redirected
  output. CHKDSK reports a read fault if the statistics are unavailable.
  The public API and the cartridge's on-disk format are unchanged.
- The navigation bank owns the [path parser](src/path-parse.h).
  RESOLVEPATH and TRUENAME pass normalized text in `io` and receive
  the logical path in `p2`. This entry skips device discovery, drive
  selection and media-specific canonicalization. Only TRUENAME then
  applies SUBST. Ordinary file access keeps the full shell path checks.
- The [file bank](src/native-files.c) validates exact filenames for
  open, stat, copy and mutation calls. The internal EXACT_PATH request
  takes the application pointer in X/Y and fills `p2`. It checks each
  byte against the application limit before reading it. Wildcard search
  and directory paths have different rules.
- The host bank reads [SoftIEC replies](src/softiec-io.h). The sending
  bank retains command strings and protocol state. Only RAM pointers
  cross the gate. The host drains the data and status FIFOs and sends
  the acknowledgement or abort in one visit per reply.

COPY and FCOPY still coordinate transfers separately. COPY handles
wildcards, REL files, cancellation and drive-specific copy commands.
FCOPY uses native handles and must respect existing streams and return
DOS errors. Likewise, DIR can sort a listing while READDIR must resume
a filesystem-order page.

### Bank switching

[Typed gates](src/bank-gates.c) push the current bank from $07F5 on the
6502 stack and call `bank_map` with the target bank in A. After the
service returns, PLA and another call restore the previous mapping.
The switch preserves X, Y, the interrupt state and Oscar64's zero-page
return registers. This lets the compiler leave a live result in place.
Each nested gate needs one saved bank byte. The public $09FC gateway
still handles application register and zero-page exchange separately.

The [banking test](tests/banking.js) exercises nested returns with both
interrupt settings. The [linked image test](tests/banked-image.js)
checks the register-preserving machine code and verifies one copy of
the path parser, exact filename check and reply reader.

### Command scratch

Command scratch occupies $C300–$C6BF (960 bytes). Outside a native
program, prompt completion, shell SET and SUBST validation each borrow
the start of the buffer. SET copies the value into the environment before
returning. SUBST keeps its first diagnostic until validation finishes.
EDIT and COPY CON retain their text across input calls. SETENV stages
NAME=value in io[0..41] and validates a separate copy in io[42..74].
The existing SET gate passes a null command pointer to select this
silent path, keeping command scratch available to the native frame.

The scratch layout below is private. All future services must preserve
these live bytes, including any nested file or console helpers they call.

| Address | Contents |
|---|---|
| $C300–$C301 | Exclusive allocation limit |
| $C302–$C38F | Shell $02–$8F |
| $C390–$C391 | Active API vector |
| $C392 | Saved hardware SP |
| $C393–$C395 | Service number or status, X and Y |
| $C396–$C397 | Command tail pointer |
| $C398 | First application token in the shell argument list |
| $C399 | KEEP has consumed the installer, or file services active during FILEIO |
| $C39A–$C39B | Resident callback address |
| $C39C–$C39E | MESSAGE buffer or INVOKE vector and count, or KEY request byte, scan index and flags |
| $C39F | Callback ID on entry and reply on return |
| $C3A0–$C3A1 | Lower bound for file service buffers ($8000 or relocated payload start) |
| $C3A2–$C42F | Application or FILEIO callback $02–$8F |
| $C430 onward | Two streams, search cursor, redirection reservation, error and lookup state. A compile-time check in [native-state.h](src/native-state.h) enforces the $C6C0 boundary. |

The [linker layout](src/memory.h) reserves $0980–$09BF for directory
locks and formatting, $09C0–$09FB for [bank switching](src/banking.c)
and $09FC–$09FF for the public entry. The [build](scripts/build-easyflash.js)
checks the program base, gateway instruction and scratch address. The
development build 26352.6 leaves 217 bytes below $8000 and 430 bytes
for the dynamic C stack. Bank 32 uses 6,395 bytes, bank 33 uses
6,597 bytes, bank 34 uses 8,117 bytes and [bank 35](src/native-mutate.h)
uses 2,883 bytes. Recheck the generated report
after every change to resident code.

### Resident RAM audit

The scarce space is the linked shell below $8000. Reclaiming a byte here
leaves room for resident code or data. It does not enlarge the 8 KiB
native program area. RAM under cartridge ROM has a separate budget.

| Allocation | Bytes | Lifetime and placement |
| --- | ---: | --- |
| Second path or pending mount | 149 | One shared slot below $8000, previously 443 bytes |
| Directory entries | 5,920 | One cache of 296 entries across all drives |
| Current directories | 3,072 | 24 paths of 128 bytes under ROM, including drive 0 |
| Drive models and touched flags | 48 | Two 24-byte arrays below $8000 |
| KEY bindings | 256 | Under ROM, included in saved sessions |

In build 26352.4 the buffer change saved 294 bytes of BSS compared
with 26352.3. Linked code grew by 7 bytes for a net gain of 287 bytes.
Phase 11B subsequently used 88 bytes of that headroom. Build 26353.0 uses 22 more
bytes for invocation support. BSS ends at $7F3D (exclusive) and the aligned
heap starts at $7F40, leaving 192 aligned bytes in builds 26353.0 and 26353.1.

After sharing the write gate, disk entry update and cartridge statistics,
BSS ends at $7F0C and the heap starts at $7F10. This leaves 244 bytes
below $8000, of which 240 are usable after alignment. The 8 KB native
application area is unchanged.

| Linked measurement | 26353.1 | 26353.3 |
|---|---:|---:|
| Resident payload, bytes | 21,413 | 21,364 |
| Aligned space below $8000, bytes | 192 | 240 |
| Shell including command banks, bytes | 198,346 | 197,737 |
| Cartridge filesystem driver, bytes | 10,231 | 10,186 |
| Free in filemgmt bank | 159 | 455 |
| Free in native files bank | 75 | 351 |
| Free in transfer bank | 1,517 | 1,302 |
| Free in disk bank | 38 | 58 |

The shell total includes the resident payload. The separate driver saves
another 45 bytes for a combined reduction of 654 bytes. Space in one
bank cannot be used directly by another. In build 26353.3 the native directory bank
had just 10 bytes free.

### Shared service audit, build 26353.4

| Linked measurement, bytes | 26353.3 | 26353.4 |
|---|---:|---:|
| Resident payload | 21,364 | 18,676 |
| Aligned space below $8000 | 240 | 2,928 |
| Dynamic C stack capacity | 406 | 436 |
| Shell including command banks | 197,737 | 192,727 |
| Free in navigation | 419 | 235 |
| Free in native services | 1,625 | 2,427 |
| Free in native files | 351 | 331 |
| Free in native mutations | 5,378 | 5,548 |
| Free in native directory display | 10 | 272 |

BSS ends at $748C and the heap starts at $7490. The shell saves 5,010
linked bytes overall, including 2,688 bytes of resident payload. The
fixed $09C0 switch area uses 48 of its 60 reserved bytes, up from 44.
The native program base, available 8 KiB and API 1.0 remain unchanged.

Of 166 named resident gates compared across the two maps, 164 shrank.
Their combined size fell from 6,395 to 3,875 bytes. For example, the
native file gate shrank from 52 bytes to 23, and the disk entry gate
from 74 to 23. Oscar64 can now reuse argument slots across a gate and
avoid saving compiler temporaries around the return switch. The extra
bank visits for exact mutation paths, logical path queries and UCI
replies are per request or reply, never per character or FIFO byte.

[CommandTarget](src/core.h) overlays the second path with a pending
mount record. CD, MD and RD use the same second path as two-path commands.
MOUNT resolves its source in p1 and owns the whole slot until it returns.
Helpers called during that interval must leave p2 alone. A failed
replacement reloads the committed record from under ROM. Neither
[redirection](src/core.c) nor a suspended batch can borrow this slot
across commands.

Restricting both physical and logical drives to 8–15 would save 1,920
bytes under ROM and 30 bytes in the two resident arrays before code
changes. SUBST also needs an independent current directory per alias.
Retaining 8–30 preserves those aliases and the saved session layout.
The directory cache is independent of the drive count.

Verification of build 26352.4 passed the unit, linked image, mount
and native mutation suites. One [directory test](tests/directories.js)
remains open. In VICE, deleting the active CMD HD directory from BASIC
and returning with SHELL restores drive 0 instead of the drive 9 root.
The previous development cartridge behaved identically in a separate
replay. Both builds could reselect drive 9 and list its root.

The cartridge bridge temporarily hides RAM at $8000. Transfers pass
through the visible 120-byte mailbox. After the host directory stream
closes, entry zero holds the match and the cache is invalid. The SoftIEC
fallback borrows 1,024 bytes starting at entry one for the saved UCI
path, FAT name and error text. It leaves the native frame, file handles
and keyboard queue alone. Recheck scratch and zero-page ownership
before enabling nested commands or additional callback capabilities.

### UCTRL and the internal Ultimate service

[UCTRL](UCTRL.md) is a shell command. Bank 37 implements the command
and calls the internal Ultimate service in bank 36 via a resident gate.
The native API remains at 1.0. No new public service or resident listener
is installed. The two banks exchange scalar fields and copies of strings
through the command scratch area at $C300. The native program arena,
TSR allocations and the native gateway are unchanged. This scratch area
belongs to the native frame while a program is running, so any future
SDK exposure needs a separate caller-owned buffer.

[The service](src/ultimate.c) reuses the device base identified at boot.
A command discovers its IP address at most once. Control target $04
provides drive information, power switching and reboot. The HTTP target
performs local GET and PUT operations. The service bounds both FIFOs,
checks the HTTP status and JSON errors, and frees its own header handles.
Only known configuration items and scalar values are supported. No
request to save configuration to flash is made. Firmware or a later menu
save can still persist changes. Do not expect multiple PUTs to be atomic.

[The command](src/uctrl.c) checks IEC assignments before changing drives,
protects active batch images, redirected files, mounted drives and SUBST
targets, and invalidates affected DOS device state. The development CRT
continues mounting NATIVE.D64 on drive 8 via AUTOEXEC.BAT.

Run node tests/uctrl.js for scripted UCI transactions,
node tests/uctrl-linked.js against the assembled cartridge and
node tests/uctrl-session.js for a linked VICE session without UCI.
The earlier read-only experiment below was verified on hardware.
Real configuration writes and machine actions require separate testing.

Build 26354.1 uses 2,637 bytes in bank 36 and 4,322 bytes in bank 37.
Resident headroom is 2,795 bytes, down 137 bytes from build 26353.4.
The dynamic C stack remains 436 bytes. Both the source simulator and
the linked-code harness passed 39 commands with 265 simulated UCI
transactions. The latter runs the real cartridge code against scripted
registers to catch optimizations that could skip destructive FIFO reads.

Drive verification uses two forms of UCI Control GET_DRVINFO ($04 $29).
Queries and preflight checks pass 1 for the effective IEC address. After
configuration or power changes, pass 0 for the assigned address while
still checking live model and power. The [firmware drive implementation](https://github.com/GideonZ/1541ultimate/blob/v3.15a/software/drive/c1541.cc)
resets the emulated CPU at power-on and reads the effective address from
drive RAM at $78 when powered. Reading that byte during initialization
could cause a spurious failure in 26354.1. No fixed delay is needed.
Build 26354.2 passed 42 commands and 274 simulated transactions in both
the source and linked tests. The change costs 46 bytes in bank 36 and
no additional resident RAM.

UCTRL omits System Mode entirely, including the overview. On C64
Ultimate firmware 1.2.1 with build 26354.2, a live PAL to NTSC change
left bank 36 active with a UCI reply pending. The VIC switched from
$E000 to $0400 ($D018 changed from $8B to $15 and $DD00 from $C4 to
$97). DOS still had $E0 in $0288, so the screen showed EasyFlash code.
Restoring PAL externally did not restart the shell. A reset in PAL
restored normal operation. The reverse transition succeeded in a
separate session. The cause of the difference remains unknown.

Drive switches classify comma-separated values by type in any order.
`/B:ON,9,1571` sets all three, `/B:ON,1571` keeps the configured ID
and `/B:1571` changes the model alone. The parser rejects empty fields
and duplicate types before any UCI operation. Omitted power is taken
from the initial drive status. The command checks the effective
address for active DOS users and the configured destination for
collisions before power-on. Model changes may wake a drive, so power
is checked again after configuration. SoftIEC accepts `/S:ON,11`,
`/S:UCI` or `/S:OFF`. With just an ID, only the bus number is written,
preserving disabled or UCI-only mode. Turbo and joystick controls use `/T` and
`/J`. See [UCTRL](UCTRL.md) for all options and hardware checks.

Build 26354.5 passed 111 commands and 563 simulated UCI transactions
in both harnesses. Banks 36 and 37 use 2,669 and 4,210 bytes
respectively. Resident headroom is 2,806 bytes.

#### RESTTEST feasibility probe

[RESTTEST.EXE](apps/uctrl/resttest.c) is a standalone read-only experiment.
Build it with `node apps/uctrl/build.js`. This produces the application in
`apps/uctrl` and a separate `dev/resttest.d64`. With that disk mounted
on drive 8, run `8:RESTTEST.EXE` followed by `ECHO %ERRORLEVEL%`.
No new shell build or SDK service is needed.

RESTTEST checks for an idle interface at $DF1C or $DE1C, identifies
HTTP target $06 and uses Network target $03 to find the first configured
IPv4 address. It makes two HTTP GET requests to that address on port 80.
The first asks for `/v1/version` (the REST API version). The second
asks for `/v1/configs/Drive%20A%20Settings/Drive%20Type` to see which
values the firmware advertises. It uses RAW exchange, prints the HTTP
status line and JSON, and frees its own header after each exchange.
It never uses FREE_ALL, changes a setting or sends a machine command.

The probe expects one UCI reply per GET and a web server that can be
queried without credentials. It accepts a 200 response with a JSON
object containing the expected quoted field name. This is a transport
test, not a general JSON parser. `Local REST OK` and ERRORLEVEL 0
require both checks. The minimum allocation is 3,472 bytes including
a 256-byte stack. `node tests/resttest.js` checks the emitted requests,
FIFO reads and cleanup on a simulated 503. VICE without UCI reports
`No UCI` and returns 1.

On a C64 Ultimate running firmware 1.2.1, the standalone program ran
from an emulated 1541 on drive 8. With **C64 and Cartridge Settings →
Command Interface** disabled, the probe found no UCI. Enabling it
exposed UCI at $DF1C without a reset. Both GETs to the machine's own
LAN address passed and ERRORLEVEL was 0. The 157-byte configuration
reply gave current and default type 1541 and choices 1541, 1571 and
1581. The test did not exercise configuration writes through UCI,
authentication, larger replies or operation without a LAN address.

## Building and verifying

Use the [project toolchain](build.md), plus ca65 and ld65 from cc65 for
the examples. Set CC65_HOME to the directory containing bin or put those
tools on PATH. Run the commands from the repository root.

```text
node scripts/build-easyflash.js --native-dev
node tests/run.js unit image
node tests/native-boot.js
node tests/native-lookup.js
node tests/native-lookup-benchmark.js
node tests/native-files.js
node tests/native-io.js
node tests/native-search.js
node tests/native-switch.js
node tests/native-cross.js
node tests/native-cross-control.js
node tests/native-guards.js
node tests/native-recovery.js
node tests/native-output.js
node tests/native-errors.js
node tests/native-call.js
node tests/native-session.js
node tests/native-c.js
node tests/native-context.js
node tests/nibbles.js
node tests/nibbles.js --ntsc
node tests/marc.js
node tests/marc-errors.js
node tests/native-examples.js --publish
node tests/native-launch-benchmark.js
node tests/native-launch-benchmark.js --1541ii
node tests/native-launch-benchmark.js --transfer
```

The example test uses [sdk/examples.js](sdk/examples.js) to assemble the
eight assembly examples, compile twelve C programs including Nibbles and MARC, generate the PETSCII
batch and create a fresh candidate disk in
`build/native-examples`. It boots a disposable copy of the development
cartridge in VICE and attaches that disk. The file examples use a disposable cartridge for their test data. Only a passing run with
`--publish` replaces `dev/native.d64`. The latter is a local, ignored
development artifact. Run without the flag to test without replacing it.
See the [SDK quick start](sdk/README.md) to assemble a single file.

### Verification record

| Stage | Checks |
|---|---|
| Shared services and bank switching | Build 26353.4 passed 83 unit suites, linked checks including UCI FIFO handling, and VICE tests for foreground and staged loads, logical and backing paths, directory pages, mutations, native file readback, 1541 replacements, resident I/O, CLOCK and SNAP. Hardware verification pending. |
| Shared storage routines | Build 26353.3 passed 83 unit suites and linked checks. VICE verified [CHKDSK and GETDISKFREE](tests/native-storage.js) before and after a 1,741-byte copy, [ATTRIB and FSETATTR through SUBST](tests/native-mutations.js), [1541 replacement](tests/replacement-session.js) and [wildcards and COPY CON](tests/copy-wildcards.js). Physical hardware verification pending. |
| Phases 12B through 12E | Build 26353.1 passed 83 unit suites, linked checks and [staged loader tests](tests/native-preload.js) including a live batch, exact fit, invalid selector results, truncated and excess data, malformed bounds, output isolation and cleanup. VICE also passed ordinary native execution, HELP, and direct and redirected CLOCK help while SNAP and CLOCK were both resident. Hardware verification pending. |
| Phase 12A | Build 26353.0 passed 83 unit suites, linked image checks and [CLOCK](tests/native-clock.js) and [SNAP](tests/native-snap.js) in VICE. CLOCK reconfigured and quit with SNAP loaded and insufficient space to reload CLOCK.EXE. SNAP QUIT also worked from another drive. Hardware verification pending. |
| Phase 11B | Build 26352.6 passed 82 unit suites, linked image checks and [VICE viewport tests](tests/native-viewport.js) for ownership, CLS, color scrolling, bottom-row input, EDIT and removal. VIEW occupies 184 bytes including metadata. [Page guard](tests/pageguard.c) verified all 17 error strings after replacing the switch with a table to fit bank 34. Viewport confirmed on hardware. |
| Phases 11C and 11D | [Calendar and layout tests](tests/clock.js) and [CLOCK in VICE](tests/native-clock.js) use the same cartridge with controlled RTC samples. Hardware verification pending. |
| Phase 11A | Build 26352.5 passed all 82 unit suites, linked image checks, [foreground queries](tests/native-info.js) and [resident checks](tests/native-rguard.js) in VICE. The second FILEIO turn read 29 February 2024 at 23:59:58 from a simulated clock. No additional resident RAM was needed. Physical RTC verification remains open. |
| Live TSR GETENV | Build 26352.3 passed all 82 unit suites, image checks, foreground environment checks and [resident guards](tests/native-rguard.js) including live readers and writers, callback ERRORLEVEL, buffer bounds and denied clock probes. [SNAP in VICE](tests/native-snap.js) passed live path changes and clearing, an invalid drive, and independent SEQ readback on the emulated 1541. Hardware verification pending. |
| SNAP directory setting (superseded) | On cartridge build 26352.2, [VICE](tests/native-snap.js) verified invalid drive rejection, a 1,000-byte save to drive 0 from drive 8 after clearing SNAPPATH, viewing, deletion, removal and the unset current-directory behavior. |
| Phase 10F | Build 26352.2 passed all 82 unit suites, image checks and [SNAP in VICE](tests/native-snap.js) on cartridge and an emulated 1541. The floppy test independently compared all 1,000 SEQ bytes and both runs checked screen restoration and removal. Twelve saves on cartridge verified the wrap through 0 and replacement of slot 2. [Resident guard](tests/native-rguard.js), [event lifecycle](tests/native-events.js) and [foreground mutation](tests/native-mutations.js) checks passed. Physical keyboard and hardware checks pending. |
| Phase 10E3 | Build 26352.1 passed all 82 unit suites and image checks. [VICE tests](tests/native-rwrite.js) passed on cartridge and emulated 1541 for create, duplicate rejection, replace, append, explicit and automatic abort, seek and unload. [Guard tests](tests/native-rguard.js) covered invalid buffers, failed writes, handles, seek bounds and shell state. SoftIEC confirmed on hardware. SD2IEC and physical 1541 checks pending. |
| Phase 10E2 cursor fix | Build 26352.0 passed 82 unit suites, image checks and the VICE scheduling, RREAD and guard sessions. On the 1.2.1 Ultimate with external drives disconnected, RREAD.EXE ran from `11:\USB1\UTILS` alongside STATUS.EXE. RREAD read the cartridge README and then sampled STATUS.EXE three times (16 bytes, first 0, last 19). STAT returned type 17 and one block. The clock advanced and CHECK returned to the prompt. The developer subsequently confirmed all expected results on SoftIEC and SD2IEC. |
| Phase 10E2 | Build 26351.8 passed all 82 unit suites, cartridge image checks and VICE tests for [read requests](tests/native-rread.js), [guards and cleanup](tests/native-rguard.js), [deferred scheduling](tests/native-fileio.js) and [filename completion](tests/filename-completion.js). SoftIEC testing on hardware exposed the cursor issue below. |
| Phase 10E1 | Build 26351.5 passed 82 unit suites and the cartridge image checks. [VICE](tests/native-fileio.js) verified that TIMER continued while typing, two instances received deferred callbacks and unloading discarded pending work. [Simulator checks](tests/tsr.js) cover coalescing, circular order, key priority and reserved bits. The [event](tests/native-events.js), [resident](tests/native-tsr.js) and [key](tests/key-session.js) regressions passed. Hardware verification subsequently passed. |
| Phase 10C and 10D | Build 26351.4 passed 82 unit suites and the cartridge image checks. [Interactive VICE checks](tests/native-events.js) verified callback counts, timer-only subscription, key filtering, literal batch input, ERRORLEVEL, failed lookup, conventional PRG return, BASIC/SHELL and REBOOT. [KEY regression](tests/key-session.js) verified bindings and CTRL execution. Hardware tests subsequently passed. |
| Phase 10A and 10B | Build 26351.3 passed the [allocator and C callback checks](tests/tsr.js), 82 unit suites in total and the cartridge image checks. The [VICE test](tests/native-tsr.js) loaded one ca65 and two Oscar64 instances, sent messages, rejected ambiguous removal and a malformed installer, rolled back INIT status 77, refused MARC without eviction and reused the middle hole. Both individual removal and UNLOAD /A restored the $9FE7 limit. Both examples and memory recovery were subsequently verified on hardware. |
| Cartridge directory sizes | Build 26351.1 passed the [VICE size test](tests/cartridge-sizes-session.js). DIR reported 6,101 bytes and 25 blocks after copying FILEMAN from a 1541 image. The test also checks /C, /OS with two one-block files, filtered totals and remaining payload bytes against the journal. Both the timestamp and file size fixes were confirmed on hardware. |
| Cartridge copy dates | Build 26351.0 passed VICE COPY, MOVE and FCOPY from a 1541 image using a fixed clock response on a disposable cartridge. Journal inspection confirmed all seven timestamp bytes and both 6,101-byte FILEMAN copies. The unmodified build passed the no-clock cartridge session and [FCOPY source date check](tests/opguard.c). Hardware clock verification remains pending. |
| Phase 9D | FILEMAN v1.0 completed. Build 26350.8 passed cartridge checks and VICE exit tests with the exact banner, blank line and shell prompt on 1541 and 1581 images. The 1541 test also verifies the restored text, background and border colours. |
| Phase 9C cursor controls | VICE verified the Petmate legend against all 40 screen and colour cells, SPACE details and dismissal, direct operations without SPACE, and guards on empty panes and the parent link. The user confirmed the previous file operations and faster 1541 paging on hardware. |
| Phase 9C | [VICE operations](tests/fileman-ops.js) passed on a fresh 1581 disk and disposable cartridge, including creation, overwrite refusal and replacement, cancelled prompts, backspace, file and directory rename, deletion and the 400-sector prompt. The 1541 example disk, 1581 SUBST navigation and simulated layout tests passed. Hardware operation tests are pending. |
| Phase 9B | The [FILEMAN layout tests](tests/fileman-layout.js) passed for ellipsis, DEL, pagination, read failures, large sizes and timestamps. VICE passed [1541 navigation](tests/fileman.js) and [1581 directories](tests/fileman-dirs.js) including drive letters, SUBST and shell return. Build 26350.2 passed the 26-program example disk run with MARC creation, listing and CRC tests, DEMO.BAT, FILEMAN and Nibbles. The original preview was tested on hardware, with increasing delays on successive USB pages. Build 26350.3 passed targeted 1541 and 1581 navigation, including the updated picker, single selection and pane separator. The [streamed directory test](tests/native-search.js) covers continuation, backwards reads, cache wrap, EOF, retry and channel release. The 26350.4 regression test feeds a simulated USB1 listing through the partition parser and checks DOSDIRECTORY on ordinary reads, retained reads and cache hits. All 81 unit suites, cartridge image checks and VICE 1541 and 1581 navigation tests passed on 26350.4. Firmware 1.2.1 hardware confirmed partition and subdirectory navigation and satisfactory paging speed. |
| Phase 9B timestamps | Build 26350.5 adds SoftIEC modification times to FSTAT. The [simulator](tests/native-stat.h) checks dated IEC entries, FAT fallback, invalid dates and preservation of exact sizes. FILEMAN.EXE needs no change. The user confirmed correct SoftIEC timestamps on hardware. |
| Phase 9A | Build 26350.2 passed all 81 unit and image suites, the [1541 page tests](tests/native-pages.js) and [1581 directory tests](tests/native-directories.js). The [guard](tests/pageguard.c) covers bounds, diagnostics, high aliases, blank and duplicate DEL records, FIND independence and a live writer. Simulated SoftIEC tests cover legacy rename with separate scratch and partition discovery with the native arena occupied. Build 26350.1 passed native mutations, the [handle budget test](tests/budget.c) including FCOPY after all 255 public opens, and the 25-program disk run including MARC wildcard creation and CRC verification, DEMO.BAT and Nibbles return. The user confirmed the phase 9A hardware checks on Ultimate 1.1.0 and 1.2.1, including the SoftIEC root, USB storage and DEL entries. |
| Phase 8E | Build 26349.8 passed all 81 unit and image suites, the [SETENV](tests/native-setenv.js) and system information suites and the 24-program VICE disk run including MARC wildcard creation, listing and CRC checks, DEMO.BAT and Nibbles return. The [boundary tests](tests/envguard.c) covered invalid pointers, a full 256-byte environment, preservation on failure, DIRCMD validation and an open reader and search. VICE also verified batch expansion timing, redirected output, and the cartridge checklist below. The user confirmed that the applicable [8C–8E hardware checks](#ultimate-verification-for-phases-8c-8d-and-8e) passed on C64 Ultimate firmware 1.1.0 and 1.2.1, including SoftIEC on both machines. |
| Phase 8D | Build 26349.7 passed 81 unit and image suites, the existing native file regression suite and the 24-program VICE disk run including MARC wildcard creation, listing and CRC tests, DEMO.BAT and Nibbles return. It passed the [mutation checks](tests/native-mutations.js), [full disk test](tests/native-guards.js) and [1581 directory tests](tests/native-directories.js). The [guard](tests/opguard.c) also passed on Ultimate 1.1.0 using cartridge storage and an unlinked temporary 1541 image at 9 through SUBST 10. Tests covered self-copy, running program and live batch protection, locked files, timestamp and leap-day validation, staged replacement and comparison of all 513 bytes. VICE independently checked the redirected original, media-full preservation, 1581 size errors, busy and nonempty directories and empty removal. SoftIEC writes passed on both firmware versions with build 26349.8. SD2IEC writes remain unverified for this phase. |
| Phase 8C | Build 26349.4 passed all 81 unit and image suites. The 23-program example disk passed in VICE, including MARC wildcard creation and CRC verification, DEMO.BAT and Nibbles return. [Storage tests](tests/native-storage.js) verified 664 and zero free blocks across a disk exchange on one alias, NUL redirection and [record bounds and stream guards](tests/storageguard.c). [1581 tests](tests/native-paths.js) reported 357 free blocks inside a 400-block subpartition through SUBST. On C64 Ultimate 1.1.0, DRIVEINFO returned 59,068 bytes for the cartridge and 534 blocks on the 1541 at 9. SD2IEC at 8 and legacy SoftIEC at 11 reported volume lists. Temporary aliases to `8:\@1` and `11:\USB1` reported their backing models, host filesystems and unknown free space. |
| 8B memory review | Build 26349.3 passed all 80 unit suites and the linked image checks. VICE verified [scratch reuse](tests/filename-completion.js) across KEY, SET, failed SUBST and completion, plus PETSCII recall, SUBST mappings, batch variables and loops, EDIT recovery, COPY CON on disk and cartridge, and ENVTEST with 5,823 bytes of SDK workspace. |
| Phase 8B | Build 26349.2 passed all 81 unit and image suites and the VICE example disk run with 22 programs, including MARC with its default method. Hardware testing confirmed the path queries and explicit lh0 and lzs arguments. [1581 path tests](tests/native-paths.js) on 26349.2 confirmed cartridge fallback from a subdirectory, running through SUBST, drive-only queries, parent clamping, DOS letters, spaces, wildcard output and redirection. [Path guard](tests/pathguard.c) checked invalid addresses and names, a 130-byte path, a short destination, in-place conversion and continued operation of a live reader and directory search. |
| Phase 8A | Build 26348.0 passed 81 unit and image suites, the 1581 context tests and the example disk run with 21 programs. [ENVTEST](tests/native-info.js) used a 2,344-byte minimum and saw 5,823 bytes of workspace at the prompt, 5,738 inside CHECK.BAT and zero with a 6,079-byte stack. VICE verified the previous status, invalid record bounds, in-place GETENV, missing clock, redirected output and a live reader surviving a blocked clock query. A separate disposable VICE session substituted clock snapshots at 23:59:59 on 29 February 2024 (NL) and 00:00:00 on 1 March (US). Both binary and localized results matched. The developer subsequently confirmed all Phase 8A hardware checks, including the RTC and locale changes. |
| Phase 6A–B | VICE covered cartridge and 1541 seeks, EOF, a 32-bit out-of-range offset, rewind with a live writer, wildcard ordering and independent readback. The 1581 SUBST test blocked a directory switch, preserved the reader and resumed the search. A cartridge test kept one writer open through 254 two-pass reads, checked the next open returned DOSBUSY and continued using the writer. The host simulator tested private names, metadata and retry after a scan failure. The developer confirmed FILETEST and IOTEST on physical 1541, cartridge and SoftIEC. |
| Phase 5 | Build 26347.3 passed 79 unit and linked-image suites. VICE tested 513-byte binary transfers on the cartridge and 1541, independent readers, staged APPEND and abort, output alongside FILETEST, full and locked media, stale handles, invalid ranges, normal and EXIT cleanup, flushed output conflicts, suspended CALL protection through SUBST, exact zero-length cartridge metadata and SUBST aliases on a 1581. The simulator injected failed close, rename, rollback and backup cleanup. |
| Phase 4C | VICE covered built-in precedence, exact-name shadows, EXE before BAT, local BAT before cartridge EXE, both cartridge fallback types, explicit paths, quotes, status propagation, batch replacement and redirection. The 1581 test used a drive letter and a SUBST alias. The disk tour and Nibbles both ran without their suffixes. |
| Phase 4B | VICE verified colour RAM and $0286 after RTS and EXIT, console-only messages, NUL, cartridge files, 364 bytes of exact IEC output across append and flushes, and identical silent output from REM and a EXE program. A full D64 exercised failures during WRITE and after return. A 1581 checked SUBST self-redirection and relative output. |
| Development boot | VICE verified the mount attempt, recovery without Ultimate hardware and the two-line MOUNT /P help. Linked drive tests covered confirmation, cancellation, unattended replacement and rollback after a failed mount. |
| Phase 1 | STATUS returned 42. Loader tests covered disk and cartridge, BSS clearing, invalid files, exact fit, a live batch surviving insufficient memory, and cleanup. |
| Phase 2 | All 77 unit suites and the linked image suite passed. On VICE, VER and VERSIONS reported 2.3. All seven disk programs ran. The quoted tail retained two interior spaces. PROBE returned zero. Nested EXIT returned 37 and DEMO continued. LIMIT showed $9FE7 before the demo, $9F0A inside and $9FE7 afterwards. |
| Phase 3 | VICE ran ten examples. CHELLO returned 23. CRC16 returned FFFF for an empty tail and 29B1 for 123456789. CTEST returned zero at the prompt and 73 via nested EXIT in DEMO. LIMIT showed $9EAB inside the expanded demo and $9FE7 after it. |
| Phase 4A | SYSSTAT and ARGPROBE exercised the new services at the prompt and in DEMO.BAT. LIMIT showed $9E8D in the batch and $9FE7 after it. The 1581 test covered an executable outside the current directory, a SUBST root in DOS drive mode and a queued RUN/STOP between the letters of VER. The developer confirmed SYSSTAT, ARGPROBE and DEMO.BAT on hardware before the API version was reset to 1.0. |
| Nibbles | VICE exercised WASD, pause, reversal prevention, a 45-point first level, loss of five lives, replay and return to DOS. Every empty cell was reachable from the start on all ten full-character layouts. Eight steps at skill 80 took 36 jiffies on NTSC. The monitor positioned pickups for progression tests and drove CIA1 port A for joystick tests. The font and display settings matched their pre-launch values on return. |

[The boundary test](tests/native-c.js) runs CTEST under a padded batch.
With Oscar64 1.32.273.0 its 2,099-byte image used 269 bytes of BSS and
padding, a 256-byte heap, 152 bytes of fixed frames and padding, and a
256-byte minimum software stack. With exactly 3,032 bytes available,
initialized data, BSS clearing, 32-bit arithmetic, four recursive frames,
nested DOS calls, heap exhaustion and reuse all passed. With 3,031 bytes available, the
loader returned ERRORLEVEL 1 and the batch continued. Repeating the
exact-fit case passed. The test derives the boundary from each new build.

The developer confirmed the Phase 5 examples on real hardware with a D64
and the cartridge filesystem. The full direct SoftIEC suite passed on
both C64 Ultimate machines. Before the fallback, build 26347.3 reported
the following results for the 513-byte FILETEST pattern.

| Firmware | INFO result |
|---|---|
| 1.1.0 | 3 blocks, no exact length |
| 1.2.1 | 3 blocks and 513 bytes |

Build 26347.4 adds the optional UCI fallback. The simulator verifies
513 bytes from FILE_STAT with a blocks-only listing and no UCI transaction
with a valid IEC remainder. Physical confirmation is pending. With the
previous test files in place, run `8:INFO 11:\USB1\API110\DATA.BIN`
on 1.1.0 and substitute API121 on 1.2.1. Expect three blocks and 513 bytes
on both machines. Applications should check DOSEXACT on each result.

VICE and injected faults
cannot establish power-loss safety or the behaviour of all DOS variants.
For a hardware smoke test use a disposable writable disk. Run
`FILETEST NEW.BIN`, `INFO NEW.BIN`, `HASH NEW.BIN`, then
`HASH NEW.BIN > NEW.BIN`. The last command must report a busy file.
Repeat `HASH NEW.BIN` and expect D433 again.

#### Direct SoftIEC verification

Keep NATIVE.D64 mounted on 8. Use a fresh USB directory for each run
(e.g. API110 and API121). Substitute an unused device for 12 if needed.
Run the examples from 8 while the working directory is on 11.

```bat
11:
CD \USB1
MD API110
CD API110
8:FILETEST DATA.BIN
8:INFO DATA.BIN
8:HASH DATA.BIN
DIR
SUBST 12: 11:\USB1\API110
8:HASH 12:DATA.BIN > DATA.BIN
ECHO %ERRORLEVEL%
8:HASH DATA.BIN
8:HASH DATA.BIN > SUM.TXT
8:HASH DATA.BIN >> SUM.TXT
TYPE SUM.TXT
DIR
SUBST 12: /D
```

Expect 513 verified bytes and D433. An exact size is optional. The
alias conflict must report BUSY and a nonzero status, leaving D433
unchanged. SUM.TXT should contain two identical checksum lines. Check
for leftover staging files. Record the first failing command, FILETEST
step, device message and directory listing before retrying.

The developer also confirmed native launch and gameplay with NIBBLES.EXE
on a physical C64 Ultimate running firmware 1.1.0, using the restored
2.3 cartridge. The automated checks above ran in VICE.
The in-batch limit changes as the script changes.
The C runtime tests cover the supported Oscar64 configuration in VICE.
Test a new compiler version against the linked layout and examples before
relying on it.

## Roadmap and open decisions

The API is feature-frozen pending a concrete application need. Overlays
belong to application or SDK tooling. CHAIN is deferred. Keyboard input
and line editing remain application responsibilities.

Defer conversion of built-in commands. The table
below also includes longer-term ideas beyond this milestone.

Consider cc65 and LLVM-MOS C wrappers after experience with Oscar64 applications.

| Range | Proposed additions |
|---|---|
| $36–$3F | Further memory and resident program management |
| $56–$5F | Additional file operations (unassigned) |
| $60–$6F | Device and hardware information |
| $70–$7F | Cooperative events |

Keep the KERNAL available for ordinary I/O. DOS services should add shell
semantics such as logical drives, SUBST, current paths and cartridge access.
Copy results to caller-owned buffers rather than exposing internal structures.

### Phase 9 — FILEMAN.EXE

Use [fileman1](assets/fileman1.petmate) for the main screen. Sketches
2 through 5 illustrate the drive, delete, name and copy prompts only.
An initial Oscar64 sizing probe used 4,904 bytes including two 19-entry
windows and a 128-byte stack. This was an incomplete compile-only experiment.

**9A — API additions and improvements.** [READDIR](#directory-pages),
[GETDRIVES](#storage-queries), GETERRORTEXT, directory renaming and
private FCOPY stream IDs. API version remains 1.0.

**Enumeration cost before the disk cache fix.** In VICE with a 1541 and 27 directory entries
(the example disk plus a timing program), reading the first 19 entries
took 167 and 172 KERNAL ticks in two successive READDIR calls. A
FINDFIRST followed by 18 FINDNEXT calls and FINDCLOSE took 3,173 and
3,194 ticks. Each pair followed GETDISKFREE to invalidate the cache.
The timer excluded program loading, free space checks and printing.
These numbers included repeated disk reads because the original path
comparison read cartridge ROM instead of the hidden directory key.

**1541 retest.** VICE used a 28-entry D64 (the phase 9C example disk
plus a timing program). Each row starts after GETDISKFREE. READDIR
requested 20 records at offsets 0, 19, 0 and 19, checking counts and
first names. Times are KERNAL ticks, excluding FILEMAN drawing.

| Build | Flags | First page | Next | Back | Next |
|---|---|---:|---:|---:|---:|
| 26350.5 | 0 | 175 | 173 | 171 | 172 |
| 26350.5 | DOSPAGEKEEP | 170 | 182 | 168 | 168 |
| 26350.7 | 0 | 178 | 2 | 2 | 2 |
| 26350.7 | DOSPAGEKEEP | 165 | 1 | 3 | 2 |

VICE also confirmed FILEMAN page changes in both directions and F1
refresh after exchanging the D64. The [cache test](tests/native-search.js)
checks physical path and device changes, invalidation, private names
and FIND sharing the same cache. The user confirmed faster navigation on a physical 1541.

The [streamed fixture](tests/native-search.js) with 200 visible entries
counts one open and 19 reads for offset 0, then one open and 38 reads
for offset 19. These counts exclude device selection and volume discovery.

**Hardware checks.** From the example disk, try `DIRPAGE /D` and
`DIRPAGE /D 30`. A SUBST drive above 15 should appear in both. Compare
`DIRPAGE 8: 0` and `DIRPAGE 8: 19` with the disk listing. The second page
on the phase 9B example disk contains eight entries. Check `DIRPAGE 11:\`
and `DIRPAGE 11:\USB1` on both Ultimate firmware versions. Use a fresh
directory for the following checks and stop if creation fails.

```bat
OPTEST MD 11:\USB1\P9TEST
OPTEST COPY STATUS.EXE 11:\USB1\P9TEST\INNER
OPTEST REN 11:\USB1\P9TEST P9MOVED
DIRPAGE 11:\USB1\P9MOVED
OPTEST DEL 11:\USB1\P9MOVED\INNER
OPTEST RD 11:\USB1\P9MOVED
```

Expect INNER to survive the rename. Use unused names for both directories.

**9B — UI and navigation.** The [FILEMAN preview](apps/fileman/README.md)
uses DOSPAGEKEEP from build 26350.3 and retries with zero flags on 26350.2.
Use cartridge build 26350.4 or later. In 26350.3 cached host entries lost
DOSDIRECTORY, so partitions and folders appeared as `?` and RETURN
ignored them. READDIR now sets the flag before caching each record.
The same FILEMAN.EXE works with the corrected cartridge.
Its [Oscar64 source](apps/fileman/fileman.c)
draws directly into the shell screen at $E000 and colour RAM at $D800.
It retains the active font and restores border, background and sprite
enable state on exit. The phase 9B 5,153-byte image, 1,679 bytes of BSS and
padding, 48 bytes of frames and 128-byte stack total 7,008 bytes.
That left 1,159 bytes on a system with no other user-space owners.

Each pane stores 19 DosFind records, a logical path and a page offset.
READDIR fills a temporary 20-record buffer before
committing a new page. One lookahead record avoids fetching an empty
page after an exact multiple. Below root, the synthetic parent occupies
the first row and subsequent offsets account for it. Errors leave the
old page intact. The same temporary storage holds FSTAT and drive-picker
data between reads. DOS manages a single optional host listing across consecutive calls.
With the 20-record initial request and 19-record stride the simulated
400-entry directory needed 381 reads for the first 20 pages instead of
4,010 independent reads. The application never opens a FIND cursor.

**Hardware checks.** Start on the cartridge with `0:` and launch
`8:FILEMAN`. The left pane should show the cartridge and the right pane
should show `<none>` above a blank listing. Move down to CGA.CPI, press SPACE, then move away.
The status line should clear without an asterisk appearing. Press right and check that
`<none>` is highlighted. Press F1 and RUN/STOP to cancel. Press F1,
right and RETURN to open 8 on the other side. Cross the 19th row in both directions
and press SPACE twice on a file to show and dismiss its details.

Try the same with drive 11. Check that USB1 shows `D`. Enter it with RETURN and use `..` to
go back. Check a long path, a large directory and a drive containing
DEL separators. A SUBST root should never show `..`. F1 also cancels
the picker. Outside the picker RUN/STOP returns to the original shell
path.

Press SPACE on a dated file and compare the status line
(`YY-MM-DD HH:MM`) with DIR /D. Try both a root file and a file inside
a subdirectory on each SoftIEC firmware. A missing date stays blank.

For a speed comparison, cross five consecutive page boundaries without
pressing SPACE. Then move back two pages and forward again within the
cache. Finally request file details and cross one more boundary. FSTAT
releases the listing, so the first read after SPACE can take longer.

**9C — File operations.** F3 confirms copying to the opposite pane and
asks separately before replacing an existing file. F5 renames files or
directories. F6 confirms deletion of files or empty directories. F7 creates
a directory, prompting for sectors on a 1581. An empty name cancels. Errors remain
on the status line until a keypress.

F3, F5 and F6 use the highlighted DosFind record in the active pane.
They bypass the separate FSTAT lookup. Empty panes and the synthetic
parent are excluded. F7 uses the active pane even if it is empty.
SPACE shows details until the next key. A second SPACE dismisses them
without a second lookup. The next command still acts on the cursor.
The [Petmate legend](assets/fileman1.petmate) uses white keys on blue
and reverse cyan actions with the existing screen background. It needs
no raster interrupt.

Only Y commits a confirmation.
RUN/STOP cancels a prompt. DEL backspaces in the 16-character name
field. F3 uses FCOPY with DOSCREATE first, retrying with DOSREPLACE
only after DOSEXISTS and a second confirmation. DOS retains control
of file types, staging, locks and publication. FRENAME takes a bare
leaf name. FDELETE and RMDIR are selected by DOSDIRECTORY.
MKDIR initially requests zero sectors. A DOSINVALID response triggers
a size prompt for 1581 media (120–3200 sectors in multiples of 40).

The page buffer doubles as dialog storage and holds the source path
while the destination is built. Decimal subtraction replaces the
general division routines for six-digit sizes and two-digit dates.
The 6,099-byte image, 1,653 bytes of BSS and padding, 48 bytes of
frames and 128-byte stack total 7,928 bytes. This leaves 239 bytes
at an otherwise empty prompt. A batch that occupies more can prevent
FILEMAN from launching.

The changed pane reloads its current page or returns to the first
page if the last entry vanished. Identical logical paths refresh
together. Reopen other aliases or descendants with F1 after a change.
New entries follow filesystem order and may be on another page.

**Hardware checks.** Use two disposable directories. Create a folder
with F7, highlight it and rename it with F5, then open it in the other pane.
Highlight a small SEQ or PRG file and copy with F3. Repeat and decline the
overwrite, then retry and accept. Check the contents with HASH after
leaving FILEMAN. Verify that F6 refuses a nonempty directory. Delete
the test copy, leave the folder and remove it with F6. Repeat across
drives, including a SoftIEC target. Keep the originals backed up.

**9D — FILEMAN v1.0.** RUN/STOP restores the original border, background
and sprite state. CLS ($16, API 1.0, build 26350.8) clears the current
console viewport and homes both the hardware and shell cursors. CONWRITE prints the two lines
below in the shell text colour, including a newline after the copyright.
The interactive shell supplies the blank line and the current prompt.

```text
FILEMAN v1.0 - File manager for MCS-DOS
(C)2026 MCS Labs

8:\>
```

On earlier development cartridges FILEMAN clears the screen itself but
cannot reset the shell's cursor position.

### Phase 8 — Native services before TSRs

Keep API 1.0 and the existing call numbers. The service table above
describes the running implementation. The groups below are implementation
and test milestones. Assign new call numbers as each group is built.

**8A — Shell information and SDK workspace.** Implemented in build
26348.0. See the [API table](#api-10) and [Oscar64 workspace](#optional-oscar64-workspace).
GETENV uses the existing expansion bank gate in single-name mode. A null
source selects that mode, with the length argument carrying the stream
guard. The call leaves batch expansion masks intact. The linked shell
has 58 resident bytes free, down from 77.

**8B — Program and path identity.** Build 26349.2 adds three
[string queries](#string-requests). The navigation and services banks
compile the same [path parser](src/path-parse.h). The services bank
skips device detection and partition lookup. GETPROGRAM reads the
retained executable path in p1, while the other queries use p2 and io
as temporary storage. The existing path gate accepts the full absolute
form so file calls can consume the result. Resident RAM has 26 bytes
free, with 4,578 bytes available in the services bank.

**8B memory review.** Build 26349.3 removes three dedicated buffers
for filename completion (128 bytes), SET (33) and SUBST (64). This
saves 225 bytes of static storage and 11 bytes of resident code, leaving
262 bytes below $8000. The linked shell stack uses 400 bytes, down
from 402. The 8 KiB application area and API 1.0 are unchanged.
[Capacity checks](src/core.c) preserve the full SoftIEC reply at
offset 512 (447 bytes plus NUL) and the other fixed scratch layouts.

**8C — Storage information.** Build 26349.4 adds [GETDRIVEINFO and
GETDISKFREE](#storage-queries) and DRIVEINFO.EXE. The services bank
has 3,798 bytes free and resident RAM has 255 bytes free.

**8D — File and directory operations.** Build 26349.7 adds seven
[file and directory services](#file-and-directory-changes) and OPTEST.EXE.
Bank 35 uses the existing native frame and two idle stream slots for
temporary paths. It calls bank 34 for name reservations, unambiguous
lookup, both copy opens and publication. Keep the shared open path
inlined. Oscar64 lost the returned error in an earlier build with two
separate calls, allowing FCOPY to proceed after a rejected destination.
The 1581 allocation gate uses the existing MD implementation with an
explicit size. Cartridge time changes use a metadata-only journal entry
and leave the on-disk format unchanged.

**8E — Persistent environment changes.** Build 26349.8 adds
[SETENV](#setting-environment-variables) and SYSSTAT /S. The existing
SET bank gate and [shared validation](src/boot.c) keep the cartridge
and shell behaviour aligned. The services bank has 3,484 bytes free
and resident RAM has 145 bytes free.

Defer CHDIR and SETDRIVE. Phase 9A adds drive enumeration for FILEMAN.
Leave out FMOVE, formatting
services, GETSYSTEMINFO and GETTICKS. Revisit these if a program needs them.

### Ultimate verification for phases 8C, 8D and 8E

Use build 26349.8 and the matching NATIVE.D64. Run from the example
disk with numeric drive IDs. The examples below assume drive 8. If an
external SD2IEC occupies 8, mount the example disk on 9 and start with
`9:`. Substitute 9 for 8 in DRIVEINFO too. Keep SoftIEC on 11. Use a
fresh session and unused test names. Run one command at a time. Stop
on an unexpected result. OPTEST never prompts.

#### Firmware 1.2.1, example disk and cartridge

```bat
8:
VER
DRIVEINFO 8
DRIVEINFO 0
OPTEST COPY STATUS.EXE 0:P8SRC
OPTEST COPY STATUS.EXE 0:P8SRC
OPTEST REN 0:P8SRC P8DST
OPTEST STAMP 0:P8DST
DIR 0:P8DST /D
OPTEST LOCK 0:P8DST
INFO 0:P8DST
OPTEST DEL 0:P8DST
OPTEST UNLOCK 0:P8DST
OPTEST DEL 0:P8DST
```

* **8C** — Expect free blocks for a D64 on a 1541 and free bytes for
  the cartridge. Exact counts vary with contents.
* **8D** — The duplicate COPY must return DOS 5. The stamp sets
  29 February 2024 at 12:34:56, displayed according to the locale
  and available columns. INFO should show a 21-byte PRG with RO.
  The locked DEL must return DOS 7. Unlock and delete should succeed.

#### Both machines, SoftIEC and SUBST

Choose an unused logical number in place of 10 if occupied. Confirm
P8TEST and P8VAR are unused. Use a different directory on the second
machine if the USB stick still has the first test's files. Start at the
root of 11. If necessary use `CD 11:\` before the first query.

```bat
DRIVEINFO 11
OPTEST MD 11:\USB1\P8TEST
SUBST 10: 11:\USB1\P8TEST
DRIVEINFO 10
OPTEST RD 11:\USB1\P8TEST
FILETEST 10:SOURCE
OPTEST COPY 10:SOURCE 10:SECOND
OPTEST REN 10:SECOND RESULT
HASH 10:RESULT
INFO 10:RESULT
OPTEST LOCK 10:RESULT
OPTEST STAMP 10:RESULT
```

* **8C** — On 1.1.0 expect SoftIEC. On 1.2.1 expect SoftIEC partitions.
  The root is a volume list. Drive 10 should show `10 -> 11 SUBST`,
  Host, files and directories. Free space is unknown in both cases.
* **8D** — While SUBST is active, RD should return DOS 8 (busy) even for an empty directory. FILETEST should
  verify 513 bytes. Expect CRC16=D433. INFO should report three blocks
  and, when available, 513 bytes. File length and volume free space
  are separate capabilities. Both LOCK and STAMP should return DOS 9
  on a host filesystem.

#### Both machines, shell integration and cleanup

```bat
SYSSTAT /S P8VAR "two words" >10:NOTE
TYPE 10:NOTE
ECHO [%P8VAR%]
SYSSTAT /S VER bogus
ECHO %ERRORLEVEL%
SYSSTAT /E VER
SYSSTAT /S P8VAR ""
SYSSTAT /E P8VAR
```

**8E** — NOTE should contain `Variable set`. The prompt should expand
the value to `[two words]`. The VER update should fail with status 1
and VER should remain 2.3. The final query should say `Variable not found`.

```bat
SUBST 10: /D
OPTEST RD 11:\USB1\P8TEST
OPTEST DEL 11:\USB1\P8TEST\NOTE
OPTEST DEL 11:\USB1\P8TEST\RESULT
OPTEST DEL 11:\USB1\P8TEST\SOURCE
OPTEST RD 11:\USB1\P8TEST
```

After removing the SUBST mapping, RD should return DOS 7 because the directory still contains files. The last
should succeed. Only delete files created by this run.

### Phase 6 and the MARC open budget

MARC creates and extracts flat LHA archives (.LHA by default, .LZH
also accepted) for SEQ, PRG and USR. See [Phase 7](#phase-7-marc).

Limit MARC to **254 members**. One archive plus 254 successful member
opens uses all 255 nonzero IDs. Do preflight checks with FSTAT and FIND.
Keep each input open across the two compression passes and rewind it
with FSEEK after measuring size and CRC. This lets the writer emit the
header before the compressed data. Extraction likewise opens each output
once. Any extra successful FOPEN reduces the available member count.
Reject overflow explicitly and abort unpublished output on failure.
Never silently truncate a wildcard expansion. Exclude the archive from
input, including any old version seen before opening the writer.

**Cross-directory policy (Option B).** After SUBST resolution, reserve()
uses the physical drive model cached by navigation. It does no extra IEC
probe. With live streams on the same device, allow directory changes on
unmounted SoftIEC when the first nonempty path component matches in full.
Legacy SoftIEC uses the storage root (USB1 differs from USB10). Partitioned
SoftIEC uses the resolved partition number (@1 differs from @10). The
virtual root has no volume. Selection depends on protocol, without a
firmware version check. Tests on hardware covered sibling directories.

Other backends, mounted images and volume changes retain the guard.
The separate restriction on switching directories under redirected
output still applies. DOSBUSY leaves existing streams open and positions
intact. Retry a rejected FINDNEXT after closing the conflicting handle.

**Hardware check.** Use fresh names in one writable directory. Run
`FILETEST P6DATA` then `IOTEST P6DATA P6OUT P6D?TA`. Expect one match
and a four-byte SEQ containing FF 00 00 01. Repeat on the cartridge
using `0:` on all three paths and in a SoftIEC scratch directory using
the drive prefix on the programs if needed. Repeating IOTEST with the
same output must fail at step 5 and leave the file intact. This checks
the guarded API. Qualifying a backend to relax the guard requires a
separate test with disposable directories, two live readers, then a
reader and a writer, verifying both contents and positions after each
directory change, rewind, error and close.

### Phase 6C cross-directory qualification

Build 26347.11 retired the private $EF diagnostic used to qualify the
P6A and P6B sibling pair. XDIR now uses only public API 1.0 calls.
Update both the cartridge and the example disk for this test.

On each Ultimate, use a fresh, disposable parent on USB1. Keep the
example disk on drive 8. Run each line separately and stop on failure.

```bat
11:
CD \USB1
MD P6TEST
CD P6TEST
MD P6A
MD P6B
8:XDIR SETUP
8:XDIR BASE
8:XDIR READ
8:XDIR WRITE
8:XDIR MIX
8:XDIR CHECK
DIR P6A\*
DIR P6B\*
```

SETUP creates and verifies two different 513-byte SEQ files named
SAMPLE, one in each directory. It refuses existing samples or a result.
BASE checks two independent readers in P6A. READ alternates
between directories across block boundaries, rewinds and exercises
FSTAT, FIND and a missing file. WRITE repeats READ before creating
P6B\RESULT. It keeps the writer open during a switch and rewind, closes
it while the reader is live, then verifies the output and both originals.
CHECK independently rereads both samples. No command removes the files.
Expect SAMPLE and JOINED in P6A and SAMPLE plus RESULT in P6B.
JOINED is 1,026 bytes. The other three files are 513 bytes each.

Record the firmware, device, command, failed step, DOS code
and drive status. After a failure, CHECK can independently test the
originals. Inspect both directories before trying another fresh pair.

| Steps | What failed |
|---|---|
| 1–5 | Setup preflight, creation or independent sample verification |
| 6–9 | Second open/read, first reader continuation, second reader continuation, close and rewind in one directory |
| 10–14 | First reader, second open and alternating reads |
| 15–17 | Rewind, continued read and close |
| 18–22 | Reverse direction, metadata, enumeration and missing file |
| 30–34 | Staged write across a directory switch, rewind and close |
| 35–37 | Published data, originals and output location |
| 40–43 | Create JOINED, check member order, metadata and open |
| 44–49 | Rewind, two passes, write, EOF, close and end of enumeration |
| 50–53 | Publish, reopen and verify JOINED through EOF |

Build 26347.9 passed the control run using cartridge and 1541 paths.
The host independently verified all 513 output bytes. On a VICE 1581,
BASE failed at step 7 with DOS code zero. The first reader failed the
count, data or position check after the second reader accessed the same
file. Treat concurrent reads of the same file on this model as unreliable
pending diagnosis. In a separate invocation, READ failed at step 13 with
DOSREADERR when resuming the first stream after selecting the second
partition. CHECK verified both originals. Keep partition switching
blocked. A successful SoftIEC check only qualifies the tested firmware
and same-volume operation. Cross-volume switching remains outside this test.

#### Streamed directory fix in 26347.10

On C64 Ultimate 1.1.0, SETUP and BASE passed with 26347.9. READ returned
DOSEND at step 20 despite a matching SAMPLE. WRITE also crashed. WRITE
starts by repeating READ, so this does not establish that a write had
started. After restart, CHECK verified both original samples.

The linked code for the first host_next call in the search loop passed
an uninitialized pointer. Oscar64 assigned the address of the local
entry only after the call. A single-entry directory could appear empty
and the first record could overwrite unrelated RAM. The exact address
affected during the crash is unknown. The issue applies to streamed
directories, including other firmware versions. Use 26347.10 or later.

[search_next](src/native.c) now owns the entry in a non-inlined helper
called once per record. [The linked-image test](tests/banked-image.js)
checks that the destination matches the entry address in the linker map.
[The simulator](tests/native-search.js) also covers a single matching
record followed by exhaustion. With 26347.10, READ on the original
1.1.0 samples returned SAMPLE as a three-block SEQ and completed normally.
On the same machine, SETUP, WRITE (including its complete READ pass)
and a separate CHECK passed in a fresh pair of sibling directories.
WRITE verified the published 513-byte RESULT in P6B, both original
samples and the absence of RESULT in P6A. The original crash did not
recur. The developer also reported the full qualification sequence
passed on 1.2.1.

### Phase 6D combined file operations

XDIR MIX keeps a staged P6A\JOINED open while searching P6B for
six-character names. It checks RESULT then SAMPLE, calls FSTAT and
opens each input once. After a verification pass through EOF it rewinds
the reader and copies the second pass. It closes the writer explicitly
and verifies every byte with different read boundaries. There are no
archive headers or compression in this test.

To reuse a successful Phase 6C pair, start in its parent directory and
run READ, MIX and CHECK. MIX requires RESULT and refuses to replace
JOINED. A second MIX should fail at step 40. An early return before
publication leaves cleanup to the native program exit handler.

On 26347.11 the [VICE control](tests/native-cross-control.js) used
the cartridge for P6A and a 1541 for P6B. MIX failed at step 41 before
RESULT existed, succeeded after WRITE and refused a repeat at step 40.
The host compared all 513 RESULT bytes and all 1,026 JOINED bytes after
copying JOINED to the disk. The [1581 regression](tests/native-cross.js)
returned DOSBUSY at step 6 for BASE and step 11 for READ and WRITE.
CHECK verified both originals. These runs exercise independent devices
and blocked switches. The developer subsequently confirmed the Phase 6D
SoftIEC hardware checks, including same-volume MIX.

### Phase 7 MARC

[MARC v1.0](apps/marc/README.md) is a standalone Oscar64 utility.
Run `MARC A archive source [lh0|lzs]`, `MARC X archive [directory]`,
`MARC L archive` or `MARC T archive`. A accepts one required filename or
wildcard pattern. Creation is flat and excludes the active output via
the native search filter. Missing extensions default to .LHA.
The header and status lines use DOS output so they can be redirected.
The optional method is case-insensitive. Use `lh0` for stored data or
`lzs` (default) to try compression. Numeric options are no longer accepted.

**Format.** The SEQ archive consists of level 0 LHA members followed by
a zero byte. Multi-byte quantities are little-endian. For an ASCII name
of length N, MARC emits the following layout.

| Offset | Contents |
|---|---|
| 0–1 | N + 27, then the low byte of the sum of all remaining header bytes |
| 2–6 | ASCII `-lh0-` (stored) or `-lzs-` (LArc LZSS) |
| 7–14 | Packed and original byte counts, each 32 bits |
| 15–20 | DOS epoch 1980-01-01, attribute $20, level 0 |
| 21–21+N | N and the bare filename (1–16 bytes) |
| 22+N | CRC16 of the original bytes, initial zero, reflected polynomial $A001 |
| 24+N | Generic OS byte $00, ASCII MCS, then DOSSEQ ($10), DOSPRG ($11) or DOSUSR ($12) |
| 29+N | Packed data, including the original load address for PRG input after decoding |

The type tag is a MARC convention in the [level 0 extended area](https://github.com/jca02266/lha/blob/master/header.doc.md).
It does not change the stored filename or payload. Other readers may
ignore it or lose it on repacking. Untagged members default to SEQ.
Reject paths, device separators, wildcard characters and invalid names.
DOSCREATE refuses collisions. CRC failure aborts the current member
without rolling back previously closed members. A failed creation
abandons the entire writer via normal native exit cleanup.

**Compression.** The 2,048-byte ring starts filled with spaces at write
index 2031. A one bit introduces an eight-bit literal. A zero introduces
an eleven-bit absolute ring index and a four-bit length minus two.
Bits are sent most significant first. Matches can overlap. The encoder
tracks one candidate per low-six-bit hash slot. This bounds search
time and costs 128 bytes. It measures each input and rewinds it once,
falling back to stored data unless the packed payload is smaller.
A second-pass mismatch in length, packed count or CRC aborts creation.
The decoder consumes exactly the declared sizes. T shares X's decoder.
L streams past payloads without validating their CRCs.

**Memory.** The [build script](apps/marc/build.js) uses the SDK's
optional codeStart to place persistent code at $8821. The entry stub
remains at $8010. A separate linker region at $8021–$8820 holds
the one-time command parser, its strings and the archive path. Once
parse() has returned and the archive is open, the ring overwrites
this entire region. Keep all later code and data outside it. The
7,238-byte image needs 626 more bytes for BSS and alignment, 56 for
static frames and 128 for the stack, totalling 8,048 bytes. This leaves
119 bytes on an otherwise empty system. Batch allocations can prevent
launch.

**IEC channel protection in 26347.12.** Opening a cartridge writer
normally invokes cart_touch to timestamp the new file. Automatic clock
detection can cycle through IEC devices and evict a command channel.
Closing SA15 can close the archive reader on a 1541. In VICE, extraction
failed at the next read. Native cartridge opens now skip this optional
probe while a live IEC stream or IEC file redirection is reserved.
The same extraction passed after the change. The new file can therefore
lack a timestamp even on a machine with a clock. FCOPY can avoid this
limitation because it owns both streams. It saves the source time or
clock fallback in FileState before opening the reader and applies it to
the pending cartridge writer before transferring data. Independent
FOPEN calls, including MARC extraction, retain the original protection.

**Output columns.** L and T reserve columns 1–16 for each filename and
column 17 for a separator. L right-aligns the original and packed sizes
in columns 18–23 and 25–30, including totals for one-, two- and three-digit
file counts. Wider sizes expand as needed. T starts each result in column
18 and ends a successful run with a line such as
`Tested 20 files: archive OK.`

**Short final reads.** The original MARC reported `File changed.` on
ARGPROBE.EXE with `MARC A 0:BACKUP *.EXE` on Ultimate 1.1.0 and in
VICE. A write inside encode() replaced the final read count of 94 with
120. This let the encoder consume 26 stale bytes. flush() now keeps its
own write count. The two-pass length and CRC checks remain in place.
[The disk test](tests/native-examples.js) exercises the wildcard and
tests the archive. VICE archived all 20 programs on the corrected disk
(24,913 original bytes, 23,818 packed) and T verified every member.
[The round trip](tests/marc.js) also includes a
214-byte input whose final short block triggers an output flush in
both stored and compressed mode.

**Verification.** The original [VICE round trip](tests/marc.js) archived three
1541 files, extracted them to the cartridge and re-archived them in
stored mode. The [host decoder](tests/marc-format.js) checked names,
types, headers, payloads and CRCs in both archives. The 2,170-byte
repetitive member crossed the window boundary and packed to 536 bytes.
The 257-byte PRG and three-byte USR were stored. Lhasa 0.6.0 extracted
all 2,430 bytes exactly from the mixed archive. Windows tar extracted
the stored archive byte for byte and 7-Zip 19.00 tested it successfully.
Both Windows tar and that 7-Zip version rejected LZS decompression.
Use option `lh0` for those readers. [Negative tests](tests/marc-errors.js)
covered CRC rollback, an existing destination, untagged SEQ fallback,
invalid paths, unsupported LH5, truncated data, a missing source and an
empty wildcard followed by a successful retry.

## Resident programs

### Phase 10A and 10B — Installation and SDK

ATSR.EXE (ca65) and CTSR.EXE (Oscar64) install small counters. Each launch
without arguments installs another instance. Try this on the example disk
after booting a fresh shell.

```bat
ATSR
CTSR
CTSR
MEM /C
CTSR CHECK
CTSR CHECK
UNLOAD /I:2
CTSR CHECK
UNLOAD ATSR
UNLOAD /A
LIMIT
```

The two checks should show counts of one and then two for each ID. The
third omits ID 2. LIMIT should report $9FE7 outside a batch on an empty
system. CTSR DROP removes the first matching C instance through the API.
CTSR FAIL exercises INIT rollback (ERRORLEVEL 77). CTSR BAD submits an
invalid entry offset and should print "Install refused".

MEM /C shows resident IDs from 1 through 255. UNLOAD accepts a filename
with an optional .EXE suffix, irrespective of the original path. If names
collide, specify the decimal ID with /I. UNLOAD /A removes all residents
even when the list is already empty. Removal needs no executable file,
consent or cleanup callback. Unload only removes DOS-managed resources.
An installer must leave no private interrupt hooks or open KERNAL channels.

A four-byte signature identifies a product. The example builder computes
CRC32 over a stable uppercase ASCII vendor.product string on the host.
It is an identity convention, with no security guarantees. The runtime
ID identifies one instance. IDs skip zero and all live IDs when wrapping.
They are valid only until removal. Rediscover an instance before using it
from a later command. Multiple instances and duplicate filenames are legal.

### Memory and execution

[Bank 32](src/tsr.c) shares the allocator bank with MEM and UNLOAD.
Five bytes hold the ID counter, event mask, last scheduler tick, wakeup
interval and idle tick. Each instance owns the
payload, seven bytes of metadata (signature, relocated entry word and
event mask) and the existing 25-byte allocation descriptor. Its state byte
holds the ID. Only TIMER instances use four extra bytes immediately before
the metadata for the last timestamp. Their descriptor's bytes field holds
the interval. Size accounting always uses the complete allocation size.
There is no separate pool or registration array. The measured ATSR payload is 54 bytes and CTSR is 176 bytes
including its private stack and zero-initialized data.

The installer is an ordinary native program at $8000. KEEP looks for
the highest suitable hole above its allocation. Otherwise it converts
the top of the installer's own block into the new resident, reusing its
descriptor. It patches the validated source in place and moves it with
memmove. The loader releases the installer on normal exit, failed INIT
or placement in a separate hole. It keeps a converted descriptor on
success. No earlier owner moves during installation. A hole above another owner contributes
to total free space but cannot extend the contiguous foreground prefix.

Existing residents survive shell commands, batches and native EXE launches.
A conventional C64 program or BASIC takes over the machine. Residents
are silently lost on that transition. The session journal has only 433
bytes spare and excludes resident memory. A failed lookup leaves them
intact. REBOOT and reset discard all instances.

### API 1.0 resident requests

Words are little endian. Calls use JSR $09FC with A = service and X/Y =
pointer, except REMOVETSR. A returns DOS status as usual. On success
KEEP terminates the installer directly. A rejected request returns to the
installer. After relocation begins, a failing INIT terminates the installer,
rolls back the new allocation and sets ERRORLEVEL to the callback result.

| KEEP offset | Bytes | Field |
|---|---:|---|
| 0 | 4 | Product signature |
| 4 | 2 | Writable payload source linked at $8000 |
| 6 | 2 | Complete length including private data and stack |
| 8 | 2 | Callback entry offset inside the payload |
| 10 | 2 | Pointer to fixups, ignored when count is zero |
| 12 | 2 | Number of three-byte fixups |
| 14 | 1 | Event mask, OR of the eight events below. INVOKE requires build 26353.0 or later. |
| 15 | 1 | TIMER interval, 1–255 KERNAL ticks. Required only with TIMER. |

Each fixup contains a byte offset word and a carry operand. Bit 15 of
the offset marks a high byte. Low bytes add the low relocation delta.
High bytes add the high part of (delta + original low byte), supporting
split immediate operands. Offsets must strictly increase after masking
bit 15. The table must be disjoint from the payload. The installer and
original fixup records are discarded. KEEPMOVE retains a compressed map.
See [SDK tooling](sdk/tsr.js) and
[example packaging](sdk/tsr-examples.js).

FINDTSR reads a four-byte signature and a previous ID byte. Start with
zero. Continue with the last result in allocation order. DOSMISSING
and X=0 indicate exhaustion. REMOVETSR takes the ID in X with Y=0.
CALLTSR takes five bytes (ID, command, buffer pointer word, byte length).
The buffer must belong to the caller for the entire synchronous call.
Zero length needs no buffer. X returns the reply on success.

The common callback receives A = event, X = its ID, Y = MESSAGE command,
KEY byte or zero for other events. During MESSAGE, $C39C–$C39D holds the buffer address and $C39E
its length. The buffer expires on return. Return via RTS with A = status
for INIT or reply for MESSAGE. INIT sees the final address and ID before
installation commits. Bank 32 remains mapped at $A000. Keep the hardware
stack balanced and leave banking unchanged. DOS saves $02–$8F in I/O
scratch across each callback and restores $0286. Ordinary callbacks get DOSBUSY (A=8, carry set) even for EXIT. FILEIO
uses command scratch instead of I/O scratch and allows the file subset
below. No event permits IRQ hooks or retaining foreground pointers.

### Phase 10C — Interactive events

| Bit | SDK constant | When it runs | Return A |
|---|---|---|---|
| $01 | DOSINIT | Once at the final address | Zero accepts installation |
| $02 | DOSPROMPT | Before a new interactive prompt | Zero or DOSREQUESTIO |
| $04 | DOSTIMER | When due on a quiet command-line poll | Zero or DOSREQUESTIO |
| $08 | DOSIDLE | While waiting for input, at most once per six ticks | Zero or DOSREQUESTIO |
| $10 | DOSKEY | Ordinary command-line input before key bindings | Replacement byte or zero to consume |
| $20 | DOSMESSAGE | Synchronous CALLTSR | Reply byte |
| $40 | DOSFILEIO | Deferred turn at an empty interactive prompt | Ignored |
| $80 | DOSINVOKE | Unqualified command matching the resident name | [Invocation reply](#phase-12a--invocation-messages) |

C callbacks use dosevent, dosid and doscommand from [resident.h](sdk/oscar64/resident.h).
KEY passes its result to the next subscriber in MEM /C address order.
Zero ends the chain. RETURN and RUN/STOP bypass filters, as do synthesized
CTRL shortcuts and automatic acceptance of a binding. EDIT, COPY CON,
batch text and application input bypass these hooks. Prompt redraws during
completion do not emit a second PROMPT.

The shell caches the event mask at installation and recomputes it after
removal. The input loop checks the KERNAL key queue and CTRL shortcuts
first. Without periodic subscribers it skips the timer check. Otherwise
it compares the low jiffy byte with a shared delay capped at 128 ticks.
A due poll reads RDTIM once, checks individual timers and computes the
next wakeup. A new prompt or directory completion forces a fresh check.
One tick is about 1/60 second. Late timers fire once and restart from
the current sample. The clock wraps at 5,184,000 ticks. No events run
independently during other commands or foreground applications.

Try the following at a fresh prompt, pausing a few seconds before CHECK.

```bat
EVENTS
ECHO A!#B
EVENTS CHECK
EVENTS TIMER
EVENTS CHECK
MEM /C
UNLOAD /A
ECHO A!#B
```

[EVENTS](sdk/events-install.c) occupies 356 bytes including its stack and
timer. Its filter replaces ! with ? and consumes #, so the first ECHO
prints A?B. CHECK reports 16-bit prompt, timer, idle, key and deferred IO counters.
The TIMER variant requests only TIMER and MESSAGE. Its timer advances
roughly once a second while waiting, with the other counters at zero.
After unloading, the same ECHO prints A!#B.

### Phase 10D — Lifecycle and measured overhead

[PAL VICE stopwatch measurements](tests/tsr-cycles.js) count cycles from
one command-line CTRL scan to the next. Median of five quiet polls.

| State | Cycles |
|---|---:|
| Build 26351.3, empty | 217 |
| Build 26351.4, empty | 221 |
| One EVENTS instance, no work due | 238 |
| Three EVENTS instances, no work due | 238 |

Seven scheduled calls measured from JSR through return took a median
6,670 cycles with one instance and 17,319 with three (about 6.8 and
17.6 ms at 985,248 Hz). This includes bank changes, context preservation
and the example callbacks. Samples include ordinary idle work. Other
events coinciding, IRQs and resident code can increase latency. Prefer
TIMER for infrequent tasks. Keep IDLE and KEY handlers short.

### Phase 10E1 — Deferred requests

Subscribe to DOSFILEIO ($40) and return DOSREQUESTIO ($40) from PROMPT,
TIMER or IDLE. The same value in KEY or MESSAGE remains ordinary data.
FILEIO cannot request another turn by returning $40. Each instance has
one pending bit in its existing event byte. Repeated requests merge.
UNLOAD discards pending work with the instance. One shared byte records
the most recently served ID. No pointers or queues survive a poll.

The editor checks the aggregate pending bit after queued input and CTRL
shortcuts. An empty command line, inactive completion and released
Commodore key are required. The scheduler scans the allocation list once,
selects the next pending ID in circular order and rechecks the keyboard
queue. It runs at most one callback before polling for input again.
There is no preemption once it starts. In 10E1 FILEIO was a dry run.
The 10E1 gateway returned DOSBUSY for every resident callback.

Build 26351.5 uses 250 additional bytes in bank 32 and leaves 60
resident bytes free, four fewer than 26351.4. The allocation overhead
per resident is unchanged. The example's larger counters and code are
part of its own payload. [PAL VICE measurements](tests/tsr-cycles.js)
gave these results for the new build.

| Operation | Cycles |
|---|---:|
| Empty prompt poll | 228 |
| Quiet poll with one or three EVENTS instances | 245 |
| Periodic dispatch with one instance, median | 6,616 |
| Periodic dispatch with three instances, median | 17,285 |
| Deferred dispatch with one EVENTS IO instance, median | 6,148 |

Quiet polling adds seven cycles in both configurations. The deferred
measurement covers the entire banked service call including the scan
and C counter update (about 6.2 ms on PAL). It excludes the requesting
event and all storage latency. Dispatch medians use seven samples.

Install EVENTS IO at a fresh prompt. Wait a few seconds, then type
EVENTS CHECK and wait several more seconds before pressing RETURN.
Timer should pull ahead of IO while the line is occupied. Run EVENTS
CHECK again after leaving the prompt empty. IO should advance. Install
a second EVENTS IO to see both counters advance. Finish with UNLOAD /A.

### Phase 10E2 — Read-only resident file services

In 10E2, DOSFILEIO initially accepted the API 1.0 requests
for FOPEN ($40, DOSREAD only), FREAD ($41), FCLOSE ($43), FSTAT ($44),
GETFILEERROR ($46), FTELL ($48) and GETERRORTEXT ($55). See 10E3 below
for the current list. Unsupported services return DOSBUSY. Check the returned status directly.
Gateway refusals do not update file diagnostics. EXIT cannot unwind
the callback. Return with RTS.

The [bank 32 bridge](src/tsr.c) swaps $02–$8F between the resident and
shell through command scratch so reads may use the full I/O buffer.
The existing [file bank](src/native-files.c) validates request records,
paths and output ranges against the relocated payload. The upper bound
excludes the timer stamp, resident metadata and allocation descriptor.
This is cooperative validation. The 6510 cannot prevent direct memory
access. File calls use normal MCS-DOS paths, including SUBST.

The [prompt editor](src/edit.c) hides its underscore sprite before
entering FILEIO and restores it afterwards if the blink phase was on.
This covers the whole callback including path restoration. Leaving
sprite 0 active during IEC transfers can stall the KERNAL with IRQs
disabled. The prompt may already be visible while the drive is busy.

On a PAL C64 Ultimate with firmware 1.2.1, the unmodified 26351.8
build stalled during RREAD STATUS.EXE on SoftIEC. The captured stacks
showed KERNAL CHRIN in directory or partition reads. The failure
recurred with external drives disconnected. Foreground INFO and HASH
succeeded on the same file. Two temporary diagnostic images differed
only in the mask applied to $D015 before the callback. Preserving
sprite 0 reproduced the stall. Clearing it returned the expected
16 bytes. This points to sprite DMA affecting serial timing. The
individual bus transitions were not measured.

The first accepted call initializes the existing two-slot file table.
The callback must finish all work in one turn. DOS closes leftover
readers, silently attempts to restore touched devices, invalidates the
location cache and restores ERRORLEVEL. Logical working directories
survive even if a device disappears. A later shell command can perform
normal recovery. Never save a handle for another turn. Numbers may be
reused. A callback issuing no file requests skips file setup and cleanup.

[RREAD](sdk/rread.c) uses [MESSAGE](sdk/rread-install.c) to copy one
request into resident memory. The next PROMPT requests one turn. CHECK
retrieves the cached result. No recurring timer or background polling
is involved. The payload is 806 bytes, 838 including metadata and the
descriptor. Try these commands from drive 8.

```bat
RREAD
RREAD 0:README.TXT
RREAD CHECK
RREAD 8:STATUS.EXE
RREAD CHECK
RREAD STAT 8:STATUS.EXE
RREAD CHECK
RREAD 0:ABSENT
RREAD CHECK
UNLOAD RREAD
```

Reads report the count and first and last byte of a sample up to 16
bytes. STAT reports the type and block count. A missing file reports
DOS 3. On SoftIEC use a known file such as `11:\USB1\UTILS\NATIVE.D64`.
Wait for each request to finish. Typing ahead can defer the callback.

The [VICE timing test](tests/native-rread.js) times the complete banked
callback from the command editor, excluding the foreground RREAD launch.
It uses PAL timing, true 1541 emulation and a disposable copy of the
example disk. These are individual samples from build 26351.8 with
the same STATUS.EXE data on each medium. The sample includes the PRG
load address. File reads include open, read, tell, close and cleanup.

| Request | PAL cycles | Time |
|---|---:|---:|
| Cartridge, 16 bytes | 265,164 | 269 ms |
| 1541, 16 bytes | 12,516,678 | 12.704 s |
| 1541, STAT only | 11,004,277 | 11.169 s |
| Cartridge, missing file | 169,356 | 172 ms |

Even the metadata lookup is disruptive on floppy. The ordinary file
bank invalidates the directory cache before lookup and findfile reads
the directory on a 1541. Keep file access explicitly user-triggered
on slow media. A small transfer size alone cannot bound the pause.

The [guard test](tests/native-rguard.js) installs a
[test resident](tests/resident-read.c) that leaves a reader open twice,
checks invalid ranges, rejected mutations and diagnostics, and verifies
that STATUS still returns 42. A subsequent foreground FILETEST checks
that ordinary writes and reads still work.

Filename completion borrows p2 and p1.dir while the editor owns the
interactive prompt. No file callback runs during completion. This
saves 292 bytes of compiler stack compared with keeping a Path and a
128-byte prefix local to the editor.

### Phase 10E3 — Resident writes and seeking

In 10E3 the [FILEIO gateway](src/tsr.c) accepted ten API 1.0 services. [10F](#phase-10f--snapcom) adds FDELETE. Numbers,
request layouts and errors match the foreground file API.

| Selectors | Services |
|---|---|
| $40–$43 | FOPEN (READ, CREATE, REPLACE, APPEND), FREAD, FWRITE, FCLOSE |
| $44–$46 | FSTAT, FABORT, GETFILEERROR |
| $48–$49 | FTELL and FSEEK on readers |
| $55 | GETERRORTEXT |

Other selectors, including EXIT, PRINTFILEERROR, directory enumeration
and file management, return DOSBUSY. Ordinary callbacks still cannot
call DOS. Use MESSAGE to copy a request into the resident and collect
the result later. Retain the returned error in resident storage.

The existing file bank validates pointers, resolves SUBST and owns two
stream slots, including at most one writer. A flag in the scratch file
table tells it that the last command's p1 is no longer an executing
program. Batch protections remain in place. No handle survives the
callback. FCLOSE explicitly publishes a successful writer. Check its
status even if FWRITE succeeded. FABORT discards a staged write and
returning with an open writer requests the same cleanup automatically.
The ordinary device and recovery limitations still apply.

FSEEK uses absolute byte offsets. On IEC, forward seeks consume bytes
and backward seeks reopen the stream. APPEND may copy the whole old
file. All this work and final cleanup block the prompt.

#### Testing RWRITE

The [C resident](sdk/rwrite.c) occupies 1,030 bytes including its
descriptor, metadata and private stack. Its [installer](sdk/rwrite-install.c)
queues a single request each time. Use a **new disposable filename**.
If NEW reports DOS 5, choose a different name before continuing.
REPLACE overwrites an existing SEQ file without prompting.

```bat
RWRITE
RWRITE NEW TRIAL
RWRITE CHECK
RWRITE REPLACE TRIAL
RWRITE CHECK
RWRITE APPEND TRIAL
RWRITE CHECK
RWRITE ABORT TRIAL
RWRITE CHECK
RWRITE LEAK TRIAL
RWRITE CHECK
RWRITE SEEK TRIAL
RWRITE CHECK
TYPE TRIAL
UNLOAD RWRITE
```

Wait for the prompt cursor to reappear between commands. NEW writes
one line containing “one”. REPLACE changes it to “two” and APPEND adds
“add”. CHECK reports “Committed.” for these three operations. ABORT
stages “bad” and explicitly aborts. LEAK deliberately leaves the staged
writer open for DOS to abort. CHECK reports “Aborted.” and “Left open.”
respectively. SEEK samples offset 4 and then rewinds to 0, reporting
“a” then “t”. TYPE should still show exactly two lines, “two” and “add”.
The test leaves TRIAL on disk for inspection.

#### Time spent waiting for the prompt

These are single PAL VICE measurements in seconds for the FILEIO
callback including cleanup. They exclude launching RWRITE from the
cartridge and running CHECK or TYPE. The 1541 used true drive emulation.

| Operation | Cartridge | Stock 1541 |
|---|---:|---:|
| NEW | 0.939 | 19.912 |
| NEW on existing file | 0.193 | 12.803 |
| REPLACE | 0.956 | 23.580 |
| APPEND | 0.958 | 25.304 |
| ABORT | 0.896 | 20.181 |
| LEAK | 9.113 | 19.389 |
| SEEK and rewind | 0.333 | 16.003 |

The cartridge LEAK test ran immediately after ABORT. Aborting marks
the [journal](src/easyflash/journal.h) tail dirty, so the next writer
has to compact it first. The 9.113 seconds include that work. Even a
four-byte append on the 1541 held up input for 25 seconds. Reserve
slow operations for explicit user requests.

### Phase 10F — SNAP.EXE

[SNAP](apps/snap/resident.c) is a single-instance C resident. Its
[installer](apps/snap/install.c) uses the MCSLABS.SNAP signature to find
and remove it. Build separately with `node apps/snap/build.js` or as part
of the SDK example disk. The 2,582-byte payload includes the screen
buffer, a 39-byte path buffer and private stack. SNAP occupies 2,614
bytes including metadata regardless of the path. No timer or idle
polling is needed. The 3,941-byte SNAP.EXE requires build 26355.1 or later.
Use `SNAP /Q` or `SNAP /QUIT` even after changing disks. The installed
listener accepts the older Q and QUIT spellings too. It rejects malformed
arguments with DOSBADARGS so the shell reports Invalid parameter without
trying to load a second copy. With CLOCK present, only 3,406 bytes of
foreground capacity remain and SNAP needs 4,088 bytes to launch.
Remove it before launching larger applications such as MARC or FILEMAN.

Use a test directory where **0.SNP through 9.SNP are disposable**.
SNAP reserves those names by convention. Saving replaces a matching
SEQ file and deleting removes the named file without asking.

| At an empty interactive prompt | Action |
|---|---|
| SNAP | Install once. Prints `SNAP.EXE: Installed`. |
| CTRL-S | Save the visible 40 by 25 screen in the snapshot directory. |
| CTRL-0 through CTRL-9 | View the corresponding snapshot. RUN/STOP restores the previous screen. |
| Commodore-0 through Commodore-9 | Delete the corresponding snapshot. |
| SNAP /Q or SNAP /QUIT | Remove the resident. UNLOAD SNAP also works. |

By default, all three shortcuts use the current directory. To keep
snapshots together, set SNAPPATH at any time. For example,
with an existing directory on SoftIEC and SNAP.EXE on drive 8, use

```bat
SET SNAPPATH=11:\USB1\SNAPS
8:SNAP
```

SNAP reads SNAPPATH once per save, view or delete using GETENV before
opening any files. Changes apply on the next shortcut without resetting
the counter. Use `SET SNAPPATH=` to resume following the current directory.
Relative paths follow the current directory at the time of the shortcut.
A drive alone uses its remembered directory. A trailing backslash is
optional. The file service resolves the path, including SUBST.
Invalid settings and unavailable destinations never cause a retry in
the current directory. SNAP does not create directories.

For a first test, run SNAP, type `ECHO FIRST` and press RETURN, then
CTRL-S. After the cursor returns, run `ECHO SECOND`. CTRL-1 should
show the screen before SECOND. RUN/STOP should restore both lines.
Commodore-1 removes 1.SNP. Check that CTRL-1 now leaves the screen
alone and that a tap of Commodore alone still completes a filename.
Use unqualified `SNAP /Q` to unload. A drive or path prefix bypasses the listener.

The counter belongs to the installation. It starts at 1, advances only
after successful close, wraps from 9 to 0 and continues at 1. Changing
drives or directories leaves the counter alone. Missing slots are silent.
Other errors show a DOS number until
RUN/STOP. Wait for the cursor to return before the next shortcut.
A foreground program, batch or EDIT session cannot trigger SNAP.

Each SEQ file holds exactly 1,000 printable PETSCII bytes in row order.
There are no separators, header, colors, reverse flags or font data.
The viewer uses the active character set and existing screen colors.
A 1,001-byte read detects both short and oversized input. Control
characters are rejected. The viewer exchanges its buffer with screen
RAM under the KERNAL one row at a time, leaving the original screen
codes in that same buffer for restoration. The prompt sprite stays
hidden for the entire transfer and viewing session.

#### Live GETENV in FILEIO

As of build 26352.3, GETENV ($20) is available during FILEIO using the foreground request
and return codes. The [services bank](src/native.c) checks the request,
name and output buffer against the calling resident's relocated range.
The [callback bridge](src/tsr.c) supplies the shell status at callback
entry for ERRORLEVEL and restores the previous command context on return.
SETENV remains foreground-only. Other events cannot call the DOS API.

Stored settings and memory-only system information variables work even
with live handles. Query DATE, TIME and partition display labels before
opening files or after closing all handles. While either handle is open,
the shared [resolver](src/expand.c) returns DOSBUSY for DATE and TIME
and for CD when a partition probe might be needed. CWD remains available.
A failed query leaves the output buffer and file diagnostics unchanged.

#### KEY and FILEIO additions

During KEY, $C39D (doskeyscan) holds the KERNAL matrix position and
$C39E (doskeyflags) holds Shift, Commodore and CTRL in bits 0, 1 and 2.
Bit 7 (DOSKEYEMPTY) means the input line is empty and no completion
is active. The matrix and modifiers are sampled when the editor reads
the key. SNAP checks them against the queued PETSCII byte, since HOME
and CTRL-S both produce $13 and Commodore-0 also produces ordinary 0.
With a KEY filter installed, tapping Commodore at an empty prompt
starts completion on release so a chord can take precedence.

Set $C39C (doskeyio) to DOSREQUESTIO and return zero to consume the
key and schedule FILEIO. DOS clears this byte before each filter.
Returning a nonzero key never schedules work. The existing pending
bit still coalesces requests. SNAP cancels stale work on PROMPT so
a delayed deletion cannot follow a command into another directory.

FILEIO also admits FDELETE ($4D). Both handles must be closed. The
[mutation bank](src/native-mutate.h) applies the foreground checks,
including exact path, locks, active batch and mounted image protection.
The resident path pointer must lie within its relocated payload.
Other file management and directory operations remain unavailable.

### Phase 11A — Locale and clock queries in FILEIO

Build 26352.5 keeps API 1.0 and adds two existing selectors to the
[FILEIO dispatcher](src/tsr.c). [Bank 33](src/native.c) shares the
validation and result layout with foreground programs. Supply a buffer
inside the relocated resident payload. Invalid ranges return DOSINVALID.
Failures leave the buffer unchanged.

| Selector | SDK call | During FILEIO |
| --- | --- | --- |
| $21 | dosgetcountry | Copies 13 locale bytes even with live streams |
| $22 | dosgetdatetime | Copies one 7-byte binary RTC sample. Returns DOSBUSY with an open reader or writer and $02 when no clock is available |
| $2C | dosgetbootdatetime | Copies the boot sample even with open streams. Returns $02 if unavailable at startup |

A clock can be an IEC device. Request a deferred turn and sample before
opening any files or after closing them. TIMER and PROMPT cannot make
these calls directly. The [resident test](tests/native-rguard.js) uses
a disposable VICE session for missing-clock and simulated leap-day cases.

### Phase 11B — Full-width console viewport

The [console](src/core.c) uses all 40 columns and a contiguous range of
rows. The default is top 0, height 25. For a bottom status bar use 0,24.
For a title and status bar use 1,23. Row numbers are absolute and
zero-based. GETVIEWPORT ($17) returns the active bounds in X and Y.
SETVIEWPORT ($18) accepts the same pair. A zero height, a top above 24
or an end beyond row 24 returns DOSINVALID without changing the viewport.

Changing the bounds keeps an in-range cursor. A cursor above the new
area homes to its top left. A cursor below it moves to column zero on
the last row after a scroll to make room. Use CLS ($16) to start with a
blank viewport. DOS console writes, wrapping, scrolling, prompt input
and pagination follow these bounds. Redirection is independent.
Full-screen EDIT temporarily uses all 25 rows. Direct writes to VIC
screen and color RAM can still draw anywhere. A resident should redraw
its strips on DOSPROMPT after full-screen applications return.

Foreground changes expire on return or EXIT. KEEPVIEWPORT ($34) installs
one persistent owner. Its request is the normal KEEP record including
the interval byte at offset 15 (zero without DOSTIMER), then top and
height at offsets 16 and 17. Ordinary KEEP ($30) is unchanged. The
[resident manager](src/tsr.c) validates both bytes before relocation.
A busy owner returns DOSBUSY without consuming the installer. Bounds
commit only after successful INIT. REMOVETSR, UNLOAD and UNLOAD /A
erase the former owner's strips and restore the default. A reboot or
shell suspension discards ownership with the other residents.

The active and persistent top and bottom rows plus owner ID take five
bytes. Bank 32 handles clearing and scrolling. Full-screen scrolling
keeps the fixed assembly loops. Partial views copy one 40-byte row at
a time, exposing screen RAM under KERNAL only during each character
copy. Color RAM moves with the text. A single-row viewport simply
clears its row on overflow.

Try [VIEW.EXE](sdk/view-install.c) on NATIVE.D64. Its [resident](sdk/view.c)
draws a yellow top rail and a cyan bottom rail. Run CLS and DIR to check
both rails. VIEW TEST exercises temporary one-row and five-row areas
and prints "Viewport OK". Try EDIT and exit without saving. VIEW DROP
or UNLOAD VIEW releases both rows. A second VIEW reports that the
viewport is already owned.

### Phases 11C–11D — CLOCK.EXE

The [installer](apps/clock/install.c) requests top 0 and height 24.
The [resident](apps/clock/resident.c) draws directly on row 25.
SNAP captures all 25 physical rows, including the clock.

```text
CLOCK [/TEXT:n] [/ACCENT:n] [/BLINK:0|1]
CLOCK /Q
CLOCK /QUIT
CLOCK /?
```

`CLOCK /TEXT:1 /ACCENT:7` reproduces [clock4.petmate](assets/clock4.petmate)
with a Dutch locale. Both colors
default to the shell text color and accept 0–15. Blinking is off by
default. With /BLINK:1 the locale time separator alternates between
visible and hidden every second. /BLINK:0 disables blinking. Reinvocation
updates only supplied settings through INVOKE, preserving uptime and
preventing a second installation. /Q and /QUIT remove the instance.

Bare CLOCK is a silent no-op when installed. The first launch reads
COUNTRY and the RTC before claiming the viewport. If the RTC is absent,
CLOCK prints "No clock available" and exits. The installer places both
records and the three settings into the payload before relocation.
It seeds the uptime counters from the difference between the current RTC
and GETBOOTDATETIME. If the boot timestamp is missing or later than the
live clock, the counters start at zero. Only the installer computes this
difference. Reconfiguration and periodic RTC refresh leave the counters intact.

INIT samples KERNAL RDTIM. TIMER runs every 60 jiffies and normally
only updates the blinking separator, if enabled. A minute change or
return to the prompt redraws the row. The display pauses during commands
and catches up using elapsed jiffies, retaining fractional seconds across
callbacks. The calculation handles midnight but cannot count whole days
missed between callbacks. Every five minutes CLOCK requests FILEIO to
refresh COUNTRY and the RTC. A failed read leaves local time running.
Clock corrections never change uptime.

Weekdays use English three-letter abbreviations and Gregorian leap
years. COUNTRY selects field order, separators and 12-hour (a/p) or
24-hour time. Uptime expands leftwards to 999h59m, then wraps to 0h00m.

Run `node apps/clock/build.js` to produce [CLOCK.EXE](apps/clock/clock.exe).
In build 26359.1, CLOCK needs 2,208 bytes for a short launch
or 5,327 for installation, plus the 25-byte user block descriptor.
The 2,111-byte payload has 336 relocation records and occupies 2,147 bytes
including timer state and metadata. MEM /C shows 6,045 bytes free with
CLOCK alone, or 3,431 with SNAP. The movable binaries require build 26355.1 or later.

### Phase 12A - Invocation messages

A resident opts in with DOSINVOKE ($80) in KEEP or KEEPVIEWPORT. After
INIT, DOS stores that subscription in the spent INIT bit. The internal
high bit remains available for deferred FILEIO. There is no new queue,
event buffer or per-instance field. Build 26353.0 uses 22 more bytes of
shell RAM than 26352.6. An unsubscribed shell skips the list walk.

Built-ins win. Before searching disk, DOS compares an unqualified
external command to subscribed executable names, ignoring case and
appending .EXE to extensionless tokens. As with KEY, listeners run in
MEM /C order. This usually puts the newest first, but a reused hole
can change the order. An explicit path, RUN or output redirection
selects normal execution. This preserves foreground redirection semantics.

A = $80, X = runtime ID, Y = zero. The word at $C39C points to an array
of PETSCII string pointers. $C39E is the count, including the typed name
at index zero. C uses dosinvargv and dosinvargc. These borrowed tokens
are read-only and valid only until the callback returns. The tokenizer
has already handled quotes and split switches. No gateway services are
available. Keep existing CALLTSR messages independent of these events.

| Return | Action |
|---|---|
| DOSHANDLED (0) or 1 to 252 | Finish with this ERRORLEVEL. |
| DOSBADARGS ($FD) | Report the shell invalid parameter error. |
| DOSTERMINATE ($FE) | Return to DOS, release this instance and its viewport, set status zero. |
| DOSPASSTHROUGH ($FF) | Try the next listener, then ordinary executable lookup. |

Use `DOSBADARGS` when the command belongs to your resident but its arguments
are invalid. Reserve `DOSPASSTHROUGH` for requests that another listener or
the executable should handle. If every listener declines, DOS must fit at
least the executable's initial allocation before any preloader can run.
An earlier SNAP passed /Q through to its installer. With CLOCK present the
load failed with Out of memory before the installer could print usage.

CLOCK validates all options before changing any setting. /? passes
through to the initial image so the help text stays transient. /Q, /QUIT and setting changes
work without it. SNAP handles /Q and /QUIT directly, including their bare aliases. An explicit path can
still use the previous installer logic, including CLOCK's CALLTSR.

The first CLOCK implementation added 443 bytes. Sharing one keyword
table for all options brought that down to 363 bytes over the original
1,784. SNAP's quit listener adds 88 bytes over a rebuild with the
current SDK. The SDK callback fix accounts for another 16 bytes over
the previously distributed SNAP.

For a hardware check, install SNAP, then CLOCK /TEXT:1 /ACCENT:7.
Change drives and issue CLOCK.EXE /TEXT:15/ACCENT:2, then CLOCK /BLINK:1.
Check MEM /C for unchanged IDs. CLOCK /TEXT:3 /BLINK:2 should report
an error without applying the color. SNAP /QUIT and CLOCK /Q should
release both residents and restore all 25 rows.

### Phases 12B through 12E - Staged loading

[The loader](src/fileutil.c) opens the program once. After validating
the [extension](#staged-executable-extension) and initial capacity it
reads the prefix, clears memory through the initial minimum and temporarily
points the JMP at the selector. The usual $8000 call supplies X/Y as the
exclusive limit. $C39C points to the read-only token vector, with count
at $C39E. Argument zero is the program, including for explicit RUN.

The executable still owns channel 2. Only GETVERSION, GETAPI, GETCMDLINE,
GETARGC, GETARG, GETMEM, CONWRITE and FINDTSR are available. Other
dispatched services return DOSBUSY without touching the file table.
CONWRITE goes directly to the screen, even during redirection. Direct
screen RAM writes are also possible. Leave KERNAL channels and devices
alone. Keep ordinary output for main(). The special EXIT bridge returns
to the loader just like RTS. A must be DOSLOADSHORT (0) or DOSLOADFULL
(1). Any other result rejects the executable.

On a short load, DOS closes the stream without validating any remaining
bytes and sets the in-memory image and minimum words to the initial
values. On a full load it checks the remaining capacity before reading
the tail and verifying EOF. In both cases DOS restores the main JMP,
closes the executable before setting up redirection, initializes the
selected runtime area and re-enters at $8000. Only normal execution
supplies the application exit status. File and allocation errors unwind
without disturbing other owners. An invalid selector cannot leave an
output file through ordinary DOS writes.

The [Oscar64 builder](sdk/oscar64/build.js) accepts a nonempty deferred
Buffer and emits two stack setup stubs. The prefix includes zero padding
through the fixed frames. Both launch modes use the same addresses for
code, initialized data and frames. Selector and main use separate calls
with fresh stack pointers. Prefix bytes are not reread. Use locals during
selection and never rely on changes to globals or heap state. The SDK
does not combine staged builds with --workspace or custom codeStart.
Use dosloaded() before accessing dosdeferred() from main.

In build 26353.1 CLOCK's prefix was 1,616 bytes. The 3,089 deferred bytes include the
resident template and fixups. Help, invalid switches, quitting and calls
to an existing instance via explicit path need only the prefix. INVOKE
still avoids opening the program at all for unqualified settings and
removal. With CLOCK and SNAP installed contiguously, 3,430 bytes of
foreground capacity remain. Help now fits. The full CLOCK image grew
from 4,427 to 4,705 bytes. Installed size is unchanged.

Build 26353.1 moved internal HELP into free space in bank 29 to make
room in the loader bank. The selector reuses the native call frame and
marks the inactive file table until FILE_BEGIN clears it. In that build
shell BSS ended at $7F3D. No new permanent buffer or handle is required.
Preloading can also check runtime prerequisites before loading the body.
Overlay placement belongs to application tooling. CHAIN is deferred.

The [launch measurement](tests/preload-benchmark.js) used PAL VICE,
a true 1541 with IEC traps disabled and cartridge copies of the same
two programs. The prior 4,429-byte CLOCK.EXE was renamed PRIOR.EXE.
Each row is one sample from runcmd to normal program entry, including
the selector when present. No RTC access or display time is included.

| Command | Cartridge | 1541 |
|---|---:|---:|
| PRIOR /? | 0.862 s | 12.434 s |
| CLOCK /? | 0.495 s | 6.496 s |
| CLOCK (full) | 0.921 s | 13.132 s |

For a hardware check, use STAGE, then STAGE ALL. Both print the
selection message. Only the latter loads the final message from the
tail. With STAGE ALL > RESULT the selection message should appear on
screen and TYPE RESULT should show only Full image. Install SNAP and
CLOCK together and try CLOCK /? > MANUAL. TYPE MANUAL should show
the clock help. Avoid RUN CLOCK /? because RUN claims its own help
switch.

### Phase 13 — Movable residents

Build 26355.1 adds KEEPMOVE to API 1.0. KEEP and KEEPVIEWPORT still
install fixed residents. After a release, DOS packs movable blocks
towards $A000 between commands. Each fixed resident, live batch or
CALL frame forms a boundary. Gaps above them can still limit foreground
launches. No callback runs during a move. The instance keeps its ID,
subscriptions, timer state, pending work, viewport and private data.
DOS repairs its entry address without calling INIT again.

KEEPMOVE ($35) takes a 22-byte request in X/Y, low byte first.

| Offset | Meaning |
|---|---|
| 0–15 | KEEP including the timer interval |
| 16–17 | Viewport top and height as for KEEPVIEWPORT, both zero for none |
| 18–19 | Address of a table of 16-bit offsets from the payload start |
| 20 | Number of persistent pointer slots, 0–255. Zero ignores the table |
| 21 | 0 permits fixed installation if the map will not fit, 1 requires movement support or returns DOSFULL |

Slot offsets must be sorted, disjoint, wholly inside the payload and
clear of static fixups. Invalid registrations return DOSINVALID.
Initialize these writable words in INIT or later. When moving a block,
DOS adjusts registered values from the old payload start through the
first address past its end, inclusive. NULL and external addresses such
as screen RAM stay unchanged. Never retain another resident's address,
publish a movable address outside its owner or repurpose static fixups
as mutable data. Use a fixed installation if these rules cannot be met.
See the [SDK example](tests/movable.js).

[Bank 38](src/relocate.c) retains maps in 3,777 bytes at $B13F–$BFFF
under ROM. Each has a four-byte header (size, ID, slot count), two
bytes per pointer slot and a backwards-readable stream of fixups.
Distances of 1–63 bytes use the low six bits, measured initially from
offset -1. Zero extends a distance by 63. $40 marks a high byte followed
by its carry operand. $80 combines a matching adjacent low/high pair.
DOS reads at most 64 bytes at a time through the RAM gate, moves blocks
highest first with memmove and releases maps before reusing IDs.

CLOCK and SNAP allow fixed fallback and need no persistent slots. In
VICE their maps use 174 and 181 bytes respectively. Their user space
allocations are 2,147 and 2,614 bytes. The shell uses 70 additional
resident bytes, leaving 2,731 bytes unused in this build.

For a hardware check, use the matching cartridge and disk. Start with
no residents, run CLOCK, SNAP, CLOCK /Q and MEM. Expect 5,578 free and
5,553 for the largest program. Try saving and viewing a snap, then run
CLOCK again and SNAP /QUIT. The clock should keep ticking and respond
to CLOCK /ACCENT:3. CLOCK /Q should restore 8,192 free and 8,167 for
the largest program.

### Sharing rules for future TSR file services

The callback owns the table exclusively until cleanup finishes.
DOS aborts unfinished writes before returning to the editor. Keep file operations out of
interrupts and ordinary events.

The scheduler can defer starting an operation. It cannot interrupt a
slow IEC call once underway. Prefer explicit requests and small,
infrequent transactions. Avoid polling a file from IDLE or TIMER.

Only consider the following additional machinery if a later release
allows handles to survive between callbacks or overlap foreground I/O.

* Associate each handle with its owner. A foreground cleanup must never
  release another owner's handles. Keep file errors local to the caller.
* Allow shared reads when independent channels and device context permit.
  CREATE, REPLACE and APPEND require exclusive access to the resolved
  destination, even when the file does not exist yet. Keep the reservation
  through publication or rollback. Release it on failed open or cleanup.
* First compatible open wins. On conflict return BUSY immediately. Never
  wait inside a callback or take a channel away from an existing owner.
  Retrying later does not reserve a place in a queue.
* Check the physical device, volume, directory and filename after resolving
  aliases. Apply the same checks to shell writers, redirection, delete and
  rename. Block incompatible media or partition changes while handles are
  live. Direct KERNAL access bypasses these guarantees.

The shell calls a TSR synchronously at a safe point and resumes its own
work only after the callback returns. During the callback the resident
owns its handles and the shell executes requested file services on its
behalf. Do not schedule another callback inside a service. Interrupts may
record more pending work. Keep callbacks bounded to avoid a sluggish
prompt. A later cooperative YIELD would need separate context management
and would leave all existing foreground locks in force.

Test with two simulated owners before allowing overlapping handles. Interleave reads,
try conflicting opens through SUBST, exhaust channels, fail a staged close
and check that the other owner's position, error and handles survive.

### Executing another program

CHAIN could release the current program before starting another
command. Recursive EXEC requires isolation of global parser, path, batch,
scratch and redirection state. Two fixed-base programs cannot coexist.

### External utilities

KEY already runs in bank 5. Its resident gate takes 32 bytes. A TSR
would occupy application space and need editor support to replace or
submit an entire command line. The KEY event currently consumes or
returns a single key. FIND is a simpler candidate for a standalone
utility, but its resident gate is only 20 bytes and the command body
is already in bank 6. Measure dispatch and shared dependencies separately
from ROM savings before moving a command. A utility such as TREE
or XCOPY could exercise the file API. Relocatable EXE files
and expansion memory are possible later extensions.
