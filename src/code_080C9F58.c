#include "global.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_span.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_scan.h"
#include "system/agb_main.h"

extern struct World *gWorld;



/* State step for hero A: moves along its motion. Once the progress passes the turn point
   motionY / motionX (0x4000 = whole step) it switches to action 6, and when the motion ends
   (flags bit 5) it clears slot 0x2E, switches to action 8, spawns effect 0x33 at its position
   and the next state is hero_pair_pose_a_anim. */
void hero_a_step_range_pose_fx(struct HeroBody *body)
{
    struct Hero *heroA;
    struct HeroBody *bodyA;
    s32 reached;
    register s32 turnPoint asm("r2");
    s32 progress;
    s32 motionX;
    s32 motionY;

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    step_motion((struct Actor *)bodyA);
    motionX = heroA->body.arcSpeed;
    motionY = heroA->body.unk98;
    turnPoint = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(motionY << 14, motionX);
    if (heroA->body.step <= turnPoint)
    {
        progress = heroA->body.progress;
        reached = 1;
        if (progress >= turnPoint)
            goto done;
    }
    reached = 0;
done:
    if (reached)
    {
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 6, 0x204D, 0);
            }
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 1;
        }
    }
    if (bodyA->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)bodyA, 8, 0x2000, 0);
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 1;
        }
        effect_spawn_at(0x33, bodyA->posX / 0x100, bodyA->posY / 0x100, bodyA->posZ / 0x100, (struct ActorObj *)bodyA);
        body->state = hero_pair_pose_a_anim;
    }
}
