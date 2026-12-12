        .include "mcsdos.inc"
        native start, 0
start:  stx $02
        sty $03
        lda #MCS_GETMEM
        jsr MCSAPI
        bcs fail
        cpx $02
        bne fail
        cpy $03
        bne fail
        tya
        ldy #0
        jsr hexbyte
        lda $02
        jsr hexbyte
        callptr MCS_WRITE, message
        rts
fail:   lda #1
        rts
hexbyte:
        pha
        lsr
        lsr
        lsr
        lsr
        jsr nibble
        pla
        and #15
nibble: tax
        lda hex,x
        sta digits,y
        iny
        rts
hex:    .byte "0123456789ABCDEF"
message:.byte "Exclusive limit $"
digits: .byte "0000",13,0
image_end:
