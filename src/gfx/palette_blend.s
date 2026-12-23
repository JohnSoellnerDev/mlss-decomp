@ Blends and moves the colours of palettes. gfx/palette_fader.c copies the first three routines to RAM
@ (palette_routines, 0x258 bytes) and calls them there; nothing calls the other three, which were made
@ to do such a copy themselves and to upload palettes.
@
@ Colours are 15 bits: red 0-4, green 5-9, blue 10-14. A blend works on red and blue at once and on
@ green alone, so that the products do not run into each other.

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ FULL_LEVEL, 32
	.equ PALETTE_RAM, 0x05000000
	.equ PALETTE_SIZE, 32

@ dest = src * level / FULL_LEVEL, for each of the three colours; `temp` is overwritten.
	.macro scale_colour dest, src, level, temp
	and \temp, r8, \src
	mul \temp, \level, \temp
	and \temp, r8, \temp, lsr #5
	and \dest, r9, \src
	mul \dest, \level, \dest
	and \dest, r9, \dest, lsr #5
	orr \dest, \dest, \temp
	.endm

@ r8 = mask of red and blue, r9 = mask of green
	.macro load_colour_masks
	mov r8, #0x1f
	lsl r9, r8, #5
	orr r8, r8, r8, lsl #10
	.endm

@ palette_blend(dst, from, to, count, level): goes from the colours at `from` (level 0) to those at `to` (level 32).
@   r4 = level, r12 = FULL_LEVEL - level
	.globl palette_routines
