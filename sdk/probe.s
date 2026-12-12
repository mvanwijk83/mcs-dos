; Check that calls preserve application zero page and never cross the limit.
        .include "mcsdos.inc"
        native start, 0
start:  stx $02
        sty $03
        lda #$55
        sta $23
        sta $24
        lda #$fe
        jsr MCSAPI
        bcc fail
        cmp #$ff
        bne fail
        callptr MCS_WRITE, $7fff
        bcc fail
        cmp #1
        bne fail
        ; Put a nonzero byte at limit-1. Neither a string read nor a
        ; nonempty command tail fits there. The failed copy must be atomic.
        lda $02
        bne low
        dec $03
low:    dec $02
        ldy #0
        lda #$55
        sta ($02),y
        ldx $02
        ldy $03
        lda #MCS_WRITE
        jsr MCSAPI
        bcc fail
        ldx $02
        ldy $03
        lda #MCS_GETCMDLINE
        jsr MCSAPI
        bcc usage
        ldy #0
        lda ($02),y
        cmp #$55
        bne fail
        callptr MCS_WRITE, passed
        lda $23
        cmp #$55
        bne fail
        cmp $24
        bne fail
        lda #0
        rts
usage:  callptr MCS_WRITE, hint
        lda #2
        rts
fail:   lda #1
        rts
passed: .byte "Probe passed",13,0
hint:   .byte "Try PROBE.COM TEST",13,0
image_end:
