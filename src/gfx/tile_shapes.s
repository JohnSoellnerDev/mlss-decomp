@ Shapes in a picture made of tiles: 4 bits per pixel, `stride` tiles side by side, one tile row after
@ the other. battle/battle_screen.c copies the whole block to RAM (tile_shape_routines up to
@ tile_shape_routines_end) and uses tile_run_copy and tile_rect_fill; nothing calls the other three.
@
@ In a word of a tile the leftmost pixel is in the lowest bits. A `pattern` is a word of eight pixels, for
@ a plain area eight times the colour.

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ TILE_SIZE, 32
	.equ TILE_BITS, 28               @ the bits of a bit offset that lie inside one word of a tile

@ tile_hline(tiles, stride, y, x0, x1, pattern): a horizontal line from x0 to x1 - 1, or the other way
@ round, cut off at the edges of the picture.
@   r0 = word, r1 = all ones, r3 = pattern, r4 = bits from the start of that word to the end of the line
	.globl tile_shape_routines
tile_shape_routines:
	arm_func_start tile_hline
	ldr r12, [sp]
	cmp r3, r12                      @ x0 <= x1
	eorgt r12, r12, r3
	eorgt r3, r3, r12
	eorgt r12, r12, r3
	cmp r3, r1, lsl #3
	bxge lr
	lsls r12, r12, #2                @ from here on in bits
	bxle lr
	push {r4, r5}
	bic r4, r2, #7
	mul r4, r1, r4
	and r2, r2, #7
	add r2, r2, r4
	cmp r12, r1, lsl #5
	lslgt r12, r1, #5
	lsls r3, r3, #2
	movlt r3, #0
	bic r4, r3, #TILE_BITS
	add r2, r2, r4, lsr #2
	sub r4, r12, r4
	mvn r1, #0
	ldr r5, [r0, r2, lsl #2]!
	and r12, r3, #TILE_BITS
	ldr r3, [sp, #12]
	bic r2, r5, r1, lsl r12
	orr r2, r2, r3, lsl r12
	cmp r4, #32
	bgt .Lhline_more
	and r5, r5, r1, lsl r4           @ the line ends in the word it starts in
	bic r2, r2, r1, lsl r4
	orr r2, r2, r5
	str r2, [r0]
	pop {r4, r5}
	bx lr
.Lhline_more:
	sub r4, r4, #32
	str r2, [r0], #TILE_SIZE
.Lhline_word:
	subs r4, r4, #32
	strgt r3, [r0], #TILE_SIZE
	bgt .Lhline_word
	rsb r4, r4, #0
	ldr r2, [r0]
	bic r2, r2, r1, lsr r4
	orr r2, r2, r3, lsr r4
	str r2, [r0]
	pop {r4, r5}
	bx lr
	func_end tile_hline

@ tile_vline(tiles, stride, x, y0, y1, colour): a vertical line from y0 to y1 - 1, or the other way
@ round. Not cut off, and y0 must not be y1.
@   r0 = word, r1 = stride - 1, r2 = bit offset of the pixel in it, r3 = pixels left, r5 = colour
	arm_func_start tile_vline
	ldr r12, [sp]
	cmp r3, r12
	eorgt r12, r12, r3
	eorgt r3, r3, r12
	eorgt r12, r12, r3
	push {r4, r5}
	bic r4, r3, #7
	mul r4, r1, r4
	add r0, r0, r4, lsl #2
	and r4, r3, #7
	add r0, r0, r4, lsl #2
	bic r4, r2, #7
	add r0, r0, r4, lsl #2
	and r2, r2, #7
	lsl r2, r2, #2
	sub r3, r12, r3
	mov r4, #0xf
	ldr r5, [sp, #12]
	sub r1, r1, #1
.Lvline_pixel:
	ldr r12, [r0]
	bic r12, r12, r4, lsl r2
	orr r12, r12, r5, lsl r2
	str r12, [r0], #4
	ands r12, r0, #TILE_SIZE - 4     @ behind the tile: on to the one below
	addeq r0, r0, r1, lsl #5
	subs r3, r3, #1
	bne .Lvline_pixel
	pop {r4, r5}
	bx lr
	func_end tile_vline

@ tile_pixel(tiles, stride, y, x, colour): one pixel, unless it is left or right of the picture.
	arm_func_start tile_pixel
	cmp r3, r1, lsl #3
	bxge lr
	lsls r3, r3, #2
	bxlt lr
	bic r12, r2, #7
	mul r12, r1, r12
	and r2, r2, #7
	add r2, r2, r12
	bic r12, r3, #TILE_BITS
	add r2, r2, r12, lsr #2
	ldr r2, [r0, r2, lsl #2]!
	and r12, r3, #TILE_BITS
	mov r1, #0xf
	ldr r3, [sp]
	bic r2, r2, r1, lsl r12
	orr r2, r2, r3, lsl r12
	str r2, [r0]
	bx lr
	func_end tile_pixel

@ tile_run_copy(line, stride, x, length, pixels, pixelsX): copies `length` pixels from position pixelsX
@ of a plain row of pixels to position x of a line of the picture, cut off at its edges. `line` is
@ the word of the line in the leftmost tile.
@   r0 = word in the picture, r1 = word of the pixels, r3 = end of the run, in bits from the start of r0,
@   r4 = how far the pixels move up in the words, r5 = whole words left, r6 = the word being put together
	arm_func_start tile_run_copy
	cmn r2, r3
	rsbsgt r2, r2, r1, lsl #3
	bxle lr                          @ all of it is outside
	push {r4, r5, r6}
	ldr r4, [sp, #16]
	rsbs r2, r2, r1, lsl #3          @ x again
	addmi r3, r3, r2
	submi r4, r4, r2
	movmi r2, #0
	rsb r5, r2, r1, lsl #3
	cmp r3, r5
	movgt r3, r5
	ldr r1, [sp, #12]
	lsl r2, r2, #2                   @ from here on in bits
	lsr r5, r2, #5
	ldr r6, [r0, r5, lsl #5]!
	and r2, r2, #TILE_BITS
	lsl r4, r4, #2
	lsr r5, r4, #5
	ldr r12, [r1, r5, lsl #2]!
	and r4, r4, #TILE_BITS
	add r3, r2, r3, lsl #2
	rsb r5, r2, #32                  @ first word: what is left of the run stays
	lsl r6, r6, r5
	lsr r6, r6, r5
	lsr r12, r12, r4
	orr r6, r6, r12, lsl r2
	subs r4, r2, r4
	addmi r4, r4, #32
	ldrmi r12, [r1, #4]!
	orrmi r6, r6, r12, lsl r4
	lsrs r5, r3, #5
	and r3, r3, #TILE_BITS
	beq .Lrun_last_word
	rsb r2, r4, #32
.Lrun_word:
	str r6, [r0], #TILE_SIZE
	ldr r6, [r1]
	lsr r6, r6, r2
	ldr r12, [r1, #4]!
	orr r6, r6, r12, lsl r4
	subs r5, r5, #1
	bgt .Lrun_word
.Lrun_last_word:
	ldr r12, [r0]                    @ last word: what is right of the run stays
	rsb r2, r3, #32
	lsl r6, r6, r2
	lsr r6, r6, r2
	lsr r12, r12, r3
	orr r6, r6, r12, lsl r3
	str r6, [r0]
	pop {r4, r5, r6}
	bx lr
	func_end tile_run_copy

@ One line of the rectangle, from the right to the left, for the tile rows it fills in part.
	.macro fill_line
	mov r12, r6
	ldr r10, [r0, r12]
	bic r10, r10, r8, lsr r4
	orr r10, r10, lr, lsr r4
	str r10, [r0, r12]
	subs r12, r12, #TILE_SIZE
	beq 2f
1:
	str lr, [r0, r12]
	subs r12, r12, #TILE_SIZE
	bne 1b
2:
	ldr r10, [r0]
	bic r10, r10, r8, lsl r2
	orr r10, r10, lr, lsl r2
	str r10, [r0], #4
	.endm

@ The eight lines of a tile at the left or right side; `shift` takes the pixels outside out of the mask.
	.macro fill_side_tile shift
	.rept 2
	ldm r0, {r3, r10, r11, r12}
	.irp line, r3, r10, r11, r12
	bic \line, \line, r8, \shift
	orr \line, \line, lr, \shift
	.endr
	stmia r0!, {r3, r10, r11, r12}
	.endr
	.endm

@ tile_rect_fill(tiles, stride, x0, y0, x1, y1, pattern): fills the pixels x0 to x1 - 1 of the lines y0 to
@ y1 - 1. The edges have to be in different tiles, x0 and x1 as well as y0 and y1, and nothing is
@ cut off.
@   r0 = word, r2 = left side: shift of the mask and the pattern, r4 = the same for the right side,
@   r5 = y1, r6 = from the leftmost tile to the rightmost one in bytes, r7 = from behind the rightmost
@   tile to the leftmost one in the next tile row, r8 = all ones, r9 = the last tile row, lr = pattern
	arm_func_start tile_rect_fill
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	ldr r4, [sp, #36]
	ldr r5, [sp, #40]
	ldr lr, [sp, #44]
	bic r10, r2, #7
	bic r12, r3, #7
	bic r6, r4, #7
	bic r11, r5, #7
	sub r6, r6, r10
	mul r12, r1, r12
	add r12, r12, r10
	mul r11, r1, r11
	add r9, r0, r11, lsl #2
	add r0, r0, r12, lsl #2
	and r2, r2, #7
	lsl r2, r2, #2
	and r4, r4, #7
	rsb r4, r4, #8
	lsl r4, r4, #2
	lsl r6, r6, #2
	rsb r7, r6, r1, lsl #5
	sub r7, r7, #TILE_SIZE
	mvn r8, #0

	ands r10, r3, #7                 @ the lines above the first whole tile row
	beq .Lrect_tile_row
	add r0, r0, r10, lsl #2
.Lrect_top_line:
	fill_line
	tst r0, #TILE_SIZE - 4
	bne .Lrect_top_line
	add r0, r0, r1, lsl #5
	sub r0, r0, #TILE_SIZE
	cmp r0, r9
	bhs .Lrect_bottom

.Lrect_tile_row:
	fill_side_tile "lsl r2"
	mov r12, r6
	subs r12, r12, #TILE_SIZE
	beq .Lrect_right_tile
.Lrect_tile:
	.rept 8
	str lr, [r0], #4
	.endr
	subs r12, r12, #TILE_SIZE
	bne .Lrect_tile
.Lrect_right_tile:
	fill_side_tile "lsr r4"
	add r0, r0, r7
	cmp r0, r9
	blo .Lrect_tile_row

.Lrect_bottom:                           @ the lines below the last whole one
	ands r5, r5, #7
	beq .Lrect_done
.Lrect_bottom_line:
	fill_line
	subs r5, r5, #1
	bne .Lrect_bottom_line
.Lrect_done:
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end tile_rect_fill
	.globl tile_shape_routines_end
tile_shape_routines_end:
