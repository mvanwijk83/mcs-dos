        .include "mcsdos.inc"
        staged start, choose, 0, 0

; STAGE displays the prefix only. STAGE with any argument loads the rest.
choose: callptr DOSCONWRITE, progress
        lda DOSPREARGC
        cmp #2
        lda #DOSLOADSHORT
        adc #0
        rts

start:  lda base+11
        cmp base+16
        bne full
        lda base+12
        cmp base+17
        bne full
        callptr DOSWRITE, brief
        rts
full:   callptr DOSWRITE, detail
        rts
progress: .byte "Selecting image",13,0
brief:    .byte "Short image",13,0
prefix_end:
detail:   .byte "Full image",13,0
image_end:
