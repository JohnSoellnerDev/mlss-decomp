#ifndef GUARD_STRUCT_ACTOR_PART_H
#define GUARD_STRUCT_ACTOR_PART_H

#include "global.h"
#include "struct/actor_obj.h"

struct ActorPart
{
    struct ActorPart *link; /* next part of a multi-part actor */
    u8 filler4[0x8 - 0x4];
    struct ActorObj sub8;
    u8 fillerD0[0xD8 - 0xD0];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 fillerE4[0xEC - 0xE4];
    s16 slot;
    u8 fillerEE[0xF0 - 0xEE];
    struct ActorInfo *info;
    u8 counter; /* release_object_data keeps info while this is above 5 */
    u8 fillerF5;
    s16 unkF6; /* 0 once the actor is finished (obj_stop_a stops it then) */
    s16 maxHp;
    u8 fillerFA[0xFC - 0xFA];
    s16 cursorBX;
    s16 cursorBY;
    u8 filler100[0x102 - 0x100];
    s16 power; /* attack stat used by the contact damage formula */
    s16 defense; /* subtracted in the damage formula */
    u8 filler106[0x10A - 0x106];
    u16 powScale; /* attack multiplier, 0x100 = 1.0 (status bits 2-3) */
    u16 defScale; /* defense multiplier, 0x100 = 1.0 (status bits 4-5) */
    u8 filler10E[0x111 - 0x10E];
    u8 unk111; /* bit 1: being knocked back, bit 3: hit by hero B's first hit */
    u8 filler112;
    u8 heldItem; /* 0x80 | id of the item stolen by obj_random_slot_link_then_next, 0xFF none */
    s32 damageScale; /* 8.8 multiplier on the damage dealt, used only above 1.0 */
    u8 filler118[0x11E - 0x118];
    u16 unk11E;
    u8 filler120[0x130 - 0x120];
};

#endif /* GUARD_STRUCT_ACTOR_PART_H */
