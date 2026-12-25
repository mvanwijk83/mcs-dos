; ca65 helpers for the MCS-DOS 1.0 API. Text uses mixed-case PETSCII.
DOSAPI          = $09fc
DOSEXIT         = $00
DOSGETVERSION   = $01
DOSGETAPI       = $02
DOSGETCMDLINE   = $03
DOSGETARGC      = $04
DOSGETARG       = $05
DOSGETMEM       = $06
DOSABORTCHECK   = $07
DOSPUTCHAR      = $10
DOSWRITE        = $11
DOSWRITEBUF     = $12
DOSNEWLINE      = $13
DOSCONWRITE     = $14
DOSISREDIRECTED = $15
DOSCLS          = $16
DOSGETVIEWPORT  = $17 ; returns X=top, Y=height
DOSSETVIEWPORT  = $18 ; X=top, Y=height
DOSGETENV       = $20
DOSGETCOUNTRY   = $21
DOSGETDATETIME  = $22
DOSGETDRIVE     = $23
DOSGETCWD       = $24
DOSGETPROGRAM   = $25
DOSRESOLVEPATH  = $26
DOSTRUENAME     = $27
; X/Y -> logical drive byte, destination word
DOSGETDRIVEINFO = $28
DOSGETDISKFREE  = $29
; X/Y -> name pointer, value pointer. Empty value removes a variable.
DOSSETENV       = $2a
; X/Y -> upper IEC address (0 defaults to 15), mask pointer
DOSGETDRIVES    = $2b
DOSGETBOOTDATETIME = $2c
DOSDRIVELEN     = 5
DOSDRIVELOGICAL = 0
DOSDRIVEDEVICE  = 1
DOSDRIVEMODEL   = 2
DOSDRIVEFS      = 3
DOSDRIVEFLAGS   = 4
DOSFREELEN      = 7
DOSFREEFLAGS    = 0
DOSFREEBLOCKS   = 1
DOSFREEBYTES    = 3
DOSMODEL_UNKNOWN = 0
DOSMODEL_1541 = 1
DOSMODEL_1571 = 2
DOSMODEL_1581 = 3
DOSMODEL_1541II = 4
DOSMODEL_1570 = 5
DOSMODEL_CMDHD = 6
DOSMODEL_CMDFD = 7
DOSMODEL_SOFTIEC = 8
DOSMODEL_SD2IEC = 9
DOSMODEL_SOFTIECPART = 10
DOSFS_UNKNOWN = 0
DOSFS_NATIVE = 1
DOSFS_1541 = 2
DOSFS_1571 = 3
DOSFS_1581 = 4
DOSFS_HOST = 5
DOSFS_CART = 6
DOSFS_ROOT = 7
DOSVOL_FILES = 1
DOSVOL_DIRS = 2
DOSVOL_BLOCKS = 4
DOSVOL_BYTES = 8
DOSVOL_ALIAS = 16
DOSVOL_IMAGE = 32
DOSFREE_BLOCKS = 1
DOSFREE_BYTES = 2
DOSPATHSIZE     = 131

.repeat 26, i
        .charmap $41+i, $c1+i
        .charmap $61+i, $41+i
.endrepeat

; Define image_end just past initialized data. Reserve any BSS with the
; second argument, which adds to the minimum without padding the file.
.macro native entry, bss
        .word $8000
base:   jmp entry
        .byte $4d,$43,$53,$44, 1,1,0,0
        .word image_end-base, image_end-base+bss
        .byte 0
.endmacro

; A staged COM defines prefix_end before deferred bytes, image_end after.
; The selector runs with channel 2 open. Return a DOSLOAD value in A.
DOSLOADSHORT = 0
DOSLOADFULL  = 1
DOSPREARGV   = $c39c
DOSPREARGC   = $c39e
.macro staged entry, selector, initial_bss, full_bss
        .word $8000
base:   jmp entry
        .byte $4d,$43,$53,$44, 1,1,0,1
        .word image_end-base, image_end-base+full_bss
        .byte 0
        .word prefix_end-base, prefix_end-base+initial_bss, selector
        .assert entry >= base+22 .and entry < prefix_end, error, "entry outside prefix"
        .assert selector >= base+22 .and selector < prefix_end, error, "selector outside prefix"
        .assert prefix_end < image_end, error, "empty deferred section"
        .assert prefix_end+initial_bss <= image_end+full_bss, error, "invalid staged sizes"
.endmacro

.macro callptr service, address
        ldx #<address
        ldy #>address
        lda #service
        jsr DOSAPI
