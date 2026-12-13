; Benchmark-only replacement for krnio_read on the validated IEC body.
; Standard CHKIN/CHRIN/READST/CLRCHN. The caller checks length and EOF.
; Use Oscar64's volatile argument registers for pointer and remaining count.
        .org $0334
ptr     = $0f
left    = $11
result  = $1b
        ldx $0e
        jsr $ffc6
        bcs failed
next:   jsr $ffcf
        ldy #0
        sta (ptr),y
        inc ptr
        bne status
        inc ptr+1
status: jsr $ffb7
        bne ended
        lda left
        bne low
        dec left+1
low:    dec left
        lda left
        ora left+1
        bne next
        beq done
ended:  cmp #$40
        bne failed
done:   jsr $ffcc
        sec
        lda ptr
        sbc #$10
        sta result
        lda ptr+1
        sbc #$80
        sta result+1
        rts
failed: jsr $ffcc
        lda #$ff
        sta result
        sta result+1
        rts
