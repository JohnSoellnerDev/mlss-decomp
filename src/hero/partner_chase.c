/* Hero partner chase and item throw: the thrown body flies to its partner, the pose switch, and
 * the item's effect on the target. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "struct/actor.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "struct/actor_touch_flags.h"
#include "system/ram_routines.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/partner_chase.h"
#include "menu/char_menu.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/pair_start.h"
#include "hero/body_steps.h"

// HeroData.slot of the brothers: ~ their index (in World.list and the byte table at World + 0x34E)

// Actor.mode bits 1-2

// HeroData.input: statuses that keep a brother from reacting

// sprite_set_action animation sets of the brothers
#define ANIM_SET_HERO_A 0x2022
#define ANIM_SET_HERO_B 0x2051

struct Actor;
struct Actor;

/* Links the body to the partner that touched it (lookup_part sets body->partner first): flags the
 * world as moving, runs the body's leave callback (keeping its partner and anim), puts it back on the
 * object list with the partner's contact handlers, resets its jump, rate and side, and waits in
 * partner_wait_after_connect. Returns 1. */
u32 actor_init_linked(struct Actor *self)
{
    struct Actor *target;
    const struct Attack *attack;

    gWorld->brosFlags.bits.showButtons = 1;
    self->work.vars[3] = 0;
    target = self->target;
    attack = self->attack;
    if (self->handler68 != NULL)
    {
        self->handler68(self);
    }
    self->target = target;
    self->attack = attack;
    obj_list_push_default(self);
    self->touchFlags.bits.skipHurt = 0;
    self->touchFlags.bits.hitOnce = 0;
    self->handlers[0] = partner_link_hook;
    self->handlers[1] = contact_check;
    self->handlers[2] = contact_check;
    self->handlers[3] = contact_check;
    self->jumpInit = 0x1AA8;
    self->vx = 0x200;
    self->vy = 0;
    /* the test only reads the target's slot; both arms store the same value */
    if (target->part->id == PART_ID_MARIO)
    {
        target->dh = 0x300;
    }
    else
    {
        target->dh = 0x300;
    }
    self->savedState = NULL;
    self->state = partner_wait_after_connect;
    self->motionSpeed = 0x100;
    return 1;
}

// Picks a random partner among the world's six bodies: one in mode 4, not this body, and lower than its
// boxMaxZ (in px), each with the same chance (reservoir sampling). Heads to the partner's target, or 100 px
// right of its own target when there is none, at the current rate, which then grows by 0x4C up to 0x380.
// Starts action 0xA and waits 10 frames in partner_move_a.
void pick_random_partner(struct Actor *self)
{
    struct Actor *partner = NULL;
    struct Actor *candidate;
    s32 count = 0;
    s32 slot;
    for (slot = 0; slot < 6; slot++)
    {
        candidate = &gWorld->slots[slot]->body;
        if (candidate->mode.bits.side == SIDE_ENEMY && candidate != self &&
            candidate->posZ < (self->boxMaxZ << 8))
        {
            /* keep the count-th candidate with chance 1/count */
            count++;
            if (rand_below(count, mt19937_next()) == 0)
            {
                partner = candidate;
            }
        }
    }
    self->target = partner;
    if (partner != NULL)
    {
        place_targets(self, partner->baseX / 0x100, partner->baseY / 0x100, 0, -1);
    }
    else
    {
        place_targets(self, self->baseX / 0x100 + 100, self->baseY / 0x100, 0, -1);
    }
    set_motion_start(self, self->vx);
    self->vx += 0x4C;
    if (self->vx > 0x380)
    {
        self->vx = 0x380;
    }
    sprite_set_action(self, 0xA, 0, 0);
    self->sprite->oam.bits.flipX = 0;
    self->vz = 10;
    self->state = partner_move_a;
}

// Flies toward the partner chosen by pick_random_partner, leaving trail effect 0x1CF0
// every 10 frames, and stops once it leaves the screen vertically. When it hits the
// partner it shows the hit (effect 0x1D00) and bounces back toward hero A or B (switching
// to the other hero when that one is in mode 2), 0x4C faster (up to 0x380) and mirrored,
// then keeps flying in move_until_offscreen.
void partner_move_a(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 screenY;
    u16 savedC8;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    step_motion_d(self);
    if (--self->vz < 0)
    {
        effect_spawn_at(0x1CF0, POS_PX(self), self);
        self->vz = 10;
    }
    screenY = self->sprite->x;
    if (screenY + self->boxMaxX <= 0 || screenY + self->boxMinX > 0xEF)
    {
        self->state = NULL;
        gWorld->brosFlags.bits.showButtons = 0;
        return;
    }
    if (search_frame_pairs(self, target) == 0)
    {
        return;
    }
    savedC8 = self->hitStatus;
    sprite_objects_obj_show_at(self, target, (self->work.vars[3] << 1) + 6);
    self->hitStatus = savedC8;
    effect_spawn_at(0x1D00, POS_PX(self), self);
    if (self->vy == 0)
    {
        if (luigi->mode.bits.side == SIDE_HERO)
        {
            self->vy = 1;
        }
    }
    else if (mario->mode.bits.side == SIDE_HERO)
    {
        self->vy = 0;
    }
    target = (self->vy == 0) ? mario : luigi;
    self->target = target;
    if (target != NULL)
    {
        place_targets(self, target->baseX / 0x100, target->baseY / 0x100, 0, -1);
    }
    else
    {
        place_targets(self, self->baseX / 0x100 - 0x64, self->baseY / 0x100, 0, -1);
    }
    set_motion_start(self, self->vx);
    self->vx += 0x4C;
    if (self->vx > 0x380)
    {
        self->vx = 0x380;
    }
    self->sprite->oam.bits.flipX = 1;
    self->vz = 10;
    self->state = move_until_offscreen;
}

/* Keeps the hero moving until its sprite is off the top or bottom of the screen, then stops it.
 * While it moves, effect 0x1CE7 is spawned at the body every 10 frames (body->timer). */
void move_until_offscreen(struct Actor *self)
{
    s32 screenY;

    step_motion_d(self);
    if (--self->vz < 0)
    {
        effect_spawn_at(0x1CE7, POS_PX(self), self);
        self->vz = 10;
    }
    screenY = self->sprite->x;
    if (screenY + self->boxMaxX <= 0 || screenY + self->boxMinX > 0xEF)
    {
        self->state = NULL;
        gWorld->brosFlags.bits.showButtons = 0;
    }
}

/* Sets the body's next state to visible_action_8, the step that runs once the partner has connected. */
void partner_wait_after_connect(struct Actor *self)
{
    self->state = visible_action_8;
}

// Hero contact check: a non-zero query_contact result is returned as it is. Otherwise the
// body's side comes from the other body's slot (-1 means side 0), the body picks a random
// partner if the other is to its left (else it starts its motion at rate + 0x4C), its link
// count goes up and its action is cleared. Returns -2.
s32 contact_check(struct Actor *body, struct Actor *other, s32 kind)
{
    s32 result;
    s16 rate;
    s32 speed;

    result = query_contact(body, other, kind);
    if (result != 0)
    {
        return result;
    }
    if (other->part->id == PART_ID_MARIO)
    {
        body->vy = 0;
    }
    else
    {
        body->vy = 1;
    }
    if (other->baseX < body->baseX)
    {
        body->state = pick_random_partner;
    }
    else
    {
        rate = body->vx;
        speed = rate + 0x4C;
        if (speed > 0x380)
            speed = 0x380;
        set_motion_start(body, rate + 0x4C);
    }
    body->work.vars[3]++;
    body->mode.bits.hold = 0;
    return -2;
}

/* Contact handler of the body: links the body to its partner (partner_link_update with a and b), then spawns
 * effect 0x1CF9 at the body's position in pixels. Returns 0. */
s32 partner_link_hook(struct Actor *body, struct Actor *partner, s32 kind)
{
    partner_link_update(body, partner, kind);
    effect_spawn_at(0x1CF9, POS_PX(body), body);
    return 0;
}

/* Once the hero's sprite animation has finished, plays sprite action 8 and moves on to visible_action_9. */
void visible_action_8(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 8, 0, 0);
        self->state = visible_action_9;
    }
}

/* Hero state: when the sprite's current animation has finished, starts action 9, clears the sprite's mode
 * bits, and moves the hero to noop_after_visible_action_9. */
void visible_action_9(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 9, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->state = noop_after_visible_action_9;
    }
}

/* Final hero state after visible_action_9: nothing left to do, the hero stays here. */
void noop_after_visible_action_9(struct Actor *self)
{
}

/* Starts a bros move with pair_place_targets. */
u32 pair_begin(struct Actor *self)
{
    START_HERO_ATTACK(self, pair_place_targets);
    return 1;
}

/* For each hero body whose mode bits 1-2 are 2: places its targets from its data (X, Y, height
 * divided by 0x100), starts the motion at 0x200, picks action SPRITE_MARIO_REST or SPRITE_LUIGI_REST by the data slot,
 * faces it along its span and clears the sprite mode, then hands it to enter_finish_rebuild. The
 * calling body resumes with hold_roll_handle. */
void pair_place_targets(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    u8 *modeA;

    /* Hero A: the setup and its mode check, then the pose and finish steps, are each grouped in a
     * do-while(0) block; hero A is skipped unless its mode bits 1-2 are 2. */
    do
    {
        marioPart = gWorld->slots[SLOT_MARIO];
        mario = &marioPart->body;
        luigi = &gWorld->slots[SLOT_LUIGI]->body;
        modeA = &marioPart->body.mode.byte;
        if ((*modeA & 6) != 2)
            goto hero_b;
    } while (0);
    HERO_WALK_HOME(mario, 0x200);
    do
    {
        if ((*modeA & 6) == 2 || (*modeA & 6) == 4)
        {
            HERO_REST_POSE(mario);
        }
        if ((*modeA & 6) == 2 || (*modeA & 6) == 4)
        {
            HERO_END_ACTION(mario);
        }
    } while (0);
hero_b:
    if (luigi->mode.bits.side == SIDE_HERO)
    {
        HERO_WALK_HOME(luigi, 0x200);
        HERO_REST_AND_END(luigi);
    }
    self->savedState = hold_roll_handle;
}

/* Runs when a hero's held move resumes. For a body on SIDE_HERO or SIDE_ENEMY it sets
 * the handle to 0x4000 / 8, restarts the phase at 0 and clears the motion-active bit (flags79 bit 5),
 * then hands over to move_progress_check. */
void hold_roll_handle(struct Actor *self)
{
    if (self->mode.bits.side == SIDE_HERO || self->mode.bits.side == SIDE_ENEMY)
    {
        START_PATH(self, 8);
    }
    self->state = move_progress_check;
}

/* Once a hero's move has run out, starts what follows it for the current item: type 3 starts hero_start_move,
 * kind 2 spawns a marker child, and anything else puts the hero in its on-field pose (brother B's animation
 * set, brother A's own one for hero A) before pair_choose_partner. */
void move_progress_check(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    const struct ItemEntry *item;
    s32 action;

    state_stack_advance_progress(self);
    if (self->flags.motion.done)
    {
        item = gWorld->usedItem;
        if (item->kind == ITEM_KIND_REVIVE)
        {
            hero_start_move(self);
        }
        else if (item->icon == 2)
        {
            spawn_marker_child(self);
        }
        else
        {
            if (self->mode.bits.side == SIDE_HERO)
            {
                action = ANIM_SET_HERO_B;
                if (self == mario)
                {
                    action -= ANIM_SET_HERO_B - ANIM_SET_HERO_A;
                }
                sprite_set_action(self, 0, action, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            self->state = pair_choose_partner;
        }
    }
}

/* When the pair's flag 8 is set: spawns one or two linked copies of the body (offset by 0x1000 in X
   and Z), passes the partner role to the other hero when the level's switch byte is set, starts
   the matching hero actions and sets the body's chase state. */
void pair_choose_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *child;
    s32 spawned;
    s32 actionId;
    s32 modeBits;

    if (self->sprite->flags.bits.animDone)
    {
        spawned = 0;
        for (; spawned < 2; spawned++)
        {
            child = obj_spawn_linked(self, 0x4188 + gWorld->usedItem->icon, NULL);
            child->showFlags.bits.shadow = 1;
            child->posX += 0x1000;
            child->baseX = child->posX;
            child->baseY = child->posY;
            child->posZ += 0x1000;
            child->baseZ = child->posZ;
            if (gWorld->usedItem->forBoth == 0)
            {
                break;
            }
            target = (target == mario) ? luigi : mario;
            self->target = target;
            if (target->mode.bits.side != SIDE_HERO)
            {
                break;
            }
        }

        switch (gWorld->usedItem->icon)
        {
        case 0xD:
        case 0xE:
            play_sound(0x128, -1);
            break;
        default:
            play_sound(0x128, -1);
            break;
        }

        if (gWorld->usedItem->forBoth != 0)
        {
            if (self->mode.bits.side == SIDE_HERO)
            {
                actionId = 0x2051;
                if (self == mario)
                {
                    actionId -= 0x2F;
                }
                sprite_set_action(self, 2, actionId, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            target = (self == mario) ? luigi : mario;
            if ((target->part->status & STATUS_NO_TURN) == 0 && target->mode.bits.side == SIDE_HERO)
            {
                actionId = 0x2051;
                if (target == mario)
                {
                    actionId -= 0x2F;
                }
                sprite_set_action(target, 9, actionId, 0);
                target->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
        }
        else if (self == target)
        {
            if (self->mode.bits.side == SIDE_HERO)
            {
                actionId = 0x2051;
                if (self == mario)
                {
                    actionId -= 0x2F;
                }
                sprite_set_action(self, 2, actionId, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
        }
        else
        {
            if (self->mode.bits.side == SIDE_HERO)
            {
                actionId = 0x2051;
                if (self == mario)
                {
                    actionId -= 0x2F;
                }
                sprite_set_action(self, 5, actionId, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            if ((target->part->status & STATUS_NO_TURN) == 0 && target->mode.bits.side == SIDE_HERO)
            {
                actionId = 0x2051;
                if (target == mario)
                {
                    actionId -= 0x2F;
                }
                sprite_set_action(target, 9, actionId, 0);
                target->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
        }
        modeBits = self->mode.byte & MODE_SIDE;
        if (modeBits == 2 || modeBits == 4)
        {
            START_PATH(self, 8);
        }
        self->state = partner_chase_pair_step;
    }
}

/*
 * Advances the body's state stack; when its step ends, sends every child in its chain jumping onto the
 * child's partner (or onto this body when that is the partner): a target 4 right and 8 below the partner's
 * target plus its offset, an arc height from the partner's height (its Z offset for a hero's own body, else
 * its frame box height) and its target Z. Each later child in the chain gets a larger handle value, then
 * waits in partner_step_wait.
 */
void partner_chase_pair_step(struct Actor *self)
{
    struct Actor *child;
    struct Actor *partner;
    s32 order;
    s32 height;

    state_stack_advance_progress(self);
    if (self->flags.motion.done)
    {
        order = 0;
        for (child = self->child; child != NULL; child = child->child)
        {
            partner = child->target;
            if (self == partner)
            {
                if (ACTOR_ACTIVE(child))
                {
                    place_targets(child, self->baseX / 0x100 + self->ofsX + 4,
                                  self->baseY / 0x100 + self->ofsY, self->baseZ / 0x100 + self->ofsZ - 8, -1);
                    /* a hero's own self (embedded at Hero + 8) uses its Z offset */
                    if (self == &self->part->body)
                    {
                        height = self->ofsZ;
                    }
                    else
                    {
                        find_frame_entry(self, 0);
                        height = self->boxMaxZ;
                    }
                    height += partner->baseZ / 0x100;
                    height += DIV(0x640, (height * height) / 0x40 + 0x28);
                    child->arcHeight = height;
                    set_motion_offsets(child, 0x480);
                }
            }
            else if (ACTOR_ACTIVE(child))
            {
                place_targets(child, partner->baseX / 0x100 + partner->ofsX + 4,
                              partner->baseY / 0x100 + partner->ofsY,
                              partner->baseZ / 0x100 + partner->ofsZ - 8, -1);
                if (partner == &partner->part->body)
                {
                    height = partner->ofsZ;
                }
                else
                {
                    find_frame_entry(partner, 0);
                    height = partner->boxMaxZ;
                }
                height += partner->baseZ / 0x100;
                height += DIV(0x640, (height * height) / 0x40 + 0x28);
                child->arcHeight = height;
                set_motion_offsets(child, 0x480);
            }
            /* handle / (1 - order * handle * 18 / 0x4000), 1.14 fixed point */
            child->motionStart = MATH_ROUTINE(s32 (*)(s32, s32, s32), iwram_div)(
                child->motionStart << 14, 0x4000 - order++ * child->motionStart * 18, 1);
            child->state = partner_step_wait;
        }
        self->state = NULL;
    }
}

/* Moves the used item (body) on towards the brother it is for; when it arrives it plays sound
   0x9F, its sprite is detached, the target (if he can react and is on the field) plays his
   catch action 8, and the item goes on to take effect in state_partner_action8. */
void partner_step_wait(struct Actor *self)
{
    struct Actor *heroA;
    struct Actor *target;
    s32 action;

    heroA = &gWorld->slots[6]->body;
    target = self->target;
    step_motion(self);
    if (self->flags.motion.done)
    {
        switch (gWorld->usedItem->icon)
        {
        case 0xD:
        case 0xE:
            play_sound(0x9F, -1);
            break;
        default:
            play_sound(0x9F, -1);
            break;
        }
        obj_detach_active(self->sprite);
        if ((target->part->status & STATUS_NO_TURN) == 0 && target->mode.bits.side == SIDE_HERO)
        {
            action = ANIM_SET_HERO_B;
            if (target == heroA)
            {
                action -= ANIM_SET_HERO_B - ANIM_SET_HERO_A;
            }
            sprite_set_action(target, 8, action, 0);
            target->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = state_partner_action8;
    }
}

/* Once the used item (body) reaches the brother it is for: the user stops his throwing pose, the
   target cheers (if he can), the item's effect appears on him and the item takes effect: HP or
   SP restored with the points popping up, ailments cured, or a stat raised for 200 frames. */
void state_partner_action8(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct Actor *user;
    s32 action;
    s32 points;
    const u16 *effects;
    s32 index;

    if (target->sprite->flags.bits.animDone)
    {
        user = &self->part->body;
        if (user->mode.bits.side == SIDE_HERO || user->mode.bits.side == SIDE_ENEMY)
        {
            sprite_set_action(user, -1, -1, 0);
            user->sprite->flags.bits.mode = ANIM_LOOP;
        }

        if ((target->part->status & STATUS_NO_TURN) == 0)
        {
            switch (gWorld->usedItem->kind)
            {
            case ITEM_KIND_HEAL_HP:
            case ITEM_KIND_HEAL_BP:
            case ITEM_KIND_HEAL_HP_BP:
                if (target->part->id == PART_ID_MARIO)
                {
                    play_sound(0xEB, -1);
                }
                if (target->part->id == PART_ID_LUIGI)
                {
                    play_sound(0xFD, -1);
                }
                if (target->mode.bits.side == SIDE_HERO)
                {
                    // the same action in each brother's animation set
                    action = 0x2051;
                    if (target == mario)
                    {
                        action -= 0x2F;
                    }
                    sprite_set_action(target, 0xB, action, 0);
                    target->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                }
                break;
            case ITEM_KIND_CURE:
                if (target->part->id == PART_ID_MARIO)
                {
                    play_sound(0xEB, -1);
                }
                if (target->part->id == PART_ID_LUIGI)
                {
                    play_sound(0xFD, -1);
                }
                break;
            case ITEM_KIND_BOOST_A:
            case ITEM_KIND_BOOST_B:
                play_sound(0x9C, -1);
                if (target->mode.bits.side == SIDE_HERO)
                {
                    action = 0x2051;
                    if (target == mario)
                    {
                        action -= 0x2F;
                    }
                    sprite_set_action(target, 0xA, action, 0);
                    target->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                }
                break;
            default:
                break;
            }
        }

        effects = gEffectCodeTable;
        index = ~gWorld->active->id;
        effect_spawn_at(effects[gWorld->lastPick[LIST_ITEMS][index]], target->posX / 0x100,
                        target->posY / 0x100 + 2, target->posZ / 0x100 - 2, target);

        switch (gWorld->usedItem->kind)
        {
        case ITEM_KIND_HEAL_HP:
            points = menu_cursor_pos(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            popup_digit_spawn(points - target->part->hp, target->baseX / 0x100, target->baseY / 0x100,
                              target->ofsZ, 1);
            target->part->hp = points;
            break;
        case ITEM_KIND_CURE:
            anim_stop_mode(target->part);
            anim_bit100_release(target->part);
            anim_end_mode(target->part);
            anim_bit8_scale10a(target->part);
            anim_bit20_scale10c(target->part);
            anim_bit80_scale11c(target->part);
            anim_clear_high_bits(target->part);
            break;
        case ITEM_KIND_HEAL_BP:
            points = menu_cursor_pos(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            popup_digit_spawn(points - target->part->bp, target->baseX / 0x100, target->baseY / 0x100,
                              target->ofsZ, 1);
            target->part->bp = points;
            break;
        case ITEM_KIND_HEAL_HP_BP:
            points = menu_cursor_pos(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            popup_digit_spawn(points - target->part->bp, target->baseX / 0x100 - 0xC,
                              target->baseY / 0x100 - 4, target->ofsZ, 1);
            target->part->bp = points;
            points = menu_cursor_pos(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            popup_digit_spawn(points - target->part->hp, target->baseX / 0x100 + 0xC,
                              target->baseY / 0x100 + 4, target->ofsZ, 1);
            target->part->hp = points;
            break;
        case ITEM_KIND_BOOST_A:
            effect_spawn_at(0xCB, target->posX / 0x100, target->posY / 0x100 + 2, target->posZ / 0x100 - 2,
                            target);
            anim_set_motion_a(target->part, gWorld->usedItem->amount + 0x100, 200);
            anim_bit400_step(target->part, 200);
            break;
        case ITEM_KIND_BOOST_B:
            effect_spawn_at(0xCB, target->posX / 0x100, target->posY / 0x100 + 2, target->posZ / 0x100 - 2,
                            target);
            anim_set_motion_b(target->part, gWorld->usedItem->amount + 0x100, 200);
            anim_chance_start(target->part, 200);
            break;
        default:
            obj_release(self);
            break;
        }
        self->state = release_partner_when_visible;
    }
}

/* Starts a hero's jump over to its partner's side: re-poses it (pose 3) if it is on the field, jumps
   it (speed 0x400, 0x28 px high) to (0x36, 0x5C) px when the partner is hero A, else to (0x28, 0x7C),
   plays the jump sound 0x2B and waits for the landing in step_motion_arrive. */
void hero_start_move(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 action;

    if (self->mode.bits.side == SIDE_HERO)
    {
        // the same action in each brother's animation set
        action = ANIM_SET_HERO_B + 0x17;
        if (self == mario)
        {
            action -= ANIM_SET_HERO_B - ANIM_SET_HERO_A;
        }
        sprite_set_action(self, 3, action, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    place_targets(self, target == mario ? 0x36 : 0x28, target == mario ? 0x5C : 0x7C, 0, 0x100);
    set_step_and_offsets(self, 0x400, 0x28);
    play_sound(0x2B, -1);
    self->state = step_motion_arrive;
}

/* Each frame while a hero hops over to its partner: steps the jump, and when it lands, takes the
   landing pose, snaps onto the partner, sets the 0x18-frame countdown and plays sound 0xAE. */
void step_motion_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 action;

    if (step_motion(self) == 0)
    {
        if (self->mode.bits.side == SIDE_HERO)
        {
            // the landing animation in each brother's set
            action = ANIM_SET_HERO_B + 1;
            if (self == mario)
            {
                action -= ANIM_SET_HERO_B - ANIM_SET_HERO_A;
            }
            sprite_set_action(self, 4, action, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->posX = target->posX;
        self->posY = target->posY;
        self->posZ = target->posZ;
        self->timer = 0x18;
        play_sound(0xAE, -1);
        self->state = pair_countdown_spawn;
    }
}

/* Once the item's (child's) appearing animation has finished: plays sound 0x9F, gives the user
   (body) its pose 5 if it is on the field, the brother it is for (partner) its pose 1 and the item
   its flight animation, then the item flies to him (child_launch) and the user goes on to
   pose_switch. */
void child_visible_check(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    s32 action;

    if (self->child->sprite->flags.bits.animDone)
    {
        play_sound(0x9F, -1);
        if (self->mode.bits.side == SIDE_HERO)
        {
            // the same action in each brother's animation set
            action = ANIM_SET_HERO_B + 1;
            if (self == mario)
            {
                action -= ANIM_SET_HERO_B - ANIM_SET_HERO_A;
            }
            sprite_set_action(self, 5, action, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        // the partner is the other brother: it uses the other animation set
        sprite_set_action(self->target, 1, self == mario ? ANIM_SET_HERO_B + 1 : ANIM_SET_HERO_A + 1, 0);
        self->target->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        sprite_set_action(self->child, 1, 0x208C, 0);
        self->child->state = child_launch;
        self->state = pose_switch;
    }
}

/* Once the hero's animation ends: plays sound 0x2B, re-poses it (pose 6) if it is in mode 2, and
   swaps the two heroes' spots: hero A starts at (0x28, 0x7C) px and moves to (0x36, 0x5C), the other
   hero the other way round. Then it waits for the move to end (wait_motion_end). */
void pose_switch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    s32 action;

    if (self->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (self->mode.bits.side == SIDE_HERO)
        {
            action = 0x2068;
            if (self == mario)
            {
                action -= 0x2F;
            }
            sprite_set_action(self, 6, action, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->posX = (self == mario) ? 0x2800 : 0x3600;
        self->baseX = self->posX;
        self->posY = (self == mario) ? 0x7C00 : 0x5C00;
        self->baseY = self->posY;
        place_targets(self, (self == mario) ? 0x36 : 0x28, (self == mario) ? 0x5C : 0x7C, 0, 0x100);
        set_step_and_offsets(self, 0x400, 0x28);
        self->state = wait_motion_end;
    }
}

/* State of the item object thrown at a hero (set by child_visible_check): once its animation
   ends, plays the acting hero's effect on the target, poses the target (pose 2), removes the
   item and has the target wait 0x18 frames before the item takes effect (menu_cursor_follow). */
void child_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 action;

    if (self->sprite->flags.bits.animDone)
    {
        effect_spawn_at(gEffectCodeTable[gWorld->lastPick[2][~gWorld->active->id]], target->posX / 0x100,
                        target->posY / 0x100 + 2, target->posZ / 0x100 - 2, target);
        action = 0x2052;
        if (target == mario)
        {
            action -= 0x2F;
        }
        sprite_set_action(target, 2, action, 0);
        target->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj_release(self);
        target->timer = 0x18;
        target->state = menu_cursor_follow;
    }
}

// After the hero's wait (step) runs out: applies the item in use to its HP (with ITEM_AMOUNT_FULL, to SP as
// well), puts its battle part back in its slot (keeping its home spot and shown), plays sound 0x2B and sends
// the hero back to its place in the line-up (land_at_target_height).
void menu_cursor_follow(struct Actor *self)
{
    s16 *points;
    struct Actor *mario;
    struct ActorPart *data;
    const struct ItemEntry *item;
    s32 savedBit7;
    s32 homeX;
    s32 homeY;
    s32 homeH;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (self->timer > 0)
    {
        self->timer--;
        return;
    }
    data = self->part;
    item = gWorld->usedItem;
    if (item->amount == ITEM_AMOUNT_FULL)
    {
        points = &data->hp;
        *points = menu_cursor_pos(*points, data->maxHp, item->amount);
        points = &data->bp;
        *points = menu_cursor_pos(*points, data->maxBp, gWorld->usedItem->amount);
    }
    else
    {
        points = &data->hp;
        *points = menu_cursor_pos(*points, data->maxHp, item->amount);
    }

    // place_part_in_slot resets these, so keep them across the call.
    savedBit7 = data->attackFlags.bits.hadTurn;
    homeX = data->homeX;
    homeY = data->homeY;
    homeH = data->homeZ;
    place_part_in_slot(data->slot, data->id, BASE_PX(self), 0, 1);
    data->homeX = homeX;
    data->homeY = homeY;
    data->homeZ = homeH;
    data->attackFlags.bits.hadTurn = savedBit7;

    gWorld->ko.bits.state = KO_NONE;
    play_sound(0x2B, -1);
    sprite_set_action(self, 5, -1, 0);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    place_targets(self, (self == mario) ? 0x36 : 0x28, (self == mario) ? 0x5C : 0x7C, 0, 0x100);
    set_step_and_offsets(self, 0x300, 0x20);
    self->state = land_at_target_height;
}

// Pair step when the body's animation has ended: spawns up to two linked copies of the body, hands the lead
// to the other hero when the current scene entry allows a switch, then sets the sprite actions of the body
// and its partner (or the chain's tail when they are the same hero) and ends the pair state.
void pair_partner_swap(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *child;
    struct Actor *tail;
    s32 count;
    s32 action;

    if (self->sprite->flags.bits.animDone)
    {
        for (count = 0; count < 2; count++)
        {
            child = obj_spawn_linked(self, 0, NULL);
            child->showFlags.bits.shadow = 1;
            child->posX += 0x1000;
            child->baseX = child->posX;
            child->baseY = child->posY;
            child->posZ += 0x1000;
            child->baseZ = child->posZ;
            if (gWorld->usedItem->forBoth == 0)
            {
                break;
            }
            target = (target == mario) ? luigi : mario;
            self->target = target;
            if (target->mode.bits.side != SIDE_HERO)
            {
                break;
            }
        }

        tail = self->child;
        while (tail->child != NULL)
        {
            tail = tail->child;
        }
        if (self == target)
        {
            if (self->mode.bits.side == SIDE_HERO)
            {
                action = 0x2051;
                if (self == mario)
                {
                    action -= 0x2F;
                }
                sprite_set_action(self, 3, action, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            sprite_set_action(tail, 3, 0, 0);
            if (ACTOR_ACTIVE(self))
            {
                START_PATH(self, 0x18);
            }
        }
        else
        {
            if (self->mode.bits.side == SIDE_HERO)
            {
                action = 0x2051;
                if (self == mario)
                {
                    action -= 0x2F;
                }
                sprite_set_action(self, 4, action, 0);
                self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            if ((target->part->status & STATUS_NO_TURN) == 0 && target->mode.bits.side == SIDE_HERO)
            {
                action = 0x2051;
                if (target == mario)
                {
                    action -= 0x2F;
                }
                sprite_set_action(target, 9, action, 0);
                target->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            sprite_set_action(tail, 4, 0, 0);
            if (ACTOR_ACTIVE(self))
            {
                START_PATH(self, 8);
            }
        }
        self->state = pair_children_end;
    }
}

static inline void child_place(struct Actor *child, struct Actor *src, struct Actor *partner)
{
    s32 px = src->baseX / 0x100 + (s8)(u8)src->ofsX + 4;
    s32 py = src->baseY / 0x100 + (s8)(u8)src->ofsY;
    s32 offZ;

    place_targets(child, px, py, src->baseZ / 0x100 + (s8)(u8)src->ofsZ - 8, -1);
    if (src == &src->part->body)
    {
        offZ = (s8)(u8)src->ofsZ;
    }
    else
    {
        find_frame_entry(src, 0);
        offZ = (s8)src->boxMaxZ;
    }
    offZ += partner->baseZ / 0x100;
    offZ += DIV(0x640, (offZ * offZ) / 0x40 + 0x28);
    child->arcHeight = offZ;
    set_motion_offsets(child, 0x480);
}

// Waits for the pair's motion to finish, then releases the last actor of the child chain and sends
// every other child to its next pose: each one is placed relative to its partner (to this actor when
// it is the partner) and left to child_hold_settle. This actor's state ends there.
void pair_children_end(struct Actor *self)
{
    struct Actor *child;

    state_stack_advance_progress(self);
    if (self->flags.motion.done)
    {
        struct Actor *last = self->child;

        while (last->child != NULL)
        {
            last = last->child;
        }
        obj_release(last);
        play_sound(0xAE, -1);
        for (child = self->child; child != NULL; child = child->child)
        {
            struct Actor *partner = child->target;

            if (ACTOR_ACTIVE(child))
            {
                sprite_set_action(child, 1, gWorld->usedItem->icon + 0x4188, 0);
                child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            if (self == partner)
            {
                if (ACTOR_ACTIVE(child))
                {
                    child_place(child, self, partner);
                }
            }
            else if (ACTOR_ACTIVE(child))
            {
                child_place(child, partner, partner);
            }
            child->state = child_hold_settle;
        }
        self->state = NULL;
    }
}

/* Settles a child actor after its hold: steps its motion, and at the mark of its arc sets its pose to action
 * 2. When the motion is done, it lets go of the pose and the data body, returns the partner to its pose, and
 * moves on to state_partner_action8. */
void child_hold_settle(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 phase;

    step_motion(self);
    if (arc_mark_reached(self) && ACTOR_ACTIVE(self))
    {
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (self->flags.motion.done)
    {
        struct Actor *dataBody;

        play_sound(0x9F, -1);
        obj_detach_active(self->sprite);
        dataBody = &self->part->body;
        if (ACTOR_ACTIVE(dataBody))
        {
            sprite_set_action(dataBody, -1, -1, 0);
            dataBody->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if ((target->part->status & STATUS_NO_TURN) == 0 && target->mode.bits.side == SIDE_HERO)
        {
            u32 action = 0x2051;

            if (target == mario)
            {
                action -= 0x2F;
            }
            sprite_set_action(target, 8, action, 0);
            target->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = state_partner_action8;
    }
}

/* Starts the marker child of an actor: a body on the heroes' side first takes its hero animation,
 * ANIM_SET_HERO_B (ANIM_SET_HERO_A for hero A, 0x2F lower), in pose mode 1. Then the marker child is spawned,
 * plays 0x208D and gets showFlags mode 1; the actor moves on to pair_partner_swap. */
void spawn_marker_child(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *marker;

    if (self->mode.bits.side == SIDE_HERO)
    {
        u32 action = ANIM_SET_HERO_B;

        if (self == mario)
        {
            action -= 0x2F;
        }
        sprite_set_action(self, 1, action, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    marker = obj_spawn_linked(self, 0, NULL);
    sprite_set_action(marker, 1, 0x208D, 0);
    marker->showFlags.bits.shadow = 1;
    self->state = pair_partner_swap;
}

/* Each frame advances the actor's motion. Once its height z has reached targetZ, it
   plays action 6 (the landing pose), sets the pose mode to 1 and moves on to
   motion_done_start_wait. */
void land_at_target_height(struct Actor *self)
{
    step_motion(self);
    if (self->baseZ >= self->posZ)
    {
        sprite_set_action(self, 6, -1, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = motion_done_start_wait;
    }
}

/* Move-end state (set by pose_switch): steps the motion each frame. Once step_motion reports it has
 * stopped, clears the sprite action (-1, -1) and drops the state. */
void wait_motion_end(struct Actor *self)
{
    if (step_motion(self) == 0)
    {
        sprite_set_action(self, -1, -1, 0);
        self->state = NULL;
    }
}

// Counts obj->step down one frame at a time. When it runs out, spawns the child object 0x208C
// under obj, gives the child one count less, starts its action 0, and hands obj over to
// child_visible_check.
void pair_countdown_spawn(struct Actor *self)
{
    if (self->timer > 0)
    {
        self->timer--;
    }
    else
    {
        obj_spawn_linked(self, 0x208C, NULL);
        self->child->drawDepth = self->drawDepth - 1;
        sprite_set_action(self->child, 0, 0, 0);
        self->state = child_visible_check;
    }
}

/* Once the partner is on screen, stops its animation if it is in motion mode 2 or 4 and clears
   its pose mode, then releases this actor. */
void release_partner_when_visible(struct Actor *self)
{
    struct Actor *target = self->target;

    if (target->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(target))
        {
            sprite_set_action(target, -1, -1, 0);
            target->sprite->flags.bits.mode = ANIM_LOOP;
        }
        obj_release(self);
    }
}

/* Once the actor's motion has finished, starts its wait: sprite action 0 with animation 0x2050
 * (0x2003 for hero A, whose body is gWorld->heroA), clears the pose mode, sets a 60-step countdown
 * (0x3C) and hands over to wait_countdown_heroes_anim. */
void motion_done_start_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (step_motion(self) == 0)
    {
        u32 action = 0x2050;

        if (self == mario)
        {
            action -= 0x4D;
        }
        sprite_set_action(self, 0, action, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = 0x3C;
        self->state = wait_countdown_heroes_anim;
    }
}

/* Counts the object's step down to 0; then both heroes switch to sprite action 7 (0x2039 and 0x2068),
   the object's pose mode becomes 1, and it moves on to hero_a_anim_when_visible. */
void wait_countdown_heroes_anim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->timer > 0)
    {
        self->timer--;
    }
    else
    {
        sprite_set_action(mario, 7, 0x2039, 0);
        sprite_set_action(luigi, 7, 0x2068, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = hero_a_anim_when_visible;
    }
}

/* Once obj's pose is visible: clears slot 6, puts hero A on action 8 (image 0x2039) in
   mode 1, and moves obj on to hero_b_anim_and_mode. */
void hero_a_anim_when_visible(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->sprite->flags.bits.animDone)
    {
        play_sound(6, -1);
        sprite_set_action(mario, 8, 0x2039, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = hero_b_anim_and_mode;
    }
}

/* Clears slot 0x18, puts hero B on sprite action 8 (image 0x2068) in mode 1, and moves obj on to
 * heroes_release_anim_when_visible. */
void hero_b_anim_and_mode(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x18, -1);
    sprite_set_action(luigi, 8, 0x2068, 0);
    luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = heroes_release_anim_when_visible;
}

/* State: waits until obj's pose is visible. Then both heroes' sprite actions are released
   (action -1) and obj drops its state, so the hero animation is no longer driven from here. */
void heroes_release_anim_when_visible(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(mario, -1, -1, 0);
        sprite_set_action(luigi, -1, -1, 0);
        self->state = NULL;
    }
}
