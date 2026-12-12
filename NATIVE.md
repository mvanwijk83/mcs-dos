# Native programs in MCS-DOS 2.3

**Development reference · Phase 2 · executable format 1 · API 1.0**

This is the working specification for the 2.3 branch. Update the examples,
service table, limitations and verification notes together when behaviour
changes. The ABI is provisional until release. The last section records
design directions separately from the features a program can use today.

## Running a program

Native MCS-DOS programs are CBM PRG files with a `.COM` suffix. They run
in the shell's user memory and return directly to the prompt or calling
batch file. MCS-DOS stays in memory. An ordinary C64 PRG still uses the
existing session save, launch and return mechanism.

Mount `dev/native.d64` as drive 8 with the development cartridge. Try
these commands individually or run `DEMO.BAT` for a tour.

```bat
8:
HELLO.COM
RUN TAIL.COM "two words" /X
STATUS.COM
ECHO %ERRORLEVEL%
DEMO.BAT
```

| File | What to look for |
|---|---|
| [STATUS.COM](sdk/status.s) | Returns 42 without printing. Check the exit code immediately. |
| [HELLO.COM](sdk/hello.s) | Prints a greeting through standard output. |
| [VERSIONS.COM](sdk/versions.s) | Queries and displays shell 2.3 and API 1.0 independently. |
| [TAIL.COM](sdk/tail.s) | Shows the command tail in brackets, including quotes and interior spaces. |
| [LIMIT.COM](sdk/limit.s) | Checks the entry registers against GETMEM and displays the first byte outside the allocation. |
| [PROBE.COM](sdk/probe.s) | Run `PROBE.COM TEST` to check bounds, unknown calls and zero-page preservation. With no argument it prints usage. |
| [LEAVE.COM](sdk/leave.s) | Calls EXIT inside a subroutine. The caller receives 37. |
| DEMO.BAT | Runs all seven examples, displays exit codes and resumes after EXIT. |

Use the full filename. Both implicit execution and explicit `RUN` work
with a drive prefix or quoted filename. Built-in commands retain precedence.
The existing shell handles expansion, quoting, redirection syntax and the
33-token limit before launch. With explicit RUN, an unquoted `/?` requests
shell help and the C64 `/A address` form is rejected for COM programs.
Ordinary output redirection for native commands is still disabled.

### If a program does not start

| Message | Meaning and remedy |
|---|---|
| File not found | Check the drive, path and complete filename. |
| Invalid COM executable | Check the CBM type, load address, signature, entry, sizes and file length. A short or failed read can also produce this message. |
| Unsupported COM version | Check the format, required API, flags and reserved byte. |
| Out of memory | The contiguous space at $8000 is too small. Inspect MEM /C or try running outside the batch. |

A failed launch sets ERRORLEVEL to 1. A bad COM file never falls through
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
start:  callptr MCS_WRITE, greeting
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
| $0C | $800A | 1 | Flags, currently zero |
| $0D | $800B | 2 | Exact image length including header and excluding CBM prefix |
| $0F | $800D | 2 | Minimum allocation, at least the image length |
| $11 | $800F | 1 | Reserved, zero |
| $12 | $8010 | variable | Code and initialized data |

The only accepted API requirements today are 0.0 (service-free Phase 1
programs such as STATUS) and 1.0. Format, shell and service versions are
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
| $C800–$CFFF | Shell software stack and compiler frames |

The full workspace spans $8000–$9FFF, or 8,192 bytes. On an empty system
the current 25-byte allocation descriptor leaves **8,167 bytes** and an
exclusive limit of $9FE7. These last two values are examples. Always use
the limit supplied at launch. A batch or CALL context lowers it.

Only one foreground application can run. The allocator's first existing
block bounds the available prefix, even if a larger gap exists elsewhere.
The loader never evicts, moves or terminates an earlier allocation to make
room. This also applies to future residents. The 6510 provides no isolation
against an application that disregards its bounds.

KERNAL and I/O are visible with $01=$36 and the cartridge hidden
($DE02=$04). Restore this mapping before calls and return. Do not call DOS
from an interrupt. Restore any changed interrupt vectors, display and
device state, and close only channels you own. The shell maintains open
channels of its own. Avoid CLALL. Applications can use KERNAL services
directly but must respect the shell's memory and channel ownership.

## API 1.0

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
| $06 | GETMEM | — | X/Y = exclusive limit, identical to the entry value |
| $11 | WRITE | X/Y = source | Writes a zero-terminated PETSCII string through shell standard output |

**Errors** — $01 means an invalid pointer, insufficient space before the
limit or a missing terminator. $FF means an unknown service. Both string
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
   alongside the parsed tokens to [bank_runcmd](src/fileutil.c). The
   COM branch runs before conventional PRG validation and session saving.
   The tail comes from the original text so tokenization cannot lose quotes
   or split a URL into switches. The pointer is valid only for this launch.
2. The loader checks the directory type and reads 18 bytes into a local
   header before allocating. It validates the JMP using an offset comparison,
   computes capacity from the first block in the [sorted list](src/memory.c),
   then reserves the entire prefix as MEMORY_NATIVE. It reads only the
   declared body and probes for one excess byte. Both short and long images
   release the reservation. The input channel closes before execution.
3. [native_enter](src/fileutil.c) runs in resident RAM. It hides the
   cartridge, saves flags, records the hardware stack pointer, installs a
   service vector and saves the shell's zero page before calling $8000.
4. The [fixed gateway](src/memory.h) at $09FC is a JMP indirect through
   $C390. Only the public address is stable. EXIT resets the stack pointer
   and joins the RTS cleanup path. Other calls save the application's
   registers and zero page, restore shell zero page and select bank 6.
   The dispatcher runs with RAM at $8000 and cartridge ROM at $A000.
   The bridge hides the cartridge and restores application zero page before
   returning status and results. The original shell snapshot survives
   every call.
5. Cleanup restores shell flags, zero page and the file utility bank.
   The loader frees the block. The ordinary bank gate restores its caller.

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
| $C3A2–$C42F | Application $02–$8F |

The [linker layout](src/memory.h) reserves $0980–$09BF for directory
locks and formatting, $09C0–$09FB for [bank switching](src/banking.c)
and $09FC–$09FF for the public entry. The [build](scripts/build-easyflash.js)
checks the program base, gateway instruction and scratch address. The
linked Phase 2 build leaves 82 bytes below $8000 and 1,206 bytes in bank 6.
Recheck the generated report after every change to resident code.

The filesystem bridge can temporarily hide RAM at $8000 with cartridge
ROM. Any future filesystem service must stage data in visible RAM before
that mapping change. Recheck scratch and zero-page ownership before
enabling redirected output, nested commands or callbacks.

## Building and verifying

Use the [project toolchain](build.md), plus ca65 and ld65 from cc65 for
the examples. Set CC65_HOME to the directory containing bin or put those
tools on PATH. Run the commands from the repository root.

```text
node scripts/build-easyflash.js
node tests/run.js unit image
node tests/native-session.js
node tests/native-examples.js --publish
```

The example test uses [sdk/examples.js](sdk/examples.js) to assemble all
programs, generate the PETSCII batch and create a fresh candidate disk in
`build/native-examples`. It boots a disposable copy of the development
cartridge in VICE and attaches that disk. Only a passing run with
`--publish` replaces `dev/native.d64`. The latter is a local, ignored
development artifact. Run without the flag to test without replacing it.
See the [SDK quick start](sdk/README.md) to assemble a single file.

### Verification record

| Stage | Checks |
|---|---|
| Phase 1 | STATUS returned 42. Loader tests covered disk and cartridge, BSS clearing, invalid files, exact fit, a live batch surviving insufficient memory, and cleanup. |
| Phase 2 | All 77 unit suites and the linked image suite passed. On VICE, VER and VERSIONS reported 2.3. All seven disk programs ran. The quoted tail retained two interior spaces. PROBE returned zero. Nested EXIT returned 37 and DEMO continued. LIMIT showed $9FE7 before the demo, $9F0A inside and $9FE7 afterwards. |

These are emulator results. The in-batch limit changes as the script changes.
Physical hardware and C runtime compatibility remain to be verified.

## Roadmap and open decisions

The following items describe future work. **Only the six services above
are callable today.** Proposed numbers below may change before release.

### Phase 3 — C programs

Start with Oscar64. Provide startup code that uses the actual allocation
limit, initializes the runtime, calls main and returns its status. Derive
the minimum automatically from the linked image, BSS and configured stack
and heap reservations. A linker cannot infer every recursive or dynamic
allocation. Test global initialization, nested calls, locals, strings and
repeated API calls both at the prompt and inside a batch. Consider cc65
and LLVM-MOS wrappers once the calling convention has survived C testing.

### Phase 4 — Shell integration

| Range | Proposed additions |
|---|---|
| $00–$0F | GETARGC ($04), GETARG ($05), ABORTCHECK ($07) |
| $10–$1F | PUTCHAR, WRITEBUF, NEWLINE, direct CONWRITE, GETKEY, READLINE, ISREDIRECTED |
| $20–$2F | GETENV, SETENV, GETCONFIG, GETDRIVE, GETCWD, RESOLVEPATH, GETDATETIME, GETCOUNTRY |
| $30–$3F | Memory and resident program management |
| $40–$4F | File handles, directory search and backend-independent I/O |
| $50–$5F | CHAIN and possibly EXEC |
| $60–$6F | Device and hardware information |
| $70–$7F | Cooperative events |

Keep the KERNAL available for ordinary I/O. DOS services should add shell
semantics such as logical drives, SUBST, current paths and cartridge access.
Copy results to caller-owned buffers rather than exposing internal structures.
Define logical file ownership before supporting concurrent shell and app I/O.

WRITE already calls `outs`. Before allowing `>` and `>>`, update the
[redirection checks](src/edit.c) to distinguish native launches, validate
the executable before opening a destination and prevent self-truncation.
Keep prompts on CON while allowing standard output to use files, printers
or NUL. Test disk errors and output flushing. Direct video and KERNAL I/O
will continue to bypass the shell stream.

For extensionless lookup, evaluate built-ins, exact local name, local COM,
local BAT, cartridge COM and cartridge BAT in that order. Respect explicit
paths. CHAIN could release the current program before starting another
command. Recursive EXEC requires isolation of global parser, path, batch,
scratch and redirection state. Two fixed-base programs cannot coexist.

### Later — Resident extensions and external utilities

A TSR installer would run at $8000 and retain a small position-independent
or relocatable payload high in available memory. Reclaim the installer,
keep the foreground base free and report resident owners in MEM /C. Avoid
reserving a fixed pool. Never unload an existing resident to admit a new
program. Define explicit removal and the policy for full-machine C64
launches before enabling residents.

Start with cooperative prompt, idle, key, command, return and shutdown
events. A clock or keyboard macro is a good test. Restrict callbacks to
safe services until reentrancy, interrupt handling and file ownership are
settled. Background file I/O and recursive shell calls are out of scope.

Keep existing commands internal during platform development. Evaluate
EDIT, CHKDSK, TAPECOPY and other candidates only after measuring resident
RAM savings separately from cartridge ROM savings. A utility such as TREE
or XCOPY could exercise a future file API. Relocatable EXE files, overlays
and expansion memory are possible later extensions.
