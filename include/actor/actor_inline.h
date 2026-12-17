#ifndef GUARD_ACTOR_ACTOR_INLINE_H
#define GUARD_ACTOR_ACTOR_INLINE_H

#include "global.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/rec_obj.h"
#include "struct/actor.h"

// The child takes over bits 5 and 6 of the parent's flag byte at +0x77.
static inline void copy_flags77_bits(struct Actor *obj, struct Actor *child)
{
    child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
    child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
}

// The spawned child takes over the kind and two flag bits of its parent.
static inline void obj_child_flags(struct Actor *obj, struct Actor *child, u32 kind)
{
    ((struct Flags78Bits *)&child->flags78)->kind = kind >> 5;
    child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
    child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
}

static inline void inherit_flags_77(struct Actor *parent, struct Actor *child)
{
    child->flags77.bits.unk77_6 = parent->flags77.bits.unk77_6;
    child->flags77.bits.unk77_5 = parent->flags77.bits.unk77_5;
}

#endif // GUARD_ACTOR_ACTOR_INLINE_H
