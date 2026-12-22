/* Zone hit tests of scene slots against party members and objects. */

#include "global.h"
#include "struct/scene_slot.h"
#include "scene/zone_hits.h"
#include "text/text_window.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "globals.h"

// Tests whether obj is inside the slot's zone box, then whether it overlaps the oriented
// box against the list entry the slot points at. A negative index means the list's active
// entry: the lead entry when the slot's flags bit 1 is set, else find_active_entry's pick.
u8 zone_hit_sub_full(u8 *list, struct SceneSlot *slot)
{
    s16 *box = slot->box;
    struct FieldObj *obj = slot->obj;
    u8 activeIdx;
    s32 index;
    struct FieldObj *entry;

    if (point_in_box(box, obj, 0x7FFF, 0) == 0)
    {
        return 0;
    }
    box = (s16 *)((u8 *)slot + 0x1C);
    if (((s8 *)box)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)list, &activeIdx) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 leadIdx = (((u32)list[0x208]) << 29) >> 31;

            activeIdx = leadIdx;
        }
        index = activeIdx;
    }
    else
    {
        index = ((s8 *)box)[12];
    }
    entry = *(struct FieldObj **)(list + 0x28 + (index << 2));
    return boxes_overlap_oriented(box, obj, entry, 0x7FFF, 0x7FFF) & 0xFF;
}

/* Zone hit test for a scene slot: if the slot's box contains its object, the slot's sub box
 * (at +0x1C) is tested against the party member it points at. A negative index in the box
 * means "the active party member" (or the one picked by owner flags 0x208 bit 1 when the
 * slot's flag 2 is set). Returns 1 when the two boxes overlap. */
u8 zone_hit_sub_offsets(u8 *owner, struct SceneSlot *slot)
{
    s16 *bounds = slot->box;
    struct FieldObj *obj = slot->obj;
    u8 partIndex;
    s32 index;
    struct FieldObj *entry;

    if (point_in_box(bounds, obj, 0x7FFF, 0) == 0)
    {
        return 0;
    }
    bounds = (s16 *)((u8 *)slot + 0x1C);
    if (((s8 *)bounds)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)owner, &partIndex) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 sel = (((u32)owner[0x208]) << 29) >> 31;

            partIndex = sel;
        }
        index = partIndex;
    }
    else
    {
        index = ((s8 *)bounds)[12];
    }
    entry = *(struct FieldObj **)(owner + 0x28 + (index << 2));
    return boxes_overlap_oriented(bounds, obj, entry, bounds[4], bounds[5]) & 0xFF;
}

/* Zone hit test for a scene slot: the list entry the slot's index picks (a negative index means
 * the list's active entry, or the lead entry when slot flag 2 is set) must lie inside the slot's
 * zone box; then the slot's oriented box (at +0x10 of the zone box) must overlap the slot's object.
 * Returns 1 on overlap. */
u8 zone_hit_box_full(u8 *list, struct SceneSlot *slot)
{
    s16 *box = slot->box;
    struct FieldObj *slotObj = slot->obj;
    u8 activeIdx;
    struct FieldObj *entry;

    if (((s8 *)box)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)list, &activeIdx) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 leadIdx = (((u32)list[0x208]) << 29) >> 31;

            activeIdx = leadIdx;
        }
        entry = *(struct FieldObj **)(list + 0x28 + (activeIdx << 2));
    }
    else
    {
        entry = *(struct FieldObj **)(list + 0x28 + (((s8 *)box)[12] << 2));
    }
    if (point_in_box(box, entry, 0x7FFF, 0) == 0)
    {
        return 0;
    }
    box = (s16 *)((u8 *)box + 0x10);
    return boxes_overlap_oriented(box, slotObj, entry, 0x7FFF, 0x7FFF) & 0xFF;
}

/* Hit test of one scene slot against the owner's entries: the entry is the slot's own index (slot->index,
 * read as bounds[12]) or the owner's active entry. The slot's box is checked against that entry first;
 * if it hits, the box that follows it (+0x10) is tested against the slot's object and that result is
 * returned. Returns 0 when the first box misses. */
u8 zone_hit_box_offsets(u8 *owner, struct SceneSlot *slot)
{
    s16 *bounds = slot->box;
    struct FieldObj *slotObj = slot->obj;
    u8 activeIdx;
    s32 entryIdx;
    struct FieldObj *target;

    if (((s8 *)bounds)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)owner, &activeIdx) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 activeSel = (((u32)owner[0x208]) << 29) >> 31;

            activeIdx = activeSel;
        }
        entryIdx = activeIdx;
    }
    else
    {
        entryIdx = ((s8 *)bounds)[12];
    }
    target = *(struct FieldObj **)(owner + 0x28 + (entryIdx << 2));
    if (point_in_box(bounds, target, 0x7FFF, 0) == 0)
    {
        return 0;
    }
    bounds = (s16 *)((u8 *)bounds + 0x10);
    return boxes_overlap_oriented(bounds, slotObj, target, bounds[4], bounds[5]) & 0xFF;
}

/* Returns 1 if the party member the zone is tied to (slot index, or the active one when it's
 * negative) faces the zone's object: its facing direction is within one octant of the
 * direction from it to the object. */
u32 zone_facing_entry(u8 *owner, struct SceneSlot *slot)
{
    s16 *bounds = slot->box;
    struct FieldObj *obj = slot->obj;
    u8 found;
    s32 index;
    struct FieldObj *member;
    u16 angle;
    u32 octant;
    u32 dir;
    u8 bits;
    s32 low;

    if (((s8 *)bounds)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)owner, &found) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 sel = (((u32)owner[0x208]) << 29) >> 31;

            found = sel;
        }
        index = found;
    }
    else
    {
        index = ((s8 *)bounds)[12];
    }
    member = *(struct FieldObj **)(owner + 0x28 + (index << 2));
    angle = angle_of_vector16(obj->posX - member->posX, obj->posY - member->posY);
    octant = ((u32)angle << 16) >> 29;
    switch (octant)
    {
    case 0: /* facing 7, 0 or 1 */
        dir = (((u32)member->touch.bytes.b24 << 29) >> 29) - 2;
        goto above4;
    case 1: /* facing 0-2 */
        dir = (((u32)member->touch.bytes.b24 << 29) >> 29);
        goto atmost2;
    case 2: /* facing 1-3 */
        bits = member->touch.bytes.b24;
        low = 7;
        low &= bits;
        if (low == 0)
        {
            goto fail;
        }
        if ((((u32)bits << 29) >> 29) > 3)
        {
            goto fail;
        }
    ok:
        return 1;
    case 3: /* facing 2-4 */
        dir = (((u32)member->touch.bytes.b24 << 29) >> 29) - 2;
        goto atmost2;
    case 4: /* facing 3-5 */
        dir = (((u32)member->touch.bytes.b24 << 29) >> 29) - 3;
        goto atmost2;
    case 5: /* facing 4-6 */
        dir = (((u32)member->touch.bytes.b24 << 29) >> 29) - 4;
    atmost2:
        if (dir > 2)
        {
            goto fail;
        }
        goto ok;
    case 6: /* facing 5-7 */
        dir = (((u32)member->touch.bytes.b24 << 29) >> 29);
    above4:
        if (dir <= 4)
        {
            goto fail;
        }
        goto ok;
    case 7: /* facing 6, 7 or 0 */
        bits = member->touch.bytes.b24;
        if ((((u32)bits << 29) >> 29) > 5)
        {
            goto ok;
        }
        low = 7;
        low &= bits;
        if (low == 0)
        {
            goto ok;
        }
        goto fail;
    default:
        goto fail;
    }
fail:
    return 0;
}

/* True when self's box overlaps other in x, y and z. extents holds the box's left, right,
 * front and back reach from self's position (in 8.8 fixed point); zAbove and zBelow are the
 * z margins over self's top and under its bottom (dz is added to z for both). */
u32 boxes_overlap(extents, self, other, zAbove, zBelow)
s16 *extents;
struct FieldObj *self;
struct FieldObj *other;
s16 zAbove;
s16 zBelow;
{
    if (self->posX / 0x100 - extents[0] <= other->posX / 0x100 &&
        self->posX / 0x100 + extents[1] >= other->posX / 0x100 &&
        self->posY / 0x100 - extents[3] <= other->posY / 0x100 &&
        self->posY / 0x100 + extents[2] >= other->posY / 0x100 &&
        (self->posZ + self->zOffset) / 0x100 - zBelow <= (other->posZ + other->zOffset) / 0x100 &&
        (self->posZ + self->zOffset) / 0x100 + zAbove >= (other->posZ + other->zOffset) / 0x100)
    {
        return 1;
    }
    return 0;
}

/* True when object a's box, turned to the way a faces, overlaps object b in x, y and z.
 * hitBox holds the four extents in the order the facing table gives; the z test uses
 * zAbove over a's top and zBelow under its bottom (dz is added to z for both). */
u32 boxes_overlap_oriented(hitBox, self, other, zAbove, zBelow)
s16 *hitBox;
struct FieldObj *self;
struct FieldObj *other;
s16 zAbove;
s16 zBelow;
{
    s16 left;
    s16 right;
    s16 back;
    s16 front;

    switch (gFrameAttrTable[(((u32)self->flags.bytes.b216 << 28) >> 30 << 4) +
                            (((u32)self->touch.bytes.b24 << 29) >> 29) + 8])
    {
    case 0:
        left = hitBox[0];
        right = hitBox[1];
        back = hitBox[2];
        front = hitBox[3];
        break;
    case 1:
        left = hitBox[3];
        right = hitBox[2];
        back = hitBox[0];
        front = hitBox[1];
        break;
    case 2:
        left = hitBox[1];
        right = hitBox[0];
        back = hitBox[3];
        front = hitBox[2];
        break;
    default:
        left = hitBox[2];
        right = hitBox[3];
        back = hitBox[1];
        front = hitBox[0];
        break;
    }
    if (self->posX / 0x100 - left <= other->posX / 0x100 &&
        self->posX / 0x100 + right >= other->posX / 0x100 &&
        self->posY / 0x100 - back <= other->posY / 0x100 &&
        self->posY / 0x100 + front >= other->posY / 0x100 &&
        (self->posZ + self->zOffset) / 0x100 - zBelow <= (other->posZ + other->zOffset) / 0x100 &&
        (self->posZ + self->zOffset) / 0x100 + zAbove >= (other->posZ + other->zOffset) / 0x100)
    {
        return 1;
    }
    return 0;
}

/* Picks the active entry of a pair kept at +0x28 and +0x2C of the owner. The one flags bit 2 names is used if
 * it's usable; otherwise the other one, if that is usable. Stores the chosen index in *chosen and returns 1,
 * or returns 0 when neither entry is usable. */
