@ The start of the battle as a program of its own and its interrupt handler. What received the program jumps here.

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ IRQ_MODE, 0x12
	.equ SYS_MODE, 0x1f

	.equ IRQ_STACK_TOP, 0x03007f80
	.equ MAIN_STACK_TOP, 0x03007e00
	.equ INTR_VECTOR, 0x03007ffc     @ where the BIOS looks for the interrupt handler

	.equ REG_BASE, 0x04000000
	.equ OFFSET_IE, 0x200
	.equ OFFSET_INTR_CHECK, -8       @ the BIOS's flags at 0x03007ff8, seen from REG_BASE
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

@ Sets up the two stacks and the interrupt vector and calls mb_link_game_main; starts over if that returns.
	arm_func_start mb_crt0_start
	mov r0, #IRQ_MODE
	msr CPSR_fc, r0
	ldr sp, irq_stack
	mov r0, #SYS_MODE
	msr CPSR_fc, r0
	ldr sp, main_stack
	ldr r1, =INTR_VECTOR
	adr r0, mb_irq_handler           @ until its RAM copy is there (mb_link_game_init)
	str r0, [r1]
	ldr r1, =mb_link_game_main
	mov lr, pc
	bx r1
	b mb_crt0_start

main_stack:
	.4byte MAIN_STACK_TOP
irq_stack:
	.4byte IRQ_STACK_TOP

@ Looks for the interrupt that came, in the order of gIrqHandlers, acknowledges it and goes to its
@ handler, which returns to the BIOS. VBlank also sets the flag the BIOS's VBlankIntrWait waits for.
	arm_func_start mb_irq_handler
	mov r12, #REG_BASE
	add r3, r12, #OFFSET_IE
	ldr r2, [r3]
	and r1, r2, r2, lsr #16          @ enabled and requested
	mov r2, #0                       @ offset in the table
	ands r0, r1, #IRQ_VBLANK
	strhne r0, [r12, #OFFSET_INTR_CHECK]
	bne .Lfound
	add r2, r2, #4
	.irp source, IRQ_SERIAL, IRQ_TIMER3, IRQ_HBLANK, IRQ_VCOUNT, IRQ_DMA0, IRQ_DMA1, IRQ_DMA2, IRQ_DMA3, IRQ_KEYPAD
	ands r0, r1, #\source
	bne .Lfound
	add r2, r2, #4
	.endr
	ands r0, r1, #IRQ_GAMEPAK
.Lfound:
	strh r0, [r3, #OFFSET_IF]
	ldr r1, =gIrqHandlerTable
	add r1, r1, r2
	ldr r0, [r1]
	bx r0

	.pool
