/* The conditions of the script watches (gScriptConditions). A watch belongs to an object (watch->obj) and
 * has two boxes; the first is an area of the map, or what the object reaches or sees. The bro is the one
 * box->entry names, or the active one. The `_z` versions look at the heights of the box, too. */

#include "global.h"
#include "struct/script.h"
#include "scene/zone_hits.h"
#include "text/text_window.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "globals.h"

/* No limit to the height */
#define ANY_HEIGHT 0x7FFF

/* Finds the map object a watch's box belongs to: entry box->entry of the room, or for a negative one the
 * hero that is active (the leader when useLeader is set). Leaves the function with 0 when none is. */
#define FIND_BOX_TARGET(target, room, watch, box)           \
    {                                                       \
        u8 active;                                          \
        s32 index;                                          \
                                                            \
        if (box->entry < 0)                                 \
        {                                                   \
            if (!watch->useLeader)                          \
            {                                               \
                if (room_find_able_bro(room, &active) == 0) \
                    return 0;                               \
            }                                               \
            else                                            \
            {                                               \
                u32 leader = room->leader;                  \
                                                            \
                active = leader;                            \
            }                                               \
            index = active;                                 \
        }                                                   \
        else                                                \
        {                                                   \
            index = box->entry;                             \
        }                                                   \
        target = room_entry(room, index);                   \
    }

/* The object is in the first box and sees the bro in the second one. */
u8 cond_obj_in_area_bro_in_view(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    if (obj_is_in_area(box->box, obj, ANY_HEIGHT, 0) == 0)
        return 0;
    box = &watch->boxes[1];
    FIND_BOX_TARGET(bro, room, watch, box);
    return obj_sees(box->box, obj, bro, ANY_HEIGHT, ANY_HEIGHT);
}

u8 cond_obj_in_area_bro_in_view_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    if (obj_is_in_area(box->box, obj, ANY_HEIGHT, 0) == 0)
        return 0;
    box = &watch->boxes[1];
    FIND_BOX_TARGET(bro, room, watch, box);
    return obj_sees(box->box, obj, bro, box->box[4], box->box[5]);
}

/* The bro is in the first box, and the object sees him in the second one. */
u8 cond_bro_in_area_and_view(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    u8 activeIdx;
    struct FieldObj *entry;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (room_find_able_bro(room, &activeIdx) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 leadIdx = room->leader;

            activeIdx = leadIdx;
        }
        entry = room_entry(room, activeIdx);
    }
    else
    {
        entry = room_entry(room, box->entry);
    }
    if (obj_is_in_area(box->box, entry, ANY_HEIGHT, 0) == 0)
    {
        return 0;
    }
    box++;
    return obj_sees(box->box, obj, entry, ANY_HEIGHT, ANY_HEIGHT);
}

u8 cond_bro_in_area_and_view_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    FIND_BOX_TARGET(bro, room, watch, box);
    if (obj_is_in_area(box->box, bro, ANY_HEIGHT, 0) == 0)
        return 0;
    box++;
    return obj_sees(box->box, obj, bro, box->box[4], box->box[5]);
}

/* He looks at the object, or past it by one of the 8 directions. */
u32 cond_bro_faces_obj(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;
    u16 angle;
    u32 octant;
    u32 dir;

    FIND_BOX_TARGET(bro, room, watch, box);
    angle = vector_angle(obj->posX - bro->posX, obj->posY - bro->posY);
    octant = angle >> 13;
    switch (octant)
    {
    case 0: /* facing 7, 0 or 1 */
        dir = bro->dir;
        if (dir < 2 || dir > 6)
            return 1;
        break;
    case 1: /* facing 0-2 */
        if (bro->dir <= 2)
            return 1;
        break;
    case 2: /* facing 1-3 */
        if (bro->dir != 0 && bro->dir <= 3)
            return 1;
        break;
    case 3: /* facing 2-4 */
        dir = bro->dir;
        if (dir >= 2 && dir <= 4)
            return 1;
        break;
    case 4: /* facing 3-5 */
        dir = bro->dir;
        if (dir >= 3 && dir <= 5)
            return 1;
        break;
    case 5: /* facing 4-6 */
        dir = bro->dir;
        if (dir >= 4 && dir <= 6)
            return 1;
        break;
    case 6: /* facing 5-7 */
        if (bro->dir >= 5)
            return 1;
        break;
    case 7: /* facing 6, 7 or 0 */
        if (bro->dir >= 6 || bro->dir == 0)
            return 1;
        break;
    }
    return 0;
}

/* Whether other is within reach of self: reach holds how far that is to the left, right, front and back. */
u32 obj_reaches(s16 *reach, struct FieldObj *self, struct FieldObj *other, s16 above, s16 below)
{
    if (self->posX / 0x100 - reach[0] <= other->posX / 0x100 &&
        self->posX / 0x100 + reach[1] >= other->posX / 0x100 &&
        self->posY / 0x100 - reach[3] <= other->posY / 0x100 &&
        self->posY / 0x100 + reach[2] >= other->posY / 0x100 &&
        (self->posZ + self->zOffset) / 0x100 - below <= (other->posZ + other->zOffset) / 0x100 &&
        (self->posZ + self->zOffset) / 0x100 + above >= (other->posZ + other->zOffset) / 0x100)
    {
        return 1;
    }
    return 0;
}

/* The same with the reach turned to where self looks: reach is for one that looks down. */
u32 obj_sees(s16 *reach, struct FieldObj *self, struct FieldObj *other, s16 above, s16 below)
{
    s16 left;
    s16 right;
    s16 back;
    s16 front;

    switch (gFrameAttrTable[(self->dirMode << 4) + self->dir + 8])
    {
    case 0:
        left = reach[0];
        right = reach[1];
        back = reach[2];
        front = reach[3];
        break;
    case 1:
        left = reach[3];
        right = reach[2];
        back = reach[0];
        front = reach[1];
        break;
    case 2:
        left = reach[1];
        right = reach[0];
        back = reach[3];
        front = reach[2];
        break;
    default:
        left = reach[2];
        right = reach[3];
        back = reach[1];
        front = reach[0];
        break;
    }
    if (self->posX / 0x100 - left <= other->posX / 0x100 &&
        self->posX / 0x100 + right >= other->posX / 0x100 &&
        self->posY / 0x100 - back <= other->posY / 0x100 &&
        self->posY / 0x100 + front >= other->posY / 0x100 &&
        (self->posZ + self->zOffset) / 0x100 - below <= (other->posZ + other->zOffset) / 0x100 &&
        (self->posZ + self->zOffset) / 0x100 + above >= (other->posZ + other->zOffset) / 0x100)
    {
        return 1;
    }
    return 0;
}

/* The bro who leads, or the other one when he can't meet enemies now; returns 0 when neither can. */
u8 room_find_able_bro(struct Room *room, u8 *chosen)
{
    u32 select;
    u32 sel;
    struct FieldObj *entry;
    struct FieldObj **slot;

    select = ROOM_BYTE(room, 0x208);
    sel = (select << 29) >> 31;
    entry = room_entry(room, sel);
    if ((entry->active & entry->u.bro.meetsEnemies & entry->solidToObjs) == 0)
    {
        slot = room->entries;
        if ((select & 4) == 0)
        {
            slot++;
        }
        entry = *slot;
        if ((entry->active & entry->u.bro.meetsEnemies) == 0)
        {
            return 0;
        }
        *chosen = ((select >> 2) ^ 1) & 1;
    }
    else
    {
        *chosen = sel;
    }
    return 1;
}

/* Whether the object is between the edges in area (left, right, front and back), in pixels. */
u8 obj_is_in_area(s16 *area, struct FieldObj *obj, s16 above, s16 below)
{
    s16 x = obj->posX / 0x100;
    s16 y = obj->posY / 0x100;
    s16 z = (obj->posZ + obj->zOffset) / 0x100;

    if (x < area[0])
        return 0;
    if (x > area[1])
        return 0;
    if (y < area[3])
        return 0;
    if (y > area[2])
        return 0;
    if (z < below)
        return 0;
    if (z > above)
        return 0;
    return 1;
}

u32 cond_obj_ready(struct Room *room, struct ScriptWatch *watch)
{
    if (watch->obj->ai.ready)
        return 1;
    return 0;
}

u32 cond_obj_ai_bits_unset(struct Room *room, struct ScriptWatch *watch)
{
    if (watch->obj->ai.bit2 & watch->obj->ai.bit3)
        return 0;
    return 1;
}

u8 cond_bro_in_view_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    FIND_BOX_TARGET(bro, room, watch, box);
    return obj_sees(box->box, obj, bro, box->box[4], box->box[5]);
}

u8 cond_bro_in_view(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    FIND_BOX_TARGET(bro, room, watch, box);
    return obj_sees(box->box, obj, bro, ANY_HEIGHT, ANY_HEIGHT);
}

u8 cond_bro_near_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    FIND_BOX_TARGET(bro, room, watch, box);
    return obj_reaches(box->box, obj, bro, box->box[4], box->box[5]);
}

u8 cond_bro_near(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    FIND_BOX_TARGET(bro, room, watch, box);
    return obj_reaches(box->box, obj, bro, ANY_HEIGHT, ANY_HEIGHT);
}

u8 cond_bro_in_area_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *bro;

    FIND_BOX_TARGET(bro, room, watch, box);
    return obj_is_in_area(box->box, bro, box->box[4], box->box[5]);
}

u8 cond_bro_in_area(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj;

    FIND_BOX_TARGET(obj, room, watch, box);
    return obj_is_in_area(box->box, obj, ANY_HEIGHT, 0);
}

u8 cond_obj_in_area_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];

    return obj_is_in_area(box->box, watch->obj, box->box[4], box->box[5]);
}

u8 cond_obj_in_area(struct Room *room, struct ScriptWatch *watch)
{
    struct FieldObj *obj = watch->obj;

    return obj_is_in_area(watch->boxes[0].box, obj, ANY_HEIGHT, 0);
}

/* A bro has touched the object. */
u32 cond_obj_touched(struct Room *room, struct ScriptWatch *watch)
{
    struct FieldObj *obj = watch->obj;
    struct WatchBox *box = watch->boxes;
    s32 index;

    if (box->entry >= 0)
        index = (u8)box->entry;
    else
        index = room->leader;
    if (obj->touchedIndex == index)
        return 1;
    return 0;
}
