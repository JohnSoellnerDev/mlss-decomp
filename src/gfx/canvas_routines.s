@ The two routines of the canvas (gfx/canvas.cpp) that go through all of it each frame. The
@ constructor of Canvas copies each into a heap block of its own.

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ CANVAS_HEIGHT, 160          @ and it is 256 pixels wide, 4 bits each
	.equ HALF_BITMAP, CANVAS_HEIGHT / 2 * 128
	.equ TILE_SIZE, 32
	.equ TILE_ROW_SHIFT, 10          @ 32 tiles
	.equ EMPTY_SPAN, 0x80007fff      @ from 0x7FFF to -0x8000

@ canvas_clear_spans_arm(spans): makes the span of every line of the canvas empty.
	arm_func_start canvas_clear_spans_arm
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	ldr r1, =EMPTY_SPAN
	mov r2, r1
	mov r3, r1
	mov r4, r1
	mov r5, r1
	mov r6, r2
	mov r7, r3
	mov r8, r4
	mov r9, r5
	mov r10, r6
	mov r11, r7
	mov r12, r8
	mov lr, r9
	.rept CANVAS_HEIGHT / 13
	stmia r0!, {r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
	.endr
	stmia r0!, {r1, r2, r3, r4}
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	.ltorg
	func_end canvas_clear_spans_arm
	.globl canvas_clear_spans_arm_end
canvas_clear_spans_arm_end:

@ Copies words from the bitmap (at `line`) to the same row of the next tiles (at `tile`).
	.macro line_to_tiles line, tile, words:vararg
	ldm \line!, {\words}
	.irp word, \words
	str \word, [\tile], #TILE_SIZE
	.endr
	.endm

@ canvas_make_tiles_arm(bitmap, tiles): puts the bitmap, which has its lines one after the other,
@ into tiles. Two lines at a time, one of the upper and one of the lower half.
@   r0, r2 = the two lines, r1, r3 = where they go, r4 = tiles, lr = y
	arm_func_start canvas_make_tiles_arm
	push {r4, r5, r6, r7, r8, r9, r10, lr}
	add r2, r0, #HALF_BITMAP
	mov r4, r1
	mov lr, #0
.Lnext_line:
	lsr r5, lr, #3
	mov r6, lr
	add r1, r4, r5, lsl #TILE_ROW_SHIFT
	and r6, r6, #7
	add r1, r1, r6, lsl #2
	add r3, r1, #HALF_BITMAP
	.rept 4
	line_to_tiles r0, r1, r5, r6, r7, r8, r9, r10, r12
	line_to_tiles r2, r3, r5, r6, r7, r8, r9, r10, r12
	.endr
	line_to_tiles r0, r1, r5, r6, r7, r8
	line_to_tiles r2, r3, r5, r6, r7, r8
	add lr, lr, #1
	cmp lr, #CANVAS_HEIGHT / 2
	blt .Lnext_line
	pop {r4, r5, r6, r7, r8, r9, r10, lr}
	bx lr
	func_end canvas_make_tiles_arm
	.globl canvas_make_tiles_arm_end
canvas_make_tiles_arm_end:
