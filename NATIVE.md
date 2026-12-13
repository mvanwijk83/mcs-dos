# Native programs in MCS-DOS 2.3

**Development reference · Phase 4C · executable format 1 · API 1.0**

This is the working specification for the 2.3 branch. Update the examples,
service table, limitations and verification notes together when behaviour
changes. The ABI is provisional until release. The last section records
design directions separately from the features a program can use today.

## Running a program

Native MCS-DOS programs are CBM PRG files with a `.COM` suffix. They run
in the shell's user memory and return directly to the prompt or calling
batch file. MCS-DOS stays in memory. An ordinary C64 PRG still uses the
existing session save, launch and return mechanism.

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
SYSSTAT.COM /E SAMPLE
ARGPROBE.COM TEST
DEMO
NIBBLES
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
| [CHELLO.COM](sdk/chello.c) | Prints a greeting from C and returns 23 from main. |
| [CRC16.COM](sdk/crc16.c) | Computes CRC-16/CCITT-FALSE over the PETSCII tail. Try `CRC16.COM 123456789` for `CRC16=29B1`. |
| [CTEST.COM](sdk/ctest.c) | Exercises the C runtime. Returns zero on success, or 73 via nested EXIT with the lowercase argument `exit`. |
| [SYSSTAT.COM](sdk/sysstat.c) | Shows versions, logical drive, current directory and total allocation. /V lists arguments. /E name reads a SET variable. |
| [ARGPROBE.COM](sdk/argprobe.s) | With TEST, checks exact fit, short buffers, invalid addresses and missing argument handling from ca65. |
| [OUTTEST.COM](sdk/outtest.c) | Demonstrates colour and separate console and standard output. LONG crosses buffer boundaries. EXIT returns 37. |
| DEMO.BAT | Runs twelve examples, displays exit codes and resumes after EXIT. |
| [NIBBLES.COM](apps/nibbles64/README.md) | Single-player QBasic Nibbles adaptation. Use WASD or joystick port 2, Space or fire to start, P to pause and Q to exit. Run separately from DEMO.BAT. |

### Finding programs and batch files

You can omit `.COM` or `.BAT` at the prompt, in a batch file and after
`RUN`. For example, `SYSSTAT /V`, `8:SYSSTAT /V` and `RUN "SYSSTAT" /V`
can all run SYSSTAT.COM. A built-in command always wins at the prompt.
Use `RUN VER` or `VER.COM` to invoke a file that shares the name VER.

For `NAME` on drive 8 the shell tries the following candidates in order.

| Order | Candidate |
|---|---|
| 1 | Exact NAME in the current directory, preserving ordinary C64 program names |
| 2 | NAME.COM in that directory |
| 3 | NAME.BAT in that directory |
| 4 | 0:NAME.COM on the cartridge |
| 5 | 0:NAME.BAT on the cartridge |

An explicit drive or directory, including `8:`, `A:` and `.\`, confines
lookup to the specified location. A dot in the final component selects an
exact filename. For example, `SYSSTAT.COM` never falls back to the
cartridge. Use `0:SYSSTAT` to request the cartridge copy directly. There
is no automatic search of other disk drives or PATH. Cartridge fallback
leaves the caller's current drive and directory in effect.

The first existing name ends the search. A data file can therefore shadow
an application, and a damaged local COM never silently runs a BAT or a
cartridge copy. Directory errors stop lookup. The 16-byte filename limit
leaves up to 12 bytes for a stem when appending a suffix. Longer names
remain available as exact names. Wildcards never receive a suffix.

GETARG(0) reports the invoked spelling, including any drive or path.
GETCMDLINE retains the argument text. The shell adds no suffix to batch
parameter %0 either. CALL keeps its existing batch-only lookup rules.

The existing shell handles expansion, quoting, redirection syntax and the
33-token limit before launch. With explicit RUN, an unquoted `/?` requests
shell help and the C64 `/A address` form is rejected for COM programs.

### Lookup timing

The [lookup benchmark](tests/native-lookup-benchmark.js) measures the
linked shell in PAL VICE with true 1541 emulation and IEC traps disabled.
Build 26347.1 ran the same 21-byte program three times per spelling on
each medium. STATUS.COM was ninth in both ten-entry directories. Each
sample starts at runcmd and ends before openreadtype, excluding typing,
program loading and execution. All 18 launches returned 42.

| Medium and command | Median lookup | Median after directory read | Median excluding directory read |
|---|---:|---:|---:|
| Cartridge, STATUS.COM | 159.32 ms | 2.31 ms | 10.82 ms |
| Cartridge, STATUS | 161.15 ms | 6.14 ms | 12.60 ms |
| 1541, STATUS.COM | 4,228.82 ms | 2.32 ms | 356.46 ms |
| 1541, STATUS | 4,497.82 ms | 5.97 ms | 357.63 ms |

After the directory is available, searching the extra name costs about
3.8 ms on cartridge and 3.7 ms on the 1541. The shorter token saves some
processing earlier in dispatch. Excluding the directory read from each
sample gives a net difference of 1.8 ms and 1.2 ms respectively. The
1541 directory reads themselves varied from 3.87 to 4.14 seconds. Disk
timings depend on drive state and command order. These figures apply to
this directory size and the emulated devices.

From drive 8, REMOTE took 4.65 s to find a cartridge-only REMOTE.COM.
An explicit 0:REMOTE.COM took 160 ms. Use a drive prefix in batch jobs
when the intended location is known.

[findfile](src/filemgmt.c) reuses the directory for subsequent suffixes
on the same device and path. Moving drive identification into the cache
miss path reduced the 1541 interval from the first failed probe to opening
STATUS.COM from about 177 ms to 3.9 ms. [nav_finish](src/navigation.c)
invalidates the cache between commands to allow disk swaps. Streaming
host backends do not populate this cache.

### Redirecting native output

```bat
OUTTEST
OUTTEST > REPORT.TXT
RUN OUTTEST LONG >> REPORT.TXT
TYPE REPORT.TXT
SYSSTAT.COM /V > 0:INFO.TXT
OUTTEST.COM EXIT > NUL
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
valid launch, `STATUS.COM > EMPTY.TXT` has the same file effect as
`REM > EMPTY.TXT`, even though STATUS returns 42. A program that only
writes directly to the screen also produces an empty text file. On the
VICE 1541 a newly closed empty SEQ file contains one CR ($0D).
Only a bare REM followed by the operator requests redirection.
The line `REM a > b` remains an ordinary comment. Never redirect
onto the running program or a live batch source. MCS-DOS checks resolved
device, directory and filename including SUBST mappings.

An application error does not undo a replacement or previously written
chunks. Check ERRORLEVEL after redirection. A delayed write failure turns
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

### Writing a C program with Oscar64

The tested compiler is Oscar64 1.32.273.0. Include
[mcsdos.h](sdk/oscar64/mcsdos.h) and define `int main(void)`. The SDK
supplies the startup and links the wrappers used by your program.

```c
#include <mcsdos.h>

int main(void)
{
    char tail[128];
    if (mcs_getcmdline(tail)) return 1;
    if (mcs_write(tail)) return 1;
    return mcs_write("\n");
}
```

Save this as `repeat.c` and run the following command at the project root.
Oscar64 must be on PATH or installed under OSCAR64_HOME. Node.js and
Oscar64 suffice for the C build.

```text
node sdk/oscar64/build.js repeat.c
```

Store `build/native-c/repeat.com` as a PRG. Run `REPEAT.COM Hello` to print
the tail. The builder accepts one source file and its Oscar64
`#pragma compile` dependencies. Use a basename of 1–12 letters, digits,
hyphens or underscores to leave room for the suffix. The output directory
also contains the binary, map and assembly listing for inspection.

| Wrapper | Return value or effect |
|---|---|
| `mcs_getversion()` | Shell version as a 16-bit word, currently $0203 |
| `mcs_getapi()` | API version as a 16-bit word, currently $0100 |
| `mcs_getargc()` | Argument count including the program name |
| `mcs_getarg(index, buffer, capacity)` | Copy one argument. Supply 128 bytes for any index. |
| `mcs_getenv(name, buffer, capacity)` | Copy a stored environment value. Supply 33 bytes for any value. |
| `mcs_getdrive()` | Numeric logical drive, including a SUBST alias |
| `mcs_getcwd(buffer, capacity)` | Logical path from the root, up to 129 bytes including NUL |
| `mcs_abortcheck()` | Nonzero after RUN/STOP |
| `mcs_getmem()` | 16-bit exclusive limit address, not a byte count |
| `mcs_getcmdline(char *buffer)` | Zero on success, otherwise a DOS error. Supply 128 writable bytes. |
| `mcs_write(const char *text)` | Zero on success, otherwise a DOS error. Output uses the shell's PETSCII text path. |
| `mcs_putchar(unsigned char c)`, `mcs_newline()` | Write one character or end a line. Return status. |
| `mcs_writebuf(const char *text, unsigned int count)` | Output exactly count bytes as text. Returns status. |
| `mcs_conwrite(const char *text)` | Write a terminated string directly to the console. Returns status. |
| `mcs_isredirected()` | 0 for console, 1 for any other destination. |
| `mcs_exit(unsigned char status)` | Ends the application even from a nested function. |

The three string queries return zero on success or an error code. Pass
the actual capacity in bytes, including space for NUL. The compiler's
`-psci` option maps string literals to PETSCII. The wrappers do not redirect
standard C streams. Use `mcs_write` for DOS output. Return from main or use
`mcs_exit`. The stock C64 exit and abort paths assume a different startup.

This example prints each argument on its own line. Starting at 1 skips
the program name. Cancellation returns 3 to the calling batch.

```c
#include <mcsdos.h>

int main(void)
{
    char arg[128];
    unsigned char count = mcs_getargc();
    for (unsigned char i = 1; i < count; ++i) {
        if (mcs_abortcheck()) return 3;
        if (mcs_getarg(i, arg, sizeof(arg))) return 1;
        if (mcs_write(arg) || mcs_write("\n")) return 1;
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
the stack space only. The builder rejects a minimum over 8,167 bytes.

```text
node sdk/oscar64/build.js sdk/chello.c --stack 512 --heap 128 --out build/custom
```

The map's STACK section describes the linker reservation beside the fixed
frames. The actual downward-growing stack starts at the runtime limit.
Neither compiler analysis nor the loader guarantees that recursive calls
fit the reserved stack. Budget for worst-case recursion and test with
less free memory. The hardware return stack on page one is also finite.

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
| $0C | $800A | 1 | Flags, currently zero |
| $0D | $800B | 2 | Exact image length including header and excluding CBM prefix |
| $0F | $800D | 2 | Minimum allocation, at least the image length |
| $11 | $800F | 1 | Reserved, zero |
| $12 | $8010 | variable | Code and initialized data |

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
| $20 | GETENV | X/Y = request | Copy a stored variable by name |
| $23 | GETDRIVE | — | X = logical device number, Y = DOS drive-letter mode flag |
| $24 | GETCWD | X/Y = request | Copy the current logical directory without a drive prefix |

### Console colours and streams

Write the C64 colour number ($00–$0F) directly to $0286. No API call is
needed. The shell saves the current text colour before entry and
restores it on both RTS and EXIT. Colour changes affect subsequent console
characters, including CONWRITE. They never insert bytes into a stream.

```asm
        lda #$0d            ; light green
        sta $0286
        callptr MCS_CONWRITE, heading
        callptr MCS_WRITE, report
```

WRITEBUF checks the four-byte request and the entire source range before
emitting anything. Both must be in application memory. A zero count is
valid with an owned address. Embedded NUL is data. All four standard
output calls use the shell's text rules, including CR/LF conversion.
Use a single CR per line. A full buffer can fail during the call, returning
$03. Further standard writes report the failure. CONWRITE remains available.

Reserve logical files 5, 14 and 15 for the shell. File output uses secondary
address 5, printer output uses 7, and drive command channels use 15.
Keep application data channels distinct on the same device. The cartridge
uses its own driver. Close only your own files, avoid CLALL, and restore
default KERNAL I/O before calling DOS. Closing a 1541 command channel
can close other data files. DOS closes the loader's file 2 before entry.

### String requests

| Offset | Size | Meaning |
|---|---|---|
| 0 | 2 | Destination address, low byte first |
| 2 | 1 | Writable capacity including NUL, 1–255 |
| 3 | 0, 1 or 2 | GETCWD ends before this field. GETARG adds a byte index. GETENV adds a little-endian pointer to a NUL-terminated name. |

On success X/Y returns the string length excluding NUL. The request,
the entire declared destination and any name must fit below the exclusive
limit in application memory. A failed query leaves the destination intact.
GETENV may use the same buffer for name and value.

GETARG uses the shell tokens. Argument zero is the invoked spelling,
including any path and excluding RUN. Quotes are removed, empty quoted
arguments survive and adjacent unquoted switches split. GETENV looks up
case-insensitive SET names of 1–8 characters. Computed substitutions like
%CD% are separate. GETCWD returns a leading backslash and the stored
logical path relative to the SUBST root. The stored spelling can differ
from the uppercase prompt. Partition components keep their
canonical @number form to avoid disk access during a query.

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
   COM branch runs before conventional PRG validation and session saving.
   The [parser](src/edit.c) defers output setup until the loader knows
   which type won. A BAT or conventional PRG refuses redirection even if
   another search candidate would have accepted it.
   The tail comes from the original text so tokenization cannot lose quotes
   or split a URL into switches. The pointer is valid only for this launch.
2. The loader checks the directory type and reads 18 bytes into a local
   header before allocating. It validates the JMP using an offset comparison,
   computes capacity from the first block in the [sorted list](src/memory.c),
   then reserves the entire prefix as MEMORY_NATIVE. It reads only the
   declared body and probes for one excess byte. Both short and long images
   release the reservation. The input channel closes before execution.
   The loader checks active batch images and the executable against the
   pending destination, then calls the same output_open as built-ins.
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
5. Cleanup restores shell flags, zero page and the file utility bank.
   The loader restores text colour, frees the block and calls output_finish
   for redirected streams. IEC writers commit in closed 128-byte chunks.
   The empty-file case is finalised here. The ordinary bank gate restores its caller.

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
| $C3A2–$C42F | Application $02–$8F |

The [linker layout](src/memory.h) reserves $0980–$09BF for directory
locks and formatting, $09C0–$09FB for [bank switching](src/banking.c)
and $09FC–$09FF for the public entry. The [build](scripts/build-easyflash.js)
checks the program base, gateway instruction and scratch address. The
development build 26347.1 leaves 96 bytes below $8000 and 921 bytes in bank 6.
The services bank uses 1,041 bytes and has 7,151 free. Cursor sprite setup
now lives in the editor bank behind a resident gate.
Recheck the generated report after every change to resident code.

The filesystem bridge can temporarily hide RAM at $8000 with cartridge
ROM. Any future filesystem service must stage data in visible RAM before
that mapping change. Recheck scratch and zero-page ownership before
enabling nested commands or callbacks.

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
node tests/native-output.js
node tests/native-errors.js
node tests/native-call.js
node tests/native-session.js
node tests/native-c.js
node tests/native-context.js
node tests/nibbles.js
node tests/nibbles.js --ntsc
node tests/native-examples.js --publish
```

The example test uses [sdk/examples.js](sdk/examples.js) to assemble the
eight assembly examples, compile six C programs, generate the PETSCII
batch and create a fresh candidate disk in
`build/native-examples`. It boots a disposable copy of the development
cartridge in VICE and attaches that disk. Only a passing run with
`--publish` replaces `dev/native.d64`. The latter is a local, ignored
development artifact. Run without the flag to test without replacing it.
See the [SDK quick start](sdk/README.md) to assemble a single file.

### Verification record

| Stage | Checks |
|---|---|
| Phase 4C | VICE covered built-in precedence, exact-name shadows, COM before BAT, local BAT before cartridge COM, both cartridge fallback types, explicit paths, quotes, status propagation, batch replacement and redirection. The 1581 test used a drive letter and a SUBST alias. The disk tour and Nibbles both ran without their suffixes. |
| Phase 4B | VICE verified colour RAM and $0286 after RTS and EXIT, console-only messages, NUL, cartridge files, 364 bytes of exact IEC output across append and flushes, and identical silent output from REM and a COM program. A full D64 exercised failures during WRITE and after return. A 1581 checked SUBST self-redirection and relative output. |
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

The developer also confirmed native launch and gameplay with NIBBLES.COM
on a physical C64 Ultimate running firmware 1.1.0, using the restored
2.3 cartridge. The automated checks above ran in VICE.
The in-batch limit changes as the script changes.
The C runtime tests cover the supported Oscar64 configuration in VICE.
Test a new compiler version against the linked layout and examples before
relying on it.

## Roadmap and open decisions

Keyboard input and line editing remain application responsibilities.

Defer resident extensions and conversion of built-in commands. The table
below also includes longer-term ideas beyond this milestone.

Consider cc65 and LLVM-MOS C wrappers after experience with Oscar64 applications.

| Range | Proposed additions |
|---|---|
| $20–$2F | SETENV, GETCONFIG, RESOLVEPATH, GETDATETIME, GETCOUNTRY |
| $30–$3F | Memory and resident program management |
| $40–$4F | File handles, directory search and backend-independent I/O |
| $50–$5F | CHAIN and possibly EXEC |
| $60–$6F | Device and hardware information |
| $70–$7F | Cooperative events |

Keep the KERNAL available for ordinary I/O. DOS services should add shell
semantics such as logical drives, SUBST, current paths and cartridge access.
Copy results to caller-owned buffers rather than exposing internal structures.

### File access proposal for a later phase

Audit storage routines that reuse command
scratch before calling them from a service with a live native frame.

Start with a utility that reads a named file and sends its result to
standard output, for example a file checksum. Let DOS resolve the path
against the caller's logical drive, current directory and SUBST mappings,
including cartridge files. A resolved string alone cannot provide access
to the cartridge filesystem.

Consider FOPEN, FREAD, FWRITE and FCLOSE with opaque handles,
caller-owned buffers and explicit byte counts. Keep the existing WRITE
string service compatible. Start with one sequential reader alongside
standard output. Add a writer once channel and device conflicts are
handled. Preserve binary data, distinguish EOF from a failed read, report
short writes and final close errors, and release application handles on
both RTS and EXIT. Test with redirected output on the same drive and on
another drive. Reject unsupported combinations before modifying files.

### Executing another program

CHAIN could release the current program before starting another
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
