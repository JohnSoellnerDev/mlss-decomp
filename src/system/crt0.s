@ The start of the program and the interrupt handler, laid out like the start-up file of Nintendo's
@ SDK. The cartridge header (ROM data in front of this file) branches to crt0_start.

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ IRQ_MODE, 0x12
	.equ SYS_MODE, 0x1f
	.equ CPU_MODE_BITS, 0xdf         @ mode, Thumb and IRQ mask bits of CPSR
	.equ IRQ_MASKED, 0x80

	.equ IRQ_STACK_TOP, 0x03007fa0
	.equ MAIN_STACK_TOP, 0x03007d00
	.equ UNPACK_STACK_TOP, 0x03007a00
	.equ INTR_VECTOR, 0x03007ffc     @ where the BIOS looks for the interrupt handler

	.equ REG_IE, 0x04000200          @ IE, with IF in the high halfword
	.equ OFFSET_IF, 2                @ from REG_IE
	.equ OFFSET_IME, 8
	.equ OFFSET_SOUNDCNT_X, 0x04000084 - REG_IE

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

@ Sets up the two stacks and the interrupt vector and calls agb_main; starts over if that returns.
	arm_func_start crt0_start
	mov r0, #IRQ_MODE
	msr CPSR_fc, r0
	ldr sp, irq_stack
	mov r0, #SYS_MODE
	msr CPSR_fc, r0
	ldr sp, main_stack
	ldr r1, =INTR_VECTOR
	adr r0, irq_handler              @ until its RAM copy is there (system/main.cpp)
	str r0, [r1]
	ldr r1, =agb_main
	mov lr, pc
	bx r1
	b crt0_start

	.globl gUnpackStackTop
gUnpackStackTop:                         @ the stack of the unpack task (system/unpack_task.s)
	.4byte UNPACK_STACK_TOP
main_stack:
	.4byte MAIN_STACK_TOP
irq_stack:
	.4byte IRQ_STACK_TOP
	.4byte 0xe2459ea3                @ nothing reads this word
	.ltorg
	func_end crt0_start