palette_routines:
	arm_func_start palette_blend
	cmp r3, #0
	bxeq lr
	push {r4, r5, r6, r7, r8, r9}
	ldr r4, [sp, #24]
	cmp r4, #0
	ble .Lcopy_from
	cmp r4, #FULL_LEVEL
	bge .Lcopy_to
	rsb r12, r4, #FULL_LEVEL
	load_colour_masks
.Lblend_next:
	ldrh r5, [r1], #2
	scale_colour r5, r5, r12, r7
	ldrh r6, [r2], #2
	scale_colour r6, r6, r4, r7
	add r7, r6, r5
	strh r7, [r0], #2
	subs r3, r3, #1
	bne .Lblend_next
	pop {r4, r5, r6, r7, r8, r9}
	bx lr
	func_end palette_blend

@ palette_blend_to_color(dst, src, colour, count, level): goes from the colours at `src` (level 0) to one colour
@ (level 32).
@   r2 = scaled colour, r4 = FULL_LEVEL - level
	arm_func_start palette_blend_to_color
	cmp r3, #0
	bxeq lr
	push {r4, r5, r6, r7, r8, r9}
	ldr r4, [sp, #24]
	cmp r4, #0
	ble .Lcopy_from
	cmp r4, #FULL_LEVEL
	bge .Lfill_colour
	load_colour_masks
	scale_colour r2, r2, r4, r7
	rsb r4, r4, #FULL_LEVEL
.Lblend_to_color_next:
	ldrh r5, [r1], #2
	scale_colour r5, r5, r4, r7
	add r7, r2, r5
	strh r7, [r0], #2
	subs r3, r3, #1
	bne .Lblend_to_color_next
	pop {r4, r5, r6, r7, r8, r9}
	bx lr

@ The ends of the scale, for both routines.
.Lcopy_from:
	mov r2, r1
.Lcopy_to:
	ldrh r12, [r2], #2
	strh r12, [r0], #2
	subs r3, r3, #1
	bne .Lcopy_to
	pop {r4, r5, r6, r7, r8, r9}
	bx lr
.Lfill_colour:
	strh r2, [r0], #2
	subs r3, r3, #1
	bne .Lfill_colour
	pop {r4, r5, r6, r7, r8, r9}
	bx lr
	func_end palette_blend_to_color

@ palette_rotate(dst, src, first, last, count, by): copies `count` colours and moves the colours first to last `by`
@ places up in a circle. dst may be src.
@   r2 = first, r3 = last, r5 = by, from .Lrotate on as offsets; r4 = count, r7 = colour (an offset)
	arm_func_start palette_rotate
	push {r4, r5, r6, r7, r8, r9, r10}
	ldr r4, [sp, #28]
	ldr r5, [sp, #32]
	sub r6, r3, r2
	cmp r5, r6                       @ by %= last - first + 1
	ble .Lby_in_range
.Lreduce_by:
	sub r5, r5, r6
	sub r5, r5, #1
	cmp r5, r6
	bgt .Lreduce_by
.Lby_in_range:
	cmp r5, #0
	beq .Lcopy_colours
	lsl r2, r2, #1
	lsl r3, r3, #1
	lsl r5, r5, #1
	cmp r0, r1
	bne .Lrotated_copy

	mov r7, #0                       @ in place: `by` times one place up
.Lrotate_once:
	ldrh r8, [r1, r2]
	add r10, r2, #2
	add r6, r3, #2
.Lrotate_next:
	ldrh r9, [r0, r10]
	strh r8, [r0, r10]
	mov r8, r9
	add r10, r10, #2
	cmp r10, r6
	blt .Lrotate_next
	strh r8, [r0, r2]
	add r7, r7, #2
	cmp r7, r5
	blt .Lrotate_once
.Lrotate_done:
	pop {r4, r5, r6, r7, r8, r9, r10}
	bx lr

.Lrotated_copy:
	mov r7, #0                       @ the colours in front of the circle
	cmp r2, #0
	beq .Lcopy_circle
.Lcopy_before:
	ldrh r8, [r1, r7]
	strh r8, [r0, r7]
	add r7, r7, #2
	cmp r7, r2
	blt .Lcopy_before
.Lcopy_circle:
	mov r7, r2
	add r3, r3, #2
.Lcopy_circle_next:
	add r9, r5, r7
	cmp r9, r3
	blt .Lno_wrap
	sub r9, r9, r3
	add r9, r9, r2
.Lno_wrap:
	ldrh r8, [r1, r7]
	strh r8, [r0, r9]
	add r7, r7, #2
	cmp r7, r3
	blt .Lcopy_circle_next
	cmp r3, r4, lsl #1               @ the colours behind it
	beq .Lrotate_done
	mov r7, r3
.Lcopy_behind:
	ldrh r8, [r1, r7]
	strh r8, [r0, r7]
	add r7, r7, #2
	cmp r7, r4                       @ an offset against a number: this stops halfway
	blt .Lcopy_behind
	pop {r4, r5, r6, r7, r8, r9, r10}
	bx lr

.Lcopy_colours:                          @ nothing moves
	cmp r0, r1
	beq .Lrotate_done
	ldrh r12, [r1], #2
	strh r12, [r0], #2
	subs r4, r4, #1
	bne .Lcopy_colours
	pop {r4, r5, r6, r7, r8, r9, r10}
	bx lr
	func_end palette_rotate

@ palette_blend_load(dst): copies palette_blend and palette_blend_to_color to dst.
	arm_func_start palette_blend_load
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	ldr r1, .Lblend_routines
	.rept 6
	ldm r1!, {r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
	stmia r0!, {r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
	.endr
	ldm r1!, {r2, r3, r4, r5, r6, r7, r8}
	stmia r0!, {r2, r3, r4, r5, r6, r7, r8}
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end palette_blend_load

@ palette_upload_load(dst, routine): copies palette_upload_masked to dst and puts the address into *routine.
	arm_func_start palette_upload_load
	push {r4, r5, r6, r7, r8, r9, r10, r11}
	str r0, [r1]
	ldr r1, .Lupload_routine
	ldm r1!, {r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12}
	stmia r0!, {r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12}
	ldm r1!, {r2, r3, r4}
	stmia r0!, {r2, r3, r4}
	pop {r4, r5, r6, r7, r8, r9, r10, r11}
	bx lr
	func_end palette_upload_load

@ palette_upload_masked(palettes, rows): copies the palettes whose bit in `rows` is set to palette RAM. It only works
@ in place: the copy that palette_upload_load makes ends before .Lpalette_ram_address, the word it
@ gets the address from.
	arm_func_start palette_upload_masked
	push {r4, r5, r6, r7, r8, r9, r10}
	ldr r11, .Lpalette_ram_address
	ldr r2, [r11]
.Lupload_next:
	ands r3, r1, #1
	ldm r0!, {r3, r4, r5, r6, r7, r8, r9, r10}
	stmne r2, {r3, r4, r5, r6, r7, r8, r9, r10}
	add r2, r2, #PALETTE_SIZE
	lsrs r1, r1, #1
	bne .Lupload_next
	pop {r4, r5, r6, r7, r8, r9, r10}
	bx lr

.Lpalette_ram:
	.4byte PALETTE_RAM
.Lblend_routines:
	.4byte palette_routines
.Lupload_routine:
	.4byte palette_upload_masked
.Lpalette_ram_address:
	.4byte .Lpalette_ram
	func_end palette_upload_masked
