#include "global.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_cc_bits.h"
#include "struct/key_state.h"
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

struct WorldNode
{
    struct WorldNode *next;
    u8 filler4[0x08 - 0x04];
    void *obj;
};

extern struct World *gWorld;
extern u8 *gParty;
extern struct KeyState gSys;

void state_stack_advance_progress(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void step_motion(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct HeroBody *body, u32 speed);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
void resolve_contact_action(struct HeroBody *a, struct HeroBody *b, u32 c, u32 d, u32 e);
void hero_b_slot_anim_rate_next(struct HeroBody *body);
void hero_a_follow_partner_target(struct HeroBody *body);
void visible_place_hero_a_active_link_partner(struct HeroBody *body);
void hero_a_visible_place_on_target(struct HeroBody *body);
void hero_pair_place_and_finish(struct HeroBody *body);
void hero_a_wide_step_finish(struct HeroBody *body);

/* Attack step: waits for hero B's timed progress to finish. Then plays sound 0x7E, starts hero A's
 * action 9 (art 0x2034) if it can still act, spawns effect 0 on hero A and moves on to
 * hero_b_slot_anim_rate_next. */
void hero_a_active_fx_anim_next(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    hero_b = gWorld->heroB;
    body_b = &hero_b->body;
    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x7E, -1);
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            sprite_set_action(body_a, 9, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        effect_spawn_at(0, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, body_a);
        body->state = hero_b_slot_anim_rate_next;
    }
}

/* Attack step: once hero B's animation has ended, plays sound 0xAF and, if hero B can still act,
 * starts its action 7 (art 0x2063) and a 35-frame timed progress (rate 0x4000 / 35). Then
 * hero_a_follow_partner_target waits for that progress to finish. */
void hero_b_slot_anim_rate_next(struct HeroBody *body)
{
    struct Hero *hero_b;
    struct HeroBody *body_b;

    hero_b = gWorld->heroB;
    body_b = &hero_b->body;
    if ((body_b->sprite->flags & 8) != 0)
    {
        set_slot_value(0xAF, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action(body_b, 7, 0x2063, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 35);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = hero_a_follow_partner_target;
    }
}

/*
 * Waits for hero B's timed progress to finish. Then plays sound 0x7E and effect 0 on hero A,
 * and, if hero A can still act, sends it to 10 px left of the target (body->partner) and starts
 * its looping action 0xA. visible_place_hero_a_active_link_partner hits the target on arrival.
 */
void hero_a_follow_partner_target(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *target;

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    hero_b = gWorld->heroB;
    body_b = &hero_b->body;
    target = body->partner;
    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x7E, -1);
        effect_spawn_at(0, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, body_a);
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            place_targets(body_a, target->targetX / 0x100 + target->ofsX - 0xA,
                          target->targetY / 0x100 + target->ofsY, 0, -1);
            set_motion_start(body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action(body_a, 0xA, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = visible_place_hero_a_active_link_partner;
    }
}

/* Attack step: once hero A has finished moving next to the target (body->partner), plays sound
   0x63 and hits the target (resolve_contact_action), counting the hit. Spawns effect 0x6E3 on the
   target if it is still standing, starts hero A's action 0xB and moves on to
   hero_a_visible_place_on_target. */
void visible_place_hero_a_active_link_partner(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *target;
    s32 x;
    s32 y;

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    target = body->partner;
    step_motion(body_a);
    if ((hero_a->body.flags & 0x20) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroCcBits *)&body_a->cc)->low = 0;
        body_a->scale = 0x100;
        resolve_contact_action(body_a, target, 0, 0, 0x0803008B);
        body_a->count = body_a->count + 1;
        /* still has hp, or can't be defeated */
        if (target->data->unkF6 > 0 || (target->data->flags111 & 2) != 0)
        {
            x = target->targetX / 0x100 + target->ofsX + 4;
            y = target->targetY / 0x100 + target->ofsY;
            effect_spawn_at(0x6E3, x, y, 0x10, target);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action(body_a, 0xB, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_a_visible_place_on_target;
    }
}

/* Attack step after the hit: once hero A's action has ended, a hero A standing on the ground
   (targetZ 0) that can still act gets hero_pair_place_and_finish as its own state. A hero A in the
   air hops back to 58 px left of its target, 8 px above it, at speed 0x500 (if it can still act),
   and this body moves on to hero_a_wide_step_finish. */
void hero_a_visible_place_on_target(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    if ((body_a->sprite->flags & 8) != 0)
    {
        if (body_a->targetZ == 0)
        {
            if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
                body_a->state = hero_pair_place_and_finish;
        }
        else
        {
            if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
            {
                place_targets(body_a, body_a->targetX / 0x100 + body_a->ofsX - 0x3A,
                              body_a->targetY / 0x100 + body_a->ofsY, 0, -1);
                body_a->height = body_a->targetZ / 0x100 + 8;
                set_motion_offsets(body_a, 0x500);
            }
            body_a->unkAE = body_a->unkAE & 0xFFF;
            body->state = hero_a_wide_step_finish;
        }
    }
}
