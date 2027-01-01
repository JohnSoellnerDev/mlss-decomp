#ifndef GUARD_FIELD_ROOM_SPRITES_H
#define GUARD_FIELD_ROOM_SPRITES_H

#include "global.h"
#include "struct/field_map.h"
#include "struct/map_tile.h"
#include "struct/task.h"

class Room;
class Task;

void sprite_dir_anim(u32 bank, u32 index, s32 frame, u8 *outRecord, u8 *outFlip);

/* Draws the sprites of the room */
class RoomSpriteTask : public Task
{
public:
    RoomSpriteTask(u8 prio, const char *tag) : Task(prio, tag) {}

    virtual void run();
};

/* Watches the places of the room that start something */
class RoomTriggerTask : public Task
{
public:
    RoomTriggerTask(u8 prio, const char *tag) : Task(prio, tag) {}

    ~RoomTriggerTask() {}

    virtual void run();
};

extern u8 gPaletteGrayPink[];
extern u32 gTileBlock5x2Table[];
extern u8 gShadowShapeTiles[];

#endif /* GUARD_FIELD_ROOM_SPRITES_H */
