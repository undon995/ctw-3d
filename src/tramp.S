    .set noreorder
    .section .text.tramp,"ax"
original_:
    .word 0x27BDFE50, 0xAFB00194       # the two instructions the jump replaces
    j 0x088559B4
    nop
# The game keeps its stack on multiples of 16 and stores 16-byte vectors there. Our compiler only keeps multiples of 8,
# and a real PSP stops dead on a crooked vector store (emulators do not mind). So every call into the game goes through here.
aligned:                               # $t9 = where to
    move $t8, $sp
    addiu $sp, $sp, -16
    ins $sp, $zero, 0, 4               # in one step: an interrupt must never see half a stack pointer
    sw $t8, 0($sp)
    sw $ra, 4($sp)
    jalr $t9
    nop
    lw $ra, 4($sp)
    lw $sp, 0($sp)
    jr $ra
    nop
    .macro GATE name, to
    .globl \name
\name:
    lui $t9, %hi(\to)
    j aligned
    addiu $t9, $t9, %lo(\to)
    .endm
    GATE original, original_
    GATE game_upload, 0x089B1AFC
    GATE game_finish, 0x089E1824
    GATE game_bind, 0x08A88AE0
    GATE game_visible, 0x089E06E4
    GATE game_cuts, 0x08A616FC
    GATE game_cutter, 0x089E0720
    GATE game_sin, 0x08838540
    GATE game_peek, 0x08B35374
    GATE game_colour, 0x08A8DF20
    .globl tilt_site
tilt_site:                             # hand over the animation being drawn as well
    j tilt
    move $a2, $s8