u8 find_active_entry(struct Room *room, u8 *chosen)
{
    u32 select;
    u32 sel;
    struct FieldObj *entry;
    void **slot;

    select = room->flags208;
    sel = (select << 29) >> 31;
    entry = *(room->entries + sel);
    if (((((u32)entry->flags.bytes.b20C << 31) >> 31) & (((u32)entry->u.bro.touch.bytes.b352 << 28) >> 31) &
         (((u32)entry->flags.bytes.b20D << 30) >> 31)) == 0)
    {
        slot = room->entries;
        if ((select & 4) == 0)
        {
            slot++;
        }
        entry = *slot;
        if (((((u32)entry->flags.bytes.b20C << 31) >> 31) &
             (((u32)entry->u.bro.touch.bytes.b352 << 28) >> 31)) == 0)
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

u8 point_in_box(s16 *bounds, struct FieldObj *obj, s32 zMaxIn, s32 zMinIn)
{
    /* Tests whether an object's point (its x, y and z + dz in 24.8 fixed point, taken to whole pixels) lies
       inside the box: bounds holds x min, x max, y max, y min; zMaxIn and zMinIn bound z. Returns 1 if inside. */
    u32 raw;
    u32 px;
    u32 py;
    u32 pz;
    u32 z;
    u16 zMax;
    u16 zMin;

    zMax = zMaxIn;
    zMin = zMinIn;
    raw = obj->posX;
    if ((s32)raw < 0)
    {
        raw += 0xFF;
    }
    px = (raw << 8) >> 16;
    raw = obj->posY;
    if ((s32)raw < 0)
    {
        raw += 0xFF;
    }
    py = (raw << 8) >> 16;
    z = obj->posZ + obj->zOffset;
    if ((s32)z < 0)
    {
        z += 0xFF;
    }
    pz = (z << 8) >> 16;
    if ((s16)px < bounds[0])
    {
        return 0;
    }
    if ((s16)px > bounds[1])
    {
        return 0;
    }
    if ((s16)py < bounds[3])
    {
        return 0;
    }
    if ((s16)py > bounds[2])
    {
        return 0;
    }
    if ((s16)pz < (s16)zMin)
    {
        return 0;
    }
    if ((s16)pz > (s16)zMax)
    {
        return 0;
    }
    return 1;
}

/* Returns 1 when the slot's object has bit 0 of unk1D6 set (the object is lined up), else 0.
 * The owner argument is unused. */
u32 slot_obj_flag_1d6(u32 owner, struct SceneSlot *slot)
{
    if ((slot->obj->ai.flags.byte & 1) != 0)
    {
        return 1;
    }
    return 0;
}

/* Zone condition: 0 when the slot's object has both unk1D6 bit 2 and bit 3 set, else 1. */
u32 slot_obj_not_bits_2_3(u32 owner, struct SceneSlot *slot)
{
    u32 flags = slot->obj->ai.flags.byte;
    u32 bit2 = (flags << 29) >> 31;
    u32 bit3 = (flags << 28) >> 31;

    if ((bit3 & bit2) != 0)
    {
        return 0;
    }
    return 1;
}

/* Oriented zone test for a scene slot: the owner's entry the slot's index picks (a negative index
 * means the owner's active entry: the lead entry when the slot's flags bit 1 is set, else
 * find_active_entry's pick) must overlap the slot's object under the oriented box test. Returns 1
 * on overlap. */
u8 zone_oriented_offsets(u8 *owner, struct SceneSlot *slot)
{
    s16 *box = slot->box;
    struct FieldObj *slotObj = slot->obj;
    u8 activeIdx;
    s32 index;
    struct FieldObj *entry;

    if (((s8 *)box)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)owner, &activeIdx) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 leadIdx = (((u32)owner[0x208]) << 29) >> 31;

            activeIdx = leadIdx;
        }
        index = activeIdx;
    }
    else
    {
        index = ((s8 *)box)[12];
    }
    entry = *(struct FieldObj **)(owner + 0x28 + (index << 2));
    return boxes_overlap_oriented(box, slotObj, entry, box[4], box[5]) & 0xFF;
}

/* Zone test for one slot: finds the list entry the slot points at (the list's active entry when the
   index is negative, or its lead entry when the slot uses flag 2), then returns whether the slot's box
   overlaps that entry with no height limit (0x7FFF). Returns 0 when no entry is active. */
u8 zone_oriented_full(u8 *owner, struct SceneSlot *slot)
{
    s16 *bounds = slot->box;
    struct FieldObj *obj = slot->obj;
    u8 found;
    s32 index;
    struct FieldObj *entry;

    if (((s8 *)bounds)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)owner, &found) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 lead = (((u32)owner[0x208]) << 29) >> 31;

            found = lead;
        }
        index = found;
    }
    else
    {
        index = ((s8 *)bounds)[12];
    }
    entry = *(struct FieldObj **)(owner + 0x28 + (index << 2));
    return boxes_overlap_oriented(bounds, obj, entry, 0x7FFF, 0x7FFF) & 0xFF;
}

// Tests a zone slot's box against the entry it's tied to: the owner's lead entry when the slot's
// flags bit 1 is set, else find_active_entry's pick when its index is negative, else its own index.
// Returns 1 if they overlap, 0 if the owner has no active entry for it.
u8 zone_overlap_offsets(u8 *owner, struct SceneSlot *slot)
{
    s16 *box = slot->box;
    struct FieldObj *obj = slot->obj;
    u8 activeIdx;
    s32 entryIdx;
    struct FieldObj *entry;

    if (((s8 *)box)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)owner, &activeIdx) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 leadIdx = (((u32)owner[0x208]) << 29) >> 31;

            activeIdx = leadIdx;
        }
        entryIdx = activeIdx;
    }
    else
    {
        entryIdx = ((s8 *)box)[12];
    }
    entry = *(struct FieldObj **)(owner + 0x28 + (entryIdx << 2));
    return boxes_overlap(box, obj, entry, box[4], box[5]) & 0xFF;
}

