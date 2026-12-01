# Batch scripting

Invoke a `.BAT` file by name, optionally with parameters, or use
`RUN filename.BAT parameters`. Batch source remains in RAM while commands run;
starting another batch from a batch is not supported. RUN/STOP offers the
existing `Terminate batch job (Y/N)?` prompt.

## Parameters and expansion

`%0` is the invoked filename, and `%1` through `%9` are whitespace-separated
arguments. Quotes group an argument and remain part of its expanded value.
Missing arguments expand to empty strings. SHIFT and CALL are not implemented.

Environment values expand as `%NAME%`, with case-insensitive names. Undefined
names expand to empty strings. Replacement text is not expanded a second time.
The following reserved system names work both in scripts and at the prompt:

| Variable | Value |
| --- | --- |
| `%ERRORLEVEL%` | Current unsigned status, 0–255 |
| `%DRIVE%` | Current drive identifier under MODE DRV IDS, without a colon |
| `%CD%` | Full logical current location, including drive and root separator |
| `%VER%` | MCS-DOS version number |
| `%DATE%` | Current date, formatted as DATE /T |
| `%TIME%` | Current time, formatted as TIME /T |

DATE and TIME are empty when no valid clock reading is available. Reading system
variables does not change ERRORLEVEL. Both date/time references in one statement
use one clock reading. SET cannot assign the reserved names.

Expansion occurs before command parsing, including within quotes, command names,
and GOTO targets. A complete parenthesized statement is expanded before any of
its commands execute. Changes made inside a block therefore do not affect its
ordinary `%NAME%` references. FOR variables are substituted for each iteration.
There is no delayed expansion. `%%` produces a literal percent sign; `%%v`
denotes a FOR reference. A caret protects the following literal metacharacter.

## Commands

```bat
IF [NOT] ERRORLEVEL n command
IF [NOT] string1==string2 command
IF [NOT] EXIST filename command
```

ERRORLEVEL tests whether the current status is **at least** n. String comparison
is case-sensitive. `IF "%NAME%"=="" command` tests an empty or undefined value.
EXIST tests files, with quoted paths and wildcard patterns supported. Missing
or inaccessible paths evaluate as false without printing an error or changing
ERRORLEVEL. Direct directory tests and DOS's directory-NUL trick are not supported.
DEFINED is not implemented. To attach an ELSE clause, group the
true branch and put ELSE on the same physical line as its closing parenthesis:

```bat
IF "%1"=="" (
    ECHO No argument supplied
) ELSE (
    ECHO Argument: %1
)
```

```bat
FOR %%f IN (\*.TXT) DO TYPE %%f
FOR %%x IN (ONE TWO) DO ECHO %%x
```

Use two percent signs in both the declaration and references, including at the
MCS-DOS prompt. Variable names are single case-sensitive letters. Sets can
contain several literal items or wildcard patterns. Wildcards enumerate files
only, without recursion; a literal directory name does not enumerate its
contents. Wildcard results retain the supplied path prefix and quotes, in
filename order; `*.TXT` yields a bare filename and `8:\*.TXT` retains `8:\`.

Loops retain their resolved location even if the command changes drive or
directory. Commands may replace the directory cache. Enumeration then resumes
by filename: deleted files disappear, and newly created names after the current
name can be visited. A loop does not retain a snapshot of the directory.

`GOTO label` jumps to the line after a colon-prefixed label. Comparisons ignore
case and consider only the first eight characters, following DOS 6.22. A missing
label prints `Label not found` and terminates the script. Colon-prefixed lines
also serve as comments. GOTO abandons enclosing blocks and loops. There is no
special `GOTO :EOF` target. At the command prompt, GOTO returns silently and
preserves ERRORLEVEL.

```bat
CHOICE /C:ABC Which option
GOTO answer%ERRORLEVEL%
```

CHOICE displays `Which option [A,B,C]?`. `/C[:]keys` sets the allowed keys
(default YN); `/N` hides the generated choice list while retaining prompt text;
`/S` makes key matching case-sensitive. Quotes are optional unless prompt text
contains `/`. Invalid keys sound the existing SID beep and keep waiting.
CHOICE returns the selected key's 1-based index, zero on RUN/STOP, or 255 for an
error. Timeout switches are not implemented.

`EXIT [n]` ends the batch and returns to the shell. The optional decimal number
0–255 sets ERRORLEVEL; omitting it preserves the previous status. This spelling
is an MCS-DOS extension. EXIT at the interactive prompt returns silently and
preserves ERRORLEVEL, including when a number is supplied.

Ordinary commands set ERRORLEVEL to zero on success and one on a reported
failure. Successful IF/FOR/GOTO operations, skipped commands, labels and comments
preserve it. CHOICE and EXIT supply their explicit statuses.

## Limits and implementation

Batch source uses the shared RAM workspace, which starts at $8000. This build
provides 7,424 contiguous bytes; a source file can use up to 7,423 bytes when
nothing else is allocated, with one byte reserved for its terminator. The actual
limit is the largest available workspace gap. Oversized files report Out of
memory, and failed loads release their allocation. MEM /C lists loaded images;
Normal completion, EXIT, fatal script errors, confirmed interruption and REBOOT
release batch storage.
Nested batch CALL remains unsupported.

Each expanded statement is limited to 256 bytes, including an entire
parenthesized block and its nested statements.
Each executable command is limited to 127 characters. The interpreter has eight
control frames (including the outer statement) and permits one active FOR loop.
Sequential FOR loops are supported; nested FOR loops are not. Exceeding a limit
terminates the script with a diagnostic. Blocks can
span lines in batch files; interactive commands must fit on one input line.
Pipes, command separators (`&`), and CMD's additional FOR modes are unsupported.
Place output redirection on individual commands; redirecting an entire block
is not supported.

Parsing, expansion, control flow and CHOICE run from cartridge ROM. Persistent
source, expanded statements, parameters and continuation frames have separate
RAM storage, so commands can reuse ordinary shell workspaces safely. The main
loop executes one prepared command at a time through the existing bank gates,
with output and navigation cleanup before resuming the interpreter.
