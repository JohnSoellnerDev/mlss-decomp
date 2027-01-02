@ The movement of the rope in "Border Jump": a chain of points that all fall, held together by
@ segments of a fixed length. The constructor of Rope copies the block to RAM
@ (rope_routines up to rope_routines_end; minigame/border_jump.cpp).

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ ROPE_POINTS, 15
	.equ POINT_SIZE, 12              @ x, y, z in 1/256 pixel; y grows downwards, the ground is 0

	@ struct Rope, starting with the points
	.equ ROPE_VELOCITIES, 0xb4
	.equ ROPE_PREV_POINTS, 0x168
	.equ ROPE_GRAVITY, 0x21c
	.equ ROPE_DAMPING, 0x220
	.equ ROPE_SEGMENT_LENGTH, 0x224

@ Moves the two ends of a segment toward or away from each other, half of the difference to the length
@ it should have each. The first and the last point of the rope are held by the players and stay.
@   in:  r4 = the point, r11 = ROPE_SEGMENT_LENGTH << 15, r12 = segments left
@   out: r4 = the next point
@ `load`, `store` and the two steps say in which direction the points are gone through.
	.macro correct_segment load, store, to_next, to_this
	\load r4!, {r5, r6, r7}
	\load r4, {r8, r9, r10}
	\to_this r4, r4, #POINT_SIZE
	sub r8, r8, r5
	sub r9, r9, r6
	sub r10, r10, r7
	mul r1, r8, r8
	mla r1, r9, r9, r1
	mla r1, r10, r10, r1
	bl rope_sqrt
	sub r1, r11, r0, lsl #15
	bl rope_div                      @ (wanted - length) / length / 2, in 1/65536
	mul r8, r1, r8
	mul r9, r1, r9
	mul r10, r1, r10
	cmp r12, #ROPE_POINTS - 1
	subne r5, r5, r8, asr #16
	subne r6, r6, r9, asr #16
	subne r7, r7, r10, asr #16
	\store r4!, {r5, r6, r7}
	\load r4, {r5, r6, r7}
	cmp r12, #1
	addne r5, r5, r8, asr #16
	addne r6, r6, r9, asr #16
	addne r7, r7, r10, asr #16
	\store r4, {r5, r6, r7}
	.endm

@ rope_move(rope): one frame.
	.globl rope_routines
rope_routines:
	arm_func_start rope_move
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	mov r1, #ROPE_POINTS             @ every point goes on as before, a little further down
	mov r2, r0
	ldr r3, [r0, #ROPE_GRAVITY]
	add r4, r0, #ROPE_VELOCITIES
	add r5, r0, #ROPE_PREV_POINTS
.Lfall:
	ldm r2, {r6, r7, r8}
	stmia r5!, {r6, r7, r8}
	ldm r4!, {r9, r10, r11}
	add r7, r7, r3
	add r6, r6, r9
	add r7, r7, r10
	add r8, r8, r11
	stmia r2!, {r6, r7, r8}
	subs r1, r1, #1
	bne .Lfall

	stmfd sp!, {r0}                  @ the segments from the first to the last, and back
	mov r4, r0
	ldr r11, [r0, #ROPE_SEGMENT_LENGTH]
	lsl r11, r11, #15
	mov r12, #ROPE_POINTS - 1
.Lforward:
	correct_segment ldmia, stmia, add, sub
	subs r12, r12, #1
	bne .Lforward
	ldmfd sp!, {r0}
	stmfd sp!, {r0}
	add r4, r0, #ROPE_VELOCITIES - 4 @ the last word of the last point
	mov r12, #ROPE_POINTS - 1
.Lbackward:
	correct_segment ldmda, stmda, sub, add
	subs r12, r12, #1
	bne .Lbackward

	ldmfd sp!, {r0}                  @ the velocities are what became of the movement
	mov r1, #ROPE_POINTS
	mov r2, #0
	ldr r3, [r0, #ROPE_DAMPING]
	add r4, r0, #ROPE_VELOCITIES
	add r5, r0, #ROPE_PREV_POINTS
.Lset_velocity:
	ldm r0!, {r6, r7, r8}
	ldm r5!, {r9, r10, r11}
	sub r9, r6, r9
	sub r10, r7, r10
	sub r11, r8, r11
	mul r9, r3, r9
	mul r10, r3, r10
	mul r11, r3, r11
	asr r9, r9, #8
	asr r10, r10, #8
	asr r11, r11, #8
	cmp r7, #0                       @ on the ground: it bounces
	strpl r2, [r0, #4 - POINT_SIZE]
	rsbpl r10, r10, #0
	stmia r4!, {r9, r10, r11}
	subs r1, r1, #1
	bne .Lset_velocity
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end rope_move

@ rope_stop_points_near(rope, point, distance squared): takes the velocity from the points of the rope that are
@ not further from `point`, and returns their number.
@   r3 = points left, r4 = number, r5 = velocity, r12 = 0
	arm_func_start rope_stop_points_near
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	ldm r1, {r6, r7, r8}
	mov r3, #ROPE_POINTS
	mov r4, #0
	add r5, r0, #ROPE_VELOCITIES
	mov r12, #0
.Lnear_point:
	ldm r0!, {r9, r10, r11}
	sub r9, r9, r6
	sub r10, r10, r7
	sub r11, r11, r8
	mul r1, r9, r9
	mla r1, r10, r10, r1
	mla r1, r11, r11, r1
	cmp r2, r1
	bmi .Ltoo_far
	add r4, r4, #1
	str r12, [r5]
	str r12, [r5, #4]
	str r12, [r5, #8]
.Ltoo_far:
	add r5, r5, #POINT_SIZE
	subs r3, r3, #1
	bne .Lnear_point
	mov r0, r4
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end rope_stop_points_near

@ r0 = square root of r1, bit by bit from the highest. Overwrites r2, r3.
	arm_func_start rope_sqrt
	mov r0, #0
	.irp bit, 0x8000, 0x4000, 0x2000, 0x1000, 0x800, 0x400, 0x200, 0x100, 0x80, 0x40, 0x20, 0x10, 8, 4, 2, 1
	add r2, r0, #\bit
	mul r3, r2, r2
	cmp r3, r1
	movls r0, r2
	.endr
	bx lr
	func_end rope_sqrt

@ r1 = r1 / r0, signed; 0 if r0 is 0. Overwrites r0, r2 and r3.
@   r0 = divisor, r1 = quotient, r2 = rest, bit 31 of r3 = sign
	arm_func_start rope_div
	eor r3, r1, r0
	movs r2, r1
	rsbmi r2, r2, #0
	movs r0, r0
	mov r1, #0
	beq .Ldiv_done
	rsbmi r0, r0, #0
	.irp shift, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1
	cmp r0, r2, lsr #\shift
	suble r2, r2, r0, lsl #\shift
	addle r1, r1, #1 << \shift
	.endr
	cmp r0, r2
	addle r1, r1, #1
.Ldiv_done:
	tst r3, #0x80000000
	rsbne r1, r1, #0
	bx lr
	func_end rope_div
	.globl rope_routines_end
rope_routines_end:
