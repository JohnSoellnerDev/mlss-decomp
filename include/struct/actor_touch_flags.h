#ifndef GUARD_STRUCT_ACTOR_TOUCH_FLAGS_H
#define GUARD_STRUCT_ACTOR_TOUCH_FLAGS_H

#include "global.h"

/* ActorTouchFlags.contact: the part of a hero (or of what the hero uses) an attacker touches; it picks
 * the attacker's handler (Actor.handlers) */
enum ContactKind
{
    CONTACT_BODY = 0,
    CONTACT_JUMP = 1, /* the hero comes down from a jump */
    CONTACT_HAMMER = 2
};

/* What a handler for a jump or a hammer returns */
enum ContactResult
{
    CONTACT_IGNORED = -1, /* nothing else happens now */
    CONTACT_PARRIED = 0,  /* the bro has fended the attack off; it leaves the list of active objects */
    CONTACT_HITS = 1      /* the attack hits him: handlers[CONTACT_BODY] runs, too */
};

/* Where the box of another actor meets one's own (actors_touch) */
enum ContactFace
{
    FACE_NONE,  /* they don't touch */
    FACE_RIGHT, /* the other one is on the right */
    FACE_LEFT,
    FACE_TOP,
    FACE_BOTTOM,
    FACE_FRONT, /* nearer to the player */
    FACE_BACK,
    FACE_UNKNOWN = 0xFF /* the attack hits without a contact (enemy_attack_hit) */
};

/* Actor.touchFlags */
struct ActorTouchFlags
{
    u8 contact  : 3; /* enum ContactKind */
    u8 hitMario : 1; /* has hit this hero in this attack */
    u8 hitLuigi : 1;
    u8 skipHurt : 1; /* doesn't hit a hero who has just been hit (ActorMode.hurt) */
    u8 hitOnce  : 1; /* hits each hero only once (hitMario, hitLuigi) */
    u8 noDamage : 1; /* hits don't lower its HP */
} __attribute__((packed));

/* ActorTouchFlags.hitMario of the hero whose turn it is, while the battle menu is open: it stands in one of
 * the lists behind the command blocks */
#define inList hitMario

#endif /* GUARD_STRUCT_ACTOR_TOUCH_FLAGS_H */
