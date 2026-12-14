@ BIOS call wrappers (hand-written assembly in the original): each one issues a software
@ interrupt with the caller's arguments still in r0-r3 and returns what the BIOS leaves in r0.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ BIOS 0x0A ArcTan2: angle of the vector (r0, r1), 0-0xFFFF for a full turn.
	thumb_func_start arc_tan2
	svc #0xa
	bx lr
	func_end arc_tan2

@ BIOS 0x0E BgAffineSet: background rotation/scaling parameters from r0 into r1, r2 entries.
	thumb_func_start bg_affine_set
	svc #0xe
	bx lr
	func_end bg_affine_set

@ BIOS 0x0C CpuFastSet: copies or fills 32-byte blocks (r0 source, r1 destination, r2 control).
	thumb_func_start cpu_fast_set
	svc #0xc
	bx lr
	func_end cpu_fast_set

@ BIOS 0x0B CpuSet: copies or fills halfwords or words (r0 source, r1 destination, r2 control).
	thumb_func_start cpu_set
	svc #0xb
	bx lr
	func_end cpu_set

@ BIOS 0x04 IntrWait: halts until one of the interrupts in r1 occurs (r0: discard old flags).
@ r2 is cleared before the call.
	thumb_func_start intr_wait
	movs r2, #0
	svc #4
	bx lr
	func_end intr_wait

@ BIOS 0x0F ObjAffineSet: sprite rotation/scaling matrices from r0 into r1 (r2 entries, r3
@ bytes between the outputs).
	thumb_func_start obj_affine_set
	svc #0xf
	bx lr
	func_end obj_affine_set

@ BIOS 0x01 RegisterRamReset: clears the memory areas and I/O registers selected by r0.
	thumb_func_start register_ram_reset
	svc #1
	bx lr
	func_end register_ram_reset

@ BIOS 0x19 SoundBias with r0 = 0: lowers the sound bias to 0.
	thumb_func_start sound_bias_off
	movs r0, #0
	svc #0x19
	bx lr
	func_end sound_bias_off

@ BIOS 0x19 SoundBias with r0 = 1: raises the sound bias to the middle level (0x200).
	thumb_func_start sound_bias_on
	movs r0, #1
	svc #0x19
	bx lr
	func_end sound_bias_on

@ BIOS 0x05 VBlankIntrWait: halts until the next V-blank interrupt (r2 cleared as in intr_wait).
	thumb_func_start vblank_intr_wait
	movs r2, #0
	svc #5
	bx lr
	func_end vblank_intr_wait

@ Soft reset: turns interrupts off (REG_IME), clears the BIOS's restart flag at 0x03007FFA (0 =
@ restart from the ROM), moves the stack to 0x03007F00, then BIOS 0x01 RegisterRamReset with
@ the flags in r0 and BIOS 0x00 SoftReset. Does not return.
	thumb_func_start sub_081DB79C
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
	func_end sub_081DB79C
