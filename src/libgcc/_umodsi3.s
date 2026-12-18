@ libgcc's __umodsi3 (lib1thumb.asm, hand-written assembly in the original): unsigned modulo.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ r0 = r0 % r1 (0 when r1 is 0, after calling __div0).
@ The long division of __udivsi3, keeping only the remainder. The last round may subtract the
@ divisor / 2, / 4 or / 8 below the lowest quotient bit: those steps are marked in r2 (the
@ quotient bit rotated into the top three bits) and added back at the end.
	thumb_func_start __umodsi3
	cmp r1, #0
	beq .Lumodsi3_by_zero
	movs r3, #1
	cmp r0, r1
	bhs .Lumodsi3_start
	mov pc, lr
.Lumodsi3_start:
	push {r4}
	movs r4, #1
	lsls r4, r4, #0x1c
.Lumodsi3_shift4:
	cmp r1, r4
	bhs .Lumodsi3_shift1_start
	cmp r1, r0
	bhs .Lumodsi3_shift1_start
	lsls r1, r1, #4
	lsls r3, r3, #4
	b .Lumodsi3_shift4
.Lumodsi3_shift1_start:
	lsls r4, r4, #3
.Lumodsi3_shift1:
	cmp r1, r4
	bhs .Lumodsi3_round
	cmp r1, r0
	bhs .Lumodsi3_round
	lsls r1, r1, #1
	lsls r3, r3, #1
	b .Lumodsi3_shift1
.Lumodsi3_round:
	movs r2, #0
	cmp r0, r1
	blo .Lumodsi3_half
	subs r0, r0, r1
.Lumodsi3_half:
	lsrs r4, r1, #1
	cmp r0, r4
	blo .Lumodsi3_quarter
	subs r0, r0, r4
	mov r12, r3
	movs r4, #1
	rors r3, r4
	orrs r2, r3
	mov r3, r12
.Lumodsi3_quarter:
	lsrs r4, r1, #2
	cmp r0, r4
	blo .Lumodsi3_eighth
	subs r0, r0, r4
	mov r12, r3
	movs r4, #2
	rors r3, r4
	orrs r2, r3
	mov r3, r12
.Lumodsi3_eighth:
	lsrs r4, r1, #3
	cmp r0, r4
	blo .Lumodsi3_next
	subs r0, r0, r4
	mov r12, r3
	movs r4, #3
	rors r3, r4
	orrs r2, r3
	mov r3, r12
.Lumodsi3_next:
	mov r12, r3
	cmp r0, #0
	beq .Lumodsi3_fix
	lsrs r3, r3, #4
	beq .Lumodsi3_fix
	lsrs r1, r1, #4
	b .Lumodsi3_round
.Lumodsi3_fix:
	movs r4, #0xe
	lsls r4, r4, #0x1c
	ands r2, r4
	bne .Lumodsi3_fix_eighth
	pop {r4}
	mov pc, lr
.Lumodsi3_fix_eighth:
	mov r3, r12
	movs r4, #3
	rors r3, r4
	tst r2, r3
	beq .Lumodsi3_fix_quarter
	lsrs r4, r1, #3
	adds r0, r0, r4
.Lumodsi3_fix_quarter:
	mov r3, r12
	movs r4, #2
	rors r3, r4
	tst r2, r3
	beq .Lumodsi3_fix_half
	lsrs r4, r1, #2
	adds r0, r0, r4
.Lumodsi3_fix_half:
	mov r3, r12
	movs r4, #1
	rors r3, r4
	tst r2, r3
	beq .Lumodsi3_done
	lsrs r4, r1, #1
	adds r0, r0, r4
.Lumodsi3_done:
	pop {r4}
	mov pc, lr
.Lumodsi3_by_zero:
	push {lr}
	bl __div0
	movs r0, #0
	pop {pc}
	func_end __umodsi3

	.align 2, 0
