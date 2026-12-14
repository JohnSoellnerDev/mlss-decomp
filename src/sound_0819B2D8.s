@ Pitch lookup of the sound driver (hand-written assembly in the original). It sits right in
@ front of its two tables (ROM data): gPitchTable, 13 words 0x800000 * 2^(n/12) for the semitones
@ n = 0-12 of the top octave, and gPitchSelectTable, one byte per MIDI key with the number of
@ octaves below the top one in the high nibble and the semitone in the low nibble.

	.include "asm/macros.inc"
	.syntax unified
	.text

@ r0 = sample rate field of the sample, r1 = key, r2 = fine tuning (0-255, in 256ths of a
@ semitone). Returns the step through the sample per output sample (22.10 fixed point): the
@ semitone's table value, interpolated towards the next one by the fine tuning, shifted down by
@ the octave, multiplied by the sample's rate (high word of the 64-bit product) and corrected
@ by 1 + 0x0A08 / 0x10000 for the mixing rate. The multiplications run in ARM state.
	thumb_func_start pitch_table_lookup
	mov r12, r0
	add r3, pc, #0x68                @ gPitchSelectTable
	ldrb r1, [r1, r3]
	add r3, pc, #0x30                @ gPitchTable
	lsls r0, r1, #0x1c
	lsrs r0, r0, #0x1a
	adds r0, r0, r3
	ldr r3, [r0]
	ldr r0, [r0, #4]
	subs r0, r0, r3
	muls r0, r2, r0
	lsrs r0, r0, #8
	adds r3, r3, r0
	lsrs r1, r1, #4
	lsrs r3, r1
	ldr r2, .Lrate_fix
	bx pc
	.align 2, 0
	.arm
	umull r0, r1, r12, r3
	umull r3, r0, r1, r2
	add r0, r0, r1
	bx lr
.Lrate_fix:
	.4byte 0x0A080000
	func_end pitch_table_lookup
