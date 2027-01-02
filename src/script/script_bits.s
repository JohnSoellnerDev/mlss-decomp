@ Reads the packed arguments of script commands. script_vars.cpp copies the routine to RAM
@ (gScriptReadBits).

	.include "asm/macros.inc"
	.syntax unified
	.text

@ script_read_bits(pos, bitsLeft, count): the next `count` bits of the script, the highest one first. *pos is
@ the byte with the next bit, *bitsLeft (1-8) the number of its bits that were not read yet; both move on.
@   r0 = value, r3 = pos, r4 = *pos, r5 = byte, r6 = bits left in it, r7 = the same after the read
@   (negative: the byte is not enough), r8 = mask, r9 = 1
	arm_func_start script_read_bits
	push {r4, r5, r6, r7, r8, r9}
	mov r3, r0
	mov r0, #0
	mov r9, #1
	ldr r4, [r3]
	ldrh r6, [r1]
	rsb r7, r2, #0
.Lnext_byte:
	ldrb r5, [r4]
	adds r7, r6, r7
	bpl .Llast_byte
	add r6, r2, r7                   @ the bits read when this byte is through: less than 8 only if it
	mov r8, #0xff                    @ is the first one and was begun already
	cmp r6, #8
	rsblt r8, r9, r9, lsl r6
	and r5, r5, r8
	add r0, r5, r0, lsl #8
	mov r6, #8
	add r4, r4, r9
	b .Lnext_byte
.Llast_byte:
	rsb r6, r7, #8
	rsb r8, r9, r9, lsl r2
	and r8, r8, r5, lsr r7
	add r0, r8, r0, lsl r6
	moveq r7, #8                     @ the byte is used up
	addeq r4, r4, r9
	str r4, [r3]
	strh r7, [r1]
	pop {r4, r5, r6, r7, r8, r9}
	bx lr
	func_end script_read_bits
	.globl script_read_bits_end
script_read_bits_end:
