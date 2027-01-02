@ Draws tiles at any pixel of a picture made of tiles: 4 bits per pixel, `stride` tiles side by side, one
@ tile row after the other. The frames of the text windows are drawn with it (text/text_system.cpp);
@ text/text_routines.cpp copies the whole block to RAM, tile_draw up to tile_draw_routines_end
@ (gTileDrawRoutines).
@
@ A tile that does not lie on the grid is spread over two tiles of the picture. They are not mixed with
@ what is there: the pixels of both that the tile does not cover become 0. Every routine draws
@ eight lines and steps on to the next tile row of the picture where a line ends one.
@
@ All take (picture, tile, x, y, stride, ...); the arguments from `stride` on are on the stack.

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ TILE_SIZE, 32
	.equ TILE_LINE, 4                @ bytes of a line of a tile

	.equ ARG_STRIDE, 9 * 4           @ from sp, with r4-r11 and lr pushed
	.equ ARG_5, 10 * 4
	.equ ARG_6, 11 * 4

@ One line of the tile, shifted, into the tile at r0 and the one on its right.
	.macro draw_line dest:vararg
	ldr r6, [r1], #TILE_LINE
	lsr lr, r6, r10
	str lr, [r0, #TILE_SIZE]
	lsl lr, r6, r2
	str lr, \dest
	.endm

@ tile_draw(picture, tile, x, y, stride): one tile.
@   r0 = line in the picture, r1 = line of the tile, r2 = shift to the right, r3 = lines left in the tile row of
@   the picture, r4 = words from the end of a tile to the one below it, r7 = 7, r10 = 32 - r2
	arm_func_start tile_draw
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	mov r7, #7
	ldr r4, [sp, #ARG_STRIDE]
	bic lr, r3, #7
	mul lr, r4, lr
	bic r10, r2, #7
	add lr, lr, r10
	and r10, r3, #7
	add lr, lr, r10
	add r0, r0, lr, lsl #2
	and r2, r2, #7
	lsl r2, r2, #2
	rsb r10, r2, #32
	rsb r4, r7, r4, lsl #3
	sub r4, r4, #1
	draw_line [r0], #TILE_LINE
	bics r3, r7, r3
	addeq r0, r0, r4, lsl #2
	.rept 6
	draw_line [r0], #TILE_LINE
	subs r3, r3, #1
	addeq r0, r0, r4, lsl #2
	.endr
	draw_line [r0]
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end tile_draw

@ The same line of up to three tiles; r6 carries the pixels over to the next tile. The jump leaves out a
@ block of four instructions for each tile less than three (r11). pc is two instructions ahead, so
@ the one after the jump is never reached.
	.macro draw_row_line
	mov r6, #0
	add pc, pc, r11, lsl #4
	sub pc, pc, #4
	.rept 3
	ldr r8, [r1], #TILE_SIZE
	orr r6, r6, r8, lsl r2
	str r6, [r0], #TILE_SIZE
	lsr r6, r8, r10
	.endr
	.endm

@ tile_draw_row(picture, tiles, x, y, stride, count): one to three tiles side by side.
@   r0 = line in the picture, r1 = line of the first tile, r2 = shift, r3 = lines left in the tile row of the
@   picture, r5 = back from behind the last tile to the next line of the first one, r9 = -r5, r10 = 32 - r2,
@   r11 = 3 - count, lr = bytes from the end of a tile to the one below it
	arm_func_start tile_draw_row
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	mov r7, #7
	mov r12, #TILE_SIZE
	mvn r8, #0
	ldr r4, [sp, #ARG_STRIDE]
	bic lr, r3, #7
	mul lr, r4, lr
	bic r11, r2, #7
	add lr, lr, r11
	and r11, r3, #7
	add lr, lr, r11
	add r0, r0, lr, lsl #2
	and r2, r2, #7
	lsl r2, r2, #2
	rsb r10, r2, #32
	ldr r9, [sp, #ARG_5]
	mov r11, #3
	sub r11, r11, r9
	lsl r5, r9, #5
	rsb lr, r12, r4, lsl #5
	sub r5, r5, #TILE_LINE
	mul r9, r5, r8
	draw_row_line
	str r6, [r0]
	sub r0, r0, r5
	sub r1, r1, r5
	bics r3, r7, r3
	addeq r0, r0, lr
	.rept 6
	draw_row_line
	str r6, [r0], r9
	sub r1, r1, r5
	subs r3, r3, #1
	addeq r0, r0, lr
	.endr
	draw_row_line
	str r6, [r0]
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end tile_draw_row

@ One line of the pattern: every tile of it is written `count` times, n tiles apart. The first tile
@ is needed again at the end, for the left part of the last column.
	.macro draw_pattern_line
1:
	ldr lr, [r1], #TILE_SIZE
	orr r7, r7, lr, lsl r8
	mov r12, r6
2:
	str r7, [r0], r10
	subs r12, r12, #1
	bne 2b
	lsr r7, lr, r2
	sub r0, r0, r5
	subs r11, r11, #1
	bne 1b
	subs r12, r6, #1
	beq 4f
	orr r7, r7, r9, lsl r8
3:
	str r7, [r0], r10
	subs r12, r12, #1
	bne 3b
4:
	.endm

@ tile_row_repeat_right(picture, tiles, x, y, stride, n, count): a pattern of n tiles side by side, `count`
@ times. It fills the n * count - 1 whole tiles from the one with x on; x & 7 only moves the pattern in
@ them, whose first tile begins x & 7 pixels behind the start of the tile left of it. n has to be at
@ least 2.
@   r0 = line in the picture, r1 = line of the tiles, r2 = 32 - r8, r3 = lines left in the tile row of the
@   picture, r4 = stride (later - 1), r5 = back to the next tile of the pattern, r6 = count, r7 = pixels carried
@   over, r8 = shift, r9 = line of the first tile, r10 = bytes of n tiles, r11 = tiles left, r12 = repeats left
	arm_func_start tile_row_repeat_right
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	ldr r4, [sp, #ARG_STRIDE]
	bic lr, r3, #7
	mul lr, r4, lr
	bic r12, r2, #7
	add lr, lr, r12
	and r12, r3, #7
	add lr, lr, r12
	add r0, r0, lr, lsl #2
	and r2, r2, #7
	lsl r8, r2, #2
	rsb r2, r8, #32
	ldr r6, [sp, #ARG_6]
	ldr r9, [r1], #TILE_SIZE
	ldr r11, [sp, #ARG_5]
	lsr r7, r9, r2
	lsl r10, r11, #5
	sub r11, r11, #1
	mul r5, r10, r6
	sub r5, r5, #TILE_SIZE
	draw_pattern_line
	mul lr, r10, r6
	sub lr, lr, #TILE_SIZE + TILE_LINE
	sub r0, r0, lr
	sub r1, r1, r10
	sub r4, r4, #1
	add r1, r1, #TILE_LINE
	mov lr, #7
	bics r3, lr, r3
	addeq r0, r0, r4, lsl #5
	.rept 6
	ldr r9, [r1], #TILE_SIZE
	ldr r11, [sp, #ARG_5]
	lsr r7, r9, r2
	sub r11, r11, #1
	draw_pattern_line
	mul lr, r10, r6
	sub lr, lr, #TILE_SIZE + TILE_LINE
	sub r0, r0, lr
	sub r1, r1, r10
	add r1, r1, #TILE_LINE
	subs r3, r3, #1
	addeq r0, r0, r4, lsl #5
	.endr
	ldr r9, [r1], #TILE_SIZE
	ldr r11, [sp, #ARG_5]
	lsr r7, r9, r2
	sub r11, r11, #1
	draw_pattern_line
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end tile_row_repeat_right

@ The line of the tile into `count` tiles, from the right one to the left one.
	.macro repeat_line_right offset
	ldr r6, [r1], #TILE_LINE
1:
	str r6, [r0, \offset]
	subs \offset, \offset, #TILE_SIZE
	bpl 1b
	.endm

@ tile_repeat_right(picture, tile, x, y, stride, count): the same tile `count` times side by side. They lie
@ on the grid: x & 7 does not matter.
@   r0 = line in the picture, r1 = line of the tile, r3 = lines left in the tile row of the picture, r7 = 7,
@   r8 = offset of the rightmost tile, r9 = offset of a tile, r11 = words from the last line of a tile to
@   the one below it
	arm_func_start tile_repeat_right
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	mov r7, #7
	ldr r4, [sp, #ARG_STRIDE]
	ldr r5, [sp, #ARG_5]
	bic r10, r3, r7
	mul r10, r4, r10
	bic r8, r2, r7
	add r10, r10, r8
	and r8, r3, r7
	add r10, r10, r8
	add r0, r0, r10, lsl #2
	rsb r11, r7, r4, lsl #3
	lsl r8, r5, #5
	sub r8, r8, #TILE_SIZE
	mov r9, r8
	repeat_line_right r9
	mov r9, r8
	bics r3, r7, r3
	addne r0, r0, #TILE_LINE
	addeq r0, r0, r11, lsl #2
	.rept 5
	repeat_line_right r9
	mov r9, r8
	subs r3, r3, #1
	addne r0, r0, #TILE_LINE
	addeq r0, r0, r11, lsl #2
	.endr
	repeat_line_right r9
	subs r3, r3, #1
	addne r0, r0, #TILE_LINE
	addeq r0, r0, r11, lsl #2
	repeat_line_right r8
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end tile_repeat_right

@ The line of the tile, shifted, into `count` tile rows.
	.macro repeat_line_down
	ldr r5, [sp, #ARG_5]
	ldr r6, [r1], #TILE_LINE
	mov r11, r0
	lsl lr, r6, r2
	lsr r6, r6, r9
1:
	str r6, [r11, #TILE_SIZE]
	str lr, [r11], r8
	subs r5, r5, #1
	bne 1b
	.endm

@ tile_repeat_down(picture, tile, x, y, stride, count): the same tile `count` times one below the other.
@   r0 = line in the picture, r1 = line of the tile, r2 = shift, r3 = lines left in the tile row of the picture,
@   r5 = repeats left, r7 = 7, r8 = bytes of a tile row, r9 = 32 - r2, r12 = from the last line of a tile to the
@   one below it
	arm_func_start tile_repeat_down
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	mov r7, #7
	ldr r4, [sp, #ARG_STRIDE]
	bic r12, r3, #7
	mul r12, r4, r12
	bic lr, r2, #7
	add r12, r12, lr
	and lr, r3, #7
	add r12, r12, lr
	add r0, r0, r12, lsl #2
	and r2, r2, #7
	lsl r2, r2, #2
	rsb r9, r2, #32
	lsl r8, r4, #5
	sub r12, r8, #TILE_SIZE - TILE_LINE
	repeat_line_down
	bics r3, r7, r3
	addne r0, r0, #TILE_LINE
	addeq r0, r0, r12
	.rept 6
	repeat_line_down
	subs r3, r3, #1
	addne r0, r0, #TILE_LINE
	addeq r0, r0, r12
	.endr
	repeat_line_down
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end tile_repeat_down

@ tile_column_repeat_down(picture, tiles, x, y, stride, n, count): a pattern of n tiles one below the other,
@ `count` times.
@   r0 = line in the picture, r1 = line of the tiles, r2 = shift, r3 = lines left in the tile row of the picture
@   (its lowest three bits), r4 = from the last line of a tile to the one below it, r5 = lines left, r6 = repeats
@   left, r8 = 32 - r2, r9 = bytes of n tile rows
	arm_func_start tile_column_repeat_down
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	ldr r4, [sp, #ARG_STRIDE]
	mov r11, #7
	bic r12, r3, #7
	mul r12, r4, r12
	bic lr, r2, #7
	add r12, r12, lr
	and lr, r3, #7
	add r12, r12, lr
	add r0, r0, r12, lsl #2
	and r2, r2, #7
	lsl r2, r2, #2
	rsb r8, r2, #32
	ldr r5, [sp, #ARG_5]
	lsl r9, r5, #5
	lsl r5, r5, #3
	mul r9, r4, r9
	lsl r4, r4, #5
	sub r4, r4, #TILE_SIZE - TILE_LINE
	bics r3, r11, r3
.Lcolumn_line:
	ldr r6, [sp, #ARG_6]
	ldr r7, [r1], #TILE_LINE
	lsr lr, r7, r8
	mov r12, r6
	lsl r7, r7, r2
	mov r10, r0
.Lcolumn_repeat:
	str lr, [r10, #TILE_SIZE]
	str r7, [r10], r9
	subs r6, r6, #1
	bne .Lcolumn_repeat
	tst r3, #7
	addne r0, r0, #TILE_LINE
	addeq r0, r0, r4
	sub r3, r3, #1
	subs r5, r5, #1
	bne .Lcolumn_line
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end tile_column_repeat_down
	.globl tile_draw_routines_end
tile_draw_routines_end:
