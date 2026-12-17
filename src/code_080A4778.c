#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_pair_meet.h"
#include "hero/body_steps.h"
#include "struct/sys.h"
#include "hero/world_mode.h"

extern struct Sys gSys;

extern struct World *gWorld;


/* Hero B's step while it waits for the player: its progress advances, and inside the step window
   the keys set the top nibble of the body's timer (a pending command, low 12 bits kept). A pending
   command with a high enough value steps the hero (hero_b_step_once); otherwise, once the step
   ends, the hero links to its partner (hero_b_link_to_partner). */
void hero_b_step_with_input(struct Actor *body)
{
    struct Hero *hero;
    struct Actor *heroBody;
    s32 stepEnd;
    s32 stepStart;
    void (*fn)(struct Actor *);

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    stepEnd = 0x4000;
    stepStart = 0;
    state_stack_advance_progress(heroBody);
    if (hero->body.progress < stepEnd)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((HERO_WORK(&hero->body)->timing >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, stepStart, stepEnd) && (gSys.keys[1].pressed & 2))
        HERO_WORK(heroBody)->timing = (HERO_WORK(heroBody)->timing & 0xFFF) | 0x2000;
    if ((HERO_WORK(heroBody)->timing >> 12) != 0)
        goto after_zero;
    if (step_reached(heroBody, stepEnd))
    {
        world_mode_set_bit5();
        HERO_WORK(heroBody)->timing = (HERO_WORK(heroBody)->timing & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (heroBody->progress > stepEnd)
        goto after_zero;
    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;
    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;
    HERO_WORK(heroBody)->timing = (HERO_WORK(heroBody)->timing & 0xFFF) | 0x1000;
after_zero:
    {
        s32 tmode = HERO_WORK(heroBody)->timing >> 12;
        if (tmode != 0 && step_in_window(heroBody, stepStart, stepEnd) && tmode > 1)
        {
            HERO_WORK(heroBody)->timing &= 0xFFF;
            fn = hero_b_step_once;
            body->state = (void (*)(struct Actor *))fn;
            fn(body);
            return;
        }
    }
    if ((heroBody->flags & 0x20) == 0)
        return;
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroBody, 3, 0x2053, 0);
        heroBody->sprite->flags.bits.mode = 1;
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        heroBody->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        heroBody->progress = 0;
        ((struct HeroFlagBits *)&heroBody->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_link_to_partner;
}
