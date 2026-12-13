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
DOSGETDRIVE     = $23
DOSGETCWD       = $24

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
