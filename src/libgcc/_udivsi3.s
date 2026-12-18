@ libgcc's __udivsi3 (lib1thumb.asm, hand-written assembly in the original): unsigned division,
@ the same long division as __divsi3 without the signs.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ r0 = r0 / r1 (0 when r1 is 0, after calling __div0).
@ Long division by shift and subtract: the divisor is first shifted up together with its quotient
@ bit (r3), four bits at a time while it stays below the dividend and below 1 << 28, then one bit
@ at a time up to 1 << 31. Each round then subtracts the divisor, the divisor / 2, / 4 and / 8
@ where they fit and sets the matching quotient bits, and moves both down by four bits, until
@ nothing is left of the dividend or the lowest quotient bit is done.
	thumb_func_start __udivsi3
	cmp r1, #0
	beq .Ludivsi3_by_zero
	movs r3, #1
	movs r2, #0
	push {r4}
	cmp r0, r1
	blo .Ludivsi3_done
	movs r4, #1
	lsls r4, r4, #0x1c
.Ludivsi3_shift4:
	cmp r1, r4
	bhs .Ludivsi3_shift1_start
	cmp r1, r0
	bhs .Ludivsi3_shift1_start
	lsls r1, r1, #4
	lsls r3, r3, #4
	b .Ludivsi3_shift4
.Ludivsi3_shift1_start:
	lsls r4, r4, #3
.Ludivsi3_shift1:
	cmp r1, r4
	bhs .Ludivsi3_round
	cmp r1, r0
	bhs .Ludivsi3_round
	lsls r1, r1, #1
	lsls r3, r3, #1
	b .Ludivsi3_shift1
.Ludivsi3_round:
	cmp r0, r1
	blo .Ludivsi3_half
	subs r0, r0, r1
	orrs r2, r3
.Ludivsi3_half:
	lsrs r4, r1, #1
	cmp r0, r4
	blo .Ludivsi3_quarter
	subs r0, r0, r4
	lsrs r4, r3, #1
	orrs r2, r4
.Ludivsi3_quarter:
	lsrs r4, r1, #2
	cmp r0, r4
	blo .Ludivsi3_eighth
	subs r0, r0, r4
	lsrs r4, r3, #2
	orrs r2, r4
.Ludivsi3_eighth:
	lsrs r4, r1, #3
	cmp r0, r4
	blo .Ludivsi3_next
	subs r0, r0, r4
	lsrs r4, r3, #3
	orrs r2, r4
.Ludivsi3_next:
	cmp r0, #0
	beq .Ludivsi3_done
	lsrs r3, r3, #4
	beq .Ludivsi3_done
	lsrs r1, r1, #4
	b .Ludivsi3_round
.Ludivsi3_done:
	adds r0, r2, #0
	pop {r4}
	mov pc, lr
.Ludivsi3_by_zero:
	push {lr}
	bl __div0
	movs r0, #0
	pop {pc}
	func_end __udivsi3
