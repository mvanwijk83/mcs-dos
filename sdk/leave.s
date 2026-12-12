        .include "mcsdos.inc"
        native start, 0
start:  jsr nested
        lda #99                 ; unreachable
        rts
nested: callptr MCS_WRITE, message
        ldx #37
        lda #MCS_EXIT
        jsr MCSAPI
        rts
message:
        .byte "Leaving via EXIT",13,0
image_end:
