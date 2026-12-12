# Native application prototype

Build the example from the repository root with ca65 and ld65 on PATH.
The first two bytes are the CBM load address. Linking the file at $7FFE
puts the first instruction at $8000. The current allocator uses a 25-byte
descriptor at the top of an otherwise empty 8 KiB workspace.

```text
ca65 sdk/status.s -o build/status.o
ld65 -t none --start-addr 32766 -D __STACKSTART__=40960 -D __STACKSIZE__=25 build/status.o -o build/status.com
```

Store STATUS.COM as a PRG. Run these commands on the development cartridge.

```bat
STATUS.COM
ECHO %ERRORLEVEL%
```

Expect 42. The prototype also accepts RUN STATUS.COM. Give the exact filename
without arguments or redirection. The ABI is provisional.

## Format 1

All words are little-endian. Offsets below count from the start of the file.

| Offset | Bytes | Contents |
|---|---:|---|
| $00 | 2 | $8000 |
| $02 | 3 | JMP absolute into the image after the header |
| $05 | 4 | $4D $43 $53 $44 |
| $09 | 1 | Format 1 |
| $0A | 2 | Required API major and minor, both zero for this prototype |
| $0C | 1 | Flags, zero |
| $0D | 2 | Image bytes including the 16-byte header, excluding the load address |
| $0F | 2 | Minimum allocation including image, BSS and runtime reservations |
| $11 | 1 | Reserved, zero |
| $12 | variable | Code and initialized data |

Use label differences or linker output for the two sizes. The loader zeroes
bytes from the image end to the minimum. Additional space is uninitialized.

## Entry and return

MCS-DOS calls $8000 with A zero and X/Y holding the low/high bytes of the
exclusive limit. The limit can change on each invocation. Only the range
from $8000 up to that limit belongs to the program. The loader never evicts
an existing allocation. There is no hardware protection against a stray store.

The cartridge is hidden with $01=$36. Keep the hardware stack balanced,
restore any changed mapping, interrupt vectors and devices, and close only
your own channels. The entry code saves $02–$8F in shell scratch. Leave
the shell's other memory alone. Return with RTS and the exit code in A.
JSR $09FC currently returns carry set and A=$FF for every service.
