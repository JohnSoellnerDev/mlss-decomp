@ libgcc's __modsi3 (lib1thumb.asm, hand-written assembly in the original): signed modulo.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ r0 = r0 % r1, with the sign of r0 (0 when r1 is 0, after calling __div0).
@ The same long division as __divsi3 on the absolute values, keeping only the remainder. The
@ last round may subtract the divisor / 2, / 4 or / 8 below the lowest quotient bit: those
@ steps are marked in r2 (the quotient bit rotated into the top three bits) and added back at
@ the end.
	thumb_func_start __modsi3
	movs r3, #1
	cmp r1, #0
	beq .Lmodsi3_by_zero
	bpl .Lmodsi3_divisor_positive
	rsbs r1, r1, #0
.Lmodsi3_divisor_positive:
	push {r4}
	push {r0}
	cmp r0, #0
	bpl .Lmodsi3_dividend_positive
	rsbs r0, r0, #0
.Lmodsi3_dividend_positive:
	cmp r0, r1
	blo .Lmodsi3_done
	movs r4, #1
	lsls r4, r4, #0x1c
.Lmodsi3_shift4:
	cmp r1, r4
	bhs .Lmodsi3_shift1_start
	cmp r1, r0
	bhs .Lmodsi3_shift1_start
	lsls r1, r1, #4
	lsls r3, r3, #4
	b .Lmodsi3_shift4
.Lmodsi3_shift1_start:
	lsls r4, r4, #3
.Lmodsi3_shift1:
	cmp r1, r4
	bhs .Lmodsi3_round
	cmp r1, r0
	bhs .Lmodsi3_round
	lsls r1, r1, #1
	lsls r3, r3, #1
	b .Lmodsi3_shift1
.Lmodsi3_round:
	movs r2, #0
	cmp r0, r1
	blo .Lmodsi3_half
	subs r0, r0, r1
.Lmodsi3_half:
	lsrs r4, r1, #1
	cmp r0, r4
	blo .Lmodsi3_quarter
	subs r0, r0, r4
	mov r12, r3
	movs r4, #1
	rors r3, r4
	orrs r2, r3
	mov r3, r12
.Lmodsi3_quarter:
	lsrs r4, r1, #2
	cmp r0, r4
	blo .Lmodsi3_eighth
	subs r0, r0, r4
	mov r12, r3
	movs r4, #2
	rors r3, r4
	orrs r2, r3
	mov r3, r12
.Lmodsi3_eighth:
	lsrs r4, r1, #3
	cmp r0, r4
	blo .Lmodsi3_next
	subs r0, r0, r4
	mov r12, r3
	movs r4, #3
	rors r3, r4
	orrs r2, r3
	mov r3, r12
.Lmodsi3_next:
	mov r12, r3
	cmp r0, #0
	beq .Lmodsi3_fix
	lsrs r3, r3, #4
	beq .Lmodsi3_fix
	lsrs r1, r1, #4
	b .Lmodsi3_round
.Lmodsi3_fix:
	movs r4, #0xe
	lsls r4, r4, #0x1c
	ands r2, r4
	beq .Lmodsi3_done
	mov r3, r12
	movs r4, #3
	rors r3, r4
	tst r2, r3
	beq .Lmodsi3_fix_quarter
	lsrs r4, r1, #3
	adds r0, r0, r4
.Lmodsi3_fix_quarter:
	mov r3, r12
	movs r4, #2
	rors r3, r4
	tst r2, r3
	beq .Lmodsi3_fix_half
	lsrs r4, r1, #2
	adds r0, r0, r4
.Lmodsi3_fix_half:
	mov r3, r12
	movs r4, #1
	rors r3, r4
	tst r2, r3
	beq .Lmodsi3_done
	lsrs r4, r1, #1
	adds r0, r0, r4
.Lmodsi3_done:
	pop {r4}
	cmp r4, #0
	bpl .Lmodsi3_return
	rsbs r0, r0, #0
.Lmodsi3_return:
	pop {r4}
	mov pc, lr
.Lmodsi3_by_zero:
	push {lr}
	bl __div0
	movs r0, #0
	pop {pc}
	func_end __modsi3

	.align 2, 0
