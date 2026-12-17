#ifndef GUARD_FIELD_HIT_BLOCK_H
#define GUARD_FIELD_HIT_BLOCK_H

#include "global.h"

/* Hit blocks: their state-class constructor, drops, hittable sprite swaps and per-frame animation. */

u32 obj_init_state(u8 *obj, u32 def, u32 index);
u32 obj_init_from_entry(u8 *obj, u8 *entry, u16 blockId, u32 a, u32 b);
void obj_replace_sprite(u8 *obj, const u16 *sprite_ids, const u16 *anim_ids, void *codes);
void obj_apply_pending_sprite(u8 *obj);
u32 obj_apply_anim_code(u8 *obj, u32 arg);
void obj_activate_sprite(u8 *obj);
void obj_commit_sprite(u8 *obj);
void obj_step_anim(u8 *obj, u32 frame);
void obj_clear_mask_if_timer(u8 *obj);
void script_init_obj_refresh_sprite(u8 *obj);

#endif /* GUARD_FIELD_HIT_BLOCK_H */
