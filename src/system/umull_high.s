@ The high word of a 64-bit product. It lies right behind the glyph routines, whose copy in RAM ends in front of
@ it (glyph_routines_end); this one always runs in ROM.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ r0 = the high word of the unsigned 64-bit product r0 * r1. Thumb code reaches it through the
@ veneer rand_below.
	arm_func_start umull_high
	umull r2, r0, r1, r0
	bx lr
	func_end umull_high
