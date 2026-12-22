#ifndef GUARD_FIELD_HIT_BLOCK_H
#define GUARD_FIELD_HIT_BLOCK_H

#include "global.h"

struct FieldObj;

/* The blocks the bros hit from below: what they give, their look once they are used up, and the bump. */

struct FieldObj *block_init(struct FieldObj *obj, u32 def, u32 index);
struct FieldObj *block_init_from_map(struct FieldObj *obj, u8 *entry, u16 blockId, u32 def, u32 index);
void block_create_sprites(struct FieldObj *obj, const u16 *sprite_ids, const u16 *anim_ids, void *codes);
void block_save_sprite(struct FieldObj *obj);
u32 block_roll_drop(struct FieldObj *obj, u32 broIndex);
void block_refill(struct FieldObj *obj);
void block_use_up(struct FieldObj *obj);
void block_step_anim(struct FieldObj *obj, u32 frame);
void block_start_bump(struct FieldObj *obj);
void block_show_sprite(struct FieldObj *obj);

#endif /* GUARD_FIELD_HIT_BLOCK_H */
