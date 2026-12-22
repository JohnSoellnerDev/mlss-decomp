/* What happens to the objects of a room each frame, which bros touch an object, and the keys a room looks
 * at. */

#include "global.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "gfx/sprite_parts.h"
#include "scene/entity_update.h"
#include "struct/sys.h"
#include "globals.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/sprite.h"

#define KONAMI_CODE_LENGTH 10

extern const u16 gKonamiCodeKeys[KONAMI_CODE_LENGTH];

/* Lets every person, sign and enemy look at what it touches: the bros first, as far as they can be touched
 * in the state they are in, then the other objects. Broken barrels and rocks vanish. */
void room_step_contacts(struct Room *obj)
{
    s32 first;
    struct FieldObj **slot;
    if (obj->charStart != 0)
    {
        u32 remaining;
        slot = &obj->entries[obj->charStart];
        for (remaining = obj->charCount; remaining != 0; remaining--)
        {
            if (!obj->changingPlaces)
            {
                if (obj->pairMove != PAIR_MOVE_UNDERGROUND)
                    OBJ_CALL(*slot, resolveContacts, &obj->entries[obj->leader], 1, 0);
                if ((!obj->together) || (obj->pairMove == PAIR_MOVE_UNDERGROUND))
                {
                    OBJ_CALL(*slot, resolveContacts, &obj->entries[obj->leader ^ 1], 1, 0);
                }
            }
            OBJ_CALL(*slot, resolveContacts, &obj->entries[2], obj->entryCount - 2, 0);
            slot++;
        }
    }
    if (obj->boardStart != 0)
    {
        struct FieldObj **slot = &obj->entries[obj->boardStart];
        u32 remaining = obj->boardCount;
        while (remaining != 0)
        {
            u32 sel;
            u32 count;
            if (obj->pairMove == PAIR_MOVE_UNDERGROUND)
            {
                OBJ_CALL(*slot, resolveContacts, obj->entries, 1, 0);
                sel = 2;
                count = obj->entryCount - 2;
            }
            else
            {
                sel = 0;
                count = obj->entryCount;
            }
            OBJ_CALL(*slot, resolveContacts, &obj->entries[sel], count, 0);
            remaining--;
            slot++;
        }
    }
    if (obj->enemyStart != 0)
    {
        struct FieldObj **slot = &obj->entries[obj->enemyStart];
        u32 remaining = obj->enemyCount;
        while (remaining != 0)
        {
            u32 sel;
            u32 count;
            if (obj->pairMove == PAIR_MOVE_BARREL)
            {
                sel = 1;
                count = obj->entryCount - 1;
            }
            else
            {
                sel = 2;
                count = obj->entryCount - 2;
            }
            OBJ_CALL(*slot, resolveContacts, &obj->entries[sel], count, 0);
            enemy_end_blink(*slot);
            remaining--;
            slot++;
        }
    }
    if (obj->barrelStart != 0)
    {
        first = obj->barrelStart;
    }
    else if (obj->rockStart != 0)
    {
        first = obj->rockStart;
    }
    else
    {
        first = 0;
    }
    if (first > 0)
    {
        u32 remaining;
        slot = &obj->entries[first];
        remaining = obj->barrelCount + obj->rockCount;
        while (remaining != 0)
        {
            struct FieldObj *e = *slot;
            if ((e->sprite->anim == 1) && e->sprite->flags.bits.animDone)
            {
                obj_set_visible(e, 0);
                (*slot)->state = 0;
                sprite_set_anim((*slot)->sprite, 0, 0, NULL, 0);
                (*slot)->sprite->flags.bits.mode = ANIM_LOOP;
                (*slot)->sprite->flags.bits.animDone = 0;
            }
            remaining--;
            slot++;
        }
    }
}

/* Moves everything in the room but the bros, from the first object of any kind on. */
void room_step_entries(struct Room *obj)
{
    s32 first;
    u32 remaining;
    struct FieldObj **slot;

    if (obj->charStart != 0)
        first = obj->charStart;
    else if (obj->boardStart != 0)
        first = obj->boardStart;
    else if (obj->enemyStart != 0)
        first = obj->enemyStart;
    else if (obj->barrelStart != 0)
        first = obj->barrelStart;
    else if (obj->rockStart != 0)
        first = obj->rockStart;
    else if (obj->blockStart != 0)
        first = obj->blockStart;
    else
        first = 0;

    if (first > 0)
    {
        slot = &obj->entries[first];
        remaining = obj->entryCount - first;
        while (remaining != 0)
        {
            obj_check_move_end(*slot);
            OBJ_CALL(*slot, stopAtTiles);
            OBJ_CALL(*slot, updateDepth, obj->entries, 0);
            obj_update_action(*slot);
            remaining--;
            slot++;
        }
    }
}

/* Which bros' boxes overlap that of object `idx`: bit 0 for Mario, bit 1 for Luigi. */
u32 room_bros_touching(struct Room *room, u32 idx)
{
    struct FieldObj *subject;
    struct FieldObj *other;
    u8 mask;
    s32 k;
    s32 leftS;
    s32 yS;
    s32 depthS;
    s32 leftO;
    s32 yO;
    s32 depthO;
    s32 lo;
    s32 hi;
    u32 fullO;

    subject = room->entries[idx];
    mask = 0;
    leftS = subject->posX - (subject->boxWidth >> 1);
    yS = subject->posY + subject->boxOfsY;
    depthS = subject->posZ;
    if (subject->zOffset > 0 || (subject->zOffset < 0 && subject->prev.zOffset < 0))
        depthS += subject->zOffset;
    for (k = 0; k < 2; k++)
    {
        other = room->entries[k];
        fullO = other->boxWidth;
        leftO = other->posX - (fullO >> 1);
        if (leftO < leftS)
        {
            hi = leftO + fullO;
            lo = leftS;
        }
        else
        {
            hi = subject->boxWidth + leftS;
            lo = leftO;
        }
        if (hi - lo <= 0)
            continue;
        yO = other->posY + other->boxOfsY;
        if (yO > yS)
            hi = yS - (yO - other->boxDepth);
        else
            hi = yO - (yS - subject->boxDepth);
        if (hi <= 0)
            continue;
        depthO = other->posZ;
        yO = other->zOffset;
        if (yO > 0 || (yO < 0 && other->prev.zOffset < 0))
            depthO += yO;
        if (depthO <= depthS)
            hi = depthO + other->boxHeight - depthS;
        else
            hi = depthS + subject->boxHeight - depthO;
        if (hi < 0)
            continue;
        mask |= 1 << k;
    }
    return mask;
}

/* Whether the player asks for something (enum RoomKeys). */
u8 room_test_keys(struct Room *room, u32 which)
{
    if (room->phase <= ROOM_ENTER)
        return 0;
    if (which > KEYS_SHOULDERS_HELD)
        return 0;
    switch (which)
    {
    case KEYS_FRONT_BUTTON:
    {
        struct KeyRecord *keys = room->keys;
        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroButtonState *bro = room->front->u.bro.button;
            if (keys->pressed & bro->key)
                return 1;
        }
        break;
    }
    case KEYS_BACK_BUTTON:
    {
        struct KeyRecord *keys = room->keys;
        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroButtonState *bro = room->back->u.bro.button;
            if (keys->pressed & bro->key)
                return 1;
        }
        break;
    }
    case KEYS_FRONT_SWITCH:
    {
        struct KeyRecord *keys = room->keys;
        struct BroButtonState *bro = room->back->u.bro.button;
        if (keys->held & bro->switchKey)
            break;
        bro = room->front->u.bro.button;
        if (keys->pressed & bro->switchKey)
            return 1;
        break;
    }
    case KEYS_BACK_SWITCH:
    {
        struct KeyRecord *keys = room->keys;
        struct BroButtonState *bro = room->front->u.bro.button;
        if (keys->held & bro->switchKey)
            break;
        bro = room->back->u.bro.button;
        if (keys->pressed & bro->switchKey)
            return 1;
        break;
    }
    case KEYS_CHANGE_PLACES:
        if (room->keys->pressed & START_BUTTON)
            return 1;
        break;
    case KEYS_MENU:
        if ((room->keys->held & (L_BUTTON | R_BUTTON)) == 0 && room->keys->pressed == SELECT_BUTTON)
            return 1;
        break;
    case KEYS_SHOULDERS_PRESSED:
        /* pressed R with L held */
        if ((room->keys->held & L_BUTTON) && (room->keys->pressed & R_BUTTON))
            return 1;
        /* pressed L with R held */
        if ((room->keys->held & R_BUTTON) && (room->keys->pressed & L_BUTTON))
            return 1;
        break;
    case KEYS_SHOULDERS_HELD:
        if ((gSys.keys[0].held & (L_BUTTON | R_BUTTON)) == (L_BUTTON | R_BUTTON))
            return 1;
        break;
    }
    return 0;
}

/* Follows the Konami code: up to half a second between the keys, then it starts over. Returns 1 when it is
 * complete; nothing in the game uses that. */
u32 room_step_konami_code(struct Room *obj)
{
    if (gSys.keys[0].pressed != 0)
    {
        if (gSys.keys[0].pressed == gKonamiCodeKeys[obj->konamiPos])
        {
            obj->konamiPos++;
            if ((u8)obj->konamiPos == KONAMI_CODE_LENGTH)
            {
                obj->konamiPos = 0;
                obj->konamiTimer = -1;
                return 1;
            }
            obj->konamiTimer = 30;
        }
        else
        {
            obj->konamiPos = 0;
            obj->konamiTimer = -1;
        }
    }
    obj->konamiTimer--;
    if ((s16)obj->konamiTimer <= 0)
    {
        obj->konamiPos = 0;
        obj->konamiTimer = -1;
    }
    return 0;
}
