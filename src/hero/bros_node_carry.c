/* Bros carrying a node: walking to the partner with it, the input steps that hold and drop it,
 * and the node drop and link. */

#include "global.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/hero_node.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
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
#include "hero/world_mode.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"

/* Start of the hero pair's pose: copies the party's pose value for this pair into its data, shares the
 * partner, animation and frame 0x100 between both heroes and the partner body, clears their counters
 * and motion, schedules the pose task and hands over to hero_a_go_to_partner_random. */
s32 hero_pair_start_pose_done(struct Actor *body)
{
    struct ActorPart *data;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct Actor *partner;
    const u8 *anim;
    s32 pose;
    struct BroStats *poseRecord;
    struct World *world;
    struct Party **party = &gParty;

    data = body->part;
    pose = data->id;
    poseRecord = (*party)->bros - (pose + 1);
    data->damageScale = poseRecord->unk2A;
    world = gWorld;
    bodyA = &world->slots[HERO_SLOT_A]->body;
    bodyB = &world->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    bodyB->owner = partner;
    bodyA->owner = partner;
    anim = body->anim;
    bodyB->anim = anim;
    bodyA->anim = anim;
    partner->savedState = NULL;
    bodyB->savedState = NULL;
    bodyA->savedState = NULL;
    partner->motionSpeed = 0x100;
    bodyB->motionSpeed = 0x100;
    bodyA->motionSpeed = 0x100;
    body->state = hero_a_go_to_partner_random;
    bodyB->count = 0;
    bodyA->count = 0;
    schedule_pose_task(partner);
    return 1;
}

/* State step: with data flag 0x400 the body's animation speed is randomised to slow (0.4-0.7x),
   with flag 0x800 to fast (1.5-1.8x), in the body's 8.8 rate and its sprite's 4.4 rate. Plays
   sound 0x3F, sends hero A walking to 32 px left of the partner's target (speed 0x300) with its
   walk animation (0x2002, or 0x204F when a pose is set), facing the way it goes, then hands over
   to hero_a_spawn_node. */
void hero_a_go_to_partner_random(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *partner = body->owner;
    s32 tx;
    s32 ty;
    s32 x;

    if ((body->part->status & 0x400) != 0)
    {
        struct Sprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 256.0;
        body->motionSpeed = speed;
        roll = rand_below(4, mt19937_next());
        sprite = body->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 16.0;
        sprite->animSpeed = speed;
    }
    if ((body->part->status & 0x800) != 0)
    {
        struct Sprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 256.0;
        body->motionSpeed = speed;
        roll = rand_below(4, mt19937_next());
        sprite = body->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 16.0;
        sprite->animSpeed = speed;
    }
    set_slot_value(0x3F, -1);
    if (ACTOR_ACTIVE(heroA))
    {
        tx = partner->baseX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + partner->ofsX - 0x20;
        ty = partner->baseY;
        if (ty < 0)
            ty += 0xFF;
        place_targets(heroA, x, (ty >> 8) + partner->ofsY, 0, -1);
        set_motion_start(heroA, 0x300);
    }
    if (ACTOR_ACTIVE(heroA))
    {
        HERO_REST_POSE(heroA);
    }
    body->state = hero_a_spawn_node;
}

/* Walks hero A (sent off by hero_a_go_to_partner_random) until it arrives; then plays sound 0x157,
 * takes pose 0x2026, spawns object 0x208A as its node and starts a 70-frame window (progress 0 to
 * 0x4000) that hero_a_node_step_with_input runs. */
void hero_a_spawn_node(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *heroA = &hero->body;

    step_motion(heroA);
    if ((heroA->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        set_slot_value(0x157, -1);
        if (ACTOR_ACTIVE(&hero->body))
        {
            sprite_set_action(heroA, 0, 0x2026, 0);
            heroA->sprite->flags.bits.mode = 1;
        }
        heroA->link.heroNode = (struct HeroNode *)spawn_obj_by_id(0x208A, 0, 2, 1);
        if (ACTOR_ACTIVE(heroA))
        {
            START_PATH(heroA, 70);
        }
        SET_TIMING_RESULT(heroA, TIMING_PENDING);
        body->state = hero_a_node_step_with_input;
    }
}

/* Hero A holds a node: moves the node with the sprite, takes the A/B press that drops it on the
   partner, and, once the link flag (0x20) is set, releases the node and hands over to
   hero_a_node_step_with_input_b. */
void hero_a_node_step_with_input(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *body_a;
    struct HeroNode *node;
    s32 progress_end;
    s32 progress_start;
    s32 timer_action;
    void (*next_state)(struct Actor *);

    hero = gWorld->slots[HERO_SLOT_A];
    body_a = &hero->body;
    progress_end = 0x4000;
    progress_start = 0;
    state_stack_advance_progress(body_a);
    node = body_a->link.heroNode;
    sprite_entry_update((struct Sprite *)node);
    node->x = body_a->sprite->x + 0x14;
    node->y = body_a->sprite->y - 0xE;
    node->z = body_a->sprite->depth - 1;
    if (hero->body.progress < progress_end)
        hero->body.flags.bits.absTarget = 0;
    if (TIMING_RESULT(&hero->body) != TIMING_PENDING)
        goto after_zero;
    if (step_in_window(&hero->body, progress_start, progress_end) && (gSys.keys[1].pressed & A_BUTTON))
        SET_TIMING_RESULT(body_a, TIMING_HIT);
    if (TIMING_RESULT(body_a) != TIMING_PENDING)
        goto after_zero;
    if (step_reached(body_a, progress_end))
    {
        world_mode_set_bit4();
        SET_TIMING_RESULT(body_a, TIMING_MISSED);
        goto after_zero;
    }
    if (body_a->progress > progress_end)
        goto after_zero;
    if (!((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON))))
        goto after_zero;
    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;
    SET_TIMING_RESULT(body_a, TIMING_MISSED);
after_zero:
    timer_action = TIMING_RESULT(body_a);
    if (timer_action != TIMING_PENDING && step_in_window(body_a, progress_start, progress_end) &&
        timer_action > TIMING_MISSED)
    {
        SET_TIMING_RESULT(body_a, TIMING_PENDING);
        next_state = hero_a_release_node;
        body->state = next_state;
        next_state(body);
        return;
    }
    if ((body_a->flags.byte & ACTOR_MOTION_DONE) == 0)
        return;
    set_slot_value(0x158, -1);
    {
        struct Sprite *spr = (struct Sprite *)body_a->link.heroNode;
        obj_load_record(spr, 1, -1, NULL, 0);
        spr->flags.bits.mode = 0;
    }
    if (ACTOR_ACTIVE(body_a))
    {
        START_PATH(body_a, 0x78);
    }
    SET_TIMING_RESULT(body_a, TIMING_PENDING);
    body->state = hero_a_node_step_with_input_b;
}

/* Per-frame step of hero A's node: keeps the node on the sprite, sets the timer's drop request
 * (0x1000 once the step is reached, 0x2000 on a button press inside the window), then drops the
 * node (hero_a_drop_node_5f18) on a press in the window, or releases it (hero_a_release_node) when
 * flags 0x20 is set. */
void hero_a_node_step_with_input_b(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    struct HeroNode *node;
    s32 windowEnd;
    s32 windowStart;
    s32 timerMode;
    void (*fn)(struct Actor *);

    hero = gWorld->slots[HERO_SLOT_A];
    heroBody = &hero->body;
    windowEnd = PATH_END;
    windowStart = 0;
    state_stack_advance_progress(heroBody);
    node = heroBody->link.heroNode;
    sprite_entry_update((struct Sprite *)node);
    node->x = heroBody->sprite->x + 0x14;
    node->y = heroBody->sprite->y - 0xE;
    node->z = heroBody->sprite->depth - 1;
    if (hero->body.progress < windowEnd)
        hero->body.flags.bits.absTarget = 0;
    if (TIMING_RESULT(&hero->body) != TIMING_PENDING)
        goto after_zero;
    if (step_in_window(&hero->body, windowStart, windowEnd) && (gSys.keys[1].pressed & 1))
        SET_TIMING_RESULT(heroBody, TIMING_HIT);
    if (TIMING_RESULT(heroBody) != TIMING_PENDING)
        goto after_zero;
    if (step_reached(heroBody, windowEnd))
    {
        world_mode_set_bit4();
        SET_TIMING_RESULT(heroBody, TIMING_MISSED);
        goto after_zero;
    }
    if (heroBody->progress > windowEnd)
        goto after_zero;
    if (!((gSys.keys[1].pressed & 1) || (gSys.keys[1].pressed & 3)))
        goto after_zero;
    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;
    SET_TIMING_RESULT(heroBody, TIMING_MISSED);
after_zero:
    timerMode = TIMING_RESULT(heroBody);
    if (timerMode != TIMING_PENDING && step_in_window(heroBody, windowStart, windowEnd) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(heroBody, TIMING_PENDING);
        fn = hero_a_drop_node_5f18;
        body->state = fn;
        fn(body);
        return;
    }
    if (heroBody->flags.byte & ACTOR_MOTION_DONE)
        body->state = hero_a_release_node;
}

extern const u8 gPartShapeRow02[];

/* Plays sound 0xAD and releases hero A's node object, then starts animation 2 (0x2026) on hero A,
 * lets its progress run for 2 frames and moves on to hero_a_link_partner_6364. */
void hero_a_release_node(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;

    set_slot_value(0xAD, -1); /* plays sound 0xAD */
    obj_release_node((struct Sprite *)body_a->link.heroNode);
    body_a->link.heroNode = NULL;
    if (ACTOR_ACTIVE(&hero->body))
    {
        sprite_set_action(body_a, 2, 0x2026, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    if (ACTOR_ACTIVE(body_a))
    {
        START_PATH(body_a, 2);
    }
    body->state = hero_a_link_partner_6364;
}

/* Begin-step state for hero A, once its sprite is flagged (0x8): in step modes 2 and 4 it sets the
 * step rate to 0x4000 / 0xF, resets progress and clears the active flag, then moves on to
 * hero_a_prepare_step_b. */
void hero_a_begin_step_sprite_15_b(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];

    if (hero->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&hero->body))
        {
            START_PATH(&hero->body, 0xF);
        }
        body->state = hero_a_prepare_step_b;
    }
}

/*
 * Hero pair state: steps hero A's progress and, once it has finished, puts an active hero A back to
 * its default action (unmirrored, sprite mode 0), restarts its progress to run out in 2 frames and
 * goes on with hero_a_advance_place_pair_5d20.
 */
void hero_a_prepare_step_b(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;

    state_stack_advance_progress(body_a);
    if ((body_a->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        if (ACTOR_ACTIVE(&hero->body))
        {
            sprite_set_action(body_a, 0, -1, 0);
            body_a->sprite->oam.bits.flipX = 0;
            body_a->sprite->flags.bits.mode = 0;
        }
        if (ACTOR_ACTIVE(body_a))
        {
            START_PATH(body_a, 2);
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
void hero_a_advance_place_pair_5d20(struct Actor *body)
{
    struct World *world = gWorld;
    struct ActorPart *heroA = world->slots[HERO_SLOT_A];
    struct Actor *bodyA = &heroA->body;
    struct Actor *bodyB = &world->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    u8 *mode;
    s32 x;

    state_stack_advance_progress(bodyA);
    if ((bodyA->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        /* hero A */
        if (ACTOR_ACTIVE(&heroA->body))
        {
            HERO_WALK_HOME(bodyA, 0x400);
        }
        if (ACTOR_ACTIVE(bodyA))
        {
            HERO_REST_POSE(bodyA);
        }
        if (ACTOR_ACTIVE(bodyA))
        {
            HERO_END_ACTION(bodyA);
        }

        /* hero B */
        if (ACTOR_ACTIVE(bodyB))
        {
            data = bodyB->part;
            x = data->homeX / 0x100;
            place_targets(bodyB, x, data->homeY / 0x100, data->homeZ / 0x100, -1);
            set_motion_start(bodyB, 0x400);
        }
        mode = &bodyB->mode.byte;
        if (MODE_IS_ACTIVE(*mode))
        {
            HERO_REST_POSE(bodyB);
        }
        if (MODE_IS_ACTIVE(*mode))
        {
            HERO_END_ACTION(bodyB);
        }
    }
}

/* Hero pair state: plays sound 0x9C, frees hero A's node object, poses an active hero A
   (pose 1, action 0x2026), restarts its progress to run out in 2 frames and goes on with
   hero_a_link_partner_62f8. */
void hero_a_drop_node_5f18(struct Actor *body)
{
    struct ActorPart *heroA = gWorld->slots[HERO_SLOT_A];
    struct Actor *bodyA = &heroA->body;

    set_slot_value(0x9C, -1);
    obj_release_node((struct Sprite *)bodyA->link.heroNode);
    bodyA->link.heroNode = NULL;
    if (ACTOR_ACTIVE(&heroA->body))
    {
        sprite_set_action(bodyA, 1, 0x2026, 0);
        bodyA->sprite->flags.bits.mode = 1;
    }
    if (ACTOR_ACTIVE(bodyA))
    {
        START_PATH(bodyA, 2);
    }
    body->state = hero_a_link_partner_62f8;
}

/* Once hero A's sprite animation has finished (sprite flag 8), restarts hero A's 18-frame progress timer and
 * clears its active flag, if hero A is on the field, then hands over to hero_a_ready_step_6044. */
void hero_a_sprite_step_18_5fcc(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];

    if (hero->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&hero->body))
        {
            START_PATH(&hero->body, 0x12);
        }
        body->state = hero_a_ready_step_6044;
    }
}

/* Waits for hero A's progress timer; once it has run out, puts hero A back in its default action
   (unmirrored, sprite mode 0), starts a 2-frame progress timer and goes on with
   hero_a_advance_place_pair_6100, which sends both heroes home. */
void hero_a_ready_step_6044(struct Actor *body)
{
    struct ActorPart *heroA = gWorld->slots[HERO_SLOT_A];
    struct Actor *bodyA = &heroA->body;

    state_stack_advance_progress(bodyA);
    if ((bodyA->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        if (ACTOR_ACTIVE(&heroA->body))
        {
            sprite_set_action(bodyA, 0, 0xFFFFFFFF, 0);
            bodyA->sprite->oam.bits.flipX = 0;
            bodyA->sprite->flags.bits.mode = 0;
        }
        if (ACTOR_ACTIVE(bodyA))
        {
            START_PATH(bodyA, 2);
        }
        body->state = hero_a_advance_place_pair_6100;
    }
}

/* Advances hero A's motion; once it is done, sends both heroes back to their
   home targets, puts them in their idle pose facing along their span and
   hands each one over to the finish-rebuild state. */
void hero_a_advance_place_pair_6100(struct Actor *body)
{
    struct World *world = gWorld;
    struct ActorPart *hero_a = world->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    u8 *mode;
    s32 home_x;

    state_stack_advance_progress(body_a);
    if ((body_a->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        if (ACTOR_ACTIVE(&hero_a->body))
        {
            /* home position, 24.8 fixed point to whole units (rounding toward zero) */
            HERO_WALK_HOME(body_a, 0x400);
        }
        if (ACTOR_ACTIVE(body_a))
        {
            HERO_REST_POSE(body_a);
        }
        if (ACTOR_ACTIVE(body_a))
        {
            HERO_END_ACTION(body_a);
        }
        if (ACTOR_ACTIVE(body_b))
        {
            data = body_b->part;
            home_x = data->homeX / 0x100;
            place_targets(body_b, home_x, data->homeY / 0x100, data->homeZ / 0x100, -1);
            set_motion_start(body_b, 0x400);
        }
        mode = &body_b->mode.byte;
        if (MODE_IS_ACTIVE(*mode))
        {
            HERO_REST_POSE(body_b);
        }
        if (MODE_IS_ACTIVE(*mode))
        {
            HERO_END_ACTION(body_b);
        }
    }
}

/* Hero A's step while it is linked to a partner: once hero A's flag 0x20 is set, clears its cc low bits,
 * resets its scale to 1.0 (0x100), runs the contact action against the partner, counts the hit and moves
 * this body on to hero_a_sprite_step_18_5fcc. */
void hero_a_link_partner_62f8(struct Actor *body)
{
    struct Actor *hero = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *partner;

    partner = body->owner;
    state_stack_advance_progress(hero);
    if ((hero->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        hero->cc.bits.low = 0;
        hero->scale = 0x100;
        resolve_contact_action(hero, partner, 0, 0, (s32)(gPartShapeRow02 + 0x7C8));
        hero->count++;
        body->state = hero_a_sprite_step_18_5fcc;
    }
}

/* Once hero A's progress is done, links it to its partner with a contact action, resets its scale and
   counter, and moves this body on to hero_a_begin_step_sprite_15_b. */
void hero_a_link_partner_6364(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *partner;

    partner = body->owner;
    state_stack_advance_progress(heroA);
    if ((heroA->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        heroA->cc.bits.low = 0;
        heroA->scale = 0x100;
        resolve_contact_action(heroA, partner, 0, 0, (s32)(gPartShapeRow02 + 0x6C8));
        heroA->count++;
        body->state = hero_a_begin_step_sprite_15_b;
    }
}

/* Starts the pose for both heroes of the pair: reads the pose value from the party record, gives the
   partner and both heroes the same animation, partner and frame, and resets their counters. Then it
   hands over to hero_b_pose_to_partner_rand_6464 and schedules the partner's pose task. Returns 1. */
s32 hero_pair_pose_start_63d0(struct Actor *body)
{
    struct ActorPart *data;
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    const u8 *anim;
    s32 pose;
    struct BroStats *poseRecord;
    struct World *world;
    struct Party **party = &gParty;

    data = body->part;
    pose = data->id;
    poseRecord = (*party)->bros - (pose + 1);
    data->damageScale = poseRecord->unk2A;
    world = gWorld;
    heroA = &world->slots[HERO_SLOT_A]->body;
    heroB = &world->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    heroB->owner = partner;
    heroA->owner = partner;
    anim = body->anim;
    heroB->anim = anim;
    heroA->anim = anim;
    partner->savedState = NULL;
    heroB->savedState = NULL;
    heroA->savedState = NULL;
    partner->motionSpeed = 0x100;
    heroB->motionSpeed = 0x100;
    heroA->motionSpeed = 0x100;
    body->state = hero_b_pose_to_partner_rand_6464;
    heroB->count = 0;
    heroA->count = 0;
    schedule_pose_task(partner);
    return 1;
}

/* State step (hero B's twin of hero_a_go_to_partner_random): with data flag 0x400 the body's
   animation speed is randomised to slow (0.4-0.7x), with flag 0x800 to fast (1.5-1.8x), in the
   body's 8.8 rate and its sprite's 4.4 rate. Plays sound 0x3F, sends hero B walking to 32 px left
   of the partner's target (speed 0x300) with its walk animation (0x2002, or 0x204F when a pose is
   set), facing the way it goes, then hands over to hero_b_spawn_node_66c8. */
void hero_b_pose_to_partner_rand_6464(struct Actor *body)
{
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;
    s32 tx;
    s32 ty;
    s32 x;
    s32 y;

    if ((body->part->status & 0x400) != 0)
    {
        struct Sprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 256.0;
        body->motionSpeed = speed;
        roll = rand_below(4, mt19937_next());
        sprite = body->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 16.0;
        sprite->animSpeed = speed;
    }
    if ((body->part->status & 0x800) != 0)
    {
        struct Sprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 256.0;
        body->motionSpeed = speed;
        roll = rand_below(4, mt19937_next());
        sprite = body->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 16.0;
        sprite->animSpeed = speed;
    }
    set_slot_value(0x3F, -1);
    if (ACTOR_ACTIVE(heroB))
    {
        tx = partner->baseX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + partner->ofsX - 0x20;
        ty = partner->baseY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + partner->ofsY;
        place_targets(heroB, x, y, 0, -1);
        set_motion_start(heroB, 0x300);
    }
    if (ACTOR_ACTIVE(heroB))
    {
        HERO_REST_POSE(heroB);
    }
    body->state = hero_b_spawn_node_66c8;
}

/* Hero B's twin of hero_a_spawn_node: walks hero B (sent off by hero_b_pose_to_partner_rand_6464)
 * until it arrives; then plays sound 0x87, takes pose 0x2055, spawns object 0x208B as its node and
 * starts an 82-frame window (progress 0 to 0x4000) that hero_b_node_input_step_67a8 runs. */
void hero_b_spawn_node_66c8(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *heroB = &hero->body;

    step_motion(heroB);
    if ((heroB->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        set_slot_value(0x87, -1);
        if (ACTOR_ACTIVE(&hero->body))
        {
            sprite_set_action(heroB, 0, 0x2055, 0);
            heroB->sprite->flags.bits.mode = 1;
        }
        heroB->link.heroNode = (struct HeroNode *)spawn_obj_by_id(0x208B, 0, 2, 1);
        if (ACTOR_ACTIVE(heroB))
        {
            START_PATH(heroB, 82);
        }
        SET_TIMING_RESULT(heroB, TIMING_PENDING);
        body->state = hero_b_node_input_step_67a8;
    }
}

/*
 * Hero B holds a node: moves the node with the sprite, takes the B press (or A/B) that drops it on the
 * partner, and, once the link flag (0x20) is set, releases the node and hands over to
 * hero_b_node_input_step_b_6a3c.
 */
void hero_b_node_input_step_67a8(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    struct HeroNode *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerMode;
    void (*nextState)(struct Actor *);

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    progressEnd = PATH_END;
    progressStart = 0;
    state_stack_advance_progress(heroBody);
    node = heroBody->link.heroNode;
    sprite_entry_update((struct Sprite *)node);
    node->x = heroBody->sprite->x + 0x14;
    node->y = heroBody->sprite->y - 0xE;
    node->z = heroBody->sprite->depth - 1;
    if (hero->body.progress < progressEnd)
        hero->body.flags.bits.absTarget = 0;
    if (TIMING_RESULT(&hero->body) != TIMING_PENDING)
        goto after_zero;
    if (step_in_window(&hero->body, progressStart, progressEnd) && (gSys.keys[1].pressed & B_BUTTON))
        SET_TIMING_RESULT(heroBody, TIMING_HIT);
    if (TIMING_RESULT(heroBody) != TIMING_PENDING)
        goto after_zero;
    if (step_reached(heroBody, progressEnd))
    {
        world_mode_set_bit5();
        SET_TIMING_RESULT(heroBody, TIMING_MISSED);
        goto after_zero;
    }
    if (heroBody->progress > progressEnd)
        goto after_zero;
    if (!(gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
        goto after_zero;
    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;
    SET_TIMING_RESULT(heroBody, TIMING_MISSED);
after_zero:
    timerMode = TIMING_RESULT(heroBody);
    if (timerMode != TIMING_PENDING && step_in_window(heroBody, progressStart, progressEnd) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(heroBody, TIMING_PENDING);
        nextState = hero_b_drop_node_6c40;
        body->state = nextState;
        nextState(body);
        return;
    }
    if ((heroBody->flags.byte & ACTOR_MOTION_DONE) == 0)
        return;
    set_slot_value(0x156, -1);
    {
        struct HeroNode *rec = heroBody->link.heroNode;

        obj_load_record((struct Sprite *)rec, 1, -1, NULL, 0);
        ((struct Sprite *)rec)->flags.bits.mode = 0;
    }
    if (ACTOR_ACTIVE(heroBody))
    {
        START_PATH(heroBody, 0x78);
    }
    SET_TIMING_RESULT(heroBody, TIMING_PENDING);
    body->state = hero_b_node_input_step_b_6a3c;
}

/*
 * Hero B's per-frame input step. Moves the hero's body along its progress and places its node at the sprite.
 * Pressing the 2 key during the first window starts the timer's first mode (0x2000); reaching the end of the
 * progress, or a pressed key 1 or 3 while the world is in mode 0, sets the timer's second mode (0x1000).
 * A timer mode above 1 inside the window ends the step by dropping the node, and a flagged body is dropped
 * by the other handler.
 */
void hero_b_node_input_step_b_6a3c(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    struct HeroNode *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerMode;
    void (*fn)(struct Actor *);

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    progressEnd = PATH_END;
    progressStart = 0;
    state_stack_advance_progress(heroBody);
    node = heroBody->link.heroNode;
    sprite_entry_update((struct Sprite *)node);
    node->x = heroBody->sprite->x + 0x14;
    node->y = heroBody->sprite->y - 0xE;
    node->z = heroBody->sprite->depth - 1;
    if (hero->body.progress < progressEnd)
        hero->body.flags.bits.absTarget = 0;
    if (TIMING_RESULT(&hero->body) != TIMING_PENDING)
        goto after_zero;
    if (step_in_window(&hero->body, progressStart, progressEnd) && (gSys.keys[1].pressed & 2))
        SET_TIMING_RESULT(heroBody, TIMING_HIT);
    if (TIMING_RESULT(heroBody) != TIMING_PENDING)
        goto after_zero;
    if (step_reached(heroBody, progressEnd))
    {
        world_mode_set_bit5();
        SET_TIMING_RESULT(heroBody, TIMING_MISSED);
        goto after_zero;
    }
    if (heroBody->progress > progressEnd)
        goto after_zero;
    if (!(gSys.keys[1].pressed & 3))
        goto after_zero;
    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;
    SET_TIMING_RESULT(heroBody, TIMING_MISSED);
after_zero:
    timerMode = TIMING_RESULT(heroBody);
    if (timerMode != TIMING_PENDING && step_in_window(heroBody, progressStart, progressEnd) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(heroBody, TIMING_PENDING);
        fn = hero_b_drop_node_702c;
        body->state = fn;
        fn(body);
        return;
    }
    if (heroBody->flags.byte & ACTOR_MOTION_DONE)
        body->state = hero_b_drop_node_6c40;
}

/* sprite_set_action arguments for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F

/* Hero pair state: stops songs 0x87 and 0x156, plays sound 0x9B (set_slot_value) and releases the
   node hero B carries. While B is active it gets action 2 of 0x2055 with sprite mode 1, and its
   progress restarts to run over 8 frames (rate 0x4000 / 8); then waits in
   hero_b_active_link_to_partner_alt. */
void hero_b_drop_node_6c40(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *heroB = &hero->body;

    sound_stop_song(0x87);
    sound_stop_song(0x156);
    set_slot_value(0x9B, -1);
    obj_release_node((struct Sprite *)heroB->link.heroNode);
    heroB->link.heroNode = NULL;
    if (ACTOR_ACTIVE(&hero->body))
    {
        sprite_set_action(heroB, 2, 0x2055, 0);
        heroB->sprite->flags.bits.mode = 1;
    }
    if (ACTOR_ACTIVE(heroB))
    {
        START_PATH(heroB, 8);
    }
    body->state = hero_b_active_link_to_partner_alt;
}

/*
 * State step for hero B, once its sprite's flag 8 is set: if the hero is on the field (mode bits 1-2
 * are 2 or 4), resets its step rate to 0x4000 / 15 and its progress to 0, and clears its active flag.
 * Then goes on to hero_b_ready_step_6d78.
 */
void hero_b_sprite_step_15_6d00(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];

    if (hero->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&hero->body))
        {
            START_PATH(&hero->body, 0xF);
        }
        body->state = hero_b_ready_step_6d78;
    }
}

/* Advances hero B's state-stack progress. When it is done, hero B (while active) takes action 0
   unflipped and starts a new progress over 2 frames (rate 0x4000 / 2); the state goes on with
   hero_b_gate_place_pair_6e34. */
void hero_b_ready_step_6d78(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero->body;

    state_stack_advance_progress(body_b);
    if ((body_b->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        if (ACTOR_ACTIVE(&hero->body))
        {
            sprite_set_action(body_b, 0, 0xFFFFFFFF, 0);
            body_b->sprite->oam.bits.flipX = 0;
            body_b->sprite->flags.bits.mode = 0;
        }
        if (ACTOR_ACTIVE(body_b))
        {
            START_PATH(body_b, 2);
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
void hero_b_gate_place_pair_6e34(struct Actor *body)
{
    struct World *world = gWorld;
    struct ActorPart *heroA = world->slots[HERO_SLOT_A];
    struct Actor *bodyA = &heroA->body;
    struct Actor *bodyB = &world->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    u8 *mode;
    s32 x;

    state_stack_advance_progress(bodyB);
    if ((bodyB->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        /* hero A */
        if (ACTOR_ACTIVE(&heroA->body))
        {
            HERO_WALK_HOME(bodyA, 0x400);
        }
        if (ACTOR_ACTIVE(bodyA))
        {
            if (bodyA->part->id == -1)
                sprite_set_action(bodyA, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action(bodyA, 0, HERO_ACTION_STAND_POSED, 0);
            /* face left unless the move goes right (spanA = start x, spanB = target x) */
            bodyA->sprite->oam.bits.flipX = PATH_GOES_LEFT(bodyA);
            bodyA->sprite->flags.bits.mode = 0;
        }
        if (ACTOR_ACTIVE(bodyA))
        {
            HERO_END_ACTION(bodyA);
        }

        /* hero B */
        if (ACTOR_ACTIVE(bodyB))
        {
            data = bodyB->part;
            x = data->homeX / 0x100;
            place_targets(bodyB, x, data->homeY / 0x100, data->homeZ / 0x100, -1);
            set_motion_start(bodyB, 0x400);
        }
        mode = &bodyB->mode.byte;
        if (MODE_IS_ACTIVE(*mode))
        {
            if (bodyB->part->id == -1)
                sprite_set_action(bodyB, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action(bodyB, 0, HERO_ACTION_STAND_POSED, 0);
            bodyB->sprite->oam.bits.flipX = PATH_GOES_LEFT(bodyB);
            bodyB->sprite->flags.bits.mode = 0;
        }
        if (MODE_IS_ACTIVE(*mode))
        {
            HERO_END_ACTION(bodyB);
        }
    }
}

/* Hero pair state: stops song 0x156, plays sound 0x9A and releases the node hero B carries. While
   B is active it gets action 1 of 0x2055 with sprite mode 1, and its progress restarts to run out in
   one frame (rate 0x4000 / 1); then waits in hero_b_active_link_to_partner. */
void hero_b_drop_node_702c(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *heroB = &hero->body;

    sound_stop_song(0x156);
    set_slot_value(0x9A, -1);
    obj_release_node((struct Sprite *)heroB->link.heroNode);
    heroB->link.heroNode = NULL;
    if (ACTOR_ACTIVE(&hero->body))
    {
        sprite_set_action(heroB, 1, 0x2055, 0);
        heroB->sprite->flags.bits.mode = 1;
    }
    if (ACTOR_ACTIVE(heroB))
    {
        START_PATH(heroB, 1);
    }
    body->state = hero_b_active_link_to_partner;
}

/* Waits for hero B's sprite flag 8, then (if B is active) runs its ready timer over 18 frames
   and hands the body on to hero_b_ready_step_7160. */
void hero_b_sprite_step_18_70e8(struct Actor *body)
{
    struct ActorPart *heroB = gWorld->slots[HERO_SLOT_B];
    struct Actor *bodyB = &heroB->body;

    if (bodyB->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(bodyB))
        {
            START_PATH(bodyB, 0x12);
        }
        body->state = hero_b_ready_step_7160;
    }
}

/* Waits for hero B's progress timer; once it has run out, puts hero B back in its default action
   (unmirrored, sprite mode 0), starts a 2-frame progress timer and goes on with
   hero_pair_place_finish_on_b_active, which sends both heroes home. */
void hero_b_ready_step_7160(struct Actor *body)
{
    struct ActorPart *heroB = gWorld->slots[HERO_SLOT_B];
    struct Actor *bodyB = &heroB->body;

    state_stack_advance_progress(bodyB);
    if ((bodyB->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        if (ACTOR_ACTIVE(&heroB->body))
        {
            sprite_set_action(bodyB, 0, 0xFFFFFFFF, 0);
            bodyB->sprite->oam.bits.flipX = 0;
            bodyB->sprite->flags.bits.mode = 0;
        }
        if (ACTOR_ACTIVE(bodyB))
        {
            START_PATH(bodyB, 2);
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
void hero_pair_place_finish_on_b_active(struct Actor *body)
{
    struct World *world = gWorld;
    struct ActorPart *heroA = world->slots[HERO_SLOT_A];
    struct Actor *bodyA = &heroA->body;
    struct Actor *bodyB = &world->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    u8 *mode;
    s32 x;

    state_stack_advance_progress(bodyB);
    if ((bodyB->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        /* hero A */
        if (ACTOR_ACTIVE(&heroA->body))
        {
            HERO_WALK_HOME(bodyA, 0x400);
        }
        if (ACTOR_ACTIVE(bodyA))
        {
            if (bodyA->part->id == -1)
                sprite_set_action(bodyA, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action(bodyA, 0, HERO_ACTION_STAND_POSED, 0);
            bodyA->sprite->oam.bits.flipX = PATH_GOES_LEFT(bodyA);
            bodyA->sprite->flags.bits.mode = 0;
        }
        if (ACTOR_ACTIVE(bodyA))
        {
            HERO_END_ACTION(bodyA);
        }

        /* hero B */
        if (ACTOR_ACTIVE(bodyB))
        {
            data = bodyB->part;
            x = data->homeX / 0x100;
            place_targets(bodyB, x, data->homeY / 0x100, data->homeZ / 0x100, -1);
            set_motion_start(bodyB, 0x400);
        }
        mode = &bodyB->mode.byte;
        if (MODE_IS_ACTIVE(*mode))
        {
            if (bodyB->part->id == -1)
                sprite_set_action(bodyB, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action(bodyB, 0, HERO_ACTION_STAND_POSED, 0);
            bodyB->sprite->oam.bits.flipX = PATH_GOES_LEFT(bodyB);
            bodyB->sprite->flags.bits.mode = 0;
        }
        if (MODE_IS_ACTIVE(*mode))
        {
            HERO_END_ACTION(bodyB);
        }
    }
}

/* Hero A's body state: advances hero B's progress; once B's progress has run out
   (HERO_FLAG_PROGRESS_DONE), clears B's cc, resets its scale to 1.0, runs the contact action with the
   partner, counts the link and hands the body to hero_b_sprite_step_18_70e8. */
void hero_b_active_link_to_partner(struct Actor *body)
{
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner;

    partner = body->owner;
    state_stack_advance_progress(heroB);
    if ((heroB->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        heroB->cc.bits.low = 0;
        heroB->scale = 0x100;
        resolve_contact_action(heroB, partner, 0, 0, 0x08018105);
        heroB->count++;
        body->state = hero_b_sprite_step_18_70e8;
    }
}

/* Hero B's step while it is linked to a partner: once hero B's flag 0x20 is set, clears its cc low bits,
 * resets its scale to 1.0 (0x100), runs the contact action against the partner with the ROM record at
 * 0x08018005, counts the hit and moves this body on to hero_b_sprite_step_15_6d00. */
void hero_b_active_link_to_partner_alt(struct Actor *body)
{
    struct Actor *hero = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner;

    partner = body->owner;
    state_stack_advance_progress(hero);
    if ((hero->flags.byte & ACTOR_MOTION_DONE) != 0)
    {
        hero->cc.bits.low = 0;
        hero->scale = 0x100;
        resolve_contact_action(hero, partner, 0, 0, 0x08018005);
        hero->count++;
        body->state = hero_b_sprite_step_15_6d00;
    }
}
