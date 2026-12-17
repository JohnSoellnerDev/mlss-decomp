#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite_node.h"
#include "struct/actor_part.h"
#include "struct/actor_flag_bits.h"
#include "struct/sprite_flag_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "actor/actor_candidates.h"
#include "actor/companion_hero_seek.h"
#include "actor/float_parts.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"

struct Actor;

struct Hero
{
    u8 filler0[0x08];
    struct Actor body;
};

extern struct World *gWorld;

/* Actor.flags: set by state_stack_advance_progress once the motion has finished */
#define ACTOR_FLAG_MOTION_DONE 0x20

/* ActorSprite.flags: set by the sprite's animation once it has played out */
#define SPRITE_FLAG_ANIM_OVER 0x8

/* the art (sprite set) of the strike attach_to_heroes drops on each hero */
#define ART_HERO_STRIKE 0x40C2

extern const s8 gChildChainOffsetTable[];
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

/* Part step: switches the body to start_anim_by_hero at normal speed (0x100) and returns 1 to say it changed state. */
u32 part_step_start_anim_by_hero(struct Actor *body)
{
    body->savedState = 0;
    body->state = (void (*))(void (*))start_anim_by_hero;
    body->motionSpeed = 0x100;
    return 1;
}

/* Advances the body's motion (state_stack_advance_progress). Once that motion has finished (flags
   0x20), plays animation 1 with flag 0x40C2 and sprite mode 1, clears slot 0x15D to -1 and moves
   on to fx_at_partner_a. */
void start_anim1(struct Actor *body)
{
    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        sprite_set_action((struct SpriteObj *)body, 1, 0x40C2, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        set_slot_value(0x15D, -1);
        body->state = (void (*))fx_at_partner_a;
    }
}

/* Rising step: lifts the body by 0x100 and sets its height to 0x2600, plays animation 1 with art 0x40C2
 * and sprite mode 1, clears slot 0x15D to -1, and moves on to fx_at_partner_b. */
void rise_anim1(struct Actor *body)
{
    body->posY += 0x100;
    body->posZ = 0x2600;
    sprite_set_action((struct SpriteObj *)body, 1, 0x40C2, 0);
    ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
    set_slot_value(0x15D, -1);
    body->state = (void (*))fx_at_partner_b;
}

/* Once the body's sprite has its bit 3 set (the strike has landed), plays the strike art (0x40C2) on the
 * body, spawns effect 0x1202 at the partner's position and hands over to link_anim3_a. */
void fx_at_partner_a(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 2, 0x40C2, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        body->state = (void (*)(struct Actor *))link_anim3_a;
    }
}

/* Once the sprite is flagged (bit 3), plays the hero strike art on this body, switches its
 * sprite mode to 1, spawns the partner's hit effect at the partner's position, and moves on to link_anim3_b. */
void fx_at_partner_b(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 2, ART_HERO_STRIKE, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        body->state = (void (*)(struct Actor *))link_anim3_b;
    }
}

/* Link attack, first half: once the partner is at its link-pose height (targetZ 0, mode 2) the body is
 * linked to it. When the body's sprite has its bit 3 set (the strike has landed), it plays the hero
 * strike art, switches its sprite mode to 1 and moves on to draw_if_visible_b. */
void link_anim3_a(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (partner->baseZ == 0 && (partner->mode & 0x3E) == 2)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 3, ART_HERO_STRIKE, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        body->state = (void (*))draw_if_visible_b;
    }
}

/* Partner-link step: when the partner is linked (targetZ 0, mode bits 1-5 equal 2) it updates the link
   with mode 0xFF. Once the sprite reaches its end flag (bit 3), it plays action 3 and switches to
   draw_if_visible_c. */
void link_anim3_b(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (partner->baseZ == 0 && (partner->mode & 0x3E) == 2)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 3, 0x40C2, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        body->state = (void (*))draw_if_visible_c;
    }
}

/* Releases the actor once its sprite's animation has played out (flag 0x8). */
void draw_if_visible_b(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & SPRITE_FLAG_ANIM_OVER)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* State handler: once the body's sprite has its done bit (0x8) set, release the body. */
void draw_if_visible_c(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Waits until the body's sprite is visible, then starts action 0xA (with flag 0x40BF) and sets the
   sprite's mode to 1. A body with an effect also drops its handle and clears its active flag. Then it
   goes on to attach_to_heroes. */
void start_anim10(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 0xA, 0x40BF, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        if (body->part->hp != 0)
        {
            body->motionStart = 0x4000;
            body->progress = 0;
            ((struct ActorFlagBits *)&body->flags)->bit5 = 0;
        }
        body->state = (void (*))attach_to_heroes;
    }
}

/* Once the caster's motion has finished: plays effect 0x11F0 at its position and drops a strike
 * (ART_HERO_STRIKE, starting in rise_stop_b) on each hero whose mode is 2, making that hero the
 * caster's partner; then waits for the strikes to end (wait_child_idle). */
void attach_to_heroes(struct Actor *body)
{
    struct Hero *heroA = gWorld->slots[HERO_SLOT_A];
    struct Actor *bodyA = &heroA->body;
    struct Hero *heroB = gWorld->slots[HERO_SLOT_B];
    struct Actor *bodyB = &heroB->body;
    struct Actor *strike;
    void (*firstState)(struct Actor *body);

    state_stack_advance_progress(body);
    if (body->flags & ACTOR_FLAG_MOTION_DONE)
    {
        effect_spawn_at(0x11F0, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        if ((heroA->body.mode & 6) == 2)
        {
            body->owner = bodyA;
            strike = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, ART_HERO_STRIKE, (struct PoolObj *)bodyA);
            firstState = rise_stop_b;
            strike->state = (void (*))firstState;
            firstState(strike);
        }
        if ((heroB->body.mode & 6) == 2)
        {
            body->owner = bodyB;
            strike = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, ART_HERO_STRIKE, (struct PoolObj *)bodyB);
            firstState = rise_stop_b;
            strike->state = (void (*))firstState;
            firstState(strike);
        }
        body->state = (void (*))wait_child_idle;
    }
}

// Once the body's sprite is ready (flags bit 3), plays its ART_HERO_STRIKE action 2 and spawns
// effect 0x1202 at the partner. A partner that's on the ground and idle in mode 2 is linked to
// the body (mask 0xFF), then the body moves on to start_anim3_c.
void fx_at_partner_link(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 2, ART_HERO_STRIKE, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        if (partner->baseZ == 0 && (partner->mode & 0x3E) == 2)
        {
            partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
        }
        body->state = (void (*))start_anim3_c;
    }
}

/* Once the body's sprite is ready (flags bit 3), plays its ART_HERO_STRIKE action 3 and moves on to
   draw_if_visible_d. */
void start_anim3_c(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 3, ART_HERO_STRIKE, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        body->state = (void (*))draw_if_visible_d;
    }
}

/* Ends the rise: lifts the body one step (0x100), holds it at height 0x2600,
 * and for bodies whose data has an effect, sets a progress step of
 * PROGRESS_FULL / 40 and clears the active flag. Then hands over to start_anim1_b. */
void rise_stop_b(struct Actor *body)
{
    body->posY += 0x100;
    body->posZ = 0x2600;
    if (body->part->hp != 0)
    {
        body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x28);
        body->progress = 0;
        ((struct ActorFlagBits *)&body->flags)->bit5 = 0;
    }
    body->state = (void (*))start_anim1_b;
}

/* Waits for the body's sprite to go idle. For a sprite of kind != 0 whose animation has ended (flag
 * 8), it plays action 0 (param 0x40BF) and sets the sprite mode to 0. Once the body has no child
 * left, its state is cleared. */
void wait_child_idle(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->kind != 0)
    {
        if ((((struct ActorSprite *)body->sprite)->flags & 0x8) == 0)
        {
            return;
        }
        sprite_set_action((struct SpriteObj *)body, 0, 0x40BF, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
    }
    if (body->child == 0)
    {
        body->state = 0;
    }
}

/* Part step that hands the body over to animation step 8 (fx_anim8), clearing unk50 and setting unk7C to 0x100 first. Returns 1. */
u32 part_step_fx_anim8(struct Actor *body)
{
    body->savedState = 0;
    body->state = (void (*))fx_anim8;
    body->motionSpeed = 0x100;
    return 1;
}

/* Once the sprite's current animation has ended, releases the body (the name says "draw", but it only frees). */
void draw_if_visible_d(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & SPRITE_FLAG_ANIM_OVER)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Advances the body's progress. Once the motion has finished (flags bit 5), it starts action 1 on the sprite, sets the
 * sprite's mode to 1, sets slot 0x15D to -1 and hands over to fx_at_partner_link. */
void start_anim1_b(struct Actor *body)
{
    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        sprite_set_action((struct SpriteObj *)body, 1, 0x40C2, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        set_slot_value(0x15D, -1);
        body->state = (void (*))fx_at_partner_link;
    }
}

/* Animation step 8: when the body has a linked timer, plays art 0x40BF with sprite mode 1; then
 * always spawns effect 0x11E6 at the body's position and moves on to start_anim9. */
