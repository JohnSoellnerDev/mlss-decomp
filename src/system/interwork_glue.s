@ Thumb-to-ARM interworking glue, as GNU ld generates it (section .glue_7t, after all code): Thumb
@ code calls the Thumb half with `bl`, `bx pc` continues in ARM state at the next word, and the
@ ARM half branches on to the ARM routine, which returns straight to the caller.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ Enters the multiboot image's ARM entry point.
	thumb_func_start sub_081DE840
	bx pc
	mov r8, r8
	func_end sub_081DE840

	arm_func_start sub_081DE844
	b mb_rom_entry_branch
	func_end sub_081DE844

@ Calls irq_registry_hook (ARM).
	thumb_func_start sub_081DE848
	bx pc
	mov r8, r8
	func_end sub_081DE848

	arm_func_start sub_081DE84C
	b irq_registry_hook
	func_end sub_081DE84C

@ rand_below(n, r): a number below n from the random word r, the high word of the 64-bit
@ product n * r (thunk_set_r0_91_jump, ARM).
	thumb_func_start rand_below
	bx pc
	mov r8, r8
	func_end rand_below

	arm_func_start sub_081DE854
	b thunk_set_r0_91_jump
	func_end sub_081DE854
