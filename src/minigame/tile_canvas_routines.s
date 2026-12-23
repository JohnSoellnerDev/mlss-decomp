@ Draws on a canvas of 16x16 tiles (128x128 pixels, 4 bits each), one tile row after the other: rectangles,
@ dots, lines and filled polygons. tile_canvas_init copies the block to RAM (tile_canvas_routines up to
@ tile_canvas_routines_end), and minigame/tile_canvas.c calls it there. It has to run in RAM: the
@ polygon routines keep two variables between their code (first_row, last_row).
@
@ The routines that C calls take (tiles, ..., colour). Those that only the others call have the tiles
@ in r0, the colour in r2, the point in r4 and r5 and the mask of the colour in r12.

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ CANVAS_SIZE, 128            @ in both directions
	.equ TILE_SIZE, 32
	.equ TILE_LINE, 4
	.equ TILE_ROW_SHIFT, 9           @ 16 tiles
	.equ NEXT_TILE_ROW, (1 << TILE_ROW_SHIFT) - TILE_SIZE  @ from behind a tile to the one below it

@ colour = the colour in all eight pixels of a word
	.macro spread_colour colour, source
	and \colour, \source, #15
	add \colour, \colour, \colour, lsl #4
	add \colour, \colour, \colour, lsl #8
	add \colour, \colour, \colour, lsl #16
	.endm

@ address += the line of the tile the row `y` is in
	.macro add_row address, y, temp
	and \temp, \y, #7
	add \address, \address, \temp, lsl #2
	lsr \temp, \y, #3
	add \address, \address, \temp, lsl #TILE_ROW_SHIFT
	.endm

@ Puts the pixels `pixels` (0 outside the mask) into the word at `address`, which moves on by `step`.
	.macro merge word, address, mask, pixels, step
	ldr \word, \address
	bic \word, \word, \mask
	orr \word, \word, \pixels
	.ifb \step
	str \word, \address
	.else
	str \word, \address, \step
	.endif
	.endm

@ fill_rect_4bpp_clip(tiles, rect, colour): fills the rectangle between two corners (x, y, x, y in any order),
@ both included, as far as it is on the canvas. First the tiles on the left that it covers in part, then the
@ whole ones, then those on the right.
@   r0 = word, r2 = colour, r3 = mask, r4 = left, r5 = top, r6 = right, r7 = rows - 1, r11 = whole tiles, r12 = all ones
	.globl tile_canvas_routines
tile_canvas_routines:
	arm_func_start fill_rect_4bpp_clip
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	spread_colour r2, r2
	mvn r12, #0
	ldm r1, {r4, r5, r6, r7}
	cmp r6, r4
	movmi r8, r6
	movmi r6, r4
	movmi r4, r8
	cmp r7, r5
	movmi r8, r7
	movmi r7, r5
	movmi r5, r8
	cmp r4, #CANVAS_SIZE
	bpl .Lrect_done
	cmp r5, #CANVAS_SIZE
	bpl .Lrect_done
	cmp r6, #0
	bmi .Lrect_done
	cmp r7, #0
	bmi .Lrect_done
	cmp r4, #0
	movmi r4, #0
	cmp r5, #0
	movmi r5, #0
	cmp r6, #CANVAS_SIZE
	movpl r6, #CANVAS_SIZE - 1
	cmp r7, #CANVAS_SIZE
	movpl r7, #CANVAS_SIZE - 1
	sub r7, r7, r5
	add_row r0, r5, r8
	bic r8, r4, #7
	add r0, r0, r8, lsl #2
	bic r9, r6, #7
	cmp r8, r9
	bne .Lrect_wide

	and r8, r4, #7                   @ all in one column of tiles
	lsl r8, r8, #2
	lsl r9, r12, r8
	and r8, r6, #7
	rsb r8, r8, #7
	lsl r8, r8, #2
	lsr r3, r12, r8
	and r3, r3, r9
	and r2, r2, r3
.Lrect_narrow_row:
	merge r8, [r0], r3, r2, #TILE_LINE
	add r5, r5, #1
	tst r5, #7
	addeq r0, r0, #NEXT_TILE_ROW
	subs r7, r7, #1
	bpl .Lrect_narrow_row
	b .Lrect_done

.Lrect_wide:
	ands r11, r4, #7
	beq .Lrect_whole_tiles
	lsl r11, r11, #2
	lsl r3, r12, r11
	and r11, r2, r3
	mov r1, r0
	mov r8, r5
	mov r9, r7
.Lrect_left_row:
	merge r10, [r1], r3, r11, #TILE_LINE
	add r8, r8, #1
	tst r8, #7
	addeq r1, r1, #NEXT_TILE_ROW
	subs r9, r9, #1
	bpl .Lrect_left_row
	add r0, r0, #TILE_SIZE

