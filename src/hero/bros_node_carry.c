/* Bros carrying a node: walking to the partner with it, the input steps that hold and drop it,
 * and the node drop and link. */

#include "global.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_node.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "struct/hero_span.h"
#include "struct/sys.h"
#include "struct/hero_cc_bits.h"
#include "ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_node_carry.h"
#include "system/agb_main.h"
#include "structs.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_parts.h"
#include "hero/body_steps.h"
#include "battle/partner_contact.h"

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit 5: the body's motion has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20

/* HeroBody.rate that takes progress from 0 to 0x4000 in `frames` frames. */
#define HERO_RATE_FRAMES(frames) MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames)

extern struct World *gWorld;
extern u8 *gParty;

u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

/* Start of the hero pair's pose: copies the party's pose value for this pair into its data, shares the
 * partner, animation and frame 0x100 between both heroes and the partner body, clears their counters
 * and motion, schedules the pose task and hands over to hero_a_go_to_partner_random. */
s32 hero_pair_start_pose_done(struct HeroBody *body)
{
    struct HeroData *data;
    struct HeroBody *bodyA;
    struct HeroBody *bodyB;
    struct HeroBody *partner;
    const u8 *anim;
    s32 pose;
    u8 *poseRecord;
    struct World *world;
    u8 **party = &gParty;

    data = body->data;
    pose = data->poseIndex;
    poseRecord = *party - (pose * 60 + 0x3C);
    data->poseValue = *(u16 *)(poseRecord + 0x2A);
    world = gWorld;
    bodyA = &world->slots[HERO_SLOT_A]->body;
    bodyB = &world->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    bodyB->partner = partner;
    bodyA->partner = partner;
    anim = body->anim;
    bodyB->anim = (void *)anim;
    bodyA->anim = (void *)anim;
    partner->unk50 = 0;
    bodyB->unk50 = 0;
    bodyA->unk50 = 0;
    partner->frame = 0x100;
    bodyB->frame = 0x100;
    bodyA->frame = 0x100;
    body->state = hero_a_go_to_partner_random;
    bodyB->count = 0;
    bodyA->count = 0;
    schedule_pose_task((struct Actor *)partner);
    return 1;
}

/* State step: with data flag 0x400 the body's animation speed is randomised to slow (0.4-0.7x),
   with flag 0x800 to fast (1.5-1.8x), in the body's 8.8 rate and its sprite's 4.4 rate. Plays
   sound 0x3F, sends hero A walking to 32 px left of the partner's target (speed 0x300) with its
   walk animation (0x2002, or 0x204F when a pose is set), facing the way it goes, then hands over
   to hero_a_spawn_node. */
void hero_a_go_to_partner_random(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *partner = body->partner;
    s32 tx;
    s32 ty;
    s32 x;
    s32 y;
    struct HeroSprite *sprite;
    s16 *span;
    s32 mirror;

    if ((body->data->flags11E & 0x400) != 0)
    {
        struct HeroSprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 256.0;
        body->frame = (s32)speed;
        roll = rand_below(4, mt19937_next());
        sprite = body->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 16.0;
        sprite->frame = (s32)speed;
    }
    if ((body->data->flags11E & 0x800) != 0)
    {
        struct HeroSprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 256.0;
        body->frame = (s32)speed;
        roll = rand_below(4, mt19937_next());
        sprite = body->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 16.0;
        sprite->frame = (s32)speed;
    }
    set_slot_value(0x3F, -1);
    if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
    {
        tx = partner->targetX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + partner->ofsX - 0x20;
        ty = partner->targetY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + partner->ofsY;
        place_targets((struct Actor *)heroA, x, y, 0, -1);
        set_motion_start((struct Actor *)heroA, 0x300);
    }
    if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
    {
        if (heroA->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)heroA, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)heroA, 0, 0x204F, 0);
        sprite = heroA->sprite;
        mirror = 0;
        span = &heroA->span.a;
        if (!(span[0] < span[1]))
            mirror = 1;
        ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
        ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
    }
    body->state = hero_a_spawn_node;
}

/* Walks hero A (sent off by hero_a_go_to_partner_random) until it arrives; then plays sound 0x157,
 * takes pose 0x2026, spawns object 0x208A as its node and starts a 70-frame window (progress 0 to
 * 0x4000) that hero_a_node_step_with_input runs. */
void hero_a_spawn_node(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *heroA = &hero->body;

    step_motion((struct Actor *)heroA);
    if ((heroA->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x157, -1);
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)heroA, 0, 0x2026, 0);
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 1;
        }
        heroA->node = (struct HeroNode *)spawn_obj_by_id(0x208A, 0, 2, 1);
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            heroA->handle = HERO_RATE_FRAMES(70);
            heroA->progress = 0;
            ((struct HeroFlagBits *)&heroA->flags)->active = 0;
        }
        heroA->unkAE &= 0xFFF;
        body->state = hero_a_node_step_with_input;
    }
}

extern struct Sys gSys;

#define KEY_A 1
#define KEY_B 2


struct WorldModeBits
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

static inline void world_mode_set_bit4(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 1;
}

static inline u32 world_mode_bit3(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~1) != 0;
}

/* Hero A holds a node: moves the node with the sprite, takes the A/B press that drops it on the
   partner, and, once the link flag (0x20) is set, releases the node and hands over to
   hero_a_node_step_with_input_b. */
void hero_a_node_step_with_input(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *body_a;
    struct HeroNode *node;
    s32 progress_end;
    s32 progress_start;
    s32 timer_action;
    void (*next_state)(struct HeroBody *);

    hero = gWorld->slots[HERO_SLOT_A];
    body_a = &hero->body;
    progress_end = 0x4000;
    progress_start = 0;
    state_stack_advance_progress((struct Actor *)body_a);
    node = body_a->node;
    sprite_entry_update((struct SpriteEnt *)node);
    node->x = body_a->sprite->unk0 + 0x14;
    node->y = body_a->sprite->unk2 - 0xE;
    node->z = body_a->sprite->unkE - 1;
    if (hero->body.progress < progress_end)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.unkAE >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, progress_start, progress_end) && (gSys.keys[1].pressed & KEY_A))
        body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x2000;
    if ((body_a->unkAE >> 12) != 0)
        goto after_zero;
    if (step_reached(body_a, progress_end))
    {
        world_mode_set_bit4();
        body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (body_a->progress > progress_end)
        goto after_zero;
    if (!((gSys.keys[1].pressed & KEY_A) || (gSys.keys[1].pressed & (KEY_A | KEY_B))))
        goto after_zero;
    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;
    body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
after_zero:
    timer_action = body_a->unkAE >> 12;
    if (timer_action != 0 && step_in_window(body_a, progress_start, progress_end) && timer_action > 1)
    {
        body_a->unkAE &= 0xFFF;
        next_state = hero_a_release_node;
        body->state = next_state;
        next_state(body);
        return;
    }
    if ((body_a->flags & 0x20) == 0)
        return;
    set_slot_value(0x158, -1);
    {
        struct HeroSprite *spr = (struct HeroSprite *)body_a->node;
        obj_load_record((struct RecObj *)spr, 1, -1, (void (*)(void *, s32))0, 0);
        ((struct HeroSpriteBits *)&spr->flags)->mode = 0;
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        body_a->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x78);
        body_a->progress = 0;
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;
    }
    body_a->unkAE &= 0xFFF;
    body->state = hero_a_node_step_with_input_b;
}

/* Per-frame step of hero A's node: keeps the node on the sprite, sets the timer's drop request
 * (0x1000 once the step is reached, 0x2000 on a button press inside the window), then drops the
 * node (hero_a_drop_node_5f18) on a press in the window, or releases it (hero_a_release_node) when
 * flags 0x20 is set. */
void hero_a_node_step_with_input_b(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *heroBody;
    struct HeroNode *node;
    s32 windowEnd;
    s32 windowStart;
    s32 timerMode;
    void (*fn)(struct HeroBody *);

    hero = gWorld->slots[HERO_SLOT_A];
    heroBody = &hero->body;
    windowEnd = 0x4000;
    windowStart = 0;
    state_stack_advance_progress((struct Actor *)heroBody);
    node = heroBody->node;
    sprite_entry_update((struct SpriteEnt *)node);
    node->x = heroBody->sprite->unk0 + 0x14;
    node->y = heroBody->sprite->unk2 - 0xE;
    node->z = heroBody->sprite->unkE - 1;
    if (hero->body.progress < windowEnd)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.unkAE >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, windowStart, windowEnd) && (gSys.keys[1].pressed & 1))
        heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x2000;
    if ((heroBody->unkAE >> 12) != 0)
        goto after_zero;
    if (step_reached(heroBody, windowEnd))
    {
        world_mode_set_bit4();
        heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (heroBody->progress > windowEnd)
        goto after_zero;
    if (!((gSys.keys[1].pressed & 1) || (gSys.keys[1].pressed & 3)))
        goto after_zero;
    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;
    heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x1000;
after_zero:
    timerMode = heroBody->unkAE >> 12;
    if (timerMode != 0 && step_in_window(heroBody, windowStart, windowEnd) && timerMode > 1)
    {
        heroBody->unkAE &= 0xFFF;
        fn = hero_a_drop_node_5f18;
        body->state = fn;
        fn(body);
        return;
    }
    if (heroBody->flags & 0x20)
        body->state = hero_a_release_node;
}

/* HeroBody.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20
extern const u8 gPartShapeRow02[];

/* Plays sound 0xAD and releases hero A's node object, then starts animation 2 (0x2026) on hero A,
 * lets its progress run for 2 frames and moves on to hero_a_link_partner_6364. */
void hero_a_release_node(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero->body;

    set_slot_value(0xAD, -1); /* plays sound 0xAD */
    obj_release_node((struct SpriteObj *)body_a->node);
    body_a->node = 0;
    if (HERO_MODE_ACTIVE(hero->body.mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 2, 0x2026, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        body_a->handle = HERO_RATE_FRAMES(2);
        body_a->progress = 0;
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;
    }
    body->state = hero_a_link_partner_6364;
}

/* Begin-step state for hero A, once its sprite is flagged (0x8): in step modes 2 and 4 it sets the
 * step rate to 0x4000 / 0xF, resets progress and clears the active flag, then moves on to
 * hero_a_prepare_step_b. */
void hero_a_begin_step_sprite_15_b(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];

    if ((hero->body.sprite->flags & 8) != 0)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xF);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = hero_a_prepare_step_b;
    }
}

/*
 * Hero pair state: steps hero A's progress and, once it has finished, puts an active hero A back to
 * its default action (unmirrored, sprite mode 0), restarts its progress to run out in 2 frames and
 * goes on with hero_a_advance_place_pair_5d20.
 */
void hero_a_prepare_step_b(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero->body;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->handle = HERO_RATE_FRAMES(2);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_a_advance_place_pair_5d20;
    }
}

/*
 * Hero pair state: steps hero A's motion and, once it has finished (flag 0x20), for hero A and
 * then hero B (each only in mode 2 or 4), sends the hero to its data's target position (8.8 fixed
 * point, speed 0x400), sets the standing action (0x2002, or 0x204F when it has a pose), faces it
 * along its span, clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_a_advance_place_pair_5d20(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *heroA = world->slots[HERO_SLOT_A];
    struct HeroBody *bodyA = &heroA->body;
    struct HeroBody *bodyB = &world->slots[HERO_SLOT_B]->body;
    struct HeroData *data;
    u8 *mode;
    struct HeroSprite *sprite;
    s16 *span;
    s32 mirror;
    s32 x;
    s32 y;
    s32 h;
    s32 fixed;

    state_stack_advance_progress((struct Actor *)bodyA);
    if ((bodyA->flags & 0x20) != 0)
    {
        /* hero A */
        if ((heroA->body.mode & 6) == 2 || (heroA->body.mode & 6) == 4)
        {
            data = bodyA->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyA, x, y, h, -1);
            set_motion_start((struct Actor *)bodyA, 0x400);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
            sprite = bodyA->sprite;
            mirror = 0;
            span = &bodyA->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        mode = &bodyA->mode;
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild((struct Actor *)bodyA);
        }

        /* hero B */
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            data = bodyB->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyB, x, y, h, -1);
            set_motion_start((struct Actor *)bodyB, 0x400);
        }
        mode = &bodyB->mode;
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            if (bodyB->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x204F, 0);
            sprite = bodyB->sprite;
            mirror = 0;
            span = &bodyB->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            bodyB->state = 0;
            enter_finish_rebuild((struct Actor *)bodyB);
        }
    }
}

/* Hero pair state: plays sound 0x9C, frees hero A's node object, poses an active hero A
   (pose 1, action 0x2026), restarts its progress to run out in 2 frames and goes on with
   hero_a_link_partner_62f8. */
void hero_a_drop_node_5f18(struct HeroBody *body)
{
    struct Hero *heroA = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *bodyA = &heroA->body;

    set_slot_value(0x9C, -1);
    obj_release_node((struct SpriteObj *)bodyA->node);
    bodyA->node = NULL;
    if (HERO_MODE_ACTIVE(heroA->body.mode))
    {
        sprite_set_action((struct SpriteObj *)bodyA, 1, 0x2026, 0);
        ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        bodyA->handle = HERO_RATE_FRAMES(2);
        bodyA->progress = 0;
        ((struct HeroFlagBits *)&bodyA->flags)->active = 0;
    }
    body->state = hero_a_link_partner_62f8;
}

/* Once hero A's sprite animation has finished (sprite flag 8), restarts hero A's 18-frame progress timer and
 * clears its active flag, if hero A is on the field, then hands over to hero_a_ready_step_6044. */
void hero_a_sprite_step_18_5fcc(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];

    if ((hero->body.sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            hero->body.handle = HERO_RATE_FRAMES(0x12);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = hero_a_ready_step_6044;
    }
}

/* Waits for hero A's progress timer; once it has run out, puts hero A back in its default action
   (unmirrored, sprite mode 0), starts a 2-frame progress timer and goes on with
   hero_a_advance_place_pair_6100, which sends both heroes home. */
void hero_a_ready_step_6044(struct HeroBody *body)
{
    struct Hero *heroA = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *bodyA = &heroA->body;

    state_stack_advance_progress((struct Actor *)bodyA);
    if ((bodyA->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(heroA->body.mode))
        {
            sprite_set_action((struct SpriteObj *)bodyA, 0, 0xFFFFFFFF, 0);
            ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->handle = HERO_RATE_FRAMES(2);
            bodyA->progress = 0;
            ((struct HeroFlagBits *)&bodyA->flags)->active = 0;
        }
        body->state = hero_a_advance_place_pair_6100;
    }
}

/* Advances hero A's motion; once it is done, sends both heroes back to their
   home targets, puts them in their idle pose facing along their span and
   hands each one over to the finish-rebuild state. */
void hero_a_advance_place_pair_6100(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    struct HeroData *data;
    u8 *mode;
    struct HeroSprite *sprite;
    s16 *span;
    s32 mirror;
    s32 home_x;
    s32 home_y;
    s32 home_z;
    s32 fixed;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            /* home position, 24.8 fixed point to whole units (rounding toward zero) */
            data = body_a->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            home_x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            home_y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            home_z = fixed >> 8;
            place_targets((struct Actor *)body_a, home_x, home_y, home_z, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            mirror = 0;
            span = &body_a->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        mode = &body_a->mode;
        if (HERO_MODE_ACTIVE(*mode))
        {
            body_a->state = NULL;
            enter_finish_rebuild((struct Actor *)body_a);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            data = body_b->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            home_x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            home_y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            home_z = fixed >> 8;
            place_targets((struct Actor *)body_b, home_x, home_y, home_z, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        mode = &body_b->mode;
        if (HERO_MODE_ACTIVE(*mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            mirror = 0;
            span = &body_b->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(*mode))
        {
            body_b->state = NULL;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}

/* Hero A's step while it is linked to a partner: once hero A's flag 0x20 is set, clears its cc low bits,
 * resets its scale to 1.0 (0x100), runs the contact action against the partner, counts the hit and moves
 * this body on to hero_a_sprite_step_18_5fcc. */
void hero_a_link_partner_62f8(struct HeroBody *body)
{
    struct HeroBody *hero = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *partner;

    partner = body->partner;
    state_stack_advance_progress((struct Actor *)hero);
    if ((hero->flags & 0x20) != 0)
    {
        ((struct HeroCcBits *)&hero->cc)->low = 0;
        hero->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)hero, (struct PartnerObj *)partner, 0, 0, (s32)(gPartShapeRow02 + 0x7C8));
        hero->count++;
        body->state = hero_a_sprite_step_18_5fcc;
    }
}

/* Once hero A's progress is done, links it to its partner with a contact action, resets its scale and
   counter, and moves this body on to hero_a_begin_step_sprite_15_b. */
void hero_a_link_partner_6364(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *partner;

    partner = body->partner;
    state_stack_advance_progress((struct Actor *)heroA);
    if ((heroA->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        ((struct HeroCcBits *)&heroA->cc)->low = 0;
        heroA->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)heroA, (struct PartnerObj *)partner, 0, 0, (s32)(gPartShapeRow02 + 0x6C8));
        heroA->count++;
        body->state = hero_a_begin_step_sprite_15_b;
    }
}

/* Starts the pose for both heroes of the pair: reads the pose value from the party record, gives the
   partner and both heroes the same animation, partner and frame, and resets their counters. Then it
   hands over to hero_b_pose_to_partner_rand_6464 and schedules the partner's pose task. Returns 1. */
s32 hero_pair_pose_start_63d0(struct HeroBody *body)
{
    struct HeroData *data;
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    const u8 *anim;
    s32 pose;
    u8 *poseRecord;
    struct World *world;
    u8 **party = &gParty;

    data = body->data;
    pose = data->poseIndex;
    poseRecord = *party - (pose * 60 + 0x3C);
    data->poseValue = *(u16 *)(poseRecord + 0x2A);
    world = gWorld;
    heroA = &world->slots[HERO_SLOT_A]->body;
    heroB = &world->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    heroB->partner = partner;
    heroA->partner = partner;
    anim = body->anim;
    heroB->anim = (void *)anim;
    heroA->anim = (void *)anim;
    partner->unk50 = 0;
    heroB->unk50 = 0;
    heroA->unk50 = 0;
    partner->frame = 0x100;
    heroB->frame = 0x100;
    heroA->frame = 0x100;
    body->state = hero_b_pose_to_partner_rand_6464;
    heroB->count = 0;
    heroA->count = 0;
    schedule_pose_task((struct Actor *)partner);
    return 1;
}

/* State step (hero B's twin of hero_a_go_to_partner_random): with data flag 0x400 the body's
   animation speed is randomised to slow (0.4-0.7x), with flag 0x800 to fast (1.5-1.8x), in the
   body's 8.8 rate and its sprite's 4.4 rate. Plays sound 0x3F, sends hero B walking to 32 px left
   of the partner's target (speed 0x300) with its walk animation (0x2002, or 0x204F when a pose is
   set), facing the way it goes, then hands over to hero_b_spawn_node_66c8. */
void hero_b_pose_to_partner_rand_6464(struct HeroBody *body)
{
    struct HeroBody *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->partner;
    s32 tx;
    s32 ty;
    s32 x;
    s32 y;
    struct HeroSprite *sprite;
    s16 *span;
    s32 mirror;

    if ((body->data->flags11E & 0x400) != 0)
    {
        struct HeroSprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 256.0;
        body->frame = (s32)speed;
        roll = rand_below(4, mt19937_next());
        sprite = body->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 16.0;
        sprite->frame = (s32)speed;
    }
    if ((body->data->flags11E & 0x800) != 0)
    {
        struct HeroSprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 256.0;
        body->frame = (s32)speed;
        roll = rand_below(4, mt19937_next());
        sprite = body->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 16.0;
        sprite->frame = (s32)speed;
    }
    set_slot_value(0x3F, -1);
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        tx = partner->targetX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + partner->ofsX - 0x20;
        ty = partner->targetY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + partner->ofsY;
        place_targets((struct Actor *)heroB, x, y, 0, -1);
        set_motion_start((struct Actor *)heroB, 0x300);
    }
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        if (heroB->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)heroB, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)heroB, 0, 0x204F, 0);
        sprite = heroB->sprite;
        mirror = 0;
        span = &heroB->span.a;
        if (!(span[0] < span[1]))
            mirror = 1;
        ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
        ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 0;
    }
    body->state = hero_b_spawn_node_66c8;
}

/* Hero B's twin of hero_a_spawn_node: walks hero B (sent off by hero_b_pose_to_partner_rand_6464)
 * until it arrives; then plays sound 0x87, takes pose 0x2055, spawns object 0x208B as its node and
 * starts an 82-frame window (progress 0 to 0x4000) that hero_b_node_input_step_67a8 runs. */
void hero_b_spawn_node_66c8(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *heroB = &hero->body;

    step_motion((struct Actor *)heroB);
    if ((heroB->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x87, -1);
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)heroB, 0, 0x2055, 0);
            ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 1;
        }
        heroB->node = (struct HeroNode *)spawn_obj_by_id(0x208B, 0, 2, 1);
        if (HERO_MODE_ACTIVE(heroB->mode))
        {
            heroB->handle = HERO_RATE_FRAMES(82);
            heroB->progress = 0;
            ((struct HeroFlagBits *)&heroB->flags)->active = 0;
        }
        heroB->unkAE &= 0xFFF;
        body->state = hero_b_node_input_step_67a8;
    }
}

static inline void world_mode_bits_set_2(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 2;
}

/*
 * Hero B holds a node: moves the node with the sprite, takes the B press (or A/B) that drops it on the
 * partner, and, once the link flag (0x20) is set, releases the node and hands over to
 * hero_b_node_input_step_b_6a3c.
 */
