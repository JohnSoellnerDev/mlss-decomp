@ Fills and copies memory. mem_routines_init (system/ram_routines.cpp) copies the two routines to IWRAM at the
@ start; C calls them through gMemFill, and MEM_COPY.
@
@ Both work on words: the addresses and the size have to be divisible by 4.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ iwram_fill(value, dst, size): twelve words at a time. For the rest, 0 to 12 words, it jumps into a row of
@ twelve stores. pc is two instructions ahead there, so the one behind the jump is never reached.
	.globl mem_routines
mem_routines:
	arm_func_start iwram_fill
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	.irp copy, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, lr
	mov \copy, r0
	.endr
.Lfill:
	subs r2, r2, #12 * 4
	stmiagt r1!, {r0, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
	bgt .Lfill
	sub pc, pc, r2                   @ r2 = -4 for each store to leave out
	sub pc, pc, #8
	.rept 12
	str r0, [r1], #4
	.endr
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end iwram_fill

@ The end of iwram_copy for one size of the rest: four instructions each, so that the jump can find them.
	.macro copy_rest words:vararg
	ldm r0!, {\words}
	stmia r1!, {\words}
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	.endm

@ iwram_copy(src, dst, size): eleven words at a time, and a piece of code for each size of the rest. `size` must
@ not be 0: the jump would go to the routine behind this one.
	arm_func_start iwram_copy
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.Lcopy:
	subs r2, r2, #11 * 4
	ldmge r0!, {r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
	stmiage r1!, {r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, lr}
	bgt .Lcopy
	sub pc, pc, r2, lsl #2           @ r2 = -4 for each word less than eleven
	sub pc, pc, #8
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	sub pc, pc, #8                   @ (fills up the four instructions)
	sub pc, pc, #8
	copy_rest r3, r4, r5, r6, r7, r8, r9, r10, r11, r12
	copy_rest r3, r4, r5, r6, r7, r8, r9, r10, r11
	copy_rest r3, r4, r5, r6, r7, r8, r9, r10
	copy_rest r3, r4, r5, r6, r7, r8, r9
	copy_rest r3, r4, r5, r6, r7, r8
	copy_rest r3, r4, r5, r6, r7
	copy_rest r3, r4, r5, r6
	copy_rest r3, r4, r5
	copy_rest r3, r4
	ldr r3, [r0]
	str r3, [r1]
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
	func_end iwram_copy
	.globl mem_routines_end
mem_routines_end:
