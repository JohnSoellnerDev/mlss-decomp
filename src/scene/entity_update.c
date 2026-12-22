/* Entity update for a scene object: per-entity steps, collision masks, the key test and the
 * button-sequence check. */

#include "global.h"
#include "struct/key_state.h"
#include "struct/lo3_bits.h"
#include "structs.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "gfx/sprite_parts.h"
#include "scene/entity_update.h"
#include "struct/sys.h"
#include "globals.h"
#include "struct/ent_desc.h"
#include "struct/ent_desc1.h"
#include "struct/ent_desc3.h"
#include "struct/ent_desc10.h"
#include "struct/ent_class.h"
#include "struct/sub_obj.h"
#include "struct/field_obj.h"
#include "struct/room.h"

extern const u16 gInputSequenceKeys[];
// Finds or allocates OBJ palette slots for palette `palId` (bank in its top nibble, else `bank`)
// and copies it into the palette buffer unless `noCopy`; `slot` -1 takes any free slot.
// Writes the mask of the slots used to *slotMask.

typedef void (*EntCb)(void *view, void *sel, u32 a, u32 b);

struct EntRecord
{
    u8 filler0[0x12];
    u8 flags12;
    u8 filler13[0x21 - 0x13];
    u8 kind21;
};

struct EntObj
{
    u8 filler0[0x28];
    struct FieldObj *entries[0x2B];
    u8 filler0D4[0x10B - 0xD4];
    u8 entryCount;
    u8 filler10C[0x10E - 0x10C];
    u8 listPStart;
    u8 listPCount;
    u8 listAStart;
    u8 listACount;
    u8 listCStart;
    u8 listCCount;
    u8 listB1Start;
    u8 listB1Count;
    u8 listB2Start;
    u8 listB2Count;
    u8 listDStart;
    u8 listDCount;
    u8 listEStart;
    u8 listECount;
    u8 filler11C[0x208 - 0x11C];
    u8 flags208;
    u8 flags209;
    u8 filler20A[0x246 - 0x20A];
    u8 state246;
};

void obj_update_entities(struct EntObj *obj)
{
    struct RecBits12
    {
        u8 b0 : 1;
        u8 b12 : 2;
        u8 b3 : 1;
        u8 rest : 4;
    };

    s32 first;
    struct FieldObj **slot;
    if (obj->listPStart != 0)
    {
        u32 remaining;
        slot = &obj->entries[obj->listPStart];
        remaining = obj->listPCount;
        while (remaining != 0)
        {
            if (!((struct Bits8 *)(&obj->flags209))->b0)
            {
                if ((obj->state246 & 0x1C) != 0xC)
                {
                    struct FieldObj *e = *slot;
                    struct EntDesc *d = &((struct EntClass *)((struct FieldData *)e->klass))->desc;
                    d->cb(((u8 *)e) + d->viewOff, &obj->entries[((struct Bits8 *)(&obj->flags208))->b2], 1,
                          0);
                }
                if (((obj->flags208 & 0x10) == 0) || ((obj->state246 & 0x1C) == 0xC))
                {
                    struct FieldObj *e = *slot;
                    struct EntDesc *d = &((struct EntClass *)((struct FieldData *)e->klass))->desc;
                    u8 *view = ((u8 *)e) + d->viewOff;
                    u32 sel = ((struct Bits8 *)(&obj->flags208))->b2;
                    d->cb(view, &obj->entries[sel ^ 1], 1, 0);
                }
            }
            {
                struct FieldObj *e = *slot++;
                struct EntDesc *d = &((struct EntClass *)((struct FieldData *)e->klass))->desc;
                d->cb(((u8 *)e) + d->viewOff, &obj->entries[2], obj->entryCount - 2, 0);
            }
            remaining--;
        }
    }
    if (obj->listAStart != 0)
    {
        struct FieldObj **slot = &obj->entries[obj->listAStart];
        u32 remaining = obj->listACount;
        while (remaining != 0)
        {
            u32 sel;
            u32 count;
            if ((obj->state246 & 0x1C) == 0xC)
            {
                struct FieldObj *e = *slot;
                struct EntDesc *d = &((struct EntClass *)((struct FieldData *)e->klass))->desc;
                d->cb(((u8 *)e) + d->viewOff, obj->entries, 1, 0);
                sel = 2;
                count = obj->entryCount - 2;
            }
            else
            {
                sel = 0;
                count = obj->entryCount;
            }
            {
                struct FieldObj *e = *slot;
                struct EntDesc *d = &((struct EntClass *)((struct FieldData *)e->klass))->desc;
                d->cb(((u8 *)e) + d->viewOff, &obj->entries[sel], count, 0);
            }
            remaining--;
            slot++;
        }
    }
    if (obj->listCStart != 0)
    {
        struct FieldObj **slot = &obj->entries[obj->listCStart];
        u32 remaining = obj->listCCount;
        while (remaining != 0)
        {
            u32 sel;
            u32 count;
            if ((obj->state246 & 0x1C) == 0x10)
            {
                sel = 1;
                count = obj->entryCount - 1;
            }
            else
            {
                sel = 2;
                count = obj->entryCount - 2;
            }
            {
                struct FieldObj *e = *slot;
                struct EntDesc *d = &((struct EntClass *)((struct FieldData *)e->klass))->desc;
                d->cb(((u8 *)e) + d->viewOff, &obj->entries[sel], count, 0);
            }
            obj_update_flags_from_child((u8 *)(*slot));
            remaining--;
            slot++;
        }
    }
    if (obj->listB1Start != 0)
    {
        first = obj->listB1Start;
    }
    else if (obj->listB2Start != 0)
    {
        first = obj->listB2Start;
    }
    else
    {
        first = 0;
    }
    if (first > 0)
    {
        u32 remaining;
        slot = &obj->entries[first];
        remaining = obj->listB1Count + obj->listB2Count;
        while (remaining != 0)
        {
            struct FieldObj *e = *slot;
            if ((((struct EntRecord *)e->sprite)->kind21 == 1) &&
                ((((struct EntRecord *)e->sprite)->flags12 & 8) != 0))
            {
                obj_set_sprite_link(e, 0);
                ((struct Lo3Bits *)(&(*slot)->flags.bytes.b214))->lo3 = 0;
                obj_load_record((*slot)->sprite, 0, 0, NULL, 0);
                ((struct RecBits12 *)(&((struct EntRecord *)(*slot)->sprite)->flags12))->b12 = 0;
                ((struct RecBits12 *)(&((struct EntRecord *)(*slot)->sprite)->flags12))->b3 = 0;
            }
            remaining--;
            slot++;
        }
    }
}

// Updates every entity from the first one of the first non-empty group (P, A, C, B1, B2, E; group D
// is not checked) to the end of obj->entries: advances its motion, calls its class's two update
// methods (+0x68, then +0x70 with the entity list) and updates its state.
void process_obj_entries(struct EntObj *obj)
{
    s32 first;
    u32 remaining;
    struct FieldObj **slot;

    if (obj->listPStart != 0)
        first = obj->listPStart;
    else if (obj->listAStart != 0)
        first = obj->listAStart;
    else if (obj->listCStart != 0)
        first = obj->listCStart;
    else if (obj->listB1Start != 0)
        first = obj->listB1Start;
    else if (obj->listB2Start != 0)
        first = obj->listB2Start;
    else if (obj->listEStart != 0)
        first = obj->listEStart;
    else
        first = 0;

    if (first > 0)
    {
        slot = &obj->entries[first];
        remaining = obj->entryCount - first;
        while (remaining != 0)
        {
            obj_advance_motion((*slot));
            {
                /* virtual call: the method gets the entity adjusted by viewOff */
                struct FieldObj *ent = *slot;
                struct EntDesc1 *method = &((struct EntClass *)((struct FieldData *)ent->klass))->desc68;
                method->cb((u8 *)ent + method->viewOff);
            }
            {
                struct FieldObj *ent = *slot;
                struct EntDesc3 *method = &((struct EntClass *)((struct FieldData *)ent->klass))->desc70;
                method->cb((u8 *)ent + method->viewOff, obj->entries, 0);
            }
            obj_update_state((*slot));
            remaining--;
            slot++;
        }
    }
}

/* Returns a 2-bit mask of which of the owner's first two entries overlap entry idx in the
 * box sense: bit k is set when entries[k]'s x extent, y extent and depth (with its depthDelta
 * applied) all overlap the subject's. Used as a quick "who is this touching" test. */
u32 obj_collision_mask(struct Room *room, u32 idx)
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

extern u8 gBgPalette4Shadow[];

/* A bro's key table (SubObj.table) */
struct BroKeyTable
{
    u8 filler0[4];
    u16 actionKeys; /* the bro's own action button */
    u16 unk6;
};

/* Tests one key condition for a controllable obj (testLevel 2 and up), returns 1 when it holds:
 * 0/1: bro 0x200's / 0x204's action button pressed with neither L nor R held;
 * 2/3: bro 0x200's / 0x204's unk6 key pressed while the other bro's isn't held;
 * 4: Start pressed; 5: only Select pressed, without L or R held;
 * 6: L held and R pressed, or R held and L pressed; 7: L and R both held (gSys keys). */
u8 obj_test_mode(struct Room *room, u32 mode)
{
    if (room->phase12A <= 1)
        return 0;
    if (mode > 7)
        return 0;
    switch (mode)
    {
    case 0:
    {
        struct KeyState *keys = (struct KeyState *)room->keys;
        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroKeyTable *bro = (struct BroKeyTable *)((struct SubObj *)room->subA)->table;
            if (keys->pressed & bro->actionKeys)
                return 1;
        }
        break;
    }
    case 1:
    {
        struct KeyState *keys = (struct KeyState *)room->keys;
        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroKeyTable *bro = (struct BroKeyTable *)((struct SubObj *)room->subB)->table;
            if (keys->pressed & bro->actionKeys)
                return 1;
        }
        break;
    }
    case 2:
    {
        struct KeyState *keys = (struct KeyState *)room->keys;
        struct BroKeyTable *bro = (struct BroKeyTable *)((struct SubObj *)room->subB)->table;
        if (keys->held & bro->unk6)
            break;
        bro = (struct BroKeyTable *)((struct SubObj *)room->subA)->table;
        if (keys->pressed & bro->unk6)
            return 1;
        break;
    }
    case 3:
    {
        struct KeyState *keys = (struct KeyState *)room->keys;
        struct BroKeyTable *bro = (struct BroKeyTable *)((struct SubObj *)room->subA)->table;
        if (keys->held & bro->unk6)
            break;
        bro = (struct BroKeyTable *)((struct SubObj *)room->subB)->table;
        if (keys->pressed & bro->unk6)
            return 1;
        break;
    }
    case 4:
        if (((struct KeyState *)room->keys)->pressed & START_BUTTON)
            return 1;
        break;
    case 5:
        /* held & (L | R) == 0 and pressed == Select, read as one word */
        if ((*(u32 *)room->keys & 0xFFFF0300) == 0x40000)
            return 1;
        break;
    case 6:
        /* pressed R with L held */
        if ((*(u32 *)room->keys & 0x01000200) == 0x01000200)
            return 1;
        /* pressed L with R held: the mask 0x02000100 comes through a symbol at that address */
        if ((*(u32 *)room->keys & (u32)gBgPalette4Shadow) == (u32)gBgPalette4Shadow)
            return 1;
        break;
    case 7:
        if ((gSys.keys[0].held & (L_BUTTON | R_BUTTON)) == (L_BUTTON | R_BUTTON))
            return 1;
        break;
    }
    return 0;
}

/* Advances the button-sequence check (a cheat code: 10 presses) by this frame's key press. Each correct
 * press restarts a 30-frame window (seqTimer); a wrong key or a timeout resets the sequence. Returns 1
 * when the whole sequence was entered in time, else 0. */
u32 obj_sequence_step(struct Room *obj)
{
    if (gSys.keys[0].pressed != 0)
    {
        if (gSys.keys[0].pressed == gInputSequenceKeys[obj->seqIndex])
        {
            obj->seqIndex++;
            if ((u8)obj->seqIndex == 10)
            {
                obj->seqIndex = 0;
                obj->seqTimer = 0xFFFF;
                return 1;
            }
            obj->seqTimer = 0x1E;
        }
        else
        {
            obj->seqIndex = 0;
            obj->seqTimer = 0xFFFF;
        }
    }
    obj->seqTimer--;
    if ((s16)obj->seqTimer <= 0)
    {
        obj->seqIndex = 0;
        obj->seqTimer = 0xFFFF;
    }
    return 0;
}
