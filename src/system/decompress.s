@ The decompression of graphics, maps and scripts. It runs in a heap copy, which unpack_init makes
@ (system/unpack.cpp, gRamDecompressRoutine).
@
@ Packed data starts with its unpacked size: bits 0-5 of the first byte, whose bits 6-7 give the
@ number of bytes with more of it (read_packed_length); the routine only skips it. Commands follow:
@
@   0ccccoo oooooooo        copy c + 2 bytes from o - 0x400 bytes before the end of the output
@   100ccccc                c + 1 bytes that follow
@   101ccccc                c + 1 pairs of a 0 and a byte that follows
@   110ccccc vvvvvvvv       c + 2 times the byte v
@   111ccccc                c + 1 zeros (c < 31)
@   11111111 cccccccc       c + 32 zeros
@   01111111 11111111       the end

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ BACK_REFERENCE_BITS, 10

@ decompress(source, output), and a second entry for the unpack task, DECOMPRESS_FROM_TASK bytes
@ behind the first (system/unpack_task.s), which has the return address in r2: lr is lost when the task
@ is interrupted.
@   r0 = source, r1 = output, r2 = command, r4 = 2, r5 = count, r8 = -1 << BACK_REFERENCE_BITS,
@   r9 = 0, r10 = 1
	arm_func_start decompress
	push {r4, r5, r6, r7, r8, r9, r10, r11}
	stmfd sp!, {lr}
	b .Lunpack

	push {r4, r5, r6, r7, r8, r9, r10, r11}
	stmfd sp!, {r2}
.Lunpack:
	mov r9, #0
	mov r10, #1
	mov r4, #2
	ldrb r2, [r0], r10               @ skip the size
	lsr r2, r2, #6
	add r0, r0, r2
	mvn r8, r9
	lsl r8, r8, #BACK_REFERENCE_BITS

.Lcommand:
	ldrb r2, [r0], r10
	lsrs r12, r2, #7
	beq .Lback_reference
	and r5, r2, #0x1f
	add r5, r5, r10
	and r12, r2, #0x60
	teq r12, #0x00
	beq .Lliterals
	teq r12, #0x20
	beq .Lpairs
	teq r12, #0x40
	beq .Lrun
	teq r2, #0xff
	bne .Lzeros
	ldrb r3, [r0], r10
	add r5, r3, #32
.Lzeros:
	strb r9, [r1], r10
	subs r5, r5, r10
	bne .Lzeros
	b .Lcommand

.Lliterals:
	ldrb r12, [r0], r10
	strb r12, [r1], r10
	subs r5, r5, r10
	bne .Lliterals
	b .Lcommand

.Lpairs:
	strb r9, [r1], r10
	ldrb r12, [r0], r10
	strb r12, [r1], r10
	subs r5, r5, r10
	bne .Lpairs
	b .Lcommand

.Lrun:
	ldrb r3, [r0], r10
	add r5, r5, r10
.Lrun_byte:
	strb r3, [r1], r10
	subs r5, r5, r10
	bne .Lrun_byte
	b .Lcommand

.Lback_reference:
	ldrb r3, [r0], r10
	teq r2, #0x7f
	teqeq r3, #0xff
	beq .Lend
	and r12, r2, #3
	orr r3, r3, r12, lsl #8
	orr r3, r3, r8                   @ r3 = offset from the end of the output, negative
	add r5, r4, r2, lsr #2
.Lcopy_byte:
	ldrb r12, [r1, r3]
	strb r12, [r1], r10
	subs r5, r5, r10
	bne .Lcopy_byte
	b .Lcommand

.Lend:
	ldmfd sp!, {r0}
	pop {r4, r5, r6, r7, r8, r9, r10, r11}
	bx r0
	func_end decompress
	.globl decompress_end
decompress_end:
