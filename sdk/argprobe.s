; API 1.1 request validation. Invoke with exactly one argument, TEST.
        .include "mcsdos.inc"
        native start, 0, 1
start:  lda #MCS_GETARGC
        jsr MCSAPI
        cpx #2
        bne usage
        callptr MCS_GETARG, request
        bcc fail                 ; four characters still need a terminator
        cmp #1
        bne fail
        lda text
        cmp #$55
        bne fail
        inc request+2
        callptr MCS_GETARG, request
        bcs fail
        cpx #4
        bne fail
        lda text+4
        bne fail
        inc request+3
        callptr MCS_GETARG, request
        bcc fail
        cmp #2
        bne fail
        callptr MCS_GETCWD, $ffff
        bcc fail
        callptr MCS_GETENV, badname
        bcc fail
        cmp #1
        bne fail
        callptr MCS_WRITE, text
        callptr MCS_WRITE, passed
        lda #0
        rts
fail:   lda #1
        rts
usage:  callptr MCS_WRITE, hint
        lda #2
        rts
request: .word text
        .byte 4,1
badname: .word text
        .byte 5
        .word $7fff
text:   .byte $55,$55,$55,$55,$55
passed: .byte " argument checks passed",13,0
hint:   .byte "Try ARGPROBE.COM TEST",13,0
image_end:
