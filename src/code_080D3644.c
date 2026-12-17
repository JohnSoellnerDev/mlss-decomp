#include "global.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/owner_moves.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "hero/pair_child.h"
#include "hero/pair_tracked.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/hero_inline.h"
#include "struct/sys.h"
#include "hero/world_mode.h"

extern struct Sys gSys;

extern struct World *gWorld;
extern u8 *gParty;

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit 3: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8



/* Once hero B's animation has finished, frees hero A's child object, clears slot 0x38, and
 * (when hero B is drawn) starts its stand action 0x2009 in sprite mode 1, then waits in
 * hero_pair_place_both_finish_sprite_alt. */
void hero_b_finish_child_anim9(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        obj_release((struct PoolObj *)body_a->child);
        set_slot_value(0x38, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2009, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_pair_place_both_finish_sprite_alt;
    }
}

/* Waits for hero B's animation to finish: then releases hero A's child, clears slot 0x38, sets B's
 * sprite to action 0x2009 if B is drawn, and moves this body on to hero_pair_place_both_finish_sprite. */
void hero_b_finish_child_anim9_alt(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        obj_release((struct PoolObj *)body_a->child);
        set_slot_value(0x38, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2009, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_pair_place_both_finish_sprite;
    }
}

/* Hero A's step once its flag 0x20 is set: when it is in a hold or release mode (mode & 6 is 2 or 4), resets
 * its sprite to action 0 with no image override, clears the mirror flip and the sprite mode, then hands
 * this body over to hero_a_step16_when_b_idle. */
void hero_a_anim_reset_mirror(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;

    step_motion((struct Actor *)body_a);
    if ((hero_a->body.flags & 0x20) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = hero_a_step16_when_b_idle;
    }
}

struct PoseByte47
{
    u8 low6 : 6;
    u8 hi2 : 2;
} __attribute__((packed));

struct PoseByte49
{
    u32 low2 : 2;
    u32 high6 : 6;
} __attribute__((packed));
