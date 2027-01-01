@ The part of Nintendo's sound driver (the SDK's "MusicPlayer2000") that was hand-written assembly in the
@ original: the mixer, the commands of the songs and the frame of the music players. The rest is m4a.c.

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ REG_VCOUNT, 0x04000006
	.equ REG_SOUND1CNT_L, 0x04000060
	.equ REG_DMA1SAD, 0x040000bc
	.equ SOUND_MAIN_RAM_SIZE, 0x400
	.equ SOUND_INFO_PTR, 0x03007ff0  @ where the driver keeps the address of its struct SoundInfo
	.equ IDENT, 0x68736d53           @ "Smsh": the struct is set up and not in use
	.equ PCM_BUFFER_SIZE, 0x630      @ of the right side; the left side follows
	.equ PLY_TABLE_SIZE, 0x24        @ entries of gMPlayJumpTableTemplate
	.equ CHANNEL_SIZE, 0x40
	.equ TRACK_SIZE, 0x50

@ SoundChannel.status
	.equ STATUS_START, 0x80
	.equ STATUS_STOP, 0x40           @ released
	.equ STATUS_LOOP, 0x10           @ the sample loops
	.equ STATUS_ECHO, 0x04
	.equ STATUS_ENVELOPE, 0x03       @ mask: 3 attack, 2 decay, 1 sustain
	.equ STATUS_ATTACK, 3
	.equ STATUS_DECAY, 2
	.equ STATUS_ON, 0xc7

@ SoundChannel.type and the first byte of an instrument
	.equ TYPE_CGB, 0x07              @ mask: number of the Game Boy channel, 0 for a sample
	.equ TYPE_FIXED, 0x08            @ always at the rate of the mixer
	.equ TYPE_KEY_SPLIT, 0x40        @ another instrument for each range of keys
	.equ TYPE_DRUMS, 0x80            @ another instrument for each key

@ SoundChannel.cgbChanged
	.equ CGB_VOLUME_CHANGED, 1
	.equ CGB_PITCH_CHANGED, 2

@ MusicTrack.flags
	.equ TRACK_ON, 0x80
	.equ TRACK_START, 0x40
	.equ TRACK_PITCH_CHANGED, 0x0c
	.equ TRACK_VOLUME_CHANGED, 0x03
	.equ TRACK_CHANGED, 0x0f

@ struct WaveData
	.equ WAVE_STATUS, 0x03
	.equ WAVE_LOOP, 0xc0             @ mask in WAVE_STATUS
	.equ WAVE_LOOP_START, 0x08
	.equ WAVE_SIZE, 0x0c
	.equ WAVE_DATA, 0x10

@ struct SoundInfo
	.equ INFO_IDENT, 0x00
	.equ INFO_DMA_COUNTER, 0x04
	.equ INFO_REVERB, 0x05
	.equ INFO_CHANNEL_COUNT, 0x06
	.equ INFO_MASTER_VOLUME, 0x07
	.equ INFO_DMA_PERIOD, 0x0B
	.equ INFO_MAX_LINES, 0x0C
	.equ INFO_SAMPLES_PER_FRAME, 0x10
	.equ INFO_DIV_FREQ, 0x18
	.equ INFO_MPLAY_MAIN, 0x20
	.equ INFO_FIRST_PLAYER, 0x24
	.equ INFO_CGB_SOUND, 0x28
	.equ INFO_CGB_OSC_OFF, 0x2C
	.equ INFO_CHANNELS, 0x50
	.equ INFO_PCM_BUFFER, 0x350

@ struct SoundChannel
	.equ CHAN_STATUS, 0x00
	.equ CHAN_TYPE, 0x01
	.equ CHAN_RIGHT_VOLUME, 0x02
	.equ CHAN_LEFT_VOLUME, 0x03
	.equ CHAN_ATTACK, 0x04
	.equ CHAN_DECAY, 0x05
	.equ CHAN_SUSTAIN, 0x06
	.equ CHAN_RELEASE, 0x07
	.equ CHAN_KEY, 0x08
	.equ CHAN_ENVELOPE, 0x09
	.equ CHAN_ENVELOPE_RIGHT, 0x0A
	.equ CHAN_ENVELOPE_LEFT, 0x0B
	.equ CHAN_ECHO_VOLUME, 0x0C
	.equ CHAN_ECHO_LENGTH, 0x0D
	.equ CHAN_GATE_TIME, 0x10
	.equ CHAN_MIDI_KEY, 0x11
	.equ CHAN_VELOCITY, 0x12
	.equ CHAN_PRIORITY, 0x13
	.equ CHAN_RHYTHM_PAN, 0x14
	.equ CHAN_SAMPLES_LEFT, 0x18
	.equ CHAN_FRACTION, 0x1C
	.equ CHAN_CGB_CHANGED, 0x1D
	.equ CHAN_CGB_LENGTH, 0x1E
	.equ CHAN_CGB_SWEEP, 0x1F
	.equ CHAN_FREQUENCY, 0x20
	.equ CHAN_WAVE, 0x24
	.equ CHAN_POSITION, 0x28
	.equ CHAN_TRACK, 0x2C
	.equ CHAN_PREV, 0x30
	.equ CHAN_NEXT, 0x34

@ struct MusicPlayer
	.equ PLAYER_STATUS, 0x04
	.equ PLAYER_TRACK_COUNT, 0x08
	.equ PLAYER_COMMAND, 0x0A
	.equ PLAYER_CLOCK, 0x0C
	.equ PLAYER_TEMPO_SONG, 0x1C
	.equ PLAYER_TEMPO_SCALE, 0x1E
	.equ PLAYER_TEMPO, 0x20
	.equ PLAYER_TEMPO_COUNTER, 0x22
	.equ PLAYER_TRACKS, 0x2C
	.equ PLAYER_VOICES, 0x30
	.equ PLAYER_IDENT, 0x34
	.equ PLAYER_NEXT_MAIN, 0x38
	.equ PLAYER_NEXT_PLAYER, 0x3C

@ struct MusicTrack
	.equ TRACK_FLAGS, 0x00
	.equ TRACK_WAIT, 0x01
	.equ TRACK_PATTERN_LEVEL, 0x02
	.equ TRACK_REPEATS, 0x03
	.equ TRACK_GATE_TIME, 0x04
	.equ TRACK_KEY, 0x05
	.equ TRACK_VELOCITY, 0x06
	.equ TRACK_RUNNING_STATUS, 0x07
	.equ TRACK_PITCH, 0x09
	.equ TRACK_KEY_SHIFT, 0x0A
	.equ TRACK_TUNE, 0x0C
	.equ TRACK_BEND, 0x0E
	.equ TRACK_BEND_RANGE, 0x0F
	.equ TRACK_VOLUME_RIGHT, 0x10
	.equ TRACK_VOLUME_LEFT, 0x11
	.equ TRACK_VOLUME, 0x12
	.equ TRACK_VOLUME_X, 0x13
	.equ TRACK_PAN, 0x14
	.equ TRACK_LFO_VALUE, 0x16
	.equ TRACK_LFO_DEPTH, 0x17
	.equ TRACK_LFO_TARGET, 0x18
	.equ TRACK_LFO_SPEED, 0x19
	.equ TRACK_LFO_PHASE, 0x1A
	.equ TRACK_LFO_DELAY, 0x1B
	.equ TRACK_LFO_DELAY_COUNTER, 0x1C
	.equ TRACK_PRIORITY, 0x1D
	.equ TRACK_ECHO_VOLUME, 0x1E
	.equ TRACK_CHANNELS, 0x20
	.equ TRACK_VOICE, 0x24
	.equ TRACK_VOICE_WAVE, 0x28
	.equ TRACK_VOICE_KEYS, 0x2C
	.equ TRACK_COMMAND, 0x40
	.equ TRACK_PATTERN_STACK, 0x44

@ High word of a 32 bit multiplication: (r0 * r1) >> 32
	thumb_func_start umul_high
	adr r2, .Lumul_high_arm
	bx r2
	.arm
.Lumul_high_arm:
	umull r2, r3, r0, r1
	add r0, r3, #0
	bx lr

