# MARC v1.0

A native MCS-DOS 2.3 archiver. Build from the project root using
`node apps/marc/build.js` with the [Oscar64 SDK](../../sdk/README.md).
The executable requires API 1.0 and 8,048 free bytes at $8000.
Run it directly at the prompt if a batch file leaves too little room.

```text
MARC A archive source [lh0|lzs]
MARC X archive [destination]
MARC L archive
MARC T archive
MARC /?
```

Commands accept an optional slash. Quote paths containing spaces.
Omit the extension to append .LHA, or specify .LZH explicitly.
The source is mandatory and can be one filename or a wildcard pattern.
For example, with MARC on drive 8 and a writable cartridge filesystem,

```text
8:MARC A 0:TOOLS 8:*.EXE
8:MARC L 0:TOOLS
8:MARC T 0:TOOLS
8:MARC X 0:TOOLS 11:\USB1\RESTORE
8:MARC A 0:TEXT.LZH 8:README.TXT lh0
```

Use existing directories with fresh output names. DOSCREATE protects
existing files. Up to 254 SEQ, PRG or USR files are processed in DOS
search order, including MARC.EXE itself if it matches. The archive is
a SEQ file. Directories are skipped. All members use bare filenames.
The native API's [live directory restrictions](../../NATIVE.md#phase-6-and-the-marc-open-budget)
apply to both archive and data paths.

Option `lzs` (default) tries LArc LZS with a 2 KiB window, storing a member
uncompressed if that saves at least as much space. Use `lh0` for readers
without LZS support. Creation shows the percentage saved. Listing shows
the percentage retained for stored or reduced members. Sizes count
payload bytes, excluding archive headers. Numbers expand past six digits.

T decodes each member and checks CRC16. X performs the same check
before closing each output file. On error the current staged file is
abandoned. Files already published remain. L reads through the archive
without decoding or checking member CRCs. RUN/STOP cancels at input
buffer boundaries.

## Interchange

MARC writes level 0 LHA headers with a generic extended area carrying
the Commodore type. Names are converted between mixed-case PETSCII
and printable ASCII. PRG load addresses remain in the payload.
Untagged members extract as SEQ. Other archivers may drop the type
when repacking. This convention is documented in [NATIVE.md](../../NATIVE.md#phase-7-marc).

This is a subset of LHA. Read support covers level 0 headers up to 45
bytes including size and checksum, CRC-bearing members, flat 1–16 byte
names, and methods `-lh0-` and `-lzs-`. An end marker is required.
No directory trees, split archives, date restoration or LH5 decoding.
