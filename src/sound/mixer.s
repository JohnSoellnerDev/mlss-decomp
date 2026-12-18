@ The sample mixer of the sound driver (hand-written assembly in the original): mixes eight
@ voices into a double-buffered pair of 8-bit output buffers that DMA 1 and 2 feed to the sound
@ FIFOs, sample rate 15768 Hz (timer 0).
@
@ Voice (0x10 bytes, eight of them at gSndVoiceSlots):
@   +0x00 envelope state (0 off, 0x80 start, 0x81 attack, 0x82 decay, 0x83 sustain, else release)
@   +0x01 envelope level      +0x02 tone (index into gToneTable; bit 15: key 60, no tuning)
@   +0x04 position in the sample, 22.10 fixed point
@   +0x08/+0x09 volumes of the two channels   +0x0A fine tuning   +0x0B key
@   +0x0C attack step   +0x0D decay step   +0x0E sustain level   +0x0F release step
@ Sample (gToneTable holds offsets to them from the table's start):
@   +0x03 flags (0x40: loops)   +0x04 rate   +0x08 loop start   +0x0C length   +0x10 8-bit data
@
@ The inner loops are ARM code in IWRAM (unpacked by sound_driver_init), entered with
@ `bl .Lcall_r0` and the address in r0:
@   sub_03001080_1  adds r2 samples of one voice (data r1, position r11, step r12) times the
@                   packed volumes r4 to the 32-bit mix buffer at r9
@   sub_0300111c_1  adds the constant r4 to the next r10 words of the mix buffer
@   sub_0300117c_0  turns the mix buffer at r12 into the 8-bit output buffers r1 and r2 (minus
@                   the offset r5) and clears it with r6-r9

	.include "asm/macros.inc"
	.syntax unified
	.text

@ sound_voices_mix(mix buffer, sample count, left output, right output): steps every voice's
@ envelope, mixes all active voices and writes the output buffers.
	thumb_func_start sound_voices_mix
	push {r4, r5, r6, r7, lr}
	mov r7, r10
	mov r6, r9
	mov r5, r8
	push {r5, r6, r7}
	push {r2, r3}
	movs r5, #0                      @ r5: sum of volume * 0x80, the offset of unsigned samples
	ldr r6, .Lvoices
	movs r7, #8
	mov r9, r0
	mov r10, r1
.Lvoice_loop:
	ldrb r0, [r6]
	cmp r0, #0
	beq .Lnext_voice
	cmp r0, #0x80
	beq .Lenv_start
	ldrb r1, [r6, #1]
	cmp r0, #0x81
	beq .Lenv_attack
	cmp r0, #0x82
	beq .Lenv_decay
	cmp r0, #0x83
	beq .Lenv_done
	ldrb r2, [r6, #0xf]              @ release: level -= release step, off at 0
	subs r1, r1, r2
	bhi .Lenv_set_level
	movs r0, #0
	strb r0, [r6]
	b .Lnext_voice
.Lenv_start:
	adds r0, #1                      @ start: attack from the attack step
	ldrb r1, [r6, #0xc]
	b .Lenv_set_state
.Lenv_attack:
	ldrb r2, [r6, #0xc]              @ attack: level += attack step, decay from 0xFF
	adds r1, r1, r2
	cmp r1, #0xff
	bmi .Lenv_set_level
	movs r1, #0xff
	adds r0, #1
	b .Lenv_set_state
.Lenv_decay:
	ldrb r2, [r6, #0xd]              @ decay: on to sustain at the sustain level
	subs r1, r1, r2
	bhs .Lenv_sustain
	ldrb r2, [r6, #0xe]
	cmp r0, r2
	bhi .Lenv_set_level
.Lenv_sustain:
	adds r0, #1
	ldrb r1, [r6, #0xe]
.Lenv_set_state:
	strb r0, [r6]
.Lenv_set_level:
	strb r1, [r6, #1]
.Lenv_done:
	ldrb r4, [r6, #9]                @ r4 = both volumes * level / 256, one per halfword
	lsls r4, r4, #0x10
	ldrb r0, [r6, #8]
	orrs r4, r0
	muls r4, r1, r4
	lsrs r4, r4, #8
	movs r0, #0xff
	lsls r0, r0, #8
	bics r4, r0
	lsls r1, r4, #7
	adds r5, r5, r1
	bl .Lmix_voice
.Lnext_voice:
	adds r6, #0x10
	subs r7, #1
	bne .Lvoice_loop
	pop {r1, r2}                     @ output buffers
	mov r12, r9
	movs r0, #0xff
	lsls r4, r0, #0x10
	adds r4, r4, r0
	lsls r4, r4, #8                  @ 0xFF00FF00
	movs r6, #0
	movs r7, #0
	mov r8, r6
	mov r9, r6
	ldr r0, .Lmix_output
	bl .Lcall_r0
	pop {r3, r4, r5}
	mov r8, r3
	mov r9, r4
	mov r10, r5
	pop {r4, r5, r6, r7, pc}

@ Mixes the voice at r6 (packed volumes r4) into the mix buffer at r9, r10 samples. Stops at the
@ end of the sample or jumps back to its loop start; a voice that ends fills the rest of the
@ buffer with its silence level (volume * 0x80).
	.align 2, 0
.Lmix_voice:
	push {r4, r5, r6, r7, lr}
	mov r7, r10
	mov r5, r9
	mov r3, r8
	push {r3, r5, r7}
	ldrh r2, [r6, #2]
	ldr r1, .Ltones
	lsls r0, r2, #0x11
	lsrs r0, r0, #0xf
	ldr r7, [r1, r0]
	adds r7, r7, r1                  @ r7: the sample
	lsls r2, r2, #0x11
	blo .Lmix_key
	ldr r0, [r7, #4]                 @ bit 15: key 60 without fine tuning
	movs r1, #0x3c
	movs r2, #0
	b .Lmix_pitch
.Lmix_key:
	ldr r0, [r7, #4]
	ldrb r1, [r6, #0xb]
	ldrb r2, [r6, #0xa]
.Lmix_pitch:
	bl pitch_table_lookup
	mov r12, r0                      @ r12: step
	ldr r0, [r6, #4]
	mov r11, r0                      @ r11: position
.Lmix_loop:
	ldr r0, [r7, #0xc]               @ steps left to the end of the sample, rounded up
	lsls r0, r0, #0xa
	mov r1, r11
	subs r0, r0, r1
	add r0, r12
	subs r0, #1
	mov r2, r10
	mov r1, r12
	muls r1, r2, r1
	cmp r1, r0
	blo .Lmix_count
	mov r1, r12
	bl __udivsi3                     @ only up to the end of the sample
	adds r2, r0, #0
.Lmix_count:
	movs r0, #0
	subs r0, r0, r2
	add r10, r0
	adds r1, r7, #0
	adds r1, #0x10
	ldr r0, .Lmix_add
	bl .Lcall_r0
	ldr r0, [r7, #0xc]
	lsls r0, r0, #0xa
	cmp r11, r0
	blt .Lmix_done
	ldrb r1, [r7, #3]                @ at the end: loop or stop
	movs r0, #0x40
	ands r0, r1
	beq .Lmix_stop
	ldr r0, [r7, #8]
	ldr r1, [r7, #0xc]
	subs r0, r0, r1
	lsls r0, r0, #0xa
	add r11, r0
	mov r0, r10
	cmp r0, #0
	beq .Lmix_done
	b .Lmix_loop
.Lmix_stop:
	movs r0, #0
	strb r0, [r6]
	mov r0, r10
	cmp r0, #0
	beq .Lmix_done
	movs r0, #0x80
	muls r4, r0, r4
	ldr r0, .Lmix_fill
	bl .Lcall_r0
.Lmix_done:
	mov r0, r11
	str r0, [r6, #4]
	pop {r3, r4, r5}
	mov r8, r3
	mov r9, r4
	mov r10, r5
	pop {r4, r5, r6, r7, pc}
	func_end sound_voices_mix

@ Unpacks the ARM mixing routines into IWRAM (BIOS 0x11 LZ77UnCompWram), clears the voices and
@ the buffer flags, turns the sound hardware on (master enable, bias 0x200, FIFOs reset and
@ cleared), points DMA 1 at FIFO A and DMA 2 at FIFO B (four words per FIFO request, repeat),
@ routes FIFO A left and FIFO B right at full volume on timer 0 and starts timer 0 with a
@ reload of -1064 (16.78 MHz / 1064 = 15768 Hz).
	thumb_func_start sound_driver_init
	adr r0, .Lmixer_lz
	ldr r1, .Lmixer_code
	svc #0x11
	ldr r0, .Lvoices_init
	movs r1, #0
	movs r2, #0x10
.Lclear_voices:
	stm r0!, {r1}
	subs r2, #1
	bne .Lclear_voices
	ldr r0, .Lbuf_flags_init
	movs r1, #1
	strb r1, [r0]
	strb r1, [r0, #1]
	movs r2, #0
	strb r2, [r0, #2]
	ldr r3, .Lsound_regs
	movs r0, #0x80
	strh r0, [r3, #0x24]             @ SOUNDCNT_X
	movs r1, #0x42
	lsls r1, r1, #8
	strh r1, [r3, #0x28]             @ SOUNDBIAS
	movs r0, #0x88
	lsls r0, r0, #8
	strh r0, [r3, #0x22]             @ SOUNDCNT_H: reset both FIFOs
	movs r0, #0
	movs r1, #8
.Lclear_fifos:
	str r0, [r3, #0x40]              @ FIFO_A
	str r0, [r3, #0x44]              @ FIFO_B
	subs r1, #1
	bne .Lclear_fifos
	ldr r2, .Ldma_regs
	movs r0, #0x40
	adds r0, r0, r3
	str r0, [r2, #0x10]              @ DMA1DAD
	adds r0, #4
	str r0, [r2, #0x1c]              @ DMA2DAD
	ldr r0, .Lout_left
	str r0, [r2, #0xc]               @ DMA1SAD
	ldr r0, .Lout_right
	str r0, [r2, #0x18]              @ DMA2SAD
	movs r0, #0xb6
	movs r1, #4
	lsls r0, r0, #0x18
	orrs r0, r1
	str r0, [r2, #0x14]              @ DMA1CNT
	str r0, [r2, #0x20]              @ DMA2CNT
	ldr r1, .Lsoundcnt_h
	strh r1, [r3, #0x22]             @ SOUNDCNT_H
	ldr r2, .Ltimer_regs
	movs r0, #0
	strh r0, [r2, #2]                @ TM0CNT_H
	ldr r1, .Ltimer_reload
	strh r1, [r2]                    @ TM0CNT_L
	movs r0, #0x80
	strh r0, [r2, #2]
	bx lr
	func_end sound_driver_init

@ The ARM routines (sub_03001080_1 up to the end of sub_0300117c_0), LZ77-compressed: taken from
@ baserom.gba like the data between the code units.
.Lmixer_lz:
	.incbin "baserom.gba", 0x19B580, 0x121
	.align 2, 0

@ `bl .Lcall_r0` calls the ARM routine at r0.
.Lcall_r0:
	bx r0

@ Called once per frame (a half buffer of 0x108 samples lasts one frame): switches the playing
@ half (byte 2 of the buffer flags) and clears that half's mixed flag. Back at the first half, it restarts both
@ sound DMAs at the start of their buffers (control 0x8440, then 0x0440 to stop, then 0xB600).
	non_word_aligned_thumb_func_start sound_dma_flip
	ldr r3, .Lbuf_flags_flip
	movs r2, #0
	ldrb r0, [r3, #2]
	movs r1, #1
	eors r0, r1
	strb r0, [r3, #2]
	strb r2, [r3, r0]
	bne .Lflip_done
	ldr r3, .Ldma_regs
	ldr r1, .Ldma_restart
	strh r1, [r3, #0x16]             @ DMA1CNT_H
	strh r1, [r3, #0x22]             @ DMA2CNT_H
	mov r8, r8
	mov r8, r8
	ldr r1, .Ldma_stop
	strh r1, [r3, #0x16]
	strh r1, [r3, #0x22]
	mov r8, r8
	movs r1, #0xb6
	lsls r1, r1, #8
	strh r1, [r3, #0x16]
	strh r1, [r3, #0x22]
.Lflip_done:
	bx lr
	func_end sound_dma_flip

@ Mixes the next 0x108 samples into the half of the output buffers that is neither playing nor
@ mixed yet, if there is one, and marks it as mixed.
	thumb_func_start sound_buffer_kick
	ldr r3, .Lbuf_flags
	ldrb r1, [r3]
	cmp r1, #0
	bne .Lkick_second
	ldrb r0, [r3, #2]
	cmp r0, #0
	beq .Lkick_second
	movs r1, #1
	strb r1, [r3]
	ldr r2, .Lkick_first_half
	b .Lkick_mix
.Lkick_second:
	ldrb r2, [r3, #1]
	cmp r2, #0
	bne .Lkick_done
	ldrb r0, [r3, #2]
	cmp r0, #1
	beq .Lkick_done
	movs r1, #1
	strb r1, [r3, #1]
	ldr r2, .Lkick_second_half
.Lkick_mix:
	ldr r0, .Lmix_buffer
	movs r1, #0x21
	lsls r1, r1, #3
	adds r3, r1, r1
	adds r3, r3, r2                  @ right channel 0x210 bytes after the left one
	push {lr}
	bl sound_voices_mix
	pop {pc}
.Lkick_done:
	bx lr

@ Literal pool of the file. 0x030011D8: buffer flags (half 0 mixed, half 1 mixed, half playing);
@ 0x030011E0: mix buffer (0x108 words); 0x03001600 and 0x03001810: left and right output
@ buffers, two halves of 0x108 bytes each.
	.align 2, 0
.Lvoices:
	.4byte gSndVoiceSlots
.Lmix_output:
	.4byte sub_0300117c_0
.Ltones:
	.4byte gToneTable
.Lmix_add:
	.4byte sub_03001080_1
.Lmix_fill:
	.4byte sub_0300111c_1
.Lmixer_code:
	.4byte sub_03001080_1
.Lvoices_init:
	.4byte gSndVoiceSlots
.Lbuf_flags_init:
	.4byte 0x030011D8
.Lsound_regs:
	.4byte 0x04000060
.Ldma_regs:
	.4byte 0x040000B0
.Lout_left:
	.4byte 0x03001600
.Lout_right:
	.4byte 0x03001810
.Lsoundcnt_h:
	.4byte 0x120E
.Ltimer_regs:
	.4byte 0x04000100
.Ltimer_reload:
	.4byte -1064
.Lbuf_flags_flip:
	.4byte 0x030011D8
.Ldma_restart:
	.4byte 0x8440
.Ldma_stop:
	.4byte 0x0440
.Lbuf_flags:
	.4byte 0x030011D8
.Lkick_first_half:
	.4byte 0x03001600
.Lkick_second_half:
	.4byte 0x03001708
.Lmix_buffer:
	.4byte 0x030011E0
	func_end sound_buffer_kick
