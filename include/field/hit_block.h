#ifndef GUARD_FIELD_HIT_BLOCK_H
#define GUARD_FIELD_HIT_BLOCK_H

#include "global.h"

struct FieldObj;

/* Hit blocks: their state-class constructor, drops, hittable sprite swaps and per-frame animation. */

struct FieldObj *obj_init_state(struct FieldObj *obj, u32 def, u32 index);
struct FieldObj *obj_init_from_entry(struct FieldObj *obj, u8 *entry, u16 blockId, u32 def, u32 index);
void obj_replace_sprite(struct FieldObj *obj, const u16 *sprite_ids, const u16 *anim_ids, void *codes);
void obj_apply_pending_sprite(struct FieldObj *obj);
u32 obj_apply_anim_code(struct FieldObj *obj, u32 broIndex);
void obj_activate_sprite(struct FieldObj *obj);
void obj_commit_sprite(struct FieldObj *obj);
void obj_step_anim(struct FieldObj *obj, u32 frame);
void obj_clear_mask_if_timer(struct FieldObj *obj);
void script_init_obj_refresh_sprite(struct FieldObj *obj);

#endif /* GUARD_FIELD_HIT_BLOCK_H */
