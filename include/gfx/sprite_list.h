#ifndef GUARD_GFX_SPRITE_LIST_H
#define GUARD_GFX_SPRITE_LIST_H

#include "global.h"

struct ActorPart;
struct Actor;
struct ActorPart;
struct OamNode;
struct Sprite;
struct TaskNode;

/* The battle's sprites from frame to frame: battlers and actors in their slots, palette animations, and what
 * is drawn for actors that show their sprite several times. */

void battle_update_sprites(void);
void hammer_sprites_set_colour(void);
void model_tasks_step(void);
struct ActorPart *place_part_in_slot(u32 slot, s32 id, s32 x, s32 y, s32 z, s32 flipX, s32 keep);
void part_release(struct ActorPart *part);
struct ActorPart *place_part_by_layout(s32 slot, s32 id, s32 countBeaten);
void sprite_palette_anim_start(struct TaskNode *task);
void sprite_palette_anim_replace(struct TaskNode *task);
void sprite_palette_anim_stop(struct Sprite *sprite, s32 restore);
void sprite_show(struct Sprite *sprite);
void sprite_release_palettes(struct Sprite *rec);
struct Actor *actor_spawn(struct ActorPart *parent, u32 spriteId, s32 x, s32 y, s32 z, u32 flipX, u32 extra);
struct Actor *actor_spawn_child(struct Actor *src, u16 spriteId, struct Actor *at);
struct Actor *fixed_actor_init(s32 slot, u32 height);
void actor_release(struct Actor *actor);
void draw_nodes_step(void);
void oam_rows_draw(void *oamList, u32 count, s32 x, s32 y, u32 zBits, u32 attr0Bits, u32 flipX);
u16 *shadows_draw(u16 *oam);

#endif /* GUARD_GFX_SPRITE_LIST_H */
