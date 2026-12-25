#ifndef GUARD_FIELD_ROOM_SPRITES_H
#define GUARD_FIELD_ROOM_SPRITES_H

#include "global.h"
#include "struct/field_map.h"
#include "struct/map_tile.h"
#include "struct/stack_arg.h"

struct Room;
struct Task;

void room_step_battle_star(struct Room *room);
bool room_in_transition(struct Room *room);
void room_run_triggers(struct Task *task);
void room_draw_sprites(struct Task *task);
u16 *room_draw_button(struct Task *task, u16 *oam, u32 broIndex, u32 small);
void sprite_dir_anim(u32 bank, u32 index, s32 frame, u8 *outRecord, u8 *outFlip);
void room_trigger_task_destroy(struct Task *task, u32 flags);
struct Task *room_trigger_task_init(struct Task *task, u8 prio, const u8 *tag);
struct Task *room_sprite_task_init(struct Task *task, u8 prio, const u8 *tag);
struct MapTile *map_tile_heights(struct FieldMap *map, s32 x, s32 y, s32 *floor, s32 *blockBottom,
                                 s32 *blockTop, BoolArg withSlopesArg, BoolArg openTopsArg);

/* The same for calls whose first flag, or both, are constants (see struct/stack_arg.h) */
#define TILE_QUERY                                                                                  \
    ((struct MapTile * (*)(struct FieldMap *, s32, s32, s32 *, s32 *, s32 *, BoolSlotArg, BoolArg)) \
         map_tile_heights)

#define TILE_QUERY_CONST                                                                                \
    ((struct MapTile * (*)(struct FieldMap *, s32, s32, s32 *, s32 *, s32 *, BoolSlotArg, BoolSlotArg)) \
         map_tile_heights)

#endif /* GUARD_FIELD_ROOM_SPRITES_H */
