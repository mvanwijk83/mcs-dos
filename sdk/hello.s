        .include "mcsdos.inc"
        native start, 0
start:  callptr MCS_WRITE, greeting
        rts
greeting:
        .byte "Hello from MCS-DOS!",13,0
image_end:
