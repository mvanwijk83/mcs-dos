# FILEMAN.EXE v1.0

Two-pane file manager for MCS-DOS 2.3, native API 1.0.
Use build 26350.8 or later. On exit FILEMAN restores the shell colours,
clears the screen and prints its version and copyright at the top left.
One blank line separates the banner from the shell prompt.

![Example disk and cartridge in FILEMAN, captured in VICE](preview.png)

Run `FILEMAN` from the example disk. From another working directory use
`8:FILEMAN` if the disk is mounted on drive 8. The left pane opens at
the shell's current location. The right pane starts empty with a centred `<none>` label. The active
pane always has a reverse-video header.

| Key | Action |
|---|---|
| Cursor left or right | Activate the corresponding pane |
| Cursor up or down | Move one entry, loading the adjacent page at an edge |
| F1 | Choose a drive with left or right, confirm with RETURN or cancel with RUN/STOP or F1 |
| RETURN | Enter the highlighted directory or go up via `..` |
| SPACE | Show details for the cursor entry, press again to dismiss |
| F3 | Copy the highlighted file to the opposite pane |
| F5 | Rename the highlighted file or directory |
| F6 | Delete the highlighted file or empty directory |
| F7 | Create a directory in the active pane |
| RUN/STOP | Cancel a prompt or drive selection, otherwise quit |

The cyan reverse bar shows which entry F3, F5 and F6 will act on.
Use these keys directly. SPACE reads file details only when requested.
Moving the cursor or switching panes clears the status line.
The parent link and empty panes cannot be copied, renamed or deleted.
RETURN on a file does nothing.
F3 needs two open panes. Answer Y to copy and confirm again to overwrite
an existing file of the same type. F6 also requires Y. N, RETURN or
RUN/STOP cancels a confirmation. Copying supports individual SEQ, PRG
and USR files. Directories cannot be copied recursively. DEL rows
are for display only.

For F5 and F7, enter a single name of up to 16 characters. Use DEL to
backspace, RETURN to accept or an empty RETURN to cancel. On a 1581,
enter 120–3200 sectors in multiples of 40. DOS protects active files
and working directories. After a successful operation FILEMAN rereads
the affected page. A new entry may appear on a different page in
filesystem order. Reopen other views through F1 after changing an
ancestor directory or accessing the same location via another alias.

The picker lists the cartridge, IEC listeners through 15 and SUBST
mappings in the shell's drive display mode. Only complete labels that fit
on the line are displayed. Choosing a drive reopens its remembered shell
directory. Browsing never changes the shell's working directories.

## Reading the display

Each pane shows 19 rows in filesystem order. The top border displays the
logical path. Long paths retain the first seven and last eight characters
around a three-dot ellipsis. Directories use `D`. Files use `p`, `s`,
`u`, `r` or `d` for PRG, SEQ, USR, REL and DEL. An unknown type shows
`?`. Repeated or blank DEL separators keep their directory positions.

SPACE requests file information on demand. Exact sizes use bytes up to
999,999, then whole KiB (`K`) or MiB (`M`). Without an exact size, the
six-character field shows blocks with `BL`, shortened to `B` for five
digits. Available timestamps use `YY-MM-DD HH:MM`. For a directory,
SPACE shows the name. DEL rows use the listing's block count without a name lookup.
Press a key to dismiss an error. Reopen a drive with F1 to refresh its pane.

## Paging and disk swaps

DOS keeps one complete directory for ordinary floppy and cartridge
listings. Switching pages in that directory normally needs no disk read.
Another directory can replace the cached one. After swapping a disk,
use F1 and select its drive again to read the new contents.

## Large USB directories

Consecutive pages on a streamed host share one directory read. DOS keeps
the last 256 entries for backtracking. Opening the picker, looking up file
details with SPACE or reading a different directory ends that read. The
next page can take longer while DOS finds the position again. To refresh
after an external change, reopen the drive with F1.

## Development

From the repository root, run `node apps/fileman/build.js` to compile
the [Oscar64 source](fileman.c) into [FILEMAN.EXE](fileman.exe).
Run `node tests/fileman-layout.js` for the simulated listing tests,
`node tests/fileman-dirs.js` for 1581 navigation,
`node tests/fileman-ops.js` for operations on disposable media, or
`node tests/fileman.js` for the VICE example-disk test.

[Native program reference](../../NATIVE.md#phase-9--filemancom)
