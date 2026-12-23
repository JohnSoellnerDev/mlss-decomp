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
void room_place_bros(struct Room *obj)
{
    struct FieldObj *back = obj->back;
    struct FieldObj *front = obj->front;
    s32 x;
    s32 y;

    x = obj->enterX;
    front->posX = x;
    y = obj->enterY;
    front->posY = y;
    front->zOffset = obj->enterZOffset;
    if (obj->enterZ >= 0)
    {
        front->posZ = obj->enterZ;
    }
    else
    {
        s32 lowerZ;
        s32 middleZ;
        s32 upperZ;
        s32 height;
        struct MapTile *tile;

        front->map = obj->map;
        tile = TILE_QUERY_CONST(obj->map, x, y, &lowerZ, &middleZ, &upperZ, (u8)1, (u8)1);
        if (obj->enterZ == ENTER_ON_UPPER_FLOOR)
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
    FIELD_OBJ_SET(front, dir, obj->enterDir);
    front->heading = obj->enterDir << 5;
    OBJ_CALL(front, refreshMotion, 1);
    if (back != NULL)
    {
        back->zOffset = front->zOffset;
        if (obj->together || obj->switching)
        {
            FIELD_OBJ_SET(back, dir, front->dir);
            obj->together = 0;
            bros_join(obj, 1);
            OBJ_CALL(back, refreshMotion, 1);
            obj->leftBro = NO_BRO_LEFT;
        }
        else if (!obj->switching && obj->leftBro != NO_BRO_LEFT)
        {
            if (obj->leftBroRoom == obj->room)
            {
                obj_place(back, obj->leftBroX, obj->leftBroY, obj->leftBroZ + obj->leftBroZOffset, 1, 0);
                back->dir = obj->leftBroDir;
                obj->leftBro = NO_BRO_LEFT;
            }
            else
            {
                obj_set_visible(back, 0);
                obj_set_active(back, 0);
            }
        }
    }
    if (obj->pairMove == PAIR_MOVE_SURF && obj->turnAngle != 0)
    {
        u8 dir = obj->exitDir;

        back->dir = dir;
        front->dir = dir;
        back->heading = obj->exitHeading;
        front->heading = obj->exitHeading;
    }
}

/* Moves the camera onto object `idx`, if it is outside of the part of the screen that it may move in.
 * `snap`: the whole map is drawn again, which is also done for more than 32 pixels. */
void camera_jump_to_entry(struct Room *obj, s32 idx, u32 snap)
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
        oldX = obj->scrollX;
        oldY = obj->scrollY;
        ent = obj->entries[idx];
        relX = (ent->posX / 0x100) - oldX;
        relY = (((ent->posY - ent->posZ) - ent->zOffset) / 0x100) - oldY;
        if (relX < obj->followLeft || relX > obj->followRight)
            obj->scrollX = relX + oldX - SCREEN_WIDTH / 2;
        if (relY < obj->followTop || relY > obj->followBottom)
        {
            camY = obj->scrollY;
            obj->scrollY = relY + camY - 96;
        }
        camera_update(obj, -1);
        if (snap)
            field_map_jump_to(obj->map, obj->scrollX, obj->scrollY);
        else
        {
            newX = obj->scrollX;
            if ((s16)oldX != (s16)obj->scrollX || (s16)oldY != (s16)obj->scrollY)
            {
                s32 d = ((s16)oldX) - newX;
                s32 newY;
                s32 e;

                dx = d;
                newY = obj->scrollY;
                e = ((s16)oldY) - newY;
                dy = e;
                if (dx >= 32 || dx <= -32 || dy >= 32 || dy <= -32)
                    field_map_jump_to(obj->map, obj->scrollX, obj->scrollY);
                else
                    field_map_aim_camera(obj->map, obj->scrollX, obj->scrollY);
            }
        }
        obj->focusX = relX;
        floorZ = ent->jumpFrame >= 0 ? ent->jumpStartZ : ent->posZ;
        if (ent->zOffset < 0)
            floorZ += ent->zOffset;
        obj->focusFloorY = (ent->posY - floorZ) / 0x100;
        obj->focusY = obj->focusFloorY - (ent->posZ + ent->zOffset - floorZ) / 0x100;
    }
    obj->camX = obj->scrollX + obj->shakeX;
    obj->camY = obj->scrollY + obj->shakeY;
}

/* Moves the camera with object `focus_idx` when it leaves the middle part of the screen (Room.followLeft and
 * so on), and keeps the camera on the map. A jump moves it up only near the upper edge. */
void camera_update(struct Room *obj, s32 focus_idx)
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
        focus = obj->entries[focus_idx];
        prev_cell_x = obj->focusX;
        obj->focusX = focus->posX / 256;
        rel_x = obj->focusX - obj->scrollX - focus->spriteWidth / 2;
        rel_right = focus->spriteWidth;
        rel_right += rel_x;
        dead_left = !obj->cameraCentered ? obj->followLeft : SCREEN_WIDTH / 2;
        dead_right = !obj->cameraCentered ? obj->followRight : SCREEN_WIDTH / 2;
        if (rel_x < dead_left)
        {
            if (obj->focusX < prev_cell_x)
                obj->scrollX -= prev_cell_x - obj->focusX;
        }
        else if ((s16)rel_right > dead_right)
        {
            if (obj->focusX > prev_cell_x)
                obj->scrollX += obj->focusX - prev_cell_x;
        }

        prev_y = obj->focusY;
        top_y = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->posZ + focus->zOffset;
        base_y = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->prev.posZ + focus->prev.zOffset;
        low_y = (focus->prev.posY - base_y) / 256;
        obj->focusFloorY = (focus->posY - top_y) / 256;
        obj->focusY = obj->focusFloorY - (focus->posZ + focus->zOffset - top_y) / 256;
        rel_y = obj->focusY - obj->scrollY;
        if (focus->jumpFrame >= 0)
        {
            dead_top = obj->jumpFollowTop;
            dead_bottom = obj->jumpFollowBottom;
            rel_y -= focus->spriteHeight;
        }
        else
        {
            dead_top = !obj->cameraCentered ? obj->followTop : 100;
            dead_bottom = !obj->cameraCentered ? obj->followBottom : 100;
        }
        scrolled_y = 0;
        if (rel_y < dead_top && obj->focusY < prev_y)
        {
            obj->scrollY -= prev_y - obj->focusY;
            scrolled_y = 1;
        }
        if (!scrolled_y)
        {
            if (focus->posY > focus->prev.posY)
            {
                rel_y = obj->focusY - obj->scrollY;
                if (rel_y > dead_bottom)
                {
                    if (focus->zOffset > 0)
                        obj->scrollY += obj->focusY - prev_y;
                    else
                        obj->scrollY += obj->focusFloorY - low_y;
                }
                else if (focus->jumpFrame >= 0 && focus->posZ == focus->jumpStartZ)
                {
                    if ((s16)(obj->focusFloorY - obj->scrollY) > dead_bottom)
                        obj->scrollY += obj->focusFloorY - low_y;
                }
            }
            else if (focus->posZ + focus->zOffset < focus->prev.posZ + focus->prev.zOffset)
            {
                rel_y = obj->focusY - obj->scrollY;
                if (rel_y > dead_bottom)
                    obj->scrollY += obj->focusY - prev_y;
            }
        }
    }
    if ((s16)obj->scrollX < 0)
        obj->scrollX = 0;
    else if ((s16)obj->scrollX > obj->mapWidth - SCREEN_WIDTH)
        obj->scrollX = obj->mapWidth - SCREEN_WIDTH;
    if ((s16)obj->scrollY < 0)
        obj->scrollY = 0;
    else if ((s16)obj->scrollY > obj->mapHeight - SCREEN_HEIGHT)
        obj->scrollY = obj->mapHeight - SCREEN_HEIGHT;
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
void room_start_scroll(struct Room *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, s32 speed)
{
    s16 spd = speed;

    if (relative == 1)
    {
        targetX += (s16)obj->scrollX;
        targetY += (s16)obj->scrollY;
    }
    if (targetX < 0)
        targetX = 0;
    else if (targetX > obj->mapWidth - SCREEN_WIDTH)
        targetX = obj->mapWidth - SCREEN_WIDTH;
    if (targetY < 0)
        targetY = 0;
    else if (targetY > obj->mapHeight - SCREEN_HEIGHT)
        targetY = obj->mapHeight - SCREEN_HEIGHT;
    obj->scrollFromX = obj->scrollX;
    obj->scrollFromY = obj->scrollY;
    obj->scrollToX = targetX;
    obj->scrollToY = targetY;
    if (mode == 1)
    {
        s32 dx = (s16)obj->scrollToX - (s16)obj->scrollFromX;
        s32 dy = (s16)obj->scrollToY - (s16)obj->scrollFromY;
        s32 dist = SQRT(dx * dx + dy * dy);
        s32 frames = (dist << 8) / spd;
        u16 *duration = &obj->scrollDuration;

        *duration = frames + 1;
    }
    else
    {
        obj->scrollDuration = spd;
    }
    obj->scrollTime = 0;
    obj->scrollAngle = arc_tan2(obj->scrollFromY - obj->scrollToY, obj->scrollToX - obj->scrollFromX) >> 8;
    obj->cameraAxes = mode;
}

/* Moves the camera one step to where room_start_scroll sent it. */
void room_step_scroll(struct Room *obj)
{
    u32 arrived;

    if (obj->cameraAxes)
    {
        obj->scrollTime++;
        obj->scrollX = obj->scrollFromX +
                       ((s16)obj->scrollToX - (s16)obj->scrollFromX) * obj->scrollTime / obj->scrollDuration;
        obj->scrollY = obj->scrollFromY +
                       ((s16)obj->scrollToY - (s16)obj->scrollFromY) * obj->scrollTime / obj->scrollDuration;
        arrived = 0;
        if (((s16)obj->scrollToX >= (s16)obj->scrollFromX && (s16)obj->scrollToX <= (s16)obj->scrollX) ||
            ((s16)obj->scrollToX <= (s16)obj->scrollFromX && (s16)obj->scrollToX >= (s16)obj->scrollX))
        {
            obj->scrollX = obj->scrollToX;
            arrived = 1;
        }
        if (((s16)obj->scrollToY >= (s16)obj->scrollFromY && (s16)obj->scrollToY <= (s16)obj->scrollY) ||
            ((s16)obj->scrollToY <= (s16)obj->scrollFromY && (s16)obj->scrollToY >= (s16)obj->scrollY))
        {
            obj->scrollY = obj->scrollToY;
            arrived |= 2;
        }
        if (arrived == 3)
            room_stop_scroll(obj);
    }
}
