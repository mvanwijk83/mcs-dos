        .include "mcsdos.inc"
        native start, 0
start:  jsr nested
        lda #99                 ; unreachable
        rts
nested: callptr DOSWRITE, message
        ldx #37
        lda #DOSEXIT
        jsr DOSAPI
        rts
message:
        .byte "Leaving via EXIT",13,0
image_end:
