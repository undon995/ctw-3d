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
    GATE io_open, 0x08B350E4
    GATE io_seek, 0x08B350EC
    GATE io_read, 0x08B35094
    GATE io_close, 0x08B350A4
    GATE mem_alloc, 0x08B35154
    GATE mem_head, 0x08B35164
    GATE mem_free, 0x08B35174
    GATE cache_out, 0x08B352EC
    GATE mem_total, 0x08B3516C
    GATE game_turns, 0x088CFBF0
    GATE wait_refresh, 0x08B35364
    GATE wait_us, 0x08B3526C
    GATE game_unlock, 0x08A75558
    GATE game_copy, 0x0890D87C
    GATE game_copied_a, 0x08A77650
    GATE game_copied_b, 0x08A9C884
    GATE io_write, 0x08B35084
    GATE game_signal, 0x0890E4A8
#ifdef SHOWFPS
    .globl probes
probes:                                # one entry of two instructions for every call that is timed
    .set n, 0
    .rept 64
    j probe
    ori $t9, $zero, n
    .set n, n+1
    .endr
probe:
    lui $t8, %hi(probe_keep)
    addiu $t8, $t8, %lo(probe_keep)
    sw $ra, 0($t8)
    sw $a0, 4($t8)
    sw $a1, 8($t8)
    sw $a2, 12($t8)
    sw $a3, 16($t8)
    sw $t0, 20($t8)
    sw $t1, 24($t8)
    sw $t2, 28($t8)
    sw $t3, 32($t8)
    swc1 $f12, 36($t8)
    swc1 $f13, 40($t8)
    swc1 $f14, 44($t8)
    swc1 $f15, 48($t8)
    swc1 $f16, 52($t8)
    swc1 $f17, 56($t8)
    jal probe_in
    move $a0, $t9
    lui $t8, %hi(probe_keep)
    addiu $t8, $t8, %lo(probe_keep)
    lw $a0, 4($t8)
    lw $a1, 8($t8)
    lw $a2, 12($t8)
    lw $a3, 16($t8)
    lw $t0, 20($t8)
    lw $t1, 24($t8)
    lw $t2, 28($t8)
    lw $t3, 32($t8)
    lwc1 $f12, 36($t8)
    lwc1 $f13, 40($t8)
    lwc1 $f14, 44($t8)
    lwc1 $f15, 48($t8)
    lwc1 $f16, 52($t8)
    jalr $v0
    lwc1 $f17, 56($t8)
    lui $t8, %hi(probe_keep)
    addiu $t8, $t8, %lo(probe_keep)
    sw $v0, 4($t8)
    sw $v1, 8($t8)
    jal probe_out
    swc1 $f0, 12($t8)
    lui $t8, %hi(probe_keep)
    addiu $t8, $t8, %lo(probe_keep)
    lw $ra, 0($t8)
    lw $v0, 4($t8)
    lw $v1, 8($t8)
    jr $ra
    lwc1 $f0, 12($t8)
    .balign 16
probe_keep: .space 64
#endif
    GATE send_list, 0x08B353A4
    GATE game_drawn, 0x0890E4F8
    GATE power_fast, 0x08B35624
    GATE game_step, 0x088D14E0
    GATE game_scene, 0x089F04D4
    GATE game_lens, 0x088526AC
    GATE game_show, 0x088D1EC0
    GATE game_time, 0x08B352A4
    GATE game_move, 0x0887A1C4
    GATE game_shadow, 0x08AB7BB8
    GATE game_place, 0x08946194
    GATE game_shown, 0x0899A874
    GATE game_flash, 0x08967130
    GATE game_scaled, 0x08AA3D24
    GATE game_picture, 0x089F72CC
    GATE game_draw, 0x089450DC
    GATE game_bind, 0x08A88AE0
    GATE game_visible, 0x089E06E4
    GATE game_cuts, 0x08A616FC
    GATE game_cutter, 0x089E0720
    GATE game_sin, 0x08838540
    GATE game_peek, 0x08B35374
    GATE game_colour, 0x08A8DF20
    .globl drop_site
drop_site:                             # hand over which pickup it is as well
    j dropped
    move $a2, $s0
    .globl last_look
last_look:                             # a person is about to be drawn. s3 = leave a flat picture of them behind for good
    addiu $sp, $sp, -16
    sw $ra, 0($sp)
    jal dying
    nop
    lui $s3, %hi(stamp)
    lw $s3, %lo(stamp)($s3)
    lw $ra, 0($sp)
    jr $ra
    addiu $sp, $sp, 16
    .globl tilt_site
tilt_site:                             # hand over the animation being drawn as well
    j tilt
    move $a2, $s8
