@ Pitch lookup of the sound driver (hand-written assembly in the original), with its two tables.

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
	adr r3, gPitchSelectTable
	ldrb r1, [r1, r3]
	adr r3, gPitchTable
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

@ 0x800000 * 2^(n/12) for the semitones n = 0-12 of the top octave
	.global gPitchTable
gPitchTable:
	.4byte 8388608, 8887420, 9415894, 9975792, 10568983
	.4byte 11197448, 11863283, 12568710, 13316085, 14107900
	.4byte 14946800, 15835583, 16777216

@ One byte per MIDI key: the number of octaves below the top one in the high nibble, the semitone in the low nibble
	.global gPitchSelectTable
gPitchSelectTable:
	.set key, 0
	.rept 128
	.byte (10 - key / 12) << 4 | key % 12
	.set key, key + 1
	.endr
	func_end pitch_table_lookup
