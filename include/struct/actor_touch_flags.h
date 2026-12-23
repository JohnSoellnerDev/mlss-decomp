#ifndef GUARD_STRUCT_ACTOR_TOUCH_FLAGS_H
#define GUARD_STRUCT_ACTOR_TOUCH_FLAGS_H

#include "global.h"

/* ActorTouchFlagsBits.contact: the part of a hero (or of what the hero uses) an attacker touches; it picks
 * the attacker's handler (Actor.handlers) */
enum ContactKind
{
    CONTACT_BODY = 0,
    CONTACT_JUMP = 1, /* the hero comes down from a jump */
    CONTACT_HAMMER = 2
};

/* Actor.touchFlags as bits */
struct ActorTouchFlagsBits
{
    u8 contact : 3; /* enum ContactKind */
    u8 hitMario : 1; /* has hit this hero in this attack */
    u8 hitLuigi : 1;
    u8 skipHurt : 1; /* doesn't hit a hero who has just been hit (ActorModeBits.hurt) */
    u8 hitOnce : 1; /* hits each hero only once (hitMario, hitLuigi) */
    u8 noDamage : 1; /* hits don't lower its HP */
} __attribute__((packed));

/* Actor.touchFlags of the hero whose turn it is, while the battle menu is open */
struct ActorMenuBits
{
    u8 : 3;
    u8 inList : 1; /* in one of the lists behind the command blocks */
    u8 : 4;
} __attribute__((packed));

union ActorTouchFlagsByte
{
    u8 byte;
    struct ActorTouchFlagsBits bits;
    struct ActorMenuBits menu;
} __attribute__((packed));

#endif /* GUARD_STRUCT_ACTOR_TOUCH_FLAGS_H */
