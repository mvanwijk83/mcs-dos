# Build instructions

The build process is automated and machine-generated. I have attempted to
summarize the steps to build MCS-DOS from source as accurately as possible,
without getting into needless detail.

Windows is assumed, as that is the environment I'm working with. I do not
have sufficient expertise with developing on Linux and macOS, so I have not
added instructions for these. Shoot me a pull request if you can help amend
this document.

## Tools

The toolchain consists of the following:

| Tool | Version used | Download |
| --- | --- | --- |
| Node.js | 24.19.0 | [Node.js downloads](https://nodejs.org/en/download) |
| Oscar64 | 1.32.273.0 | [Oscar64 releases](https://github.com/drmortalwombat/oscar64/releases) |
| VICE | GTK3VICE 3.10, Windows x64 | [VICE downloads](https://vice-emu.sourceforge.io/#download) |

The versions listed are the ones used to produce the builds made available
through this repository. I have not attemped to verify the minimum required
versions.

## Getting the source and configuring your environment

Get the latest source code with Git:

```powershell
git clone https://github.com/mvanwijk83/mcs-dos.git
```

If you don't already have them, install the tools wherever you find convenient.

Set the following environment variables to point to the respective tool
installation folders, one level above `bin`. Alternatively, add the tools'
`bin` directories to `PATH`.

```powershell
$env:OSCAR64_HOME = "..."
$env:VICE_HOME = "..."

node --version
& "$env:OSCAR64_HOME/bin/oscar64.exe" -v
```

## Build

Run from the project root:

```powershell
node scripts/build.js
```

The shell is compiled with Oscar64 flags `-n -Os -psci`, with outlining enabled
locally in modules that need the space savings. Global `-Oo` in Oscar64 1.32.273
leaks suffix-tree nodes between outlining passes and can exhaust host RAM on
the complete shell. Small loader and filesystem binaries still use `-Oo`.

The build script emits an EasyFlash cartridge image at `build/easyflash/MCS-DOS.crt`. Aside
from executable code and the command help library, the image includes
README.TXT, sample config files, and alternate character sets
(CGA.CPI, PET.CPI and VGA.CPI), arranged in alphabetical order.

The build process will generate a build number in `YYDDD.N` format, where `YY`
is the two-digit year, `DDD` the day of the year starting at 001, and `N` a
sequence number counting successful builds that day from 0.

After linking, the build checks direct reads of RAM hidden by command ROM and
derives the filesystem bridge's zero-page save range from the driver listing.
Unknown indexed workspace access fails the build for inspection. The vendor
EasyAPI checksum is pinned because its workspace is outside that listing.
`layout.json` records the resulting save range, dynamic C stack and scratch
regions. The build warns when resident RAM, a command bank or the dynamic C
stack has less than 256 bytes of headroom.

`build/easyflash/report.md` presents those budgets alongside per-bank usage and
the largest resident BSS objects. The flash read cache has a reserved 64-byte
region at $C6C0–$C6FF; EasyAPI's $0400–$06FF routines remain live after setup.
Shared shell buffer ownership and lifetimes are documented beside the globals
in `src/core.h`.

For a local build without the Ultimate upload, run `node scripts/build-easyflash.js`.

Tbe build script also includes an automatic upload to any C64 Ultimate on the
local network. Remove as necessary, or change the included IP address and/or
the network password.

## C source style

C sources use K&R braces, four spaces and a 100-column code limit, configured
in `.clang-format`. With `clang-format` on PATH, apply or check the style with:

```powershell
node scripts/format-c.js
node scripts/format-c.js --check
```

Set `CLANG_FORMAT` to the executable path if it is installed elsewhere.

If contributing, use comments liberally. Document each function's purpose,
parameters and return.

`src/dos-protocol.c` owns the shared CMD DOS partition wire protocol for CMD HD,
CMD FD, SD2IEC and partition-capable Software IEC. It shares directory opening
and decoding, numeric/name lookup, and CP selection. The implementation lives
in the host ROM bank; other banks call the resident gates in `bank-gates.c`.
CMD root listings retain their cached presentation, but name lookup streams
the partition directory without populating the file cache. CMD lookup uses exact
names and verifies selection with G-P(255); host lookup folds names and skips
that verification. Geometry, CMD emulation directories, SD2IEC metadata,
legacy Software IEC paths and Ultimate storage discovery remain backend policy.

## Automated tests

Build the cartridge, then run the simulator tests and a short cartridge check:

```powershell
node tests/run.js unit
node tests/run.js smoke
```

`node tests/run.js --list` shows available test suites. Run individual tests or
feature groups as required, or `node tests/run.js all` to run them all. Tests
will leave disposable images in `build/` and launch their own VICE processes.
The latter are normally closed automatically but may occasionally remain under
unexpected circumstances.

See the machine-generated [tests/README.md](tests/README.md) for prerequisites,
coverage groups, diagnostics and guidance for adding tests.
