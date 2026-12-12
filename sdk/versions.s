        .include "mcsdos.inc"
        native start, 0
start:  lda #MCS_GETVERSION
        jsr MCSAPI
        bcs done
        jsr format
        callptr MCS_WRITE, system
        lda #MCS_GETAPI
        jsr MCSAPI
        bcs done
        jsr format
        callptr MCS_WRITE, api
done:   rts

; Both version pairs use binary components. Format each as decimal.
format: tya
        pha
        txa
        ldy #0
        jsr decimal
        lda #'.'
        sta digits,y
        iny
        pla
        jsr decimal
        lda #0
        sta digits,y
        callptr MCS_WRITE, digits
        rts
decimal:
        ldx #0
ten:    cmp #10
        bcc units
        sbc #10
        inx
        bne ten
units:  cpx #0
        beq digit
        pha
        txa
        jsr decimal
        pla
digit:  ora #$30
        sta digits,y
        iny
        rts
system: .byte " MCS-DOS",13,0
api:    .byte " API",13,0
digits: .res 8,0
image_end:
