# Native application quick start

See the [2.3 programmer’s reference](../PROGRAMMERS.md) for executable layout, API 1.0,
memory ownership and implementation notes. [status.s](status.s) shows a
service-free program. [hello.s](hello.s) uses the [API macros](mcsdos.inc).

Public API names use a `dos` prefix with no underscore. In C use
`doswrite(text)`. In ca65 use `callptr DOSWRITE, text` or load the
service number into A and call `JSR DOSAPI`. The gateway remains $09FC.

Run `HELLO` or `RUN HELLO` to launch HELLO.EXE. The shell checks the exact
local name, then local EXE and BAT files, then cartridge EXE and BAT files.
Use `8:HELLO` to stay on drive 8. See the [lookup rules](../PROGRAMMERS.md#launch-and-return)
for collisions, quoted names and the spelling of argument zero.

## Staged programs

[STAGE.EXE](stage.s) prints "Selecting image" through DOSCONWRITE while
the executable is open. STAGE runs the short image. STAGE ALL loads the
remainder. Try `STAGE ALL > RESULT` followed by `TYPE RESULT`. Only
the second line is redirected. The ca65 macro `staged` takes the normal
entry, selector, initial BSS size and full BSS size. Define prefix_end
and image_end. Both entries must be inside the initial portion.

In Oscar64, pass a nonempty `deferred` Buffer to the JavaScript builder
as in [CLOCK](../apps/clock/build.js). Use the standard stack layout.
Implement `int preload(void)` returning DOSLOADSHORT or DOSLOADFULL.
Use dospreargc and dospreargv only during selection. Index zero is the
program name. Stick to local variables, leave globals untouched and
avoid heap allocation. No C runtime state transfer is promised. The
selector may use GETVERSION, GETAPI, GETCMDLINE, GETARGC, GETARG,
GETMEM, FINDTSR and CONWRITE. Normal writes return DOSBUSY. Do not
change KERNAL channels or access devices directly.

Both paths start main() after closing the program file. Check
`dosloaded()` before using `dosdeferred()`. The builder pads the
initial image through Oscar64's fixed frames and appends the bytes.
The dynamic stack sits above the selected image. No overlay or
replacement of a running program is involved.

## C with Oscar64

Set OSCAR64_HOME to the installation containing bin or put Oscar64 on
PATH. From the project root, build a standalone C example with Node.js.

```text
node sdk/oscar64/build.js sdk/chello.c
```

Store `build/native-c/chello.exe` as a PRG. Running CHELLO.EXE should print
a greeting and set ERRORLEVEL to 23. See [chello.c](chello.c) for a minimal
program, [crc16.c](crc16.c) for command-tail processing and [ctest.c](ctest.c)
for memory and nested API calls. The [C guide](../PROGRAMMERS.md#oscar64-runtime)
explains the automatic header, stack and heap settings.

The optional JavaScript build parameter `codeStart` moves the persistent
code region above $8021. The entry stub remains fixed. Use a separate
linker region for the gap and check its placement before reusing the RAM.
[MARC](../apps/marc/build.js) reuses the command parser's space for a
2 KiB sliding window after the parser returns.

The builder requests API 1.0 for all wrappers. [SYSSTAT](sysstat.c)
shows how to retrieve the logical working
directory, arguments, SET variables and cancellation status. Try
`SYSSTAT.EXE /V "two words" /X` or `SYSSTAT.EXE /E PAGE` with PAGE set.

[ENVTEST](envtest.c) reads system information variables, the country record
and a binary clock snapshot. Try `ENVTEST STATUS.EXE` to exercise the
stream guard. Build it with the optional fixed stack and workspace.

```text
node sdk/oscar64/build.js sdk/envtest.c --workspace --stack 256
```

With this option, `dosgetworkspace()` points beyond the reserved stack.
Check `dosgetworkspacesize()` before writing any bytes. See the
[workspace layout](../PROGRAMMERS.md#oscar64-runtime).

[PATHINFO](pathinfo.c) compares the selected executable and current
directory with the logical and backing paths for an optional argument.
Try `PATHINFO ..\new.txt` or `PATHINFO 8:`. Use DOSPATHSIZE (131)
bytes for absolute paths, including the terminating NUL. Both
`dosresolvepath` and `dostruename` allow in-place conversion without
accessing the drive. The latter expands SUBST.

[OUTTEST](outtest.c) demonstrates coloured console text and redirectable
output. Try `OUTTEST.EXE > REPORT.TXT` followed by `TYPE REPORT.TXT`.
Write 0x0D to $0286 for light green. Use `dosconwrite` for prompts and
`doswrite` for results. DOS restores the launch colour on return or EXIT.

## File services

See the [request layouts](../PROGRAMMERS.md#streams) and [errors](../PROGRAMMERS.md#errors).
Use [INFO](info.c) for metadata, [HASH](hash.c) for a binary reader and
[FILETEST](filetest.c) for a writer. Each call returns a DOS error code.
Check the close result. Only a successful explicit close publishes a writer.

[IOTEST](iotest.c) shows how to rewind a reader with `dosfseek(handle, 0)`
while a writer stays open. Use `unsigned long` for `dosftell` positions.
Run `FILETEST P6DATA` and then `IOTEST P6DATA P6OUT P6D?TA` with fresh
names. Expect one match. A `DosFind` result holds a copied name, type,
flags and block count. Iterate with `dosfindfirst` and `dosfindnext`
until DOSEND, or release the cursor early with `dosfindclose()`.

[XDIR MIX](xdir.c) demonstrates a search and two passes per input
while one writer stays open. Follow the [setup instructions](../NATIVE.md#phase-6c-cross-directory-qualification)
on disposable media. On one device, live directory changes require
unmounted SoftIEC and the same resolved storage root or partition.
Handle DOSBUSY on other switches and on a second reader of the same
1581 file. Close the conflicting handle before retrying.

```c
unsigned char handle, error;
unsigned int done;
error = dosfopen("report.txt", DOSCREATE, DOSSEQ, &handle);
if (error) return error;
error = dosfwrite(handle, "Hello\r", 6, &done);
if (error || done != 6) {
    dosfabort(handle);
    return 1;
}
return dosfclose(handle);
```

## Assembly with ca65

Build the example from the repository root with ca65 and ld65 on PATH.
The first two bytes are the CBM load address. Linking the file at $7FFE
puts the first instruction at $8000. The current allocator uses a 25-byte
descriptor at the top of an otherwise empty 8 KiB workspace.

```text
ca65 sdk/status.s -o build/status.o
ld65 -t none --start-addr 32766 -D __STACKSTART__=40960 -D __STACKSIZE__=25 build/status.o -o build/status.exe
```

Store STATUS.EXE as a PRG. Run these commands on the development cartridge.

```bat
STATUS.EXE
ECHO %ERRORLEVEL%
```

Expect 42. The `native start, 0` macro requests API 1.0.
[ARGPROBE](argprobe.s) shows the request bytes for GETARG and checks
the carry flag before using the result.

## Resident utilities

See [resident programs](../PROGRAMMERS.md#resident-programs) for the resident
ABI, memory limits, events and UNLOAD syntax. Run `node sdk/examples.js`
to build the installer/payload pairs in [tsr-examples.js](tsr-examples.js).

* [VIEW](view-install.c) installs [a pair of rails](view.c). Use
  `DosViewport v; dosgetviewport(&v);` to read the current top and height.
  `dossetviewport(0,24)` leaves the bottom row outside normal console output
  until program exit. `doscls()` clears only the active rows. For a
  persistent reservation fill `DosKeepViewport.keep` as for KEEP, then
  `view.top` and `view.height`. Call `doskeepviewport(&request)` and
  handle DOSBUSY if another resident owns the viewport. The full 18-byte
  structure is required even without a timer.
* [ATSR](atsr.s) is the ca65 payload and [atsr-install.s](atsr-install.s)
  is its ordinary EXE installer. Put persistent data in the emitted image.
* [CTSR](ctsr.c) includes [resident.h](oscar64/resident.h). Implement
  `unsigned char resident(void)`. The SDK startup sets up the private
  software stack on every call. The default stack reservation is 64 bytes.
  Use static data for persistent state. [ctsr-install.c](ctsr-install.c)
  shows the C interface for installation, enumeration, messaging and removal.

From the project root, `require('./sdk/tsr').build(source, 'VENDOR.PRODUCT',
{out, stack:64})` returns the signature, image and fixups for an installer.
Choose a stable qualified identifier. The tool links the payload at multiple
origins, finds low bytes and carry thresholds for high bytes, and compares
the relocated output with independent links. This works for ordinary
absolute addresses and split low/high operands. Avoid addresses transformed
by arithmetic other than a constant offset, layout-dependent assembly,
uninitialized assembly sections, heap calls and zero-page globals.
Test every new runtime or compiler version on the target.

**Movable residents (build 26355.1)**
Use DosKeepMove and doskeepmove for a resident that can move between
commands. Fill k.keep as for KEEP, set k.view.top and k.view.height
to zero for no viewport, and set k.required to 1 to require a map or
0 to allow fixed fallback. With no persistent pointers, set k.pointers
to NULL and k.count to zero. Ordinary static fixups are automatic.

For a pointer that survives callback return, declare a writable global
such as `DOSPERSIST(unsigned char) cursor;` and pass
`pointers: ['cursor']` in the builder options. Both steps are needed.
Embed the returned pointers array as unsigned int offsets in the
installer and supply its address and element count in k.pointers and
k.count. Assign cursor in INIT or later. DOS adjusts values pointing
inside the payload or one past its end. See the [complete C test](../tests/movable.js).

Assembly installers use DOSKEEPMOVE with the same sorted table of word
offsets, e.g. `.word cursor-payload_base`. Do not overlap another slot
or a static fixup. Keep inter-resident references as IDs. Use KEEP or
KEEPVIEWPORT if external code requires a stable address. See the
[request layout](../PROGRAMMERS.md#installation-records).

All events are synchronous. Ordinary callbacks return DOSBUSY on DOS
calls. The deferred file I/O exception is described below. See [events.c](events.c) and [events-install.c](events-install.c)
for PROMPT, TIMER, IDLE and KEY. For DOSTIMER, initialize DosKeep.interval
to 1–255 ticks. Without it, the old 15-byte request remains valid.
Subscribe to DOSINVOKE to receive an unqualified command before disk
lookup. During this callback dosinvargc includes the command name and
dosinvargv points to the borrowed, read-only shell tokens. Do not retain
them. No gateway calls are allowed. Match PETSCII case explicitly.
Return DOSHANDLED, a status from 1 to 252, DOSBADARGS for a syntax error,
DOSTERMINATE to remove yourself after returning, or DOSPASSTHROUGH to
continue lookup. Explicit RUN, paths and redirected output use normal
execution. See [CLOCK](../apps/clock/resident.c) and [SNAP](../apps/snap/resident.c).

**Invalid arguments in DOSINVOKE**

Return `DOSBADARGS` for a malformed request addressed to your resident.
Use `DOSPASSTHROUGH` only when you want lookup to continue. If no other
listener accepts the request, DOS can run out of memory loading the
executable before its argument checks run. Even a preloader needs room
for its initial allocation. Handle essential commands such as /Q directly.

DOSKEY receives its input in doscommand. Return that byte unchanged to
pass it through, a replacement to remap it, or zero to consume it.
For prompt shortcuts, doskeyflags contains the KERNAL modifier bits
(1 Shift, 2 Commodore, 4 CTRL) plus DOSKEYEMPTY on an empty line outside
completion. doskeyscan is the current KERNAL matrix index. Check it
against doscommand before acting. To schedule file access for a consumed
shortcut, set doskeyio to DOSREQUESTIO and return zero. See
[SNAP](../apps/snap/resident.c) for an example.

For a deferred turn, include DOSFILEIO in DosKeep.events and return
DOSREQUESTIO from DOSPROMPT, DOSTIMER or DOSIDLE. Return zero otherwise.
Repeated requests merge. The shell waits for an empty interactive line
and gives keyboard input priority. EVENTS IO and EVENTS CHECK illustrate scheduling without storage.

Include both resident.h and mcsdos.h. Only DOSFILEIO permits dosgetenv,
dosgetcountry, dosgetdatetime, dosgetbootdatetime, dosfopen
(all modes), dosfread, dosfwrite, dosfclose, dosfabort, dosfstat,
dosftell, dosfseek, dosfdelete, dosgetfileerror and dosgeterrortext. Use your own resident storage
for every path, request and result. Copy MESSAGE data before returning.
Keep handles local to this invocation. Explicitly close to publish and
check the return status. DOS closes leaked readers, aborts unfinished
writers and discards diagnostics on return. Seek and tell require a
reader. Close all handles before deleting an exact path. APPEND can copy the entire original file on IEC. A numeric handle can be reused later.
All other gateway calls return DOSBUSY. File operations block input.

dosgetcountry copies the current 13-byte locale even during a file transfer.
Call dosgetdatetime before opening streams or after closing them. An RTC
query may use IEC. DOSBUSY means a stream is active, and 2 means no clock
is available. A failed query leaves the destination unchanged.

dosgetbootdatetime(&dt) copies the seven-byte DosDateTime captured after
CONFIG.SYS and before AUTOEXEC.BAT. It performs no device I/O and works
with live streams. It returns 2 if the boot clock was unavailable and 1
for an invalid destination. GETENV also accepts BOOTDATE and BOOTTIME
for localized display. See the [CLOCK installer](../apps/clock/install.c).

dosgetenv reads the current shell environment on each request. See
[SNAP](../apps/snap/resident.c) for live configuration. ERRORLEVEL is
the shell status at FILEIO entry. With an open stream, DATE, TIME and
CD requiring a partition lookup return DOSBUSY. Use CWD for a path
without device access. Query device-dependent values before opening
streams or after closing them. SETENV remains foreground-only.
User variable names are 1 to 8 bytes long and cannot start with a digit.
For example, `disk2` is valid. For `2disk`, dossetenv returns DOSINVALID
even for deletion and dosgetenv returns 2 (name absent).

When reusing the same buffer for successive gateway results, read it
through a volatile pointer if Oscar64 assumes the old contents survived
the assembly call. In the [resident guard](../tests/resident-read.c),
Oscar64 1.32.273 otherwise treated the first byte returned by GETENV
as the preceding FREAD byte and removed the comparison.

See [RREAD](rread.c) and [RWRITE](rwrite.c) for one-shot requests.
The [RWRITE installer](rwrite-install.c) also retrieves the result
through CHECK. Use a disposable SEQ file for these tests. Use static
storage for address-taken multi-byte variables when Oscar64 aligns a
local differently at odd origins. The SDK checks relocation against
independent links and rejects an inconsistent layout.

See [CLOCK](../apps/clock/resident.c) for a TIMER callback that requests
FILEIO to refresh the RTC. The C startup stub now consumes the callback
result in C and explicitly reloads it into A. This handles both leaf
callbacks and callbacks whose epilogue restores registers. The event byte
doubles as the reply after resident() returns.

The C resident builder defines DOSPAYLOADEND as the first byte after
the linked image and private stack. An installer may append data here
by extending the image supplied to KEEP and including those bytes in
DosKeep.length.

## Example disk

To build all 36 programs and DEMO.BAT, configure Oscar64, cc65 and VICE_HOME
and run `node sdk/examples.js`. This creates `build/native-examples/native.d64`.
With the development cartridge built, `node tests/native-examples.js --publish`
rebuilds the image, tests it in VICE and copies the verified disk to
`dev/native.d64`. Run [NIBBLES.EXE](../apps/nibbles64/README.md) separately
from the batch tour. The ABI remains provisional until release.
