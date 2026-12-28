; Entry points of a PSID file: the payload is loaded at $1000 (psid.ld), init starts the tune built in
; (tune_data, see tools/music.py cmd_sid). The play routine is music_frame, called 50 times a second.

    .section .psid.load,"ax",@progbits
    .globl __psid_load
__psid_load:
    rts

    .text
    .globl psid_init
psid_init:
    lda #<tune_data
    ldx #>tune_data
    jsr music_start
    rts
