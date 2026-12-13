        .include "mcsdos.inc"
        native start, 128
start:  callptr DOSGETCMDLINE, buffer
        bcs done
        callptr DOSWRITE, prefix
        callptr DOSWRITE, buffer
        callptr DOSWRITE, suffix
done:   rts
prefix: .byte "Tail=[",0
suffix: .byte "]",13,0
image_end:
buffer = image_end