@ Called once a frame by the main loop: runs the music players and the Game Boy channels, then mixes the next
@ frame's samples in RAM (sound_main_ram). ident is counted up while the driver works on its variables.
	thumb_func_start sound_main
	ldr r0, .Lmain_sound_info_ptr
	ldr r0, [r0]
	ldr r2, .Lmain_ident
	ldr r3, [r0, #INFO_IDENT]
	cmp r2, r3
	beq .Lmain_locked               @ not set up, or busy: nothing to do
	bx lr
.Lmain_locked:
	adds r3, #1
	str r3, [r0, #INFO_IDENT]
	push {r4, r5, r6, r7, lr}
	mov r1, r8
	mov r2, r9
	mov r3, r10
	mov r4, r11
	push {r0, r1, r2, r3, r4}
	sub sp, #0x18
	ldrb r1, [r0, #INFO_MAX_LINES]  @ 0: all channels, whatever it takes
	cmp r1, #0
	beq .Lmain_store_limit          @ else the line of the display after which it gives up; lines from VBlank on count as 0, 1, ...
	ldr r2, .Lmain_vcount
	ldrb r2, [r2]
	cmp r2, #0xa0
	bhs .Lmain_line_limit
	adds r2, #0xe4
.Lmain_line_limit:
	adds r1, r1, r2
.Lmain_store_limit:
	str r1, [sp, #0x14]
	ldr r3, [r0, #INFO_MPLAY_MAIN]
	cmp r3, #0
	beq .Lmain_cgb
	ldr r0, [r0, #INFO_FIRST_PLAYER]
	bl call_r3
	ldr r0, [sp, #0x18]
.Lmain_cgb:
	ldr r3, [r0, #INFO_CGB_SOUND]
	bl call_r3
	ldr r0, [sp, #0x18]
	ldr r3, [r0, #INFO_SAMPLES_PER_FRAME]
	mov r8, r3
	ldr r5, .Lmain_buffer_offset
	adds r5, r5, r0                 @ this frame's part of the buffers
	ldrb r4, [r0, #INFO_DMA_COUNTER]
	subs r7, r4, #1
	bls .Lmain_mix
	ldrb r1, [r0, #INFO_DMA_PERIOD]
	subs r1, r1, r7
	mov r2, r8
	muls r2, r1, r2
	adds r5, r5, r2
.Lmain_mix:
	str r5, [sp, #8]
	ldr r6, .Lmain_buffer_size
	ldr r3, .Lmain_ram_code
	bx r3
	.align 2, 0
.Lmain_sound_info_ptr:
	.4byte SOUND_INFO_PTR
.Lmain_ident:
	.4byte IDENT
.Lmain_ram_code:
	.4byte gSoundMainRam + 1
.Lmain_vcount:
	.4byte REG_VCOUNT
.Lmain_buffer_offset:
	.4byte INFO_PCM_BUFFER
.Lmain_buffer_size:
	.4byte PCM_BUFFER_SIZE

	.bss
	.global gSoundMainRam
gSoundMainRam:
	.space SOUND_MAIN_RAM_SIZE
	.text

@ Runs in RAM (gSoundMainRam, copied by m4a_sound_init). First clears the part of the two buffers for this frame, or
@ fills it with the reverb: the sum of the samples of this and the next part of both buffers, scaled.
@   in: r0 info, r5 right buffer, r6 distance to the left buffer, r8 samples per frame, r4 frames until the DMA restarts
	thumb_func_start sound_main_ram
	ldrb r3, [r0, #INFO_REVERB]
	cmp r3, #0
	beq .Lclear_buffer
	adr r1, .Lreverb_arm
	bx r1
	.align 2, 0
	.arm
.Lreverb_arm:
	cmp r4, #2
	addeq r7, r0, #INFO_PCM_BUFFER
	addne r7, r5, r8
	mov r4, r8
.Lreverb_loop:
	ldrsb r0, [r5, r6]
	ldrsb r1, [r5]
	add r0, r0, r1
	ldrsb r1, [r7, r6]
	add r0, r0, r1
	ldrsb r1, [r7], #1
	add r0, r0, r1
	mul r1, r0, r3
	asr r0, r1, #9
	tst r0, #0x80
	addne r0, r0, #1
	strb r0, [r5, r6]
	strb r0, [r5], #1
	subs r4, r4, #1
	bgt .Lreverb_loop
	adr r0, .Lmix_channels+1
	bx r0
	.thumb
.Lclear_buffer:
	movs r0, #0
	mov r1, r8
	adds r6, r6, r5
	lsrs r1, r1, #3
	bcc .Lclear_8
	stm r5!, {r0}
	stm r6!, {r0}
.Lclear_8:
	lsrs r1, r1, #1
	bcc .Lclear_16_loop
	stm r5!, {r0}
	stm r6!, {r0}
	stm r5!, {r0}
	stm r6!, {r0}
.Lclear_16_loop:
	stm r5!, {r0}
	stm r6!, {r0}
	stm r5!, {r0}
	stm r6!, {r0}
	stm r5!, {r0}
	stm r6!, {r0}
	stm r5!, {r0}
	stm r6!, {r0}
	subs r1, #1
	bgt .Lclear_16_loop
.Lmix_channels:
	ldr r4, [sp, #0x18]
	ldr r0, [r4, #INFO_DIV_FREQ]
	mov r12, r0
	ldrb r0, [r4, #INFO_CHANNEL_COUNT]
	adds r4, #INFO_CHANNELS
.Lchannel_loop:
	str r0, [sp, #4]
	ldr r3, [r4, #CHAN_WAVE]
	ldr r0, [sp, #0x14]
	cmp r0, #0
	beq .Lchannel_status
	ldr r1, .Lvcount_address
	ldrb r1, [r1]
	cmp r1, #0xa0
	bhs .Lcheck_line
	adds r1, #0xe4
.Lcheck_line:
	cmp r1, r0
	blo .Lchannel_status
	b .Lmain_done
	.align 2, 0
.Lvcount_address:
	.4byte REG_VCOUNT
.Lchannel_status:
	ldrb r6, [r4, #CHAN_STATUS]
	movs r0, #STATUS_ON
	tst r0, r6
	bne .Lchannel_on
	b .Lchannel_next

@ The envelope of the channel: r5 its volume, r6 its status
.Lchannel_on:
	movs r0, #STATUS_START
	tst r0, r6
	beq .Lenvelope_echo
	movs r0, #STATUS_STOP
	tst r0, r6                      @ stopped before it began
	bne .Lchannel_off
	movs r6, #STATUS_ATTACK
	strb r6, [r4, #CHAN_STATUS]
	adds r0, r3, #0
	adds r0, #WAVE_DATA
	str r0, [r4, #CHAN_POSITION]
	ldr r0, [r3, #WAVE_SIZE]
	str r0, [r4, #CHAN_SAMPLES_LEFT]
	movs r5, #0
	strb r5, [r4, #CHAN_ENVELOPE]
	str r5, [r4, #CHAN_FRACTION]
	ldrb r2, [r3, #WAVE_STATUS]
	movs r0, #WAVE_LOOP
	tst r0, r2
	beq .Lattack_step
	movs r0, #STATUS_LOOP
	orrs r6, r0
	strb r6, [r4, #CHAN_STATUS]
	b .Lattack_step
.Lenvelope_echo:
	ldrb r5, [r4, #CHAN_ENVELOPE]
	movs r0, #STATUS_ECHO
	tst r0, r6
	beq .Lenvelope_release
	ldrb r0, [r4, #CHAN_ECHO_LENGTH]
	subs r0, #1
	strb r0, [r4, #CHAN_ECHO_LENGTH]
	bhi .Lenvelope_done
.Lchannel_off:
	movs r0, #0
	strb r0, [r4, #CHAN_STATUS]
	b .Lchannel_next
.Lenvelope_release:
	movs r0, #STATUS_STOP
	tst r0, r6
	beq .Lenvelope_decay
	ldrb r0, [r4, #CHAN_RELEASE]
	muls r5, r0, r5                 @ volume *= release / 256
	lsrs r5, r5, #8
	ldrb r0, [r4, #CHAN_ECHO_VOLUME]
	cmp r5, r0
	bhi .Lenvelope_done
.Lecho_start:
	ldrb r5, [r4, #CHAN_ECHO_VOLUME]
	cmp r5, #0
	beq .Lchannel_off
	movs r0, #STATUS_ECHO
	orrs r6, r0
	strb r6, [r4, #CHAN_STATUS]
	b .Lenvelope_done
.Lenvelope_decay:
	movs r2, #STATUS_ENVELOPE
	ands r2, r6
	cmp r2, #STATUS_DECAY
	bne .Lenvelope_attack
	ldrb r0, [r4, #CHAN_DECAY]      @ volume *= decay / 256, down to the sustain level
	muls r5, r0, r5
	lsrs r5, r5, #8
	ldrb r0, [r4, #CHAN_SUSTAIN]
	cmp r5, r0
	bhi .Lenvelope_done
	adds r5, r0, #0
	beq .Lecho_start
	subs r6, #1                     @ on to sustain
	strb r6, [r4, #CHAN_STATUS]
	b .Lenvelope_done
.Lenvelope_attack:
	cmp r2, #STATUS_ATTACK
	bne .Lenvelope_done
.Lattack_step:
	ldrb r0, [r4, #CHAN_ATTACK]
	adds r5, r5, r0
	cmp r5, #0xff                   @ volume += attack
	blo .Lenvelope_done
	movs r5, #0xff
	subs r6, #1                     @ on to decay
	strb r6, [r4, #CHAN_STATUS]
.Lenvelope_done:
	strb r5, [r4, #CHAN_ENVELOPE]
	ldr r0, [sp, #0x18]
	ldrb r0, [r0, #INFO_MASTER_VOLUME]
	adds r0, #1
	muls r0, r5, r0                 @ volume * (master volume + 1) / 16
	lsrs r5, r0, #4
	ldrb r0, [r4, #CHAN_RIGHT_VOLUME] @ the two sides
	muls r0, r5, r0
	lsrs r0, r0, #8
	strb r0, [r4, #CHAN_ENVELOPE_RIGHT]
	ldrb r0, [r4, #CHAN_LEFT_VOLUME]
	muls r0, r5, r0
	lsrs r0, r0, #8
	strb r0, [r4, #CHAN_ENVELOPE_LEFT]
	movs r0, #STATUS_LOOP
	ands r0, r6
	str r0, [sp, #0x10]             @ 0: the sample ends
	beq .Lmix_start
	adds r0, r3, #0
	adds r0, #WAVE_DATA
	ldr r1, [r3, #WAVE_LOOP_START]
	adds r0, r0, r1
	str r0, [sp, #0xc]
	ldr r0, [r3, #WAVE_SIZE]
	subs r0, r0, r1
	str r0, [sp, #0x10]
.Lmix_start:
	ldr r5, [sp, #8]
	ldr r2, [r4, #CHAN_SAMPLES_LEFT]
	ldr r3, [r4, #CHAN_POSITION]
	adr r0, .Lmix_arm
	bx r0
	.align 2, 0
	.arm

@ Mixes the channel: r10/r11 the two volumes, r3 position in the sample, r2 samples left in it, r5 buffer.
@ Each buffer word holds four samples; r6 (right) and r7 (left) are rotated by one while the top two bits of r5 count them.
.Lmix_arm:
	str r8, [sp]
	ldrb r10, [r4, #CHAN_ENVELOPE_RIGHT]
	ldrb r11, [r4, #CHAN_ENVELOPE_LEFT]
	lsl r10, r10, #0x10
	lsl r11, r11, #0x10
	ldrb r0, [r4, #CHAN_TYPE]
	tst r0, #TYPE_FIXED
	beq .Lpitch_start
.Lfixed_block:
	cmp r2, #4
	ble .Lfixed_end_word
	subs r2, r2, r8                 @ more samples than the frame needs?
	movgt lr, #0
	bgt .Lfixed_word_loop
	mov lr, r8                      @ no: whole words first, then the end one by one
	add r2, r2, r8
	sub r8, r2, #4
	sub lr, lr, r8
	ands r2, r2, #3
	moveq r2, #4
.Lfixed_word_loop:
	ldr r6, [r5]
	ldr r7, [r5, #PCM_BUFFER_SIZE]
.Lfixed_byte_loop:
	ldrsb r0, [r3], #1
	mul r1, r10, r0
	bic r1, r1, #0xff0000
	add r6, r1, r6, ror #8
	mul r1, r11, r0
	bic r1, r1, #0xff0000
	add r7, r1, r7, ror #8
	adds r5, r5, #0x40000000
	bcc .Lfixed_byte_loop
	str r7, [r5, #PCM_BUFFER_SIZE]
	str r6, [r5], #4
	subs r8, r8, #4
	bgt .Lfixed_word_loop
	adds r8, r8, lr
	beq .Lmix_store
.Lfixed_end_word:
	ldr r6, [r5]
	ldr r7, [r5, #PCM_BUFFER_SIZE]
.Lfixed_end_byte:
	ldrsb r0, [r3], #1
	mul r1, r10, r0
	bic r1, r1, #0xff0000
	add r6, r1, r6, ror #8
	mul r1, r11, r0
	bic r1, r1, #0xff0000
	add r7, r1, r7, ror #8
	subs r2, r2, #1
	beq .Lfixed_sample_end
.Lfixed_end_next:
	adds r5, r5, #0x40000000
	bcc .Lfixed_end_byte
	str r7, [r5, #PCM_BUFFER_SIZE]
	str r6, [r5], #4
	subs r8, r8, #4
	bgt .Lfixed_block
	b .Lmix_store
.Lpitch_sample_end:
	ldr r0, [sp, #8+0x10]
	cmp r0, #0
	beq .Lpitch_sample_over
	ldr r3, [sp, #8+0xc]
	rsb r9, r2, #0
.Lpitch_loop_wrap:
	adds r2, r0, r2
	bgt .Lpitch_load
	sub r9, r9, r0
	b .Lpitch_loop_wrap
.Lpitch_sample_over:
	pop {r4, r12}
	mov r2, #0
	b .Lsample_over
.Lfixed_sample_end:
	ldr r2, [sp, #0x10]
	cmp r2, #0
	ldrne r3, [sp, #0xc]
	bne .Lfixed_end_next
.Lsample_over:
	strb r2, [r4, #CHAN_STATUS]
	lsr r0, r5, #0x1e               @ turn the last word so that the missing samples stay as they are
	bic r5, r5, #0xc0000000
	rsb r0, r0, #3
	lsl r0, r0, #3
	ror r6, r6, r0
	ror r7, r7, r0
	str r7, [r5, #PCM_BUFFER_SIZE]
	str r6, [r5], #4
	b .Lmix_return

@ A channel with its own pitch: r14 is the fraction of the position (23 bits), r4 its step, r0 the sample and r1 the
@ difference to the next one, between which it interpolates.
.Lpitch_start:
	push {r4, r12}
	ldr lr, [r4, #CHAN_FRACTION]
	ldr r1, [r4, #CHAN_FREQUENCY]
	mul r4, r12, r1
	ldrsb r0, [r3]
	ldrsb r1, [r3, #1]!
	sub r1, r1, r0
.Lpitch_word_loop:
	ldr r6, [r5]
	ldr r7, [r5, #PCM_BUFFER_SIZE]
.Lpitch_byte_loop:
	mul r9, lr, r1
	add r9, r0, r9, asr #23
	mul r12, r10, r9
	bic r12, r12, #0xff0000
	add r6, r12, r6, ror #8
	mul r12, r11, r9
	bic r12, r12, #0xff0000
	add r7, r12, r7, ror #8
	add lr, lr, r4
	lsrs r9, lr, #0x17
	beq .Lpitch_next
	bic lr, lr, #0x3f800000
	subs r2, r2, r9
	ble .Lpitch_sample_end
	subs r9, r9, #1
	addeq r0, r0, r1
.Lpitch_load:
	ldrsbne r0, [r3, r9]!
	ldrsb r1, [r3, #1]!
	sub r1, r1, r0
.Lpitch_next:
	adds r5, r5, #0x40000000
	bcc .Lpitch_byte_loop
	str r7, [r5, #PCM_BUFFER_SIZE]
	str r6, [r5], #4
	subs r8, r8, #4
	bgt .Lpitch_word_loop
	sub r3, r3, #1
	pop {r4, r12}
	str lr, [r4, #CHAN_FRACTION]
.Lmix_store:
	str r2, [r4, #CHAN_SAMPLES_LEFT]
	str r3, [r4, #CHAN_POSITION]
.Lmix_return:
	ldr r8, [sp]
	adr r0, .Lchannel_next+1
	bx r0
	.thumb
.Lchannel_next:
	ldr r0, [sp, #4]                @ channels left
	subs r0, #1
	ble .Lmain_done
	adds r4, #CHANNEL_SIZE
	b .Lchannel_loop
.Lmain_done:
	ldr r0, [sp, #0x18]
	ldr r3, .Lident_unlocked
	str r3, [r0, #INFO_IDENT]       @ unlocked
	add sp, #0x1c
	pop {r0, r1, r2, r3, r4, r5, r6, r7}
	mov r8, r0
	mov r9, r1
	mov r10, r2
	mov r11, r3
	pop {r3}

	non_word_aligned_thumb_func_start call_r3
	bx r3
.Lident_unlocked:
	.4byte IDENT

@ Clears the 64 bytes at r0 (a channel); it goes on behind them.
	thumb_func_start clear_64_bytes
	mov r12, r4
	movs r1, #0
	movs r2, #0
	movs r3, #0
	movs r4, #0
	stm r0!, {r1, r2, r3, r4}
	stm r0!, {r1, r2, r3, r4}
	stm r0!, {r1, r2, r3, r4}
	stm r0!, {r1, r2, r3, r4}
	mov r4, r12
	bx lr

@ Takes the channel r0 out of the list of its track.
	thumb_func_start unlink_channel
	ldr r3, [r0, #CHAN_TRACK]
	cmp r3, #0
	beq .Lunlink_done
	ldr r1, [r0, #CHAN_NEXT]
	ldr r2, [r0, #CHAN_PREV]
	cmp r2, #0
	beq .Lunlink_first
	str r1, [r2, #CHAN_NEXT]
	b .Lunlink_next
.Lunlink_first:
	str r1, [r3, #TRACK_CHANNELS]
.Lunlink_next:
	cmp r1, #0
	beq .Lunlink_clear
	str r2, [r1, #CHAN_PREV]
.Lunlink_clear:
	movs r1, #0
	str r1, [r0, #CHAN_TRACK]
.Lunlink_done:
	bx lr

@ FINE: the end of the track. Its notes are released. (Commands get r0 music player, r1 track.)
	thumb_func_start ply_fine
	push {r4, r5, lr}
	adds r5, r1, #0
	ldr r4, [r5, #TRACK_CHANNELS]
	cmp r4, #0
	beq .Lfine_done
.Lfine_loop:
	ldrb r1, [r4, #CHAN_STATUS]
	movs r0, #STATUS_ON
	tst r0, r1
	beq .Lfine_unlink
	movs r0, #STATUS_STOP
	orrs r1, r0
	strb r1, [r4, #CHAN_STATUS]
.Lfine_unlink:
	adds r0, r4, #0
	bl unlink_channel
	ldr r4, [r4, #CHAN_NEXT]
	cmp r4, #0
	bne .Lfine_loop
.Lfine_done:
	movs r0, #0
	strb r0, [r5, #TRACK_FLAGS]
	pop {r4, r5}
	pop {r0}
	bx r0

@ Copies the table of the commands to RAM at r0.
	thumb_func_start copy_jump_table
	mov r12, lr
	movs r1, #PLY_TABLE_SIZE
	ldr r2, .Lply_table
.Lcopy_ply_loop:
	ldr r3, [r2]
	bl .Lcheck_address
	stm r0!, {r3}
	adds r2, #4
	subs r1, #1
	bgt .Lcopy_ply_loop
	bx r12

@ r3 = the byte at r2, or 0 where the address lies in the BIOS or the RAM below 02000000 or before the command table:
@ songs are to come from the ROM behind the driver.
	thumb_func_start load_byte
	ldrb r3, [r2]
.Lcheck_address:
	push {r0}
	lsrs r0, r2, #0x19              @ 02000000 and above
	bne .Laddress_done
	ldr r0, .Lply_table
	cmp r2, r0
	blo .Laddress_bad
	lsrs r0, r2, #0xe               @ the BIOS
	beq .Laddress_done
.Laddress_bad:
	movs r3, #0
.Laddress_done:
	pop {r0}
	bx lr
.Lply_table:
	.4byte gMPlayJumpTableTemplate

@ r3 = the next byte of the track
	thumb_func_start next_command_byte
	ldr r2, [r1, #TRACK_COMMAND]
.Lnext_byte_from:
	adds r3, r2, #1
	str r3, [r1, #TRACK_COMMAND]
	ldrb r3, [r2]
	b .Lcheck_address

@ GOTO: goes on at another address
	thumb_func_start ply_goto
	push {lr}
.Lgoto_target:
	ldr r2, [r1, #TRACK_COMMAND]
	ldrb r0, [r2, #3]
	lsls r0, r0, #8
	ldrb r3, [r2, #2]
	orrs r0, r3
	lsls r0, r0, #8
	ldrb r3, [r2, #1]
	orrs r0, r3
	lsls r0, r0, #8
	bl load_byte
	orrs r0, r3
	str r0, [r1, #TRACK_COMMAND]
	pop {r0}
	bx r0

@ PATT: plays a pattern, a part of the track that ends with PEND; three levels at most
	thumb_func_start ply_patt
	ldrb r2, [r1, #TRACK_PATTERN_LEVEL]
	cmp r2, #3
	bhs .Lpatt_too_deep
	lsls r2, r2, #2
	adds r3, r1, r2
	ldr r2, [r1, #TRACK_COMMAND]
	adds r2, #4
	str r2, [r3, #TRACK_PATTERN_STACK]
	ldrb r2, [r1, #TRACK_PATTERN_LEVEL]
	adds r2, #1
	strb r2, [r1, #TRACK_PATTERN_LEVEL]
	b ply_goto
.Lpatt_too_deep:
	b ply_fine

@ PEND
	thumb_func_start ply_pend
	ldrb r2, [r1, #TRACK_PATTERN_LEVEL]
	cmp r2, #0
	beq .Lpend_done
	subs r2, #1
	strb r2, [r1, #TRACK_PATTERN_LEVEL]
	lsls r2, r2, #2
	adds r3, r1, r2
	ldr r2, [r3, #TRACK_PATTERN_STACK]
	str r2, [r1, #TRACK_COMMAND]
.Lpend_done:
	bx lr

@ REPT: goes back to an address a number of times, 0: for ever
	thumb_func_start ply_rept
	push {lr}
	ldr r2, [r1, #TRACK_COMMAND]
	ldrb r3, [r2]
	cmp r3, #0
	bne .Lrept_counted
	adds r2, #1
	str r2, [r1, #TRACK_COMMAND]
	b .Lgoto_target
.Lrept_counted:
	ldrb r3, [r1, #TRACK_REPEATS]
	adds r3, #1
	strb r3, [r1, #TRACK_REPEATS]
	mov r12, r3
	bl next_command_byte
	cmp r12, r3
	bhs .Lrept_done
	b .Lgoto_target
.Lrept_done:
	movs r3, #0
	strb r3, [r1, #TRACK_REPEATS]
	adds r2, #5
	str r2, [r1, #TRACK_COMMAND]
	pop {r0}
	bx r0

@ PRIO: priority of the track's notes
	thumb_func_start ply_prio
	mov r12, lr
	bl next_command_byte
	strb r3, [r1, #TRACK_PRIORITY]
	bx r12

@ TEMPO, in units of two beats a minute
	thumb_func_start ply_tempo
	mov r12, lr
	bl next_command_byte
	lsls r3, r3, #1
	strh r3, [r0, #PLAYER_TEMPO_SONG]
	ldrh r2, [r0, #PLAYER_TEMPO_SCALE]
	muls r3, r2, r3
	lsrs r3, r3, #8
	strh r3, [r0, #PLAYER_TEMPO]
	bx r12

@ KEYSH: transposes the track
	thumb_func_start ply_keysh
	mov r12, lr
	bl next_command_byte
	strb r3, [r1, #TRACK_KEY_SHIFT]
	ldrb r3, [r1, #TRACK_FLAGS]
	movs r2, #TRACK_PITCH_CHANGED
	orrs r3, r2
	strb r3, [r1, #TRACK_FLAGS]
	bx r12

@ VOICE: chooses the instrument
	thumb_func_start ply_voice
	mov r12, lr
	ldr r2, [r1, #TRACK_COMMAND]
	ldrb r3, [r2]
	adds r2, #1
	str r2, [r1, #TRACK_COMMAND]
	lsls r2, r3, #1
	adds r2, r2, r3
	lsls r2, r2, #2                 @ 12 bytes for each instrument
	ldr r3, [r0, #PLAYER_VOICES]
	adds r2, r2, r3
	ldr r3, [r2]
	bl .Lcheck_address
	str r3, [r1, #TRACK_VOICE]
	ldr r3, [r2, #4]
	bl .Lcheck_address
	str r3, [r1, #TRACK_VOICE_WAVE]
	ldr r3, [r2, #8]
	bl .Lcheck_address
	str r3, [r1, #TRACK_VOICE_KEYS]
	bx r12

@ VOL
	thumb_func_start ply_vol
	mov r12, lr
	bl next_command_byte
	strb r3, [r1, #TRACK_VOLUME]
	ldrb r3, [r1, #TRACK_FLAGS]
	movs r2, #TRACK_VOLUME_CHANGED
	orrs r3, r2
	strb r3, [r1, #TRACK_FLAGS]
	bx r12

@ PAN, 0x40 is the middle
	thumb_func_start ply_pan
	mov r12, lr
	bl next_command_byte
	subs r3, #0x40
	strb r3, [r1, #TRACK_PAN]
	ldrb r3, [r1, #TRACK_FLAGS]
	movs r2, #TRACK_VOLUME_CHANGED
	orrs r3, r2
	strb r3, [r1, #TRACK_FLAGS]
	bx r12

@ BEND: pitch bend, 0x40 is the middle
	thumb_func_start ply_bend
	mov r12, lr
	bl next_command_byte
	subs r3, #0x40
	strb r3, [r1, #TRACK_BEND]
	ldrb r3, [r1, #TRACK_FLAGS]
	movs r2, #TRACK_PITCH_CHANGED
	orrs r3, r2
	strb r3, [r1, #TRACK_FLAGS]
	bx r12

@ BENDR: range of the pitch bend in keys
	thumb_func_start ply_bendr
	mov r12, lr
	bl next_command_byte
	strb r3, [r1, #TRACK_BEND_RANGE]
	ldrb r3, [r1, #TRACK_FLAGS]
	movs r2, #TRACK_PITCH_CHANGED
	orrs r3, r2
	strb r3, [r1, #TRACK_FLAGS]
	bx r12

@ LFODL: delay of the vibrato
	thumb_func_start ply_lfodl
	mov r12, lr
	bl next_command_byte
	strb r3, [r1, #TRACK_LFO_DELAY]
	bx r12

@ MODT: what the vibrato changes (0 pitch, 1 volume, 2 panning)
	thumb_func_start ply_modt
	mov r12, lr
	bl next_command_byte
	ldrb r0, [r1, #TRACK_LFO_TARGET]
	cmp r0, r3
	beq .Lmodt_done
	strb r3, [r1, #TRACK_LFO_TARGET]
	ldrb r3, [r1, #TRACK_FLAGS]
	movs r2, #TRACK_CHANGED
	orrs r3, r2
	strb r3, [r1, #TRACK_FLAGS]
.Lmodt_done:
	bx r12

@ TUNE: fine tuning, 0x40 is the middle
	thumb_func_start ply_tune
	mov r12, lr
	bl next_command_byte
	subs r3, #0x40
	strb r3, [r1, #TRACK_TUNE]
	ldrb r3, [r1, #TRACK_FLAGS]
	movs r2, #TRACK_PITCH_CHANGED
	orrs r3, r2
	strb r3, [r1, #TRACK_FLAGS]
	bx r12

@ PORT: writes a byte to a sound register
	thumb_func_start ply_port
	mov r12, lr
	ldr r2, [r1, #TRACK_COMMAND]
	ldrb r3, [r2]
	adds r2, #1
	ldr r0, .Lsound_registers
	adds r0, r0, r3
	bl .Lnext_byte_from
	strb r3, [r0]
	bx r12
.Lsound_registers:
	.4byte REG_SOUND1CNT_L

@ The first thing in VBlank: starts the DMAs again at the beginning of their buffers when all parts have been played.
	thumb_func_start m4a_sound_vsync
	ldr r0, .Lsound_info_ptr
	ldr r0, [r0]
	ldr r2, .Lident_value
	ldr r3, [r0, #INFO_IDENT]
	subs r3, r3, r2
	cmp r3, #1
	bhi .Lvsync_done
	ldrb r1, [r0, #INFO_DMA_COUNTER]
	subs r1, #1
	strb r1, [r0, #INFO_DMA_COUNTER]
	bgt .Lvsync_done
	ldrb r1, [r0, #INFO_DMA_PERIOD]
	strb r1, [r0, #INFO_DMA_COUNTER]
	ldr r2, .Ldma1_registers
	ldr r1, [r2, #8]
	lsls r1, r1, #7                 @ bit 25, repeat: is it on?
	bcc .Lvsync_dma2
	ldr r1, .Ldma_stop_value
	str r1, [r2, #8]
.Lvsync_dma2:
	ldr r1, [r2, #0x14]
	lsls r1, r1, #7
	bcc .Lvsync_restart
	ldr r1, .Ldma_stop_value
	str r1, [r2, #0x14]
.Lvsync_restart:
	movs r1, #4                     @ off,
	lsls r1, r1, #8
	strh r1, [r2, #0xa]
	strh r1, [r2, #0x16]
	movs r1, #0xb6                  @ and on again: enabled, at the request of the FIFO, 32 bits, repeat
	lsls r1, r1, #8
	strh r1, [r2, #0xa]
	strh r1, [r2, #0x16]
.Lvsync_done:
	bx lr
	.align 2, 0
.Ldma1_registers:
	.4byte REG_DMA1SAD
.Ldma_stop_value:
	.4byte 0x84400004

@ One frame of the music player r0: the tempo decides how many ticks of 1/96 beat fall into it. In each tick the notes run
@ out, the tracks execute their commands and the vibrato goes on; after them changed volumes and pitches reach the channels.
	thumb_func_start mplay_main
	ldr r2, .Lident_value
	ldr r3, [r0, #PLAYER_IDENT]
	cmp r2, r3
	beq .Lmplay_locked
	bx lr
.Lmplay_locked:
	adds r3, #1
	str r3, [r0, #PLAYER_IDENT]
	push {r0, lr}
	ldr r3, [r0, #PLAYER_NEXT_MAIN]
	cmp r3, #0
	beq .Lmplay_run
	ldr r0, [r0, #PLAYER_NEXT_PLAYER]
	bl call_r3_2
.Lmplay_run:
	pop {r0}
	push {r4, r5, r6, r7}
	mov r4, r8
	mov r5, r9
	mov r6, r10
	mov r7, r11
	push {r4, r5, r6, r7}
	adds r7, r0, #0
	ldr r0, [r7, #PLAYER_STATUS]
	cmp r0, #0                      @ negative: stopped or paused
	bge .Lmplay_playing
	b .Lmplay_done
.Lmplay_playing:
	ldr r0, .Lsound_info_ptr
	ldr r0, [r0]
	mov r8, r0
	adds r0, r7, #0
	bl fade_out_body
	ldr r0, [r7, #PLAYER_STATUS]
	cmp r0, #0
	bge .Lmplay_tempo
	b .Lmplay_done
.Lmplay_tempo:
	ldrh r0, [r7, #PLAYER_TEMPO_COUNTER]
	ldrh r1, [r7, #PLAYER_TEMPO]
	adds r0, r0, r1
	b .Ltick_check_tempo
.Ltick:
	ldrb r6, [r7, #PLAYER_TRACK_COUNT]
	ldr r5, [r7, #PLAYER_TRACKS]
	movs r3, #1
	movs r4, #0
.Ltick_track:
	ldrb r0, [r5, #TRACK_FLAGS]
	movs r1, #TRACK_ON
	tst r1, r0
	bne .Ltick_track_on
	b .Ltick_track_next
.Ltick_track_on:
	mov r10, r3
	orrs r4, r3
	mov r11, r4
	ldr r4, [r5, #TRACK_CHANNELS]
	cmp r4, #0
	beq .Ltrack_start
.Lgate_loop:
	ldrb r1, [r4, #CHAN_STATUS]
	movs r0, #STATUS_ON
	tst r0, r1
	beq .Lgate_unlink
	ldrb r0, [r4, #CHAN_GATE_TIME]
	cmp r0, #0
	beq .Lgate_next
	subs r0, #1
	strb r0, [r4, #CHAN_GATE_TIME]
	bne .Lgate_next
	movs r0, #STATUS_STOP
	orrs r1, r0
	strb r1, [r4, #CHAN_STATUS]
	b .Lgate_next
.Lgate_unlink:
	adds r0, r4, #0
	bl call_unlink_channel
.Lgate_next:
	ldr r4, [r4, #CHAN_NEXT]
	cmp r4, #0
	bne .Lgate_loop
.Ltrack_start:
	ldrb r3, [r5, #TRACK_FLAGS]
	movs r0, #TRACK_START
	tst r0, r3
	beq .Ltrack_wait
	adds r0, r5, #0
	bl call_clear_64_bytes
	movs r0, #TRACK_ON
	strb r0, [r5, #TRACK_FLAGS]
	movs r0, #2                     @ bend range
	strb r0, [r5, #TRACK_BEND_RANGE]
	movs r0, #0x40                  @ volume of a fade
	strb r0, [r5, #TRACK_VOLUME_X]
	movs r0, #0x16                  @ speed of the vibrato
	strb r0, [r5, #TRACK_LFO_SPEED]
	movs r0, #1
	adds r1, r5, #6
	strb r0, [r1, #0x1e]
	b .Ltrack_wait
.Lcommand_loop:
	ldr r2, [r5, #TRACK_COMMAND]
	ldrb r1, [r2]
	cmp r1, #0x80
	bhs .Lcommand_byte
	ldrb r1, [r5, #TRACK_RUNNING_STATUS] @ an argument: the last command again
	b .Lcommand_run
.Lcommand_byte:
	adds r2, #1
	str r2, [r5, #TRACK_COMMAND]
	cmp r1, #0xbd                   @ from here on a command can be repeated
	blo .Lcommand_run
	strb r1, [r5, #TRACK_RUNNING_STATUS]
.Lcommand_run:
	cmp r1, #0xcf
	blo .Lcommand_ply
	mov r0, r8
	ldr r3, [r0, #0x38]
	adds r0, r1, #0
	subs r0, #0xcf
	adds r1, r7, #0
	adds r2, r5, #0
	bl call_r3_2
	b .Ltrack_wait
.Lcommand_ply:
	cmp r1, #0xb0                   @ 80 to B0: wait
	bls .Lcommand_wait
	adds r0, r1, #0
	subs r0, #0xb1
	strb r0, [r7, #PLAYER_COMMAND]
	mov r3, r8
	ldr r3, [r3, #0x34]
	lsls r0, r0, #2
	ldr r3, [r3, r0]
	adds r0, r7, #0
	adds r1, r5, #0
	bl call_r3_2
	ldrb r0, [r5, #TRACK_FLAGS]
	cmp r0, #0
	beq .Ltick_track_done
	b .Ltrack_wait
.Lcommand_wait:
	ldr r0, .Lclock_table
	subs r1, #0x80
	adds r1, r1, r0
	ldrb r0, [r1]
	strb r0, [r5, #TRACK_WAIT]
.Ltrack_wait:
	ldrb r0, [r5, #TRACK_WAIT]
	cmp r0, #0
	beq .Lcommand_loop
	subs r0, #1
	strb r0, [r5, #TRACK_WAIT]
	ldrb r1, [r5, #TRACK_LFO_SPEED]
	cmp r1, #0
	beq .Ltick_track_done
	ldrb r0, [r5, #TRACK_LFO_DEPTH]
	cmp r0, #0
	beq .Ltick_track_done
	ldrb r0, [r5, #TRACK_LFO_DELAY_COUNTER]
	cmp r0, #0
	beq .Llfo_step
	subs r0, #1
	strb r0, [r5, #TRACK_LFO_DELAY_COUNTER]
	b .Ltick_track_done
.Llfo_step:
	ldrb r0, [r5, #TRACK_LFO_PHASE]
	adds r0, r0, r1
	strb r0, [r5, #TRACK_LFO_PHASE]
	adds r1, r0, #0
	subs r0, #0x40                  @ a triangle from 0x40 to -0x40 and back
	lsls r0, r0, #0x18
	bpl .Llfo_falling
	lsls r2, r1, #0x18
	asrs r2, r2, #0x18
	b .Llfo_scale
.Llfo_falling:
	movs r0, #0x80
	subs r2, r0, r1
.Llfo_scale:
	ldrb r0, [r5, #TRACK_LFO_DEPTH]
	muls r0, r2, r0
	asrs r2, r0, #6
	ldrb r0, [r5, #TRACK_LFO_VALUE]
	eors r0, r2
	lsls r0, r0, #0x18
	beq .Ltick_track_done
	strb r2, [r5, #TRACK_LFO_VALUE]
	ldrb r0, [r5, #TRACK_FLAGS]
	ldrb r1, [r5, #TRACK_LFO_TARGET]
	cmp r1, #0
	bne .Llfo_volume
	movs r1, #TRACK_PITCH_CHANGED
	b .Llfo_changed
.Llfo_volume:
	movs r1, #TRACK_VOLUME_CHANGED
.Llfo_changed:
	orrs r0, r1
	strb r0, [r5, #TRACK_FLAGS]
.Ltick_track_done:
	mov r3, r10
	mov r4, r11
.Ltick_track_next:
	subs r6, #1
	ble .Ltick_done
	movs r0, #TRACK_SIZE
	adds r5, r5, r0
	lsls r3, r3, #1
	b .Ltick_track
.Ltick_done:
	ldr r0, [r7, #PLAYER_CLOCK]
	adds r0, #1
	str r0, [r7, #PLAYER_CLOCK]
	cmp r4, #0
	bne .Ltick_playing
	movs r0, #0x80                  @ no track is left: stopped
	lsls r0, r0, #0x18
	str r0, [r7, #PLAYER_STATUS]
	b .Lmplay_done
.Ltick_playing:
	str r4, [r7, #PLAYER_STATUS]
	ldrh r0, [r7, #PLAYER_TEMPO_COUNTER]
	subs r0, #0x96                  @ 150: one tick
.Ltick_check_tempo:
	strh r0, [r7, #PLAYER_TEMPO_COUNTER]
	cmp r0, #0x96
	blo .Lupdate_tracks
	b .Ltick
.Lupdate_tracks:
	ldrb r2, [r7, #PLAYER_TRACK_COUNT]
	ldr r5, [r7, #PLAYER_TRACKS]
.Lupdate_track:
	ldrb r0, [r5, #TRACK_FLAGS]
	movs r1, #TRACK_ON
	tst r1, r0
	beq .Lupdate_track_next
	movs r1, #TRACK_CHANGED
	tst r1, r0
	beq .Lupdate_track_next
	mov r9, r2
	adds r0, r7, #0
	adds r1, r5, #0
	bl track_volume_pitch_set
	ldr r4, [r5, #TRACK_CHANNELS]
	cmp r4, #0
	beq .Lupdate_track_done
.Lupdate_channel:
	ldrb r1, [r4, #CHAN_STATUS]
	movs r0, #STATUS_ON
	tst r0, r1
	bne .Lupdate_channel_on
	adds r0, r4, #0
	bl call_unlink_channel
	b .Lupdate_channel_next
.Lupdate_channel_on:
	ldrb r0, [r4, #CHAN_TYPE]
	movs r6, #TYPE_CGB
	ands r6, r0
	ldrb r3, [r5, #TRACK_FLAGS]
	movs r0, #TRACK_VOLUME_CHANGED
	tst r0, r3
	beq .Lupdate_pitch
	bl set_channel_volume
	cmp r6, #0
	beq .Lupdate_pitch
	ldrb r0, [r4, #CHAN_CGB_CHANGED]
	movs r1, #CGB_VOLUME_CHANGED
	orrs r0, r1
	strb r0, [r4, #CHAN_CGB_CHANGED]
.Lupdate_pitch:
	ldrb r3, [r5, #TRACK_FLAGS]
	movs r0, #TRACK_PITCH_CHANGED
	tst r0, r3
	beq .Lupdate_channel_next
	ldrb r1, [r4, #CHAN_KEY]
	movs r0, #8
	ldrsb r0, [r5, r0]
	adds r2, r1, r0
	bpl .Lupdate_key
	movs r2, #0
.Lupdate_key:
	cmp r6, #0
	beq .Lupdate_pcm_pitch
	mov r0, r8
	ldr r3, [r0, #0x30]
	adds r1, r2, #0
	ldrb r2, [r5, #TRACK_PITCH]
	adds r0, r6, #0
	bl call_r3_2
	str r0, [r4, #CHAN_FREQUENCY]
	ldrb r0, [r4, #CHAN_CGB_CHANGED]
	movs r1, #CGB_PITCH_CHANGED
	orrs r0, r1
	strb r0, [r4, #CHAN_CGB_CHANGED]
	b .Lupdate_channel_next
.Lupdate_pcm_pitch:
	adds r1, r2, #0
	ldrb r2, [r5, #TRACK_PITCH]
	ldr r0, [r4, #CHAN_WAVE]
	bl midi_key_to_freq
	str r0, [r4, #CHAN_FREQUENCY]
.Lupdate_channel_next:
	ldr r4, [r4, #CHAN_NEXT]
	cmp r4, #0
	bne .Lupdate_channel
.Lupdate_track_done:
	ldrb r0, [r5, #TRACK_FLAGS]
	movs r1, #0xf0
	ands r0, r1
	strb r0, [r5, #TRACK_FLAGS]
	mov r2, r9
.Lupdate_track_next:
	subs r2, #1
	ble .Lmplay_done
	movs r0, #TRACK_SIZE
	adds r5, r5, r0
	bgt .Lupdate_track
.Lmplay_done:
	ldr r0, .Lident_value
	str r0, [r7, #PLAYER_IDENT]
	pop {r0, r1, r2, r3, r4, r5, r6, r7}
	mov r8, r0
	mov r9, r1
	mov r10, r2
	mov r11, r3
	pop {r3}

	thumb_func_start call_r3_2
	bx r3
	.align 2, 0
.Lclock_table:
	.4byte gClockTable
.Lsound_info_ptr:
	.4byte SOUND_INFO_PTR
.Lident_value:
	.4byte IDENT

@ Stops the notes of the track r1 at once.
	thumb_func_start track_stop
	push {r4, r5, r6, lr}
	adds r5, r1, #0
	ldrb r1, [r5, #TRACK_FLAGS]
	movs r0, #TRACK_ON
	tst r0, r1
	beq .Lstop_done
	ldr r4, [r5, #TRACK_CHANNELS]
	cmp r4, #0
	beq .Lstop_channels_done
	movs r6, #0
.Lstop_loop:
	ldrb r0, [r4, #CHAN_STATUS]
	cmp r0, #0
	beq .Lstop_next
	ldrb r0, [r4, #CHAN_TYPE]
	movs r3, #TYPE_CGB
	ands r0, r3
	beq .Lstop_channel
	ldr r3, .Lsound_info_ptr_2
	ldr r3, [r3, #INFO_IDENT]
	ldr r3, [r3, #INFO_CGB_OSC_OFF]
	bl call_r3_2
.Lstop_channel:
	strb r6, [r4, #CHAN_STATUS]
.Lstop_next:
	str r6, [r4, #CHAN_TRACK]
	ldr r4, [r4, #CHAN_NEXT]
	cmp r4, #0
	bne .Lstop_loop
.Lstop_channels_done:
	str r4, [r5, #TRACK_CHANNELS]
.Lstop_done:
	pop {r4, r5, r6}
	pop {r0}
	bx r0
	.align 2, 0
.Lsound_info_ptr_2:
	.4byte SOUND_INFO_PTR

@ Volume of the channel r4 on both sides, from the velocity, the panning of a drum and the volume of the track r5
	thumb_func_start set_channel_volume
	ldrb r1, [r4, #CHAN_VELOCITY]
	movs r0, #0x14
	ldrsb r2, [r4, r0]
	movs r3, #0x80
	adds r3, r3, r2
	muls r3, r1, r3
	ldrb r0, [r5, #TRACK_VOLUME_RIGHT]
	muls r0, r3, r0
	asrs r0, r0, #0xe
	cmp r0, #0xff
	bls .Lvolume_right_done
	movs r0, #0xff
.Lvolume_right_done:
	strb r0, [r4, #CHAN_RIGHT_VOLUME]
	movs r3, #0x7f
	subs r3, r3, r2
	muls r3, r1, r3
	ldrb r0, [r5, #TRACK_VOLUME_LEFT]
	muls r0, r3, r0
	asrs r0, r0, #0xe
	cmp r0, #0xff
	bls .Lvolume_left_done
	movs r0, #0xff
.Lvolume_left_done:
	strb r0, [r4, #CHAN_LEFT_VOLUME]
	bx lr

@ A note: r0 is its length (index into gClockTable), key, velocity and an addition to the length may follow. Finds a
@ channel: a free one, else one that is fading out, else the one with the lowest priority (then the one of the latest track).
	thumb_func_start ply_note
	push {r4, r5, r6, r7, lr}
	mov r4, r8
	mov r5, r9
	mov r6, r10
	mov r7, r11
	push {r4, r5, r6, r7}
	sub sp, #0x18
	str r1, [sp]
	adds r5, r2, #0
	ldr r1, .Lsound_info_ptr_3
	ldr r1, [r1]
	str r1, [sp, #4]
	ldr r1, .Lclock_table_2
	adds r0, r0, r1
	ldrb r0, [r0]
	strb r0, [r5, #TRACK_GATE_TIME]
	ldr r3, [r5, #TRACK_COMMAND]
	ldrb r0, [r3]
	cmp r0, #0x80
	bhs .Lnote_voice
	strb r0, [r5, #TRACK_KEY]
	adds r3, #1
	ldrb r0, [r3]
	cmp r0, #0x80
	bhs .Lnote_arguments_done
	strb r0, [r5, #TRACK_VELOCITY]
	adds r3, #1
	ldrb r0, [r3]
	cmp r0, #0x80
	bhs .Lnote_arguments_done
	ldrb r1, [r5, #TRACK_GATE_TIME]
	adds r1, r1, r0
	strb r1, [r5, #TRACK_GATE_TIME]
	adds r3, #1
.Lnote_arguments_done:
	str r3, [r5, #TRACK_COMMAND]
.Lnote_voice:
	movs r0, #0
	str r0, [sp, #0x14]
	adds r4, r5, #0
	adds r4, #0x24
	ldrb r2, [r4, #CHAN_STATUS]
	movs r0, #TYPE_KEY_SPLIT | TYPE_DRUMS
	tst r0, r2
	beq .Lnote_plain_voice
	ldrb r3, [r5, #TRACK_KEY]
	movs r0, #TYPE_KEY_SPLIT
	tst r0, r2
	beq .Lnote_rhythm
	ldr r1, [r5, #TRACK_VOICE_KEYS]
	adds r1, r1, r3
	ldrb r0, [r1]
	b .Lnote_sub_voice
.Lnote_rhythm:
	adds r0, r3, #0
.Lnote_sub_voice:
	lsls r1, r0, #1
	adds r1, r1, r0
	lsls r1, r1, #2
	ldr r0, [r5, #TRACK_VOICE_WAVE]
	adds r1, r1, r0
	mov r9, r1
	mov r6, r9
	ldrb r1, [r6]
	movs r0, #TYPE_KEY_SPLIT | TYPE_DRUMS
	tst r0, r1
	beq .Lnote_sub_voice_ok         @ no choice within a choice
	b .Lnote_done
.Lnote_sub_voice_ok:
	movs r0, #TYPE_DRUMS
	tst r0, r2
	beq .Lnote_key_known
	ldrb r1, [r6, #3]
	movs r0, #0x80
	tst r0, r1                      @ the drum has its own panning
	beq .Lnote_rhythm_key
	subs r1, #0xc0
	lsls r1, r1, #1
	str r1, [sp, #0x14]
.Lnote_rhythm_key:
	ldrb r3, [r6, #1]
	b .Lnote_key_known
.Lnote_plain_voice:
	mov r9, r4
	ldrb r3, [r5, #TRACK_KEY]
.Lnote_key_known:
	str r3, [sp, #8]
	ldr r6, [sp]
	ldrb r1, [r6, #9]
	ldrb r0, [r5, #TRACK_PRIORITY]
	adds r0, r0, r1
	cmp r0, #0xff
	bls .Lnote_priority
	movs r0, #0xff
.Lnote_priority:
	str r0, [sp, #0x10]
	mov r6, r9
	ldrb r0, [r6]
	movs r6, #TYPE_CGB
	ands r6, r0
	str r6, [sp, #0xc]
	beq .Lnote_find_channel
	ldr r0, [sp, #4]
	ldr r4, [r0, #0x1c]
	cmp r4, #0
	bne .Lnote_cgb_channel
	b .Lnote_done
.Lnote_cgb_channel:
	subs r6, #1
	lsls r0, r6, #6
	adds r4, r4, r0
	ldrb r1, [r4, #CHAN_STATUS]
	movs r0, #STATUS_ON
	tst r0, r1
	beq .Lnote_take_channel
	movs r0, #STATUS_STOP
	tst r0, r1
	bne .Lnote_take_channel
	ldrb r1, [r4, #CHAN_PRIORITY]
	ldr r0, [sp, #0x10]
	cmp r1, r0
	blo .Lnote_take_channel
	beq .Lnote_cgb_same_priority
	b .Lnote_done
.Lnote_cgb_same_priority:
	ldr r0, [r4, #CHAN_TRACK]
	cmp r0, r5
	bhs .Lnote_take_channel
	b .Lnote_done
.Lnote_find_channel:
	ldr r6, [sp, #0x10]
	adds r7, r5, #0
	movs r2, #0
	mov r8, r2
	ldr r4, [sp, #4]
	ldrb r3, [r4, #CHAN_SUSTAIN]
	adds r4, #INFO_CHANNELS
.Lnote_find_loop:
	ldrb r1, [r4, #CHAN_STATUS]
	movs r0, #STATUS_ON
	tst r0, r1
	beq .Lnote_take_channel
	movs r0, #STATUS_STOP
	tst r0, r1
	beq .Lnote_find_playing
	cmp r2, #0
	bne .Lnote_compare
	adds r2, #1
	ldrb r6, [r4, #CHAN_PRIORITY]
	ldr r7, [r4, #CHAN_TRACK]
	b .Lnote_candidate
.Lnote_find_playing:
	cmp r2, #0
	bne .Lnote_find_next
.Lnote_compare:
	ldrb r0, [r4, #CHAN_PRIORITY]
	cmp r0, r6
	bhs .Lnote_same_priority
	adds r6, r0, #0
	ldr r7, [r4, #CHAN_TRACK]
	b .Lnote_candidate
.Lnote_same_priority:
	bhi .Lnote_find_next
	ldr r0, [r4, #CHAN_TRACK]
	cmp r0, r7
	bls .Lnote_same_track
	adds r7, r0, #0
	b .Lnote_candidate
.Lnote_same_track:
	blo .Lnote_find_next
.Lnote_candidate:
	mov r8, r4
.Lnote_find_next:
	adds r4, #CHANNEL_SIZE
	subs r3, #1
	bgt .Lnote_find_loop
	mov r4, r8
	cmp r4, #0
	beq .Lnote_done
.Lnote_take_channel:
	adds r0, r4, #0
	bl call_unlink_channel
	movs r1, #0
	str r1, [r4, #CHAN_PREV]
	ldr r3, [r5, #TRACK_CHANNELS]
	str r3, [r4, #CHAN_NEXT]
	cmp r3, #0
	beq .Lnote_link
	str r4, [r3, #0x30]
.Lnote_link:
	str r4, [r5, #TRACK_CHANNELS]
	str r5, [r4, #CHAN_TRACK]
	ldrb r0, [r5, #TRACK_LFO_DELAY]
	strb r0, [r5, #TRACK_LFO_DELAY_COUNTER]
	cmp r0, r1
	beq .Lnote_lfo_done
	adds r1, r5, #0
	bl clear_modulation
.Lnote_lfo_done:
	ldr r0, [sp]
	adds r1, r5, #0
	bl track_volume_pitch_set
	ldr r0, [r5, #TRACK_GATE_TIME]
	str r0, [r4, #CHAN_GATE_TIME]
	ldr r0, [sp, #0x10]
	strb r0, [r4, #CHAN_PRIORITY]
	ldr r0, [sp, #8]
	strb r0, [r4, #CHAN_KEY]
	ldr r0, [sp, #0x14]
	strb r0, [r4, #CHAN_RHYTHM_PAN]
	mov r6, r9
	ldrb r0, [r6]
	strb r0, [r4, #CHAN_TYPE]
	ldr r7, [r6, #4]
	str r7, [r4, #CHAN_WAVE]
	ldr r0, [r6, #8]
	str r0, [r4, #CHAN_ATTACK]
	ldrh r0, [r5, #TRACK_ECHO_VOLUME]
	strh r0, [r4, #CHAN_ECHO_VOLUME]
	bl set_channel_volume
	ldrb r1, [r4, #CHAN_KEY]
	movs r0, #8
	ldrsb r0, [r5, r0]
	adds r3, r1, r0
	bpl .Lnote_key_done
	movs r3, #0
.Lnote_key_done:
	ldr r6, [sp, #0xc]
	cmp r6, #0
	beq .Lnote_pcm_pitch
	mov r6, r9
	ldrb r0, [r6, #2]
	strb r0, [r4, #CHAN_CGB_LENGTH]
	ldrb r1, [r6, #3]
	movs r0, #0x80
	tst r0, r1
	bne .Lnote_no_sweep
	movs r0, #0x70
	tst r0, r1
	bne .Lnote_sweep_done
.Lnote_no_sweep:
	movs r1, #8
.Lnote_sweep_done:
	strb r1, [r4, #CHAN_CGB_SWEEP]
	ldrb r2, [r5, #TRACK_PITCH]
	adds r1, r3, #0
	ldr r0, [sp, #0xc]
	ldr r3, [sp, #4]
	ldr r3, [r3, #0x30]
	bl call_r3_2
	b .Lnote_start
.Lnote_pcm_pitch:
	ldrb r2, [r5, #TRACK_PITCH]
	adds r1, r3, #0
	adds r0, r7, #0
	bl midi_key_to_freq
.Lnote_start:
	str r0, [r4, #CHAN_FREQUENCY]
	movs r0, #STATUS_START
	strb r0, [r4, #CHAN_STATUS]
	ldrb r1, [r5, #TRACK_FLAGS]
	movs r0, #0xf0
	ands r0, r1
	strb r0, [r5, #TRACK_FLAGS]
.Lnote_done:
	add sp, #0x18
	pop {r0, r1, r2, r3, r4, r5, r6, r7}
	mov r8, r0
	mov r9, r1
	mov r10, r2
	mov r11, r3
	pop {r0}
	bx r0
	.align 2, 0
.Lsound_info_ptr_3:
	.4byte SOUND_INFO_PTR
.Lclock_table_2:
	.4byte gClockTable

@ EOT: the end of a note that was started without a length (TIE)
	thumb_func_start ply_endtie
	push {r4, r5}
	ldr r2, [r1, #TRACK_COMMAND]
	ldrb r3, [r2]
	cmp r3, #0x80
	bhs .Lendtie_last_key
	strb r3, [r1, #TRACK_KEY]
	adds r2, #1
	str r2, [r1, #TRACK_COMMAND]
	b .Lendtie_channels
.Lendtie_last_key:
	ldrb r3, [r1, #TRACK_KEY]
.Lendtie_channels:
	ldr r1, [r1, #CHAN_FREQUENCY]
	cmp r1, #0
	beq .Lendtie_done
	movs r4, #STATUS_START | STATUS_ENVELOPE
	movs r5, #STATUS_STOP
.Lendtie_loop:
	ldrb r2, [r1, #CHAN_STATUS]
	tst r2, r4
	beq .Lendtie_next
	tst r2, r5
	bne .Lendtie_next
	ldrb r0, [r1, #CHAN_MIDI_KEY]
	cmp r0, r3
	bne .Lendtie_next
	movs r0, #STATUS_STOP
	orrs r2, r0
	strb r2, [r1, #CHAN_STATUS]
	b .Lendtie_done
.Lendtie_next:
	ldr r1, [r1, #CHAN_NEXT]
	cmp r1, #0
	bne .Lendtie_loop
.Lendtie_done:
	pop {r4, r5}
	bx lr

@ Starts the vibrato of the track r1 anew.
	thumb_func_start clear_modulation
	movs r2, #0
	strb r2, [r1, #TRACK_LFO_VALUE]
	strb r2, [r1, #TRACK_LFO_PHASE]
	ldrb r2, [r1, #TRACK_LFO_TARGET]
	cmp r2, #0
	bne .Lclear_lfo_volume
	movs r2, #TRACK_PITCH_CHANGED
	b .Lclear_lfo_changed
.Lclear_lfo_volume:
	movs r2, #TRACK_VOLUME_CHANGED
.Lclear_lfo_changed:
	ldrb r3, [r1, #TRACK_FLAGS]
	orrs r3, r2
	strb r3, [r1, #TRACK_FLAGS]
	bx lr

@ r3 = the next byte of the track, whatever its address
	thumb_func_start next_argument_byte
	ldr r2, [r1, #TRACK_COMMAND]
	adds r3, r2, #1
	str r3, [r1, #TRACK_COMMAND]
	ldrb r3, [r2]
	bx lr

@ LFOS: speed of the vibrato
	thumb_func_start ply_lfos
	mov r12, lr
	bl next_argument_byte
	strb r3, [r1, #TRACK_LFO_SPEED]
	cmp r3, #0
	bne .Llfos_done
	bl clear_modulation
.Llfos_done:
	bx r12

@ MOD: depth of the vibrato
	thumb_func_start ply_mod
	mov r12, lr
	bl next_argument_byte
	strb r3, [r1, #TRACK_LFO_DEPTH]
	cmp r3, #0
	bne .Lmod_done
	bl clear_modulation
.Lmod_done:
	bx r12
	.align 2, 0
