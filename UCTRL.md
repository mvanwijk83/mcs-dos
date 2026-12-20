# UCTRL command and firmware reference

This document covers the built-in command and the wider hardware inventory. The inventory includes many features outside the scope of UCTRL.

The configuration catalogue below comes from **C64 Ultimate firmware 1.2.1**. It covers all 213 items returned across 20 categories. It omits personal settings, current values, credentials, IDs and installed file lists. Other models, firmware versions and installed hardware can expose different choices. The command tables describe documented capabilities, with source-only additions identified separately. Listing a command does not mean it was executed on this machine.

## Using UCTRL

UCTRL is a built-in command. The shared Ultimate service is internal. No arguments show a compact overview, including disabled devices. `/?` gives help. A selector alone queries its state. Successful changes are silent. Errors set ERRORLEVEL. Use one operation per invocation.

| Syntax | Behaviour |
|---|---|
| `/RESET`, `/REBOOT`, `/OFF` | Standalone actions without confirmation. |
| `/A`, `/B` | Show the selected drive's model, effective IEC ID and power state. |
| `/A:ON,8,1541`, `/B:9,1571` | Supply any combination of power (ON or OFF), IEC ID (8–11) and model (1541, 1571 or 1581). |
| `/S` | Show SoftIEC status. `/S:ON` enables the IEC bus interface at its configured address. `/S:OFF` disables SoftIEC. `/S:UCI` selects UCI-only mode. |
| `/T` | Show turbo status. Use `/T:0` to disable or specify a supported manual speed in MHz. |
| `/J` | Show joystick mapping. Select NORMAL, SWAP, WASD1 or WASD2 after a colon. |

Separate values with commas without spaces, in any order. Omitted settings stay unchanged. For example, `/B:1581` changes only the model and `/B:9,1581` also sets the address. Both leave a disabled drive off. `/B:ON,1581` keeps the assigned ID. A configuration change may briefly power up an emulated drive, so UCTRL checks for address conflicts even when the final state is OFF.

`/S:11` updates the IEC address while preserving the current mode, including disabled or UCI-only. `/S:OFF,10` disables SoftIEC before setting its next bus ID. `/S:ON,UCI` and `/S:UCI` are equivalent. To return to the IEC bus from UCI-only mode, use `/S:ON`.

Each type of value may appear once. Empty fields, unknown values and conflicts such as `/A:ON,OFF`, `/B:9,10`, `/S:OFF,UCI` or `/S:UCI,11` give Invalid parameter. Replace the earlier placeholder syntax `/B:ON,,1581` with `/B:ON,1581`.

Validate the entire request before any write. Reject occupied addresses with `IEC bus ID n already assigned.` Include external devices and exclude the selected drive's own address. Protect drives in use and refresh affected DOS device and directory state after changes. After a partial failure, query the affected settings again before retrying. REU and SID configuration are out of scope. Hardware inventory belongs in SYSINFO.

### Examples and persistence

    UCTRL
    UCTRL /B
    UCTRL /B:ON,9,1581
    UCTRL /B:OFF
    UCTRL /S:ON,11
    UCTRL /T:8
    UCTRL /J:WASD2
    UCTRL /J:NORMAL
    UCTRL /T:0