@ Looks for the interrupt that came, in the order of gIrqHandlerTable: those of the link first.
@   in:  r1 = interrupts that are enabled and requested, r3 = REG_IE
@   out: r0 = the bit of the interrupt, r12 = its offset in gIrqHandlerTable
@ Goes on at the label `vblank` for VBlank, at `found` for the others.
	.macro find_interrupt found, vblank
	mov r12, #0
	.irp source, IRQ_TIMER3, IRQ_SERIAL
	ands r0, r1, #\source
	bne \found
	add r12, r12, #4
	.endr
	ands r0, r1, #IRQ_VBLANK
	bne \vblank
	add r12, r12, #4
	.irp source, IRQ_VCOUNT, IRQ_HBLANK, IRQ_DMA0, IRQ_DMA1, IRQ_DMA2, IRQ_DMA3, IRQ_KEYPAD
	ands r0, r1, #\source
	bne \found
	add r12, r12, #4
	.endr
	ands r0, r1, #IRQ_GAMEPAK        @ the cartridge was pulled out: sound off, stop for good
	strbne r0, [r3, #OFFSET_SOUNDCNT_X]
	bne .
	.endm

@ Switches the mode of the processor, with interrupts as in `mode`.
	.macro set_cpu_mode mode
	mrs r3, CPSR
	bic r3, r3, #CPU_MODE_BITS
	orr r3, r3, #\mode
	msr CPSR_fc, r3
	.endm

@ The interrupt handler. The start-up in system/main.cpp copies it to gIrqHandlerCode (0x300 bytes
@ from here on) and lets the vector point there; it runs anywhere. The BIOS calls it in IRQ mode
@ and has pushed r0-r3, r12 and lr, the address of the interrupted instruction + 4, to which it
@ returns at the end.
@
@ Without a link the handler of the interrupt runs in IRQ mode, one at a time. A VBlank also ends the
@ turn of the unpack task (system/unpack_task.s): the address in the task is put away and replaced,
@ so that the interrupt returns to unpack_task_suspend instead.
	arm_func_start irq_handler
	ldr r3, .Llink
	ldr r3, [r3]
	cmp r3, #0
	bne .Lnested
	mov r3, #0x04000000
	add r3, r3, #0x200               @ REG_IE
	ldr r2, [r3]
	and r1, r2, r2, lsr #16
	find_interrupt .Lfound, .Lvblank
.Lfound:
	strh r0, [r3, #OFFSET_IF]        @ acknowledge it
	ldr r1, .Lhandlers
	add r1, r1, r12
	ldr r0, [r1]
	bx r0                            @ returns to the BIOS

.Lvblank:
	strh r0, [r3, #OFFSET_IF]
	ldr r1, .Lhandlers_vblank
	add r1, r1, r12
	ldr r0, [r1]
	ldr r3, .Lrunning
	ldrb r12, [r3]
	cmp r12, #0
	beq .Lcall_vblank
	mov r2, #0                       @ the unpack task was at work
	strb r2, [r3]
	ldr r3, .Lime
	strh r2, [r3]
	set_cpu_mode SYS_MODE            @ from the stack of the task to the main one
	ldr r3, .Lunpack_sp
	str sp, [r3]
	ldr r3, .Lmain_sp
	ldr sp, [r3]
	set_cpu_mode IRQ_MODE | IRQ_MASKED
	ldr r3, .Lime
	mov r2, #1
	strh r2, [r3]
	ldr r3, [sp, #0x14]              @ lr, as the BIOS has pushed it
	sub r3, r3, #4
	ldr r12, .Lunpack_pc
	str r3, [r12]
	ldr r3, .Lsuspend
	str r3, [sp, #0x14]
	ldr r3, .Lsuspended
	mov r12, #1
	strb r12, [r3]
.Lcall_vblank:
	bx r0

@ With a link (gMultiLink) the handler runs in system mode on the main stack, and the interrupts of
@ the timers, the serial port and the cartridge can come in between, only not the same one again.
.Lnested:
	mov r3, #0x04000000
	add r3, r3, #0x200               @ REG_IE
	ldr r2, [r3]
	ldrh r1, [r3, #OFFSET_IME]
	mrs r0, SPSR
	push {r0, r1, r2, r3, lr}
	mov r0, #1
	strh r0, [r3, #OFFSET_IME]
	and r1, r2, r2, lsr #16
	find_interrupt .Lfound_nested, .Lfound_nested
.Lfound_nested:
	strh r0, [r3, #OFFSET_IF]
	ldr r1, .Lnested_sources
	bic r2, r2, r0
	and r1, r1, r2
	strh r1, [r3]
	set_cpu_mode SYS_MODE
	ldr r1, .Lhandlers_nested
	add r1, r1, r12
	ldr r0, [r1]
	stmfd sp!, {lr}
	adr lr, .Lhandler_done
	bx r0
.Lhandler_done:
	ldmfd sp!, {lr}
	set_cpu_mode IRQ_MODE | IRQ_MASKED
	pop {r0, r1, r2, r3, lr}
	strh r2, [r3]                    @ IE
	strh r1, [r3, #OFFSET_IME]
	msr SPSR_fc, r0
	bx lr

.Llink:
	.4byte gMultiLink
.Lhandlers:
	.4byte gIrqHandlerTable
.Lhandlers_vblank:
	.4byte gIrqHandlerTable
.Lrunning:
	.4byte gUnpackRunning
.Lime:
	.4byte REG_IE + OFFSET_IME
.Lunpack_sp:
	.4byte gUnpackSp
.Lmain_sp:
	.4byte gMainSp
.Lunpack_pc:
	.4byte gUnpackPc
.Lsuspend:
	.4byte unpack_task_suspend + 4   @ as lr of an interrupt
.Lsuspended:
	.4byte gUnpackSuspended
.Lnested_sources:
	.4byte IRQ_GAMEPAK | IRQ_SERIAL | IRQ_TIMER3 | IRQ_TIMER2 | IRQ_TIMER1 | IRQ_TIMER0
.Lhandlers_nested:
	.4byte gIrqHandlerTable
	.4byte 0x4a24921a, 0x2057454e    @ nothing reads these words
	func_end irq_handler
