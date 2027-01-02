@ Square root, division and remainder. math_routines_init (system/ram_routines.cpp) copies the routines to IWRAM at
@ the start, up to the sine table (gSineTable, ROM data) that follows here; C calls them through
@ gSqrt, DIV and MOD.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ iwram_sqrt(x): the square root of the unsigned x, bit by bit from the highest.
	.globl math_routines
math_routines:
	arm_func_start iwram_sqrt
	mov r1, r0
	mov r0, #0
	.irp bit, 0x8000, 0x4000, 0x2000, 0x1000, 0x800, 0x400, 0x200, 0x100, 0x80, 0x40, 0x20, 0x10, 8, 4, 2, 1
	add r2, r0, #\bit
	mul r3, r2, r2
	cmp r3, r1
	movls r0, r2
	.endr
	bx lr
	func_end iwram_sqrt

@ iwram_div(a, b): a / b, rounded toward 0; 0 if b is 0. The division returns to the address in r3, one for
@ each sign of the result, with the last step still to do: "le" says that the divisor fits once more.
	arm_func_start iwram_div
	eors r12, r0, r1
	adrpl r3, .Lquotient
	adrmi r3, .Lnegative_quotient
	b .Ldivide
.Lquotient:
	addle r0, r0, #1
	bx lr
.Lnegative_quotient:
	addle r0, r0, #1
	rsb r0, r0, #0
	bx lr
	func_end iwram_div

@ iwram_modulo(a, b): a % b, with the sign of a; 0 if b is 0.
	arm_func_start iwram_modulo
	movs r0, r0
	adrpl r3, .Lremainder
	adrmi r3, .Lnegative_remainder
	b .Ldivide
.Lremainder:
	suble r2, r2, r1
	mov r0, r2
	bx lr
.Lnegative_remainder:
	suble r2, r2, r1
	mov r0, r2
	rsb r0, r0, #0
	bx lr

@ Divides |r0| by |r1|, for both routines. Returns to r3 before the last step; to the caller, with 0, if r1 is 0.
@   out: r0 = quotient, r1 = divisor, r2 = rest
.Ldivide:
	movs r2, r0
	rsbmi r2, r2, #0
	movs r1, r1
	mov r0, #0
	bxeq lr
	rsbmi r1, r1, #0
	.irp shift, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1
	subs r12, r1, r2, lsr #\shift
	suble r2, r2, r1, lsl #\shift
	addle r0, r0, #1 << \shift
	.endr
	subs r12, r1, r2
	mov pc, r3
	func_end iwram_modulo
	.globl math_routines_end
math_routines_end:
