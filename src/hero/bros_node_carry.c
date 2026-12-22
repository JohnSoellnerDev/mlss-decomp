/* Bros carrying a node: walking to the partner with it, the input steps that hold and drop it,
 * and the node drop and link. */

#include "global.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_node_carry.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_parts.h"
#include "hero/body_steps.h"
#include "battle/partner_contact.h"
#include "hero/world_mode.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* Starts a bros move with hero_a_go_to_partner_random. */
s32 hero_pair_start_pose_done(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_a_go_to_partner_random);
    return 1;
}

/* State step: with STATUS_HEAVY the body's animation speed is randomised to slow (0.4-0.7x),
   with STATUS_LIGHT to fast (1.5-1.8x), in the body's 8.8 rate and its sprite's 4.4 rate. Plays
   sound 0x3F, sends hero A walking to 32 px left of the partner's target (speed 0x300) with its
   walk animation (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when a pose is set), facing the way it goes, then hands over
   to hero_a_spawn_node. */
void hero_a_go_to_partner_random(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 x;

    if ((self->part->status & STATUS_HEAVY) != 0)
    {
        struct Sprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 256.0;
        self->motionSpeed = speed;
        roll = rand_below(4, mt19937_next());
        sprite = self->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 16.0;
        sprite->animSpeed = speed;
    }
    if ((self->part->status & STATUS_LIGHT) != 0)
    {
        struct Sprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 256.0;
        self->motionSpeed = speed;
        roll = rand_below(4, mt19937_next());
        sprite = self->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 16.0;
        sprite->animSpeed = speed;
    }
    play_sound(0x3F, -1);
    if (ACTOR_ACTIVE(mario))
    {
        x = target->baseX / 0x100 + target->ofsX - 0x20;
        place_targets(mario, x, target->baseY / 0x100 + target->ofsY, 0, -1);
        set_motion_start(mario, 0x300);
    }
    if (ACTOR_ACTIVE(mario))
    {
        HERO_REST_POSE(mario);
    }
    self->state = hero_a_spawn_node;
}

/* Walks hero A (sent off by hero_a_go_to_partner_random) until it arrives; then plays sound 0x157,
 * takes pose 0x2026, spawns object 0x208A as its node and starts a 70-frame window (progress 0 to
 * 0x4000) that hero_a_node_step_with_input runs. */
void hero_a_spawn_node(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x157, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, 0x2026, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        mario->link.heroNode = spawn_obj_by_id(0x208A, 0, 2, 1);
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 70);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_node_step_with_input;
    }
}

/* Hero A holds a node: moves the node with the sprite, takes the A/B press that drops it on the
   partner, and, once the link flag (0x20) is set, releases the node and hands over to
   hero_a_node_step_with_input_b. */
void hero_a_node_step_with_input(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Sprite *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerAction;
    struct Sprite *spr;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    progressEnd = 0x4000;
    progressStart = 0;
    state_stack_advance_progress(mario);
    node = mario->link.heroNode;
    sprite_entry_update(node);
    node->x = mario->sprite->x + 0x14;
    node->y = mario->sprite->y - 0xE;
    node->depth = mario->sprite->depth - 1;
    if (marioPart->body.progress < progressEnd)
        marioPart->body.flags.bits.absTarget = 0;
    if (TIMING_RESULT(&marioPart->body) == TIMING_PENDING)
    {
        if (step_in_window(&marioPart->body, progressStart, progressEnd) && (gSys.keys[1].pressed & A_BUTTON))
            SET_TIMING_RESULT(mario, TIMING_HIT);
        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            if (step_reached(mario, progressEnd))
            {
                press_mark_a_done();
                SET_TIMING_RESULT(mario, TIMING_MISSED);
            }
            else
            {
                if (mario->progress <= progressEnd &&
                    ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON))))
                {
                    press_mark_a_done();
                    if (!press_b_open())
                    {
                        SET_TIMING_RESULT(mario, TIMING_MISSED);
                    }
                }
            }
        }
    }
    timerAction = TIMING_RESULT(mario);
    if (timerAction != TIMING_PENDING && step_in_window(mario, progressStart, progressEnd) &&
        timerAction > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_release_node);
        return;
    }
    if (!mario->flags.motion.done)
        return;
    play_sound(0x158, -1);
    spr = mario->link.heroNode;
    obj_load_record(spr, 1, -1, NULL, 0);
    spr->flags.bits.mode = ANIM_LOOP;
    if (ACTOR_ACTIVE(mario))
    {
        START_PATH(mario, 0x78);
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = hero_a_node_step_with_input_b;
}

/* Per-frame step of hero A's node: keeps the node on the sprite, sets the timer's drop request
 * (0x1000 once the step is reached, 0x2000 on a button press inside the window), then drops the
 * node (hero_a_drop_node_5f18) on a press in the window, or releases it (hero_a_release_node) when
 * flags 0x20 is set. */
void hero_a_node_step_with_input_b(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Sprite *node;
    s32 windowEnd;
    s32 windowStart;
    s32 timerMode;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    windowEnd = PATH_END;
    windowStart = 0;
    state_stack_advance_progress(mario);
    node = mario->link.heroNode;
    sprite_entry_update(node);
    node->x = mario->sprite->x + 0x14;
    node->y = mario->sprite->y - 0xE;
    node->depth = mario->sprite->depth - 1;
    if (marioPart->body.progress < windowEnd)
        marioPart->body.flags.bits.absTarget = 0;
    if (TIMING_RESULT(&marioPart->body) == TIMING_PENDING)
    {
        if (step_in_window(&marioPart->body, windowStart, windowEnd) && (gSys.keys[1].pressed & 1))
            SET_TIMING_RESULT(mario, TIMING_HIT);
        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            if (step_reached(mario, windowEnd))
            {
                press_mark_a_done();
                SET_TIMING_RESULT(mario, TIMING_MISSED);
            }
            else
            {
                if (mario->progress <= windowEnd &&
                    ((gSys.keys[1].pressed & 1) || (gSys.keys[1].pressed & 3)))
                {
                    press_mark_a_done();
                    if (!press_b_open())
                    {
                        SET_TIMING_RESULT(mario, TIMING_MISSED);
                    }
                }
            }
        }
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, windowStart, windowEnd) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_drop_node_5f18);
        return;
    }
    if (mario->flags.motion.done)
        self->state = hero_a_release_node;
}

extern const u8 gPartShapeRow02[];

/* Plays sound 0xAD and releases hero A's node object, then starts animation 2 (0x2026) on hero A,
 * lets its progress run for 2 frames and moves on to hero_a_link_partner_6364. */
void hero_a_release_node(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    play_sound(0xAD, -1); /* plays sound 0xAD */
    obj_release_node(mario->link.heroNode);
    mario->link.heroNode = NULL;
    if (ACTOR_ACTIVE(&marioPart->body))
    {
        sprite_set_action(mario, 2, 0x2026, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(mario))
    {
        START_PATH(mario, 2);
    }
    self->state = hero_a_link_partner_6364;
}

/* Begin-step state for hero A, once its sprite is flagged (0x8): in step modes 2 and 4 it sets the
 * step rate to 0x4000 / 0xF, resets progress and clears the active flag, then moves on to
 * hero_a_prepare_step_b. */
void hero_a_begin_step_sprite_15_b(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

    if (marioPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            START_PATH(&marioPart->body, 0xF);
        }
        self->state = hero_a_prepare_step_b;
    }
}

/*
 * Hero pair state: steps hero A's progress and, once it has finished, puts an active hero A back to
 * its default action (unmirrored, sprite mode 0), restarts its progress to run out in 2 frames and
 * goes on with hero_a_advance_place_pair_5d20.
 */
void hero_a_prepare_step_b(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 2);
        }
        self->state = hero_a_advance_place_pair_5d20;
    }
}

/*
 * Hero pair state: steps hero A's motion and, once it has finished, for hero A and then hero B (each only in
 * mode 2 or 4), sends the hero to its data's target position (8.8 fixed point, speed 0x400), sets the
 * standing action (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a pose), faces it along its span,
 * clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_a_advance_place_pair_5d20(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        /* hero A */
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_REST_POSE(mario);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_END_ACTION(mario);
        }

        /* hero B */
        if (ACTOR_ACTIVE(luigi))
        {
            data = luigi->part;
            place_targets(luigi, HOME_PX(data), -1);
            set_motion_start(luigi, 0x400);
        }
        if (MODE_IS_ACTIVE(luigi->mode.byte))
        {
            HERO_REST_POSE(luigi);
        }
        if (MODE_IS_ACTIVE(luigi->mode.byte))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/* Hero pair state: plays sound 0x9C, frees hero A's node object, poses an active hero A
   (pose 1, action 0x2026), restarts its progress to run out in 2 frames and goes on with
   hero_a_link_partner_62f8. */
void hero_a_drop_node_5f18(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    play_sound(0x9C, -1);
    obj_release_node(mario->link.heroNode);
    mario->link.heroNode = NULL;
    if (ACTOR_ACTIVE(&marioPart->body))
    {
        sprite_set_action(mario, 1, 0x2026, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(mario))
    {
        START_PATH(mario, 2);
    }
    self->state = hero_a_link_partner_62f8;
}

/* Once hero A's sprite animation has finished, restarts hero A's 18-frame progress timer and clears its
 * active flag, if hero A is on the field, then hands over to hero_a_ready_step_6044. */
void hero_a_sprite_step_18_5fcc(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

    if (marioPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            START_PATH(&marioPart->body, 0x12);
        }
        self->state = hero_a_ready_step_6044;
    }
}

/* Waits for hero A's progress timer; once it has run out, puts hero A back in its default action
   (unmirrored, sprite mode 0), starts a 2-frame progress timer and goes on with
   hero_a_advance_place_pair_6100, which sends both heroes home. */
void hero_a_ready_step_6044(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, 0xFFFFFFFF, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 2);
        }
        self->state = hero_a_advance_place_pair_6100;
    }
}

/* Advances hero A's motion; once it is done, sends both heroes back to their
   home targets, puts them in their idle pose facing along their span and
   hands each one over to the finish-rebuild state. */
void hero_a_advance_place_pair_6100(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_REST_POSE(mario);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_END_ACTION(mario);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            data = luigi->part;
            place_targets(luigi, HOME_PX(data), -1);
            set_motion_start(luigi, 0x400);
        }
        if (MODE_IS_ACTIVE(luigi->mode.byte))
        {
            HERO_REST_POSE(luigi);
        }
        if (MODE_IS_ACTIVE(luigi->mode.byte))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/* Hero A's step while it is linked to a partner: once hero A's flag 0x20 is set, clears its cc low bits,
 * resets its scale to 1.0 (0x100), runs the contact action against the partner, counts the hit and moves
 * this body on to hero_a_sprite_step_18_5fcc. */
void hero_a_link_partner_62f8(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target;

    target = self->target;
    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_SOLO | HIT_STEP(1) | HIT_FIRE | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        mario->count++;
        self->state = hero_a_sprite_step_18_5fcc;
    }
}

/* Once hero A's progress is done, links it to its partner with a contact action, resets its scale and
   counter, and moves this body on to hero_a_begin_step_sprite_15_b. */
void hero_a_link_partner_6364(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target;

    target = self->target;
    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_SOLO | HIT_STEP(0) | HIT_FIRE | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        mario->count++;
        self->state = hero_a_begin_step_sprite_15_b;
    }
}

