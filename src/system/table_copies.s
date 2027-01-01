@ Three ways to copy a small table to RAM; nothing calls them. They look like trials of the
@ copying loops in the routines around them.

	.include "asm/macros.inc"
	.syntax unified

	.comm test_tile_copy, 32
	.comm test_colours_copy, 16

	.text

@ Byte by byte.
	arm_func_start table_copy_bytes
	push {r4, r5, r6, r7, r8, r9, r10, r11}
	ldr r0, =gTestColours
	ldr r1, =test_colours_copy
	mov r2, #16
.Lcopy_byte:
	ldrb r3, [r0], #1
	strb r3, [r1], #1
	subs r2, r2, #1
	bne .Lcopy_byte
	pop {r4, r5, r6, r7, r8, r9, r10, r11}
	bx lr
	.ltorg
	func_end table_copy_bytes

@ The same table in one go.
	arm_func_start table_copy_words
	ldr r0, =gTestColours
	ldm r0, {r1, r2, r3, r12}
	ldr r0, =test_colours_copy
	stm r0, {r1, r2, r3, r12}
	bx lr
	.ltorg
	func_end table_copy_words

@ Eight words, with colour 8 added to the four pixels on the left.
	arm_func_start tile_copy_or_8888
	ldr r0, =gTestTile
	ldr r1, =test_tile_copy
	ldr r12, =0x8888
	mov r3, #32
.Lcopy_word:
	ldr r2, [r0], #4
	subs r3, r3, #4
	orr r2, r2, r12
	str r2, [r1], #4
	bne .Lcopy_word
	bx lr
	.ltorg
	func_end tile_copy_or_8888
