/* The conditions that scripts ask for and enemies attack by: a bro near an object, in its view or in its
 * area. */

#include "global.h"
#include "script/conditions.h"
#include "script/script_vars.h"
#include "struct/box.h"
#include "struct/dir.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/script.h"

/* No limit to the height */
#define ANY_HEIGHT 0x7FFF

/* Finds the map object a watch's box belongs to: entry box->entry of the room, or for a negative one the
 * hero that is active (the leader when useLeader is set). Leaves the function with 0 when none is. */
#define FIND_BOX_TARGET(target, room, watch, box)       \
    {                                                   \
        u8 active;                                      \
        s32 index;                                      \
                                                        \
        if (box->entry < 0)                             \
        {                                               \
            if (!watch->useLeader)                      \
            {                                           \
                if (!room_find_able_bro(room, &active)) \
                    return 0;                           \
            }                                           \
            else                                        \
            {                                           \
                u32 leader = room->leader;              \
                                                        \
                active = leader;                        \
            }                                           \
                                                        \
            index = active;                             \
        }                                               \
        else                                            \
        {                                               \
            index = box->entry;                         \
        }                                               \
                                                        \
        target = room_entry(room, index);               \
    }

/* The object is in the first box and sees the bro in the second one. */
u8 cond_obj_in_area_bro_in_view(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    if (!obj_is_in_area(box->box, obj, ANY_HEIGHT, 0))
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

    if (!obj_is_in_area(box->box, obj, ANY_HEIGHT, 0))
        return 0;

    box = &watch->boxes[1];
    FIND_BOX_TARGET(bro, room, watch, box);
    return obj_sees(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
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
            if (!room_find_able_bro(room, &activeIdx))
                return 0;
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

    if (!obj_is_in_area(box->box, entry, ANY_HEIGHT, 0))
        return 0;

    box++;
    return obj_sees(box->box, obj, entry, ANY_HEIGHT, ANY_HEIGHT);
}

u8 cond_bro_in_area_and_view_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    FIND_BOX_TARGET(bro, room, watch, box);
    if (!obj_is_in_area(box->box, bro, ANY_HEIGHT, 0))
        return 0;

    box++;
    return obj_sees(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

/* He looks at the object, or past it by one of the 8 directions. */
bool cond_bro_faces_obj(struct Room *room, struct ScriptWatch *watch)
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
    case DIR8_UP:
        dir = bro->dir;
        if (dir < DIR8_RIGHT || dir > DIR8_LEFT)
            return true;
        break;

    case DIR8_UP_RIGHT:
        if (bro->dir <= DIR8_RIGHT)
            return true;
        break;

    case DIR8_RIGHT:
        if (bro->dir != DIR8_UP && bro->dir <= DIR8_DOWN_RIGHT)
            return true;
        break;

    case DIR8_DOWN_RIGHT:
        dir = bro->dir;
        if (dir >= DIR8_RIGHT && dir <= DIR8_DOWN)
            return true;
        break;

    case DIR8_DOWN:
        dir = bro->dir;
        if (dir >= DIR8_DOWN_RIGHT && dir <= DIR8_DOWN_LEFT)
            return true;
        break;

    case DIR8_DOWN_LEFT:
        dir = bro->dir;
        if (dir >= DIR8_DOWN && dir <= DIR8_LEFT)
            return true;
        break;

    case DIR8_LEFT:
        if (bro->dir >= DIR8_DOWN_LEFT)
            return true;
        break;

    case DIR8_UP_LEFT:
        if (bro->dir >= DIR8_LEFT || bro->dir == DIR8_UP)
            return true;
        break;
    }

    return false;
}

/* Whether other is within reach of self: reach holds how far that is to each side (enum BoxEdge). */
bool obj_reaches(s16 *reach, struct FieldObj *self, struct FieldObj *other, s16 above, s16 below)
{
    if (TO_PIXELS(self->posX) - reach[BOX_LEFT] <= TO_PIXELS(other->posX) &&
        TO_PIXELS(self->posX) + reach[BOX_RIGHT] >= TO_PIXELS(other->posX) &&
        TO_PIXELS(self->posY) - reach[BOX_TOP] <= TO_PIXELS(other->posY) &&
        TO_PIXELS(self->posY) + reach[BOX_BOTTOM] >= TO_PIXELS(other->posY) &&
        TO_PIXELS(self->posZ + self->zOffset) - below <= TO_PIXELS(other->posZ + other->zOffset) &&
        TO_PIXELS(self->posZ + self->zOffset) + above >= TO_PIXELS(other->posZ + other->zOffset))
    {
        return true;
    }

    return false;
}

/* The same for a reach that turns with self: it holds how far that is to its own left and right, ahead and
 * behind. */
bool obj_sees(s16 *reach, struct FieldObj *self, struct FieldObj *other, s16 above, s16 below)
{
    s16 left;
    s16 right;
    s16 top;
    s16 bottom;

    switch (gFrameAttrTable[(self->dirMode << 4) + self->dir + 8])
    {
    case DIR4_UP:
        left = reach[BOX_LEFT];
        right = reach[BOX_RIGHT];
        top = reach[BOX_AHEAD];
        bottom = reach[BOX_BEHIND];
        break;

    case DIR4_RIGHT:
        left = reach[BOX_BEHIND];
        right = reach[BOX_AHEAD];
        top = reach[BOX_LEFT];
        bottom = reach[BOX_RIGHT];
        break;

    case DIR4_DOWN:
        left = reach[BOX_RIGHT];
        right = reach[BOX_LEFT];
        top = reach[BOX_BEHIND];
        bottom = reach[BOX_AHEAD];
        break;

    default: /* DIR4_LEFT */
        left = reach[BOX_AHEAD];
        right = reach[BOX_BEHIND];
        top = reach[BOX_RIGHT];
        bottom = reach[BOX_LEFT];
        break;
    }

    if (TO_PIXELS(self->posX) - left <= TO_PIXELS(other->posX) &&
        TO_PIXELS(self->posX) + right >= TO_PIXELS(other->posX) &&
        TO_PIXELS(self->posY) - top <= TO_PIXELS(other->posY) &&
        TO_PIXELS(self->posY) + bottom >= TO_PIXELS(other->posY) &&
        TO_PIXELS(self->posZ + self->zOffset) - below <= TO_PIXELS(other->posZ + other->zOffset) &&
        TO_PIXELS(self->posZ + self->zOffset) + above >= TO_PIXELS(other->posZ + other->zOffset))
    {
        return true;
    }

    return false;
}

/* The bro who leads, or the other one when he can't meet enemies now; returns 0 when neither can. */
bool room_find_able_bro(struct Room *room, u8 *chosen)
{
    struct FieldObj *bro = room_entry(room, room->leader);

    if (!(bro->active & bro->u.bro.meetsEnemies & bro->solidToObjs))
    {
        struct FieldObj **other = room->entries;

        if (room->leader == LEADER_MARIO)
            other++;
        bro = *other;
        if (!(bro->active & bro->u.bro.meetsEnemies))
            return false;
        *chosen = room->leader == LEADER_MARIO;
    }
    else
    {
        *chosen = room->leader;
    }

    return true;
}

/* Whether the object is between the edges in area (enum BoxEdge), in pixels. */
bool obj_is_in_area(s16 *area, struct FieldObj *obj, s16 above, s16 below)
{
    s16 x = TO_PIXELS(obj->posX);
    s16 y = TO_PIXELS(obj->posY);
    s16 z = TO_PIXELS(obj->posZ + obj->zOffset);

    if (x < area[BOX_LEFT])
        return false;
    if (x > area[BOX_RIGHT])
        return false;
    if (y < area[BOX_TOP])
        return false;
    if (y > area[BOX_BOTTOM])
        return false;
    if (z < below)
        return false;
    if (z > above)
        return false;
    return true;
}

bool cond_obj_ready(struct Room *room, struct ScriptWatch *watch)
{
    if (watch->obj->ai.ready)
        return true;
    return false;
}

/* A dash has not run into something. */
bool cond_obj_not_stuck(struct Room *room, struct ScriptWatch *watch)
{
    if (AI_STOPPED_X(&watch->obj->ai) & AI_STOPPED_Y(&watch->obj->ai))
        return false;
    return true;
}

u8 cond_bro_in_view_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    FIND_BOX_TARGET(bro, room, watch, box);
    return obj_sees(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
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
    return obj_reaches(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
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
    return obj_is_in_area(box->box, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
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

    return obj_is_in_area(box->box, watch->obj, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

u8 cond_obj_in_area(struct Room *room, struct ScriptWatch *watch)
{
    struct FieldObj *obj = watch->obj;

    return obj_is_in_area(watch->boxes[0].box, obj, ANY_HEIGHT, 0);
}

/* A bro has touched the object. */
bool cond_obj_touched(struct Room *room, struct ScriptWatch *watch)
{
    struct FieldObj *obj = watch->obj;
    struct WatchBox *box = watch->boxes;
    s32 index;

    if (box->entry >= 0)
        index = (u8)box->entry;
    else
        index = room->leader;

    if (obj->touchedIndex == index)
        return true;
    return false;
}
