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
DOSGETENV       = $20
DOSGETCOUNTRY   = $21
DOSGETDATETIME  = $22
DOSGETDRIVE     = $23
DOSGETCWD       = $24
DOSGETPROGRAM   = $25
DOSRESOLVEPATH  = $26
DOSTRUENAME     = $27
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

.macro callptr service, address
        ldx #<address
        ldy #>address
        lda #service
        jsr DOSAPI
.endmacro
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
