@ The two routines of the link cable that need the exact moment: they run in a heap copy, which
@ multi_link_open makes (system/multi_link.cpp). Between them they fill and hand over the receive
@ buffers of struct LinkState (gMultiLink).

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ OFFSET_IME, 0x208           @ from 0x04000000
	.equ REG_SIOMULTI0, 0x04000120   @ the four halfwords that came in
	.equ OFFSET_SIOCNT, 8            @ from REG_SIOMULTI0
	.equ OFFSET_SIOMLT_SEND, 0xa
	.equ OFFSET_TM3CNT_H, 0x0400010e - REG_SIOMULTI0
	.equ OFFSET_SIO_IME, 0x04000208 - REG_SIOMULTI0
	.equ INTR_CHECK, 0x03007ff8      @ the interrupts the BIOS waits for

	.equ SIO_START, 0x80
	.equ TIMER_START_WITH_IRQ, 0xc0
	.equ IRQ_SERIAL, 0x80
	.equ SYNC_WORD, 0xfefe           @ sent in front of every packet

	@ struct LinkState
	.equ LINK_PARENT, 0
	.equ LINK_PACKET_READY, 4
	.equ LINK_PACKETS_ARRIVED, 5
	.equ LINK_ERROR, 7
	.equ LINK_SERIAL_RAN, 9
	.equ LINK_SEND_POS, 0x14
	.equ LINK_RECV_POS, 0x18
	.equ LINK_PACKET, 0x1c
	.equ LINK_SENDING, 0x20
	.equ LINK_RECEIVING, 0x24
	.equ LINK_ARRIVED, 0x28
	.equ LINK_RECORDS, 0x2c

	.equ PACKET_STRIDE, 24           @ sizeof(struct LinkPacket)
	.equ LAST_WORD, 18               @ offset of the last halfword that is sent
	.equ POS_END, 22                 @ LINK_SEND_POS and LINK_RECV_POS stop here

@ Exchanges the packets that arrived last (LinkState.arrived) and those that were read last
@ (LinkState.records). Returns 1 if the new ones are complete, else 0.
@   r11 = gMultiLink, r12 = I/O registers
	arm_func_start multi_link_take_packets
	push {r8, r9, r10, r11}
	mov r12, #0x04000000
	ldr r11, =gMultiLink
	ldr r11, [r11]
	add r10, r11, #LINK_ARRIVED
	mov r9, #1
	mov r8, #0
	strb r8, [r12, #OFFSET_IME]
	ldm r10, {r0, r1}
	stmia r10!, {r1}
	stmia r10!, {r0}
	ldrb r0, [r11, #LINK_PACKETS_ARRIVED]
	strb r8, [r11, #LINK_PACKETS_ARRIVED]
	strb r9, [r12, #OFFSET_IME]
	pop {r8, r9, r10, r11}
	bx lr
	.ltorg
	func_end multi_link_take_packets
	.globl multi_link_take_packets_end
multi_link_take_packets_end:

@ The interrupt handler of a transfer: one halfword from each GBA is there. On a child it is the one of
@ the serial port, on the parent that of timer 3, which also starts the next transfer. A packet is
@ a sync word and the halfwords at the offsets 0-LAST_WORD of struct LinkPacket; the positions run
@ on a little after it, so that the children have a gap to find the sync word in.
@   r9 = position in the packet that is sent, r10 = in those that come in, r11 = gMultiLink,
@   r12 = REG_SIOMULTI0
	arm_func_start multi_link_serial_irq
	mov r12, #0x04000000
	add r12, r12, #0x120             @ REG_SIOMULTI0
	ldm r12, {r0, r1}
	push {r7, r8, r9, r10, r11}
	ldr r11, =gMultiLink
	ldr r11, [r11]
	mov r8, #SYNC_WORD & 0xff
	add r8, r8, #SYNC_WORD & 0xff00
	push {r0, r1}                    @ the four halfwords, in the order of the GBAs
	mov r0, #1
	ldrh r1, [r12, #OFFSET_SIOCNT]
	and r1, r0, r1, lsr #6
	strb r1, [r11, #LINK_ERROR]
	ldr r9, [r11, #LINK_SEND_POS]
	ldr r10, [r11, #LINK_RECV_POS]

	ldrh r2, [sp]                    @ the parent's sync word, after a whole packet?
	cmp r2, r8
	bne .Lsend
	cmp r10, #LAST_WORD
	ble .Lsend
	mvn r10, #1                      @ -2: the next halfword is the first one
	ldr r0, [r11, #LINK_ARRIVED]
	ldr r1, [r11, #LINK_RECEIVING]
	str r0, [r11, #LINK_RECEIVING]
	str r1, [r11, #LINK_ARRIVED]
	mov r2, #0
	ldrb r0, [r11, #LINK_PACKET_READY]
	beq .Lwake                       @ never taken: a `cmp r0, #0` is missing, so a packet goes out
	ldr r0, [r11, #LINK_PACKET]      @ each time, finished or not
	ldr r1, [r11, #LINK_SENDING]
	str r0, [r11, #LINK_SENDING]
	str r1, [r11, #LINK_PACKET]
	strb r2, [r11, #LINK_PACKET_READY]
	mov r9, #0
.Lwake:                                  @ let the BIOS see the interrupt: a child's frame begins
	strh r2, [r12, #OFFSET_SIO_IME]
	ldr r1, =INTR_CHECK
	ldrh r0, [r1]
	orr r0, r0, #IRQ_SERIAL
	strh r0, [r1]
	mov r3, #1
	strh r3, [r12, #OFFSET_SIO_IME]

.Lsend:                                  @ the halfword for the next transfer
	cmp r9, #LAST_WORD
	ldrle r0, [r11, #LINK_SENDING]
	ldrhle r1, [r0, r9]
	strhle r1, [r12, #OFFSET_SIOMLT_SEND]
	cmp r9, #POS_END
	addlt r9, r9, #2

	cmp r10, #0                      @ store what came in, except the sync word
	addlt sp, sp, #8
	blt .Lreceived
	mov r8, #3
	ldr r7, [r11, #LINK_RECEIVING]
	add r7, r7, r10
.Lnext_gba:
	ldrh r0, [sp], #2
	strh r0, [r7], #PACKET_STRIDE
	subs r8, r8, #1
	bge .Lnext_gba
	cmp r10, #LAST_WORD
	moveq r0, #1
	strbeq r0, [r11, #LINK_PACKETS_ARRIVED]
.Lreceived:
	cmp r10, #POS_END
	addlt r10, r10, #2
	ldrb r0, [r11, #LINK_PARENT]
	movne r2, #0
	strhne r2, [r12, #OFFSET_TM3CNT_H]
	cmp r9, #POS_END
	bge .Ldone
	cmp r0, #0
	beq .Ldone
	ldrh r1, [r12, #OFFSET_SIOCNT]   @ the parent goes on: start the transfer, and the timer for the
	orr r1, r1, #SIO_START           @ one after it
	strh r1, [r12, #OFFSET_SIOCNT]
	mov r2, #TIMER_START_WITH_IRQ
	strh r2, [r12, #OFFSET_TM3CNT_H]
.Ldone:
	str r9, [r11, #LINK_SEND_POS]
	str r10, [r11, #LINK_RECV_POS]
	mov r0, #1
	strb r0, [r11, #LINK_SERIAL_RAN]
	pop {r7, r8, r9, r10, r11}
	bx lr
	.ltorg
	.globl multi_link_serial_irq_end
multi_link_serial_irq_end:
	.4byte 0xf154a542                @ nothing reads this word
	func_end multi_link_serial_irq
