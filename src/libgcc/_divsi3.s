@ libgcc's __divsi3 (lib1thumb.asm, hand-written assembly in the original): signed division.

	.include "asm/macros.inc"
	.syntax unified
	.text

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

	.align 2, 0