void hero_b_node_input_step_67a8(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *heroBody;
    struct HeroNode *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerMode;
    void (*nextState)(struct HeroBody *);

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    progressEnd = 0x4000;
    progressStart = 0;
    state_stack_advance_progress((struct Actor *)heroBody);
    node = heroBody->node;
    sprite_entry_update((struct SpriteEnt *)node);
    node->x = heroBody->sprite->unk0 + 0x14;
    node->y = heroBody->sprite->unk2 - 0xE;
    node->z = heroBody->sprite->unkE - 1;
    if (hero->body.progress < progressEnd)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.unkAE >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, progressStart, progressEnd) && (gSys.keys[1].pressed & KEY_B))
        heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x2000;
    if ((heroBody->unkAE >> 12) != 0)
        goto after_zero;
    if (step_reached(heroBody, progressEnd))
    {
        world_mode_bits_set_2();
        heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (heroBody->progress > progressEnd)
        goto after_zero;
    if (!(gSys.keys[1].pressed & (KEY_A | KEY_B)))
        goto after_zero;
    world_mode_bits_set_2();
    if ((((u32)gWorld->modeByte << 28) >> 30 & ~2) != 0)
        goto after_zero;
    heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x1000;
after_zero:
    timerMode = heroBody->unkAE >> 12;
    if (timerMode != 0 && step_in_window(heroBody, progressStart, progressEnd) && timerMode > 1)
    {
        heroBody->unkAE &= 0xFFF;
        nextState = hero_b_drop_node_6c40;
        body->state = nextState;
        nextState(body);
        return;
    }
    if ((heroBody->flags & 0x20) == 0)
        return;
    set_slot_value(0x156, -1);
    {
        struct HeroNode *rec = heroBody->node;

        obj_load_record((struct RecObj *)rec, 1, -1, (void (*)(void *, s32))0, 0);
        ((struct HeroSpriteBits *)&((struct HeroSprite *)rec)->flags)->mode = 0;
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        heroBody->handle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 0x78);
        heroBody->progress = 0;
        ((struct HeroFlagBits *)&heroBody->flags)->active = 0;
    }
    heroBody->unkAE &= 0xFFF;
    body->state = hero_b_node_input_step_b_6a3c;
}

/*
 * Hero B's per-frame input step. Moves the hero's body along its progress and places its node at the sprite.
 * Pressing the 2 key during the first window starts the timer's first mode (0x2000); reaching the end of the
 * progress, or a pressed key 1 or 3 while the world is in mode 0, sets the timer's second mode (0x1000).
 * A timer mode above 1 inside the window ends the step by dropping the node, and a flagged body is dropped
 * by the other handler.
 */
void hero_b_node_input_step_b_6a3c(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *heroBody;
    struct HeroNode *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerMode;
    void (*fn)(struct HeroBody *);

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    progressEnd = 0x4000;
    progressStart = 0;
    state_stack_advance_progress((struct Actor *)heroBody);
    node = heroBody->node;
    sprite_entry_update((struct SpriteEnt *)node);
    node->x = heroBody->sprite->unk0 + 0x14;
    node->y = heroBody->sprite->unk2 - 0xE;
    node->z = heroBody->sprite->unkE - 1;
    if (hero->body.progress < progressEnd)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.unkAE >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, progressStart, progressEnd) && (gSys.keys[1].pressed & 2))
        heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x2000;
    if ((heroBody->unkAE >> 12) != 0)
        goto after_zero;
    if (step_reached(heroBody, progressEnd))
    {
        world_mode_bits_set_2();
        heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (heroBody->progress > progressEnd)
        goto after_zero;
    if (!(gSys.keys[1].pressed & 3))
        goto after_zero;
    world_mode_bits_set_2();
    if ((((u32)gWorld->modeByte << 28) >> 30 & ~2) != 0)
        goto after_zero;
    heroBody->unkAE = (heroBody->unkAE & 0xFFF) | 0x1000;
after_zero:
    timerMode = heroBody->unkAE >> 12;
    if (timerMode != 0 && step_in_window(heroBody, progressStart, progressEnd) && timerMode > 1)
    {
        heroBody->unkAE &= 0xFFF;
        fn = hero_b_drop_node_702c;
        body->state = fn;
        fn(body);
        return;
    }
    if (heroBody->flags & 0x20)
        body->state = hero_b_drop_node_6c40;
}

/* sprite_set_action arguments for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F


/* Hero pair state: stops songs 0x87 and 0x156, plays sound 0x9B (set_slot_value) and releases the
   node hero B carries. While B is active it gets action 2 of 0x2055 with sprite mode 1, and its
   progress restarts to run over 8 frames (rate 0x4000 / 8); then waits in
   hero_b_active_link_to_partner_alt. */
void hero_b_drop_node_6c40(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *heroB = &hero->body;

    sound_stop_song(0x87);
    sound_stop_song(0x156);
    set_slot_value(0x9B, -1);
    obj_release_node((struct SpriteObj *)heroB->node);
    heroB->node = 0;
    if (HERO_MODE_ACTIVE(hero->body.mode))
    {
        sprite_set_action((struct SpriteObj *)heroB, 2, 0x2055, 0);
        ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(heroB->mode))
    {
        heroB->handle = HERO_RATE_FRAMES(8);
        heroB->progress = 0;
        ((struct HeroFlagBits *)&heroB->flags)->active = 0;
    }
    body->state = hero_b_active_link_to_partner_alt;
}

/*
 * State step for hero B, once its sprite's flag 8 is set: if the hero is on the field (mode bits 1-2
 * are 2 or 4), resets its step rate to 0x4000 / 15 and its progress to 0, and clears its active flag.
 * Then goes on to hero_b_ready_step_6d78.
 */
void hero_b_sprite_step_15_6d00(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];

    if ((hero->body.sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            hero->body.handle = HERO_RATE_FRAMES(0xF);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = hero_b_ready_step_6d78;
    }
}

/* Advances hero B's state-stack progress. When it is done, hero B (while active) takes action 0
   unflipped and starts a new progress over 2 frames (rate 0x4000 / 2); the state goes on with
   hero_b_gate_place_pair_6e34. */
void hero_b_ready_step_6d78(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero->body;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((body_b->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0xFFFFFFFF, 0);
            ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->handle = HERO_RATE_FRAMES(2);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = hero_b_gate_place_pair_6e34;
    }
}

/*
 * Hero pair state: steps hero B's motion and, once it has finished, sends hero A and then hero B
 * (each only while active) to the rest position in its data (8.8 fixed point, speed 0x400), gives it
 * the standing action, faces it along its move, clears its sprite mode and hands it to
 * enter_finish_rebuild.
 */
void hero_b_gate_place_pair_6e34(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *heroA = world->slots[HERO_SLOT_A];
    struct HeroBody *bodyA = &heroA->body;
    struct HeroBody *bodyB = &world->slots[HERO_SLOT_B]->body;
    struct HeroData *data;
    u8 *mode;
    struct HeroSprite *sprite;
    s16 *span;
    s32 mirror;
    s32 x;
    s32 y;
    s32 h;
    s32 fixed;

    state_stack_advance_progress((struct Actor *)bodyB);
    if ((bodyB->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        /* hero A */
        if (HERO_MODE_ACTIVE(heroA->body.mode))
        {
            data = bodyA->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyA, x, y, h, -1);
            set_motion_start((struct Actor *)bodyA, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND_POSED, 0);
            /* face left unless the move goes right (spanA = start x, spanB = target x) */
            sprite = bodyA->sprite;
            mirror = 0;
            span = &bodyA->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        mode = &bodyA->mode;
        if (HERO_MODE_ACTIVE(*mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild((struct Actor *)bodyA);
        }

        /* hero B */
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            data = bodyB->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyB, x, y, h, -1);
            set_motion_start((struct Actor *)bodyB, 0x400);
        }
        mode = &bodyB->mode;
        if (HERO_MODE_ACTIVE(*mode))
        {
            if (bodyB->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND_POSED, 0);
            sprite = bodyB->sprite;
            mirror = 0;
            span = &bodyB->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(*mode))
        {
            bodyB->state = 0;
            enter_finish_rebuild((struct Actor *)bodyB);
        }
    }
}

/* Hero pair state: stops song 0x156, plays sound 0x9A and releases the node hero B carries. While
   B is active it gets action 1 of 0x2055 with sprite mode 1, and its progress restarts to run out in
   one frame (rate 0x4000 / 1); then waits in hero_b_active_link_to_partner. */
void hero_b_drop_node_702c(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *heroB = &hero->body;

    sound_stop_song(0x156);
    set_slot_value(0x9A, -1);
    obj_release_node((struct SpriteObj *)heroB->node);
    heroB->node = NULL;
    if (HERO_MODE_ACTIVE(hero->body.mode))
    {
        sprite_set_action((struct SpriteObj *)heroB, 1, 0x2055, 0);
        ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(heroB->mode))
    {
        heroB->handle = HERO_RATE_FRAMES(1);
        heroB->progress = 0;
        ((struct HeroFlagBits *)&heroB->flags)->active = 0;
    }
    body->state = hero_b_active_link_to_partner;
}

/* Waits for hero B's sprite flag 8, then (if B is active) runs its ready timer over 18 frames
   and hands the body on to hero_b_ready_step_7160. */
void hero_b_sprite_step_18_70e8(struct HeroBody *body)
{
    struct Hero *heroB = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *bodyB = &heroB->body;

    if ((bodyB->sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->handle = HERO_RATE_FRAMES(0x12);
            bodyB->progress = 0;
            ((struct HeroFlagBits *)&bodyB->flags)->active = 0;
        }
        body->state = hero_b_ready_step_7160;
    }
}

/* Waits for hero B's progress timer; once it has run out, puts hero B back in its default action
   (unmirrored, sprite mode 0), starts a 2-frame progress timer and goes on with
   hero_pair_place_finish_on_b_active, which sends both heroes home. */
void hero_b_ready_step_7160(struct HeroBody *body)
{
    struct Hero *heroB = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *bodyB = &heroB->body;

    state_stack_advance_progress((struct Actor *)bodyB);
    if ((bodyB->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(heroB->body.mode))
        {
            sprite_set_action((struct SpriteObj *)bodyB, 0, 0xFFFFFFFF, 0);
            ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->handle = HERO_RATE_FRAMES(2);
            bodyB->progress = 0;
            ((struct HeroFlagBits *)&bodyB->flags)->active = 0;
        }
        body->state = hero_pair_place_finish_on_b_active;
    }
}

/*
 * Hero pair state: steps hero B's motion and, once it has finished (flag 0x20), for hero A and
 * then hero B (each only in mode 2 or 4), sends the hero to its data's target position (8.8 fixed
 * point, speed 0x400), sets the standing action (0x2002, or 0x204F when it has a pose), faces it
 * along its span, clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_pair_place_finish_on_b_active(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *heroA = world->slots[HERO_SLOT_A];
    struct HeroBody *bodyA = &heroA->body;
    struct HeroBody *bodyB = &world->slots[HERO_SLOT_B]->body;
    struct HeroData *data;
    u8 *mode;
    struct HeroSprite *sprite;
    s16 *span;
    s32 mirror;
    s32 x;
    s32 y;
    s32 h;
    s32 fixed;

    state_stack_advance_progress((struct Actor *)bodyB);
    if ((bodyB->flags & 0x20) != 0)
    {
        /* hero A */
        if (HERO_MODE_ACTIVE(heroA->body.mode))
        {
            data = bodyA->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyA, x, y, h, -1);
            set_motion_start((struct Actor *)bodyA, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND_POSED, 0);
            sprite = bodyA->sprite;
            mirror = 0;
            span = &bodyA->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        mode = &bodyA->mode;
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild((struct Actor *)bodyA);
        }

        /* hero B */
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            data = bodyB->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyB, x, y, h, -1);
            set_motion_start((struct Actor *)bodyB, 0x400);
        }
        mode = &bodyB->mode;
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            if (bodyB->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND_POSED, 0);
            sprite = bodyB->sprite;
            mirror = 0;
            span = &bodyB->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            bodyB->state = 0;
            enter_finish_rebuild((struct Actor *)bodyB);
        }
    }
}

/* Hero A's body state: advances hero B's progress; once B's progress has run out
   (HERO_FLAG_PROGRESS_DONE), clears B's cc, resets its scale to 1.0, runs the contact action with the
   partner, counts the link and hands the body to hero_b_sprite_step_18_70e8. */
void hero_b_active_link_to_partner(struct HeroBody *body)
{
    struct HeroBody *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner;

    partner = body->partner;
    state_stack_advance_progress((struct Actor *)heroB);
    if ((heroB->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        ((struct HeroCcBits *)&heroB->cc)->low = 0;
        heroB->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)heroB, (struct PartnerObj *)partner, 0, 0, 0x08018105);
        heroB->count++;
        body->state = hero_b_sprite_step_18_70e8;
    }
}

/* Hero B's step while it is linked to a partner: once hero B's flag 0x20 is set, clears its cc low bits,
 * resets its scale to 1.0 (0x100), runs the contact action against the partner with the ROM record at
 * 0x08018005, counts the hit and moves this body on to hero_b_sprite_step_15_6d00. */
void hero_b_active_link_to_partner_alt(struct HeroBody *body)
{
    struct HeroBody *hero = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner;

    partner = body->partner;
    state_stack_advance_progress((struct Actor *)hero);
    if ((hero->flags & 0x20) != 0)
    {
        ((struct HeroCcBits *)&hero->cc)->low = 0;
        hero->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)hero, (struct PartnerObj *)partner, 0, 0, 0x08018005);
        hero->count++;
        body->state = hero_b_sprite_step_15_6d00;
    }
}
