@ The last ARM routine of the IWRAM overlay block (iwram_overlay, still ROM data in front of it;
@ text_printer.c copies the block into IWRAM): hand-written assembly in the original.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ r0 = the high word of the unsigned 64-bit product r0 * r1. Thumb code reaches it through the
@ veneer rand_below.
	arm_func_start thunk_set_r0_91_jump
	umull r2, r0, r1, r0
	bx lr
	func_end thunk_set_r0_91_jump
