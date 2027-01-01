@ The start of the program that receives the battle of Mario Bros. Consoles without a cartridge got it over the link
@ cable with the BIOS's MultiBoot; the one that sent it jumps to boot_crt0_start in its own copy.

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ IRQ_MODE, 0x12
	.equ SYS_MODE, 0x1f
	.equ CPU_MODE_BITS, 0xdf         @ the mode and what switches the interrupts off
	.equ IRQ_OFF, 0x80

	.equ IRQ_STACK_TOP, 0x03007f80
	.equ MAIN_STACK_TOP, 0x03007e00
	.equ INTR_VECTOR, 0x03007ffc     @ where the BIOS looks for the interrupt handler
	.equ BG_PLTT, 0x05000000

	.equ REG_BASE, 0x04000000
	.equ OFFSET_IE, 0x200
	.equ OFFSET_IF, 2                @ from REG_IE

	.equ IRQ_VBLANK, 1 << 0
	.equ IRQ_HBLANK, 1 << 1
	.equ IRQ_VCOUNT, 1 << 2
	.equ IRQ_TIMER3, 1 << 6
	.equ IRQ_SERIAL, 1 << 7
	.equ IRQ_DMA0, 1 << 8
	.equ IRQ_DMA1, 1 << 9
	.equ IRQ_DMA2, 1 << 10
	.equ IRQ_DMA3, 1 << 11
	.equ IRQ_KEYPAD, 1 << 12
	.equ IRQ_GAMEPAK, 1 << 13

	.equ REG_SIOMULTI0, 0x04000120
	.equ OFFSET_SIOCNT, 8            @ from REG_SIOMULTI0
	.equ OFFSET_SIOMLT_SEND, 10
	.equ SIO_ERROR, 1 << 6
	.equ SIO_START, 1 << 7

	.equ HEADER_GAME_CODE, 0x020000ac

@ The BIOS starts the program here, behind the header.
	arm_func_start boot_start
	b boot_hand_shake

	.space 4                         @ the BIOS writes here how the program came and the number of this console

@ The parameters, which mb_link_copy_boot_program fills in (BOOT_* in include/mario_bros/link_menu.h)
	.space 0x18

@ Waits for a transfer in multiplayer mode. Returns what the parent has sent in r1; NE: there was an error.
@ r0 = REG_SIOMULTI0
	arm_func_start boot_hand_shake_recv
	ldrh r1, [r0, #OFFSET_SIOCNT]
	tst r1, #SIO_START
	beq boot_hand_shake_recv
.Ltransfer:
	ldrh r1, [r0, #OFFSET_SIOCNT]
	tst r1, #SIO_START
	bne .Ltransfer
	ldrh r1, [r0, #OFFSET_SIOCNT]
	tst r1, #SIO_ERROR
	bxne lr
	ldrh r1, [r0]
	bx lr

@ The hand shake after the MultiBoot, with multi_boot_hand_shake of the parent: 0, a few single bits and the game code in
@ the header. So all consoles start at the same time.
	arm_func_start boot_hand_shake
	ldr r0, =REG_SIOMULTI0
.Lbegin:
	bl boot_hand_shake_recv
	bne .Lbegin
	mov r2, #0
	strh r2, [r0, #OFFSET_SIOMLT_SEND]
	cmp r1, #0
	bne .Lbegin
	mov r2, #0x8000
.Lnext_bit:
	mov r1, #0
.Lsend_bit:
	strh r1, [r0, #OFFSET_SIOMLT_SEND]
	bl boot_hand_shake_recv
	bne .Lbegin
	cmp r1, r2
	bne .Lnext_bit
	lsr r2, r2, #5
	cmp r1, #0
	bne .Lsend_bit

	ldr r3, =HEADER_GAME_CODE
	ldrh r2, [r3]
	strh r2, [r0, #OFFSET_SIOMLT_SEND]
	bl boot_hand_shake_recv
.Lfailed:
	bne .Lfailed
	cmp r1, r2
	bne .Lfailed
	ldrh r2, [r3, #2]
	strh r2, [r0, #OFFSET_SIOMLT_SEND]
	bl boot_hand_shake_recv
	bne .Lfailed
	cmp r1, r2
	bne .Lfailed
	mov r1, #0
	strh r1, [r0, #OFFSET_SIOMLT_SEND]
	ldr lr, =boot_crt0_start
	bx lr
	.pool

	.space 0x100

@ Sets up the two stacks and the interrupt vector and calls boot_main; starts over if that returns.
	arm_func_start boot_crt0_start
	mov r0, #IRQ_MODE
	msr CPSR_fc, r0
	ldr sp, irq_stack
	mov r0, #SYS_MODE
	msr CPSR_fc, r0
	ldr sp, main_stack
	ldr r1, =INTR_VECTOR
	adr r0, boot_irq_handler         @ until its RAM copy is there (boot_init)
	str r0, [r1]
	ldr r1, =boot_main
	mov lr, pc
	bx r1
	b boot_crt0_start

main_stack:
	.4byte MAIN_STACK_TOP
irq_stack:
	.4byte IRQ_STACK_TOP

@ Looks for the interrupt that came, in the order of gBootIrqHandlers, acknowledges it and calls its handler. While that
@ runs, the link cable can interrupt it. Without its cartridge the console stops.
	arm_func_start boot_irq_handler
	mov r3, #REG_BASE
	add r3, r3, #OFFSET_IE
	ldr r12, [r3]
	mrs r0, SPSR
	stmfd sp!, {r0, r3, r12, lr}
	and r1, r12, r12, lsr #16        @ enabled and requested
	mov r2, #0                       @ offset in the table
	ands r0, r1, #IRQ_SERIAL | IRQ_TIMER3
	bne .Lfound
	add r2, r2, #4
	.irp source, IRQ_VBLANK, IRQ_HBLANK, IRQ_VCOUNT, IRQ_DMA0, IRQ_DMA1, IRQ_DMA2, IRQ_DMA3, IRQ_KEYPAD
	ands r0, r1, #\source
	bne .Lfound
	add r2, r2, #4
	.endr
	ands r0, r1, #IRQ_GAMEPAK
	mov r3, #BG_PLTT
	strh r0, [r3]
	bne .
.Lfound:
	strh r0, [r3, #OFFSET_IF]
	mov r1, #IRQ_GAMEPAK | IRQ_SERIAL | IRQ_TIMER3
	and r1, r1, r12
	strh r1, [r3]

	@ the handler runs with the main stack
	mrs r3, CPSR
	bic r3, r3, #CPU_MODE_BITS
	orr r3, r3, #SYS_MODE
	msr CPSR_fc, r3
	ldr r1, =gBootIrqHandlerTable
	add r1, r1, r2
	ldr r0, [r1]
	stmfd sp!, {lr}
	add lr, pc, #0
	bx r0
	ldmfd sp!, {lr}

	mrs r3, CPSR
	bic r3, r3, #CPU_MODE_BITS
	orr r3, r3, #IRQ_OFF | IRQ_MODE
	msr CPSR_fc, r3
	ldmfd sp!, {r0, r3, r12, lr}
	strh r12, [r3]
	msr SPSR_fc, r0
	bx lr
	.pool
