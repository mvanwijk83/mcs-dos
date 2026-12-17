        .include "mcsdos.inc"
        native start, 0
start:  callptr DOSKEEP, request
        rts
request:
        .include "atsr.inc"
image_end:
