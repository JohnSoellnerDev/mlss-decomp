@ The start of Mario Bros. and its interrupt handlers, laid out like the start-up file of Nintendo's
@ SDK. The cartridge header in front of it (mb_rom_header) branches to crt0_start.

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
	.equ OFFSET_SOUNDCNT_X, 0x84 - OFFSET_IE

	.equ IRQ_VBLANK, 1 << 0
	.equ IRQ_HBLANK, 1 << 1
	.equ IRQ_VCOUNT, 1 << 2
	.equ IRQ_TIMER0, 1 << 3
	.equ IRQ_TIMER1, 1 << 4
	.equ IRQ_TIMER2, 1 << 5
	.equ IRQ_TIMER3, 1 << 6
	.equ IRQ_SERIAL, 1 << 7
	.equ IRQ_DMA0, 1 << 8
	.equ IRQ_DMA1, 1 << 9
	.equ IRQ_DMA2, 1 << 10
	.equ IRQ_DMA3, 1 << 11
	.equ IRQ_KEYPAD, 1 << 12
	.equ IRQ_GAMEPAK, 1 << 13

@ Sets up the two stacks and the interrupt vector and calls mb_agb_main; starts over if that returns.
	arm_func_start mb_crt0_start
	mov r0, #IRQ_MODE
	msr CPSR_fc, r0
	ldr sp, irq_stack
	mov r0, #SYS_MODE
	msr CPSR_fc, r0
	ldr sp, main_stack
	ldr r1, =INTR_VECTOR
	adr r0, mb_irq_handler           @ until its RAM copy is there (mb_agb_main)
	str r0, [r1]
	ldr r1, =mb_agb_main
	mov lr, pc
	bx r1
	b mb_crt0_start

main_stack:
	.4byte MAIN_STACK_TOP
irq_stack:
	.4byte IRQ_STACK_TOP

@ Looks for the interrupt that came, in the order of gIrqHandlers, acknowledges it and goes to its
@ handler, which returns to the BIOS. VBlank also sets the flag the BIOS's VBlankIntrWait waits for.
	.macro dispatch_interrupt handlers, sources:vararg
	mov r12, #REG_BASE
	add r3, r12, #OFFSET_IE
	ldr r2, [r3]
	and r1, r2, r2, lsr #16          @ enabled and requested
	mov r2, #0                       @ offset in the table
	ands r0, r1, #IRQ_GAMEPAK        @ the cartridge was pulled out: sound off, stop for good
	strbne r0, [r3, #OFFSET_SOUNDCNT_X]
	bne .
	add r2, r2, #4
	ands r0, r1, #IRQ_VBLANK
	strhne r0, [r12, #OFFSET_INTR_CHECK]
	bne .Lfound\@
	add r2, r2, #4
	.irp source, \sources
	ands r0, r1, #\source
	bne .Lfound\@
	add r2, r2, #4
	.endr
	ands r0, r1, #IRQ_KEYPAD
.Lfound\@:
	strh r0, [r3, #OFFSET_IF]
	ldr r1, \handlers
	add r1, r1, r2
	ldr r0, [r1]
	bx r0
	.endm

@ mb_agb_main copies the handler to the start of gMb and lets the vector point there.
	arm_func_start mb_irq_handler
	dispatch_interrupt handlers, IRQ_SERIAL, IRQ_TIMER3, IRQ_HBLANK, IRQ_VCOUNT, IRQ_TIMER0, IRQ_TIMER1, IRQ_TIMER2, IRQ_DMA0, IRQ_DMA1, IRQ_DMA2, IRQ_DMA3

@ The same without the timers 0 to 2, for a program that came over the link cable (mb_link_game_init).
	arm_func_start mb_irq_handler_no_timers
	dispatch_interrupt handlers_no_timers, IRQ_SERIAL, IRQ_TIMER3, IRQ_HBLANK, IRQ_VCOUNT, IRQ_DMA0, IRQ_DMA1, IRQ_DMA2, IRQ_DMA3

	.pool
handlers:
	.4byte gIrqHandlerTable
handlers_no_timers:
	.4byte gIrqHandlerTable