/* Starts a bros move with hero_b_pose_to_partner_rand_6464. */
s32 hero_pair_pose_start_63d0(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_b_pose_to_partner_rand_6464);
    return 1;
}

/* State step (hero B's twin of hero_a_go_to_partner_random): with STATUS_HEAVY the body's
   animation speed is randomised to slow (0.4-0.7x), with STATUS_LIGHT to fast (1.5-1.8x), in the
   body's 8.8 rate and its sprite's 4.4 rate. Plays sound 0x3F, sends hero B walking to 32 px left
   of the partner's target (speed 0x300) with its walk animation (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when a pose is
   set), facing the way it goes, then hands over to hero_b_spawn_node_66c8. */
void hero_b_pose_to_partner_rand_6464(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 x;

    if ((self->part->status & STATUS_HEAVY) != 0)
    {
        struct Sprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 256.0;
        self->motionSpeed = speed;
        roll = rand_below(4, mt19937_next());
        sprite = self->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 0.4) * 16.0;
        sprite->animSpeed = speed;
    }
    if ((self->part->status & STATUS_LIGHT) != 0)
    {
        struct Sprite *sprite;
        s32 roll;
        double speed;

        roll = rand_below(4, mt19937_next());
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 256.0;
        self->motionSpeed = speed;
        roll = rand_below(4, mt19937_next());
        sprite = self->sprite;
        speed = roll;
        if (roll < 0)
            speed += 4294967296.0;
        speed = (speed * 0.1 + 1.5) * 16.0;
        sprite->animSpeed = speed;
    }
    play_sound(0x3F, -1);
    if (ACTOR_ACTIVE(luigi))
    {
        x = target->baseX / 0x100 + target->ofsX - 0x20;
        place_targets(luigi, x, target->baseY / 0x100 + target->ofsY, 0, -1);
        set_motion_start(luigi, 0x300);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        HERO_REST_POSE(luigi);
    }
    self->state = hero_b_spawn_node_66c8;
}

/* Hero B's twin of hero_a_spawn_node: walks hero B (sent off by hero_b_pose_to_partner_rand_6464)
 * until it arrives; then plays sound 0x87, takes pose 0x2055, spawns object 0x208B as its node and
 * starts an 82-frame window (progress 0 to 0x4000) that hero_b_node_input_step_67a8 runs. */
void hero_b_spawn_node_66c8(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x87, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0, 0x2055, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->link.heroNode = spawn_obj_by_id(0x208B, 0, 2, 1);
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 82);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_node_input_step_67a8;
    }
}

/*
 * Hero B holds a node: moves the node with the sprite, takes the B press (or A/B) that drops it on the
 * partner, and, once the link flag (0x20) is set, releases the node and hands over to
 * hero_b_node_input_step_b_6a3c.
 */
void hero_b_node_input_step_67a8(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct Sprite *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerMode;
    struct Sprite *rec;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    progressEnd = PATH_END;
    progressStart = 0;
    state_stack_advance_progress(luigi);
    node = luigi->link.heroNode;
    sprite_entry_update(node);
    node->x = luigi->sprite->x + 0x14;
    node->y = luigi->sprite->y - 0xE;
    node->depth = luigi->sprite->depth - 1;
    if (luigiPart->body.progress < progressEnd)
        luigiPart->body.flags.bits.absTarget = 0;
    if (TIMING_RESULT(&luigiPart->body) == TIMING_PENDING)
    {
        if (step_in_window(&luigiPart->body, progressStart, progressEnd) && (gSys.keys[1].pressed & B_BUTTON))
            SET_TIMING_RESULT(luigi, TIMING_HIT);
        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (step_reached(luigi, progressEnd))
            {
                press_mark_b_done();
                SET_TIMING_RESULT(luigi, TIMING_MISSED);
            }
            else if (luigi->progress <= progressEnd && gSys.keys[1].pressed & (A_BUTTON | B_BUTTON))
            {
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                }
            }
        }
    }
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, progressStart, progressEnd) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_b_drop_node_6c40);
        return;
    }
    if (!luigi->flags.motion.done)
        return;
    play_sound(0x156, -1);
    rec = luigi->link.heroNode;

    obj_load_record(rec, 1, -1, NULL, 0);
    rec->flags.bits.mode = ANIM_LOOP;
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 0x78);
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = hero_b_node_input_step_b_6a3c;
}

/*
 * Hero B's per-frame input step. Moves the hero's body along its progress and places its node at the sprite.
 * Pressing the 2 key during the first window starts the timer's first mode (0x2000); reaching the end of the
 * progress, or a pressed key 1 or 3 while the world is in mode 0, sets the timer's second mode (0x1000).
 * A timer mode above 1 inside the window ends the step by dropping the node, and a flagged body is dropped
 * by the other handler.
 */
void hero_b_node_input_step_b_6a3c(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct Sprite *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerMode;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    progressEnd = PATH_END;
    progressStart = 0;
    state_stack_advance_progress(luigi);
    node = luigi->link.heroNode;
    sprite_entry_update(node);
    node->x = luigi->sprite->x + 0x14;
    node->y = luigi->sprite->y - 0xE;
    node->depth = luigi->sprite->depth - 1;
    if (luigiPart->body.progress < progressEnd)
        luigiPart->body.flags.bits.absTarget = 0;
    if (TIMING_RESULT(&luigiPart->body) == TIMING_PENDING)
    {
        if (step_in_window(&luigiPart->body, progressStart, progressEnd) && (gSys.keys[1].pressed & 2))
            SET_TIMING_RESULT(luigi, TIMING_HIT);
        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (step_reached(luigi, progressEnd))
            {
                press_mark_b_done();
                SET_TIMING_RESULT(luigi, TIMING_MISSED);
            }
            else if (luigi->progress <= progressEnd && gSys.keys[1].pressed & 3)
            {
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                }
            }
        }
    }
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, progressStart, progressEnd) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_b_drop_node_702c);
        return;
    }
    if (luigi->flags.motion.done)
        self->state = hero_b_drop_node_6c40;
}

/* sprite_set_action arguments for a hero standing still, without and with a pose. */

/* Hero pair state: stops songs 0x87 and 0x156, plays sound 0x9B (play_sound) and releases the
   node hero B carries. While B is active it gets action 2 of 0x2055 with sprite mode 1, and its
   progress restarts to run over 8 frames (rate 0x4000 / 8); then waits in
   hero_b_active_link_to_partner_alt. */
void hero_b_drop_node_6c40(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    sound_stop_song(0x87);
    sound_stop_song(0x156);
    play_sound(0x9B, -1);
    obj_release_node(luigi->link.heroNode);
    luigi->link.heroNode = NULL;
    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        sprite_set_action(luigi, 2, 0x2055, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 8);
    }
    self->state = hero_b_active_link_to_partner_alt;
}

/*
 * State step for hero B, once its animation has ended: if the hero is on the field (mode bits 1-2 are 2 or
 * 4), resets its step rate to 0x4000 / 15 and its progress to 0, and clears its active flag. Then goes on to
 * hero_b_ready_step_6d78.
 */
void hero_b_sprite_step_15_6d00(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (luigiPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            START_PATH(&luigiPart->body, 0xF);
        }
        self->state = hero_b_ready_step_6d78;
    }
}

/* Advances hero B's state-stack progress. When it is done, hero B (while active) takes action 0
   unflipped and starts a new progress over 2 frames (rate 0x4000 / 2); the state goes on with
   hero_b_gate_place_pair_6e34. */
void hero_b_ready_step_6d78(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0, 0xFFFFFFFF, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 2);
        }
        self->state = hero_b_gate_place_pair_6e34;
    }
}

/*
 * Hero pair state: steps hero B's motion and, once it has finished, sends hero A and then hero B
 * (each only while active) to the rest position in its data (8.8 fixed point, speed 0x400), gives it
 * the standing action, faces it along its move, clears its sprite mode and hands it to
 * enter_finish_rebuild.
 */
void hero_b_gate_place_pair_6e34(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        /* hero A */
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            /* face left unless the move goes right */
            mario->sprite->oam.bits.flipX = PATH_GOES_LEFT(mario);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_END_ACTION(mario);
        }

        /* hero B */
        if (ACTOR_ACTIVE(luigi))
        {
            data = luigi->part;
            place_targets(luigi, HOME_PX(data), -1);
            set_motion_start(luigi, 0x400);
        }
        if (MODE_IS_ACTIVE(luigi->mode.byte))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = PATH_GOES_LEFT(luigi);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (MODE_IS_ACTIVE(luigi->mode.byte))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/* Hero pair state: stops song 0x156, plays sound 0x9A and releases the node hero B carries. While
   B is active it gets action 1 of 0x2055 with sprite mode 1, and its progress restarts to run out in
   one frame (rate 0x4000 / 1); then waits in hero_b_active_link_to_partner. */
void hero_b_drop_node_702c(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    sound_stop_song(0x156);
    play_sound(0x9A, -1);
    obj_release_node(luigi->link.heroNode);
    luigi->link.heroNode = NULL;
    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        sprite_set_action(luigi, 1, 0x2055, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 1);
    }
    self->state = hero_b_active_link_to_partner;
}

/* Waits for hero B's sprite flag 8, then (if B is active) runs its ready timer over 18 frames
   and hands the body on to hero_b_ready_step_7160. */
void hero_b_sprite_step_18_70e8(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 0x12);
        }
        self->state = hero_b_ready_step_7160;
    }
}

/* Waits for hero B's progress timer; once it has run out, puts hero B back in its default action
   (unmirrored, sprite mode 0), starts a 2-frame progress timer and goes on with
   hero_pair_place_finish_on_b_active, which sends both heroes home. */
void hero_b_ready_step_7160(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0, 0xFFFFFFFF, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 2);
        }
        self->state = hero_pair_place_finish_on_b_active;
    }
}

/*
 * Hero pair state: steps hero B's motion and, once it has finished, for hero A and then hero B (each only in
 * mode 2 or 4), sends the hero to its data's target position (8.8 fixed point, speed 0x400), sets the
 * standing action (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a pose), faces it along its span,
 * clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_pair_place_finish_on_b_active(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        /* hero A */
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = PATH_GOES_LEFT(mario);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_END_ACTION(mario);
        }

        /* hero B */
        if (ACTOR_ACTIVE(luigi))
        {
            data = luigi->part;
            place_targets(luigi, HOME_PX(data), -1);
            set_motion_start(luigi, 0x400);
        }
        if (MODE_IS_ACTIVE(luigi->mode.byte))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = PATH_GOES_LEFT(luigi);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (MODE_IS_ACTIVE(luigi->mode.byte))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/* Hero A's body state: advances hero B's progress; once B's progress has run out, clears B's cc, resets its
 * scale to 1.0, runs the contact action with the partner, counts the link and hands the body to
 * hero_b_sprite_step_18_70e8. */
void hero_b_active_link_to_partner(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;

    target = self->target;
    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_SOLO | HIT_STEP(1) | HIT_THUNDER | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        luigi->count++;
        self->state = hero_b_sprite_step_18_70e8;
    }
}

/* Hero B's step while it is linked to a partner: once hero B's flag 0x20 is set, clears its cc low bits,
 * resets its scale to 1.0 (0x100), resolves the hit on the partner, counts it and moves this body on to hero_b_sprite_step_15_6d00. */
void hero_b_active_link_to_partner_alt(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;

    target = self->target;
    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_SOLO | HIT_STEP(0) | HIT_THUNDER | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        luigi->count++;
        self->state = hero_b_sprite_step_15_6d00;
    }
}
