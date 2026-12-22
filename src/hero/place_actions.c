/* Hero A's jump onto hero B and the place actions that finish a pair attack, including the new
 * partner pick. */

#include "global.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/place_actions.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "hero/pair_arrive.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "actor/actor_inline.h"

/* Starts hero A's move onto hero B: sets the top two bits of gWorld->mode.byte, plays sound 0x2B and, if A is
 * active, sends it to B's position plus B's offset (A's height offset boxMaxZ taken off) and starts its
 * action 5 (SPRITE_MARIO, or SPRITE_LUIGI if A has a pose). Next state: hero_a_join_b. */
void hero_a_place_at_b(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s32 ofsZ;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    find_frame_entry(mario, 0);
    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(mario))
    {
        ofsZ = -mario->boxMaxZ;
        place_targets(mario, (luigi->baseX / 0x100) + luigi->ofsX, (luigi->baseY / 0x100) + luigi->ofsY,
                      (luigi->baseZ / 0x100) + ofsZ, -1);
        set_motion_start(mario, 0x300);
    }
    if (ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_JUMP);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_join_b;
}

/* Hero A moves onto hero B; once it arrives, both switch to their next action,
   B is sent towards its target, A takes B's position and the landing effect spawns. */
void hero_a_join_b(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 x;
    s32 y;
    s32 z;

    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 2, 0x2031, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 2, 0x2060, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, (luigi->baseX / 0x100) + luigi->ofsX + 0x10,
                          (luigi->baseY / 0x100) + luigi->ofsY, 0, -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 4;
            set_motion_offsets(luigi, 0x600);
        }
        x = luigi->posX;
        mario->posX = x;
        y = luigi->posY;
        mario->posY = y;
        z = luigi->posZ;
        mario->posZ = z;
        effect_spawn_at(0x2F7D, x / 0x100, y / 0x100, z / 0x100, mario);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_frames_7954;
    }
}

/* Hero B steps and carries hero A along: frame and layer values at the marks before the end of
   the step, a body part and pose on the B key, the timer modes, then the step animations. */
void hero_b_step_frames_7954(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead10;
    s32 lead6;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    full = PATH_END;
    step_motion(luigi);
    mario->posX = luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;
    rate = luigi->motionStart;
    lead10 = end - rate * 10;
    lead6 = end - rate * 6;
    end += rate << 3;

    if (luigi->progress < end)
    {
        luigi->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        if (step_reached(luigi, lead10))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_20(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(luigi, lead6, end))
        {
            set_body_part(luigi, 2, 0x18, 0, 0);
            if ((gSys.keys[1].pressed & 2) != 0)
            {
                body_set_pose(1, luigi, 0x2E, 0);
                obj_free_parts(luigi);
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                }
                SET_TIMING_RESULT(luigi, TIMING_HIT);
            }
        }

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (step_reached(luigi, end))
            {
                press_mark_b_done();
                SET_TIMING_RESULT(luigi, TIMING_MISSED);
                body_speed_reset(mario, luigi, target);
                display_flush();
                obj_free_parts(luigi);
            }
            else if (luigi->progress <= end && (gSys.keys[1].pressed & 3) != 0)
            {
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                    body_set_pose(6, luigi, 0x2E, 0);
                }
            }
        }
    }
    tmode = TIMING_RESULT(luigi);
    if (tmode != TIMING_PENDING && step_in_window(luigi, full, end) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_pair_settle_b);
        return;
    }

    if (step_reached(luigi, PATH_END))
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 3, 0x2031, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 3, 0x2060, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }
    if (luigi->flags.motion.done)
    {
        self->state = hero_b_settle_on_partner;
    }
}

/*
 * Once hero B's animation has finished: plays sound 0x130, puts both heroes in
 * action 4, and sends hero B on an arc onto its target (higher the higher the
 * target stands), then hands over to hero_a_follow_b.
 */
void hero_b_settle_on_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 height;

    /* sprite flags bit 3: the animation has finished */
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x130, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 4, 0x2031, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 4, 0x2060, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, (target->baseX / 0x100) + target->ofsX,
                          (target->baseY / 0x100) + target->ofsY, (target->baseZ / 0x100) + target->ofsZ, -1);
            /* the target's own self uses its offset, a part its current frame */
            if (target == &target->part->body)
            {
                height = target->ofsZ;
            }
            else
            {
                find_frame_entry(target, 0);
                height = target->boxMaxZ;
            }
            height += target->baseZ / 0x100;
            /* the jump's peak: the target's height plus 0x6E4 / (height^2 / 0x40 + 0x2A) */
            height += DIV(0x6E4, (height * height) / 0x40 + 0x2A);
            luigi->arcHeight = height;
            set_motion_offsets(luigi, 0x800);
        }
        self->state = hero_a_follow_b;
    }
}

/* Hero pair state: moves hero B and keeps hero A on B's position (A rides along). When B arrives, plays sound
 * 0x55, starts action 5 for each active hero (A: 0x2031, B: 0x2060, both with sprite mode 1) and goes on with
 * hero_pair_link_fx. */
void hero_a_follow_b(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(luigi);
    mario->posX = luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;
    if (luigi->flags.motion.done)
    {
        play_sound(0x55, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2031, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 5, 0x2060, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_link_fx;
    }
}

/*
 * Once hero B's animation has finished, hero A's hit on the target is resolved: if it isn't
 * taken over (result 1, obj_slot_update), the target gets the hit effect and both heroes
 * jump back to their home positions and return to action 4.
 */
void hero_pair_link_fx(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 result;
    s32 x;
    s32 y;
    s32 z;

    /* sprite flags bit 3: the animation has finished */
    if (luigi->sprite->flags.bits.animDone)
    {
        /* gWorld flags bit 6 is set while the hit is being resolved */
        gWorld->brosFlags.bits.bothReturn = 1;
        marioPart->body.statusArg.bits.value = 0;
        marioPart->body.statusExtra = 0x100;
        result = resolve_contact_action(mario, target, 0, 0,
                                        HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_AS_JUMP |
                                            HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
        mario->count++;
        if (result == 1)
        {
            obj_slot_update(mario);
            return;
        }
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            x = (target->baseX / 0x100) + target->ofsX;
            y = (target->baseY / 0x100) + target->ofsY;
            z = (target->baseZ / 0x100) + target->ofsZ;
            effect_spawn_at(0x2E47, x, y, z, target);
        }
        gWorld->brosFlags.bits.bothReturn = 0;
        play_sound(0x2B, -1);

        /* Each hero jumps home, 0x10 above the target height, then starts action 4. */
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, HOME_PX(mario->part), -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x10;
            set_motion_offsets(mario, 0x700);
        }
        if (ACTOR_ACTIVE(mario))
        {
            mario->state = NULL;
            start_action_4(mario);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, HOME_PX(luigi->part), -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 0x10;
            set_motion_offsets(luigi, 0x700);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->state = NULL;
            start_action_4(luigi);
        }
    }
}

/*
 * Starts the pair attack's next round: hero A goes back to picking a partner, and hero B, in
 * action 0xC, jumps onto the target (a lower arc than hero_b_settle_on_partner's), then waits
 * in hero_pair_confirm_85ec.
 */
void hero_pair_settle_b(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 height;

    if (ACTOR_ACTIVE(mario))
    {
        mario->state = hero_a_pick_partner;
    }
    play_sound(0x2B, -1);
    gWorld->mode.bits.pressOpen = 3;
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xC, SPRITE_LUIGI, 0);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        place_targets(luigi, (target->baseX / 0x100) + target->ofsX, (target->baseY / 0x100) + target->ofsY,
                      (target->baseZ / 0x100) + target->ofsZ, -1);
        /* the target's own self uses its offset, a part its current frame */
        if (target == &target->part->body)
        {
            height = target->ofsZ;
        }
        else
        {
            find_frame_entry(target, 0);
            height = target->boxMaxZ;
        }
        height += target->baseZ / 0x100;
        /* the jump's peak: the target's height plus 0x400 / (height^2 / 0x40 + 0x20) */
        height += DIV(0x400, (height * height) / 0x40 + 0x20);
        luigi->arcHeight = height;
        set_motion_offsets(luigi, 0x800);
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = hero_pair_confirm_85ec;
}

void hero_pair_confirm_85ec(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 full;
    s32 rate;
    s32 lead12;
    s32 lead8;
    s32 end;
    s32 tmode;
    u32 hit;
    s32 link;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    step_motion(luigi);

    if (target->mode.bits.side == SIDE_OUT)
    {
        body_speed_reset(mario, luigi, target);
        display_flush();
        if (ACTOR_ACTIVE(luigi))
            luigi->state = hero_b_pair_finish;
        return;
    }

    full = PATH_END;
    rate = luigi->motionStart;
    lead12 = full + rate * -12;
    lead8 = full + rate * -8;
    end -= rate * -2;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead12, 20, mario, luigi, target);
        PRESS_WINDOW(luigi, lead8, end, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, full, end))
    {
        if (tmode > TIMING_MISSED)
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(8) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            luigi->statusArg.bits.value = 0;
            luigi->statusExtra = 0x100;
        }
        else
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(7) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            luigi->statusArg.bits.value = 0;
            luigi->statusExtra = 0x100;
        }
        link = resolve_contact_action(luigi, target, 0, 0, hit);
        luigi->count++;
        if (!(hit & HIT_PIERCES) && link == 1)
        {
            obj_slot_update(luigi);
            return;
        }
        if (tmode > TIMING_MISSED)
            effect_spawn_at(0x2E29, POS_PX(luigi), target);
        else
            effect_spawn_at(0x6E3, POS_PX(luigi), target);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        luigi->flags.bits.absTarget = 1;
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x55, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 7, SPRITE_LUIGI, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_place_at_target;
    }
}

/* State: once hero B's animation has finished, and if it is on the field, gives it action 0xB with
   animation SPRITE_LUIGI and sets up its jump home: targets its data's position (in pixels), with an arc
   32 pixels above the target's height (motion offsets 0x700). Continues in hero_b_step_slot_anim. */
void hero_b_place_at_target(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct ActorPart *data;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0xB, SPRITE_LUIGI, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            data = luigi->part;
            place_targets(luigi, HOME_PX(data), -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 0x20;
            set_motion_offsets(luigi, 0x700);
        }
        self->state = hero_b_step_slot_anim;
    }
}

/*
 * Steps hero B's jump. When it lands (flag 0x20, set by step_motion_checked) it plays sound 0x53
 * and, if hero B is on the field (mode 2 or 4), jumps back to its home position (its data's target)
 * at speed 0x400, with action 0 and animation SPRITE_MARIO_REST (SPRITE_LUIGI_REST when its data has a pose), facing the
 * way it jumps; then it clears its state and rebuilds.
 */
void hero_b_pair_finish(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Sprite *sprite;
    s16 *jumpX;
    s32 mirror;

    step_motion_checked(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            sprite = luigi->sprite;
            /* face left unless the jump goes right */
            mirror = 0;
            jumpX = &PATH_ENDS(luigi->targetX)->from;
            if (!(jumpX[0] < jumpX[1]))
                mirror = 1;
            sprite->oam.bits.flipX = mirror;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/*
 * Picks a new target for hero A: one of the six enemy slots, chosen uniformly at random
 * (reservoir sampling) among those on the field (mode 4), not flagged 0x20 and not the
 * current target's owner. Plays sound 0x2B (play_sound queues the song), then starts
 * hero A's jump onto the target: lands on its position plus its offsets, and the arc's
 * height grows with the target's height. Continues in hero_a_approach_91e0.
 */
void hero_a_pick_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct ActorPart *enemy;
    u32 candidates = 0;
    s32 index;
    s32 x;
    s32 y;
    s32 z;
    s32 height;
    s32 t;

    for (index = 0; index < 6; index++)
    {
        enemy = gWorld->slots[index];
        if (enemy->body.mode.bits.side == SIDE_ENEMY && !enemy->attackFlags.bits.untargetable &&
            enemy != self->target->part)
        {
            candidates++;
            if (rand_below(candidates, mt19937_next()) == 0)
                target = &enemy->body;
        }
    }
    self->target = target;
    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 0xC, SPRITE_MARIO, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(mario))
    {
        x = target->baseX / 0x100 + target->ofsX;
        y = target->baseY / 0x100 + target->ofsY;
        z = target->baseZ / 0x100 + target->ofsZ;
        place_targets(mario, x, y, z, -1);
        /* the target's own height: its Z offset if it is its owner's main self, else its frame's */
        if (target == &target->part->body)
        {
            height = target->ofsZ;
        }
        else
        {
            find_frame_entry(target, 0);
            height = target->boxMaxZ;
        }
        height += target->baseZ / 0x100;
        t = DIV(0x6E4, (height * height) / 64 + 0x2A);
        height += t;
        mario->arcHeight = height;
        set_motion_offsets(mario, 0x500);
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = hero_a_approach_91e0;
}

void hero_a_approach_91e0(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead12;
    s32 lead8;
    s32 tmode;
    u32 hit;
    s32 link;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    step_motion(mario);
    if (target->mode.bits.side == SIDE_OUT)
    {
        body_speed_reset(mario, luigi, target);
        display_flush();
        if (ACTOR_ACTIVE(&marioPart->body))
            mario->state = hero_a_pair_finish;
        return;
    }

    full = PATH_END;
    rate = mario->motionStart;
    lead12 = full + rate * -12;
    lead8 = full + rate * -8;
    end -= rate * -2;

    if (mario->progress < end)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lead12, 20, mario, luigi, target);
        PRESS_WINDOW(mario, lead8, end, mario, A_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, end, mario, A_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(mario);

    if (tmode != TIMING_PENDING && step_in_window(mario, full, end))
    {
        if (tmode > TIMING_MISSED)
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(10) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            mario->statusArg.bits.value = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(9) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            mario->statusArg.bits.value = 0;
            mario->statusExtra = 0x100;
        }
        link = resolve_contact_action(mario, target, 0, 0, hit);
        mario->count++;
        if (!(hit & HIT_PIERCES) && link == 1)
        {
            obj_slot_update(mario);
            return;
        }
        if (tmode > TIMING_MISSED)
            effect_spawn_at(0x2E29, POS_PX(mario), target);
        else
            effect_spawn_at(0x6E3, POS_PX(mario), target);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        mario->flags.bits.absTarget = 1;
    }

    if (mario->flags.bits.absTarget == 0)
        return;
    play_sound(0x55, -1);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 7, SPRITE_MARIO, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_place_at_target;
}

/* sprite_set_action ids for a hero standing still, without and with a pose. */

/* Hero A's state: once its current animation has finished, plays action 0xB and sets up a
   jump arc back to its home position (data->target), peaking 32 px above it, then lets
   hero_a_step_slot_anim fly the jump. */
void hero_a_place_at_target(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *data;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0xB, SPRITE_MARIO, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(mario))
        {
            /* home position, 8.8 -> pixels */
            data = mario->part;
            place_targets(mario, HOME_PX(data), -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x20;
            set_motion_offsets(mario, 0x700);
        }
        self->state = hero_a_step_slot_anim;
    }
}

/* Hero A's jump step: once A lands (step_motion_checked sets the motion-done flag), plays sound 0x53 and,
 * while A is active, sends it back to its home position (data->target), makes it stand (mirrored when its
 * path goes left) and hands it to enter_finish_rebuild. */
void hero_a_pair_finish(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    step_motion_checked(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            /* home position, 8.8 -> pixels */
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
    }
}

/* Steps hero A along its motion. When the motion is done it plays slot 0x2E, switches hero A to
   the 0xD action (in mode 1) if it is in one of the two active modes, and hands the state over to
   hero_a_stop_anim_if_active. */
void hero_a_step_slot_anim(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0xD, SPRITE_MARIO, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_stop_anim_if_active;
    }
}

/* Steps hero B along its motion. When the motion is done it plays slot 0x2E, switches hero B to
   action 8 with image SPRITE_LUIGI (in mode 1) if it is in one of the two active modes, and hands the state
   over to hero_b_stop_anim_if_active. */
void hero_b_step_slot_anim(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    step_motion(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, HERO_LAND, SPRITE_LUIGI, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_stop_anim_if_active;
    }
}

/* Hero A's pose animation: while its body is active on the field, play the stand action
 * (SPRITE_MARIO when the hero has no pose, otherwise SPRITE_LUIGI) and set the sprite's mode to 1.
 * Then hand the body over to hero_a_go_to_b_target. */
void hero_a_anim_by_pose(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (ACTOR_ACTIVE(&marioPart->body))
    {
        HERO_SET_ACTION(mario, HERO_WIND_UP);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_go_to_b_target;
}

/* Hero B's state: advances its state-stack progress. Once its motion has reached the target, a body that is
 * active on the field plays action 0x205E and holds the last frame; then the body hands over to
 * hero_b_anim_on_sprite. */
void hero_b_advance_anim(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0, 0x205E, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_anim_on_sprite;
    }
}

/* Runs hero B's motion step. Once the motion is done, a hero in action mode 2 or 4 goes back to its standing
 * sprite action, its mirror and sprite mode are cleared, and the body moves on to hero_b_begin_step_16. */
void hero_b_stop_anim(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    step_motion(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0, 0xFFFFFFFF, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_b_begin_step_16;
    }
}

/* Once hero A's current animation has finished, puts its sprite back on action 0 (unmirrored, mode 0)
 * and clears its state. `body` is unused: the state callbacks all take it. */
void hero_a_stop_anim_if_active(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        sprite_set_action(mario, 0, 0xFFFFFFFF, 0);
        mario->sprite->oam.bits.flipX = 0;
        mario->sprite->flags.bits.mode = ANIM_LOOP;
        mario->state = NULL;
    }
}

/* Stops hero B's animation when its sprite is flagged as finished: plays action 0 with no argument, clears
 * the sprite's mirror and mode bits, and drops the body's state handler. */
void hero_b_stop_anim_if_active(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        sprite_set_action(luigi, 0, 0xFFFFFFFF, 0);
        luigi->sprite->oam.bits.flipX = 0;
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
        luigi->state = NULL;
    }
}
