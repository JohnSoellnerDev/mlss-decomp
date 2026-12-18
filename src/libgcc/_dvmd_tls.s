@ libgcc's __div0 (lib1thumb.asm, hand-written assembly in the original): the division-by-zero
@ hook.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ Called on a division by zero; does nothing.
	thumb_func_start __div0
	mov pc, lr
	func_end __div0

	.align 2, 0
