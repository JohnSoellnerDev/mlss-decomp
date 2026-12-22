#ifndef GUARD_GFX_SPRITE_LIST_H
#define GUARD_GFX_SPRITE_LIST_H

#include "global.h"

struct ActorPart;
struct OamNode;
struct Actor;
struct ActorPart;
struct Sprite;
struct SpriteNode;
struct TaskNode;

/* Sprite nodes and object pool: per-frame sprite updates, slot allocation, object spawn and release, and
 * OAM output of active parts. */

void sprite_frame_update(void);
void update_slot_sprites(void);
void update_sprite_list(void);
struct ActorPart *place_part_in_slot(u32 slot, s32 mode, s32 a2, s32 a3, s32 s0, s32 s4, s32 keep);
void release_object(struct ActorPart *part);
struct ActorPart *place_from_table(s32 slot, s32 mode, s32 countBeaten);
void alloc_slot_for_node(struct TaskNode *task);
void alloc_slot_refresh_for_node(struct TaskNode *task);
void refresh_slots_for_mask(struct Sprite *ent, s32 mode);
void sprite_entry_update(struct Sprite *ent);
void obj_bind_slots(struct Sprite *rec);
struct Actor *obj_spawn(struct ActorPart *parent, u32 groupFlags, s32 x, s32 y, s32 z, u32 visible,
                        u32 extra);
struct Actor *obj_spawn_linked(struct Actor *src, u16 type, struct Actor *at);
struct Actor *pool_slot_init(s32 slot, u32 height);
void obj_release(struct Actor *obj);
void draw_sprite_nodes(void);
void oam_place_points(void *oamList, u32 count, s32 x, s32 y, u32 zBits, u32 attr0Bits, u32 flipX);
u16 *emit_active_parts_oam(u16 *oam);

#endif /* GUARD_GFX_SPRITE_LIST_H */
