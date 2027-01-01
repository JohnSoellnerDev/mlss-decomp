@ BIOS calls (hand-written assembly in the original): the part of the SDK's libagbsyscall that this
@ program uses, see src/agb/libagbsyscall.s for what each of them does.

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

	thumb_func_start huff_uncomp
	svc #0x13
	bx lr
	func_end huff_uncomp

	thumb_func_start register_ram_reset
	svc #1
	bx lr
	func_end register_ram_reset
