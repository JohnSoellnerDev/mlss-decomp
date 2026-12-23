@ Draws the glyphs of the text printer (text/text_printer.c) into a picture made of tiles, 4 bits per pixel. There
@ is a routine for each width of a glyph, 8, 12 and 16 pixels, and each size: plain, twice as high, twice as
@ wide, and both. Texts choose it with gTextRoutines. text_printer_init copies the whole block to RAM,
@ glyph_routines up to glyph_routines_end.
@
@ glyph_draw_...(line, height, colour, shift, nextRow, bitmap, mask):
@   r0      line of the leftmost tile the glyph touches
@   r1      height of the glyph, a multiple of 4; counted from -height up to 0
@   r2      colour, in all eight pixels
@   r3      bits to move the glyph to the right in the tile (4 for each pixel)
@   nextRow bytes from behind a tile to the one below it
@   mask    0x11111111, the lowest bit of every pixel
@
@ A glyph has two bits per pixel: is it drawn, and is it drawn with the next colour. Four rows of eight
@ pixels are two words, one with all the first bits and one with all the second ones; the four bits of a
@ pixel in such a word are its four rows. A glyph 12 or 16 pixels wide has the left eight pixels of all
@ rows first. The right ones follow in the same way, but the four of a 12 pixel glyph take only one word,
@ the first bits in its low half and the second ones in the high half.
@
@ In all of them r4 = 32 - r3 and r8 = the row of the four (it shifts the bits of the row to the mask).

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ TILE_SIZE, 32
	.equ TILE_LINE, 4

	@ the arguments on the stack, with r4-r11 and lr pushed
	.equ ARG_NEXT_ROW, 9 * 4
	.equ ARG_BITMAP, 10 * 4
	.equ ARG_MASK, 11 * 4
	@ the same when r0 and r1 are pushed, too
	.equ SAVED_LINE, 0
	.equ SAVED_COUNT, 4
	.equ ARG_NEXT_ROW_2, 11 * 4
	.equ ARG_BITMAP_2, 12 * 4
	.equ ARG_MASK_2, 13 * 4

@ Eight pixels of the row: cover = 15 in every pixel that is drawn, pixels = their colours. drawn and next are the
@ two words of the glyph.
	.macro row_pixels cover, pixels, drawn, next, mask=r7
	and \cover, \mask, \drawn, lsr r8
	and lr, \mask, \next, lsr r8
	rsb \cover, \cover, \cover, lsl #4
	and \pixels, r2, \cover
	add \pixels, \pixels, lr
	.endm

@ The right eight pixels of a double width, r11 and r12, to r7 and r8. Overwrites the mask and the row.
	.macro right_row_pixels
	and lr, r7, r12, lsr r8
	and r7, r7, r11, lsr r8
	rsb r7, r7, r7, lsl #4
	and r8, r2, r7
	add r8, r8, lr
	.endm

@ Draws a line of eight pixels, or of sixteen with a second pair, over two or three tiles.
	.macro draw_line cover, pixels, right_cover, right_pixels
	ldr lr, [r0]
	bic lr, lr, \cover, lsl r3
	orr lr, lr, \pixels, lsl r3
	str lr, [r0]
	ldr lr, [r0, #TILE_SIZE]
	bic lr, lr, \cover, lsr r4
	orr lr, lr, \pixels, lsr r4
	.ifnb \right_cover
	bic lr, lr, \right_cover, lsl r3
	orr lr, lr, \right_pixels, lsl r3
	str lr, [r0, #TILE_SIZE]
	ldr lr, [r0, #2 * TILE_SIZE]
	bic lr, lr, \right_cover, lsr r4
	orr lr, lr, \right_pixels, lsr r4
	str lr, [r0, #2 * TILE_SIZE]
	.else
	str lr, [r0, #TILE_SIZE]
	.endif
	.endm

@ The next line of the picture. nextRow is in r12, or on the stack.
	.macro next_line arg_next_row
	add r0, r0, #TILE_LINE
	ands lr, r0, #TILE_SIZE - 1
	.ifb \arg_next_row
	addeq r0, r0, r12
	.else
	ldreq lr, [sp, #\arg_next_row]
	addeq r0, r0, lr
	.endif
	.endm

@ 8 pixels wide. `lines` = times each row is drawn.
@   r7 = mask, r9, r10 = words of the glyph, r11 = bitmap, r12 = nextRow
	.macro glyph_8 lines
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	rsb r4, r3, #32
	ldr r7, [sp, #ARG_MASK]
	ldr r11, [sp, #ARG_BITMAP]
	ldr r12, [sp, #ARG_NEXT_ROW]
	rsb r1, r1, #0
1:
	ands r8, r1, #3
	ldmeq r11!, {r9, r10}
	row_pixels r5, r6, r9, r10
	.rept \lines
	draw_line r5, r6
	next_line
	.endr
	adds r1, r1, #1
	bcc 1b
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	.endm

@ 12 pixels wide.
@   r7 = mask, r8, r9 = right four pixels, r10 = right part of the bitmap, r11 = left part, r12 = nextRow
	.macro glyph_12 lines
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	rsb r4, r3, #32
	ldr r7, [sp, #ARG_MASK]
	ldr r11, [sp, #ARG_BITMAP]
	ldr r12, [sp, #ARG_NEXT_ROW]
	add r10, r11, r1, lsl #1
	rsb r1, r1, #0
	and r8, r1, #3
1:
	ldm r11, {r5, r6}
	ldr r9, [r10]
	row_pixels r5, r6, r5, r6
	and r9, r7, r9, lsr r8
	lsl r8, r9, #16
	lsr r8, r8, #16
	rsb r8, r8, r8, lsl #4
	and lr, r2, r8
	add r9, lr, r9, lsr #16
	.rept \lines
	draw_line r5, r6, r8, r9
	next_line
	.endr
	adds r1, r1, #1
	andscc r8, r1, #3
	addeq r10, r10, #4
	addeq r11, r11, #8
	bcc 1b
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	.endm

@ 16 pixels wide. The registers are the same.
	.macro glyph_16 lines
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	rsb r4, r3, #32
	ldr r7, [sp, #ARG_MASK]
	ldr r11, [sp, #ARG_BITMAP]
	ldr r12, [sp, #ARG_NEXT_ROW]
	add r10, r11, r1, lsl #1
	rsb r1, r1, #0
	and r8, r1, #3
1:
	ldm r11, {r5, r6}
	row_pixels r5, r6, r5, r6
	ldm r10, {r9, lr}
	and r9, r7, r9, lsr r8
	and lr, r7, lr, lsr r8
	rsb r8, r9, r9, lsl #4
	and r9, r2, r8
	add r9, r9, lr
	.rept \lines
	draw_line r5, r6, r8, r9
	next_line
	.endr
	adds r1, r1, #1
	andscc r8, r1, #3
	addeq r10, r10, #8
	addeq r11, r11, #8
	bcc 1b
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	.endm

@ Eight pixels of a glyph, twice as wide.
@   r9, r10 = words of the left four pixels, r11, r12 = of the right four, r7 = mask (loaded for every row)
	.macro double_8 lines, load, arg_mask, arg_next_row
1:
	ands r8, r1, #3
	bleq \load
	ldr r7, [sp, #\arg_mask]
	row_pixels r5, r6, r9, r10
	right_row_pixels
	.rept \lines
	draw_line r5, r6, r7, r8
	next_line \arg_next_row
	.endr
	adds r1, r1, #1
	bcc 1b
	.endm

	.globl glyph_routines
glyph_routines:
	arm_func_start glyph_draw_8
	glyph_8 1
	func_end glyph_draw_8

	arm_func_start glyph_draw_12
	glyph_12 1
	func_end glyph_draw_12

	arm_func_start glyph_draw_16
	glyph_16 1
	func_end glyph_draw_16

	arm_func_start glyph_draw_8_tall
	glyph_8 2
	func_end glyph_draw_8_tall

	arm_func_start glyph_draw_12_tall
	glyph_12 2
	func_end glyph_draw_12_tall

	arm_func_start glyph_draw_16_tall
	glyph_16 2
	func_end glyph_draw_16_tall

	.macro glyph_8_wide lines
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	rsb r4, r3, #32
	rsb r1, r1, #0
	double_8 \lines, glyph_load_double_8, ARG_MASK, ARG_NEXT_ROW
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	.endm

	arm_func_start glyph_draw_8_wide
	glyph_8_wide 1
	func_end glyph_draw_8_wide

	arm_func_start glyph_draw_8_big
	glyph_8_wide 2
	func_end glyph_draw_8_big

@ The wider glyphs in double width: first the left eight pixels in all rows, then the right ones.
	.macro begin_wide
	rsb r1, r1, #0
	push {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
	rsb r4, r3, #32
	.endm

	.macro begin_right_part
	ldr r0, [sp, #SAVED_LINE]
	add r0, r0, #2 * TILE_SIZE
	ldr r1, [sp, #SAVED_COUNT]
	.endm

	.macro end_wide
	pop {r0, r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	.endm

@ r9, r10 = words of the right four pixels, r11 = mask, r12 = nextRow
	.macro glyph_12_wide lines
	begin_wide
	double_8 \lines, glyph_load_double_8_2, ARG_MASK_2, ARG_NEXT_ROW_2
	begin_right_part
	ldr r11, [sp, #ARG_MASK_2]
	ldr r12, [sp, #ARG_NEXT_ROW_2]
1:
	ands r8, r1, #3
	bleq glyph_load_double_4
	row_pixels r5, r6, r9, r10, r11
	.rept \lines
	draw_line r5, r6
	next_line
	.endr
	adds r1, r1, #1
	bcc 1b
	end_wide
	.endm

	.macro glyph_16_wide lines
	begin_wide
	double_8 \lines, glyph_load_double_8_2, ARG_MASK_2, ARG_NEXT_ROW_2
	begin_right_part
	double_8 \lines, glyph_load_double_8_2, ARG_MASK_2, ARG_NEXT_ROW_2
	end_wide
	.endm

	arm_func_start glyph_draw_12_wide
	glyph_12_wide 1
	func_end glyph_draw_12_wide

	arm_func_start glyph_draw_12_big
	glyph_12_wide 2
	func_end glyph_draw_12_big

	arm_func_start glyph_draw_16_wide
	glyph_16_wide 1
	func_end glyph_draw_16_wide

	arm_func_start glyph_draw_16_big
	glyph_16_wide 2
	func_end glyph_draw_16_big

@ The next word of the glyph with every pixel twice: the low four pixels to `left`, the high four to `right`.
@ r5 = bitmap. r8 ends with its lowest byte 0, so that the caller can still use it as row 0.
	.macro load_double left, right
	ldr r6, [r5], #4
	and r7, r6, #0xf
	and r8, r6, #0xf0
	orr r7, r7, r8, lsl #4
	and r8, r6, #0xf00
	orr r7, r7, r8, lsl #8
	and r8, r6, #0xf000
	orr r7, r7, r8, lsl #12
	orr \left, r7, r7, lsl #4
	and r7, r6, #0xf0000000
	and r8, r6, #0xf000000
	orr r7, r7, r8, lsr #4
	and r8, r6, #0xf00000
	orr r7, r7, r8, lsr #8
	and r8, r6, #0xf0000
	orr r7, r7, r8, lsr #12
	orr \right, r7, r7, lsr #4
	.endm

@ Loads four rows of eight pixels for double_8 and moves the bitmap argument on. The two routines differ in
@ the place of the argument.
	arm_func_start glyph_load_double_8
	ldr r5, [sp, #ARG_BITMAP]
	load_double r9, r11
	load_double r10, r12
	str r5, [sp, #ARG_BITMAP]
	mov pc, lr
	func_end glyph_load_double_8

	arm_func_start glyph_load_double_8_2
	ldr r5, [sp, #ARG_BITMAP_2]
	load_double r9, r11
	load_double r10, r12
	str r5, [sp, #ARG_BITMAP_2]
	mov pc, lr
	func_end glyph_load_double_8_2

@ The same for four rows of the right four pixels of a 12 pixel glyph.
	arm_func_start glyph_load_double_4
	ldr r5, [sp, #ARG_BITMAP_2]
	load_double r9, r10
	str r5, [sp, #ARG_BITMAP_2]
	mov pc, lr
	func_end glyph_load_double_4
	.globl glyph_routines_end
glyph_routines_end:
