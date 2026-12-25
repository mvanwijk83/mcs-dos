# MCS-DOS 2.3 native programmer’s reference

**Target** Commodore 64 · **Executable format** MCSD 1 · **DOS API** 1.0

Draft for the MCS-DOS 2.3 Developer’s Guide

A native program is a PRG named `*.EXE`. DOS keeps the shell in memory, loads one foreground program at `$8000` and calls it as a subroutine. The program can use DOS for paths, streams, command arguments and resident services while driving the C64 directly for graphics, sound and input. Returning to DOS takes an `RTS`. A utility can also leave a smaller, separately linked part of itself resident.

| If you want to… | Start here |
|---|---|
| Compile, assemble or package a program | [SDKs and first programs](#sdks-and-first-programs) |
| Understand which file runs and how it terminates | [Launch and return](#launch-and-return) |
| Write a linker, loader or preloader | [Executable format](#executable-format) · [Staged loading](#staged-loading) |
| Budget RAM or use the KERNAL | [Memory and machine state](#memory-and-machine-state) |
| Call DOS from C or machine code | [Calling convention](#calling-convention) · [Execution contexts](#execution-contexts) |
| Read switches, report results or reserve screen rows | [Process services](#process-services) · [Console and redirection](#console-and-redirection) |
| Read configuration, locate files or identify media | [Environment and time](#environment-and-time) · [Paths and drives](#paths-and-drives) |
| Work with files | [Streams](#streams) · [Directories](#directories) · [File changes](#file-changes) · [Errors](#errors) |
| Install a utility or talk to it | [Resident programs](#resident-programs) · [Callbacks](#callbacks) · [Relocation](#relocation) |
| Diagnose problems or prepare a release | [Shell internals](#shell-internals) · [Verification](#verification) |

The tables describe the interface a program may use. Sections marked **Implementation** explain this release’s choices. Keep those addresses, sizes and algorithms out of application code. All offsets are zero-based. A leading `$` denotes hexadecimal. Unless specified, sizes are bytes.

## SDKs and first programs

Run the commands below from the distribution root with a writable `build` directory. Use a Node.js release with `util.parseArgs` for the JavaScript builders. Set `OSCAR64_HOME` to the directory containing Oscar64’s `bin` and `include` directories, or put the compiler on PATH. Put `ca65` and `ld65` from cc65 on PATH for the assembly commands. The resident builder also accepts `CC65_HOME` pointing to the directory containing `bin`.

### Oscar64

Save as `greet.c`. It accepts a single optional name and sends its greeting to standard output. With no argument it uses a default. An oversized argument returns status 2.

```c
#include <mcsdos.h>

int main(void)
{
    char name[64];
    if (dosgetargc() > 2) return 2;
    if (dosgetargc() == 2) {
        if (dosgetarg(1, name, sizeof(name))) return 2;
    } else {
        return doswrite("Hello!\r");
    }
    if (doswrite("Hello, ") || doswrite(name)) return 1;
    return dosnewline();
}
```

```text
node sdk/oscar64/build.js greet.c
```

Copy `build/native-c/greet.exe` as a binary PRG named `GREET.EXE`. The C header [mcsdos.h](sdk/oscar64/mcsdos.h) brings in [mcsdos.c](sdk/oscar64/mcsdos.c) through Oscar64’s `#pragma compile`. The [builder](sdk/oscar64/build.js) selects native code, PETSCII literals and the [DOS startup](sdk/oscar64/startup.c). The startup calls `int main(void)`. The low byte of its return value becomes `ERRORLEVEL`.

### ca65

Save as `showarg.s`. This example builds a four-byte GETARG request and uses the same buffer for output. Notice that the request **contains** the destination address. WRITE takes the address directly.

```asm
        .include "mcsdos.inc"
        native start, 128
start:  callptr DOSGETARG, request
        bcs done                ; A already contains the error
        callptr DOSWRITE, buffer
        bcs done
        lda #DOSNEWLINE
        jsr DOSAPI
done:   rts                     ; A becomes ERRORLEVEL

request:
        .word buffer
        .byte 128, 1            ; capacity including NUL, index
image_end:
buffer = image_end              ; 128 cleared bytes outside file
```

```text
ca65 -I sdk showarg.s -o build/showarg.o
ld65 -t none --start-addr 32766 -D __STACKSTART__=40960 -D __STACKSIZE__=25 build/showarg.o -o build/showarg.exe
```

The link starts at `$7FFE` so the two load-address bytes precede the instruction at `$8000`. The linker definitions exclude the top descriptor on an empty system. [mcsdos.inc](sdk/mcsdos.inc) defines the service numbers, a mixed-case PETSCII character map and the `native`, `staged` and `callptr` macros. Define `image_end` immediately past the last emitted byte. The second `native` argument reserves additional cleared storage without writing padding to disk. Account for all runtime storage, including any software stack.

### On the C64

Put both files in the current directory and try the following.

```bat
GREET "MCS Labs" > GREETING.TXT
TYPE GREETING.TXT
SHOWARG "two words"
SHOWARG
ECHO %ERRORLEVEL%
```

Expect `Hello, MCS Labs`, then `two words`, then status 2 for the missing argument. Preserve the two-byte load address during transfer. An ASCII text transfer can corrupt even a small program.

## Launch and return

Built-ins win at the prompt. Next, an eligible [INVOKE listener](#invocation-by-name) can handle the request without loading a file. For an ordinary unresolved `NAME` on drive 8 DOS searches in this order.

| Order | Candidate |
|---|---|
| 1 | Exact NAME in the current directory, preserving ordinary C64 program names |
| 2 | NAME.EXE in that directory |
| 3 | NAME.BAT in that directory |
| 4 | 0:NAME.EXE on the cartridge |
| 5 | 0:NAME.BAT on the cartridge |

The first existing candidate wins, even if it is unusable. A lookup error stops the search. An explicit drive or directory confines lookup to that location. A dot in the final component selects an exact filename. Thus `RUN VER` bypasses the built-in, `8:VER` confines the search to drive 8 and `VER.EXE` requires that exact local file. Cartridge fallback leaves the caller’s working directory in effect. There is no PATH search. Wildcards receive no suffix. A 16-byte leaf allows 12 bytes before `.EXE`.

Native handling requires `.EXE`. Rename earlier development binaries with a compatible MCSD header and update explicit references in batch files. Other PRGs can take the conventional C64 launch path, which suspends DOS and loses residents. A filename change alone cannot make an arbitrary PRG native.

The shell expands variables and parses quotes, switches and redirection before execution. The input limit is 127 bytes and the shell has 33 token slots. Explicit `RUN` occupies a slot but disappears from the application’s argument vector. Use the implicit form `GREET /?` to pass a help switch. An unquoted `/?` after `RUN` requests shell help. `RUN /A` address overrides do not apply. `CALL` is for batches.

On normal entry DOS calls `$8000` with A = 0 and X/Y = low/high bytes of the exclusive memory limit. Finish with the status in A and a balanced `RTS`, or use EXIT from a deeper call. DOS closes readers, abandons uncommitted writers, finalizes redirection, restores the shell context and releases the foreground allocation. Zero conventionally means success. A nonzero program status takes precedence over delayed output or cleanup errors.

## Executable format

The first two bytes belong to the CBM file. All image sizes start at the following JMP. Words are little-endian. The magic consists of raw numeric bytes even when the assembler remaps text.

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
| $12 | $8010 | variable | Code and initialized data, or the [staged extension](#staged-loading) followed by code and data |

Only API requirements 0.0 (service-free) and 1.0 are accepted in 2.3. Use 1.0 for new programs. The format byte, DOS version and API version are independent. Require an absolute entry inside initialized code, an image longer than its header and a minimum at least as large as the image. An ordinary file must have exactly `image + 2` bytes. The base is fixed. Resident relocation has its own records inside the installer.

For example, a program that only returns 42 can consist of these 21 bytes. The image and minimum are both `$0013` (19 bytes).

```text
00 80  4C 10 80  4D 43 53 44  01 01 00 00  13 00 13 00 00
A9 2A 60
```

### Staged loading

Set flags to `$01` and append three words to the header.

| File | RAM | Field |
|---|---|---|
| $12 | $8010 | Initial image length |
| $14 | $8012 | Initial minimum allocation |
| $16 | $8014 | Selector entry address |

Both lengths include the expanded 22-byte header. Require `22 < initial length < full length`, each minimum ≥ its length, and `initial minimum ≤ full minimum ≤ 8167`. Both entry points must lie in the initial image at or above `$8016`.

1. DOS verifies that the initial minimum fits, opens the program once, loads the prefix, clears through the initial minimum and temporarily targets the selector with the JMP. The file remains open on logical file 2.
2. Inspect the borrowed token vector at `$C39C` (word pointing to string pointers) and `$C39E` (count including the program). Use only the [selector services](#execution-contexts). CONWRITE can display feedback immediately. Leave device channels alone.
3. Return `DOSLOADSHORT` (A = 0) to skip the tail, or `DOSLOADFULL` (A = 1) to check capacity and read to the exact end. Other values reject the program. A short load does not verify the unread bytes.
4. DOS restores the entry JMP and selected size fields, initializes runtime storage, closes the file and sets up redirection. Both paths enter the normal program. Its return value sets the status.

Stage help, usage checks or runtime prerequisites when a larger payload may be unnecessary. A prefix must itself fit before the selector can run. Keep both the selector and the short execution path independent of deferred bytes. Do not rely on selector globals surviving startup.

* **ca65** — Use `staged entry, selector, initial_bss, full_bss` and define `prefix_end` and `image_end`. See [stage.s](sdk/stage.s).
* **Oscar64** — Pass a nonempty `deferred` Node Buffer to the exported build function with the standard stack and default code origin. Implement `int preload(void)`, using `dospreargc` and `dospreargv`. Avoid heap and global state there. In `main` test `dosloaded()` before using `dosdeferred()`. The builder pads through the fixed frames and appends the deferred bytes. See [CLOCK’s builder](apps/clock/build.js).

## Memory and machine state

DOS grants the entire contiguous prefix available at `$8000`. It clears the interval from the chosen image end up to the minimum. Bytes between the minimum and the exclusive limit have unspecified contents. Keep the header intact. Always measure available space at runtime.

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

### Calculate a budget

The arena is 8,192 bytes. Each allocation currently costs 25 bytes in addition to its contents. With no other owners, `limit = $A000 − 25 = $9FE7`. Maximum image plus runtime storage is 8,167 bytes, including the header. The two bytes before the JMP cost disk space only.

* **Minimum** = image + cleared storage + alignment + fixed runtime reservations.
* **Granted** = GETMEM − `$8000`. The last owned address is GETMEM − 1.
* **Extra** = granted − minimum. Decide whether this belongs to your stack or to a separate buffer before using it.

For a 4,000-byte image with 512 bytes of BSS and 256 bytes of stack, the minimum is 4,768. An empty shell leaves 3,399 extra bytes. If another allocation occupies the top 2,000 bytes including its descriptor, the largest foreground program becomes 6,167 bytes and the extra space drops to 1,399.

`MEM` reports total, allocated, free and largest program size. `MEM /C` identifies each area, inclusive end, size including overhead, status (RUN, W or RES) and resident ID where applicable. A batch, saved CALL frame or fixed resident can strand a free gap above it. Only the gap starting at `$8000` can host a foreground program. DOS never evicts an owner to make a launch fit. [Compaction](#relocation) can recover some gaps between commands.

### Oscar64 runtime

The builder links twice to measure and then place fixed frames, including nonrecursive locals. From low to high the layout is header, startup, code and initialized data, BSS and alignment, heap, fixed frames, then software stack. The builder reads the map and supplies the size fields. Leave the compiler’s zero-page settings at their defaults. The separate user zero-page section is unsupported.

| Setting | Effect |
|---|---|
| `--stack N` | Minimum software stack, default 256. Allow for recursion and nested calls. |
| `--heap N` | Heap including allocator overhead, rounded up to eight bytes. Default 256 when malloc/free are linked, otherwise zero. |
| `--workspace` | Fix the stack at the minimum and expose the extra interval as workspace. |
| `--out directory` | Choose output directory. Default `build/native-c`. |

By default Oscar64 starts the software stack at the exclusive limit minus two, in `$23/$24`, and grows down. **The extra bytes are stack space by default.** With `--workspace` the stack starts at `$8000 + minimum − 2`. Then `dosgetworkspace()` points at `$8000 + minimum` and `dosgetworkspacesize()` reports its capacity, possibly zero. All builds have `dosgetimagesize()`, `dosgetminimum()` and `dosgetextrasize()`. The hardware stack is separate and finite in either layout.

```text
node sdk/oscar64/build.js sdk/envtest.c --workspace --stack 256
```

For advanced placement, the JavaScript builder accepts `codeStart` to raise the persistent code origin above `$8021`. The startup stays fixed. Verify the gap in the map before reusing it. [MARC](apps/marc/build.js) reuses parser storage once parsing has finished.

### Machine ownership

Keep KERNAL and I/O visible (`$01 = $36`) and EasyFlash hidden (`$DE02 = $04`) for foreground DOS calls and return. Restore altered display state, vectors, interrupt state, devices and default KERNAL channels. Leave decimal mode clear. Avoid `CLALL`. DOS reserves logical files 2–6 and 14–15 and uses 7 for printer output. Data streams use 3 and 4, redirected files use 5, and directory helpers may use 6. Avoid conflicting secondary addresses too. Closing a drive command channel can disturb other streams.

Direct KERNAL and hardware access is possible. It bypasses DOS stream, viewport and path management. Do not call DOS from interrupts. The machine has no memory isolation. Bounds checks on requests cannot prevent a stray store or stack overflow.

## Calling convention

Load A with the service number and `JSR $09FC` (`DOSAPI`). For a word or pointer use X low, Y high. `callptr DOSWRITE, text` emits the immediate address loads, service load and call. For a pointer stored in RAM load its two bytes yourself.

* **Success** — carry clear, A = 0. Read X/Y only as documented. For version calls X is major and Y minor.
* **Failure** — carry set, A = status. Test carry immediately. Treat unspecified registers and flags as volatile. EXIT and successful installation consume the caller.
* **Records** — packed, little-endian. Byte = 8 bits, word or pointer = 16, double word = 32. Oscar64 uses `unsigned char`, `unsigned int` and `unsigned long` respectively. Use these widths when porting to another compiler.
* **Text** — mixed-case PETSCII, NUL-terminated unless counted. All capacities include NUL. Keep the request and all referenced ranges within the caller’s allocation. DOS checks ranges against allocation bounds, not against C object sizes.
* **C** — the tables give exact declarations. Most wrappers return an error byte, with outputs through pointers. Direct getters, FINDTSR and the void functions have the special results described below. Assembly constants prepend `DOS` to each service name. See [Errors](#errors) before interpreting a numeric code.

### Service index by number

| A (hex) | Reference |
|---|---|
| $00–$07 | [Exit, versions, arguments, memory and cancellation](#process-services) |
| $10–$18 | [Standard output, console and viewport](#console-and-redirection) |
| $20–$22, $2A, $2C | [Variables, country, current and boot time](#environment-and-time) |
| $23–$29, $2B | [Directories, executable path, drive information and free space](#paths-and-drives) |
| $30–$35 | [Installation, discovery, removal and messages](#resident-programs) |
| $40–$45, $48–$49 | [Open, transfer, close, stat, abort and positioning](#streams) |
| $46–$47, $55 | [Error details and descriptions](#errors) |
| $4A–$4C, $54 | [Search and paged listings](#directories) |
| $4D–$53 | [File and directory changes](#file-changes) |

In the tables, X/Y → a list of fields means that X/Y points at the first byte of a packed request. For example, FOPEN takes the address of a four-byte record containing a path pointer, mode and type. FDELETE takes the path address directly. For calls marked “No input”, only the service number is required.

### Execution contexts

| Caller | Available gateway services |
|---|---|
| Normal foreground entry | All 58, subject to resource and argument checks |
| Staged selector | GETVERSION, GETAPI, GETCMDLINE, GETARGC, GETARG, GETMEM, CONWRITE, FINDTSR. Return the decision with RTS. |
| INIT, PROMPT, TIMER, IDLE, KEY, MESSAGE, INVOKE | None. Communicate via callback arguments and return value. |
| FILEIO | GETENV, GETCOUNTRY, GETDATETIME, GETBOOTDATETIME, FOPEN, FREAD, FWRITE, FCLOSE, FSTAT, FABORT, GETFILEERROR, FTELL, FSEEK, FDELETE, GETERRORTEXT |
| Interrupt service routine | No DOS calls |

A restricted call can return DOSBUSY without updating file diagnostics. In a selector EXIT takes the loader return path, so its status would be interpreted as a selection. No callback can exit this way.

### String requests

| Offset | Size | Meaning |
|---|---|---|
| 0 | 2 | Destination address, low byte first |
| 2 | 1 | Writable capacity including NUL, 1–255 |
| 3 | 0, 1 or 2 | GETCWD and GETPROGRAM end before this field. GETARG adds a byte index. GETENV, RESOLVEPATH and TRUENAME add a little-endian pointer to a NUL-terminated string. |

Success returns the length excluding NUL in X/Y. The C wrapper returns status. A failed query leaves the destination intact. GETENV, RESOLVEPATH and TRUENAME support in-place conversion. GETCMDLINE takes a direct destination instead. GETERRORTEXT uses the same first three bytes with a status byte at offset 3.

## Process services

| A | Service and Oscar64 declaration | 6502 input and result |
|---|---|---|
| $00 | **EXIT**<br>`void dosexit(unsigned char status);` | X = status — Does not return. Discards application stack frames. |
| $01 | **GETVERSION**<br>`unsigned int dosgetversion(void);` | No input — X/Y = shell version, currently 2 and 3 |
| $02 | **GETAPI**<br>`unsigned int dosgetapi(void);` | No input — X/Y = API version, currently 1 and 0 |
| $03 | **GETCMDLINE**<br>`unsigned char dosgetcmdline(char *buffer);` | X/Y = destination — Copies the expanded command tail, terminated by zero |
| $04 | **GETARGC**<br>`unsigned char dosgetargc(void);` | No input — X = argument count including the program |
| $05 | **GETARG**<br>`unsigned char dosgetarg(unsigned char index, char *buffer, unsigned char capacity);` | X/Y = request — Copy argument by zero-based index |
| $06 | **GETMEM**<br>`unsigned int dosgetmem(void);` | No input — X/Y = exclusive limit, identical to the entry value |
| $07 | **ABORTCHECK**<br>`unsigned char dosabortcheck(void);` | No input — X = cancellation flag |

The C version results are `(major << 8) | minor`, currently `$0203` and `$0100`. `dosgetmem()` returns an address. `dosgetargc()` returns the count, `dosabortcheck()` the latched flag.

For `RUN 8:TOOL /V "two words"`, GETARGC returns 3. GETARG returns `8:TOOL`, `/V` and `two words` at indices 0, 1 and 2. Quotes disappear, empty quoted arguments survive and adjacent unquoted switches split. GETCMDLINE copies the expanded tail `/V "two words"` with its quoting and internal spacing. Supply **128 bytes** because this call has no capacity field. An empty tail yields a single NUL.

ABORTCHECK removes queued RUN/STOP while preserving other typeahead. Poll between units of work, abort unfinished output and choose an exit status. A batch retains its own stop prompt.

## Console and redirection

| A | Service and Oscar64 declaration | 6502 input and result |
|---|---|---|
| $10 | **PUTCHAR**<br>`unsigned char dosputchar(unsigned char c);` | X = byte — Write one PETSCII character to standard output |
| $11 | **WRITE**<br>`unsigned char doswrite(const char *text);` | X/Y = source — Writes a zero-terminated PETSCII string through shell standard output |
| $12 | **WRITEBUF**<br>`unsigned char doswritebuf(const char *text, unsigned int count);` | X/Y = request — Two little-endian words, source address followed by byte count |
| $13 | **NEWLINE**<br>`unsigned char dosnewline(void);` | No input — End a line on standard output |
| $14 | **CONWRITE**<br>`unsigned char dosconwrite(const char *text);` | X/Y = source — Print a zero-terminated PETSCII string directly on screen |
| $15 | **ISREDIRECTED**<br>`unsigned char dosisredirected(void);` | No input — X = 0 for console, 1 for file, printer or NUL |
| $16 | **CLS**<br>`unsigned char doscls(void);` | No input — Clear the viewport and home the cursor within it. Leaves redirected output alone. |
| $17 | **GETVIEWPORT**<br>`void dosgetviewport(DosViewport *view);` | No input — X = top row, Y = height |
| $18 | **SETVIEWPORT**<br>`unsigned char dossetviewport(unsigned char top, unsigned char height);` | X = top row, Y = height — Set a temporary full-width console viewport |

Use WRITE, WRITEBUF, NEWLINE and PUTCHAR for redirectable text. WRITEBUF takes a pointer at offset 0 and count word at 2. Embedded NUL is data. CR and LF undergo text handling. Use one CR per line. Use FWRITE for binary data. `dosisredirected()` returns a Boolean. CONWRITE is for prompts and diagnostics that must remain visible even with `> NUL`. Set `$0286` to a C64 colour 0–15 for subsequent screen text. DOS restores the original colour on return. No colour byte enters a file.

`>` creates or replaces SEQ output and `>>` appends. `CON`, `NUL` and `PRN` accept `>` only. The destination opens after successful loading and validation. Even a silent program creates a file. Some drives store a CR for an empty SEQ. A nonzero return alone still publishes output. A write failure latches status 3 for subsequent standard writes. A late failure changes an otherwise successful status to 1. Never redirect onto the executable, a live batch, or a file your program opens. A conflicting open can cancel publication.

`DosViewport` consists of `top` and `height`, one byte each. Coordinates are zero-based, full width, with `height ≥ 1` and `top + height ≤ 25`. Default is (0,25). Use `dossetviewport(0,24)` to leave the last row free. Invalid bounds return DOSINVALID. A cursor outside the new area is brought inside, possibly by scrolling. CLS clears only the viewport and homes the cursor. DOS wrapping, paging and prompt editing respect the bounds. Foreground changes expire on return. A resident may own a [persistent viewport](#resident-programs). Full-screen programs can overwrite the strips, so redraw at PROMPT.

## Environment and time

| A | Service and Oscar64 declaration | 6502 input and result |
|---|---|---|
| $20 | **GETENV**<br>`unsigned char dosgetenv(const char *name, char *buffer, unsigned char capacity);` | X/Y = request — Copy a stored or system information variable |
| $21 | **GETCOUNTRY**<br>`unsigned char dosgetcountry(DosCountry *country);` | X/Y = destination — Copy a 13-byte locale record |
| $22 | **GETDATETIME**<br>`unsigned char dosgetdatetime(DosDateTime *dt);` | X/Y = destination — Copy one 7-byte binary clock snapshot |
| $2A | **SETENV**<br>`unsigned char dossetenv(const char *name, const char *value);` | X/Y = request — Set or remove a stored variable |
| $2C | **GETBOOTDATETIME**<br>`unsigned char dosgetbootdatetime(DosDateTime *dt);` | X/Y = destination — Copy the 7-byte boot timestamp |

GETENV takes the bare name, for example `"country"`. It reads the live shell environment on every call, including FILEIO. Names are case-insensitive. System information variables take precedence. There is no recursive expansion.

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

SETENV takes two pointers, name at 0 and value at 2. Supply a non-null empty string to remove a name. Removing a missing name succeeds. Stored names are 1–8 bytes, with no leading digit, surrounding spaces or equals sign. This reserves `%0` through `%9` for positional arguments. Values can contain spaces, equals signs and literal percent references, up to 32 bytes. Quotes and line breaks are invalid. System information names are read-only. DIRCMD must pass shell switch validation.

Entries consume `name length + value length + 2` bytes in the 256-byte environment. Invalid input returns DOSINVALID and lack of room returns DOSFULL. A failed replacement leaves the previous value. Changes are visible to the shell for this session. Text already expanded in a batch block keeps its earlier value.

### Binary records

| Record | Offset | Field |
|---|---:|---|
| DosCountry (13) | 0–6 | `code[7]`, NUL-padded country code |
| | 7 | `order` — 0 MDY, 1 DMY, 2 YMD |
| | 8–11 | `thousands` (0 disables grouping), `decimal`, `datesep`, `timesep` |
| | 12 | `hours` — 0 for 12-hour display, 1 for 24-hour |
| DosDateTime (7) | 0–1 | `year` as a binary word |
| | 2–6 | `month`, `day`, `hour` (0–23), `minute`, `second`, binary bytes |

GETDATETIME samples one local date and time together. Two separate GETENV calls can straddle midnight. GETBOOTDATETIME copies the snapshot taken after CONFIG.SYS and system discovery on a fresh DOS boot. A shell resume retains it. Either binary call returns 2 if its sample is unavailable. Use the calendar difference for DOS uptime, allowing for date rollover and deliberate clock changes. The boot sample requires no new device access.

**Plan probes before opening streams.** GETDATETIME, GETENV for DATE or TIME, and CD when partition display requires a probe can return DOSBUSY while a native stream or redirection is active, including NUL. CWD, GETCOUNTRY, stored variables and boot information remain usable.

## Paths and drives

| A | Service and Oscar64 declaration | 6502 input and result |
|---|---|---|
| $23 | **GETDRIVE**<br>`unsigned char dosgetdrive(void);` | No input — X = logical device number, Y = DOS drive-letter mode flag |
| $24 | **GETCWD**<br>`unsigned char dosgetcwd(char *buffer, unsigned char capacity);` | X/Y = request — Copy the current logical directory without a drive prefix |
| $25 | **GETPROGRAM**<br>`unsigned char dosgetprogram(char *buffer, unsigned char capacity);` | X/Y = request — Copy the logical executable path selected by the loader |
| $26 | **RESOLVEPATH**<br>`unsigned char dosresolvepath(const char *path, char *buffer, unsigned char capacity);` | X/Y = request — Normalize a logical path |
| $27 | **TRUENAME**<br>`unsigned char dostruename(const char *path, char *buffer, unsigned char capacity);` | X/Y = request — Normalize and apply SUBST |
| $28 | **GETDRIVEINFO**<br>`unsigned char dosgetdriveinfo(unsigned char drive, DosDriveInfo *info);` | X/Y = request — Copy a five-byte drive record |
| $29 | **GETDISKFREE**<br>`unsigned char dosgetdiskfree(unsigned char drive, DosDiskFree *space);` | X/Y = request — Copy a seven-byte free-space record |
| $2B | **GETDRIVES**<br>`unsigned char dosgetdrives(unsigned char upper, unsigned long *mask);` | X/Y = request — Copy a four-byte availability bitmap |

### Choose the right name

| Question | Service | Example |
|---|---|---|
| What did the user type? | GETARG(0) | `VIEWER` |
| Where did DOS find it? | GETPROGRAM | `0:\VIEWER.EXE` after cartridge fallback |
| Where is the user working? | GETDRIVE and GETCWD | `8` and `\DOCS` |
| What logical path does this argument denote? | RESOLVEPATH | `9:\NEXT.DAT` |
| Where does SUBST point? | TRUENAME | `8:\GAMES\NEXT.DAT` if 9 maps to `8:\GAMES` |

`dosgetdrive()` returns the logical number. Assembly also receives the drive-letter mode flag in Y. GETCWD has a leading backslash and no drive. Allow 129 bytes. Stored partition components can appear as `@number`. For absolute paths use `DOSPATHSIZE` (131 bytes including NUL). Drive spelling follows MODE DRV. To locate a companion file, replace the leaf returned by GETPROGRAM, preserving the logical directory.

RESOLVEPATH and TRUENAME process strings without disk access. A bare drive uses its remembered directory. A dot means current directory. Parent traversal stops at the logical root before SUBST expansion. A final wildcard survives. Neither service verifies existence or resolves a partition label by probing. Malformed, empty, reserved or overlong input returns DOSBADPATH. A bad buffer returns DOSINVALID. These calls leave file diagnostics alone.

### Presence and capability

For GETDRIVES, GETDRIVEINFO and GETDISKFREE the request is one byte (upper bound or logical drive) followed by a destination pointer at offset 1. Close streams first. Redirection also blocks these probes. A FIND cursor may remain active.

* GETDRIVES returns a 32-bit mask. Bit 0 is cartridge. Bits 8–30 include responding listeners through the upper bound (0 selects 15, otherwise 8–30) plus known SUBST drives even above the bound. Test with `1UL << drive` in Oscar64. Presence alone says nothing about inserted media.
* GETDRIVEINFO and GETDISKFREE accept 0 or 8–30. They inspect the remembered directory without changing the user’s logical working directory. Recheck after a mount or media change. Two aliases on one device can expose different capabilities.

**DosDriveInfo** (5 bytes)

| Offset | Field | Meaning |
|---|---|---|
| 0 | logical | Number supplied by the caller |
| 1 | device | Backing device after SUBST resolution |
| 2 | model | IEC model, zero for cartridge or unidentified hardware |
| 3 | filesystem | Filesystem family at this logical drive's remembered directory |
| 4 | flags | Capabilities and mapping flags, combined with bitwise OR |

Model codes in order from 0 to 10 are unknown, 1541, 1571, 1581, 1541-II, 1570, CMD HD, CMD FD, legacy SoftIEC, SD2IEC and partitioned SoftIEC. Filesystem codes 0–7 are unknown, native, 1541, 1571, 1581, host, cartridge and volume list. The SDK names use `DOSMODEL_` and `DOSFS_`.

| Mask | SDK constant | Meaning |
|---|---|---|
| $01 | DOSVOL_FILES | File operations at this location |
| $02 | DOSVOL_DIRS | Directory or volume navigation |
| $04 | DOSVOL_BLOCKS | Supports a free-block query |
| $08 | DOSVOL_BYTES | Supports an exact free-byte query |
| $10 | DOSVOL_ALIAS | SUBST mapping in use |
| $20 | DOSVOL_IMAGE | DOS-managed SD2IEC image in use |

**DosDiskFree** (7 bytes) has `flags` at 0, `blocks` (word) at 1 and `bytes` (double word) at 3. Check `DOSFREE_BLOCKS` (1) and `DOSFREE_BYTES` (2) independently. Zero flags mean unknown, common on host volumes. A valid zero count means full. Cartridge space is a logical budget, subject to journal and directory limits. Never infer exact capacity from block counts.

## Streams

| A | Service and Oscar64 declaration | 6502 input and result |
|---|---|---|
| $40 | **FOPEN**<br>`unsigned char dosfopen(const char *path, unsigned char mode, unsigned char type, unsigned char *handle);` | X/Y → path pointer at 0, mode at 2, type at 3. Returns handle in X. |
| $41 | **FREAD**<br>`unsigned char dosfread(unsigned char handle, void *data, unsigned int size, unsigned int *done);` | X/Y → handle at 0, buffer pointer at 1, count word at 3. Returns count in X/Y. |
| $42 | **FWRITE**<br>`unsigned char dosfwrite(unsigned char handle, const void *data, unsigned int size, unsigned int *done);` | Same as FREAD. No character conversion. |
| $43 | **FCLOSE**<br>`unsigned char dosfclose(unsigned char handle);` | X = handle. Close reader or commit writer. Check the result for late failures. |
| $44 | **FSTAT**<br>`unsigned char dosfstat(const char *path, DosStat *info);` | X/Y → path pointer at 0 and result pointer at 2. Uses no application handle. |
| $45 | **FABORT**<br>`unsigned char dosfabort(unsigned char handle);` | X = writer. Abandon unpublished output. |
| $48 | **FTELL**<br>`unsigned char dosftell(unsigned char handle, unsigned long *offset);` | X/Y → handle at 0, receives unsigned 32-bit position at 1. |
| $49 | **FSEEK**<br>`unsigned char dosfseek(unsigned char handle, unsigned long offset);` | X/Y → handle at 0, unsigned 32-bit absolute byte offset at 1. |

DOS file calls are synchronous and use logical PETSCII paths with the current directory, mounts, partitions and SUBST in effect. Supply a literal path of at most 130 bytes plus NUL. Leave out command quoting, CBM mode suffixes and environment substitution. The shell does no executable search here. Avoid reserved devices and `=`. Use exact names except in FINDFIRST.

| Mode | Value | Behaviour |
|---|---|---|
| DOSREAD | 0 | Existing binary stream |
| DOSCREATE | 1 | New file only |
| DOSREPLACE | 2 | Create or replace |
| DOSAPPEND | 3 | Create or copy the existing stream and extend it |

`DOSAUTO` (0) preserves an existing type and defaults to SEQ for a new file. Request `DOSSEQ` (16), `DOSPRG` (17) or `DOSUSR` (18) to specify or require a type. PRG transfers include both load-address bytes. REL and directories are metadata only.

### Transfer and ownership

* Treat a handle as an opaque byte. Two streams may coexist, at most one writer. Never keep a closed handle. At most 255 successful public opens are issued per invocation. Close or abort before reusing a slot.
* Two readers have separate positions. A 1581 can refuse a second reader of the same file. A writer excludes other opens of its file. Contention returns DOSBUSY immediately. Changing directory on the same device with live streams requires unmounted SoftIEC on the same resolved volume. Hardware can impose additional limits.
* Read with a nonzero request until success with zero bytes. Process the last short read, including the EOI byte. A failed transfer can still return a partial count. A failed writer cannot commit. A zero-byte transfer needs no data buffer.
* FTELL and FSEEK apply to readers only. Byte zero is the first file byte. The offset is the next byte to read. A seek to EOF succeeds, a seek beyond returns DOSRANGE at EOF. Cartridge positioning is direct. IEC forward seeks consume bytes and a backward seek reopens the file. Close the handle if reopening fails.

### Publish a file safely

Save as `save.c` and run `node sdk/oscar64/build.js save.c`. On writable media with an unused name, `SAVE` creates REPORT.TXT. Run it again to get status 5 without overwriting the first copy.

```c
#include <mcsdos.h>

int main(void)
{
    unsigned char h, rc;
    unsigned int done;
    static const char line[] = "Saved by DOS\r";
    rc = dosfopen("report.txt", DOSCREATE, DOSSEQ, &h);
    if (rc) return rc;
    rc = dosfwrite(h, line, sizeof(line)-1, &done);
    if (rc || done != sizeof(line)-1) {
        dosfabort(h);
        return rc ? rc : DOSWRITEERR;
    }
    return dosfclose(h);
}
```

Only a successful explicit close confirms publication. Check it even after a complete write. FABORT abandons a writer. Capture diagnostics before cleanup if you need the original device error. Returning with a writer open abandons it and changes an otherwise successful return to 1.

**Implementation.** Cartridge writes use the journal. Disk writes use a spare name in the destination directory. APPEND can copy the entire old file. During replacement DOS renames the original to a backup, publishes the staged file and removes the backup. A failure triggers an attempted rollback. A failed rollback can leave both names, reported on CON. A cleanup error can leave the new file and a backup. Inspect the directory before retrying DOSPUBLISH. Budget spare disk space. Power loss, direct device access and media changes defeat these protections.

### File metadata

FSTAT needs no application handle. Its `DosStat` record is 15 bytes.

| Offset | Meaning |
|---|---|
| 0 | CBM type, including DOSREL (19), DOSDIR (20) and DOSCBM (21) |
| 1 | Flags, OR of DOSREADONLY (1), DOSEXACT (2), DOSDATED (4), DOSDIRECTORY (8) |
| 2–3 | Blocks as reported by the directory |
| 4–7 | Exact length if DOSEXACT, including zero |
| 8–14 | Local year word, month, day, hour, minute and second if DOSDATED |

Check flags independently. A zero-byte file can have DOSEXACT. A 1541 typically reports only blocks. The cartridge reports the journal length. SoftIEC can supplement a directory entry with a firmware query. Use blocks when no exact size is supplied. `DosStat` exposes `type`, `flags`, `blocks`, `bytes` and the individual fields of DosDateTime starting at `year`.

## Directories

| A | Service and Oscar64 declaration | 6502 input and result |
|---|---|---|
| $4A | **FINDFIRST**<br>`unsigned char dosfindfirst(const char *pattern, DosFind *entry);` | X/Y → pattern pointer at 0, result pointer at 2. |
| $4B | **FINDNEXT**<br>`unsigned char dosfindnext(DosFind *entry);` | X/Y → 21-byte result. |
| $4C | **FINDCLOSE**<br>`unsigned char dosfindclose(void);` | No arguments. Safe after exhaustion. |
| $54 | **READDIR**<br>`unsigned char dosreaddir(const char *path, unsigned int offset, DosFind *entries, unsigned char capacity, unsigned char flags, unsigned char *count);` | X/Y → directory pointer at 0, offset word at 2, result pointer at 4, capacity byte at 6, flags byte at 7. Returns count in X. |

All results use `DosFind` (21 bytes). Offsets 0–16 hold `name[17]` with NUL, 17 is `type`, 18 is `flags` (DOSREADONLY and DOSDIRECTORY), 19–20 are `blocks`. Join the leaf to the original parent for FSTAT or FOPEN. Filter acceptable types before opening.

**Find by pattern.** FINDFIRST accepts wildcards in the last component and returns the first match. FINDNEXT advances in PETSCII name order, strictly after the last name. One cursor exists independently of both streams. DOS copies the pattern and last name. A second search returns DOSBUSY. DOSEND includes an empty search and releases the cursor. FINDNEXT without a cursor returns DOSBADHANDLE. On early exit or error use FINDCLOSE. It is safe after exhaustion. Repeated host scans can be expensive.

**List a page.** READDIR takes a directory such as `.` or `11:\USB1`, no wildcard, a zero-based 16-bit visible offset and 1–255 result slots. Allocate `21 × capacity` bytes. On success process exactly `count` records, advance by that count and stop on a short page. An exact multiple can require one final empty page. Check for 16-bit overflow. Ignore the results on error.

READDIR preserves filesystem order, duplicate entries and zero-block `DOSDEL` (0). It adds no parent, sorting or image identification. It leaves FIND intact. Both interfaces are live views and hide private staging names and reserved output targets. Restart after changes.

Flags 0 allow independent scans. `DOSPAGEKEEP` (1) allows reuse of a host listing, including logical file 6 and a window of up to 256 records. Use identical path spelling, keep IEC state untouched and make consecutive READDIR calls. A different DOS service or exit releases the retained listing. Ordinary floppy and cartridge pages can use a shared complete-directory cache even with flags zero. GETDRIVES invalidates the directory snapshot. See [dirpage.c](sdk/dirpage.c).

## File changes

| A | Service and Oscar64 declaration | 6502 input and result |
|---|---|---|
| $4D | **FDELETE**<br>`unsigned char dosfdelete(const char *path);` | X/Y → NUL-terminated path |
| $4E | **FRENAME**<br>`unsigned char dosfrename(const char *path, const char *newname);` | X/Y → source pointer at 0, destination pointer at 2 |
| $4F | **MKDIR**<br>`unsigned char dosmkdir(const char *path, unsigned int sectors);` | X/Y → path pointer at 0, sector count word at 2 |
| $50 | **RMDIR**<br>`unsigned char dosrmdir(const char *path);` | X/Y → NUL-terminated path |
| $51 | **FCOPY**<br>`unsigned char dosfcopy(const char *source, const char *destination, unsigned char mode);` | X/Y → source pointer at 0, destination pointer at 2, mode byte at 4 |
| $52 | **FSETATTR**<br>`unsigned char dosfsetattr(const char *path, unsigned char readonly);` | X/Y → path pointer at 0, lock byte at 2 |
| $53 | **FSETTIME**<br>`unsigned char dosfsettime(const char *path, const DosDateTime *time);` | X/Y → path pointer at 0, seven inline date/time bytes at 2 |

Close both public handles first. A FIND cursor can stay open. Supply exact, non-root paths ending in a leaf. These operations do not prompt. Check the returned status before changing your application’s display or state. DOS protects active executables, live batch sources, mounted images, redirected output and their resolved aliases.

| Operation | Rules |
|---|---|
| FDELETE | One unlocked SEQ, PRG or USR. |
| FRENAME | A bare destination stays in the source directory. A qualified destination must resolve to that same physical directory. No overwrite. Directories can be nonempty but cannot contain a protected path, working directory or alias target. On native volumes check both parent and child after an error. |
| MKDIR | Use zero sectors on native and host filesystems. On 1581 use 120–3200 in multiples of 40. Ordinary 1541 and cartridge storage lack directory creation. |
| RMDIR | Empty directories only. Working directories, their ancestors and SUBST targets are protected. |
| FCOPY | DOSCREATE or DOSREPLACE. Uses private handles and staged publication. Preserves file type, requires matching replacement type and leaves locks behind. For cartridge output DOS uses source time if available, otherwise the clock if safe to probe. |
| FSETATTR | Lock with 1 or unlock with 0. Available on cartridge and supported block filesystems. |
| FSETTIME | Cartridge only. Supply a valid local date, years 1900–2155. Assembly embeds the seven bytes directly after the path pointer. |

## Errors

| A | Service and Oscar64 declaration | 6502 input and result |
|---|---|---|
| $46 | **GETFILEERROR**<br>`unsigned char dosgetfileerror(DosError *info);` | X/Y → five-byte error record. |
| $47 | **PRINTFILEERROR**<br>`unsigned char dosprintfileerror(void);` | Display a short description on CON. |
| $55 | **GETERRORTEXT**<br>`unsigned char dosgeterrortext(unsigned char code, char *buffer, unsigned char capacity);` | X/Y → output pointer at 0, capacity at 2, file error code at 3. |

**Interpret the result in the service’s domain.** For example, 2 from GETARG means a missing argument, 2 from GETENV means an absent or invalid name and 2 from a binary clock call means unavailable. A file operation returning 2 rejected a handle. General failures include 1 for invalid bounds or unterminated strings, 3 for standard output failure, 8 for a busy resource or disallowed context, and `$FF` for an unknown service.

**File status codes** (decimal)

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
| 9 | DOSUNSUPPORTED | Operation unsupported by the device or recipient |
| 10 | DOSNODEVICE | Device unavailable |
| 11 | DOSFULL | Disk full |
| 12 | DOSREADERR | Read failed |
| 13 | DOSWRITEERR | Write or close failed |
| 14 | DOSPUBLISH | Publication or cleanup failed |
| 15 | DOSEND | No more matching directory entries |
| 16 | DOSRANGE | Requested reader position exceeds EOF |

`DosError` is five bytes in order — `code`, physical `device`, device `status`, `track`, `sector`. Zero device status means no extra detail. Device status 72 maps to DOSFULL. Other media can report a generic write failure instead. Read the record **before** another file operation replaces it. GETFILEERROR and PRINTFILEERROR preserve it. PRINTFILEERROR writes to CON. GETERRORTEXT converts an explicit code to a terminated PETSCII string without newline or diagnostic side effects. Zero gives an empty string. An unknown code or insufficient destination returns DOSINVALID.

## Resident programs

A terminate-and-stay-resident utility (TSR) has two lifetimes. An ordinary EXE processes the command and installs a payload. DOS keeps the payload, its private storage and a callback entry. The installer disappears. The resident receives short, cooperative callbacks from the shell.

| A | Service and Oscar64 declaration | 6502 input and result |
|---|---|---|
| $30 | **KEEP**<br>`unsigned char doskeep(const DosKeep *request);` | X/Y = installation request — [Install a resident](#resident-programs) and terminate |
| $31 | **FINDTSR**<br>`unsigned char dosfindtsr(unsigned long signature, unsigned char previous);` | X/Y = signature and previous ID — X = instance ID, zero when exhausted |
| $32 | **REMOVETSR**<br>`unsigned char dosremovetsr(unsigned char id);` | X = instance ID, Y = 0 — Force removal |
| $33 | **CALLTSR**<br>`unsigned char doscalltsr(unsigned char id, unsigned char command, void *buffer, unsigned char length, unsigned char *reply);` | X/Y = message request — X = resident reply |
| $34 | **KEEPVIEWPORT**<br>`unsigned char doskeepviewport(const DosKeepViewport *request);` | X/Y = 18-byte installation request — Install a resident with a persistent viewport |
| $35 | **KEEPMOVE**<br>`unsigned char doskeepmove(const DosKeepMove *request);` | X/Y = 22-byte installation request — Install a movable resident with an optional viewport |

### Identity and messages

Keep three identifiers distinct.

| Identifier | Use |
|---|---|
| Executable leaf | Shell INVOKE matching and `UNLOAD name` with optional .EXE. Paths are ignored for unloading. |
| Four-byte signature | Find instances of a product. The SDK uses CRC32 of a stable uppercase ASCII identifier such as `MCSLABS.CLOCK`. Allowed characters are A–Z, digits, dot, underscore and hyphen. Choose a qualified name and version your message protocol. A signature can collide. |
| Runtime ID | Address one installation. IDs are 1–255, survive relocation and can be reused after removal. Rediscover before sending later requests. |

FINDTSR reads a signature at 0 and previous ID at 4. Start with zero, then pass the last result to continue in allocation order. Exhaustion gives DOSMISSING and X = 0. The C wrapper returns the ID or zero. Multiple instances are legal. Enforce single installation in your installer if necessary.

CALLTSR takes ID at 0, command at 1, buffer pointer at 2 and length byte at 4. Zero length needs no buffer. The resident can read or write the caller’s bytes synchronously. Separate the gateway status from the reply byte. A missing ID gives DOSMISSING and a resident without MESSAGE gives DOSUNSUPPORTED. Avoid dispatching a request based on the filename alone.

`MEM /C` lists IDs. `UNLOAD /I:2` targets a specific ID. `UNLOAD /A` removes all. REMOVETSR and UNLOAD force removal without a cleanup callback. DOS releases its resources, including the viewport and map. Never leave custom interrupt hooks, private open channels or published pointers requiring later teardown. Residents survive shell commands, batches and native EXEs. Conventional C64 launches, BASIC, reset and reboot discard them.

### Installation records

| KEEP offset | Bytes | Field |
|---|---:|---|
| 0 | 4 | Product signature |
| 4 | 2 | Writable payload source linked at $8000 |
| 6 | 2 | Complete length including private data and stack |
| 8 | 2 | Callback entry offset inside the payload |
| 10 | 2 | Pointer to fixups, ignored when count is zero |
| 12 | 2 | Number of three-byte fixups |
| 14 | 1 | Event mask, OR of the eight callback events. |
| 15 | 1 | TIMER interval, 1–255 KERNAL ticks. Required only with TIMER. |

`DosKeep` is 16 bytes. Plain KEEP only reads offset 15 for TIMER. Set it to zero otherwise. KEEPVIEWPORT takes `DosKeepViewport` (18 bytes), adding `view.top` at 16 and `view.height` at 17. One persistent owner is allowed. A conflict gives DOSBUSY. The bounds take effect after successful INIT. Removal erases the reserved strips and restores the default viewport.

KEEPMOVE takes `DosKeepMove` (22 bytes).

| Offset | Meaning |
|---|---|
| 0–15 | KEEP including the timer interval |
| 16–17 | Viewport top and height as for KEEPVIEWPORT, both zero for none |
| 18–19 | Address of a table of 16-bit offsets from the payload start |
| 20 | Number of persistent pointer slots, 0–255. Zero ignores the table |
| 21 | 0 permits fixed installation if the map will not fit, 1 requires movement support or returns DOSFULL |

The image, request and tables must be accessible in installer memory. Use disjoint storage for the image and fixup records. The entry is a **payload offset**, not an absolute address. Include all private data, cleared storage and any stack in the payload length. Initialize them in the image or in INIT. Installer BSS will disappear.

DOS validates the request and placement, assigns an ID, patches the source and moves it to the destination. A refusal before consumption returns an error to the installer. Once relocation begins, control cannot return to installer code. A nonzero INIT result rolls back the new resident and becomes ERRORLEVEL. Successful installation terminates the installer directly. Close streams and finish work before calling KEEP.

**Implementation.** A resident occupies payload + 7 metadata bytes + 25 descriptor bytes, plus 4 bytes for TIMER. A 300-byte timer payload therefore consumes 336 bytes. The installer must also fit at launch with the payload and build-time fixups embedded. DOS first looks for a suitable high gap, otherwise converts the top of the foreground allocation. The payload does not need a second complete copy of itself in free memory.

## Callbacks

Subscribe by OR-ing event bits into `events`. Callback entry has A = event, X = runtime ID, Y = key or MESSAGE command (otherwise zero). Return A with RTS. In Oscar64 include [resident.h](sdk/oscar64/resident.h) and implement `unsigned char resident(void)`. Read `dosevent`, `dosid` and `doscommand`. The C runtime initializes the private software stack on each call. Keep lasting state in static storage.

| Bit | SDK constant | When it runs | Return A |
|---|---|---|---|
| $01 | DOSINIT | Once at the final address | Zero accepts installation |
| $02 | DOSPROMPT | Before a new interactive prompt | Zero or DOSREQUESTIO |
| $04 | DOSTIMER | When due on a quiet command-line poll | Zero or DOSREQUESTIO |
| $08 | DOSIDLE | While waiting for input, at most once per six ticks | Zero or DOSREQUESTIO |
| $10 | DOSKEY | Ordinary command-line input before key bindings | Replacement byte or zero to consume |
| $20 | DOSMESSAGE | Synchronous CALLTSR | Reply byte |
| $40 | DOSFILEIO | Deferred turn at an empty interactive prompt | Ignored |
| $80 | DOSINVOKE | Unqualified command matching the resident name | [Invocation reply](#invocation-by-name) |

DOS saves `$02–$8F` and the text colour. Leave the callback banking unchanged. The resident manager is mapped at `$A000`. Keep the hardware stack balanced. Event data at `$C39C–$C39E` is borrowed and reused. Never keep pointers into it, the shell argument list or caller buffers. [Execution contexts](#execution-contexts) lists permitted services.

### Scheduling and keyboard input

TIMER intervals are 1–255 KERNAL ticks, approximately 60 ticks per second. TIMER and IDLE run on quiet input polls. Other commands and foreground applications can delay them. Missed intervals cause one callback, with a new interval from the current sample. Measure elapsed time from the clock rather than counting calls. KERNAL jiffies wrap at 5,184,000. PROMPT runs before a fresh interactive prompt, not every redraw.

KEY filters run before bindings in `MEM /C` order. Returning a byte passes it on, zero consumes it. RETURN, RUN/STOP, synthesized shortcuts, batch text, full-screen editor and application input bypass these filters. For KEY the shared bytes have these meanings.

| Address | C expression | Meaning |
|---|---|---|
| `$C39C` | `doskeyio` | Set to DOSREQUESTIO and return zero to schedule FILEIO. DOS resets this byte before each filter. |
| `$C39D` | `doskeyscan` | Sampled KERNAL matrix position |
| `$C39E` | `doskeyflags` | Shift 1, Commodore 2, CTRL 4, DOSKEYEMPTY 128 for empty line and inactive completion |

Check the queued byte as well as scan and modifiers. CTRL-S and HOME can both yield `$13`. For MESSAGE, the same addresses instead hold the caller’s buffer pointer (`dosmsgptr`) and length (`dosmsglen`). Validate length before using the buffer. A MESSAGE reply of `$40` is just a byte.

### Invocation by name

After checking built-ins, the shell offers an unqualified command to matching INVOKE subscribers in allocation order. Comparison ignores case and supplies .EXE for a bare stem. Explicit paths, RUN and redirection bypass INVOKE. The word at `$C39C` points to a read-only vector of PETSCII string pointers. `$C39E` gives the count including the typed name. C exposes `dosinvargv` and `dosinvargc`.

| Return | Action |
|---|---|
| DOSHANDLED (0) or 1 to 252 | Finish with this ERRORLEVEL. |
| DOSBADARGS ($FD) | Report the shell invalid parameter error. |
| DOSTERMINATE ($FE) | Return to DOS, release this instance and its viewport, set status zero. |
| DOSPASSTHROUGH ($FF) | Try the next listener, then ordinary executable lookup. |

Return DOSBADARGS for a malformed request that belongs to your utility. DOSPASSTHROUGH can lead to another load, which needs enough RAM for at least the initial minimum. Even a help or quit request can therefore fail with an unexpected out-of-memory error. CLOCK handles reconfiguration and termination in place and passes help to its staged executable.

### Deferred file access

1. Subscribe to DOSFILEIO as well as a trigger. Store the intended operation in resident data. Return DOSREQUESTIO from PROMPT, TIMER or IDLE, or use `doskeyio` when consuming a key.
2. DOS merges repeated requests per instance. It waits for an empty prompt, inactive completion, released Commodore key and no pending keyboard input. It selects one pending instance in circular order before polling input again.
3. In FILEIO use only the permitted subset. Resolve live settings with GETENV before opening streams. Keep requests, filenames and buffers inside the relocated payload. FDELETE requires closed streams. Store completion or error information yourself.
4. Commit successful writers explicitly. DOS closes readers and abandons unclosed writers when the callback returns. Handles expire then. Returning DOSREQUESTIO from FILEIO does not reschedule it.

File work blocks the prompt, including seeks, publication and restoration of device state. Keep work short. Pending work may run after a directory change. Capture enough context or cancel stale actions on a new PROMPT, particularly deletions. Unloading cancels pending work.

## Relocation

All resident payloads are linked separately at `$8000` and relocated once at installation, including fixed residents. A movable resident additionally permits later moves between commands. The foreground EXE itself always starts at `$8000`.

### Generating and applying fixups

Use [sdk/tsr.js](sdk/tsr.js) on the host. It links the same source at several origins, compares the emitted bytes, reconstructs carry inputs and checks that applying the inferred records reproduces the other links. Keep payload length, relative layout and instruction choices stable across origins. Avoid origin-dependent alignment, hand-coded absolute internal addresses and transformations the builder cannot infer. Link external addresses such as screen RAM as constants.

Each installation fixup occupies three bytes. The first two form a word. Bits 0–14 identify the byte offset **from the payload start**. Bit 15 selects a high-byte fixup. Offsets after masking must increase strictly and stay within the payload. The third byte is the original low byte of the referenced address for a high fixup, ignored for a low fixup.

Let `delta = installed base − $8000`. Arithmetic on the patched byte wraps modulo 256.

| Kind | Add to the selected byte |
|---|---|
| Low | Low byte of delta |
| High | High byte of (delta + original low byte) |

For example, a payload word at offset `$0020` points at `$80F0`. Its bytes are `F0 80`. Installing at `$9230` adds `$1230`, producing `$9320`. The records are `20 00 00` and `21 80 F0`. The `$F0` tells DOS about the carry into the high byte. This also works for separate `LDA #<label` and `LDY #>label` operands at unrelated offsets. Relative branches within the image require no record.

### Moving a live instance

After releases, DOS packs movable residents toward `$A000` between commands. A fixed resident, batch or CALL frame is a boundary. No callback runs during the move. The runtime ID, event state, pending request, timer, viewport and data survive. DOS repairs the callback entry without calling INIT again.

**Static references** use the original fixups. Never overwrite them with variable pointers or self-modifying operands. **Runtime pointers** that must survive a callback need a registered slot or an offset you resolve afresh. Prefer storing an index when it is sufficient.

* Register a sorted table of nonoverlapping 16-bit offsets to writable pointer words entirely inside the payload. Neither byte may overlap a static fixup. Initialize these slots in INIT or later.
* DOS adjusts a registered value that points inside the old payload or one byte past its end. NULL and external addresses such as screen RAM remain unchanged. Never retain another resident’s address or let callers keep yours.
* Unregistered private pointers go stale after a move. Use fixed KEEP or KEEPVIEWPORT if the payload cannot obey these rules. With KEEPMOVE, `required = 0` allows fixed fallback only for insufficient map space. Invalid registration still fails.

**Implementation.** DOS shares 3,777 bytes under ROM at `$B13F–$BFFF` between variable-length maps. Each costs a four-byte header, two bytes per registered pointer and compressed fixups. Distances 1–63 fit in six bits. A zero extends by 63, `$40` marks a high byte with a carry operand, `$80` combines adjacent matching low and high records. DOS frees the map on removal. This pool is separate from the 8 KiB arena. Applications submit ordinary three-byte records, never compressed maps.

### A movable C counter

Save this payload as `count.c`. It accepts INIT and MESSAGE. It deliberately keeps a pointer between calls to demonstrate registration. A real counter could use the byte directly.

```c
#include <resident.h>

DOSPERSIST(unsigned char) cursor;
static unsigned char data[8];

unsigned char resident(void)
{
    if (dosevent == DOSINIT) {
        cursor = data + 3;
        *cursor = 0;
        return 0;
    }
    if (dosevent == DOSMESSAGE) return ++*cursor;
    return 0;
}
```

Save the following Node script as `makecount.js` at the distribution root. It builds the payload, embeds it and its tables in an ordinary C installer, then builds `build/count/count.exe`. The argument to `pointers` names the exported BSS pointer, not the array it points into. The SDK macro alone does not register a slot.

```js
const fs = require('fs');
const out = 'build/count';
const p = require('./sdk/tsr').build('count.c', 'EXAMPLE.COUNT', {
    out, stack: 64, pointers: ['cursor']
});
const source = [
    '#include <mcsdos.h>',
    'static const unsigned char image[] = {' + p.image.join(',') + '};',
    'static const unsigned char fixes[] = {' + p.fixups.join(',') + '};',
    'static const unsigned int slots[] = {' + p.pointers.join(',') + '};',
    'int main(void) {',
    '    DosKeepMove k;',
    '    unsigned char id, reply, rc;',
    '    k.keep.signature = ' + p.signature + 'UL;',
    '    id = dosfindtsr(k.keep.signature, 0);',
    '    if (id) {',
    '        rc = doscalltsr(id, 0, 0, 0, &reply);',
    '        if (rc) return rc;',
    '        return reply;',
    '    }',
    '    k.keep.image = image;',
    '    k.keep.length = sizeof(image);',
    '    k.keep.entry = 0;',
    '    k.keep.fixups = fixes;',
    '    k.keep.count = sizeof(fixes) / 3;',
    '    k.keep.events = DOSINIT | DOSMESSAGE;',
    '    k.keep.interval = 0;',
    '    k.view.top = k.view.height = 0;',
    '    k.pointers = slots;',
    '    k.count = sizeof(slots) / 2;',
    '    k.required = 1;',
    '    return doskeepmove(&k);',
    '}'
].join('\n');
fs.writeFileSync(out + '/count.c', source);
require('./sdk/oscar64/build')(out + '/count.c', {out});
```

Run `node makecount.js`. On a clean shell install ATSR first, then COUNT. The second COUNT sends a message and returns the counter as a demonstration status. Removing ATSR opens a gap above COUNT. Use `MEM /C` to see the address change (press a key to continue when prompted), then verify the next message.

```bat
ATSR
COUNT
MEM /C
COUNT
ECHO %ERRORLEVEL%
UNLOAD ATSR
MEM /C
COUNT
ECHO %ERRORLEVEL%
UNLOAD COUNT
```

Expect 1 and 2. In production, report the count separately from error status. For a ca65 payload see [atsr.s](sdk/atsr.s) and its [installer](sdk/atsr-install.s). The assembly payload starts with the callback itself, without a PRG prefix or MCSD header. Emit private data and any stack inside the payload. Supply pointer offsets manually for assembly. [tsr-examples.js](sdk/tsr-examples.js) demonstrates generating the include and linking the installer.

## Shell internals

**Implementation.** The stable gateway lets DOS change cartridge banks without exporting internal routine addresses. The entry bridge saves the hardware stack position and the shell’s zero page. A service switches to DOS context and restores the caller’s state on return. EXIT can discard outstanding application frames. A callback runs with a restricted gateway. FILEIO uses separate scratch so the file driver can use its I/O buffer. These mechanisms assume a single active caller.

| Source in the project tree | Responsibility |
|---|---|
| `src/fileutil.c` | Command lookup, validation, staged reads, entry and cleanup |
| `src/native.c`, `src/native-state.h` | Register bridge, request validation, string and storage services |
| `src/expand.c`, `src/boot.c` | Shared variable expansion and startup snapshot |
| `src/native-files.c`, `src/native-mutate.h` | Handles, diagnostics, publication and file changes |
| `src/memory.c`, `src/tsr.c`, `src/relocate.c` | Shared allocation list, event dispatch and compaction |
| `src/core.c`, `src/edit.c` | Console viewport and prompt polling |

The memory map is useful when tracing a program in a monitor. Keep private DOS locations read-only even when debugging. The documented event bytes are the exception during the specified callback.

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
| $C430 onward | Two streams, search cursor, redirection reservation, error and lookup state. A compile-time check in `native-state.h` enforces the $C6C0 boundary. |

## Verification

### Launch diagnostics

| Message | Meaning and remedy |
|---|---|
| File not found | Check the drive, path and complete filename. |
| Invalid EXE executable | Check the CBM type, load address, signature, entry, sizes and file length. A short or failed read can also produce this message. |
| Unsupported EXE version | Check the format, required API, flags and reserved byte. |
| Out of memory | The contiguous space at $8000 is too small. Inspect MEM /C or try running outside the batch. |

Check `ECHO %ERRORLEVEL%` immediately after the command. Even `CLS` can replace the result. Check `ECHO %BUILD%` when switching between a cartridge in flash and one launched from disk. Use GETPROGRAM to rule out an older local copy shadowing a cartridge executable.

### Test a candidate release

1. Transfer the binary as PRG. Check the on-disk prefix, signature, length and minimum. Launch by exact path and by stem, from a prompt and a batch.
2. Exercise an empty argument, quoted spaces and a too-small destination. Check both success and failure status. Compare screen output with `> NUL` and a redirected file.
3. Compare `MEM` and `MEM /C` before and after success, cancellation and failure. Test the smallest permitted stack or workspace with residents present. Check colour, scrolling, cursor and shell input on return.
4. Use disposable files to test empty input, a final short read, an existing destination, abort and late close failure. Try a block-only disk, cartridge and a SUBST path. Never require exact byte counts or timestamps from every drive.
5. For staged programs test both decisions when only the prefix fits. For TSRs exercise duplicate installation, bad INVOKE arguments, removal by ID, pending work and movement after another owner leaves.

### SDK and distribution checklist

Keep the directory relationships below if shipping the builders unchanged. These are source-based SDKs. Developers need their chosen compiler or assembler separately. Building a single EXE requires no cartridge rebuild.

| Component | Files to include |
|---|---|
| ca65 | [mcsdos.inc](sdk/mcsdos.inc), [hello.s](sdk/hello.s), [argprobe.s](sdk/argprobe.s), [stage.s](sdk/stage.s) |
| Oscar64 | Entire `sdk/oscar64/` including both startup sources, headers, wrappers and builder, plus [scripts/toolchain.js](scripts/toolchain.js) |
| Resident tools | [tsr.js](sdk/tsr.js), [tsr-examples.js](sdk/tsr-examples.js), toolchain helper and matching payload/installer pairs in `sdk/` |
| Application examples | [sysstat.c](sdk/sysstat.c), [envtest.c](sdk/envtest.c), [pathinfo.c](sdk/pathinfo.c), [driveinfo.c](sdk/driveinfo.c), [outtest.c](sdk/outtest.c) |
| Storage examples | [info.c](sdk/info.c), [hash.c](sdk/hash.c), [filetest.c](sdk/filetest.c), [iotest.c](sdk/iotest.c), [dirpage.c](sdk/dirpage.c), [optest.c](sdk/optest.c) |
| Resident examples | [events.c](sdk/events.c), [view.c](sdk/view.c), [rread.c](sdk/rread.c), [rwrite.c](sdk/rwrite.c) and corresponding installers |
| Further reading | [SDK quick start](sdk/README.md), CLOCK and MARC sources for the advanced build examples |

Before publishing, build the examples from a clean copy of the proposed distribution. Record the tested host tool versions alongside the SDK. The full project’s development disk builder also depends on application sources and disk tools. It is optional for building individual programs.
