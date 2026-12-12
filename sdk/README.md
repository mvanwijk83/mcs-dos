# Native application quick start

See the [2.3 developer guide](../NATIVE.md) for executable layout, API 1.0,
memory ownership and implementation notes. [status.s](status.s) shows a
service-free program. [hello.s](hello.s) uses the [API macros](mcsdos.inc).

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

Expect 42. To build all seven programs and DEMO.BAT, configure VICE_HOME
and run `node sdk/examples.js`. This creates `build/native-examples/native.d64`.
With the development cartridge built, `node tests/native-examples.js --publish`
rebuilds the image, tests it in VICE and copies the verified disk to
`dev/native.d64`. The ABI remains provisional until release.
