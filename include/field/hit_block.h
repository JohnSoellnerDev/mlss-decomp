#ifndef GUARD_FIELD_HIT_BLOCK_H
#define GUARD_FIELD_HIT_BLOCK_H

#include "global.h"

struct FieldObj;

/* The blocks the bros hit from below: what they give, their look once they are used up, and the bump. */

/* The first byte of an entry of the room's block table */
enum BlockKind
{
    BLOCK_HIDDEN = 0x10, /* with one of the others: out of sight until it is hit */
    BLOCK_PER_BRO = 0x20, /* gives Mario one thing and Luigi another (drop_roll) */
    BLOCK_SECOND_LOOK = 0x40
};

struct FieldObj *block_init(struct FieldObj *block, u32 def, u32 index);
struct FieldObj *block_init_from_map(struct FieldObj *block, u8 *entry, u16 blockId, u32 def, u32 index);
void block_create_sprites(struct FieldObj *block, const u16 *spriteIds, const u16 *animIds, void *codes);
void block_save_sprite(struct FieldObj *block);
u32 block_roll_drop(struct FieldObj *block, u32 broIndex);
void block_refill(struct FieldObj *block);
void block_use_up(struct FieldObj *block);
void block_step_anim(struct FieldObj *block, u32 frame);
void block_start_bump(struct FieldObj *block);
void block_show_sprite(struct FieldObj *block);

#endif /* GUARD_FIELD_HIT_BLOCK_H */
