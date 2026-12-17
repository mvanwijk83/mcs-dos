        .include "mcsdos.inc"
        cmp #DOSINIT
        bne message
        stx owner
        lda #0
        sta count
        rts
message:
        lda DOSMSGLEN
        cmp #1
        bne fail
        lda DOSMSGPTR
        sta $02
        lda DOSMSGPTR+1
        sta $03
        tya
        clc
        adc count
        sta count
        ldy #0
        lda owner
        sta ($02),y
        lda count
        rts
fail:   lda #255
        rts
owner:  .byte 0
count:  .byte 0
