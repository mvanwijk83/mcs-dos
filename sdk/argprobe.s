; API 1.0 request validation. Invoke with exactly one argument, TEST.
        .include "mcsdos.inc"
        native start, 0
start:  lda #DOSGETARGC
        jsr DOSAPI
        cpx #2
        bne usage
        callptr DOSGETARG, request
        bcc fail                 ; four characters still need a terminator
        cmp #1
        bne fail
        lda text
        cmp #$55
        bne fail
        inc request+2
        callptr DOSGETARG, request
        bcs fail
        cpx #4
        bne fail
        lda text+4
        bne fail
        inc request+3
        callptr DOSGETARG, request
        bcc fail
        cmp #2
        bne fail
        callptr DOSGETCWD, $ffff
        bcc fail
        callptr DOSGETENV, badname
        bcc fail
        cmp #1
        bne fail
        callptr DOSWRITE, text
        callptr DOSWRITE, passed
        lda #0
        rts
fail:   lda #1
        rts
usage:  callptr DOSWRITE, hint
        lda #2
        rts
request: .word text
        .byte 4,1
badname: .word text
        .byte 5
        .word $7fff
text:   .byte $55,$55,$55,$55,$55
passed: .byte " argument checks passed",13,0
hint:   .byte "Try ARGPROBE.EXE TEST",13,0
image_end:
