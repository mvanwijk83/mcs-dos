# MCS-DOS

MCS-DOS is a MS-DOS-inspired operating environment designed to work on a
Commodore 64, Commodore 64 Ultimate, Commodore 128 in C64 mode, or on emulators.
No RAM expansions or CPU upgrades are needed. It provides familiar prompts,
commands and syntax to perform disk and file operations on a variety of supported
floppy disk drives and mass storage devices. You can also run programs and use
BASIC. Rudimentary batch scripting is also supported.

MCS-DOS is *not* a straight MS-DOS clone or emulator, nor does it attempt to
implement the full MS-DOS feature set (regardless of what version). Instead, it
implements a usable subset and adds features of its own, allowing you to use
your C64 in a similar, command-line driven manner that works for the platform.

The author makes no claims as to its real-life usefulness and emphasizes that
this was made for fun and novelty.

## Main features

* Classic DOS look and feel.
* Many familiar commands and utilities are implemented.
* Configuration via `AUTOEXEC.BAT` and `CONFIG.SYS`.
* Batch scripting including parameters, variables, conditionals, branching, etc.
* Supports 1541, 1541-II, 1570, 1571 and 1581, CMD HD/FD, SD2IEC and Ultimate (Software IEC).
* Supports partitions, subdirectories, and disk images on relevant storage devices.
* Date/time support via CMD, SD2IEC and/or Ultimate clocks.
* Built-in text editor.
* Run programs and use BASIC, with return to shell (under some conditions).
* Command help easily accessible from the shell (`/?` and `HELP`).
* Customizations shell including prompts, colors and custom character sets.
* Environment variables, output redirection, file printing, and more.

Software IEC automatically detects legacy firmware and the partition-based
protocol used by C64 Ultimate firmware 1.2 and later. With the newer protocol,
the device root lists configured partitions and automatically adds missing mounted
storage roots, including SD and USB media. Existing mappings are preserved; the
automatic entries last for the firmware session and are not saved to its partition
configuration file. Enter a partition before accessing files.
Set the firmware's Software IEC drive to **Enabled**; **UCI Only** does not
provide the IEC bus access used by MCS-DOS.

## Notable limitations and omissions

* No fastload or other disk access optimization routines are implemented; use KERNAL replacements such as JiffyDOS or DolphinDOS for improved speed.
* No native apps built for MCS-DOS.
* No piping (`|` syntax) or input redirection (`<`).
* Disk duplication is only supported between the same drive models.
* Due to the shell's mixed-case mode, half of PETSCII's graphics characters do not display correctly.
* No REU support.

Future versions may address (some of) these and other shortcomings where possible.

## More information

Refer to the full PDF manual for more information, or use `HELP` at the command prompt.
