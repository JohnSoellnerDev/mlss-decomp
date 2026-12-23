@ BIOS calls (hand-written assembly in the original): the part of the SDK's libagbsyscall that Mario
@ Bros. uses, see src/agb/libagbsyscall.s for what each of them does.

	.include "asm/macros.inc"
	.syntax unified
	.text

	thumb_func_start cpu_fast_set
	svc #0xc
	bx lr
	func_end cpu_fast_set

	thumb_func_start cpu_set
	svc #0xb
	bx lr
	func_end cpu_set

@ BIOS 0x13 HuffUnComp: unpacks Huffman-coded data (r0 source, r1 destination).
	thumb_func_start huff_uncomp
	svc #0x13
	bx lr
	func_end huff_uncomp

@ BIOS 0x12 LZ77UnCompVram: unpacks LZ77 data into VRAM, a halfword at a time (r0 source, r1
@ destination).
	thumb_func_start lz77_uncomp_vram
	svc #0x12
	bx lr
	func_end lz77_uncomp_vram

@ BIOS 0x25 MultiBoot: sends a program to the consoles at the link cable (r0 parameters, r1 = 1:
@ multi-player mode).
	thumb_func_start multi_boot
	movs r1, #1
	svc #0x25
	bx lr
	func_end multi_boot

	thumb_func_start register_ram_reset
	svc #1
	bx lr
	func_end register_ram_reset

	thumb_func_start sound_bias_off
	movs r0, #0
	svc #0x19
	bx lr
	func_end sound_bias_off

	thumb_func_start sound_bias_on
	movs r0, #1
	svc #0x19
	bx lr
	func_end sound_bias_on

	thumb_func_start soft_reset
	ldr r3, =0x04000208
	movs r2, #0
	strb r2, [r3]
	ldr r3, =0x03007FFA
	movs r2, #0
	strb r2, [r3]
	subs r3, #0xfa
	mov sp, r3
	svc #1
	svc #0
	.pool
	func_end soft_reset