void fx_anim8(struct Actor *body)
{
    if ((u32)body->param9C != 0)
    {
        sprite_set_action((struct SpriteObj *)body, 8, 0x40BF, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
    }
    effect_spawn_at(0x11E6, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
    body->state = (void (*)(struct Actor *))start_anim9;
}

/* Animation step 9: once the body's timeLink is gone (or its sprite has flag bit 3 set), plays sound
 * 0x65, plays art 0x40BF with sprite mode 1, then moves on to start_anim10. */
void start_anim9(struct Actor *body)
{
    if ((u32)body->param9C == 0 || (((struct ActorSprite *)body->sprite)->flags & 0x8))
    {
        set_slot_value(0x65, -1);
        sprite_set_action((struct SpriteObj *)body, 9, 0x40BF, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        body->state = (void (*))start_anim10;
    }
}

/* Once the sprite's animation has ended, detaches it and sets up wander_step's barrage: a shot
 * period of 70-89 frames, hero A's first shot a random part of it away and hero B's half a period
 * after that, each with 3 + rand_below(1) shots, and the first untargeted shot in 35-49 frames.
 * If the data has an effect, the handle is reset to 0x4000 / 0x20 and the active bit cleared. */
void start_wander_timers(struct Actor *body)
{
    s32 period;
    s32 phase;
    s32 half;
    s32 phaseB;

    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        obj_detach_active((struct ActorSprite *)body->sprite);
        if (body->part->hp != 0)
        {
            body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x20);
            body->progress = 0;
            ((struct ActorFlagBits *)&body->flags)->bit5 = 0;
        }
        period = rand_below(20, mt19937_next()) + 70;
        phase = rand_below(period, mt19937_next());
        body->rate = ((rand_below(1, mt19937_next()) + 3) << 8) | (period - phase);
        half = period / 2;
        phaseB = phase - half;
        if (phase < half)
        {
            phaseB = phase + half;
        }
        phase = phaseB;
        body->unk1E = ((rand_below(1, mt19937_next()) + 3) << 8) | (period - phase);
        body->subTimer = rand_below(15, mt19937_next()) + 35;
        body->state = (void (*))wander_step;
    }
}

/* Each frame of the barrage: counts down the shot timers and, when one runs out, launches a projectile
   (art 0x40C4) that flies in from the right at hero A, at hero B or at no one (set_focus_pos_a/b/c),
   pushing the untargeted shot back by 35-49 frames. Once all shots are spent it waits for them to end
   (free_data_done). */
void wander_step(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *shot;
    void (*launch)(struct Actor *body);
    s32 frames;
    s32 delay;
    u16 rawFrames;

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        if ((u8)body->rate != 0)
        {
            body->rate = body->rate - 1;
        }
        else if (body->rate & 0xFF00)
        {
            body->rate = body->rate - 0x100;
            delay = rand_below(20, mt19937_next()) + 70;
            body->rate = delay + body->rate;
            delay = rand_below(15, mt19937_next()) + 35;
            body->subTimer = delay + body->subTimer;
            body->owner = heroA;
            shot = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40C4, (struct PoolObj *)0);
            launch = set_focus_pos_a;
            shot->state = (void (*))launch;
            launch(shot);
        }
        if ((u8)body->unk1E != 0)
        {
            body->unk1E = body->unk1E - 1;
        }
        else if ((s16)body->unk1E & 0xFF00)
        {
            body->unk1E = body->unk1E - 0x100;
            delay = rand_below(20, mt19937_next()) + 70;
            body->unk1E = delay + body->unk1E;
            delay = rand_below(15, mt19937_next()) + 35;
            body->subTimer = delay + body->subTimer;
            body->owner = heroB;
            shot = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40C4, (struct PoolObj *)0);
            launch = set_focus_pos_b;
            shot->state = (void (*))launch;
            launch(shot);
        }
        rawFrames = body->subTimer;
        frames = body->subTimer;
        if (frames != 0)
        {
            body->subTimer = rawFrames - 1;
        }
        else if (body->rate != 0 && (s16)body->unk1E != 0)
        {
            delay = rand_below(15, mt19937_next()) + 35;
            body->subTimer = delay + body->subTimer;
            body->owner = NULL;
            shot = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40C4, (struct PoolObj *)0);
            launch = set_focus_pos_c;
            shot->state = (void (*))launch;
            launch(shot);
        }
        if ((body->rate | (s16)body->unk1E | body->subTimer) == 0)
        {
            body->state = (void (*))free_data_done;
        }
    }
}

/* First state of a barrage shot aimed at hero A (spawned by wander_step): puts the shot 256 px right
 * of the camera (gWorld->focus) at height 120, flies it towards hero A's lane (camera + 224, 92,
 * height 60) when the data has an effect, plays sounds 0x88 and 0x8D (set_slot_value) and goes on to
 * the next leg (fx_only_c). */
void set_focus_pos_a(struct Actor *body)
{
    s32 destX;
    s32 destY;
    s32 startX;
    s32 keepVolume;

    startX = (s16)obj_last_x(gWorld->focus24C) * 0x100 + 0x10000;
    body->posX = startX;
    body->baseX = startX;
    body->posZ = 0x7800;
    body->baseZ = 0x7800;
    body->flags78 = (body->flags78 & 0x1F) | 0x20;
    if (body->part->hp != 0)
    {
        destX = (s16)obj_last_x(gWorld->focus24C) + 0xE0;
        destY = (s16)obj_last_y(gWorld->focus24C) + 0x5C;
        place_targets(body, destX, destY, 0x3C, -1);
        set_motion_start(body, 0x140);
    }
    keepVolume = -1;
    set_slot_value(0x88, keepVolume);
    set_slot_value(0x8D, keepVolume);
    body->state = (void (*))fx_only_c;
}
