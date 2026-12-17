#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_timing.h"
#include "hero/bros_walk_partner.h"
#include "hero/pair_to_partner.h"
#include "system/agb_main.h"

extern struct World *gWorld;
extern u8 *gParty;






static inline void *tracked_obj(void)
{
    return gWorld->focus24C;
}

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/*
 * Hero state: the heroes reached the tracked object. Copies two party flags
 * (bit 13 and bit 31 of the party word at +8) into the top two bits of the
 * world's mode byte and clears slot 0x53. Each hero whose mode is 2 or 4 is
 * sent to a spot below the tracked object (hero B at +0x50, hero A at +0x28
 * in X, both +0x6E in Y), plays action 0x2002 (no pose) or 0x204F and faces
 * along its span; hero B then drops its state and rebuilds. This body then
 * waits in hero_a_stop_anim.
 */
void hero_b_on_object(struct HeroBody *body)
{
    struct World *world;
    struct HeroBody *bodyA;
    struct HeroBody *bodyB;
    s16 *span;
    u32 fieldLow;
    u32 fieldHigh;
    u8 flagBit13;
    u32 flagBit31;
    u32 modeBits;

    gWorld->unk0E = 1;
    world = gWorld;
    flagBit13 = ((*(u32 *)(gParty + 8) << 14) >> 27) & 1;
    fieldLow = gParty[0xB] >> 6;
    fieldHigh = gParty[0xC];
    flagBit31 = ((((fieldHigh & 0xF) << 2) | fieldLow) >> 1) & 1;
    modeBits = (flagBit13 + (flagBit31 << 1)) << 6;
    world->modeByte = (world->modeByte & 0x3F) | modeBits;
    bodyA = &gWorld->heroA->body;
    bodyB = &gWorld->heroB->body;
    set_slot_value(0x53, -1);

    /* hero B: walk to the object, play the arrive action and rebuild */
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        place_targets((struct Actor *)bodyB, (s16)obj_last_x(tracked_obj()) + 0x50, (s16)obj_last_y(tracked_obj()) + 0x6E, 0, -1);
        set_motion_start((struct Actor *)bodyB, 0x200);
    }
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        if (bodyB->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)bodyB, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = (span = (s16 *)&bodyB->span)[0] >= span[1];
        ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
    }
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        bodyB->state = 0;
        enter_finish_rebuild((struct Actor *)bodyB);
    }

    /* hero A: walk to the object and play the arrive action */
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        place_targets((struct Actor *)bodyA, (s16)obj_last_x(tracked_obj()) + 0x28, (s16)obj_last_y(tracked_obj()) + 0x6E, 0, -1);
        set_motion_start((struct Actor *)bodyA, 0x200);
    }
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        if (bodyA->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = (span = (s16 *)&bodyA->span)[0] >= span[1];
        ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
    }
    body->state = hero_a_stop_anim;
}
