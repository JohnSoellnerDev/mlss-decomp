@ The compiler's call helpers and signed division (libgcc, hand-written assembly in the original).

	.include "asm/macros.inc"
	.syntax unified
	.text

@ _call_via_REG: `bl _call_via_rN` calls the function whose address is in rN, switching to ARM
@ state when bit 0 of the address is clear. Each one fills a word.
	.macro call_via reg
	thumb_func_start _call_via_\reg
	bx \reg
	mov r8, r8
	func_end _call_via_\reg
	.endm

	call_via r0
	call_via r1
	call_via r2
	call_via r3
	call_via r4
	call_via r5
	call_via r6
	call_via r7
	call_via r8
	call_via r9
	call_via sl
	call_via fp
	call_via ip
	call_via sp
	call_via lr

@ r0 = r0 / r1, rounded towards zero (0 when r1 is 0, after calling __div0).
@ The division runs on the absolute values; the sign of r0 ^ r1, kept in r12, is applied at the
@ end. Long division by shift and subtract: the divisor is first shifted up together with its
@ quotient bit (r3), four bits at a time while it stays below the dividend and below 1 << 28,
@ then one bit at a time up to 1 << 31. Each round then subtracts the divisor, the divisor / 2,
@ / 4 and / 8 where they fit and sets the matching quotient bits, and moves both down by four
@ bits, until nothing is left of the dividend or the lowest quotient bit is done.
	thumb_func_start __divsi3
	cmp r1, #0
	beq .Ldivsi3_by_zero
	push {r4}
	adds r4, r0, #0
	eors r4, r1
	mov r12, r4
	movs r3, #1
	movs r2, #0
	cmp r1, #0
	bpl .Ldivsi3_divisor_positive
	rsbs r1, r1, #0
.Ldivsi3_divisor_positive:
	cmp r0, #0
	bpl .Ldivsi3_dividend_positive
	rsbs r0, r0, #0
.Ldivsi3_dividend_positive:
	cmp r0, r1
	blo .Ldivsi3_done
	movs r4, #1
	lsls r4, r4, #0x1c
.Ldivsi3_shift4:
	cmp r1, r4
	bhs .Ldivsi3_shift1_start
	cmp r1, r0
	bhs .Ldivsi3_shift1_start
	lsls r1, r1, #4
	lsls r3, r3, #4
	b .Ldivsi3_shift4
.Ldivsi3_shift1_start:
	lsls r4, r4, #3
.Ldivsi3_shift1:
	cmp r1, r4
	bhs .Ldivsi3_round
	cmp r1, r0
	bhs .Ldivsi3_round
	lsls r1, r1, #1
	lsls r3, r3, #1
	b .Ldivsi3_shift1
.Ldivsi3_round:
	cmp r0, r1
	blo .Ldivsi3_half
	subs r0, r0, r1
	orrs r2, r3
.Ldivsi3_half:
	lsrs r4, r1, #1
	cmp r0, r4
	blo .Ldivsi3_quarter
	subs r0, r0, r4
	lsrs r4, r3, #1
	orrs r2, r4
.Ldivsi3_quarter:
	lsrs r4, r1, #2
	cmp r0, r4
	blo .Ldivsi3_eighth
	subs r0, r0, r4
	lsrs r4, r3, #2
	orrs r2, r4
.Ldivsi3_eighth:
	lsrs r4, r1, #3
	cmp r0, r4
	blo .Ldivsi3_next
	subs r0, r0, r4
	lsrs r4, r3, #3
	orrs r2, r4
.Ldivsi3_next:
	cmp r0, #0
	beq .Ldivsi3_done
	lsrs r3, r3, #4
	beq .Ldivsi3_done
	lsrs r1, r1, #4
	b .Ldivsi3_round
.Ldivsi3_done:
	adds r0, r2, #0
	mov r4, r12
	cmp r4, #0
	bpl .Ldivsi3_return
	rsbs r0, r0, #0
.Ldivsi3_return:
	pop {r4}
	mov pc, lr
.Ldivsi3_by_zero:
	push {lr}
	bl __div0
	movs r0, #0
	pop {pc}
	func_end __divsi3

@ Called on a division by zero; does nothing.
	thumb_func_start __div0
	mov pc, lr
	func_end __div0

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
