# EasyAPI vendor files

`eapi-am29f040.s` and `eapi_defs.s` are unmodified EasyFlash EasySDK sources,
copyright 2009–2010 Thomas 'skoe' Giesel. Their permissive license notices are
included in the files and must be retained. They are not MCS-DOS-authored code.

Source retrieval (2026-09-24):
- https://github.com/KimJorgensen/easyflash/tree/master/EasySDK/eapi
- https://raw.githubusercontent.com/KimJorgensen/easyflash/master/EasySDK/eapi/eapi-am29f040.s
- https://raw.githubusercontent.com/KimJorgensen/easyflash/master/EasySDK/eapi/eapi_defs.s

`eapi.bin` is the 768-byte preassembled AM29F040 EasyAPI image, extracted from
the `eapiam29f040` array in VICE's EasyFlash implementation on the same date:
https://github.com/VICE-Team/svn-mirror/blob/main/vice/src/c64/cart/easyflash.c

SHA-256 of `eapi.bin`:
`032f3f21f2299e2fd96b28dc1a901a6ed19a04f600d446c7a362781b4592f432`

The binary is vendored so normal builds do not need ACME or a network download.
The build places it at bank 0 ROMH offset $1800, copies it to $0400, and invokes
its initialization entry at $0414. EasyAPI uses $DF80–$DFFF for RAM routines.
See the [EasyFlash programmer reference](https://skoe.de/easyflash/files/devdocs/EasyFlash-ProgRef.pdf).

The C files in this directory are the MCS-DOS-specific bootstrap, filesystem,
and banking implementation; see ../../EASYFLASH.md for their layout.

The writable filesystem uses MFJ4 journal records with 40-byte headers. Bytes
32–38 store an optional local modification time: a little-endian 16-bit year,
then month, day, hour, minute and second. Byte 39 is reserved and zero. A zero
year means no timestamp. These bytes are covered by the record CRC and committed
with the file; rename, attribute changes and compaction preserve them.

Bundled files retain the build host's modification times (including the original
source times for copied or converted resources). User writes sample the clock
selected by DATE/TIME; an unavailable or unset clock leaves the file undated.
COPY, MOVE and native FCOPY preserve the source modification time when
available. Otherwise they sample the configured clock before opening
the reader. Live IEC output redirection suppresses this fallback to
protect its command channel. DIR /D and /C leave the date fields blank
for undated files.

Only MFJ4 sectors are accepted; each build supplies a fresh journal in its
cartridge image. The payload ceiling remains 64,000 bytes; record headers can
reduce it when the directory approaches its 40-file limit.

CART_DIRECTORY returns the exact file length in mailbox bytes 28–29
(little endian) for each file. The end record uses the same bytes for
the remaining payload budget and keeps the logical free-block count in
bytes 5–6. DIR caches both units before closing the directory channel.
