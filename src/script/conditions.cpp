/* The conditions that scripts ask for and enemies attack by: a bro near an object, in its view or in its
 * area. */

#include "global.h"
#include "script/conditions.h"
#include "script/script_vars.h"
#include "struct/box.h"
#include "script/field_script.h"
#include "struct/dir.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/script.h"

/* No limit to the height */
#define ANY_HEIGHT 0x7FFF

ScriptCondition gScriptConditions[] = {
#include "data/script/conditions/gScriptConditions.inc"
};

/* ==========================================================================
 * Watches: the object and the bro in boxes and view
 * ========================================================================== */

/* The object is in the first box and sees the bro in the second one. */
u8 cond_obj_in_area_bro_in_view(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    FieldObj *obj = watch->obj;
    FieldObj *bro;

    /* the object stands in the first box, at any height */
    if (!obj_is_in_area(box->box, obj, ANY_HEIGHT, 0))
        return 0;

    box = &watch->boxes[1];
    u8 active;

    /* no fixed bro: the first one that can be used, or the leader if the watch uses the leader */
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

/* The object is in the first box, at any height, and sees the bro in the second box, within its height. */
u8 cond_obj_in_area_bro_in_view_z(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    FieldObj *obj = watch->obj;
    FieldObj *bro;

    if (!obj_is_in_area(box->box, obj, ANY_HEIGHT, 0))
        return 0;

    box = &watch->boxes[1];
    u8 active;

    /* no bro is named in the watch: the one who can meet enemies, or the leader */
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
u8 cond_obj_touched(Room *room, ScriptWatch *watch)
{
    FieldObj *obj = watch->obj;
    WatchBox *box = watch->boxes;
    u8 index;

    if (box->entry >= 0)
        index = box->entry;
    else
        index = room->leader;

    if (obj->touchedIndex == index)
        return 1;

    return 0;
}

u8 cond_obj_in_area(Room *room, ScriptWatch *watch)
{
    FieldObj *obj = watch->obj;

    return obj_is_in_area(watch->boxes[0].box, obj, ANY_HEIGHT, 0);
}

u8 cond_obj_in_area_z(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];

    return obj_is_in_area(box->box, watch->obj, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

/* The bro is in the first box, and the object sees him in the second one. */
u8 cond_bro_in_area_and_view(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    FieldObj *obj = watch->obj;
    FieldObj *bro;

    /* no fixed bro: the first one that can be used, or the leader if the watch uses the leader */
    if (box->entry < 0)
    {
        u8 active;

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

    /* the bro stands in the first box, at any height */
    if (!obj_is_in_area(box->box, bro, ANY_HEIGHT, 0))
        return 0;

    /* the second box: the object has to see him there */
    box++;
    return obj_sees(box->box, obj, bro, ANY_HEIGHT, ANY_HEIGHT);
}

/* The bro is in the first box, at any height, and the object sees him in the second one, within its
 * height. */
u8 cond_bro_in_area_and_view_z(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    FieldObj *obj = watch->obj;
    FieldObj *bro;

    /* no fixed bro: the first one that can be used, or the leader if the watch uses the leader */
    if (box->entry < 0)
    {
        u8 active;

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

    /* the bro stands in the first box, at any height */
    if (!obj_is_in_area(box->box, bro, ANY_HEIGHT, 0))
        return 0;

    /* the second box: the object sees him within the height of that box */
    box++;
    return obj_sees(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

/* The bro is in the box, at any height. */
u8 cond_bro_in_area(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    s32 index;

    if (box->entry < 0)
    {
        u8 active;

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

    FieldObj *obj = *(room->entries + index);
    return obj_is_in_area(box->box, obj, ANY_HEIGHT, 0);
}

/* The bro is in the box, within the height of the box. */
u8 cond_bro_in_area_z(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    s32 index;

    if (box->entry < 0)
    {
        u8 active;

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

    FieldObj *bro = *(room->entries + index);
    return obj_is_in_area(box->box, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

/* He looks at the object, or past it by one of the 8 directions. */
u8 cond_bro_faces_obj(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    FieldObj *obj = watch->obj;
    s32 index;

    if (box->entry < 0)
    {
        u8 active;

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

    FieldObj *bro = *(room->entries + index);

    /* the direction from the bro to the object, in eight parts; the bro must face it or a direction next
     * to it */
    u16 angle = vector_angle(obj->posX - bro->posX, obj->posY - bro->posY);
    u32 octant = angle >> 13;
    switch (octant)
    {
    case DIR8_UP:
        if (bro->dir < DIR8_RIGHT || bro->dir > DIR8_LEFT)
            return 1;

        break;

    case DIR8_UP_RIGHT:
        if (bro->dir <= DIR8_RIGHT)
            return 1;

        break;

    case DIR8_RIGHT:
        if (bro->dir != DIR8_UP && bro->dir <= DIR8_DOWN_RIGHT)
            return 1;

        break;

    case DIR8_DOWN_RIGHT:
        if (bro->dir >= DIR8_RIGHT && bro->dir <= DIR8_DOWN)
            return 1;

        break;

    case DIR8_DOWN:
        if (bro->dir >= DIR8_DOWN_RIGHT && bro->dir <= DIR8_DOWN_LEFT)
            return 1;

        break;

    case DIR8_DOWN_LEFT:
        if (bro->dir >= DIR8_DOWN && bro->dir <= DIR8_LEFT)
            return 1;

        break;

    case DIR8_LEFT:
        if (bro->dir >= DIR8_DOWN_LEFT)
            return 1;

        break;

    case DIR8_UP_LEFT:
        if (bro->dir >= DIR8_LEFT || bro->dir == DIR8_UP)
            return 1;

        break;
    }

    return 0;
}

/* ==========================================================================
 * Reach and view of the object, with its direction
 * ========================================================================== */

/* The bro is within the reach of the object, at any height. */
u8 cond_bro_near(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    FieldObj *obj = watch->obj;
    s32 index;

    /* no fixed bro: the first one that can be used, or the leader if the watch uses the leader */
    if (box->entry < 0)
    {
        u8 active;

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

    /* the bro is checked against the reach of the box */
    FieldObj *bro = *(room->entries + index);
    return obj_reaches(box->box, obj, bro, ANY_HEIGHT, ANY_HEIGHT);
}

/* Whether other is within reach of self: reach holds how far that is to each side (enum BoxEdge). */
bool obj_reaches(s16 *reach, FieldObj *self, FieldObj *other, s16 above, s16 below)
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
bool obj_sees(s16 *reach, FieldObj *self, FieldObj *other, s16 above, s16 below)
{
    s16 left, right;
    s16 top, bottom;

    /* the sides of the reach turn with the direction the object faces */
    switch (gFrameAttrTable[self->dirMode * 16 + self->dir + 8])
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

    /* inside the reach: to each side, ahead and behind, and in height */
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

/* ==========================================================================
 * Which bro counts, and the areas of the boxes
 * ========================================================================== */

/* The bro who leads, or the other one when he can't meet enemies now; returns 0 when neither can. */
bool Room::find_able_bro(u8 *chosen)
{
    Bro *bro = *(bros + leader);

    if (!(bro->active & bro->meetsEnemies & bro->solidToObjs))
    {
        Bro **other = bros;

        if (leader == LEADER_MARIO)
            other++;

        bro = *other;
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
bool obj_is_in_area(s16 *area, FieldObj *obj, s16 above, s16 below)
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

/* ==========================================================================
 * Reach and view with the heights of the boxes
 * ========================================================================== */

/* The bro is within the reach of the object, within the height of the box. */
u8 cond_bro_near_z(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    FieldObj *obj = watch->obj;
    s32 index;

    /* no fixed bro: the first one that can be used, or the leader if the watch uses the leader */
    if (box->entry < 0)
    {
        u8 active;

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

    /* the bro is checked against the reach of the box, within the height of the box */
    FieldObj *bro = *(room->entries + index);
    return obj_reaches(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

/* The object sees the bro in the box, at any height. */
u8 cond_bro_in_view(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    FieldObj *obj = watch->obj;
    s32 index;

    /* no fixed bro: the first one that can be used, or the leader if the watch uses the leader */
    if (box->entry < 0)
    {
        u8 active;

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

    /* the object must see the bro in the box, at any height */
    FieldObj *bro = *(room->entries + index);
    return obj_sees(box->box, obj, bro, ANY_HEIGHT, ANY_HEIGHT);
}

/* The object sees the bro in the box, within the height of the box. */
u8 cond_bro_in_view_z(Room *room, ScriptWatch *watch)
{
    WatchBox *box = &watch->boxes[0];
    FieldObj *obj = watch->obj;
    s32 index;

    /* no fixed bro: the first one that can be used, or the leader if the watch uses the leader */
    if (box->entry < 0)
    {
        u8 active;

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

    /* the object sees the bro within the height of the box */
    FieldObj *bro = *(room->entries + index);
    return obj_sees(box->box, obj, bro, box->box[BOX_ABOVE], box->box[BOX_BELOW]);
}

/* ==========================================================================
 * Objects that dash and get stuck
 * ========================================================================== */

/* A dash has not run into something. */
u8 cond_obj_not_stuck(Room *room, ScriptWatch *watch)
{
    if (DASH_BLOCKED_X(&watch->obj->ai) & DASH_BLOCKED_Y(&watch->obj->ai))
        return 0;

    return 1;
}

u8 cond_obj_ready(Room *room, ScriptWatch *watch)
{
    if (watch->obj->ai.ready)
        return 1;

    return 0;
}
