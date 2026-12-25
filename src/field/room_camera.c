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
    struct FieldObj *target;
    s32 prevX;
    s32 prevY;
    u16 newX;
    s16 relX;
    s16 relY;
    s16 dx;
    s16 dy;
    s32 floorZ;

    if (idx >= 0)
    {
        prevX = (u16)room->scrollX;
        prevY = (u16)room->scrollY;
        target = room->entries[idx];
        relX = TO_PIXELS(target->posX) - prevX;
        relY = TO_PIXELS(target->posY - target->posZ - target->zOffset) - prevY;

        if (relX < room->followLeft || relX > room->followRight)
            room->scrollX = relX + prevX - SCREEN_WIDTH / 2;

        if (relY < room->followTop || relY > room->followBottom)
        {
            room->scrollY = relY + room->scrollY - 96;
        }

        camera_update(room, -1);

        if (snap)
        {
            field_map_jump_to(room->map, room->scrollX, room->scrollY);
        }
        else
        {
            newX = room->scrollX;

            if ((s16)prevX != room->scrollX || (s16)prevY != room->scrollY)
            {
                /* in words first: straight into dx and dy the registers differ */
                s32 movedX = (s16)prevX - newX;
                u16 newY;
                s32 movedY;

                dx = movedX;
                newY = room->scrollY;
                movedY = (s16)prevY - newY;

                dy = movedY;
                if (dx >= 32 || dx <= -32 || dy >= 32 || dy <= -32)
                    field_map_jump_to(room->map, room->scrollX, room->scrollY);
                else
                    field_map_aim_camera(room->map, room->scrollX, room->scrollY);
            }
        }

        room->focusX = relX;
        floorZ = target->jumpFrame >= 0 ? target->jumpStartZ : target->posZ;
        if (target->zOffset < 0)
            floorZ += target->zOffset;
        room->focusFloorY = TO_PIXELS(target->posY - floorZ);
        room->focusY = room->focusFloorY - TO_PIXELS(target->posZ + target->zOffset - floorZ);
    }

    room->camX = room->scrollX + room->shakeX;
    room->camY = room->scrollY + room->shakeY;
}

/* Moves the camera with object `focusIndex` when it leaves the middle part of the screen (Room.followLeft and
 * so on), and keeps the camera on the map. A jump moves it up only near the upper edge. */
void camera_update(struct Room *room, s32 focusIndex)
{
    struct FieldObj *focus;
    s16 prevFocusX;
    s32 prevFocusY;
    s16 relX;
    u16 relRight;
    u8 deadLeft;
    u8 deadRight;
    s32 floorZ;
    s32 prevFloorZ;
    s32 prevFloorY;
    s16 relY;
    s16 deadTop;
    s16 deadBottom;
    s32 scrolledUp;

    if (focusIndex >= 0)
    {
        focus = room->entries[focusIndex];
        prevFocusX = room->focusX;
        room->focusX = TO_PIXELS(focus->posX);
        relX = room->focusX - room->scrollX - focus->spriteWidth / 2;
        relRight = focus->spriteWidth;
        relRight += relX;
        deadLeft = !room->cameraCentered ? room->followLeft : SCREEN_WIDTH / 2;
        deadRight = !room->cameraCentered ? room->followRight : SCREEN_WIDTH / 2;

        if (relX < deadLeft)
        {
            if (room->focusX < prevFocusX)
                room->scrollX -= prevFocusX - room->focusX;
        }
        else if ((s16)relRight > deadRight)
        {
            if (room->focusX > prevFocusX)
                room->scrollX += room->focusX - prevFocusX;
        }

        prevFocusY = room->focusY;
        floorZ = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->posZ + focus->zOffset;
        prevFloorZ = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->prev.posZ + focus->prev.zOffset;
        prevFloorY = TO_PIXELS(focus->prev.posY - prevFloorZ);
        room->focusFloorY = TO_PIXELS(focus->posY - floorZ);
        room->focusY = room->focusFloorY - TO_PIXELS(focus->posZ + focus->zOffset - floorZ);
        relY = room->focusY - room->scrollY;

        if (focus->jumpFrame >= 0)
        {
            deadTop = room->jumpFollowTop;
            deadBottom = room->jumpFollowBottom;
            relY -= focus->spriteHeight;
        }
        else
        {
            deadTop = !room->cameraCentered ? room->followTop : 100;
            deadBottom = !room->cameraCentered ? room->followBottom : 100;
        }

        scrolledUp = false;

        if (relY < deadTop && room->focusY < prevFocusY)
        {
            room->scrollY -= prevFocusY - room->focusY;
            scrolledUp = true;
        }

        if (!scrolledUp)
        {
            if (focus->posY > focus->prev.posY)
            {
                relY = room->focusY - room->scrollY;
                if (relY > deadBottom)
                {
                    if (focus->zOffset > 0)
                        room->scrollY += room->focusY - prevFocusY;
                    else
                        room->scrollY += room->focusFloorY - prevFloorY;
                }
                else if (focus->jumpFrame >= 0 && focus->posZ == focus->jumpStartZ)
                {
                    if ((s16)(room->focusFloorY - room->scrollY) > deadBottom)
                        room->scrollY += room->focusFloorY - prevFloorY;
                }
            }
            else if (focus->posZ + focus->zOffset < focus->prev.posZ + focus->prev.zOffset)
            {
                relY = room->focusY - room->scrollY;
                if (relY > deadBottom)
                    room->scrollY += room->focusY - prevFocusY;
            }
        }
    }

    if (room->scrollX < 0)
        room->scrollX = 0;
    else if (room->scrollX > room->mapWidth - SCREEN_WIDTH)
        room->scrollX = room->mapWidth - SCREEN_WIDTH;

    if (room->scrollY < 0)
        room->scrollY = 0;
    else if (room->scrollY > room->mapHeight - SCREEN_HEIGHT)
        room->scrollY = room->mapHeight - SCREEN_HEIGHT;
}

/* Runs the script of `other`, which the bro touched. The script learns from which side the bro touched the
 * object, and what the bro is doing. */
void room_start_obj_script(struct Room *room, struct FieldObj *bro, struct FieldObj *other)
{
    u8 dir = DIR8_UP;
    u8 contact = 0;
    u32 sides = bro->u.bro.sides;

    switch (sides)
    {
    case OBJ_SIDE_UP:
        dir = DIR8_DOWN;
        break;
    case OBJ_SIDE_RIGHT:
        dir = DIR8_LEFT;
        break;
    case OBJ_SIDE_DOWN:
        break;
    case OBJ_SIDE_LEFT:
        dir = DIR8_RIGHT;
        break;
    }

    switch (bro->u.bro.contact)
    {
    case OBJ_ABOVE:
        contact = OBJ_BELOW; /* seen from the object */
        break;
    case OBJ_BELOW:
        contact = OBJ_ABOVE;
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
            if (bro->u.bro.contactTool == TOOL_NONE)
                bro->u.bro.doing = DOING_NOTHING;
            break;
        case DOING_MINI_HAMMER - DOING_HAMMER:
        case DOING_MINI_FIREBRAND - DOING_HAMMER:
            if (bro->u.bro.contactTool == TOOL_NONE)
                bro->u.bro.doing = DOING_MINI;
            break;
        }
    }

    field_script_start_object_event(room->script, bro->u.bro.contactIndex, other->defWord1.word, dir, contact,
                                    bro->u.bro.doing != DOING_BURIED, bro->u.bro.doing);
}

/* Starts to move the camera to a place on the map, or by a distance. `speed`: in 1/256 pixels per frame, or
 * the number of frames for SCROLL_BY_FRAMES. */
void room_start_scroll(struct Room *room, u32 mode, u32 relative, s32 targetX, s32 targetY, s16 speed)
{
    if (relative == 1)
    {
        targetX += room->scrollX;
        targetY += room->scrollY;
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

    if (mode == SCROLL_BY_SPEED)
    {
        s32 dx = room->scrollToX - room->scrollFromX;
        s32 dy = room->scrollToY - room->scrollFromY;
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
    room->scrollMode = mode;
}

/* Moves the camera one step to where room_start_scroll sent it. */
void room_step_scroll(struct Room *room)
{
    u32 arrived;

    if (room->scrollMode)
    {
        room->scrollTime++;
        room->scrollX = room->scrollFromX +
                        (room->scrollToX - room->scrollFromX) * room->scrollTime / room->scrollDuration;
        room->scrollY = room->scrollFromY +
                        (room->scrollToY - room->scrollFromY) * room->scrollTime / room->scrollDuration;
        arrived = 0;

        if ((room->scrollToX >= room->scrollFromX && room->scrollToX <= room->scrollX) ||
            (room->scrollToX <= room->scrollFromX && room->scrollToX >= room->scrollX))
        {
            room->scrollX = room->scrollToX;
            arrived = 1;
        }

        if ((room->scrollToY >= room->scrollFromY && room->scrollToY <= room->scrollY) ||
            (room->scrollToY <= room->scrollFromY && room->scrollToY >= room->scrollY))
        {
            room->scrollY = room->scrollToY;
            arrived |= 2;
        }

        if (arrived == 3)
            room_stop_scroll(room);
    }
}