.endmacro
DOSKEEP         = $30
DOSFINDTSR      = $31
DOSREMOVETSR    = $32
DOSCALLTSR      = $33
DOSKEEPVIEWPORT = $34 ; KEEP including interval, followed by top and height
DOSKEEPMOVE     = $35 ; KEEP incl. interval, top/height (0,0 for none),
                     ; .word pointer offsets table, .byte count, required
DOSINIT         = $01
DOSPROMPT       = $02
DOSTIMER        = $04
DOSIDLE         = $08
DOSKEY          = $10
DOSMESSAGE      = $20
DOSFILEIO       = $40
DOSREQUESTIO    = $40
DOSINVOKE       = $80
DOSHANDLED      = 0
DOSBADARGS      = $fd
DOSTERMINATE    = $fe
DOSPASSTHROUGH  = $ff
DOSINVARGV      = $c39c   ; pointer to array of PETSCII string pointers
DOSINVARGC      = $c39e   ; includes command name
DOSKEYIO        = $c39c   ; write DOSREQUESTIO when consuming a shortcut
DOSKEYSCAN      = $c39d
DOSKEYFLAGS     = $c39e
DOSKEYEMPTY     = $80
DOSMSGPTR       = $c39c
DOSMSGLEN       = $c39e
DOSFOPEN        = $40
DOSFREAD        = $41
DOSFWRITE       = $42
DOSFCLOSE       = $43
DOSFSTAT        = $44
DOSFABORT       = $45
DOSGETFILEERROR = $46
DOSPRINTFILEERROR = $47
DOSFTELL        = $48
DOSFSEEK        = $49
DOSFINDFIRST    = $4a
DOSFINDNEXT     = $4b
DOSFINDCLOSE    = $4c
DOSFDELETE      = $4d
DOSFRENAME      = $4e
DOSMKDIR        = $4f
DOSRMDIR        = $50
DOSFCOPY        = $51
DOSFSETATTR     = $52
DOSFSETTIME     = $53
; Path pointer, offset word, records pointer, capacity byte, flags (0 or DOSPAGEKEEP). X=count.
DOSREADDIR      = $54
DOSPAGEKEEP     = 1  ; permit host cursor reuse between consecutive pages
; Destination pointer, capacity, error code
DOSGETERRORTEXT = $55
; FDELETE, RMDIR: X/Y points directly to the name. Others point to
; a path word followed by the fields below (little-endian).
; FRENAME: destination word. MKDIR: 1581 sector count word or zero.
; FCOPY: destination word and DOSCREATE/DOSREPLACE byte.
; FSETATTR: lock byte (0/1). FSETTIME: seven inline date/time bytes.
; TELL/SEEK handle byte + absolute offset dword (out/in).
; FIRST pattern word, result word. NEXT X/Y=result. FINDCLOSE no args.
DOSFINDLEN      = 21
DOSFINDNAME     = 0
DOSFINDTYPE     = 17
DOSFINDFLAGS    = 18
DOSFINDBLOCKS   = 19
; OPEN path word, mode, type. READ/WRITE handle, buffer word, count word.
; STAT path word, record word. CLOSE/ABORT X=handle.
DOSREAD          = 0
DOSCREATE        = 1
DOSREPLACE       = 2
DOSAPPEND        = 3
DOSAUTO          = 0
DOSDEL           = 0
DOSSEQ           = 16
DOSPRG           = 17
DOSUSR           = 18
DOSREL           = 19
DOSDIR           = 20
DOSCBM           = 21
DOSREADONLY      = 1
DOSEXACT         = 2
DOSDATED         = 4
DOSDIRECTORY     = 8
DOSSTATLEN       = 15
DOSERRORLEN      = 5
DOSOK            = 0
DOSINVALID       = 1
DOSBADHANDLE     = 2
DOSMISSING       = 3
DOSBADPATH       = 4
DOSEXISTS        = 5
DOSBADTYPE       = 6
DOSDENIED        = 7
DOSBUSY          = 8
DOSUNSUPPORTED   = 9
DOSNODEVICE      = 10
DOSFULL          = 11
DOSREADERR       = 12
DOSWRITEERR      = 13
DOSPUBLISH       = 14
DOSEND           = 15
DOSRANGE         = 16
DOSSTATTYPE      = 0
DOSSTATFLAGS     = 1
DOSSTATBLOCKS    = 2
DOSSTATBYTES     = 4
DOSSTATTIME      = 8
DOSERRCODE       = 0
DOSERRDEVICE     = 1
DOSERRSTATUS     = 2
DOSERRTRACK      = 3
DOSERRSECTOR     = 4
