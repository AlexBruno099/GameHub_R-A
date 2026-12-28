/* SPDX-License-Identifier: 0BSD */
/* Nintendo DS homebrew fixture for direct boot. Both CPUs use ARM state. */
.syntax unified
.arch armv4t
.arm
.section .rom, "a", %progbits

.equ ARM9_RAM, 0x02000000
.equ ARM7_RAM, 0x03800000
.equ REG_DISPCNT_A, 0x04000000
.equ REG_DISPCNT_B, 0x04001000
.equ REG_VCOUNT, 0x04000006
.equ REG_VRAMCNT_A, 0x04000240
.equ REG_POWCNT1, 0x04000304
.equ REG_HALTCNT, 0x04000301
.equ PALETTE_B, 0x05000400
.equ VRAM_A, 0x06800000
.equ SCREEN_WIDTH, 256
.equ SCREEN_HEIGHT, 192
.equ RED, 0x001f
.equ GREEN, 0x03e0
.equ BLUE, 0x7c00

rom_start:
    .ascii "GAMEHUB TEST"
    .ascii "####"
    .org 0x20
    .word arm9_start - rom_start, ARM9_RAM, ARM9_RAM, arm9_end - arm9_start
    .word arm7_start - rom_start, ARM7_RAM, ARM7_RAM, arm7_end - arm7_start
    .org 0x80
    .word rom_used_end - rom_start, arm9_start - rom_start
    /* The logo area is zero-filled. The packer writes both header CRCs. */

    /* Keep the bare ARM9 program outside the cartridge's boot-block range. */
    .org 0x8000
arm9_start:
    /* Power both LCD engines and place engine A on the physical top screen. */
    ldr r0, =REG_POWCNT1
    ldr r1, =0x8203
    strh r1, [r0]
    ldr r0, =REG_VRAMCNT_A
    mov r1, #0x80
    strb r1, [r0]

    ldr r0, =PALETTE_B
    ldr r1, =BLUE
    strh r1, [r0]
    ldr r0, =REG_DISPCNT_B
    mov r1, #0x10000             @ graphics, backdrop only
    str r1, [r0]

    ldr r0, =VRAM_A
    mov r1, #RED
    ldr r2, =(SCREEN_WIDTH * SCREEN_HEIGHT)
fill_top:
    strh r1, [r0], #2
    subs r2, r2, #1
    bne fill_top
    ldr r0, =REG_DISPCNT_A
    mov r1, #0x20000             @ display VRAM bank A
    str r1, [r0]

    ldr r4, =REG_VCOUNT
    mov r5, #0
wait_visible:
    ldrh r0, [r4]
    cmp r0, #SCREEN_HEIGHT
    bhs wait_visible
wait_vblank:
    ldrh r0, [r4]
    cmp r0, #SCREEN_HEIGHT
    blo wait_vblank
    add r5, r5, #1
    tst r5, #31
    bne wait_visible

    /* Change a 16 x 16 patch in VBlank. Bit 5 flips every 32 VBlanks. */
    tst r5, #32
    ldrne r1, =GREEN
    moveq r1, #RED
    ldr r0, =VRAM_A
    mov r3, #16
patch_row:
    mov r2, #16
patch_pixel:
    strh r1, [r0], #2
    subs r2, r2, #1
    bne patch_pixel
    add r0, r0, #((SCREEN_WIDTH - 16) * 2)
    subs r3, r3, #1
    bne patch_row
    b wait_visible
    .ltorg
arm9_end:

    .balign 0x200
arm7_start:
    ldr r0, =REG_HALTCNT
    mov r1, #0x80
arm7_idle:
    strb r1, [r0]
    b arm7_idle
    .ltorg
arm7_end:

    .balign 0x200
rom_used_end:
    .org 0x20000
