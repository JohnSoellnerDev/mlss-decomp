/* Placing the bros after a change of room, the camera, and the scrolls that scripts start. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bros_walk.h"
#include "field/field_map.h"
#include "field/obj_state.h"
#include "field/room_camera.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "script/field_script.h"
#include "struct/bro_action.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/room.h"
#include "struct/vtable.h"
#include "system/ram_routines.h"

/* Puts the bros where they come into the room. With no height given they stand on the floor there. A bro who
 * was left behind in this room is where he was; in another room he is not shown. */
void room_place_bros(struct Room *room)
{
    struct FieldObj *back = room->back;
    struct FieldObj *front = room->front;
    s32 x;
    s32 y;

    x = room->enterX;
    front->posX = x;
    y = room->enterY;
    front->posY = y;
    front->zOffset = room->enterZOffset;
    if (room->enterZ >= 0)
    {
        front->posZ = room->enterZ;
    }
    else
    {
        s32 lowerZ;
        s32 middleZ;
        s32 upperZ;
        s32 height;
        struct MapTile *tile;

        front->map = room->map;
        tile = TILE_QUERY_CONST(room->map, x, y, &lowerZ, &middleZ, &upperZ, true, true);
        if (room->enterZ == ENTER_ON_UPPER_FLOOR)
        {
            height = upperZ;
            front->onUpperFloor = 1;
        }
        else
        {
            height = lowerZ;
            front->onUpperFloor = 0;
        }
        front->posZ = height;
        front->tile = tile;
    }
    front->prev.posX = front->posX;
    front->prev.posY = front->posY;
    front->prev.posZ = front->posZ;
    front->prev.zOffset = front->zOffset;
    FIELD_OBJ_SET(front, dir, room->enterDir);
    front->heading = room->enterDir << 5;
    OBJ_CALL(front, refreshMotion, 1);
    if (back != NULL)
    {
        back->zOffset = front->zOffset;
        if (room->together || room->switching)
        {
            FIELD_OBJ_SET(back, dir, front->dir);
            room->together = 0;
            bros_join(room, 1);
            OBJ_CALL(back, refreshMotion, 1);
            room->leftBro = NO_BRO_LEFT;
        }
        else if (!room->switching && room->leftBro != NO_BRO_LEFT)
        {
            if (room->leftBroRoom == room->room)
            {
                obj_place(back, room->leftBroX, room->leftBroY, room->leftBroZ + room->leftBroZOffset, 1, 0);
                back->dir = room->leftBroDir;
                room->leftBro = NO_BRO_LEFT;
            }
            else
            {
                obj_set_visible(back, 0);
                obj_set_active(back, 0);
            }
        }
    }
    if (room->pairMove == PAIR_MOVE_SURF && room->turnAngle != 0)
    {
        u8 dir = room->exitDir;

        back->dir = dir;
        front->dir = dir;
        back->heading = room->exitHeading;
        front->heading = room->exitHeading;
    }
}

/* Moves the camera onto object `idx`, if it is outside of the part of the screen that it may move in.
 * `snap`: the whole map is drawn again, which is also done for more than 32 pixels. */
void camera_jump_to_entry(struct Room *room, s32 idx, u32 snap)
{
    struct FieldObj *ent;
    s32 oldX;
    s32 oldY;
    s32 newX;
    s32 camY;
    s16 relX;
    s16 relY;
    s16 dx;
    s16 dy;
    s32 floorZ;

    if (idx >= 0)
    {
        oldX = room->scrollX;
        oldY = room->scrollY;
        ent = room->entries[idx];
        relX = (ent->posX / 0x100) - oldX;
        relY = (((ent->posY - ent->posZ) - ent->zOffset) / 0x100) - oldY;
        if (relX < room->followLeft || relX > room->followRight)
            room->scrollX = relX + oldX - SCREEN_WIDTH / 2;
        if (relY < room->followTop || relY > room->followBottom)
        {
            camY = room->scrollY;
            room->scrollY = relY + camY - 96;
        }
        camera_update(room, -1);
        if (snap)
            field_map_jump_to(room->map, room->scrollX, room->scrollY);
        else
        {
            newX = room->scrollX;
            if ((s16)oldX != (s16)room->scrollX || (s16)oldY != (s16)room->scrollY)
            {
                s32 d = ((s16)oldX) - newX;
                s32 newY;
                s32 e;

                dx = d;
                newY = room->scrollY;
                e = ((s16)oldY) - newY;
                dy = e;
                if (dx >= 32 || dx <= -32 || dy >= 32 || dy <= -32)
                    field_map_jump_to(room->map, room->scrollX, room->scrollY);
                else
                    field_map_aim_camera(room->map, room->scrollX, room->scrollY);
            }
        }
        room->focusX = relX;
        floorZ = ent->jumpFrame >= 0 ? ent->jumpStartZ : ent->posZ;
        if (ent->zOffset < 0)
            floorZ += ent->zOffset;
        room->focusFloorY = (ent->posY - floorZ) / 0x100;
        room->focusY = room->focusFloorY - (ent->posZ + ent->zOffset - floorZ) / 0x100;
    }
    room->camX = room->scrollX + room->shakeX;
    room->camY = room->scrollY + room->shakeY;
}

/* Moves the camera with object `focus_idx` when it leaves the middle part of the screen (Room.followLeft and
 * so on), and keeps the camera on the map. A jump moves it up only near the upper edge. */
void camera_update(struct Room *room, s32 focus_idx)
{
    struct FieldObj *focus;
    s16 prev_cell_x;
    s32 prev_y;
    s16 rel_x;
    u16 rel_right;
    u8 dead_left;
    u8 dead_right;
    s32 top_y;
    s32 base_y;
    s32 low_y;
    s16 rel_y;
    s16 dead_top;
    s16 dead_bottom;
    s32 scrolled_y;

    if (focus_idx >= 0)
    {
        focus = room->entries[focus_idx];
        prev_cell_x = room->focusX;
        room->focusX = focus->posX / 256;
        rel_x = room->focusX - room->scrollX - focus->spriteWidth / 2;
        rel_right = focus->spriteWidth;
        rel_right += rel_x;
        dead_left = !room->cameraCentered ? room->followLeft : SCREEN_WIDTH / 2;
        dead_right = !room->cameraCentered ? room->followRight : SCREEN_WIDTH / 2;
        if (rel_x < dead_left)
        {
            if (room->focusX < prev_cell_x)
                room->scrollX -= prev_cell_x - room->focusX;
        }
        else if ((s16)rel_right > dead_right)
        {
            if (room->focusX > prev_cell_x)
                room->scrollX += room->focusX - prev_cell_x;
        }

        prev_y = room->focusY;
        top_y = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->posZ + focus->zOffset;
        base_y = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->prev.posZ + focus->prev.zOffset;
        low_y = (focus->prev.posY - base_y) / 256;
        room->focusFloorY = (focus->posY - top_y) / 256;
        room->focusY = room->focusFloorY - (focus->posZ + focus->zOffset - top_y) / 256;
        rel_y = room->focusY - room->scrollY;
        if (focus->jumpFrame >= 0)
        {
            dead_top = room->jumpFollowTop;
            dead_bottom = room->jumpFollowBottom;
            rel_y -= focus->spriteHeight;
        }
        else
        {
            dead_top = !room->cameraCentered ? room->followTop : 100;
            dead_bottom = !room->cameraCentered ? room->followBottom : 100;
        }
        scrolled_y = 0;
        if (rel_y < dead_top && room->focusY < prev_y)
        {
            room->scrollY -= prev_y - room->focusY;
            scrolled_y = 1;
        }
        if (!scrolled_y)
        {
            if (focus->posY > focus->prev.posY)
            {
                rel_y = room->focusY - room->scrollY;
                if (rel_y > dead_bottom)
                {
                    if (focus->zOffset > 0)
                        room->scrollY += room->focusY - prev_y;
                    else
                        room->scrollY += room->focusFloorY - low_y;
                }
                else if (focus->jumpFrame >= 0 && focus->posZ == focus->jumpStartZ)
                {
                    if ((s16)(room->focusFloorY - room->scrollY) > dead_bottom)
                        room->scrollY += room->focusFloorY - low_y;
                }
            }
            else if (focus->posZ + focus->zOffset < focus->prev.posZ + focus->prev.zOffset)
            {
                rel_y = room->focusY - room->scrollY;
                if (rel_y > dead_bottom)
                    room->scrollY += room->focusY - prev_y;
            }
        }
    }
    if ((s16)room->scrollX < 0)
        room->scrollX = 0;
    else if ((s16)room->scrollX > room->mapWidth - SCREEN_WIDTH)
        room->scrollX = room->mapWidth - SCREEN_WIDTH;
    if ((s16)room->scrollY < 0)
        room->scrollY = 0;
    else if ((s16)room->scrollY > room->mapHeight - SCREEN_HEIGHT)
        room->scrollY = room->mapHeight - SCREEN_HEIGHT;
}

/* Runs the script of `other`, which the bro touched: the script's object is the bro's contact entry, it
 * gets the side of the contact as a facing (and whether it was above or below), and what the bro is doing. */
