# BATEDIT.EXE

BATEDIT edits PETSCII batch files using EDIT's full-screen layout. Highlighting
is visual only. It never expands variables, executes commands or checks the
filesystem to classify a word.

```bat
BATEDIT
BATEDIT STARTUP
BATEDIT 8:DEMO.BAT
BATEDIT 11:\USB1\UTILS\EXAMPLE.SEQ
```

With no filename the title reads Untitled. A missing file starts empty.
An omitted extension adds `.BAT` on opening and in the filename prompt.
The complete filename must fit in 16 characters. Other extensions are
accepted for SEQ files.

![BATEDIT with the example from the Petmate sketch](preview.png)

| Key | Action |
|---|---|
| Cursor keys | Move through the document. Long lines scroll horizontally in eight-column steps. |
| HOME | Return to the beginning. |
| Printable character | Overwrite the character at the cursor or append at the end of a line. |
| INST (Shift + DEL) | Insert a space. |
| DEL | Delete to the left, joining lines at the start of a line. |
| RETURN | Split the line. |
| CTRL + INST/DEL | Insert a blank line above the current one. |
| RUN/STOP | Ask whether to save and exit, even if the file is unchanged. |

Answer Y to save. For an untitled file, type the name and press RETURN.
Decline replacement to supply a different filename. The filename prompt
supports typing and DEL. An empty name or RUN/STOP there exits without saving.
On a write failure, R retries and Q discards changes. If DOS reports disk
full, Y returns to editing.

## Reading the status line

`Ln` and `Col` give the one-based cursor position. `Free:` shows how many
more bytes the document can hold. Inserting a character or line break
uses one byte, overwriting costs nothing and deleting releases a byte.
This is editing space in RAM, independent of free space on the disk.

## Reading the colours

The editor uses a black background and border, a dark gray frame and
a white status line. A light gray `>` on the right edge means the line
continues beyond the visible columns.

| Colour | Meaning |
|---|---|
| Yellow | Built-ins, aliases, ELSE, and IN and DO in FOR loops |
| Light red | Switches, without validating their names |
| Green | Arguments, including GOTO destinations and ECHO ON/OFF |
| White | Batch arguments, FOR variables and percent-delimited names |
| Reverse light gray | Label declarations |
| Light blue | Echo suppression, structural parentheses, redirection, comparisons, assignment and COPY concatenation |
| Light gray | Ordinary text, external commands and comments |

REM leaves the entire comment in ordinary text. ECHO, PAUSE and CHOICE
messages can contain white variable references. Highlighting uses the
current logical line, so it remains useful while typing incomplete commands.

Use `%1` through `%9` for positional arguments and `%0` for the batch name.
Only named variables such as `%CD%` require a closing percent sign.
For example, write `ECHO Do you have disks in both %1 and %2?`.
Variable names cannot begin with a digit. In `%1%2` the second percent
starts another argument reference.

## Capacity and building

The current binary leaves 2,055 bytes for text in an empty 8 KB arena.
Other allocations reduce the available space. The editor rejects oversized
files. At capacity, overwrite and deletion remain possible but insertions
cannot grow the document. Loading treats CR, LF and CR/LF as one CR and
replaces unsupported control characters with periods, as EDIT does.
Saving preserves spaces and explicit line endings without adding a final CR.

From the project root run `node apps/batedit/build.js` with the usual Oscar64
toolchain. The build generates the keyword table from the shell sources.
Use `node tests/batedit.js` with the development cartridge and VICE, and
`node tests/batedit-timing.js` for input timing.
