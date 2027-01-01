@ BIOS calls (hand-written assembly in the original): the part of the SDK's libagbsyscall that the
@ battle uses, see src/agb/libagbsyscall.s for what each of them does.

	.include "asm/macros.inc"
	.syntax unified
	.text

	thumb_func_start cpu_fast_set
	svc #0xc
	bx lr
	func_end cpu_fast_set

	thumb_func_start cpu_set
	svc #0xb
	bx lr
	func_end cpu_set

	thumb_func_start register_ram_reset
	svc #1
	bx lr
	func_end register_ram_reset

	thumb_func_start soft_reset
	ldr r3, =0x04000208
	movs r2, #0
	strb r2, [r3]
	ldr r3, =0x03007FFA
	movs r2, #0
	strb r2, [r3]
	subs r3, #0xfa
	mov sp, r3
	svc #1
	svc #0
	.pool
	func_end soft_reset