/* Tests the slot's box against the scene entry it is tied to, with the full 0x7FFF limits. A negative
   index (box byte 12) means the scene's active entry, or its lead entry when slot flag bit 1 is set;
   the test fails when no active entry exists. Returns 1 when the boxes overlap. */
u8 zone_overlap_full(u8 *scene, struct SceneSlot *slot)
{
    s16 *bounds = slot->box;
    struct FieldObj *obj = slot->obj;
    u8 found;
    s32 index;
    struct FieldObj *entry;

    if (((s8 *)bounds)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)scene, &found) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 sel = (((u32)scene[0x208]) << 29) >> 31;

            found = sel;
        }
        index = found;
    }
    else
    {
        index = ((s8 *)bounds)[12];
    }
    entry = *(struct FieldObj **)(scene + 0x28 + (index << 2));
    return boxes_overlap(bounds, obj, entry, 0x7FFF, 0x7FFF) & 0xFF;
}

/* Tests whether a point of the pair's active entry lies inside the zone box. A box index below 0 picks the
 * entry through find_active_entry (or the pair's selector bit when slot flag 2 is set; no entry: returns 0).
 * Otherwise the box's own index picks the entry. Returns 1 when the point is inside the box, else 0. */
u8 zone_point_offsets(u8 *pair, struct SceneSlot *slot)
{
    s16 *bounds = slot->box;
    u8 found;
    s32 index;
    struct FieldObj *entry;

    if (((s8 *)bounds)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)pair, &found) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 sel = (((u32)pair[0x208]) << 29) >> 31;

            found = sel;
        }
        index = found;
    }
    else
    {
        index = ((s8 *)bounds)[12];
    }
    entry = *(struct FieldObj **)(pair + 0x28 + (index << 2));
    return point_in_box(bounds, entry, bounds[4], bounds[5]) & 0xFF;
}

/* Tests the slot's object against its box with the full z range. The box's index picks the owner's entry: a
   non-negative index is used as is, a negative one takes the active entry (find_active_entry), or the lead
   entry when the slot's flags bit 1 is set. Returns 1 when the object is inside the box. */
u8 zone_point_full(u8 *owner, struct SceneSlot *slot)
{
    s16 *bounds = slot->box;
    u8 activeIdx;
    s32 entryIdx;
    struct FieldObj *obj;

    if (((s8 *)bounds)[12] < 0)
    {
        if ((slot->flags & 2) == 0)
        {
            if (find_active_entry((struct Room *)owner, &activeIdx) == 0)
            {
                return 0;
            }
        }
        else
        {
            u32 leadIdx = (((u32)owner[0x208]) << 29) >> 31;

            activeIdx = leadIdx;
        }
        entryIdx = activeIdx;
    }
    else
    {
        entryIdx = ((s8 *)bounds)[12];
    }
    obj = *(struct FieldObj **)(owner + 0x28 + (entryIdx << 2));
    return point_in_box(bounds, obj, 0x7FFF, 0) & 0xFF;
}

/* True (1) when the slot's object is inside the slot's box, checked against the box's own z range
 * (bounds[4] and bounds[5]) instead of the full range that the other zone tests use. */
u8 slot_obj_in_box_z(u32 owner, struct SceneSlot *slot)
{
    s16 *bounds = slot->box;

    return point_in_box(bounds, slot->obj, bounds[4], bounds[5]) & 0xFF;
}

/* Zone test: 1 when the slot's object lies inside the slot's box (z range 0x7FFF..0), else 0. */
u8 slot_obj_in_box(u32 owner, struct SceneSlot *slot)
{
    struct FieldObj *obj = slot->obj;

    return point_in_box(slot->box, obj, 0x7FFF, 0) & 0xFF;
}

/* Returns 1 when the scene object's kind matches the slot's index (the list entry, or the owner's
 * flag bit 2 at byte 0x208 when the index is negative). */
u32 slot_kind_matches(u8 *owner, struct SceneSlot *slot)
{
    struct FieldObj *obj = slot->obj;
    u8 *base = (u8 *)slot->box;
    s32 want;

    if (((s8 *)base)[12] >= 0)
    {
        want = base[12];
    }
    else
    {
        want = (((u32)owner[0x208]) << 29) >> 31;
    }
    if ((s8)((u8)obj->touchedIndex) == want)
    {
        return 1;
    }
    return 0;
}
