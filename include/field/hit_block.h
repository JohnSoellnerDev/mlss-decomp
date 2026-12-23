#ifndef GUARD_FIELD_HIT_BLOCK_H
#define GUARD_FIELD_HIT_BLOCK_H

#include "global.h"

struct FieldObj;

/* The blocks the bros hit from below: what they give, their look once they are used up, and the bump. */

struct FieldObj *block_init(struct FieldObj *block, u32 def, u32 index);
struct FieldObj *block_init_from_map(struct FieldObj *block, u8 *entry, u16 blockId, u32 def, u32 index);
void block_create_sprites(struct FieldObj *block, const u16 *sprite_ids, const u16 *anim_ids, void *codes);
void block_save_sprite(struct FieldObj *block);
u32 block_roll_drop(struct FieldObj *block, u32 broIndex);
void block_refill(struct FieldObj *block);
void block_use_up(struct FieldObj *block);
void block_step_anim(struct FieldObj *block, u32 frame);
void block_start_bump(struct FieldObj *block);
void block_show_sprite(struct FieldObj *block);

#endif /* GUARD_FIELD_HIT_BLOCK_H */
