@ The inner loops of the sample mixer (mixer.s). They run in IWRAM at iwram_mix_voice, where
@ sound_driver_init unpacks them: the build assembles this file for that address, packs it (tools/lz77.py)
@ and mixer.s includes the result.
@
@ A word of the mix buffer holds one sample of both channels, left in the upper halfword, right in the
@ lower one, each the sum of sample * volume over all voices.

	.syntax unified
	.text
	.arm

	.equ POSITION_BITS, 10               @ fraction of a position in a sample

@ Adds the next sample of the voice to the word in \sum.
	.macro add_sample sum
	ldrb r0, [r1, r11, lsr #POSITION_BITS]
	add r11, r11, r12
	mla \sum, r0, r4, \sum
	.endm

@ Adds r2 samples of one voice to the mix buffer.
@   r1 = sample data, r4 = volumes of both channels, r9 = mix buffer (moves on), r11 = position in the
@   sample (moves on), r12 = step
	.global iwram_mix_voice
iwram_mix_voice:
	push {r5, r6, r7, r8, r10, lr}
	subs r2, r2, #7
	blt .Lvoice_rest
.Lvoice_block:
	ldm r9, {r3, r5, r6, r7, r8, r10, lr}
	add_sample r3
	add_sample r5
	add_sample r6
	add_sample r7
	add_sample r8
	add_sample r10
	add_sample lr
	stmia r9!, {r3, r5, r6, r7, r8, r10, lr}
	subs r2, r2, #7
	bgt .Lvoice_block
.Lvoice_rest:
	adds r2, r2, #7
	beq .Lvoice_done
.Lvoice_single:
	ldm r9, {r3}
	ldrb r0, [r1, r11, lsr #POSITION_BITS]
	mla r3, r0, r4, r3
	add r11, r11, r12
	stmia r9!, {r3}
	subs r2, r2, #1
	bgt .Lvoice_single
.Lvoice_done:
	pop {r5, r6, r7, r8, r10, lr}
	bx lr

@ Adds a constant to the next words of the mix buffer: the silence of a voice that has ended.
@   r4 = constant, r9 = mix buffer (moves on), r10 = number of words
	.global iwram_mix_constant
iwram_mix_constant:
	push {r5, r6, r7, r8, r10, lr}
	subs r10, r10, #8
	blt .Lconstant_rest
.Lconstant_block:
	ldm r9, {r0, r2, r3, r5, r6, r7, r8, lr}
	add r0, r0, r4
	add r2, r2, r4
	add r3, r3, r4
	add r5, r5, r4
	add r6, r6, r4
	add r7, r7, r4
	add r8, r8, r4
	add lr, lr, r4
	stmia r9!, {r0, r2, r3, r5, r6, r7, r8, lr}
	subs r10, r10, #8
	bgt .Lconstant_block
.Lconstant_rest:
	adds r10, r10, #8
	beq .Lconstant_done
.Lconstant_single:
	ldm r9, {r0}
	add r0, r0, r4
	stmia r9!, {r0}
	subs r10, r10, #1
	bgt .Lconstant_single
.Lconstant_done:
	pop {r5, r6, r7, r8, r10, lr}
	bx lr

@ Turns the mix buffer into the two output buffers, four samples at a time, and clears it. A sample is the
@ upper byte of the sum minus the offset.
@   r1 = left output, r2 = right output (both move on), r4 = 0xFF00FF00, r5 = offset of both channels, r6-r9 = 0, r10 = number of samples, r12 = mix buffer
	.global iwram_mix_output
iwram_mix_output:
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
.Loutput_block:
	ldm r12, {r0, r3, r11, lr}
	rsb r0, r5, r0
	rsb r3, r5, r3
	rsb r11, r5, r11
	rsb lr, r5, lr
	and r0, r4, r0, ror #16
	and r3, r4, r3, ror #16
	and r11, r4, r11
	and lr, r4, lr
	add r0, r3, r0, lsr #8               @ samples 0 and 1: right in the upper half, left below
	add r3, lr, r11, lsr #8              @ samples 2 and 3: left in the upper half, right below
	stmia r12!, {r6, r7, r8, r9}
	lsr r11, r0, #16
	add r11, r11, r3, lsl #16
	str r11, [r2], #4
	eor r0, r0, r3                       @ takes the right samples out of both words
	eor r0, r0, r11, ror #16
	str r0, [r1], #4
	subs r10, r10, #4
	bne .Loutput_block
	pop {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	bx lr