.Lrect_whole_tiles:
	add r10, r4, #7
	lsr r10, r10, #3
	add r11, r6, #1
	lsr r11, r11, #3
	subs r11, r11, r10
	beq .Lrect_right_tiles
	mov r1, r0
	mov r8, r5
	mov r9, r7
.Lrect_whole_row:
	mov r3, r1
	rsb r10, r11, #CANVAS_SIZE / 8
	lsl r10, r10, #2
	add pc, pc, r10                  @ to the last r11 of the stores; pc is two instructions ahead
	nop
	.rept CANVAS_SIZE / 8
	str r2, [r3], #TILE_SIZE
	.endr
	add r8, r8, #1
	tst r8, #7
	addeq r1, r1, #NEXT_TILE_ROW + TILE_LINE
	addne r1, r1, #TILE_LINE
	subs r9, r9, #1
	bpl .Lrect_whole_row
	add r0, r0, r11, lsl #5

.Lrect_right_tiles:
	and r11, r6, #7
	rsbs r11, r11, #7
	beq .Lrect_done
	lsl r11, r11, #2
	lsr r3, r12, r11
	and r11, r2, r3
.Lrect_right_row:
	merge r10, [r0], r3, r11, #TILE_LINE
	add r5, r5, #1
	tst r5, #7
	addeq r0, r0, #NEXT_TILE_ROW
	subs r7, r7, #1
	bpl .Lrect_right_row
.Lrect_done:
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end fill_rect_4bpp_clip

@ For the dots: r0 = word of the pixel (r4, r5), r3 = its bits, r11 = x of the tile
	.macro find_pixel
	add_row r0, r5, r6
	bic r11, r4, #7
	add r0, r0, r11, lsl #2
	and r3, r4, #7
	lsl r3, r3, #2
	.endm

@ r7 = mask from the left side of the dot on, r8 = mask up to its right side, r6 = x of that side
	.macro dot_masks width
	lsl r7, r12, r3
	add r6, r4, #\width - 1
	and r3, r6, #7
	rsb r3, r3, #7
	lsl r3, r3, #2
	lsr r8, r12, r3
	.endm

@ step = from the word of the row r5 to that of the next row
	.macro next_row_step step
	add r5, r5, #1
	tst r5, #7
	moveq \step, #NEXT_TILE_ROW + TILE_LINE
	movne \step, #TILE_LINE
	.endm

@ A row of a dot that lies in two tiles
	.macro split_dot_row step
	merge r3, "[r0, #TILE_SIZE]", r8, r2
	merge r4, [r0], r7, r1, \step
	.endm

@ A dot of 3x3 pixels around (r4, r5). Keeps all registers but r11.
	arm_func_start dot3x3_4bpp
	push {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10}
	sub r4, r4, #1
	sub r5, r5, #1
	find_pixel
	dot_masks 3
	next_row_step r9
	next_row_step r10
	bic r1, r6, #7
	cmp r1, r11
	bne .Ldot3_two_tiles
	and r7, r7, r8
	and r2, r2, r7
	merge r3, [r0], r7, r2, r9
	merge r3, [r0], r7, r2, r10
	merge r3, [r0], r7, r2
	pop {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10}
	bx lr
.Ldot3_two_tiles:
	and r1, r2, r7
	and r2, r2, r8
	split_dot_row r9
	split_dot_row r10
	split_dot_row
	pop {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10}
	bx lr
	func_end dot3x3_4bpp

@ Calls the routine if the point (r4, r5) is on the canvas and not at its edge.
	.macro call_inside routine
	cmp r4, #1
	bmi .Loutside\@
	cmp r4, #CANVAS_SIZE - 1
	bpl .Loutside\@
	cmp r5, #1
	bmi .Loutside\@
	cmp r5, #CANVAS_SIZE - 1
	blmi \routine
.Loutside\@:
	.endm

@ dot3x3_4bpp_clip(tiles, x, y, colour)
	arm_func_start dot3x3_4bpp_clip
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	mov r4, r1
	mov r5, r2
	spread_colour r2, r3
	mvn r12, #0
	call_inside dot3x3_4bpp
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end dot3x3_4bpp_clip

@ Goes along a line, both ends included (Bresenham), and does `plot` at every point (r4, r5). In: r4, r5 = start,
@ r6, r7 = end. `saved` are the registers to restore at the end; returns to the caller.
@   r3 = points left, r6, r7 = lengths in x and y, r8, r9 = directions, r10 = error
	.macro walk_line plot, saved:vararg
	subs r6, r6, r4
	mvnmi r8, #0
	movpl r8, #1
	rsbmi r6, r6, #0
	subs r7, r7, r5
	mvnmi r9, #0
	movpl r9, #1
	rsbmi r7, r7, #0
	cmp r6, r7
	bmi .Lsteep\@
	mov r3, r6
	rsb r10, r6, #0
