; ca65 helpers for the MCS-DOS 1.0 API. Text uses mixed-case PETSCII.
MCSAPI         = $09fc
MCS_EXIT       = $00
MCS_GETVERSION = $01
MCS_GETAPI     = $02
MCS_GETCMDLINE = $03
MCS_GETMEM     = $06
MCS_WRITE      = $11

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
        jsr MCSAPI
.endmacro