UCTRL never requests a flash save and rejects /SAVE. A later save in the Ultimate menu may persist these changes together with other pending settings. See [the configuration menu implementation](https://github.com/GideonZ/1541ultimate/blob/v3.15a/software/userinterface/config_menu.cc). Use AUTOEXEC.BAT to reapply settings on startup. A batch that temporarily changes settings must restore them explicitly. Check ERRORLEVEL after each change. Multiple writes can succeed partially.

The machine actions /RESET, /REBOOT and /OFF execute immediately without confirmation. Reset keeps the current configuration. Reboot reinitializes cartridge configuration. Power-off depends on the board. None should be followed by a batch step that must execute.

Unmount a DOS-managed disk before changing that drive. Booting the development CRT normally mounts NATIVE.D64 on drive 8, so use an unused drive for experiments. Turbo reports the selected preference for software-controlled modes.

On power-up the drive ROM initializes its IEC address. UCTRL verifies the assigned address, model and power state independently of that startup process. A successful assignment does not guarantee that the drive has already finished booting. A later `UCTRL /B` reports the effective address of the running drive.

## Hardware verification

Start at the cartridge prompt with Command Interface enabled before boot. Leave any attached external drives switched on so they can be detected. Note the original settings in the menu before changing them.

1. Run `UCTRL /?` and `UCTRL`. Compare both drive IDs and power states, turbo, SoftIEC and joystick mapping with the menu. Query each separately. Without the HTTP target, try `/A` and `/B` independently.
2. Run `UCTRL /SAVE` and `UCTRL /B:ON,12`. Both must fail with Invalid parameter. Check `ECHO %ERRORLEVEL%` immediately after each failure.
3. With A enabled on 8 and B on another ID, `UCTRL /B:ON,8` should report that 8 is already assigned. Verify neither drive changed.
4. With B unused, no disk mounted in B and address 10 confirmed free, run `UCTRL /B:OFF`, then `UCTRL /B:1571`. Check that B stays off at its original address. Try `UCTRL /B:10` and verify that B remains off. Run `UCTRL /B:1581,10,ON`, then check `UCTRL /B` and SYSINFO. Restore the original settings.
5. Try `/J:SWAP`, query `/J` and restore the original mapping. Try `/T:8` on hardware offering 8 MHz, then check `/T` and a directory listing. `/T:0` disables acceleration. Restore any originally software-controlled mode in the Ultimate menu.
6. Only test `/S:OFF` or `/S:ON,UCI` from another device. Restore the original bus number and check a known USB path. Use the menu for addresses outside 8–11.
7. Leave /RESET, /REBOOT and /OFF until the very end. Each ends the current session on supported hardware. No confirmation is requested.

### Which path works when?

* **Plain UCI** requires an enabled Command Interface and a responding target. It can query local hardware, read the RTC and control drives without the web service. IP and socket operations have their own network requirements.
* **Local REST** additionally requires HTTP target $06, a usable local IP address and an accessible web service. The [probe](apps/uctrl/resttest.c) successfully queried the machine's own LAN address on 1.2.1. Only the two GETs were tested from the C64. A host-side REST call alone cannot establish that a self-issued command returns safely.
* **External REST** can still work with UCI disabled, as it did on the test machine. An MCS-DOS utility relying on UCI cannot use this route to re-enable its own interface. Give a clear setup hint under C64 and Cartridge Settings → Command Interface.

## Machine and peripheral actions

REST paths below follow `/v1/`. Methods are GET for queries and PUT for actions unless indicated. UCI pairs are hexadecimal target and command bytes. A dash means no direct equivalent identified in the cited references.

### Machine

| Operation | REST | Plain UCI | Implication for MCS-DOS |
|---|---|---|---|
| Product and firmware | `info`, `version` | `04 01`, legacy `04 28`, target-specific identify | REST version is the API version. The legacy hardware query is deprecated. |
| Reset | `machine:reset` | — | Retains current configuration. Ends the shell session. |
| Reboot | `machine:reboot` | `04 06` | Reinitializes cartridge configuration and resets the C64. Prefer the direct command offline. |
| Power off | `machine:poweroff` | — | Board-dependent. Verify C64 Ultimate support separately. |
| Menu or freeze | `machine:menu_button` | `04 05` | Freeze requires acknowledgement after returning from the menu. Switching tasks there can prevent it. |
| Pause and resume | `machine:pause`, `machine:resume` | — | Remote control only in practice. A paused CPU cannot issue its own resume. |
| Menu display and input | `machine:menu_screen`, GET/POST `machine:input` | — | Firmware-dependent remote UI facilities. |
| Memory and tracing | `machine:readmem`, PUT/POST `machine:writemem`, GET/PUT `machine:debugreg` | `04 0F` saves memory on supported boards | Keep out of UCTRL. A memory dump is different from arbitrary DMA access. |
| Timing and heap | `machine:measure`, `machine:heap` | — | [v3.15a source](https://github.com/GideonZ/1541ultimate/blob/v3.15a/software/api/route_machine.cc). Cartridge bus measurement needs FPGA support. Heap is firmware memory. |
| Runtime palette | — | `04 51–54` | Read, replace, change one color, reset. Independent of selecting a VPL file and saving configuration. |
| Capture, REU, disk decoding, EasyFlash, RAM disk | — | `04 03`, `08/09`, `11`, `20`, `40` under target 04 | Specialized facilities. Exclude flash erase and memory replacement from a shell utility. |

See the [REST reference](https://1541u-documentation.readthedocs.io/en/latest/api/api_calls.html) and [UCI Control target](https://1541u-documentation.readthedocs.io/en/latest/uci/control_target.html). Version-specific commands need a graceful unsupported response.

### Storage, time and network

| Operation | REST | Plain UCI | Selection notes |
|---|---|---|---|
| Enumerate drives | `drives` | `04 29` | UCI reports type, IEC address and power. REST adds image and ROM details. Distinguish A/B from IEC numbers. |
| Drive power | `drives/{a,b}:on`, `:off` | `04 30/31` A on/off, `04 32/33` B on/off, `04 34/35` A/B status | Useful offline. Query the actual state after switching. Avoid powering down the drive supplying a batch or open file. |
| Reset drive | `drives/{a,b}:reset` | — | Separate from machine reset. Can disrupt open channels. |
| Mount, eject, swap | `drives/{a,b}:mount`, `:remove` | `01 23/24/25` | Direct commands address an IEC unit and can fall back to the last mounted drive. Validate before acting. Swap is useful alongside MOUNT. |
| Detach backing file | `drives/{a,b}:unlink` | — | Future changes are discarded on removal. [Firmware source](https://github.com/GideonZ/1541ultimate/blob/v3.15a/software/api/route_drives.cc) distinguishes unlink from remove. |
| Load drive ROM or change mode | `drives/{a,b}:load_rom`, `:set_mode` | — | Switching model reloads its ROM. Recheck DOS device recognition. |
| File info and blank images | `files/{path}:info`, `:create_d64`, `:create_d71`, `:create_d81`, `:create_dnp` | DOS file info and stat | Use Ultimate filesystem paths. Image creation may belong with disk commands. |
| Files, directories and REU transfers | — | DOS targets 01/02, commands 02–0B, 11–17, 21–22 | Shared path and file state. Prefer existing DOS services. |
| RTC | — | `01 26/27` or DOS target 02 | Read and set. Existing DATE, TIME and CLOCK cover most uses. |
| Software IEC | Config category below | `05 10–16`, `05 20–23` | File channels, add/delete partition, FAT and IEC name translation. Partition changes can invalidate current paths and SUBST. |
| Network | Config categories below | `03 02`, `03 04/05/06` | Interface count, MAC, IP data and IP changes. Start with queries. Changing IP can interrupt local REST. |
| Sockets and HTTP | — | `03 07–09/10–11`, target 06 | TCP/UDP and HTTP transport for services. |
| Music and programs | PUT/POST `runners:sidplay`, `:modplay`, `:load_prg`, `:run_prg`, `:run_crt` | — | Runners can take over memory or execution. Treat as separate integration work. |
| Streams | `streams/{video,audio,debug}:start`, `:stop` | — | Hardware-dependent. Requires a destination for start. Keep separate from playback. |

References for [Ultimate DOS](https://1541u-documentation.readthedocs.io/en/latest/uci/ultimate_dos_target.html), [Software IEC](https://1541u-documentation.readthedocs.io/en/latest/uci/software_iec_target.html), [Network](https://1541u-documentation.readthedocs.io/en/latest/uci/network_target.html) and [HTTP](https://1541u-documentation.readthedocs.io/en/latest/uci/http_target.html).

## Configuration and command syntax

The [configuration API](https://1541u-documentation.readthedocs.io/en/latest/api/api_calls.html) is the general interface for individual settings. Use GET `/v1/configs` for categories, append the category for current values, then the item for metadata. Percent-encode each path component separately. Query one approved item at a time. Avoid dumping whole categories containing sensitive values.

| Action | REST | Scope |
|---|---|---|
| Change one item | PUT `/v1/configs/{category}/{item}?value=…` | Apply an individual change and check the returned errors and readback. |
| Change several items | POST `/v1/configs` | JSON body. Do not assume transactional rollback. |
| Reload, save, reset defaults | PUT `/v1/configs:load_from_flash`, `:save_to_flash`, `:reset_to_default` | Outside UCTRL. A category save can also persist unrelated changes. |
| Import configuration file | UCI `04 50` | [v3.15a implementation](https://github.com/GideonZ/1541ultimate/blob/v3.15a/software/io/command_interface/control_target.cc) applies a file. No individual setting discovery here. |

### Implementation notes

* Read one item at a time. Host-side GET bodies measured 157 bytes for Drive Type, 229 for CPU Speed, 421 for Vol Master and 1,172 for TimeZone. UCTRL limits the body to 735 bytes and fails on larger or multipart responses.
* Match supported enum values against firmware metadata. Send back the original spelling, including the leading spaces in some CPU speed values. Numeric IEC addresses are limited by the command to 8–11 even when the firmware offers more.
* Drive power uses direct UCI. Address and model changes go through REST configuration and then check the live drive state. Turbo uses Manual plus CPU Speed for positive speeds, and Off for zero. SID configuration, REU, networking setup and persistent configuration changes are outside the command.

## Configuration catalogue

Each table uses the exact category and item labels from the device. Outer padding is trimmed for display. Identical choice sets share a row. The 161 list items use firmware choices, 17 numeric items show raw limits, 12 preset fields may offer files or suggestions, and 23 other fields have no published list or range. Presets can be empty. Treat the snapshot as a guide for choosing aliases and fetch current choices when running the command.

### Audio Mixer

Separate source volume and pan. The master has no pan control.

| Item | Reported choices or constraints |
|---|---|
| `Vol Master`, `Vol UltiSid 1`, `Vol UltiSid 2`, `Vol Socket 1`, `Vol Socket 2`, `Vol Sampler L`, `Vol Sampler R`, `Vol Drive 1`, `Vol Drive 2`, `Vol Tape Read`, `Vol Tape Write` | `OFF`, `-42 dB`, `-36 dB`, `-30 dB`, `-27 dB`, `-24 dB`, `-18 dB`, `-17 dB`, `-16 dB`, `-15 dB`, `-14 dB`, `-13 dB`, `-12 dB`, `-11 dB`, `-10 dB`, `-9 dB`, `-8 dB`, `-7 dB`, `-6 dB`, `-5 dB`, `-4 dB`, `-3 dB`, `-2 dB`, `-1 dB`, `0 dB`, `+1 dB`, `+2 dB`, `+3 dB`, `+4 dB`, `+5 dB`, `+6 dB` |
| `Pan UltiSID 1`, `Pan UltiSID 2`, `Pan Socket 1`, `Pan Socket 2`, `Pan Sampler L`, `Pan Sampler R`, `Pan Drive 1`, `Pan Drive 2`, `Pan Tape Read`, `Pan Tape Write` | `Left 5`, `Left 4`, `Left 3`, `Left 2`, `Left 1`, `Center`, `Right 1`, `Right 2`, `Right 3`, `Right 4`, `Right 5` |

### Speaker Mixer

The built-in speaker has its own enable switch and source mix.

| Item | Reported choices or constraints |
|---|---|
| `Speaker Enable` | `Disabled`, `Enabled` |
| `Vol UltiSid 1`, `Vol UltiSid 2`, `Vol Socket 1`, `Vol Socket 2`, `Vol Sampler L`, `Vol Sampler R`, `Vol Drive 1`, `Vol Drive 2`, `Vol Tape Read`, `Vol Tape Write` | `OFF`, `-42 dB`, `-36 dB`, `-30 dB`, `-27 dB`, `-24 dB`, `-18 dB`, `-17 dB`, `-16 dB`, `-15 dB`, `-14 dB`, `-13 dB`, `-12 dB`, `-11 dB`, `-10 dB`, `-9 dB`, `-8 dB`, `-7 dB`, `-6 dB`, `-5 dB`, `-4 dB`, `-3 dB`, `-2 dB`, `-1 dB`, `0 dB`, `+1 dB`, `+2 dB`, `+3 dB`, `+4 dB`, `+5 dB`, `+6 dB` |

### SID Sockets Configuration

Read-only candidates for hardware reporting. Leave electrical controls to setup.

| Item | Reported choices or constraints |
|---|---|
| `SID Socket 1`, `SID Socket 2` | `Disabled`, `Enabled` |
| `SID Detected Socket 1`, `SID Detected Socket 2` | `None`, `6581`, `8580`, `FPGASID`, `SwinSID Ultimate`, `ARMSID`, `ARM2SID`, `SidFx`, `FPGASID Dukestah`, `PDsid`, `SIDKick (Teensy)`, `SIDKick Pico` |
| `SID Socket 1 1K Ohm Resistor`, `SID Socket 2 1K Ohm Resistor` | `Off`, `On` |
| `SID Socket 1 Capacitors`, `SID Socket 2 Capacitors` | `470 pF`, `22 nF` |

### UltiSID Configuration

Possible advanced audio group after the mixer.

| Item | Reported choices or constraints |
|---|---|
| `UltiSID 1 Filter Curve`, `UltiSID 2 Filter Curve` | `8580 Lo`, `8580 Hi`, `6581`, `6581 Alt`, `U2 Low`, `U2 Mid`, `U2 High` |
| `UltiSID 1 Filter Resonance`, `UltiSID 2 Filter Resonance` | `Low`, `High` |
| `UltiSID 1 Combined Waveforms`, `UltiSID 2 Combined Waveforms` | `6581`, `8580` |
| `UltiSID 1 Digis Level`, `UltiSID 2 Digis Level` | `Off`, `Low`, `Medium`, `High` |

### SID Addressing

Address remapping can conflict with cartridges and I/O.

| Item | Reported choices or constraints |
|---|---|
| `SID Socket 1 Address`, `SID Socket 2 Address`, `UltiSID 1 Address`, `UltiSID 2 Address` | `Unmapped`, `$D400`, `$D420`, `$D440`, `$D460`, `$D480`, `$D4A0`, `$D4C0`, `$D4E0`, `$D500`, `$D520`, `$D540`, `$D560`, `$D580`, `$D5A0`, `$D5C0`, `$D5E0`, `$D600`, `$D620`, `$D640`, `$D660`, `$D680`, `$D6A0`, `$D6C0`, `$D6E0`, `$D700`, `$D720`, `$D740`, `$D760`, `$D780`, `$D7A0`, `$D7C0`, `$D7E0`, `$DE00`, `$DE20`, `$DE40`, `$DE60`, `$DE80`, `$DEA0`, `$DEC0`, `$DEE0`, `$DF00`, `$DF20`, `$DF40`, `$DF60`, `$DF80`, `$DFA0`, `$DFC0`, `$DFE0` |
| `Ext DualSID Range Split` | `Off`, `A5`, `A6`, `A7`, `A8`, `A9` |
| `UltiSID Range Split` | `Off`, `1/2 (A5)`, `1/2 (A6)`, `1/2 (A7)`, `1/2 (A8)`, `1/4 (A5,A6)`, `1/4 (A5,A8)`, `1/4 (A7,A8)` |
| `Paddle Override`, `Auto Address Mirroring` | `Disabled`, `Enabled` |

### U64 Specific Settings

Good source of user-facing controls. Keep timing and bus changes separate from input and display.

| Item | Reported choices or constraints |
|---|---|
| `C64U Model` | `BASIC Beige`, `Starlight Edition`, `Founders Edition` |
| `System Mode` | `PAL`, `NTSC`, `PAL-60`, `NTSC-50`, `PAL-60/L`, `NTSC-50/L` |
| `HDMI Scan Resolution` | `SD (480p/576p)`, `HD (720p)`, `FullHD (1080p)`, `PC 800 x 600`, `PC 1024 x 768`, `PC 1280 x 1024` |
| `Joystick Swapper` | `Normal`, `Swapped`, `WASD Port 2`, `WASD Port 1` |
| `Mouse Mode` | `Cursor`, `Mouse`, `Mouse + Cursor`, `Mouse + Wheel` |
| `Mouse Sensitivity`, `Mouse Wheel Sensitivity` | 1 to 16 |
| `Mouse Acceleration` | `Off`, `Adaptive` |
| `Mouse Wheel Direction` | `Normal`, `Reversed` |
| `Menu Mouse Navigation`, `UserPort Power Enable`, `HDMI Scan lines`, `SpeedDOS Parallel Cable`, `SID Player Autoconfig`, `Badline Timing`, `SuperCPU Detect (D0BC)`, `Wake On Wi-Fi` | `Disabled`, `Enabled` |
| `Palette Definition` | Presets |
| `Adjust Color Clock` | -100 to 100 displayed as `%d ppm` |
| `Analog Video Mode` | `CVBS + SVideo`, `RGB` |
| `Digital Video Mode` | `Auto`, `HDMI`, `DVI` |
| `Serial Bus Mode` | `All Connected`, `C64U <-> Internal`, `Ext. <-> Int.`, `C64U <-> External` |
| `Burst Mode Patch` | `Off`, `CIA1`, `CIA2` |
| `LED Select Top`, `LED Select Bot` | `On`, `Off`, `Drive A Pwr`, `DrvAPwr + DrvBPwr`, `Drive A Act`, `DrvAAct + DrvBAct`, `DrvAPwr ^ DrvAAct`, `USB Activity`, `Any Activity`, `!(DrvAAct)`, `!(DrvAAct+DrvBAct)`, `!(USB Act)`, `!(Any Act)`, `IRQ Line`, `!(IRQ Line)`, `Drive B Act` |
| `Allow Autoconfig uses UltiSid` | `No`, `Yes` |
| `Turbo Control` | `Off`, `Manual`, `C64U Turbo Registers`, `TurboEnable Bit` |
| `CPU Speed` | `1`, `2`, `3`, `4`, `6`, `8`, `10`, `12`, `14`, `16`, `20`, `24`, `32`, `40`, `48`, `64` |
| `Power On After Power Loss` | `Off`, `On`, `Last State` |

### C64 and Cartridge Settings

Report relevant hardware state. Changes here can remove the running shell or its UCI access.

| Item | Reported choices or constraints |
|---|---|
| `Cartridge`, `Kernal ROM`, `Basic ROM`, `Char ROM` | Presets |
| `Cartridge Preference` | `Auto`, `Internal`, `External`, `Manual` |
| `Bus Operation Mode` | `Quiet`, `Writes`, `Dynamic`, `Dyn. & Writes`, `Compatibility` |
| `Bus Sharing - ROMs`, `Bus Sharing - I/O1`, `Bus Sharing - I/O2`, `Bus Sharing - Interrupts` | `Internal`, `External`, `Both` |
| `Fast Reset`, `REU Preload`, `Map Ultimate Audio $DF20-DFFF`, `Command Interface` | `Disabled`, `Enabled` |
| `RAM Expansion Unit` | `Disabled`, `Enabled`, `GeoRAM Mode` |
| `REU Size` | `128 KB`, `256 KB`, `512 KB`, `1 MB`, `2 MB`, `4 MB`, `8 MB`, `16 MB` |
| `REU Preload Image` | No list or range |
| `REU Preload Offset` | `0 KB`, `128 KB`, `256 KB`, `512 KB`, `1 MB`, `2 MB`, `4 MB`, `8 MB`, `16 MB` |
| `DMA Load Mimics ID:` | 8 to 31 |

### SoftIEC Drive Settings

Changing or disabling this drive affects current paths.

| Item | Reported choices or constraints |
|---|---|
| `IEC Drive` | `UCI Only`, `Enabled`, `Disabled` |
| `Soft Drive Bus ID` | 8 to 30 |
| `Log Every Operation` | `Disabled`, `Enabled` |

### Printer Settings

Consider a separate printer group only if needed.

| Item | Reported choices or constraints |
|---|---|
| `IEC printer` | `Disabled`, `Enabled` |
| `Bus ID` | 4 to 5 |
| `Output file` | No list or range |
| `Output type` | `RAW`, `ASCII`, `PNG B&W`, `PNG COLOR` |
| `Ink density` | `Low`, `Medium`, `High`, `Squares` |
| `Page top margin (default is 5)` | 0 to 69 |
| `Page height (default is 60)` | 1 to 71 |
| `Emulation` | `Commodore MPS`, `Epson FX-80/JX-80`, `IBM Graphics Printer`, `IBM Proprinter` |
| `Commodore charset` | `USA/UK`, `Denmark`, `France/Italy`, `Germany`, `Spain`, `Sweden`, `Switzerland` |
| `Epson charset` | `Basic`, `USA`, `France`, `Germany`, `UK`, `Denmark I`, `Sweden`, `Italy`, `Spain`, `Japan`, `Norway`, `Denmark II` |
| `IBM table 2` | `International 1`, `International 2`, `Israel`, `Greece`, `Portugal`, `Spain` |

### Network Settings

Allowlist individual fields. Never print the password or expose it through command history.

| Item | Reported choices or constraints |
|---|---|
| `Host Name`, `Network Password`, `Log to Syslog Server`, `Time Server 1`, `Time Server 2`, `Time Server 3` | No list or range |
| `Unique ID` | Presets |
| `Ultimate Ident Service`, `Ultimate DMA Service`, `Telnet Remote Menu Service`, `FTP File Service`, `Web Remote Control Service`, `SNTP Enable` | `Disabled`, `Enabled` |
| `TimeZone` | `US Baker Island`, `America Samoa`, `Hawaii`, `French Polynesia`, `Aleutian Islands`, `Marquesas Islands`, `Alaska`, `Gambier Islands`, `Los Angeles`, `Pitcairn Islands`, `Denver, Colorado`, `Phoenix, Arizona`, `Chicago, Illinois`, `Mexico, C. America`, `Easter Island`, `New York`, `Colombia, Peru`, `Cuba`, `Venezuela, Caribbean`, `Atlantic Canada`, `Chile`, `Newfoundland`, `Argentina`, `St Pierre, Miquelon`, `Greenland`, `Fernando de Noronha`, `Cabo Verde`, `Azores`, `Iceland`, `UK`, `Ireland, Portugal`, `Western Europe`, `West Africa`, `Greece`, `South Africa`, `Eastern Europe`, `Egypt`, `Israel`, `Lebanon`, `Palestine`, `Moscow, Istanbul`, `Iran`, `Azerbaijan`, `Afghanistan`, `Pakistan`, `India`, `Nepal`, `Bangladesh`, `Myanmar`, `Indonesia`, `China`, `Western Australia`, `Eucla, Australia`, `Japan`, `Central Australia`, `Northern Territory`, `Eastern Australia`, `Queensland`, `Lord Howe Island`, `Solomon Islands`, `Norfolk Island`, `New Zealand`, `Fiji`, `Chatham Islands`, `Tonga`, `Christmas Island` |

### Ethernet Settings

Address changes can sever connectivity.

| Item | Reported choices or constraints |
|---|---|
| `Use DHCP` | `Disabled`, `Enabled` |
| `Static IP`, `Static Netmask`, `Static Gateway`, `Static DNS` | No list or range |

### WiFi settings

These names repeat the Ethernet settings. This list contains no Wi-Fi credential controls.

| Item | Reported choices or constraints |
|---|---|
| `Use DHCP` | `Disabled`, `Enabled` |
| `Static IP`, `Static Netmask`, `Static Gateway`, `Static DNS` | No list or range |

### Tape Settings

A small standalone choice.

| Item | Reported choices or constraints |
|---|---|
| `Tape Playback Rate` | `0.98 MHz (PAL)`, `1.02 MHz (NTSC)` |

### LED Strip Settings

Case strip. Compare the modes with keyboard lighting.

| Item | Reported choices or constraints |
|---|---|
| `LedStrip Mode` | `Off`, `Fixed Color`, `SID Music`, `Rainbow`, `Rainbow Sparkle`, `Sparkle`, `Default`, `Programmatic` |
| `LedStrip Auto SID Mode` | `Disabled`, `Enabled` |
| `LedStrip Pattern` | `SingleColor`, `Left to Right`, `Right to Left`, `Serpentine`, `Outward` |
| `LedStrip SID Select` | `UltiSID1-A`, `UltiSID1-B`, `UltiSID1-C`, `UltiSID1-D`, `UltiSID2-A`, `UltiSID2-B`, `UltiSID2-C`, `UltiSID2-D` |
| `Strip Intensity` | 0 to 31 |
| `Fixed Color` | `Red`, `Scarlet`, `Orange`, `Amber`, `Yellow`, `Lemon-Lime`, `Chartreuse`, `Lime`, `Green`, `Jade`, `Spring Green`, `Aquamarine`, `Cyan`, `Deep Sky Blue`, `Azure`, `Royal Blue`, `Blue`, `Indigo`, `Violet`, `Purple`, `Magenta`, `Fuchsia`, `Rose`, `Cerise`, `White` |
| `Color tint` | `Pure`, `Bright`, `Pastel`, `Whisper` |

### Keyboard Lighting

Use distinct aliases even though the firmware labels say LedStrip.

| Item | Reported choices or constraints |
|---|---|
| `LedStrip Mode` | `Off`, `Fixed Color`, `SID Music`, `Rainbow`, `Rainbow Sparkle`, `Default`, `Programmatic` |
| `LedStrip Auto SID Mode` | `Disabled`, `Enabled` |
| `LedStrip Pattern` | `Single Color`, `Left to Right`, `Right to Left`, `Outward`, `Circular` |
| `LedStrip SID Select` | `UltiSID1-A`, `UltiSID1-B`, `UltiSID1-C`, `UltiSID1-D`, `UltiSID2-A`, `UltiSID2-B`, `UltiSID2-C`, `UltiSID2-D` |
| `Strip Intensity` | 0 to 31 |
| `Fixed Color` | `Red`, `Scarlet`, `Orange`, `Amber`, `Yellow`, `Lemon-Lime`, `Chartreuse`, `Lime`, `Green`, `Jade`, `Spring Green`, `Aquamarine`, `Cyan`, `Deep Sky Blue`, `Azure`, `Royal Blue`, `Blue`, `Indigo`, `Violet`, `Purple`, `Magenta`, `Fuchsia`, `Rose`, `Cerise`, `White` |
| `Color tint` | `Pure`, `Bright`, `Pastel`, `Whisper` |

### Drive A Settings

These are drive configuration entries. Use live commands for immediate power control.

| Item | Reported choices or constraints |
|---|---|
| `Drive`, `Extra RAM` | `Disabled`, `Enabled` |
| `Drive Type` | `1541`, `1571`, `1581` |
| `Drive Bus ID` | 8 to 11 |
| `ROM for 1541 mode`, `ROM for 1571 mode`, `ROM for 1581 mode` | Presets |
| `Disk swap delay` | 1 to 10 displayed as `%d00 ms` |
| `Resets when C64 resets`, `Freezes in menu`, `GCR Save Align Tracks`, `Leave Menu on Mount` | `No`, `Yes` |
| `D64 Geos Copy Protection` | `none`, `Gaps`, `Track 36`, `Both` |
| `Track Twist` | 0 to 40 displayed as `%d00` |

### Drive B Settings

Same labels as A, a separate device.

| Item | Reported choices or constraints |
|---|---|
| `Drive`, `Extra RAM` | `Disabled`, `Enabled` |
| `Drive Type` | `1541`, `1571`, `1581` |
| `Drive Bus ID` | 8 to 11 |
| `ROM for 1541 mode`, `ROM for 1571 mode`, `ROM for 1581 mode` | Presets |
| `Disk swap delay` | 1 to 10 displayed as `%d00 ms` |
| `Resets when C64 resets`, `Freezes in menu`, `GCR Save Align Tracks`, `Leave Menu on Mount` | `No`, `Yes` |
| `D64 Geos Copy Protection` | `none`, `Gaps`, `Track 36`, `Both` |
| `Track Twist` | 0 to 40 displayed as `%d00` |

### Data Streams

Stream destinations and debug mode. Starting and stopping are separate operations.

| Item | Reported choices or constraints |
|---|---|
| `Stream VIC to`, `Stream Audio to`, `Stream Debug to` | No list or range |
| `Debug Stream Mode` | `6510 Only`, `VIC Only`, `6510 & VIC`, `1541 Only`, `6510 & 1541`, `6510 w/IEC`, `6510 & VIC w/IEC` |

### Modem Settings

I/O mapping can conflict with the cartridge.

| Item | Reported choices or constraints |
|---|---|
| `Modem Interface` | `ACIA / SwiftLink` |
| `ACIA (6551) Mapping` | `Off`, `DE00/IRQ`, `DE00/NMI`, `DF00/IRQ`, `DF00/NMI`, `DF80/IRQ`, `DF80/NMI` |
| `Hardware Mode` | `SwiftLink` |
| `Listening Port`, `Modem Offline Text`, `Modem Connect Text`, `Modem Busy Text` | No list or range |
| `Do RING sequence (incoming)`, `Drop connection on DTR low`, `RTS Handshake (Rx)`, `Automatic Rx Pushback`, `Set Socket Opt TCP_NODELAY` | `Disabled`, `Enabled` |
| `CTS Behavior`, `DCD Behavior`, `DSR Behavior` | `Active (Low)`, `Active when connected`, `Inactive when connected`, `Inactive (High)`, `Act. when connecting`, `Inact. when connecting` |
| `Loop Delay` | 1 to 20 displayed as `%d0 ms` |

### User Interface Settings

These control the Ultimate menu and temporary storage.

| Item | Reported choices or constraints |
|---|---|
| `Interface Type` | `Freeze`, `Overlay on HDMI` |
| `Navigation Style` | `Quick Search`, `WASD Cursors` |
| `Color Scheme` | `Commodore Blue`, `Ultimate Black`, `Commodore 1`, `Commodore 2`, `Commodore 3`, `C128 Style` |
| `Auto Save Config` | `No`, `Ask`, `Yes` |
| `Ulticopy Uses disk name`, `Temp Auto Cleanup`, `Temp Subfolders` | `Disabled`, `Enabled` |
| `Filename overflow squeeze` | `None`, `Beginning`, `Middle`, `End` |
