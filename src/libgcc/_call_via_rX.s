@ libgcc's _call_via_rX (lib1thumb.asm, hand-written assembly in the original): indirect calls
@ through a register.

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
