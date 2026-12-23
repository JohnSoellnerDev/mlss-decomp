@ The delay loop of the MultiBoot library (multiboot.c; hand-written assembly in the original)

	.include "asm/macros.inc"
	.syntax unified
	.text

@ Waits for about r0 cycles. A turn of the loop takes as long as the memory in which it runs
@ needs: 12 cycles in EWRAM, 13 in ROM, 4 in IWRAM.
	thumb_func_start multi_boot_wait_cycles
	mov r2, pc
	lsrs r2, r2, #24
	movs r1, #12
	cmp r2, #0x02
	beq 0f
	movs r1, #13
	cmp r2, #0x08
	beq 0f
	movs r1, #4
0:
	subs r0, r0, r1
	bgt 0b
	bx lr
	func_end multi_boot_wait_cycles
