#ifndef GUARD_BATTLE_BATTLE_SPRITES_H
#define GUARD_BATTLE_BATTLE_SPRITES_H

#include "global.h"

struct OamNode;

struct Actor;
struct ActorPart;
struct Sprite;
struct TaskNode;

void battle_update_sprites(void);
void hammer_sprites_set_colour(void);
void model_tasks_step(void);

ActorPart *place_part_in_slot(u32 slot, s32 id, s32 x, s32 y, s32 z, s32 flipX, s32 keep);
void part_release(ActorPart *part);
ActorPart *place_part_by_layout(s32 slot, s32 id, s32 countBeaten);

void sprite_palette_anim_replace(TaskNode *task);
void sprite_palette_anim_stop(Sprite *sprite, s32 restore);
void sprite_show(Sprite *sprite);

Actor *actor_spawn(ActorPart *parent, u16 spriteId, s32 x, s32 y, s32 z, u32 flipX, u32 extra);
Actor *actor_spawn_child(Actor *src, u16 spriteId, Actor *at);
Actor *fixed_actor_init(s32 slot, u32 height);
void actor_release(Actor *actor);

void draw_nodes_step(void);
void oam_rows_draw(OamNode **cursor, u32 count, s32 x, s32 y, u32 zBits, u16 attr0, u32 flipX);
u16 *shadows_draw(u16 *oam);

#endif /* GUARD_BATTLE_BATTLE_SPRITES_H */
