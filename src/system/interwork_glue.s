@ Thumb-to-ARM interworking glue, as GNU ld generates it (section .glue_7t, after all code): Thumb
@ code calls the Thumb half with `bl`, `bx pc` continues in ARM state at the next word, and the
@ ARM half branches on to the ARM routine, which returns straight to the caller.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ Enters the multiboot image's ARM entry point.
	thumb_func_start __mb_rom_entry_branch_from_thumb
	bx pc
	mov r8, r8
	func_end __mb_rom_entry_branch_from_thumb

	arm_func_start __mb_rom_entry_branch_change_to_arm
	b mb_rom_entry_branch
	func_end __mb_rom_entry_branch_change_to_arm

@ Calls unpack_task_resume (ARM).
	thumb_func_start __unpack_task_resume_from_thumb
	bx pc
	mov r8, r8
	func_end __unpack_task_resume_from_thumb

	arm_func_start __unpack_task_resume_change_to_arm
	b unpack_task_resume
	func_end __unpack_task_resume_change_to_arm

@ rand_below(n, r): a number below n from the random word r, the high word of the 64-bit
@ product n * r (umull_high, ARM).
	thumb_func_start rand_below
	bx pc
	mov r8, r8
	func_end rand_below

	arm_func_start __umull_high_change_to_arm
	b umull_high
	func_end __umull_high_change_to_arm
