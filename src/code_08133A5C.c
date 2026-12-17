#include "global.h"
#include "structs.h"
#include "struct/sprite_node.h"
#include "struct/part.h"
#include "actor/part_flight.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"


struct Flags11Bits
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* Sinks a part one frame: animates its sprite, steps its velocities and height, and once posA reaches the owner's
   base height + 0x1700 it plays sound 0xAE, sets the owner's sprite to action 0xD, clears bit 6 of the flags at 0x11
   of the record at owner->posA, makes the owner rest (part_rest_idle) and releases the part. */
void part_sink(struct Part *part)
{
    part->sprite->anim += 0x1000;
    part->velH += part->stepH;
    part->posA += part->velA;
    part->posB += part->velB;
    part->height += (s16)part->velH;
    if (part->posA <= part->owner->baseH + 0x1700)
    {
        set_slot_value(0xAE, -1);
        sprite_set_action((struct SpriteObj *)((u8 *)part->owner + 8), 0xD, 0, 0);
        ((struct Flags11Bits *)((u8 *)part->owner->posA + 0x11))->bit6 = 0;
        part->owner->ownerState = part_rest_idle;
        obj_release((struct PoolObj *)part);
    }
}
