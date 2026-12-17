#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_pair_meet.h"
#include "hero/body_steps.h"
#include "struct/sys.h"

extern struct Sys gSys;

extern struct World *gWorld;


struct WorldModeBits
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

static inline void world_mode_set_bit5(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 2;
}

static inline u32 world_mode_bit2(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~2) != 0;
}

/* Hero B's step while it waits for the player: its progress advances, and inside the step window
   the keys set the top nibble of the body's timer (a pending command, low 12 bits kept). A pending
   command with a high enough value steps the hero (hero_b_step_once); otherwise, once the step
   ends, the hero links to its partner (hero_b_link_to_partner). */
void hero_b_step_with_input(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *heroBody;
    s32 stepEnd;
    s32 stepStart;
    void (*fn)(struct HeroBody *);

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    stepEnd = 0x4000;
    stepStart = 0;
    state_stack_advance_progress((struct Actor *)heroBody);
    if (hero->body.progress < stepEnd)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.unkAE >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, stepStart, stepEnd) && (gSys.keys[1].pressed & 2))
        heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x2000;
    if ((heroBody->unkAE >> 12) != 0)
        goto after_zero;
    if (step_reached(heroBody, stepEnd))
    {
        world_mode_set_bit5();
        heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (heroBody->progress > stepEnd)
        goto after_zero;
    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;
    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;
    heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x1000;
after_zero:
    {
        s32 tmode = heroBody->unkAE >> 12;
        if (tmode != 0 && step_in_window(heroBody, stepStart, stepEnd) && tmode > 1)
        {
            heroBody->unkAE &= 0xFFF;
            fn = hero_b_step_once;
            body->state = fn;
            fn(body);
            return;
        }
    }
    if ((heroBody->flags & 0x20) == 0)
        return;
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroBody, 3, 0x2053, 0);
        ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 1;
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        heroBody->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        heroBody->progress = 0;
        ((struct HeroFlagBits *)&heroBody->flags)->active = 0;
    }
    body->state = hero_b_link_to_partner;
}
