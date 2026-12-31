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

/* The object is in the first box and sees the bro in the second one. */
u8 cond_obj_in_area_bro_in_view(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;

    if (!obj_is_in_area(box->box, obj, ANY_HEIGHT, 0))
        return 0;

    box = &watch->boxes[1];

    u8 active;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        bro = *(room->entries + active);
    }
    else
    {
        bro = *(room->entries + box->entry);
    }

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

    u8 active;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        bro = *(room->entries + active);
    }
    else
    {
        bro = *(room->entries + box->entry);
    }

    return obj_sees(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

/* A bro has touched the object. */
bool cond_obj_touched(struct Room *room, struct ScriptWatch *watch)
{
    struct FieldObj *obj = watch->obj;
    struct WatchBox *box = watch->boxes;
    u8 index;

    if (box->entry >= 0)
        index = box->entry;
    else
        index = room->leader;

    if (obj->touchedIndex == index)
        return true;
    return false;
}

u8 cond_obj_in_area(struct Room *room, struct ScriptWatch *watch)
{
    struct FieldObj *obj = watch->obj;

    return obj_is_in_area(watch->boxes[0].box, obj, ANY_HEIGHT, 0);
}

u8 cond_obj_in_area_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];

    return obj_is_in_area(box->box, watch->obj, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

/* The bro is in the first box, and the object sees him in the second one. */
u8 cond_bro_in_area_and_view(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;
    u8 active;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        bro = *(room->entries + active);
    }
    else
    {
        bro = *(room->entries + box->entry);
    }

    if (!obj_is_in_area(box->box, bro, ANY_HEIGHT, 0))
        return 0;

    box++;
    return obj_sees(box->box, obj, bro, ANY_HEIGHT, ANY_HEIGHT);
}

u8 cond_bro_in_area_and_view_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;
    u8 active;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        bro = *(room->entries + active);
    }
    else
    {
        bro = *(room->entries + box->entry);
    }

    if (!obj_is_in_area(box->box, bro, ANY_HEIGHT, 0))
        return 0;

    box++;
    return obj_sees(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

u8 cond_bro_in_area(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj;

    u8 active;
    s32 index;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        index = active;
    }
    else
    {
        index = box->entry;
    }

    obj = *(room->entries + index);

    return obj_is_in_area(box->box, obj, ANY_HEIGHT, 0);
}

