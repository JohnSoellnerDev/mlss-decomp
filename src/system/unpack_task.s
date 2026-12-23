@ The unpack task: a second thread of the program next to the main one, with a stack of its own. Once a
@ frame, when the main program has nothing left to do, unpack_task_resume lets gUnpackTask run in
@ the rest of the frame, and the VBlank interrupt (irq_handler) takes the processor away again.
@ gUnpackTask is unpack_queue_run or NULL. All of this runs in ROM.
@
@ What is saved of a task that was interrupted: gUnpackPc, gUnpackSp and gUnpackRegs (r0-r12, CPSR), but
@ not lr. Nothing that runs in the task may need lr while interrupts are on.

	.include "asm/macros.inc"
	.syntax unified
	.text

	.equ REG_VCOUNT, 0x04000006
	.equ REG_IME, 0x04000208

	.equ DECOMPRESS_FROM_TASK, 12    @ the entry of decompress that returns to r2

	@ struct UnpackJob
	.equ JOB_STATE, 0
	.equ JOB_SRC, 4
	.equ JOB_DST, 8
	.equ JOB_ON_DONE, 0xc
	.equ UNPACK_DONE, 0

	.equ UNPACK_QUEUE_SIZE, 32
	.equ REGS_CPSR, 13 * 4           @ in gUnpackRegs

@ Unpacks the jobs in the queue until it is empty.
@   r4 = slot of the job, r5 = gUnpackQueueCount, r6 = gUnpackQueueHead, r7 = gUnpackQueue
	arm_func_start unpack_queue_run
	push {r4, r5, r6, r7, r8, r9, r10, r11, lr}
	ldr r7, =gUnpackQueue
	ldr r6, =gUnpackQueueHead
	ldr r5, =gUnpackQueueCount
	ldrb r0, [r5]
.Lnext_job:
	cmp r0, #0
	beq .Lqueue_empty
	ldrb r0, [r6]
	lsl r0, r0, #2
	add r4, r0, r7
	ldr r3, [r4]
	ldr r0, [r3, #JOB_SRC]
	ldr r1, [r3, #JOB_DST]
	mov r2, pc
	add r2, r2, #16                  @ r2 = .Lunpacked
	ldr r3, =gRamDecompressRoutine
	ldr r3, [r3]
	add r3, r3, #DECOMPRESS_FROM_TASK
	bx r3
.Lunpacked:
	ldr r3, [r4]
	ldr r12, [r3, #JOB_ON_DONE]
	cmp r12, #0
	beq .Lremove
	ldr r4, =REG_IME                 @ (this loses the slot and perhaps the job in r3, but no job
	mov r0, #0                       @ has a function to call)
	strh r0, [r4]
	mov lr, pc
	bx r12
	mov r0, #1
	strh r0, [r4]
.Lremove:
	mov r0, #UNPACK_DONE
	str r0, [r3, #JOB_STATE]
	str r0, [r4]
	ldrb r0, [r6]
	add r0, r0, #1
	mov r1, #UNPACK_QUEUE_SIZE - 1
	and r0, r0, r1
	strb r0, [r6]
	ldrb r0, [r5]
	sub r0, r0, #1
	strb r0, [r5]
	b .Lnext_job
.Lqueue_empty:
	pop {r4, r5, r6, r7, r8, r9, r10, r11}
	ldmfd sp!, {r0}
	bx r0
	.ltorg
	.4byte 0x4a24921a                @ nothing reads this word
	func_end unpack_queue_run

@ Lets the unpack task run until it is done or the next VBlank comes; returns to the caller in both
@ cases. In the lines right before VBlank it does nothing: an interrupt in the middle of the
@ switch would lose the state of the task.
	arm_func_start unpack_task_resume
	ldr r12, .Lvcount
	ldrh r12, [r12]
	mov r0, #150
	cmp r12, r0
	ble .Lenough_time
	mov r0, #159
	cmp r12, r0
	ble .Lreturn
.Lenough_time:
	ldr r12, .Ltask
	ldr r12, [r12]
	cmp r12, #0
	beq .Lreturn
	push {r4, r5, r6, r7, r8, r9, r10, r11}
	stmfd sp!, {lr}
	ldr r2, .Lime
	mov r3, #0
	strh r3, [r2]
	ldr r0, .Lrunning
	mov r3, #1
	strb r3, [r0]
	ldr r2, .Ltask_sp                @ to the stack of the task
	ldr r1, .Lmain_sp
	mov r0, sp
	ldr r3, [r2]
	str r0, [r1]
	mov sp, r3
	ldr r1, .Lsuspended
	mov r3, #0
	ldrb r0, [r1]
	strb r3, [r1]
	ldr r2, .Lime
	mov r3, #1
	strh r3, [r2]
	cmp r0, #0
	beq .Lstart_task

	ldr r0, .Ltask_pc                @ go on where it was interrupted
	ldr lr, .Ltask_regs
	ldr r0, [r0]
	add lr, lr, #REGS_CPSR
	stmfd sp!, {r0}
	ldmda lr!, {r0}
	msr CPSR_fc, r0
	ldmda lr!, {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12}
	ldmfd sp!, {lr}
.Lreturn:
	bx lr

.Lstart_task:
	mov lr, pc
	bx r12
	ldr r1, .Lime                    @ it is done: back to the main stack
	mov r12, #0
	strh r12, [r1]
	ldr r3, .Lrunning_done
	strb r12, [r3]
	ldr r0, .Ltask_sp_done
	str sp, [r0]
	ldr r0, .Lmain_sp_done
	ldr r0, [r0]
	mov sp, r0
	mov r12, #1
	strh r12, [r1]
	ldmfd sp!, {r0}
	pop {r4, r5, r6, r7, r8, r9, r10, r11}
	bx r0

@ The VBlank interrupt returns to this place when it came during the task, with the registers of the
@ task but already on the main stack. Saves them and returns to the caller of unpack_task_resume.
	.globl unpack_task_suspend
unpack_task_suspend:
	ldr lr, .Ltask_regs_suspend
	stmia lr!, {r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12}
	mrs r1, CPSR
	stm lr, {r1}
	ldmfd sp!, {r0}
	pop {r4, r5, r6, r7, r8, r9, r10, r11}
	bx r0

.Lvcount:
	.4byte REG_VCOUNT
.Ltask:
	.4byte gUnpackTask
.Lime:
	.4byte REG_IME
.Lrunning:
	.4byte gUnpackRunning
.Ltask_sp:
	.4byte gUnpackSp
.Lmain_sp:
	.4byte gMainSp
.Lsuspended:
	.4byte gUnpackSuspended
.Ltask_pc:
	.4byte gUnpackPc
.Ltask_regs:
	.4byte gUnpackRegs
.Lrunning_done:
	.4byte gUnpackRunning
.Ltask_sp_done:
	.4byte gUnpackSp
.Lmain_sp_done:
	.4byte gMainSp
.Ltask_regs_suspend:
	.4byte gUnpackRegs
	func_end unpack_task_resume
