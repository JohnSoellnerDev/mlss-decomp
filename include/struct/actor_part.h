#ifndef GUARD_STRUCT_ACTOR_PART_H
#define GUARD_STRUCT_ACTOR_PART_H

#include "global.h"
#include "struct/actor.h"

/* The part holds a nested object at +0x08 with the same layout as struct Actor. */
struct ActorPart
{
    struct ActorPart *link; /* next part of a multi-part actor */
    u32 exp : 24;
    u32 hi4 : 8;
    struct Actor body;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    struct HeroExt *ext;
    u8 fillerE8[0xEC - 0xE8];
    s16 slot;
    u8 fillerEE[0xF0 - 0xEE];
    struct ActorInfo *info;
    u8 counter; /* release_object_data keeps info while this is above 5 */
    s8 unkF5;
    s16 hp; /* 0 once the actor is finished (obj_stop_a stops it then) */
    s16 maxHp;
    u8 fillerFA[0xFC - 0xFA];
    s16 sp;
    s16 maxSp;
    u8 filler100[0x102 - 0x100];
    s16 power; /* attack stat used by the contact damage formula */
    s16 defense; /* subtracted in the damage formula */
    s16 speed; /* sets how fast its hops go */
    s16 unk108;
    u16 powScale; /* attack multiplier, 0x100 = 1.0 (status bits 2-3) */
    u16 defScale; /* defense multiplier, 0x100 = 1.0 (status bits 4-5) */
    u16 unk10E;
    u8 flags110;
    u8 unk111; /* bit 1: being knocked back, bit 3: hit by hero B's first hit */
    u8 filler112;
    u8 heldItem; /* 0x80 | id of the item stolen by obj_random_slot_link_then_next, 0xFF none */
    s32 damageScale; /* 8.8 multiplier on the damage dealt, used only above 1.0 */
    u8 filler118[0x11E - 0x118];
    u16 unk11E;
    u8 filler120[0x122 - 0x120];
    s16 dropState; /* bits 7-8: the drop roll is done */
    u16 unk124; /* a pair shot sets it to 0x100 - 51 per hit (link_anim) */
    u8 filler126[0x12D - 0x126];
    u8 kind;
    u8 filler12E[0x130 - 0x12E];
};

#endif /* GUARD_STRUCT_ACTOR_PART_H */