u8 cond_bro_in_area_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *bro;
    u8 active;
    s32 index;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        index = active;
    }
    else
    {
        index = box->entry;
    }

    bro = *(room->entries + index);

    return obj_is_in_area(box->box, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

/* He looks at the object, or past it by one of the 8 directions. */
bool cond_bro_faces_obj(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;
    u16 angle;
    u32 octant;

    u8 active;
    s32 index;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        index = active;
    }
    else
    {
        index = box->entry;
    }

    bro = *(room->entries + index);

    angle = vector_angle(obj->posX - bro->posX, obj->posY - bro->posY);

    octant = angle >> 13;
    switch (octant)
    {
    case DIR8_UP:
        if (bro->dir < DIR8_RIGHT || bro->dir > DIR8_LEFT)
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
        if (bro->dir >= DIR8_RIGHT && bro->dir <= DIR8_DOWN)
            return true;
        break;

    case DIR8_DOWN:
        if (bro->dir >= DIR8_DOWN_RIGHT && bro->dir <= DIR8_DOWN_LEFT)
            return true;
        break;

    case DIR8_DOWN_LEFT:
        if (bro->dir >= DIR8_DOWN && bro->dir <= DIR8_LEFT)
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

u8 cond_bro_near(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;
    u8 active;
    s32 index;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        index = active;
    }
    else
    {
        index = box->entry;
    }

    bro = *(room->entries + index);

    return obj_reaches(box->box, obj, bro, ANY_HEIGHT, ANY_HEIGHT);
}

/* Whether other is within reach of self: reach holds how far that is to each side (enum BoxEdge). */
bool obj_reaches(s16 *reach, struct FieldObj *self, struct FieldObj *other, s16 above, s16 below)
{
    if (self->posX / ONE_PIXEL - reach[BOX_LEFT] <= other->posX / ONE_PIXEL &&
        self->posX / ONE_PIXEL + reach[BOX_RIGHT] >= other->posX / ONE_PIXEL &&
        self->posY / ONE_PIXEL - reach[BOX_TOP] <= other->posY / ONE_PIXEL &&
        self->posY / ONE_PIXEL + reach[BOX_BOTTOM] >= other->posY / ONE_PIXEL &&
        (self->posZ + self->zOffset) / ONE_PIXEL - below <= (other->posZ + other->zOffset) / ONE_PIXEL &&
        (self->posZ + self->zOffset) / ONE_PIXEL + above >= (other->posZ + other->zOffset) / ONE_PIXEL)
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

    if (self->posX / ONE_PIXEL - left <= other->posX / ONE_PIXEL &&
        self->posX / ONE_PIXEL + right >= other->posX / ONE_PIXEL &&
        self->posY / ONE_PIXEL - top <= other->posY / ONE_PIXEL &&
        self->posY / ONE_PIXEL + bottom >= other->posY / ONE_PIXEL &&
        (self->posZ + self->zOffset) / ONE_PIXEL - below <= (other->posZ + other->zOffset) / ONE_PIXEL &&
        (self->posZ + self->zOffset) / ONE_PIXEL + above >= (other->posZ + other->zOffset) / ONE_PIXEL)
    {
        return true;
    }

    return false;
}

/* The bro who leads, or the other one when he can't meet enemies now; returns 0 when neither can. */
bool Room::find_able_bro(u8 *chosen)
{
    struct Bro *bro = (struct Bro *)*(entries + leader);

    if (!(bro->active & bro->meetsEnemies & bro->solidToObjs))
    {
        struct FieldObj **other = entries;

        if (leader == LEADER_MARIO)
            other++;
        bro = (struct Bro *)*other;
        if (!(bro->active & bro->meetsEnemies))
            return false;
        *chosen = leader == LEADER_MARIO;
    }
    else
    {
        *chosen = leader;
    }

    return true;
}

/* Whether the object is between the edges in area (enum BoxEdge), in pixels. */
bool obj_is_in_area(s16 *area, struct FieldObj *obj, s16 above, s16 below)
{
    s16 x = obj->posX / ONE_PIXEL;
    s16 y = obj->posY / ONE_PIXEL;
    s16 z = (obj->posZ + obj->zOffset) / ONE_PIXEL;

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

u8 cond_bro_near_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;
    u8 active;
    s32 index;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        index = active;
    }
    else
    {
        index = box->entry;
    }

    bro = *(room->entries + index);

    return obj_reaches(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

u8 cond_bro_in_view(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;
    u8 active;
    s32 index;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        index = active;
    }
    else
    {
        index = box->entry;
    }

    bro = *(room->entries + index);

    return obj_sees(box->box, obj, bro, ANY_HEIGHT, ANY_HEIGHT);
}

u8 cond_bro_in_view_z(struct Room *room, struct ScriptWatch *watch)
{
    struct WatchBox *box = &watch->boxes[0];
    struct FieldObj *obj = watch->obj;
    struct FieldObj *bro;
    u8 active;
    s32 index;

    if (box->entry < 0)
    {
        if (!watch->useLeader)
        {
            if (!room->find_able_bro(&active))
                return 0;
        }
        else
        {
            u32 leader = room->leader;

            active = leader;
        }

        index = active;
    }
    else
    {
        index = box->entry;
    }

    bro = *(room->entries + index);

    return obj_sees(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

/* A dash has not run into something. */
bool cond_obj_not_stuck(struct Room *room, struct ScriptWatch *watch)
{
    if (watch->obj->ai.bit2 & watch->obj->ai.bit3)
        return false;
    return true;
}

bool cond_obj_ready(struct Room *room, struct ScriptWatch *watch)
{
    if (watch->obj->ai.ready)
        return true;
    return false;
}
