# Tests for the cartridge release

The suites target the current EasyFlash cartridge. They do not need a 1.x
standalone program, distribution disk, npm packages, or an existing VICE session.
Use the toolchain described in [build.md](../build.md).

## Getting started

Configure Node.js, Oscar64 and VICE, then build the cartridge:

```powershell
$env:OSCAR64_HOME = "C:\path\to\oscar64"
$env:VICE_HOME = "C:\path\to\vice"
node scripts/build.js
node tests/run.js unit
node tests/run.js smoke
```

For the [native application examples](../NATIVE.md), set CC65_HOME to the
cc65 installation containing bin or put ca65 and ld65 on PATH. The separate
`node tests/native-examples.js` test assembles and runs the disk in VICE.
Add `--publish` to refresh the local `dev/native.d64` only after a pass.
Run `node tests/native-tsr.js` after building the example disk for the VICE
installation, messaging, memory pressure and UNLOAD checks. The `tsr` unit
suite links the C resident at multiple origins and runs it against the
allocator and callback bridge in the Oscar64 simulator.
Run `node tests/native-snap.js` to exercise the SNAP shortcuts on disposable
VICE media. It injects KERNAL key codes and matrix state at the editor.
Use `--rollover` for twelve saves on cartridge or `--1541` to check the
saved bytes on an emulated floppy with c1541. Use `--path` to test invalid
SNAPPATH syntax and a fixed cartridge destination from drive 8.
Run `node tests/native-events.js` on the same build to verify interactive
events, input filtering and lifecycle transitions. `node tests/tsr-cycles.js`
measures quiet poll and periodic dispatch costs. To compare a previous
build, pass a shared path prefix for its saved .crt and .asm files.
The `native-session` loader regression requires no extra assembler.
Run `node tests/native-lookup.js` with Oscar64 and VICE for extensionless
execution, cartridge fallback, shadowing, arguments and redirection.
After building the example disk, run `node tests/native-launch-benchmark.js`
to time dispatch through native entry in PAL VICE. Use `--1541ii` for
the 1541-II and its own output files. Add `--transfer` to
assemble a bounded KERNAL reader using ca65/ld65 and substitute it for
the MARC body transfer in disposable emulator RAM. The experiment
compares the loaded body against MARC.COM before entering the program.
The runs write `build/native-launch.json` and
`build/native-launch-transfer.json` with cycle counts. See the
[launch timings](../NATIVE.md#launch-timing-on-natived64).

Run `node tests/native-lookup-benchmark.js` with the development CRT and
its matching map to record PAL cycles in `build/native-lookup-benchmark.json`.
It creates disposable ten-entry directories on a true-drive 1541 and the
cartridge. Each command runs three times with the normal cache lifetime.
The `lookup` field runs from runcmd to openreadtype. The `list` field covers
the first directory query, from location_file to the start of channel_close
for a filtered search or the location_list gate for the cartridge.
The `scan` interval covers the remaining time until openreadtype.
The `total` field runs until the next shell input call. Each launch must
return 42. A fallback includes reading the second directory in `scan`.
Run `node tests/native-io.js` for direct cartridge positioning, 1541
rewind with a live writer, search order, staged-file exclusion, readback
and the 254-member boundary. `node tests/native-context.js` also tests
a blocked 1581 directory switch and retry with SUBST.
Run `node tests/native-switch.js` for SoftIEC volume boundaries, mounts
and locks. `node tests/native-cross.js` checks DOSBUSY for a duplicate
1581 reader and switches between two disposable 1581 partitions.
`node tests/native-cross-control.js` substitutes independent cartridge
and 1541 paths, exercises MIX cleanup and checks both outputs byte for
byte outside the emulator.
Run `node tests/marc.js` for the MARC 1541-to-cartridge round trip.
It builds MARC.COM, reads both archive methods back from disk and
independently checks the level 0 headers, type tags, LZS stream, CRC
and payloads. Run `node tests/marc-errors.js` with that executable for
a damaged member, failed extraction cleanup, untagged files, rejected
paths, unsupported methods, truncation and empty wildcard results.
Run `node tests/native-files.js` for binary transfers, metadata, handle
ownership, bounds, staged writes, abandonment and redirection conflicts.
`node tests/native-guards.js` uses a full 1541 image and a locked file.
`node tests/native-recovery.js` injects publication and rollback failures
in the Oscar64 simulator. All three use disposable media or fixtures.
Run `node tests/native-output.js` for colour restoration, console separation,
empty files, append and source protection. `node tests/native-errors.js`
checks final and in-program write failures on a full disposable D64.
Run `node tests/native-call.js` for suspended batch protection through SUBST.
Use `node tests/native-boot.js` to check the development AUTOEXEC and MOUNT help.
Run `node tests/native-c.js` with Oscar64 and VICE to check automatic C
memory sizing, stack and heap overrides, exact-fit execution, rejection
with one byte too little, and recovery under a live batch. The suite also
links each new C wrapper in isolation and runs the minimal GETARG and
GETCWD programs to catch missing code at the end of the image.

Run `node tests/native-context.js` for current directories on an emulated
1581, a SUBST alias in DOS drive mode and RUN/STOP with queued input.
The example disk test checks API 1.0 headers, parsed arguments,
environment queries and invalid request buffers in C and ca65.

The disk test also starts NIBBLES.COM, pauses it and checks the restored
display and memory limit on exit. For game-specific coverage run
`node tests/nibbles.js` or `node tests/nibbles.js --ntsc`. These tests use
the release game binary. VICE breakpoints let the test place the next
digit in front of Sammy, check growth and flood-fill each layout from
the starting position to verify pickup reachability, sample SID registers
and simulate active-low joystick input on CIA1. Screenshots are written to
`build/nibbles64`. Run the disk tests sequentially because they rebuild
and attach the same candidate D64.

The home directories contain `bin`. Executables can alternatively be on `PATH`.
Hardware tests also read VICE's bundled `C64` and `DRIVES` ROM directories. These
are found beside `bin`, or under `VICE_DATA_HOME` for a separate data installation.
`VICE_CHARGEN` can select a character ROM explicitly. Use stock ROMs when running
the standard acceptance suites.

`kernal-models` checks sparse EXOS, JaffyDOS and SpeedDOS reference fingerprints
under ASCII and cartridge PETSCII encoding; provenance is recorded in
`kernal-fingerprints.json`. `ultimate-models` also models MEGA65 VIC-IV and C65
VIC-III register aliasing and restoration. `mega65-report` and `c65-report`
substitute the hardware result in disposable cartridges to check actual boot
and shell output; they do not emulate those machines. The `image` suite checks
the compiled probe's bus access order.

The image suite also executes the linked Kawari probe against absent, locked,
bad-signature and active/inactive register models. It checks repeated activation,
bounded firmware/variant reads and restoration of port flags, address, extension
visibility and interrupt state. `ultimate-models` checks the Kawari report and
exclusion on C128, C65 and MEGA65. These models do not replace Kawari hardware tests.

`sd2iec-models` checks provisional SD2IEC/uIEC identification using X? under
ASCII and PETSCII encoding, before ROM-emulation probes, and raw-operation
rejection. `dir-filter` checks SD2IEC sizes without block/free-space fields.
These fixtures do not constitute SD2IEC hardware validation.
`softiec-target` tests the original UCI Target IDENTIFY command, busy-interface
ownership, timeout cleanup and rejection of unavailable/malformed replies.
`softiec-modes` checks legacy syntax replies and both partition-capable G-P
layouts, cached capability detection, malformed replies, and mapping an IEC
partition directory to its native UCI path in ASCII and PETSCII builds.
`softiec-storage` checks automatic root discovery, existing mappings and names,
free partition numbers, repeat scans, newly attached media, collision aliases,
UCI failures, cancellation and temporary-memory cleanup in both encodings.
`fat-listing` also checks that `/C` and `/D` retain native enumeration order,
reuse a single STAT reply for size and timestamp, include directory dates, and
handle invalid/missing dates without reusing the preceding entry's timestamp.
The checks cover redirected batches and sorted overflow in both encodings.
`host-protocol` parses wire-format FAT and partition listings, tests uncached
lookups/completion, SD2IEC/modern SoftIEC partition selection and legacy SoftIEC colon paths,
and checks that CD cannot mount a file implicitly. `host-directories` generates
1,001 files without a directory array and exercises sorting, exact/estimated/
saturated sizes, recursive paths and recursive removal including hidden files.
The image checks also execute the linked SoftIEC IDENTIFY helper against
destructive response/status FIFOs. This catches optimized-away MMIO reads that
the C callback fixture cannot reproduce, for ASCII and binary success replies.
`channel-buffer` checks temporary read-ahead, including partial/exact EOF,
reopening, close, errors and independent directory/lookup channels. Its
1,001 one-byte requests require eight underlying 128-byte reads.
`softiec-rename` exercises the pre-3.15 DOS-target workaround for directory
REN/MOVE: native long names and PETSCII escapes, ambiguous IEC aliases, errors,
timeouts, and restoring the DOS path (including a renamed ancestor).
The same fixture checks binary-zero UCI success replies and partition-relative image mounts, including native long
filenames, and restoration of the independent DOS-target directory.
The [FSTAT fixture](native-stat.h) runs the production lookup and metadata
code against those UCI replies. It checks legacy and partitioned paths,
the IEC fast path, missing and malformed metadata, zero and 32-bit sizes,
ambiguous aliases, keyboard ownership and native workspace preservation.
The CMD protocol stand-in cannot emulate this UCI operation and skips SoftIEC directory
renaming; its SD2IEC mode still exercises the ordinary IEC rename path.

`cmd-storage` checks SoftIEC identification through a verified UCI bus ID,
its IO1/IO2 mappings, and rejection of raw geometry operations. `sysinfo-pal`
checks MODE DRV letters and numbers, plus LABEL /I rejection with a simulated
SoftIEC identification and a substituted target
handshake. A stock emulated 1541 is not a SoftIEC filesystem backend.
`ultimate-models` includes modern SoftIEC and out-of-range drive-model reports,
so SYSINFO cannot index beyond its drive-name table.

`dos-partitions` exercises the shared CMD DOS partition lookup and selection
used by CMD HD, CMD FD, SD2IEC and modern SoftIEC: numeric aliases, excluded
system/reserved partitions, exact versus folded names, duplicate names,
malformed aliases, read failures, invalid partition types, and optional current
partition verification. `cmd-part-directory` checks the shared binary directory
reader's partition numbers, names, two-byte end marker and truncated records.
CMD FD coverage is protocol-level; these tests do not emulate its hardware.

No build is needed for `unit`; most tests compile temporary C fixtures from
production function bodies and execute them in Oscar64's 6502 simulator. `image`
needs a build but no emulator. The other groups need the tools indicated below.

`batch-language` executes the production interpreter and expansion code in both
ordinary and PETSCII compiler modes. It covers parameters, global variables,
frozen block expansion, comparisons, labels, sequential loops, nested-loop
rejection, directory-cache replacement, clock snapshots, CHOICE statuses and
case sensitivity, quiet file-existence probes (including large streamed directories),
and expanded-statement boundaries. The shell
suite `batch-session` checks the corresponding ROM-bank and interactive paths
in VICE; `implicit-batch` and `batch-interrupt-session` cover loading and RUN/STOP.

`banking` compiles the production mapping helpers and representative resident
gates with nested services. It checks argument forwarding, byte/word/pointer
returns, restoration of cartridge and cartridge-disabled mappings, interrupt
state, and CPU stack balance across repeated calls.

`linked-checks` checks the linked-listing scanner with unsafe hidden-RAM reads
and bounded/unbounded zero-page register-copy loops. The build and `banked-image`
also run these checks against the actual shell and filesystem listings. The
scanner cannot establish the safety of indirect pointers or runtime indexes;
real-cartridge scenarios remain necessary.

The image checks also execute the linked byte/block flash bridge with ROML and
ROMH bank models, checking exact data, cache boundaries, EasyAPI preservation,
bank restoration and stack balance. `journal-crc` tests the production CRC loops
with runtime seeds and unaligned spans. `subst-restore` rejects malformed saved
aliases; `basic-session` checks the same rejection through CRC-valid snapshots
and verifies that startup clears the rejected state.

For cartridge read timings, preserve a baseline build directory before rebuilding,
then run against the same filesystem fixture:

```powershell
node tests/cartridge-benchmark.js --artifact=build/baseline --fixture=build/baseline/MCS-DOS.crt --output=build/before.json
node tests/cartridge-benchmark.js --fixture=build/baseline/MCS-DOS.crt --output=build/after.json
```

The benchmark uses disposable cartridges with bundled files and a deterministic
64,000-byte file. It records three full-verification mounts, sequential read
cycles and fixture hashes, and checks the returned bytes. Compare matching
fixture hashes; these timings exclude console output and physical IEC traffic.

`switched-copy` checks arena staging, smaller free gaps, scratch fallback,
allocation refusal and source/write/status/STOP failure cleanup. The
`copy-buffer-session` scenario fills the arena with a live batch, overwrites a
file in a 1581 partition through the scratch fallback, checks the batch's bytes
and verifies the destination with an independent sector decoder. The image
suite executes the linked color scroll with nonuniform rows and boundary guards.

Console and cross-directory copy timings can be compared against a preserved
build directory (containing `MCS-DOS.crt`, `shell.map` and `layout.json`):

```powershell
node tests/maintenance-benchmark.js --artifact=build/baseline --output=build/before.json
node tests/maintenance-benchmark.js --compare=build/before.json --output=build/after.json
```

These are PAL CPU-cycle measurements inside the actual TYPE and COPY handlers,
excluding prompt/keyboard idle time. Both runs use identical 4 KB text and 24 KB
binary fixtures. The comparison requires byte-exact screen/color/cursor results;
each run also decodes the copied file from its disposable 1581 image. These
drive timings depend on VICE's emulated stock drive, not Ultimate/SD2IEC hardware.

`decimal-format` compares the production formatter against host-generated
uint32 results for boundaries and randomized values, with comma/dot/disabled
grouping. It also exhausts the 0–9,999 word-arithmetic domain against the
independent unsigned formatter used by `print`.

For P5 profiling, preserve `MCS-DOS.crt`, `shell.map` and `shell.asm` in a baseline
directory before rebuilding:

```powershell
node tests/dir-gates-benchmark.js --artifact=build/baseline --output=build/p5-before.json
node tests/dir-gates-benchmark.js --compare=build/p5-before.json --output=build/p5-after.json
```

This uses identical read-only 1581 fixtures for full DIR and DIR-to-NUL timings.
It separately invokes the actual banked host-row renderer for 64 already-fetched
RAM records at 512-byte, 1 MiB and 1 GiB sizes; that phase includes live screen
output but excludes host/IEC enumeration and sorting. `--render-only` skips the
1581 phase. Screen/color snapshots must match the baseline exactly.
The final isolated decimal gate/body probes verify their strings and mask IRQs
and VIC display/sprite DMA for comparable helper cycle counts. The owned VICE
session is discarded afterward; these probes do not resume the shell.

`overwrite-recovery` injects transfer/publication failures into disk staging,
including failed rollback, locked destinations and preservation of both recovery
files. `maintenance-session` exercises real 1581 subpartition VOL/DIR, disk
replacement, a same-label/same-ID physical disk swap between CALLs, and nested
batch/redirection paths. It fills the free parts of both stacks and requires at
least 48 untouched bytes on each after the workload. This measures that workload,
not every possible device or nesting path. `batch-loading` separately checks that
idle disk sources reload while active recursive images and cartridge caches can
still be shared.

`batch-loading` checks the configured batch-size boundary, terminator storage,
oversized-file rejection, adjacent RAM, read/open failures, source references
and transactional batch replacement. `batch-chains` checks direct transfers,
parameters, self-chaining and older CALL continuations in both character modes.
`implicit-batch` and `batch-call-session` exercise chaining through the actual
dispatcher and ROM banks, including failed transfers and allocation cleanup.
`batch-interrupt` checks RUN/STOP tracking and Y/N confirmation;
`batch-interrupt-session` exercises PAUSE and BEEP interruption in VICE.
`label-id` checks LABEL /I parsing, prompts, validation, current/explicit drives,
volume-name isolation and all three 1581 ID copies.
`label-id-session` verifies argument and prompted IDs on 1541 and 1581 images,
preserved volume names, command help and removal of DISKID in VICE.
`charset-patches` verifies the exact underscore bitmap and checksum in every
shipped CPI; `fonts-pal` compares their complete loaded fonts in VICE.
`startup-settings` checks the 256-byte environment capacity and
refusal to grow a full environment by one byte. It also checks immediate color
and prompt changes, invalid values, and settings independent of environment
capacity. `device-settings` exercises CHCP, PROMPT and MODE through the real
parser and bank gates in VICE, including exact device status reports, drive-qualified
and quoted CPI paths, defaults, invalid parameters, and ordinary SET variables.

## Selecting coverage

`datetime` checks Gregorian calendar boundaries, locale input/output, malformed
and duplicate country records, century interpretation and per-device staged RTC
initialization in the 6502 simulator. `datetime-session` checks the linked
cartridge's locale switching, external COUNTRY.SYS paths and error fallbacks,
no-clock behavior and DIR /D option precedence in VICE. Physical clock reads and
writes still require hardware checks; stock VICE drive fixtures have no such RTC.

`cartridge-timestamps` checks the production mailbox adapters with controlled
clock replies, including unavailable clocks and copied timestamps or their
absence. The datetime fixture checks the copy-time fallback and suppression
while IEC output is active. `cartridge-sizes-session` checks a 1541 copy of FILEMAN against the journal, both DIR size layouts, same-block sorting, filtered totals and free bytes. `cartridge-timestamps-session` verifies bundled dates, undated imports without a clock,
DIR /D and /C, metadata edits, compaction and reboot in VICE.

The standalone disk-wide 1581 CHKDSK experiment uses full D81 fixtures and
normal-speed VICE timing (PAL, true drive emulation, warp off):

```powershell
node tests/chkdsk-benchmark.js --realistic --repeat
node tests/chkdsk-benchmark.js --dense-four
node tests/chkdsk-benchmark.js --image=build/user-d81test.d81
```

Both generated profiles have 22 partitions and at most four directory levels.
`--realistic` scatters 184 text files across every directory; `--dense-four`
instead fills the same hierarchy with 2,748 one-sector files. Each fixture has
zero free blocks and an independent physical-sector audit. Use a disposable
copy with `--image`; the benchmark verifies its hash remains unchanged. Timing
JSON, monitor logs, images and the measured cartridges are saved under `build`.

```powershell
node tests/run.js --list
node tests/run.js shell --list
node tests/run.js shell storage session hardware
node tests/run.js input-history journal
node tests/run.js all
```

Select one or more group names or individual suite names. Repeated and overlapping
selections run once. With no selection the runner uses `unit`. `--list` shows the
selected suite names and entry points without running them; `--help` prints usage.

| Group | Coverage | Tools beyond Node.js |
| --- | --- | --- |
| `unit` | Parsing, formatting, limits, directory ordering, search, editor lines, startup settings, CRC | Oscar64 |
| `image` | Linked banks, RAM accounting, journal format and bundled resource bytes | None; built cartridge required |
| `shell` | Commands, input/history, completion, public startup sample, editor, wildcard copy, disk FIND, help and cartridge workflow | VICE |
| `storage` | Journal recovery/compaction, large program loading and binary redirection | VICE |
| `session` | BASIC handoff, shell restoration, program return and save faults | VICE |
| `hardware` | Formatting/screen support, stock ROM probes, machine/drive reports, startup display and fonts | Oscar64 and VICE |
| `drives` | D64/D71/D81 copies, large directories, REL records, formatting and incompatible media | VICE |
| `cmd` | ROM-backed CMD HD detection, partitions, files, REL records, raw copies, formatting and native-format refusal | VICE and privately supplied CMD ROM/utilities |
| `tape` | Real KERNAL pulse decoding, PRG/SEQ transfer, search, cancellation and failed-transfer cleanup | VICE |
| `smoke` | Image, command, BASIC session and PAL machine checks | VICE |
| `all` | Standard suites, including drives and tape; excludes optional `cmd` | Oscar64 and VICE |

Drive formatting/copying and tape pulse decoding can take several minutes per
suite. Use named suites or feature groups while developing; run `all` for complete
release coverage. The runner does not silently skip slow tests or retry failures.

The optional `node tests/run.js cmd` suite needs a CMD HD boot ROM and the CMD
HD Utilities D64 containing `CREATE SYS`. Set `CMD_HD_ROM` and `CMD_HD_UTILITIES`,
or place them at `assets/cmd_hd_bootrom_v2.80.bin` and `assets/hd-utilities.d64`.
The ROM may be 16 KiB or a 32 KiB dump containing two identical copies. The suite
installs DOS using the utility, then builds disposable partition fixtures using
the [VICE DHD format](https://vice-emu.sourceforge.io/vice_17.html#DHD).
It compares disk bytes after copying and verifies that formatting leaves other
partitions intact. ROMs and initialized DOS images remain in ignored directories.
CMD FD protocol handling is covered by unit fixtures; this suite emulates an HD.
Neither coverage substitutes for testing on physical CMD hardware.

## Fixtures, diagnostics and contributing

Tests start and close their own VICE processes in console mode, with sound disabled.
No interactive emulator window is needed; screen memory and monitor-driven
screenshots remain available. They use local
monitor connections and generated disks, tapes and writable cartridge copies
under `build/`. The distribution `build/easyflash/MCS-DOS.crt` is never modified.
Run one test runner at a time: some scenarios deliberately reuse scratch paths.
Logs, screen snapshots and generated C fixtures remain under `build/` for diagnosis.
An unsuccessful suite produces a nonzero exit status; invalid selections and
missing prerequisites produce status 2.

`suites.js` is the executable manifest. Files in `scenarios/` are callbacks supplied
with an owned cartridge session, rather than standalone commands. `shell.js` owns
the common interactive disk/cartridge session. `simulator.js`, `source.js`,
`vice-harness.js`, `monitor.js` and the image readers provide shared test support.

The cartridge scenario session exposes these operations:

| Operation/value | Meaning |
| --- | --- |
| `command(text)` | Send a VICE monitor command, such as attaching a disk or reading a register |
| `memory(first, last)` | Read the inclusive address range into a byte array |
| `screen()` | Decode the C64 screen into readable text |
| `keys(text, wait)` | Inject VICE key-buffer text, including escaped control keys |
| `enter(text)` | Submit a shell command and wait for its prompt |
| `check(text, expected)` | Clear the screen, run a command, and assert its expected message |
| `root`, `disk`, `crt` | Absolute workspace and owned scratch-image paths |
| `defaultFont(patch)` | Compare the complete character set and VIC mapping, optionally with a CPI patch |

Keep behavior assertions independent: check actual file bytes, record types,
ordering, state restoration and failure recovery. `output.js` reads message text
from the public headers so editorial changes do not invalidate an otherwise
correct test. Exact bytes remain intentional for on-disk formats, PETSCII fixtures,
hardware signatures and serialized sessions. The session format's fixed size is
a compatibility contract, not the shell's current executable size.

When adding a regression, prefer the relevant scenario or unit fixture and add a
named manifest entry only when it needs a separate boot or distinct environment.
Emulation does not replace testing flash writes, reset and image saving on hardware.

JavaScript formatting is configured in `.clang-format` within this directory;
it uses four spaces and a 100-column limit. Embedded C fixtures follow the root
K&R configuration, with explanatory comments around mocks and boundary cases.
Formatting is optional for running tests.

`cmd-sysinfo` repeats SYSINFO twenty times with only a CMD HD at device 8,
then checks CHKDSK model names for all three emulation formats.

`cmd-overview` checks virtual-root listings, partition-name navigation,
numeric aliases and preservation of the selected location.

## Directory integration

`node tests/run.js directories` exercises stock 1581 ROM and CMD HD DOS
against disposable images, including nested paths, fixed-size allocation,
buffered copying, virtual-root protection, recursive removal, redirection,
and saved-location recovery. It requires the same private CMD ROM and
utilities as the optional `cmd` group. `node tests/directories.js --native`
runs the CMD portion without the slower 1581 partition-format setup.

`dos-directories` checks DOS-style dot entries and totals, recursive file
paths, compact CD/CHDIR syntax, CD /D, and uppercase $P versus drive-only $I.

The `partition-channels` probe documents the 1581 WRITE FILE OPEN restriction.
The production transfer closes readers and writers between buffered chunks.

`format-disk` formats a disposable 1581 from a nested directory, checks that
all partitions disappear and the full capacity returns, and verifies label/ID
switches, cancellation, blank media, preservation of another selected drive,
and CMD HD rejection without image changes. CMD FD format extensions are
covered by the `format-label` fixture and a linked-cartridge command-byte
probe in `format-disk`; these do not constitute FD hardware validation.

`disk-tree` checks root labels/IDs below 1581 partitions, all CMD directory
header types, native MD/RD/REN (including R-H), and CMD DISKINIT rejection.
It deliberately reserves orphan sectors in three nested D81 allocation maps
and every supported CMD partition, then checks that CHKDSK /V repairs all of
them while preserving files and the original working directory. The CMD
fixture includes native, 1541, 1571 and 1581 partitions, nested 1581 storage,
and partition 13. System and non-CBM regions are not validated.

`dos-fileops` checks MOVE directory renames on 1581 and CMD native storage,
including native directory headers, preserved contents and conflict rejection.
It also verifies implicit COPY destinations for single files and wildcards,
both within one drive and from another drive, using independent byte decoding.
It also checks rejected COPY/MOVE paths on 1581 and every supported CMD
partition type, requiring one `Path not found` message and byte-identical disk
images. `host-session` applies the same checks to the SoftIEC and SD2IEC protocol
stand-ins, including absent partitions, nested directories and trailing slashes.
Use `node tests/host-session.js --path-failures` (optionally with `--sd2iec`)
for just those host regressions, or `node tests/dos-fileops.js --path-failures`
for the 1581/CMD cases. Physical hardware verification is still needed.

`overwrite-refusal` runs cartridge and disk COPY/MOVE through the linked bank
gates, checking that No and RUN/STOP preserve both files, `/-P` overrides
COPYCMD, and Yes permits replacement.

`dir-layout-session` verifies full-width screen rows and redirected listings,
CMD root partition types, and aligned file/free byte counts on 1581 and 1541
media. The `dir-layout` unit fixture also checks the exact sample layout,
maximum allocation counts, separator settings and four-digit entry counts.

`host-session` substitutes the model detector and translates the legacy
SoftIEC absolute-root spelling in a disposable cartridge, then runs the linked
host backend against CMD DOS's compatible directory/file
commands. It checks copying, renaming, removal, redirection and root protection
with independent image decoding. It is a protocol stand-in, not an emulator of
SD2IEC or legacy SoftIEC firmware; their actual behavior still needs hardware
verification. Sorted or redirected host listings may reopen and rescan a
directory rather than retain cached entries across mutations/context changes.
Run `node tests/host-session.js --sd2iec` to exercise the SD2IEC partition path;
that stand-in translates SD2IEC's hidden-entry filter for CMD DOS. Both modes
also copy through cartridge storage and restore the remembered directory after
an external CD in BASIC.
Use `--listing` for a focused check of buffered ordinary/sorted listings,
redirection and directory lookup.

`mount-lifecycle` exercises media ownership, replacement cancellation and
rollback, image-root navigation, protected source files and session recovery
against the production command handlers. `softiec-rename` also checks legacy
UCI mount/unmount packets, powered drive selection and actual FAT-name lookup.
The same fixture checks original FILE_STAT packets and exact 32-bit sizes,
including recovery when metadata is unavailable. `host-directories` checks
truncated D64 aliases, large DNP sizes and incomplete directory totals with +.
`mount-session` runs the linked cartridge against a disposable CMD-HD image,
translating SD2IEC image entry/exit to real CMD emulation partitions. It checks
DIR image types, CHKDSK, replacement and BASIC return. This is a protocol
stand-in; SD2IEC and Ultimate mounting still require hardware verification.
Mount descriptors are included in version 4 of the shell session record.
`session-encoding` checks every mount-state byte with nonzero test data using
the optimized production encoder and decoder, including the font boundary.

`ultimate-listing` exercises the Ultimate-only temporary DIR buffers with
1,001 generated entries, overflow passes, every sort mode, duplicate aliases,
redirection cursor ownership, selective metadata and cancellation/error cleanup.
`softiec-rename` also checks that batch metadata resolves the parent once,
scans aliases together, stats only capped sizes and restores the DOS path.
`image-names` checks real ASCII FAT names and PETSCII shell extensions with
both compiler character maps, including the truncated DUAL SID TEST.D6 alias.
Native DIR tests retain the header and allocation footer, suppress per-file
data, wrap 80/255-byte names, preserve logical lines on redirection and restore
the DOS path after cancellation. Native MOUNT tests select both disk sides
behind one IEC alias, preserve the exact source on restoration/rollback, and
round-trip the existing mount-record storage with session format version 5.
`native-options` checks full-name patterns, lowercase output, type filters,
every sort direction, recursive paths and cleanup, including 300-entry listings
and size sorting beyond the 256-entry metadata cache. Plain `/N` and `/N /L`
retain the streaming fast path. `dir-filter` checks that unsupported drives
ignore `/N`, including `DIRCMD=/N` combined with explicit switches.
`fat-listing` checks the native Ultimate backend in ASCII and PETSCII builds,
including globally sorted packed batches, duplicate aliases, maximum-length
names and metadata replies, filters, redirection ownership and cancellation.
`output-flush` checks that committing redirected output preserves a formatted
line still being emitted from the shared formatting buffer.
`node tests/host-session.js --listing --overflow` checks the linked cartridge
with 91 real files, confirming that sorted output continues past the buffer.
`node tests/host-session.js --listing --native` checks native-mode bank dispatch,
long-name command parsing and BASIC mount-state restoration in the actual CRT.
Its Ultimate drive/mount boundaries are stubbed; protocol fixtures cover the
native directory enumeration and the exact UCI filename sent for each side.
`ultimate-dir-benchmark` is an explicitly authorized live-hardware harness:
its isolated cartridge copies disable pagination and expose jiffy timings in
unused RAM. It does not inject executable code or alter the production build.

`cmd-navigation` exercises failed native DIR reads across initial boot, soft reset
and hard reset, then verifies full listings and partition-name prompts on a
formatted native filesystem. It uses disposable media. To reproduce against an
existing image without modifying it, run
`node tests/cmd-navigation.js --image=build/test-cmd-hd.dhd`; that image is copied
before testing. `cmd-hd` likewise builds its own `test-cmd-storage-session.dhd`.
`path-display` checks name resolution, numeric fallback and the path length limit
without changing the internal numeric partition identities.

`editor-lines` checks the 38-column, 22-row text viewport, exact-width versus
clipped lines, marker removal, and incremental/full redraw equivalence for
both character and color RAM. `editor-status` checks counter updates without
overwriting the framed status-bar ends.
`editor-session` compares all 1,000 screen codes with the captured Petmate
mockup in `editor-frame.json`, checks the frame/text/overflow palette, caret
placement and marker movement during panning/scrolling, then exercises normal
save/reload, batch continuation and disk-full/write-failure recovery.
`node tests/editor-session.js --frame-only` runs just the visual checks with
its own disposable files and writes `build/editor-frame.png` for inspection.

`overwrite-recovery` checks filename-based spare selection, one/two-character
suffixes, short and 16-character names, exhaustion, names claimed after planning,
rollback and cleanup failures. `overwrite-metadata` checks fresh lock metadata,
filtered 1541/1541-II lock queries and fallback enumeration on other backends.
`replacement-session` checks the linked cartridge on a true-drive 1541 with
occupied lookalikes, numeric and 16-character destinations, exact 40-byte DOS
concatenation, locks, MOVE source cleanup and independently decoded disk bytes.
`copy-wildcards` also checks recognizable COPY CON recovery names.
