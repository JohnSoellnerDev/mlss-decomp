/* Companion that seeks a free hero: pairs with it, its strike and rise animations, and the
 * barrage of shots aimed at the heroes. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/companion_hero_seek.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_parts.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "hero/hero_inline.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "actor/actor_inline.h"

/* A sprite's depth: SPRITE_ORDER_DEFAULT unless placed against another. */
#define SPRITE_ORDER_DEFAULT 0x400

/* `progress` at the end of a motion */
#define PROGRESS_FULL 0x4000

typedef void (*BodyFunc)(struct Actor *);

extern u32 gPoseTable[];

/* Once start_anim4_fx's animation has finished: holds action 5 of 0x40BE and spawns two linked
 * children with art 0x40C0, one per hero (vz = 0 / 1), each starting on its hero's first pose
 * record in gPoseTable (rows of 18 pointers per hero) and running init_random_timer. Then plays sound
 * 0x15D, spawns effect 0x2C7D at the body and goes on to random_timers_init. */
void spawn_two_children(struct Actor *body)
{
    struct Actor *child;

    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 5, 0x40BE, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;

        child = actor_spawn_child(body, 0x40C0, NULL);
        child->flags.bits.noShadow = 1;
        child->flags.bits.ownDepth = 1;
        child->state = init_random_timer;
        init_random_timer(child);
        child->link.heroNode = (struct Sprite *)gPoseTable[0];          /* hero 0's first pose record */
        child->vz = 0;

        child = actor_spawn_child(body, 0x40C0, NULL);
        child->flags.bits.noShadow = 1;
        child->flags.bits.ownDepth = 1;
        child->state = init_random_timer;
        init_random_timer(child);
        child->link.heroNode = (struct Sprite *)gPoseTable[18];         /* hero 1's first pose record */
        child->vz = 1;

        play_sound(0x15D, -1);
        effect_spawn_at(0x2C7D, POS_PX(body), body);
        body->state = random_timers_init;
    }
}

/*
 * Idle loop of a body with up to two children (the child and its child); ends when there is no child.
 * Plays sound 0x15D every 30-69 frames and effect 0x2C7D every 50-59 frames. A child carrying an
 * attached sprite (vars[3]) is drawn just in front of its partner with the attached sprite just behind
 * it, at the same spot. When only one of the two has one, the other is ordered against it by y; when
 * neither has one, both take SPRITE_ORDER_DEFAULT.
 */
void update_pose_timers(struct Actor *body)
{
    struct Actor *child;
    struct Actor *grand;
    struct Sprite *attached;
    s32 soundTimer;
    s32 placed;

    if (body->child == NULL)
    {
        body->state = NULL;
        return;
    }
    soundTimer = body->u.timing - 1;
    body->u.timing = soundTimer;
    if ((soundTimer << 16) < 0)
    {
        play_sound(0x15D, -1);
        body->u.timing = rand_below(40, mt19937_next()) + 30;
    }
    if (--body->work.vars[3] < 0)
    {
        effect_spawn_at(0x2C7D, POS_PX(body), body);
        body->work.vars[3] = rand_below(10, mt19937_next()) + 50;
    }
    /* bit 0: the child was placed by its attached sprite, bit 1: the grandchild */
    placed = 0;
    child = body->child;
    attached = (struct Sprite *)child->work.vars[3];
    if (attached != NULL)
    {
        u16 partnerOrder = child->target->sprite->depth;

        child->sprite->depth = partnerOrder + 1;
        attached->depth = partnerOrder - 1;
        attached->x = child->sprite->x;
        attached->y = child->sprite->y;
        placed = 1;
    }
    grand = body->child->child;
    if (grand != NULL && grand->work.vars[3] != 0)
    {
        struct Sprite *grandAttached = (struct Sprite *)grand->work.vars[3];
        u16 grandPartnerOrder = grand->target->sprite->depth;

        grand->sprite->depth = grandPartnerOrder + 1;
        grandAttached->depth = grandPartnerOrder - 1;
        grandAttached->x = grand->sprite->x;
        grandAttached->y = grand->sprite->y;
        placed |= 2;
    }
    switch (placed)
    {
    case 0:
        body->child->sprite->depth = SPRITE_ORDER_DEFAULT;
        if (body->child->child != NULL)
            body->child->child->sprite->depth = SPRITE_ORDER_DEFAULT;
        break;
    case 1:
        if (body->child->child != NULL)
        {
            if (body->child->posY < body->child->child->posY)
                body->child->child->sprite->depth = body->child->sprite->depth - 3;
            else
                body->child->child->sprite->depth = body->child->sprite->depth + 1;
        }
        break;
    case 2:
        if (body->child->child->posY < body->child->posY)
            body->child->sprite->depth = body->child->child->sprite->depth - 3;
        else
            body->child->sprite->depth = body->child->child->sprite->depth + 1;
        break;
    }
}

/* Sets the hero body up to wait: no partner, sprite action 0 of 0x40C0, mode 1, and a random timer in vx
 * (0x14 plus a random number). Its state becomes hide_and_reset_slot, with drawGroup at 0x7F. */
void init_random_timer(struct Actor *body)
{
    body->target = NULL;
    body->work.vars[3] = 0;
    sprite_set_action(body, 0, 0x40C0, 0);
    body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    body->vx = rand_below(0, mt19937_next()) + 0x14;
    body->vy = 0;
    body->drawGroup = 0x7F;
    body->state = hide_and_reset_slot;
}

/* Looks for a free hero close to this body (in the two hero slots 6 and 7): when one is near enough and
 * not yet attached, it pairs with the hero and spawns the link sprite. Without a partner, a body with the
 * pose flag set rolls a new pose from its pose table, or starts its pose-change action once the countdown
 * runs out. */
void seek_hero(struct Actor *body)
{
    s32 i;
    struct Actor *heroBody;
    struct Sprite *link;
    u32 frame;

    if (body->target != NULL)
        return;
    path_step(body);
    for (i = 0; i < 2; i++)
    {
        s32 dx16;
        s32 dy8;

        heroBody = &gWorld->slots[SLOT_MARIO + i]->body;
        if (heroBody->mode.bits.side != SIDE_HERO)
            continue;
        if (heroBody->baseZ < 0)
            continue;
        dx16 = (body->baseX - heroBody->baseX) / 0x10;
        dy8 = (body->baseY - heroBody->baseY) / 8;
        if ((dx16 * dx16 + dy8 * dy8) > 0x6400 || heroBody->baseZ != 0)
            continue;
        if (heroBody->state == NULL || heroBody->dh > 0)
            heroBody->dh = 0;
        link = sprite_create(0x40C1, 0, 2, 1);
        sprite_show(link);
        frame = body->sprite->frame + 1;
        if (frame == body->sprite->frameCount)
            frame = 0;
        sprite_set_anim(link, 0, frame, NULL, 0);
        body->work.vars[3] = (s32)link;
        link->oam.bits.objMode = 1;
        link->x = body->sprite->x;
        link->y = body->sprite->y;
        link->depth = heroBody->sprite->depth - 1;
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(0, 16);
        body->target = heroBody;
        heroBody->target = body;
        heroBody->motionSpeed = body->motionSpeed;
        if (ACTOR_ACTIVE(heroBody))
            heroBody->state = fall_and_release;
        break;
    }
    if (body->flags.motion.done)
    {
        if (body->vx != 0)
        {
            u8 *poseList = (u8 *)body->link.heroNode;
            u32 count = 1;

            if (poseList[3] != 0xFF)
            {
                u32 poseTable = (u32)gPoseTable;
                u8 *entry = poseList + 3;

                do
                {
                    if (rand_below(count, mt19937_next()) == 0)
                    {
                        u32 poseOff = (*entry << 2) + body->vz * 0x48;
                        body->link.heroNode = (struct Sprite *)*(u32 *)(poseOff + poseTable);
                    }
                    entry++;
                    count++;
                } while (*entry != 0xFF);
            }
            body->vx--;
            body->vy = 0;
            if (ACTOR_ACTIVE(body))
                body->state = follow_focus_then_pose;
        }
        else
        {
            sprite_set_action(body, 2, 0x40C0, 0);
            body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            body->state = draw_if_visible;
        }
    }
}

/* A hero dropped onto its partner falls under gravity (dh is its fall speed). Once its sprite is 0x20 below
 * the partner's, both heroes are let go of: their sprites are detached from the active list (both of them
 * when the link flag in gWorld->brosFlags is set), the partner's attached sprite is released, and the body
 * switches to place_at_focus_y. */
void fall_and_release(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *heroB = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *partner = body->target;

    body->posZ += body->dh;
    body->dh -= 0x33;
    if (body->sprite->y >= partner->sprite->y + 0x20)
    {
        sprite_hide(body->sprite);
        if (gWorld->brosFlags.bits.carrying)
        {
            struct Actor *otherHero = heroB;

            if (body != heroA)
                otherHero = heroA;
            sprite_hide(otherHero->sprite);
        }
        hidden_sprite_release((void *)partner->work.vars[3]);
        partner->work.vars[3] = 0;
        body->target = &partner->part->body;
        partner->target = NULL;
        body->state = place_at_focus_y;
    }
}

/* Waits until the partner's child is gone, then sets BLDALPHA (REG_BUF_BLDALPHA) to an even 8/8 blend, starts
 * the body's idle action (gHeroPoseSprites row 1 when gWorld's `carrying` is set), lifts the body to the focus
 * object's y plus its data height and, while it has HP, aims it at its current target before moving on to
 * update_pair_link. */
void place_at_focus_y(struct Actor *body)
{
    struct World *world = gWorld;

    if (body->target->child == NULL)
    {
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 8);
        sprite_set_action(body, 0, gHeroPoseSprites[world->brosFlags.bits.carrying][0][0] + ~body->part->id,
                          0);
        body->sprite->flags.bits.hold = 1;
        body->baseZ = body->posZ = (battle_map_camera_y(gWorld->battleMap) << 8) + body->part->homeY;
        if (body->part->hp != 0)
        {
            path_set_end(body, body->baseX / 0x100, body->baseY / 0x100, 0, -1);
            path_set_accel(body, 0, 0x66);
        }
        body->state = update_pair_link;
    }
}

/* Body state that waits for its progress to finish, then links the body to its partner
   (partner_link_update with mode 0xFF) and switches the body to clear_state. */
void update_pair_link(struct Actor *body)
{
    struct Actor *partner = body->target;

    path_accel_step(body);
    if (body->flags.motion.done)
    {
        partner_link_update(partner, body, 0xFF);
        body->state = clear_state;
    }
}

/* Once the hero's sprite has finished its animation, the hero's body is released. */
void draw_if_visible(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
        actor_release(body);
}

/* Places the body by the focused hero: while the body still has HP it goes to the focus's last position plus
 * the x and y offsets in heroNode (bytes 1 and 2) and the motion is reset. Then its motion starts after
 * (heroNode byte 0 << 2) frames and it goes on to seek_hero. */
void follow_focus_then_pose(struct Actor *body)
{
    struct World *world = gWorld;
    u8 *follow = (u8 *)body->link.heroNode;

    if (body->part->hp != 0)
    {
        u8 offX = follow[1];
        u8 offY = follow[2];

        path_set_end(body, battle_map_camera_x(world->battleMap) + offX,
                     battle_map_camera_y(focus_obj()) + offY, 0, -1);
        path_set_speed(body, 0);
    }
    path_set_speed(body, follow[0] << 2);
    body->state = seek_hero;
}

/* If the body's animation has ended, it gets action 1 (code 0x40C0) and its mode is cleared, slot 0x8C is set
 * to -1, the window shadow REG_BUF_WINOUT (WINOUT) becomes 0xC0FF, and the body goes on to
 * follow_focus_then_pose. */
void hide_and_reset_slot(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 1, 0x40C0, 0);
        body->sprite->flags.bits.mode = ANIM_LOOP;
        play_sound(0x8C, -1);
        REG_BUF_WINOUT = 0xC0FF;
        body->state = follow_focus_then_pose;
    }
}

/* Once the body's animation has ended, sets it to sprite 0x40BE in mode 0 and picks two random pose timers:
 * dx in 30..69 and vars[3] in 50..59. Then the body goes to update_pose_timers. */
void random_timers_init(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 0, 0x40BE, 0);
        body->sprite->flags.bits.mode = ANIM_LOOP;
        body->u.timing = rand_below(0x28, mt19937_next()) + 0x1E;
        body->work.vars[3] = rand_below(0xA, mt19937_next()) + 0x32;
        body->state = update_pose_timers;
    }
}

/* Part step: resets the body's sub-state and its progress speed (motionSpeed, 0x100 = one step a frame), then
 * starts the animation (start_anim_mode2). */
u32 part_step_start_anim_mode2(struct Actor *body)
{
    body->savedState = NULL;
    body->state = start_anim_mode2;
    body->motionSpeed = 0x100;
    return 1;
}

/* Body state that does nothing: clears body->state, so the body stops running a state function. */
void clear_state(struct Actor *body)
{
    body->state = NULL;
}

/* Body state: plays action 2 of sprite 0x40BE, sets the sprite's mode to 1 and waits for the sprite to
 * finish in start_anim_mode3. */
void start_anim_mode2(struct Actor *body)
{
    sprite_set_action(body, 2, 0x40BE, 0);
    body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    body->state = start_anim_mode3;
}

/* When the body's animation has ended, starts action 3 (argument 0x40BE), sets the sprite's mode to 1 and
 * hands the body over to start_anim4_fx. */
void start_anim_mode3(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 3, 0x40BE, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        body->state = start_anim4_fx;
    }
}

/* Body state: once the current animation has finished, plays action 4, sets the sprite's mode to 1, spawns
 * effect 0x11B8 at the body and hands the body to spawn_two_children. */
void start_anim4_fx(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 4, 0x40BE, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        effect_spawn_at(0x11B8, POS_PX(body), body);
        body->state = spawn_two_children;
    }
}

/* Starts a hero body's animation: if its vars[0] is set, plays action 2 when its partner is hero A and
 * action 5 otherwise (sprite mode 1). Then spawns effect 0x11E6 on the body and hands over to
 * follow_hero_anim. */
void start_anim_by_hero(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *partner = body->target;

    if (body->work.vars[0] != 0)
    {
        if (partner == heroA)
        {
            sprite_set_action(body, 2, 0x40BF, 0);
            body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        else
        {
            sprite_set_action(body, 5, 0x40BF, 0);
            body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }
    effect_spawn_at(0x11E6, POS_PX(body), body);
    body->state = follow_hero_anim;
}

/* Starts the attack or hit animation on the sprite that body's partner is pushing, when that sprite is active
 * and the partner is still alive: player A's partner plays action 4, anyone else's plays action 7. */
void start_anim_by_partner(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *partner = body->target;

    if (body->sprite->flags.bits.animDone)
    {
        if (partner == heroA)
        {
            sprite_set_action(body, 4, 0x40BF, 0);
            body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        else
        {
            sprite_set_action(body, 7, 0x40BF, 0);
            body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (body->part->hp != 0)
        {
            body->motionStart = PROGRESS_FULL;
            body->progress = 0;
            body->flags.motion.done = 0;
        }
        body->state = fx_then_stop;
    }
}

/*
 * State after start_anim_by_partner: steps the timed progress; once it is done it spawns effect
 * 0x11F0 and, while the body still has HP, starts a new progress run of 40 frames, then goes on to
 * spawn_child_anim.
 */
void fx_then_stop(struct Actor *body)
{
    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        effect_spawn_at(0x11F0, POS_PX(body), body);
        if (body->part->hp != 0)
        {
            body->motionStart = UDIV(PROGRESS_FULL, 40);
            body->progress = 0;
            body->flags.motion.done = 0;
        }
        body->state = spawn_child_anim;
    }
}

/* Steps the timed progress and, once a finished animation is due, goes back to action 0. When the progress is
 * done it turns to the other hero, if that one is still in play: it becomes the partner and gets a linked
 * 0x40C2 child that starts in rise_stop at once. Either way wait_child_gone takes over. */
void choose_hero_target(struct Actor *body)
{
    u8 unused[4];
    struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *heroB = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = body->target;

    path_advance_flagged(body);
    if (body->sprite->anim != 0 && body->sprite->flags.bits.animDone)
        sprite_set_action(body, 0, 0, 0);
    if (body->flags.motion.done)
    {
        if (target == heroA && heroB->mode.bits.side == SIDE_HERO)
            target = heroB;
        else if (target == heroB && heroA->mode.bits.side == SIDE_HERO)
            target = heroA;
        else
            target = NULL;
        if (target != NULL)
        {
            struct Actor *child;

            body->target = target;
            child = actor_spawn_child(body, 0x40C2, target);
            child->state = rise_stop;
            rise_stop(child);
        }
        body->state = wait_child_gone;
    }
}

/* End of a hero's rise: nudges y by 0x100 and sets z to the 0x2600 hover height. A living hero
   (data->hp != 0) restarts its progress, which runs over 24 frames, then it moves on to start_anim1. */
void rise_stop(struct Actor *body)
{
    body->posY += 0x100;
    body->posZ = 0x2600;
    if (body->part->hp != 0)
    {
        body->motionStart = UDIV(PROGRESS_FULL, 24);
        body->progress = 0;
        body->flags.motion.done = 0;
    }
    body->state = start_anim1;
}

/* Waits for the body's sprite to be set up (anim != 0) and its animation to end, then resets it to action 0.
 * Once the body has no child left, it goes idle (state 0). */
void wait_child_gone(struct Actor *body)
{
    if (body->sprite->anim != 0)
    {
        if (!body->sprite->flags.bits.animDone)
            return;
        sprite_set_action(body, 0, 0, 0);
    }
    if (body->child == NULL)
        body->state = NULL;
}

/* Once the motion has started, spawns the rising child (art 0x40C2) linked to the partner and starts its
 * rise. A body with an effect gives up its handle and active flag, then moves on to choose_hero_target. */
void spawn_child_anim(struct Actor *body)
{
    struct Actor *partner = body->target;
    struct Actor *child;
    void (*riseAnim)(struct Actor *body);

    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        child = actor_spawn_child(body, 0x40C2, partner);
        child->state = rise_anim1;
        child->state(child);
        if (body->part->hp != 0)
        {
            body->motionStart = 0x4000;
            body->progress = 0;
            body->flags.motion.done = 0;
        }
        body->state = choose_hero_target;
    }
}

/* Once the body's link timer has run out, or its animation has ended, clear slot 0x65 and start the follow
 * animation: anim 3 when the partner is hero A, anim 6 otherwise. Either way the sprite's mode is set to 1
 * and the state becomes start_anim_by_partner. */
void follow_hero_anim(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *partner = body->target;

    if (body->work.vars[0] == 0 || body->sprite->flags.bits.animDone)
    {
        play_sound(0x65, -1);
        if (partner == hero_a)
        {
            sprite_set_action(body, 3, 0x40BF, 0);
            body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            body->state = start_anim_by_partner;
        }
        else
        {
            sprite_set_action(body, 6, 0x40BF, 0);
            body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            body->state = start_anim_by_partner;
        }
    }
}

/* the art (sprite set) of the strike attach_to_heroes drops on each hero */
#define ART_HERO_STRIKE 0x40C2

/* Part step: switches the body to start_anim_by_hero at normal speed (0x100) and returns 1 to say it
 * changed state. */
u32 part_step_start_anim_by_hero(struct Actor *body)
{
    body->savedState = NULL;
    body->state = start_anim_by_hero;
    body->motionSpeed = 0x100;
    return 1;
}

/* Advances the body's motion (path_advance_flagged). Once that motion has finished, plays animation 1
 * with flag 0x40C2 and sprite mode 1, clears slot 0x15D to -1 and moves on to fx_at_partner_a. */
void start_anim1(struct Actor *body)
{
    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        sprite_set_action(body, 1, 0x40C2, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound(0x15D, -1);
        body->state = fx_at_partner_a;
    }
}

/* Rising step: lifts the body by 0x100 and sets its height to 0x2600, plays animation 1 with art 0x40C2
 * and sprite mode 1, clears slot 0x15D to -1, and moves on to fx_at_partner_b. */
void rise_anim1(struct Actor *body)
{
    body->posY += 0x100;
    body->posZ = 0x2600;
    sprite_set_action(body, 1, 0x40C2, 0);
    body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    play_sound(0x15D, -1);
    body->state = fx_at_partner_b;
}

/* Once the body's animation has ended (the strike has landed), plays the strike art (0x40C2) on the body,
 * spawns effect 0x1202 at the partner's position and hands over to link_anim3_a. */
void fx_at_partner_a(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 2, 0x40C2, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        body->state = link_anim3_a;
    }
}

/* Once the sprite's animation has ended, plays the hero strike art on this body, switches its sprite mode to
 * 1, spawns the partner's hit effect at the partner's position, and moves on to link_anim3_b. */
void fx_at_partner_b(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 2, ART_HERO_STRIKE, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        body->state = link_anim3_b;
    }
}

/* Link attack, first half: once the partner is at its link-pose height (targetZ 0, mode 2) the body is linked
 * to it. When the body's animation has ended (the strike has landed), it plays the hero strike art, switches
 * its sprite mode to 1 and moves on to draw_if_visible_b. */
void link_anim3_a(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (partner->baseZ == 0 && (partner->mode.bits.side == SIDE_HERO && partner->mode.bits.hold == 0))
    {
        partner_link_update(body, partner, 0xFF);
    }
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 3, ART_HERO_STRIKE, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        body->state = draw_if_visible_b;
    }
}

/* Partner-link step: when the partner is linked (targetZ 0, mode bits 1-5 equal 2) it updates the link with
 * mode 0xFF. Once the sprite reaches its end flag, it plays action 3 and switches to draw_if_visible_c. */
void link_anim3_b(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (partner->baseZ == 0 && (partner->mode.bits.side == SIDE_HERO && partner->mode.bits.hold == 0))
    {
        partner_link_update(body, partner, 0xFF);
    }
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 3, 0x40C2, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        body->state = draw_if_visible_c;
    }
}

/* Releases the actor once its sprite's animation has played out. */
void draw_if_visible_b(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        actor_release(body);
    }
}

/* State handler: once the body's sprite has its done bit (0x8) set, release the body. */
void draw_if_visible_c(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        actor_release(body);
    }
}

/* Waits until the body's sprite is visible, then starts action 0xA (with flag 0x40BF) and sets the
   sprite's mode to 1. A body with an effect also drops its handle and clears its active flag. Then it
   goes on to attach_to_heroes. */
void start_anim10(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 0xA, 0x40BF, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        if (body->part->hp != 0)
        {
            body->motionStart = 0x4000;
            body->progress = 0;
            body->flags.motion.done = 0;
        }
        body->state = attach_to_heroes;
    }
}

/* Once the caster's motion has finished: plays effect 0x11F0 at its position and drops a strike
 * (ART_HERO_STRIKE, starting in rise_stop_b) on each hero whose mode is 2, making that hero the
 * caster's partner; then waits for the strikes to end (wait_child_idle). */
void attach_to_heroes(struct Actor *body)
{
    struct ActorPart *heroA = gWorld->slots[SLOT_MARIO];
    struct Actor *bodyA = &heroA->body;
    struct ActorPart *heroB = gWorld->slots[SLOT_LUIGI];
    struct Actor *bodyB = &heroB->body;
    struct Actor *strike;
    void (*firstState)(struct Actor *body);

    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        effect_spawn_at(0x11F0, POS_PX(body), body);
        if (heroA->body.mode.bits.side == SIDE_HERO)
        {
            body->target = bodyA;
            strike = actor_spawn_child(body, ART_HERO_STRIKE, bodyA);
            firstState = rise_stop_b;
            strike->state = firstState;
            firstState(strike);
        }
        if (heroB->body.mode.bits.side == SIDE_HERO)
        {
            body->target = bodyB;
            strike = actor_spawn_child(body, ART_HERO_STRIKE, bodyB);
            firstState = rise_stop_b;
            strike->state = firstState;
            firstState(strike);
        }
        body->state = wait_child_idle;
    }
}

// Once the body's animation has ended, plays its ART_HERO_STRIKE action 2 and spawns effect 0x1202 at the
// partner. A partner that's on the ground and idle in mode 2 is linked to the body (mask 0xFF), then the body
// moves on to start_anim3_c.
void fx_at_partner_link(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 2, ART_HERO_STRIKE, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        if (partner->baseZ == 0 && (partner->mode.bits.side == SIDE_HERO && partner->mode.bits.hold == 0))
        {
            partner_link_update(body, partner, 0xFF);
        }
        body->state = start_anim3_c;
    }
}

/* Once the body's animation has ended, plays its ART_HERO_STRIKE action 3 and moves on to draw_if_visible_d. */
void start_anim3_c(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 3, ART_HERO_STRIKE, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        body->state = draw_if_visible_d;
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
        body->motionStart = UDIV(0x4000, 0x28);
        body->progress = 0;
        body->flags.motion.done = 0;
    }
    body->state = start_anim1_b;
}

/* Waits for the body's sprite to go idle. For a sprite of kind != 0 whose animation has ended, it plays
 * action 0 (param 0x40BF) and sets the sprite mode to 0. Once the body has no child left, its state is
 * cleared. */
void wait_child_idle(struct Actor *body)
{
    if (body->sprite->anim != 0)
    {
        if (!body->sprite->flags.bits.animDone)
        {
            return;
        }
        sprite_set_action(body, 0, 0x40BF, 0);
        body->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (body->child == NULL)
    {
        body->state = NULL;
    }
}

/* Part step that hands the body over to animation step 8 (fx_anim8), clearing savedState and setting motionSpeed to
 * 0x100 first. Returns 1. */
u32 part_step_fx_anim8(struct Actor *body)
{
    body->savedState = NULL;
    body->state = fx_anim8;
    body->motionSpeed = 0x100;
    return 1;
}

/* Once the sprite's current animation has ended, releases the body (the name says "draw", but it only
 * frees). */
void draw_if_visible_d(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        actor_release(body);
    }
}

/* Advances the body's progress. Once the motion has finished, it starts action 1 on the sprite, sets the
 * sprite's mode to 1, sets slot 0x15D to -1 and hands over to fx_at_partner_link. */
void start_anim1_b(struct Actor *body)
{
    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        sprite_set_action(body, 1, 0x40C2, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound(0x15D, -1);
        body->state = fx_at_partner_link;
    }
}

/* Animation step 8: when the body has a linked timer, plays art 0x40BF with sprite mode 1; then
 * always spawns effect 0x11E6 at the body's position and moves on to start_anim9. */
void fx_anim8(struct Actor *body)
{
    if (body->work.vars[0] != 0)
    {
        sprite_set_action(body, 8, 0x40BF, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    effect_spawn_at(0x11E6, POS_PX(body), body);
    body->state = start_anim9;
}

/* Animation step 9: once the body's vars[0] is 0 or its animation has ended, plays sound 0x65, plays art
 * 0x40BF with sprite mode 1, then moves on to start_anim10. */
void start_anim9(struct Actor *body)
{
    if (body->work.vars[0] == 0 || body->sprite->flags.bits.animDone)
    {
        play_sound(0x65, -1);
        sprite_set_action(body, 9, 0x40BF, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        body->state = start_anim10;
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

    if (body->sprite->flags.bits.animDone)
    {
        sprite_hide(body->sprite);
        if (body->part->hp != 0)
        {
            body->motionStart = UDIV(0x4000, 0x20);
            body->progress = 0;
            body->flags.motion.done = 0;
        }
        period = rand_below(20, mt19937_next()) + 70;
        phase = rand_below(period, mt19937_next());
        body->vx = ((rand_below(1, mt19937_next()) + 3) << 8) | (period - phase);
        half = period / 2;
        phaseB = phase - half;
        if (phase < half)
        {
            phaseB = phase + half;
        }
        phase = phaseB;
        body->vy = ((rand_below(1, mt19937_next()) + 3) << 8) | (period - phase);
        body->vz = rand_below(15, mt19937_next()) + 35;
        body->state = wander_step;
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
    s32 delay;

    heroA = &gWorld->slots[SLOT_MARIO]->body;
    heroB = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        if ((u8)body->vx != 0)
        {
            body->vx--;
        }
        else if (body->vx & 0xFF00)
        {
            body->vx -= 0x100;
            delay = rand_below(20, mt19937_next()) + 70;
            body->vx = delay + body->vx;
            delay = rand_below(15, mt19937_next()) + 35;
            body->vz = delay + body->vz;
            body->target = heroA;
            shot = actor_spawn_child(body, 0x40C4, NULL);
            launch = set_focus_pos_a;
            shot->state = launch;
            launch(shot);
        }
        if ((u8)body->vy != 0)
        {
            body->vy--;
        }
        else if (body->vy & 0xFF00)
        {
            body->vy -= 0x100;
            delay = rand_below(20, mt19937_next()) + 70;
            body->vy = delay + body->vy;
            delay = rand_below(15, mt19937_next()) + 35;
            body->vz = delay + body->vz;
            body->target = heroB;
            shot = actor_spawn_child(body, 0x40C4, NULL);
            launch = set_focus_pos_b;
            shot->state = launch;
            launch(shot);
        }
        if (body->vz != 0)
        {
            body->vz = body->vz - 1;
        }
        else if (body->vx != 0 && body->vy != 0)
        {
            delay = rand_below(15, mt19937_next()) + 35;
            body->vz = delay + body->vz;
            body->target = NULL;
            shot = actor_spawn_child(body, 0x40C4, NULL);
            launch = set_focus_pos_c;
            shot->state = launch;
            launch(shot);
        }
        if ((body->vx | body->vy | body->vz) == 0)
        {
            body->state = free_data_done;
        }
    }
}

/* First state of a barrage shot aimed at hero A (spawned by wander_step): puts the shot 256 px right
 * of the camera (gWorld->focus) at height 120, flies it towards hero A's lane (camera + 224, 92,
 * height 60) when the data has an effect, plays sounds 0x88 and 0x8D (play_sound) and goes on to
 * the next leg (fx_only_c). */
void set_focus_pos_a(struct Actor *body)
{
    s32 destX;

    body->posX = battle_map_camera_x(gWorld->battleMap) * 0x100 + 0x10000;
    body->baseX = body->posX;
    body->posZ = 0x7800;
    body->baseZ = 0x7800;
    body->showFlags.bits.shadow = 1;
    if (body->part->hp != 0)
    {
        destX = battle_map_camera_x(gWorld->battleMap) + 0xE0;
        path_set_end(body, destX, battle_map_camera_y(gWorld->battleMap) + 0x5C, 0x3C, -1);
        path_set_speed(body, 0x140);
    }
    play_sound(0x88, -1);
    play_sound(0x8D, -1);
    body->state = fx_only_c;
}

static inline void *world_focus(struct World *world)
{
    return world->battleMap;
}

/* Per-frame update while the actor is being released: steps its motion and, once its release
 * flag (0x20) is set, detaches the partner, puts the release effect on the focus object (when
 * the data asks for one) and switches to the off-screen state. */
void release_fx_a(struct Actor *body)
{
    struct World **world = &gWorld;
    struct Actor *partner = body->target;

    path_step(body);
    if (body->flags.motion.done)
    {
        if (partner != NULL)
        {
            contact_list_add(body, NULL);
        }
        if (body->part->hp != 0)
        {
            path_set_end(body, battle_map_camera_x(world_focus(*world)) + 0x36,
                         battle_map_camera_y(world_focus(*world)) + 0x5c, 10, -1);
            path_set_speed(body, 0x2c0);
        }
        body->state = check_offscreen_b;
    }
}

/* Puts the body 256 px right of the focus object's last x, 120 px up (z), and, while its data has
   an effect, sends it at speed 0x140 to (focus x + 210, focus y + 124) at height 60. Plays sounds
   0x88 and 0x8D (play_sound), then waits in fx_only_b. */
void set_focus_pos_b(struct Actor *body)
{
    s32 x;

    /* positions are 24.8 fixed point */
    body->posX = battle_map_camera_x(gWorld->battleMap) * 0x100 + 0x10000;
    body->baseX = body->posX;
    body->posZ = 0x7800;
    body->baseZ = 0x7800;
    if (body->part->hp != 0)
    {
        x = battle_map_camera_x(gWorld->battleMap) + 0xD2;
        path_set_end(body, x, battle_map_camera_y(gWorld->battleMap) + 0x7C, 0x3C, -1);
        path_set_speed(body, 0x140);
    }
    play_sound(0x88, -1);
    play_sound(0x8D, -1);
    body->state = fx_only_b;
}

void release_fx_b(struct Actor *body)
{
    struct World **world = &gWorld;
    struct Actor *partner = body->target;

    /* Steps the effect. Once its release flag (0x20) is set, it notifies the partner if there is one,
     * moves to the spot over the focus if it has an effect, then hands over to check_offscreen. */
    path_step(body);
    if (body->flags.motion.done)
    {
        if (partner != NULL)
        {
            contact_list_add(body, NULL);
        }
        if (body->part->hp != 0)
        {
            path_set_end(body, battle_map_camera_x(world_focus(*world)) + 0x28,
                         battle_map_camera_y(world_focus(*world)) + 0x7c, 10, -1);
            path_set_speed(body, 0x2c0);
        }
        body->state = check_offscreen;
    }
}

/* Puts the body 256 px right of the focus object's last x, 120 px up (z), and, while its data has
   an effect, sends it at speed 0xC0 to (focus x + 217, focus y + 108) at height 60. Plays sounds
   0x88 and 0x8D (play_sound), then flies on in fx_only_a. */
void set_focus_pos_c(struct Actor *body)
{
    s32 x;

    /* positions are 24.8 fixed point */
    body->posX = battle_map_camera_x(gWorld->battleMap) * 0x100 + 0x10000;
    body->baseX = body->posX;
    body->posZ = 0x7800;
    body->baseZ = 0x7800;
    if (body->part->hp != 0)
    {
        x = battle_map_camera_x(gWorld->battleMap) + 0xD9;
        path_set_end(body, x, battle_map_camera_y(gWorld->battleMap) + 0x6C, 0x3C, -1);
        path_set_speed(body, 0xC0);
    }
    play_sound(0x88, -1);
    play_sound(0x8D, -1);
    body->state = fx_only_a;
}

/* Steps the body's motion. While its flag 0x20 is set, it places the effect at the focus's last position
 * (offset to the effect's spot), starts its motion, and then follows the focus while the effect plays. */
void fx_only_a(struct Actor *body)
{
    struct World **world = &gWorld;

    path_step(body);
    if (body->flags.motion.done)
    {
        if (body->part->hp != 0)
        {
            path_set_end(body, battle_map_camera_x(world_focus(*world)) + 0xb1,
                         battle_map_camera_y(world_focus(*world)) + 0x6c, 0x18, -1);
            path_set_speed(body, 0x100);
        }
        body->state = follow_focus_while_effect;
    }
}

/* Steps the body's motion, then releases the body once its sprite's offset plus boxMaxX is no longer positive
 * (the sprite has gone off screen). */
void check_offscreen(struct Actor *body)
{
    path_coarse_step(body);
    if (body->sprite->x + body->boxMaxX <= 0)
    {
        actor_release(body);
    }
}

/* Steps the body's motion. Once its flag 0x20 is set, and its data has an effect, places it at the focus
 * object's last position plus (0xAA, 0x7C), then waits in place_on_focus_a. */
void fx_only_b(struct Actor *body)
{
    struct World **world = &gWorld;
    s32 focusX;

    path_step(body);
    if (body->flags.motion.done)
    {
        if (body->part->hp != 0)
        {
            focusX = battle_map_camera_x(world_focus(*world)) + 0xaa;
            path_set_end(body, focusX, battle_map_camera_y(world_focus(*world)) + 0x7c, 0x18, -1);
            path_set_speed(body, 0x180);
        }
        body->state = place_on_focus_a;
    }
}

/* Steps the body's motion, then releases the body once its sprite position plus boxMaxX is at or past the
 * screen edge (<= 0). Same as check_offscreen. */
void check_offscreen_b(struct Actor *body)
{
    path_coarse_step(body);
    if (body->sprite->x + body->boxMaxX <= 0)
    {
        actor_release(body);
    }
}

/* Steps the effect's motion. When it has finished and its data asks for an effect, it places the effect
   targets at the focus object's last position (offset +0xB8, +0x5C), starts a 0x180 motion, then hands
   over to place_on_focus_b. */
void fx_only_c(struct Actor *body)
{
    struct World **world = &gWorld;
    s32 focusX;

    path_step(body);
    if (body->flags.motion.done)
    {
        if (body->part->hp != 0)
        {
            focusX = battle_map_camera_x(world_focus(*world)) + 0xb8;
            path_set_end(body, focusX, battle_map_camera_y(world_focus(*world)) + 0x5c, 0x18, -1);
            path_set_speed(body, 0x180);
        }
        body->state = place_on_focus_b;
    }
}

/* Final state of a body whose child has gone: releases its data object and removes that object from the
 * task list. */
void free_data_done(struct Actor *body)
{
    if (body->child == NULL)
    {
        part_release(body->part);
        part_leave_ring(body->part);
    }
}

/* Part step: switches the body to set_anim_0b_mode1 at normal speed (0x100) and returns 1 to say it
 * changed state. */
u32 part_step_set_anim_0b_mode1(struct Actor *body)
{
    body->savedState = NULL;
    body->state = set_anim_0b_mode1;
    body->motionSpeed = 0x100;
    return 1;
}

/* Follows the focus while the body's flag 0x20 is set: if its data has an effect, places the body's targets
 * at the focus's last position (+137, +108) and starts a motion at speed 0x140. Then the body moves on to
 * place_on_focus_c. */
void follow_focus_while_effect(struct Actor *body)
{
    struct World **world = &gWorld;
    s32 spotX;

    path_step(body);
    if (body->flags.motion.done)
    {
        if (body->part->hp != 0)
        {
            spotX = battle_map_camera_x(world_focus(*world)) + 0x89;
            path_set_end(body, spotX, battle_map_camera_y(world_focus(*world)) + 0x6c, 10, -1);
            path_set_speed(body, 0x140);
        }
        body->state = place_on_focus_c;
    }
}

/* Steps the body's motion. While its flag 0x20 is set, it places the effect at the focus's last position
 * (offset to the effect's spot), starts its motion, and then hands the body to release_fx_b. */
void place_on_focus_a(struct Actor *body)
{
    struct World **worldRef = &gWorld;
    s32 x;
    s32 y;

    path_step(body);
    if (body->flags.motion.done)
    {
        if (body->part->hp != 0)
        {
            x = battle_map_camera_x(world_focus(*worldRef)) + 0x82;
            y = battle_map_camera_y(world_focus(*worldRef)) + 0x7c;
            path_set_end(body, x, y, 10, -1);
            path_set_speed(body, 0x200);
        }
        body->state = release_fx_b;
    }
}

/* Steps the body's motion. Once its flag 0x20 is set, and its data has an effect, places it at the
 * focus object's last position plus (0x90, 0x5C) and sets its motion speed to 0x200. Then waits in
 * release_fx_a. */
void place_on_focus_b(struct Actor *body)
{
    struct World **world = &gWorld;
    s32 targetX;

    path_step(body);
    if (body->flags.motion.done)
    {
        if (body->part->hp != 0)
        {
            targetX = battle_map_camera_x(world_focus(*world)) + 0x90;
            path_set_end(body, targetX, battle_map_camera_y(world_focus(*world)) + 0x5c, 10, -1);
            path_set_speed(body, 0x200);
        }
        body->state = release_fx_a;
    }
}

/* Starts action 0xB on the body's sprite (key 0x40BF), sets the sprite's flag mode to 1, and hands the
 * body to anim_0c_fx_at_pos, which waits for the animation to end. */
void set_anim_0b_mode1(struct Actor *body)
{
    sprite_set_action(body, 0xB, 0x40BF, 0);
    body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    body->state = anim_0c_fx_at_pos;
}

/* Steps the body's motion. Once its flag 0x20 is set, and its data has an effect, places it at the focus
 * object's last position plus (0x2F, 0x6C), then waits in remove_when_expired. */
void place_on_focus_c(struct Actor *body)
{
    struct World **worldPtr = &gWorld;
    s32 focusX;
    s32 focusY;

    path_step(body);
    if (body->flags.motion.done)
    {
        if (body->part->hp != 0)
        {
            focusX = battle_map_camera_x(world_focus(*worldPtr)) + 0x2F;
            focusY = battle_map_camera_y(world_focus(*worldPtr)) + 0x6C;
            path_set_end(body, focusX, focusY, 10, -1);
            path_set_speed(body, 0x14C);
        }
        body->state = remove_when_expired;
    }
}

void anim_0c_fx_at_pos(struct Actor *body)
{
    /* Once the sprite's animation is over, takes action 0xC, switches the sprite to mode 1, sets slot 0xD5 to
     * -1, plays effect 0x1B78 at the body's position, then goes on to start_wander_timers. */
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 0xC, 0x40BF, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound(0xD5, -1);
        effect_spawn_at(0x1B78, POS_PX(body), body);
        body->state = start_wander_timers;
    }
}

/* Steps the body's motion each frame. Releases the body once its sprite's x plus the body's boxMaxX (its
 * remaining lifetime) is 0 or less. */
void remove_when_expired(struct Actor *body)
{
    path_coarse_step(body);
    if (body->sprite->x + body->boxMaxX <= 0)
    {
        actor_release(body);
    }
}
