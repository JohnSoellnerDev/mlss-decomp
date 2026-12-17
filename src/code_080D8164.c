#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "struct/sys.h"

extern struct Sys gSys;

extern struct World *gWorld;


/* Hero B steps: its chain follows its position, frame and layer values at the marks around the
   end of the step, a body part and pose on the B key, then the link states for both heroes. */
void hero_b_step_d8164(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    struct Actor *child;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead;
    void (*nextState)(struct Actor *);

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    stepEnd = 0x4000;
    stepStart = 0x4000;
    step_motion(heroB);
    child = heroB->child;
    child->posX = heroB->posX;
    child->posY = heroB->posY;
    child->posZ = heroB->posZ;
    rate = (s16)heroB->motionStart;
    lead = stepEnd - (rate << 2);
    stepEnd += ((rate << 2) + rate) << 1;

    if (heroB->progress < stepEnd)
    {
        ((struct HeroActiveBits *)&heroB->flags)->active = 0;
    }

    if ((HERO_WORK(heroB)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroB, lead))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_25(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroB, stepStart, stepEnd))
    {
        set_body_part((struct SpriteObj *)heroB, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(2, heroB, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)heroB);
            world_mode_set_bit5();
            if ((gWorld->mode.bits.m2 & ~2) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(heroA, heroB, partner);
                else
                    body_speed_100(heroA, heroB, partner);
                display_flush();
            }
            HERO_WORK(heroB)->timing = (HERO_WORK(heroB)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(heroB)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroB, stepEnd))
    {
        world_mode_set_bit5();
        HERO_WORK(heroB)->timing = (HERO_WORK(heroB)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroB);
        goto after_zero;
    }

    if (heroB->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    HERO_WORK(heroB)->timing = (HERO_WORK(heroB)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroB);
    body_set_pose(6, heroB, 0x2E, 0);

after_zero:
    {
        s32 timerMode = HERO_WORK(heroB)->timing >> 12;
        if (timerMode != 0 && step_in_window(heroB, stepStart, stepEnd) && timerMode > 1)
        {
            HERO_WORK(heroB)->timing &= 0xFFF;
            nextState = (void (*)(struct Actor *))hero_b_unlink_a;
            body->state = (void (*)(struct Actor *))nextState;
            nextState(body);
            return;
        }
    }

    if ((heroB->flags & 0x20) == 0)
        return;

    set_slot_value(0x9B, -1);
    if (partner->baseZ == 0)
    {
        if ((partner->mode & 6) == 2 || (partner->mode & 6) == 4)
            partner->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_b_link_a;
    }
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroB, 0x12, 0x2066, 0);
        heroB->sprite->flags.bits.mode = 1;
    }
    if (heroB->child != 0)
    {
        sprite_set_action((struct SpriteObj *)heroB->child, 0x12, 0x2095, 0);
        (heroB->child)->sprite->flags.bits.mode = 0;
    }
    heroB->drawGroup = 0;
    heroB->drawDepth = 0;
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        heroB->motionStart = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 8);
        heroB->progress = 0;
        ((struct HeroActiveBits *)&heroB->flags)->active = 0;
    }
    partner->paramA8 = 1;
    body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_b_partner_place_height;
}
