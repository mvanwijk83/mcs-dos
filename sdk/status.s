; ca65 assembly. See README.md for the two build commands.
        .word $8000
base:
        jmp start
        .byte $4d,$43,$53,$44
        .byte 1,0,0,0          ; format 1, no API required, no flags
        .word image_end-base
        .word memory_end-base
        .byte 0
start:
        lda #42
        rts
image_end:
memory_end:
