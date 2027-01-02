@ Draws the frame of a dialog window. minigame/dialog_window.cpp copies it to RAM (dialog_frame_routine up to
@ dialog_frame_routine_end).

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ TILE_SIZE, 32
	.equ TILE_ROW_SHIFT, 10          @ the picture is 32 tiles wide
	.equ TILE_ROW_SIZE, 1 << TILE_ROW_SHIFT
	.equ MIN_SIZE, 3

@ A tile: the next of the frame's nine to the registers, or from there to the picture
	.macro load_tile
	ldm lr!, {r5, r6, r7, r8, r9, r10, r11, r12}
	.endm

	.macro store_tile address
	stm \address, {r5, r6, r7, r8, r9, r10, r11, r12}
	.endm

@ dialog_frame_draw(frame): fills the window with its background and draws the frame around it, at the top left
@ of the picture. The window has at least 3x3 tiles. frame->frameTiles are the tiles of the top, bottom, left
@ and right side, of the corners top left, bottom left, top right and bottom right, and of the background.
@   r0 = picture, r1 = width - 2, r2 = height - 2, r3 = tiles left, r4 = place, lr = tiles of the frame
	.globl dialog_frame_routine
dialog_frame_routine:
	arm_func_start dialog_frame_draw
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	ldm r0, {r1, r2, r3, r4, r5, r6} @ struct DialogFrame: tiles, frameTiles, x, y, width, height
	mov lr, r2
	mov r0, r1
	cmp r5, #MIN_SIZE
	movmi r5, #MIN_SIZE
	cmp r6, #MIN_SIZE
	movmi r6, #MIN_SIZE
	sub r1, r5, #2
	sub r2, r6, #2

	mov r3, r1
	add r4, r0, #TILE_SIZE
	load_tile
.Ltop:
	store_tile r4!
	subs r3, r3, #1
	bgt .Ltop
	mov r3, r1
	add r5, r2, #1
	add r4, r0, r5, lsl #TILE_ROW_SHIFT
	add r4, r4, #TILE_SIZE
	load_tile
.Lbottom:
	store_tile r4!
	subs r3, r3, #1
	bgt .Lbottom
	mov r3, r2
	add r4, r0, #TILE_ROW_SIZE
	load_tile
.Lleft:
	store_tile r4
	add r4, r4, #TILE_ROW_SIZE
	subs r3, r3, #1
	bgt .Lleft
	mov r3, r2
	add r4, r1, #1
	add r4, r0, r4, lsl #5
	add r4, r4, #TILE_ROW_SIZE
	load_tile
.Lright:
	store_tile r4
	add r4, r4, #TILE_ROW_SIZE
	subs r3, r3, #1
	bgt .Lright

	load_tile                        @ the corners
	store_tile r0
	load_tile
	add r3, r2, #1
	add r4, r0, r3, lsl #TILE_ROW_SHIFT
	store_tile r4
	load_tile
	add r4, r1, #1
	add r4, r0, r4, lsl #5
	store_tile r4
	load_tile
	add r4, r4, r3, lsl #TILE_ROW_SHIFT
	store_tile r4

	add r0, r0, #TILE_ROW_SIZE + TILE_SIZE
	ldm lr, {r5, r6, r7, r8, r9, r10, r11, r12}
.Lbackground_row:
	mov r3, r1
	mov lr, r0
.Lbackground:
	store_tile lr!
	subs r3, r3, #1
	bgt .Lbackground
	add r0, r0, #TILE_ROW_SIZE
	subs r2, r2, #1
	bgt .Lbackground_row
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end dialog_frame_draw
	.globl dialog_frame_routine_end
dialog_frame_routine_end:
