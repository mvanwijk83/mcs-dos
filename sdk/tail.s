        .include "mcsdos.inc"
        native start, 128
start:  callptr MCS_GETCMDLINE, buffer
        bcs done
        callptr MCS_WRITE, prefix
        callptr MCS_WRITE, buffer
        callptr MCS_WRITE, suffix
done:   rts
prefix: .byte "Tail=[",0
suffix: .byte "]",13,0
image_end:
buffer = image_end