void room_start_obj_script(struct Room *room, struct FieldObj *bro, struct FieldObj *other)
{
    u8 facing = 0;
    u8 altFacing = 0;
    u32 sides = bro->u.bro.sides;

    switch (sides)
    {
    case OBJ_SIDE_UP:
        facing = DIR8_DOWN;
        break;
    case OBJ_SIDE_RIGHT:
        facing = DIR8_LEFT;
        break;
    case OBJ_SIDE_DOWN:
        break;
    case OBJ_SIDE_LEFT:
        facing = DIR8_RIGHT;
        break;
    }

    switch (bro->u.bro.contact)
    {
    case OBJ_ABOVE:
        altFacing = 2;
        break;
    case OBJ_BELOW:
        altFacing = 1;
        break;
    }

    if (bro->u.bro.contactTool == TOOL_SPIT)
    {
        bro->u.bro.doing = DOING_SPIT;
    }
    else
    {
        switch ((s8)(bro->u.bro.doing - DOING_HAMMER))
        {
        case DOING_HAMMER - DOING_HAMMER:
        case DOING_FIREBRAND - DOING_HAMMER:
        case DOING_THUNDERHAND - DOING_HAMMER:
            if (bro->u.bro.contactTool == -1)
                bro->u.bro.doing = DOING_NOTHING;
            break;
        case DOING_MINI_HAMMER - DOING_HAMMER:
        case DOING_MINI_FIREBRAND - DOING_HAMMER:
            if (bro->u.bro.contactTool == -1)
                bro->u.bro.doing = DOING_MINI;
            break;
        }
    }

    field_script_start_object_event(room->script, bro->u.bro.contactIndex, other->defWord1.word, facing,
                                    altFacing, bro->u.bro.doing != DOING_BURIED, bro->u.bro.doing);
}

/* Starts to move the camera to a place on the map, or by a distance. `speed`: in 1/256 pixels per frame for
 * mode 1, else the number of frames. */
void room_start_scroll(struct Room *room, u32 mode, u32 relative, s32 targetX, s32 targetY, s16 speed)
{
    if (relative == 1)
    {
        targetX += (s16)room->scrollX;
        targetY += (s16)room->scrollY;
    }
    if (targetX < 0)
        targetX = 0;
    else if (targetX > room->mapWidth - SCREEN_WIDTH)
        targetX = room->mapWidth - SCREEN_WIDTH;
    if (targetY < 0)
        targetY = 0;
    else if (targetY > room->mapHeight - SCREEN_HEIGHT)
        targetY = room->mapHeight - SCREEN_HEIGHT;
    room->scrollFromX = room->scrollX;
    room->scrollFromY = room->scrollY;
    room->scrollToX = targetX;
    room->scrollToY = targetY;
    if (mode == 1)
    {
        s32 dx = (s16)room->scrollToX - (s16)room->scrollFromX;
        s32 dy = (s16)room->scrollToY - (s16)room->scrollFromY;
        s32 dist = SQRT(dx * dx + dy * dy);
        s32 frames = (dist << 8) / speed;
        u16 *duration = &room->scrollDuration;

        *duration = frames + 1;
    }
    else
    {
        room->scrollDuration = speed;
    }
    room->scrollTime = 0;
    room->scrollAngle =
        arc_tan2(room->scrollFromY - room->scrollToY, room->scrollToX - room->scrollFromX) >> 8;
    room->cameraAxes = mode;
}

/* Moves the camera one step to where room_start_scroll sent it. */
void room_step_scroll(struct Room *room)
{
    u32 arrived;

    if (room->cameraAxes)
    {
        room->scrollTime++;
        room->scrollX = room->scrollFromX + ((s16)room->scrollToX - (s16)room->scrollFromX) *
                                                room->scrollTime / room->scrollDuration;
        room->scrollY = room->scrollFromY + ((s16)room->scrollToY - (s16)room->scrollFromY) *
                                                room->scrollTime / room->scrollDuration;
        arrived = 0;
        if (((s16)room->scrollToX >= (s16)room->scrollFromX && (s16)room->scrollToX <= (s16)room->scrollX) ||
            ((s16)room->scrollToX <= (s16)room->scrollFromX && (s16)room->scrollToX >= (s16)room->scrollX))
        {
            room->scrollX = room->scrollToX;
            arrived = 1;
        }
        if (((s16)room->scrollToY >= (s16)room->scrollFromY && (s16)room->scrollToY <= (s16)room->scrollY) ||
            ((s16)room->scrollToY <= (s16)room->scrollFromY && (s16)room->scrollToY >= (s16)room->scrollY))
        {
            room->scrollY = room->scrollToY;
            arrived |= 2;
        }
        if (arrived == 3)
            room_stop_scroll(room);
    }
}