.Lflat_point\@:
	\plot
	add r4, r4, r8
	adds r10, r10, r7, lsl #1
	subpl r10, r10, r6, lsl #1
	addpl r5, r5, r9
	subs r3, r3, #1
	bpl .Lflat_point\@
	pop {\saved}
	bx lr
.Lsteep\@:
	mov r3, r7
	rsb r10, r7, #0
.Lsteep_point\@:
	\plot
	add r5, r5, r9
	adds r10, r10, r6, lsl #1
	subpl r10, r10, r7, lsl #1
	addpl r4, r4, r8
	subs r3, r3, #1
	bpl .Lsteep_point\@
	pop {\saved}
	bx lr
	.endm

@ line_3px_4bpp(tiles, line, colour): a line three pixels wide from the first to the second point of `line`.
	arm_func_start line_3px_4bpp
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	spread_colour r2, r2
	mvn r12, #0
	ldm r1, {r4, r5, r6, r7}
	walk_line "call_inside dot3x3_4bpp", r4, r5, r6, r7, r8, r9, r10, r11, lr
	func_end line_3px_4bpp

@ pixel_4bpp_clip(tiles, x, y, colour): one pixel, not at the edge of the canvas.
	arm_func_start pixel_4bpp_clip
	cmp r1, #1
	bxmi lr
	cmp r1, #CANVAS_SIZE - 1
	bxpl lr
	cmp r2, #1
	bxmi lr
	cmp r2, #CANVAS_SIZE - 1
	bxpl lr
	add_row r0, r2, r12
	bic r12, r1, #7
	add r0, r0, r12, lsl #2
	and r1, r1, #7
	lsl r1, r1, #2
	mov r2, #15
	lsl r2, r2, r1
	lsl r3, r3, r1
	merge r1, [r0], r2, r3
	bx lr
	func_end pixel_4bpp_clip

@ The pixel (r4, r5). Here r2 = colour 0-15 and r12 = 15. Keeps all registers but r11.
	arm_func_start pixel_4bpp
	push {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10}
	find_pixel
	lsl r7, r12, r3
	lsl r8, r2, r3
	merge r1, [r0], r7, r8
	pop {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10}
	bx lr
	func_end pixel_4bpp

@ line_1px_4bpp(tiles, line, colour): a line one pixel wide.
	arm_func_start line_1px_4bpp
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	and r2, r2, #15
	mov r12, #15
	ldm r1, {r4, r5, r6, r7}
	walk_line "call_inside pixel_4bpp", r4, r5, r6, r7, r8, r9, r10, r11, lr
	func_end line_1px_4bpp

@ A dot of 2x2 pixels right and down from (r4, r5). Keeps all registers but r11.
	arm_func_start dot2x2_4bpp
	push {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10}
	find_pixel
	dot_masks 2
	next_row_step r9
	bic r1, r6, #7
	cmp r1, r11
	bne .Ldot2_two_tiles
	and r7, r7, r8
	and r2, r2, r7
	merge r3, [r0], r7, r2, r9
	merge r3, [r0], r7, r2
	pop {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10}
	bx lr
.Ldot2_two_tiles:
	and r1, r2, r7
	and r2, r2, r8
	split_dot_row r9
	split_dot_row
	pop {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10}
	bx lr
	func_end dot2x2_4bpp

@ dot2x2_4bpp_clip(tiles, x, y, colour)
	arm_func_start dot2x2_4bpp_clip
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	mov r4, r1
	mov r5, r2
	spread_colour r2, r3
	mvn r12, #0
	call_inside dot2x2_4bpp
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end dot2x2_4bpp_clip

@ A polygon is filled in three steps: span_clear_rows, span_extents_line for every edge, span_fill_rows. The spans are
@ two words for each row of the canvas, the leftmost and the rightmost x of the polygon in it.
@ These are the first and the last row that it reaches. The three routines reach them relative to pc, in
@ the copy of the code that is running.
first_row:
	.4byte 0
last_row:
	.4byte 0

@ Makes the span of the row r5 reach to the x r4.
	.macro widen_span
	cmp r5, #0
	bmi .Lno_row\@
	cmp r5, #CANVAS_SIZE
	bpl .Lno_row\@
	add r1, r0, r5, lsl #3
	ldm r1, {r11, r12}
	cmp r11, r4
	strpl r4, [r1]
	cmp r12, r4
	strmi r4, [r1, #4]
.Lno_row\@:
	.endm

@ span_extents_line(spans, line): adds an edge of the polygon.
	arm_func_start span_extents_line
	push {r4, r5, r6, r7, r8, r9, r10, r11}
	ldm r1, {r4, r5, r6, r7}
	ldr r8, first_row
	cmp r8, r5
	movpl r8, r5
	cmp r8, r7
	movpl r8, r7
	str r8, first_row
	ldr r8, last_row
	cmp r8, r5
	movmi r8, r5
	cmp r8, r7
	movmi r8, r7
	str r8, last_row
	walk_line widen_span, r4, r5, r6, r7, r8, r9, r10, r11
	func_end span_extents_line

@ span_fill_rows(tiles, spans, colour): fills the spans of all rows of the polygon that are on the canvas.
@   r0 = line of the leftmost tile, r1 = span, r2 = colour, r3 = rows left, r4 = left, r5 = right, r6 = row,
@   r9 = from the last line of a tile to the one below it, r10 = all ones, r12 = word
	arm_func_start span_fill_rows
	push {r4, r5, r6, r7, r8, r9, r10, r11}
	ldr r6, first_row
	cmp r6, #0
	movmi r6, #0
	cmp r6, #CANVAS_SIZE
	bpl .Lspans_done
	ldr r3, last_row
	cmp r3, #CANVAS_SIZE
	movpl r3, #CANVAS_SIZE - 1
	subs r3, r3, r6
	bmi .Lspans_done
	add_row r0, r6, r5
	add r1, r1, r6, lsl #3
	mov r9, #NEXT_TILE_ROW + TILE_LINE
	mvn r10, #0
	spread_colour r2, r2
.Lspan:
	ldm r1, {r4, r5}
	cmp r4, #0
	movmi r4, #0
	cmp r4, #CANVAS_SIZE
	movpl r4, #CANVAS_SIZE - 1
	cmp r5, #0
	movmi r5, #0
	cmp r5, #CANVAS_SIZE
	movpl r5, #CANVAS_SIZE - 1
	bic r8, r4, #7
	lsl r12, r8, #2
	add r12, r0, r12
	bic r7, r4, #7
	bic r8, r5, #7
	cmp r7, r8
	bne .Lspan_wide
	and r11, r4, #7                  @ all in one tile
	lsl r11, r11, #2
	lsl r7, r10, r11
	and r11, r5, #7
	rsb r11, r11, #7
	lsl r11, r11, #2
	lsr r8, r10, r11
	and r7, r7, r8
	ldr r8, [r12]
	bic r8, r8, r7
	and r7, r2, r7
	orr r8, r8, r7
	str r8, [r12]
	b .Lnext_span
.Lspan_wide:
	ands r11, r4, #7
	beq .Lspan_whole_tiles
	lsl r11, r11, #2
	lsl r7, r10, r11
	ldr r8, [r12]
	bic r8, r8, r7
	and r7, r2, r7
	orr r8, r8, r7
	str r8, [r12], #TILE_SIZE
.Lspan_whole_tiles:
	add r7, r4, #7
	lsr r7, r7, #3
	add r8, r5, #1
	lsr r8, r8, #3
	subs r8, r8, r7
	beq .Lspan_right_tile
.Lspan_whole_tile:
	str r2, [r12], #TILE_SIZE
	subs r8, r8, #1
	bne .Lspan_whole_tile
.Lspan_right_tile:
	and r11, r5, #7
	rsbs r11, r11, #7
	beq .Lnext_span
	lsl r11, r11, #2
	lsr r7, r10, r11
	ldr r8, [r12]
	bic r8, r8, r7
	and r7, r2, r7
	orr r8, r8, r7
	str r8, [r12]
.Lnext_span:
	add r6, r6, #1
	tst r6, #7
	addeq r0, r0, r9
	addne r0, r0, #TILE_LINE
	add r1, r1, #8
	subs r3, r3, #1
	bpl .Lspan
.Lspans_done:
	pop {r4, r5, r6, r7, r8, r9, r10, r11}
	bx lr
	func_end span_fill_rows

@ span_clear_rows(spans, left, right): starts a new polygon, with `left` and `right` in every row: far to the right
@ and far to the left, so that the first point is further out.
	arm_func_start span_clear_rows
	mvn r3, #0
	str r3, last_row
	mov r3, #CANVAS_SIZE
	str r3, first_row
	mov r3, #CANVAS_SIZE / 4
.Lclear_spans:
	.rept 4
	str r1, [r0], #4
	str r2, [r0], #4
	.endr
	subs r3, r3, #1
	bne .Lclear_spans
	bx lr
	func_end span_clear_rows
	.globl tile_canvas_routines_end
tile_canvas_routines_end:
