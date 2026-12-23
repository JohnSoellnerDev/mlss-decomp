@ The work on the list of OAM entries that the sprites of a frame are collected in. The three
@ routines run in a heap copy (sprite_routines_init in gfx/sprite.c); gfx/sprite_draw.c has the
@ first two and the last one in C as well, without using them.

	.include "asm/macros.inc"
	.syntax unified
	.text

	@ struct OamNode
	.equ NODE_ATTR01, 0
	.equ NODE_ATTR2, 4
	.equ NODE_UNUSED, 6
	.equ NODE_KEY, 8
	.equ NODE_PREV, 0xc
	.equ NODE_NEXT, 0x10
	.equ NODE_SIZE, 0x14

	.equ OAM_ENTRY_SIZE, 8

@ oam_nodes_sort_arm(first, stop): insertion sort of the nodes from behind `first` up to `stop`,
@ the smallest key first. The key of `first` is 0, so nothing moves in front of it.
@   r0 = node to place, r1 = stop, r2 = node on its left, r3 = the last one it passed, r4, r5 = keys
	arm_func_start oam_nodes_sort_arm
	push {r4, r5}
	ldr r0, [r0, #NODE_NEXT]
.Lnext_node:
	ldr r2, [r0, #NODE_PREV]
	mov r3, #0
.Lcompare:
	ldr r4, [r0, #NODE_KEY]
	ldr r5, [r2, #NODE_KEY]
	cmp r5, r4
	bls .Lin_place
	ldr r12, [r2, #NODE_PREV]        @ exchange the two nodes: r12, r2, r0, r3 -> r12, r0, r2, r3
	ldr r3, [r0, #NODE_NEXT]
	str r0, [r12, #NODE_NEXT]
	str r2, [r3, #NODE_PREV]
	str r12, [r0, #NODE_PREV]
	str r0, [r2, #NODE_PREV]
	str r3, [r2, #NODE_NEXT]
	str r2, [r0, #NODE_NEXT]
	mov r3, r2
	mov r2, r12
	b .Lcompare
.Lin_place:
	cmp r3, #0                       @ go on behind the place where the node was
	ldrne r0, [r3, #NODE_NEXT]
	ldreq r0, [r0, #NODE_NEXT]
	cmp r0, r1
	bne .Lnext_node
	pop {r4, r5}
	bx lr
	func_end oam_nodes_sort_arm
	.globl oam_nodes_sort_arm_end
oam_nodes_sort_arm_end:

@ oam_nodes_write_arm(first, oam): copies the attributes of all nodes in use behind `first` to the
@ OAM entries from `oam` on and returns the next free entry. The matrix words between the attributes
@ stay as they are.
	arm_func_start oam_nodes_write_arm
	ldr r0, [r0, #NODE_NEXT]
	add r12, r1, #4                  @ r12 = attribute 2 of the entry at r1
.Lwrite_node:
	ldrh r2, [r0, #NODE_UNUSED]
	cmp r2, #0
	bne .Lskip_node
	ldr r2, [r0, #NODE_ATTR01]
	ldrh r3, [r0, #NODE_ATTR2]
	str r2, [r1], #OAM_ENTRY_SIZE
	strh r3, [r12], #OAM_ENTRY_SIZE
.Lskip_node:
	ldr r0, [r0, #NODE_NEXT]
	cmp r0, #0
	bne .Lwrite_node
	mov r0, r1
	bx lr
	func_end oam_nodes_write_arm
	.globl oam_nodes_write_arm_end
oam_nodes_write_arm_end:

@ oam_nodes_clear_arm(nodes, count): marks all nodes behind the first one as unused.
	arm_func_start oam_nodes_clear_arm
	sub r1, r1, #1
	mov r2, #0
	add r3, r0, #NODE_SIZE + NODE_UNUSED
	str r2, [r0, #NODE_KEY]
	mov r0, #1
.Lclear_node:
	strh r0, [r3], #NODE_SIZE
	subs r1, r1, #1
	bne .Lclear_node
	bx lr
	func_end oam_nodes_clear_arm
	.globl oam_nodes_clear_arm_end
oam_nodes_clear_arm_end:
