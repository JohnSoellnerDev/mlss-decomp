/* Hero partner chase and item throw: the thrown body flies to its partner, the pose switch, and
 * the item's effect on the target. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/actor_part.h"
#include "struct/flags78_bits.h"
#include "struct/flags77_bits.h"
#include "struct/world_flag_bits.h"
#include "struct/actor.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "struct/hero_span.h"
#include "struct/actor_flags77_byte.h"
#include "ram_routines.h"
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

struct PartnerObj;

#define HERO_SPRITE_ANIM_DONE 8 // HeroSprite.flags: the current animation has finished

struct SpriteMirrorBits
{
    u8 unk0 : 6;
    u8 flip : 1;
    u8 unk7 : 1;
};

struct ActionModeBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 action : 3;
    u8 unk6 : 2;
};

struct ActiveBits
{
    u8 lo5 : 5;
    u8 active : 1;
    u8 hi2 : 2;
};

// The item being used in battle.
struct ActionEntry
{
    u8 type;   // ITEM_TYPE_*
    u8 filler1;
    u8 kind;
    u8 filler3[0x05 - 0x03];
    u8 switchByte;
    u8 filler6[0x08 - 0x06];
    u16 menuKind; // amount: points, or one of AMOUNT_* (see menu_cursor_pos)
};

// ActionEntry.type
#define ITEM_TYPE_HP      1  // restores HP
#define ITEM_TYPE_CURE    2  // cures every status ailment
#define ITEM_TYPE_SP      11 // restores SP
#define ITEM_TYPE_HP_SP   12 // restores both
#define ITEM_TYPE_BOOST_A 13 // raises a stat for a while (anim_set_motion_a)
#define ITEM_TYPE_BOOST_B 14 // raises a stat for a while (anim_set_motion_b)

// menu_cursor_pos(points, max, amount) adds amount to points, at most max, or for these amounts
// sets them to a part of max (rounded up).
#define AMOUNT_FULL    0xFFFF

// HeroData.slot of the brothers: ~ their index (in World.list and the byte table at World + 0x34E)
#define SLOT_HERO_A -1
#define SLOT_HERO_B -2

// Actor.mode bits 1-2
#define HERO_MODE_MASK     6
#define HERO_MODE_ON_FIELD (1 << 1) // standing in battle, can be targeted

// HeroData.input: statuses that keep a brother from reacting
#define HERO_CANT_ACT 0x300

// sprite_set_action animation sets of the brothers
#define ANIM_SET_HERO_A 0x2022
#define ANIM_SET_HERO_B 0x2051

struct PartBitsFlags
{
    u8 low7 : 7;
    u8 bit7 : 1;
};

struct WorldInputBits
{
    u8 lo2 : 2;
    u8 hi6 : 6;
};

extern struct World *gWorld;
extern u8 *gParty;
extern const u16 gEffectCodeTable[];

struct Actor;
struct PoolObj;
void obj_release(struct PoolObj *obj);
u32 place_part_in_slot(u32 slot, s32 mode, s32 a2, s32 a3, s32 s0, s32 s4, s32 keep);
struct PoolObj *obj_spawn_linked(struct PoolObj *src, u16 type, struct PoolObj *at);
u32 mt19937_next(void);
u32 rand_below(u32 range, u32 seed);

/* Links the body to the partner that touched it (lookup_part sets body->partner first): flags the
 * world as moving, runs the body's leave callback (keeping its partner and anim), puts it back on the
 * object list with the partner's contact handlers, resets its jump, rate and side, and waits in
 * partner_wait_after_connect. Returns 1. */
u32 actor_init_linked(struct Actor *body)
{
    struct Actor *partner;
    const u8 *anim;

    ((struct WorldFlagBits *)&gWorld->flagsC.byte)->moving = 1;
    body->paramA8 = 0;
    partner = body->owner;
    anim = body->anim;
    if (body->handler68 != 0)
    {
        body->handler68(body);
    }
    body->owner = partner;
    body->anim = anim;
    obj_list_push_default((struct SpriteObj *)body);
    ((struct Flags77Bits *)&body->flags77.byte)->bit5 = 0;
    ((struct Flags77Bits *)&body->flags77.byte)->bit6 = 0;
    body->handler58 = partner_link_hook;
    body->handler5C = contact_check;
    body->handler60 = contact_check;
    body->handler64 = contact_check;
    body->jumpInit = 0x1AA8;
    body->rate = 0x200;
    body->unk1E = 0;
    /* the test only reads the partner's slot; both arms store the same value */
    if (partner->part->slot == -1)
    {
        partner->dh = 0x300;
    }
    else
    {
        partner->dh = 0x300;
    }
    body->savedState = NULL;
    body->state = (void (*)(struct Actor *))partner_wait_after_connect;
    body->motionSpeed = 0x100;
    return 1;
}

// Picks a random partner among the world's six bodies: one in mode 4, not this body, and lower
// than its candidateLimit (in px), each with the same chance (reservoir sampling). Heads to the
// partner's target, or 100 px right of its own target when there is none, at the current rate,
// which then grows by 0x4C up to 0x380. Starts action 0xA and waits 10 frames in partner_move_a.
void pick_random_partner(struct Actor *body)
{
    struct Actor *partner = 0;
    struct Actor *candidate;
    s32 count = 0;
    s32 slot;
    s32 next;

    /* two list slots per pass */
    for (slot = 0; slot < 6; slot += 2)
    {
        candidate = &gWorld->slots[slot]->body;
        if ((candidate->mode & 6) == 4 && candidate != body)
        {
            if (candidate->posZ < ((s32)body->unk47 << 8))
            {
                /* keep the count-th candidate with chance 1/count */
                count++;
                if (rand_below(count, mt19937_next()) == 0)
                {
                    partner = candidate;
                }
            }
        }
        next = slot + 1;
        candidate = &gWorld->slots[next]->body;
        if ((candidate->mode & 6) == 4 && candidate != body)
        {
            if (candidate->posZ < ((s32)body->unk47 << 8))
            {
                count++;
                if (rand_below(count, mt19937_next()) == 0)
                {
                    partner = candidate;
                }
            }
        }
    }
    body->owner = partner;
    if (partner != 0)
    {
        place_targets(body, partner->baseX / 0x100, partner->baseY / 0x100, 0, -1);
    }
    else
    {
        place_targets(body, body->baseX / 0x100 + 100, body->baseY / 0x100, 0, -1);
    }
    set_motion_start(body, body->rate);
    body->rate += 0x4C;
    if (body->rate > 0x380)
    {
        body->rate = 0x380;
    }
    sprite_set_action((struct SpriteObj *)body, 0xA, 0, 0);
    ((struct SpriteMirrorBits *)&body->sprite->mirror)->flip = 0;
    body->subTimer = 10;
    body->state = (void (*)(struct Actor *))partner_move_a;
}

// Flies toward the partner chosen by pick_random_partner, leaving trail effect 0x1CF0
// every 10 frames, and stops once it leaves the screen vertically. When it hits the
// partner it shows the hit (effect 0x1D00) and bounces back toward hero A or B (switching
// to the other hero when that one is in mode 2), 0x4C faster (up to 0x380) and mirrored,
// then keeps flying in move_until_offscreen.
void partner_move_a(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    struct World *world = gWorld;
    s32 screenY;
    u16 savedC8;

    heroA = &world->slots[6]->body;
    heroB = &world->slots[7]->body;
    partner = body->owner;

    step_motion_d(body);
    if ((s16)--body->subTimer < 0)
    {
        effect_spawn_at(0x1CF0, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        body->subTimer = 10;
    }
    screenY = (s16)body->sprite->x;
    if (screenY + (s8)body->unk45 <= 0 || screenY + (s8)body->unk44 > 0xEF)
    {
        body->state = 0;
        ((struct WorldFlagBits *)&gWorld->flagsC.byte)->moving = 0;
        return;
    }
    if (search_frame_pairs(body, partner) == 0)
    {
        return;
    }
    savedC8 = body->unkC8;
    sprite_objects_obj_show_at(body, (struct SpriteObj *)partner, ((u32)body->paramA8 << 1) + 6);
    body->unkC8 = savedC8;
    effect_spawn_at(0x1D00, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
    if ((s16)body->unk1E == 0)
    {
        if ((heroB->mode & 6) == 2)
        {
            body->unk1E = 1;
        }
    }
    else
    {
        if ((heroA->mode & 6) == 2)
        {
            body->unk1E = 0;
        }
    }
    partner = ((s16)body->unk1E == 0) ? heroA : heroB;
    body->owner = partner;
    if (partner != 0)
    {
        place_targets(body, partner->baseX / 0x100, partner->baseY / 0x100, 0, -1);
    }
    else
    {
        place_targets(body, body->baseX / 0x100 - 0x64, body->baseY / 0x100, 0, -1);
    }
    set_motion_start(body, body->rate);
    body->rate += 0x4C;
    if (body->rate > 0x380)
    {
        body->rate = 0x380;
    }
    ((struct SpriteMirrorBits *)&body->sprite->mirror)->flip = 1;
    body->subTimer = 10;
    body->state = (void (*)(struct Actor *))move_until_offscreen;
}

/* Keeps the hero moving until its sprite is off the top or bottom of the screen, then stops it.
 * While it moves, effect 0x1CE7 is spawned at the body every 10 frames (body->timer). */
void move_until_offscreen(struct Actor *body)
{
    s32 screenY;

    step_motion_d(body);
    if ((s16)--body->subTimer < 0)
    {
        effect_spawn_at(0x1CE7, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        body->subTimer = 10;
    }
    screenY = (s16)body->sprite->x;
    if (screenY + (s8)body->unk45 <= 0 || screenY + (s8)body->unk44 > 0xEF)
    {
        body->state = 0;
        ((struct WorldFlagBits *)&gWorld->flagsC.byte)->moving = 0;
    }
}

/* Sets the body's next state to visible_action_8, the step that runs once the partner has connected. */
void partner_wait_after_connect(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))visible_action_8;
}

// Hero contact check: a non-zero query_contact result is returned as it is. Otherwise the
// body's side comes from the other body's slot (-1 means side 0), the body picks a random
// partner if the other is to its left (else it starts its motion at rate + 0x4C), its link
// count goes up and its action is cleared. Returns -2.
s32 contact_check(struct Actor *body, struct Actor *other, u32 kind)
{
    s32 result;
    s16 rate;
    s32 speed;

    result = query_contact(body, other, kind);
    if (result != 0)
    {
        return result;
    }
    if (other->part->slot == -1)
    {
        body->unk1E = 0;
    }
    else
    {
        body->unk1E = 1;
    }
    if (other->baseX < body->baseX)
    {
        body->state = (void (*)(struct Actor *))pick_random_partner;
    }
    else
    {
        rate = body->rate;
        speed = rate + 0x4C;
        if (speed > 0x380)
            speed = 0x380;
        set_motion_start(body, rate + 0x4C);
    }
    body->paramA8++;
    ((struct ActionModeBits *)&body->mode)->action = 0;
    return -2;
}

/* Hook the body's eventA calls: links the body to its partner (partner_link_update with a and b), then spawns
 * effect 0x1CF9 at the body's position in pixels. Returns 0. */
u32 partner_link_hook(struct Actor *body, struct PartnerObj *a, u32 b)
{
    partner_link_update((struct PartnerObj *)body, a, b);
    effect_spawn_at(0x1CF9, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
    return 0;
}

/* Once the hero's sprite animation has finished (HERO_SPRITE_ANIM_DONE), plays sprite action 8 and
 * moves on to visible_action_9. */
void visible_action_8(struct Actor *body)
{
    if (body->sprite->flags.byte & HERO_SPRITE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)body, 8, 0, 0);
        body->state = (void (*)(struct Actor *))visible_action_9;
    }
}

/* Hero state: when the sprite's current animation has finished (HERO_SPRITE_ANIM_DONE), starts action 9,
   clears the sprite's mode bits, and moves the hero to noop_after_visible_action_9. */
void visible_action_9(struct Actor *body)
{
    if (body->sprite->flags.byte & HERO_SPRITE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)body, 9, 0, 0);
        body->sprite->flags.bits.mode = 0;
        body->state = (void (*)(struct Actor *))noop_after_visible_action_9;
    }
}

/* Final hero state after visible_action_9: nothing left to do, the hero stays here. */
void noop_after_visible_action_9(struct Actor *body)
{
}

/* Starts a hero pair: the body's slot value is taken from its party entry, both hero bodies (A and B)
 * get the same partner and animation, their resume and scale are reset, and the state moves on to
 * pair_place_targets. Schedules the partner's pose task. */
u32 pair_begin(struct Actor *body)
{
    u8 **party = &gParty;
    struct ActorPart *data = body->part;
    struct Actor *partner;
    struct Actor *hero_a_body;
    struct Actor *hero_b_body;
    const u8 *anim;
    u8 *entry;

    entry = *party - (data->slot * 0x3C + 0x3C);
    data->damageScale = *(u16 *)(entry + 0x2A);
    hero_a_body = &gWorld->slots[6]->body;
    hero_b_body = &gWorld->slots[7]->body;
    partner = body->owner;
    hero_b_body->owner = partner;
    hero_a_body->owner = partner;
    anim = body->anim;
    hero_b_body->anim = anim;
    hero_a_body->anim = anim;
    partner->savedState = 0;
    hero_b_body->savedState = 0;
    hero_a_body->savedState = 0;
    partner->motionSpeed = 0x100;
    hero_b_body->motionSpeed = 0x100;
    hero_a_body->motionSpeed = 0x100;
    body->state = (void (*)(struct Actor *))pair_place_targets;
    hero_b_body->count = 0;
    hero_a_body->count = 0;
    schedule_pose_task(partner);
    return 1;
}

/* For each hero body whose mode bits 1-2 are 2: places its targets from its data (X, Y, height
 * divided by 0x100), starts the motion at 0x200, picks action 0x2002 or 0x204F by the data slot,
 * faces it along its span and clears the sprite mode, then hands it to enter_finish_rebuild. The
 * calling body resumes with hold_roll_handle. */
void pair_place_targets(struct Actor *body)
{
    struct ActorPart *hero_a;
    struct Actor *body_a;
    struct Actor *body_b;
    s16 *span;
    u8 *mode_a;

    /* Hero A: the setup and its mode check, then the pose and finish steps, are each grouped in a
     * do-while(0) block; hero A is skipped unless its mode bits 1-2 are 2. */
    do
    {
        hero_a = gWorld->slots[6];
        body_a = &hero_a->body;
        body_b = &gWorld->slots[7]->body;
        mode_a = &hero_a->body.mode;
        if ((*mode_a & 6) != 2)
            goto hero_b;
    } while (0);
    place_targets(body_a, body_a->part->targetX / 0x100, body_a->part->targetY / 0x100, body_a->part->targetH / 0x100, -1);
    set_motion_start(body_a, 0x200);
    do
    {
        if ((*mode_a & 6) == 2 || (*mode_a & 6) == 4)
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            ((struct SpriteMirrorBits *)&body_a->sprite->mirror)->flip = (span = &HERO_WORK(body_a)->span.a)[0] >= span[1];
            body_a->sprite->flags.bits.mode = 0;
        }
        if ((*mode_a & 6) == 2 || (*mode_a & 6) == 4)
        {
            body_a->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_a);
        }
    } while (0);
hero_b:
    if ((body_b->mode & 6) == 2)
    {
        place_targets(body_b, body_b->part->targetX / 0x100, body_b->part->targetY / 0x100, body_b->part->targetH / 0x100, -1);
        set_motion_start(body_b, 0x200);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorBits *)&body_b->sprite->mirror)->flip = (span = &HERO_WORK(body_b)->span.a)[0] >= span[1];
            body_b->sprite->flags.bits.mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_b);
        }
    }
    body->savedState = hold_roll_handle;
}

/* Runs when a hero's held move resumes. For mode bits 1-2 equal to HERO_MODE_ON_FIELD or 4, it sets
 * the handle to 0x4000 / 8, restarts the phase at 0 and clears the motion-active bit (flags79 bit 5),
 * then hands over to move_progress_check. */
void hold_roll_handle(struct Actor *body)
{
    if ((body->mode & HERO_MODE_MASK) == HERO_MODE_ON_FIELD || (body->mode & HERO_MODE_MASK) == 4)
    {
        body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        body->progress = 0;
        ((struct ActiveBits *)&body->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))move_progress_check;
}

/* Once a hero's move has run out (flags79 bit 5), starts what follows it for the current item: type 3
 * starts hero_start_move, kind 2 spawns a marker child, and anything else puts the hero in its
 * on-field pose (brother B's animation set, brother A's own one for hero A) before pair_choose_partner. */
void move_progress_check(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[6]->body;
    struct ActionEntry *item;
    s32 action;

    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        item = gWorld->curEntry;
        if (item->type == 3)
        {
            hero_start_move(body);
        }
        else if (item->kind == 2)
        {
            spawn_marker_child(body);
        }
        else
        {
            if ((body->mode & HERO_MODE_MASK) == HERO_MODE_ON_FIELD)
            {
                action = ANIM_SET_HERO_B;
                if (body == hero_a)
                {
                    action -= ANIM_SET_HERO_B - ANIM_SET_HERO_A;
                }
                sprite_set_action((struct SpriteObj *)body, 0, action, 0);
                body->sprite->flags.bits.mode = 1;
            }
            body->state = (void (*)(struct Actor *))pair_choose_partner;
        }
    }
}

/* When the pair's flag 8 is set: spawns one or two linked copies of the body (offset by 0x1000 in X
   and Z), passes the partner role to the other hero when the level's switch byte is set, starts
   the matching hero actions and sets the body's chase state. */
void pair_choose_partner(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[6]->body;
    struct Actor *hero_b = &gWorld->slots[7]->body;
    struct Actor *partner = body->owner;
    struct Actor *child;
    u8 *modePtr;
    s32 spawned;
    s32 actionId;
    s32 entryKind;
    s32 modeBits;

    if (body->sprite->flags.byte & 8)
    {
        spawned = 0;
        modePtr = &body->mode;
        for (; spawned < 2; spawned++)
        {
            child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x4188 + gWorld->curEntry->kind, (struct PoolObj *)0);
            child->flags78 = (child->flags78 & 0x1F) | 0x20;
            child->posX += 0x1000;
            child->baseX = child->posX;
            child->baseY = child->posY;
            child->posZ += 0x1000;
            child->baseZ = child->posZ;
            if (gWorld->curEntry->switchByte == 0)
            {
                break;
            }
            partner = (partner == hero_a) ? hero_b : hero_a;
            body->owner = partner;
            if ((partner->mode & 6) != 2)
            {
                break;
            }
        }

        entryKind = gWorld->curEntry->kind;
        switch (entryKind)
        {
        case 0xD:
        case 0xE:
            set_slot_value(0x128, -1);
            break;
        default:
            set_slot_value(0x128, -1);
            break;
        }

        if (gWorld->curEntry->switchByte != 0)
        {
            if ((*modePtr & 6) == 2)
            {
                actionId = 0x2051;
                if (body == hero_a)
                {
                    actionId -= 0x2F;
                }
                sprite_set_action((struct SpriteObj *)body, 2, actionId, 0);
                body->sprite->flags.bits.mode = 1;
            }
            partner = (body == hero_a) ? hero_b : hero_a;
            if ((partner->part->unk11E & 0x300) == 0 && (partner->mode & 6) == 2)
            {
                actionId = 0x2051;
                if (partner == hero_a)
                {
                    actionId -= 0x2F;
                }
                sprite_set_action((struct SpriteObj *)partner, 9, actionId, 0);
                partner->sprite->flags.bits.mode = 1;
            }
        }
        else if (body == partner)
        {
            if ((*modePtr & 6) == 2)
            {
                actionId = 0x2051;
                if (body == hero_a)
                {
                    actionId -= 0x2F;
                }
                sprite_set_action((struct SpriteObj *)body, 2, actionId, 0);
                body->sprite->flags.bits.mode = 1;
            }
        }
        else
        {
            if ((*modePtr & 6) == 2)
            {
                actionId = 0x2051;
                if (body == hero_a)
                {
                    actionId -= 0x2F;
                }
                sprite_set_action((struct SpriteObj *)body, 5, actionId, 0);
                body->sprite->flags.bits.mode = 1;
            }
            if ((partner->part->unk11E & 0x300) == 0 && (partner->mode & 6) == 2)
            {
                actionId = 0x2051;
                if (partner == hero_a)
                {
                    actionId -= 0x2F;
                }
                sprite_set_action((struct SpriteObj *)partner, 9, actionId, 0);
                partner->sprite->flags.bits.mode = 1;
            }
        }
        modeBits = *modePtr & 6;
        if (modeBits == 2 || modeBits == 4)
        {
            body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
            body->progress = 0;
            ((struct ActiveBits *)&body->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))partner_chase_pair_step;
    }
}

/*
 * Advances the body's state stack; when its step ends (flag 0x20), sends every child in its
 * chain jumping onto the child's partner (or onto this body when that is the partner): a
 * target 4 right and 8 below the partner's target plus its offset, an arc height from the
 * partner's height (its Z offset for a hero's own body, else its frame box height) and its
 * target Z. Each later child in the chain gets a larger handle value, then waits in
 * partner_step_wait.
 */
void partner_chase_pair_step(struct Actor *body)
{
    struct Actor *child;
    struct Actor *partner;
    s32 order;
    s32 height;

    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        order = 0;
        child = body->child;
        if (child != NULL)
        {
            do
            {
                partner = child->owner;
                if (body == partner)
                {
                    if ((child->mode & 6) == 2 || (child->mode & 6) == 4)
                    {
                        place_targets(child, body->baseX / 0x100 + body->ofsX + 4, body->baseY / 0x100 + body->ofsY, body->baseZ / 0x100 + body->ofsZ - 8, -1);
                        /* a hero's own body (embedded at Hero + 8) uses its Z offset */
                        if (body == (struct Actor *)((u8 *)body->part + 8))
                        {
                            height = body->ofsZ;
                        }
                        else
                        {
                            find_frame_entry((struct FrameObj *)body, 0);
                            height = body->unk47;
                        }
                        height += partner->baseZ / 0x100;
                        height += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x640, (height * height) / 0x40 + 0x28);
                        child->arcHeight = height;
                        set_motion_offsets(child, 0x480);
                    }
                }
                else
                {
                    if ((child->mode & 6) == 2 || (child->mode & 6) == 4)
                    {
                        place_targets(child, partner->baseX / 0x100 + partner->ofsX + 4, partner->baseY / 0x100 + partner->ofsY, partner->baseZ / 0x100 + partner->ofsZ - 8, -1);
                        if (partner == (struct Actor *)((u8 *)partner->part + 8))
                        {
                            height = partner->ofsZ;
                        }
                        else
                        {
                            find_frame_entry((struct FrameObj *)partner, 0);
                            height = partner->unk47;
                        }
                        height += partner->baseZ / 0x100;
                        height += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x640, (height * height) / 0x40 + 0x28);
                        child->arcHeight = height;
                        set_motion_offsets(child, 0x480);
                    }
                }
                /* handle / (1 - order * handle * 18 / 0x4000), 1.14 fixed point */
                child->motionStart = MATH_ROUTINE(s32 (*)(s32, s32, s32), iwram_div)((s16)(u16)child->motionStart << 14, 0x4000 - order++ * (s16)(u16)child->motionStart * 18, 1);
                child->state = (void (*)(struct Actor *))partner_step_wait;
                child = child->child;
            } while (child != NULL);
        }
        body->state = (void (*)(struct Actor *))NULL;
    }
}

/* Moves the used item (body) on towards the brother it is for; when it arrives it plays sound
   0x9F, its sprite is detached, the target (if he can react and is on the field) plays his
   catch action 8, and the item goes on to take effect in state_partner_action8. */
void partner_step_wait(struct Actor *body)
{
    struct World **world = &gWorld;
    struct Actor *hero_a;
    struct Actor *target;
    s32 action;
    s32 kind;

    hero_a = &(*world)->slots[6]->body;
    target = body->owner;
    step_motion(body);
    if (body->flags & 0x20)
    {
        kind = (*world)->curEntry->kind;
        switch (kind)
        {
        case 0xD:
        case 0xE:
            set_slot_value(0x9F, -1);
            break;
        default:
            set_slot_value(0x9F, -1);
            break;
        }
        obj_detach_active(body->sprite);
        if ((target->part->unk11E & HERO_CANT_ACT) == 0 && (target->mode & HERO_MODE_MASK) == HERO_MODE_ON_FIELD)
        {
            action = ANIM_SET_HERO_B;
            if (target == hero_a)
            {
                action -= ANIM_SET_HERO_B - ANIM_SET_HERO_A;
            }
            sprite_set_action((struct SpriteObj *)target, 8, action, 0);
            target->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))state_partner_action8;
    }
}

/* Once the used item (body) reaches the brother it is for: the user stops his throwing pose, the
   target cheers (if he can), the item's effect appears on him and the item takes effect: HP or
   SP restored with the points popping up, ailments cured, or a stat raised for 200 frames. */
void state_partner_action8(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[6]->body;
    struct Actor *target = body->owner;
    struct Actor *user;
    s32 action;
    s32 points;
    u16 effect;
    const u16 *effects;
    u8 *table;
    s32 index;

    if (target->sprite->flags.byte & 8)
    {
        user = &(body->part)->body;
        if (((struct ActionModeBits *)&user->mode)->mode == 1 ||
            ((struct ActionModeBits *)&user->mode)->mode == 2)
        {
            sprite_set_action((struct SpriteObj *)user, -1, -1, 0);
            user->sprite->flags.bits.mode = 0;
        }

        if ((target->part->unk11E & 0x300) == 0)
        {
            switch (gWorld->curEntry->type)
            {
            case ITEM_TYPE_HP:
            case ITEM_TYPE_SP:
            case ITEM_TYPE_HP_SP:
                if (target->part->slot == SLOT_HERO_A)
                {
                    set_slot_value(0xEB, -1);
                }
                if (target->part->slot == SLOT_HERO_B)
                {
                    set_slot_value(0xFD, -1);
                }
                if (((struct ActionModeBits *)&target->mode)->mode == 1)
                {
                    // the same action in each brother's animation set
                    action = 0x2051;
                    if (target == hero_a)
                    {
                        action -= 0x2F;
                    }
                    sprite_set_action((struct SpriteObj *)target, 0xB, action, 0);
                    target->sprite->flags.bits.mode = 1;
                }
                break;
            case ITEM_TYPE_CURE:
                if (target->part->slot == SLOT_HERO_A)
                {
                    set_slot_value(0xEB, -1);
                }
                if (target->part->slot == SLOT_HERO_B)
                {
                    set_slot_value(0xFD, -1);
                }
                break;
            case ITEM_TYPE_BOOST_A:
            case ITEM_TYPE_BOOST_B:
                set_slot_value(0x9C, -1);
                if (((struct ActionModeBits *)&target->mode)->mode == 1)
                {
                    action = 0x2051;
                    if (target == hero_a)
                    {
                        action -= 0x2F;
                    }
                    sprite_set_action((struct SpriteObj *)target, 0xA, action, 0);
                    target->sprite->flags.bits.mode = 1;
                }
                break;
            default:
                break;
            }
        }

        effects = gEffectCodeTable;
        index = ~((struct ActorPart *)gWorld->active)->slot;
        table = (u8 *)gWorld + 0x34E;
        effect = effects[table[index]];
        effect_spawn_at(effect, target->posX / 0x100, target->posY / 0x100 + 2,
                        target->posZ / 0x100 - 2, target);

        switch (gWorld->curEntry->type)
        {
        case ITEM_TYPE_HP:
            points = menu_cursor_pos(target->part->hp, target->part->maxHp,
                                     gWorld->curEntry->menuKind);
            popup_digit_spawn(points - target->part->hp, target->baseX / 0x100,
                              target->baseY / 0x100, (s8)target->ofsZ, 1);
            target->part->hp = points;
            break;
        case ITEM_TYPE_CURE:
            anim_stop_mode((struct AnimObj *)target->part);
            anim_bit100_release((struct AnimObj *)target->part);
            anim_end_mode((struct AnimObj *)target->part);
            anim_bit8_scale10a((struct AnimObj *)target->part);
            anim_bit20_scale10c((struct AnimObj *)target->part);
            anim_bit80_scale11c((struct AnimObj *)target->part);
            anim_clear_high_bits((struct AnimObj *)target->part);
            break;
        case ITEM_TYPE_SP:
            points = menu_cursor_pos(target->part->sp, target->part->maxSp,
                                     gWorld->curEntry->menuKind);
            popup_digit_spawn(points - target->part->sp, target->baseX / 0x100,
                              target->baseY / 0x100, (s8)target->ofsZ, 1);
            target->part->sp = points;
            break;
        case ITEM_TYPE_HP_SP:
            points = menu_cursor_pos(target->part->sp, target->part->maxSp,
                                     gWorld->curEntry->menuKind);
            popup_digit_spawn(points - target->part->sp, target->baseX / 0x100 - 0xC,
                              target->baseY / 0x100 - 4, (s8)target->ofsZ, 1);
            target->part->sp = points;
            points = menu_cursor_pos(target->part->hp, target->part->maxHp,
                                     gWorld->curEntry->menuKind);
            popup_digit_spawn(points - target->part->hp, target->baseX / 0x100 + 0xC,
                              target->baseY / 0x100 + 4, (s8)target->ofsZ, 1);
            target->part->hp = points;
            break;
        case ITEM_TYPE_BOOST_A:
            effect_spawn_at(0xCB, target->posX / 0x100, target->posY / 0x100 + 2,
                            target->posZ / 0x100 - 2, target);
            anim_set_motion_a((struct AnimObj *)target->part, (u16)(gWorld->curEntry->menuKind + 0x100), 200);
            anim_bit400_step((struct AnimObj *)target->part, 200);
            break;
        case ITEM_TYPE_BOOST_B:
            effect_spawn_at(0xCB, target->posX / 0x100, target->posY / 0x100 + 2,
                            target->posZ / 0x100 - 2, target);
            anim_set_motion_b((struct AnimObj *)target->part, (u16)(gWorld->curEntry->menuKind + 0x100), 200);
            anim_chance_start((struct AnimObj *)target->part, 200);
            break;
        default:
            obj_release((struct PoolObj *)body);
            break;
        }
        body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))release_partner_when_visible;
    }
}

/* Starts a hero's jump over to its partner's side: re-poses it (pose 3) if it is on the field, jumps
   it (speed 0x400, 0x28 px high) to (0x36, 0x5C) px when the partner is hero A, else to (0x28, 0x7C),
   plays the jump sound 0x2B and waits for the landing in step_motion_arrive. */
void hero_start_move(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[6]->body;
    struct Actor *partner = body->owner;
    s32 action;

    if ((body->mode & HERO_MODE_MASK) == HERO_MODE_ON_FIELD)
    {
        // the same action in each brother's animation set
        action = ANIM_SET_HERO_B + 0x17;
        if (body == hero_a)
        {
            action -= ANIM_SET_HERO_B - ANIM_SET_HERO_A;
        }
        sprite_set_action((struct SpriteObj *)body, 3, action, 0);
        body->sprite->flags.bits.mode = 1;
    }
    body->sprite->flags.bits.mode = 1;
    place_targets(body, partner == hero_a ? 0x36 : 0x28, partner == hero_a ? 0x5C : 0x7C, 0, 0x100);
    set_step_and_offsets(body, 0x400, 0x28);
    set_slot_value(0x2B, -1);
    body->state = (void (*)(struct Actor *))step_motion_arrive;
}

/* Each frame while a hero hops over to its partner: steps the jump, and when it lands, takes the
   landing pose, snaps onto the partner, sets the 0x18-frame countdown and plays sound 0xAE. */
void step_motion_arrive(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[6]->body;
    struct Actor *partner = body->owner;
    s32 action;

    if (step_motion(body) == 0)
    {
        if ((body->mode & HERO_MODE_MASK) == HERO_MODE_ON_FIELD)
        {
            // the landing animation in each brother's set
            action = ANIM_SET_HERO_B + 1;
            if (body == hero_a)
            {
                action -= ANIM_SET_HERO_B - ANIM_SET_HERO_A;
            }
            sprite_set_action((struct SpriteObj *)body, 4, action, 0);
            body->sprite->flags.bits.mode = 1;
        }
        body->posX = partner->posX;
        body->posY = partner->posY;
        body->posZ = partner->posZ;
        HERO_WORK(body)->step = 0x18;
        set_slot_value(0xAE, -1);
        body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))pair_countdown_spawn;
    }
}

/* Once the item's (child's) appearing animation has finished: plays sound 0x9F, gives the user
   (body) its pose 5 if it is on the field, the brother it is for (partner) its pose 1 and the item
   its flight animation, then the item flies to him (child_launch) and the user goes on to
   pose_switch. */
void child_visible_check(struct Actor *user)
{
    struct Actor *hero_a = &gWorld->slots[6]->body;
    s32 action;

    if ((user->child)->sprite->flags.byte & HERO_SPRITE_ANIM_DONE)
    {
        set_slot_value(0x9F, -1);
        if ((user->mode & HERO_MODE_MASK) == HERO_MODE_ON_FIELD)
        {
            // the same action in each brother's animation set
            action = ANIM_SET_HERO_B + 1;
            if (user == hero_a)
            {
                action -= ANIM_SET_HERO_B - ANIM_SET_HERO_A;
            }
            sprite_set_action((struct SpriteObj *)user, 5, action, 0);
            user->sprite->flags.bits.mode = 1;
        }
        // the partner is the other brother: it uses the other animation set
        sprite_set_action((struct SpriteObj *)user->owner, 1, user == hero_a ? ANIM_SET_HERO_B + 1 : ANIM_SET_HERO_A + 1, 0);
        (user->owner)->sprite->flags.bits.mode = 1;
        sprite_set_action((struct SpriteObj *)user->child, 1, 0x208C, 0);
        (user->child)->state = (void (*)(struct Actor *))child_launch;
        user->state = (void (*)(struct Actor *))pose_switch;
    }
}

/* Once the hero's animation ends: plays sound 0x2B, re-poses it (pose 6) if it is in mode 2, and
   swaps the two heroes' spots: hero A starts at (0x28, 0x7C) px and moves to (0x36, 0x5C), the other
   hero the other way round. Then it waits for the move to end (wait_motion_end). */
void pose_switch(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[6]->body;
    s32 action;

    if (body->sprite->flags.byte & 8)
    {
        set_slot_value(0x2B, -1);
        if ((body->mode & 6) == 2)
        {
            action = 0x2068;
            if (body == hero_a)
            {
                action -= 0x2F;
            }
            sprite_set_action((struct SpriteObj *)body, 6, action, 0);
            body->sprite->flags.bits.mode = 1;
        }
        body->posX = (body == hero_a) ? 0x2800 : 0x3600;
        body->baseX = body->posX;
        body->posY = (body == hero_a) ? 0x7C00 : 0x5C00;
        body->baseY = body->posY;
        place_targets(body, (body == hero_a) ? 0x36 : 0x28, (body == hero_a) ? 0x5C : 0x7C, 0, 0x100);
        set_step_and_offsets(body, 0x400, 0x28);
        body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_motion_end;
    }
}

/* State of the item object thrown at a hero (set by child_visible_check): once its animation
   ends, plays the acting hero's effect on the target, poses the target (pose 2), removes the
   item and has the target wait 0x18 frames before the item takes effect (menu_cursor_follow). */
void child_launch(struct Actor *item)
{
    struct World *world = gWorld;
    struct Actor *hero_a = &world->slots[6]->body;
    struct Actor *target = item->owner;
    s32 action;
    s32 heroIndex;
    const u16 *effects;
    u8 *heroEffect;
    u16 effect;

    if (item->sprite->flags.byte & 8)
    {
        effects = gEffectCodeTable;
        heroIndex = ~((struct ActorPart *)world->active)->slot;
        heroEffect = world->pick34A[2];
        effect = effects[heroEffect[heroIndex]];
        effect_spawn_at(effect, target->posX / 0x100, target->posY / 0x100 + 2, target->posZ / 0x100 - 2, target);
        action = 0x2052;
        if (target == hero_a)
        {
            action -= 0x2F;
        }
        sprite_set_action((struct SpriteObj *)target, 2, action, 0);
        target->sprite->flags.bits.mode = 1;
        obj_release((struct PoolObj *)item);
        HERO_WORK(target)->step = 0x18;
        target->state = (void (*)(struct Actor *))menu_cursor_follow;
    }
}

// After the hero's wait (step) runs out: applies the item in use to its HP (with AMOUNT_FULL, to SP as
// well), puts its battle part back in its slot (keeping its home spot and partBits bit 7), plays
// sound 0x2B and sends the hero back to its place in the line-up (land_at_target_height).
void menu_cursor_follow(struct Actor *body)
{
    s16 *points;
    struct Actor *hero_a;
    struct ActorPart *data;
    struct ActionEntry *item;
    s32 savedBit7;
    s32 homeX;
    s32 homeY;
    s32 homeH;
    s32 placeX;
    s32 placeY;

    hero_a = &gWorld->slots[6]->body;
    if (HERO_WORK(body)->step > 0)
    {
        HERO_WORK(body)->step--;
        return;
    }
    data = body->part;
    item = gWorld->curEntry;
    if (item->menuKind == AMOUNT_FULL)
    {
        points = &data->hp;
        *points = menu_cursor_pos(*points, data->maxHp, item->menuKind);
        points = &data->sp;
        *points = menu_cursor_pos(*points, data->maxSp, gWorld->curEntry->menuKind);
    }
    else
    {
        points = &data->hp;
        *points = menu_cursor_pos(*points, data->maxHp, item->menuKind);
    }

    // place_part_in_slot resets these, so keep them across the call.
    savedBit7 = data->flags110 >> 7;
    homeX = data->targetX;
    homeY = data->targetY;
    homeH = data->targetH;
    place_part_in_slot(data->counter, data->slot, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, 0, 1);
    data->targetX = homeX;
    data->targetY = homeY;
    data->targetH = homeH;
    ((struct PartBitsFlags *)&data->flags110)->bit7 = savedBit7;

    ((struct WorldInputBits *)&gWorld->figMode2C0.byte)->lo2 = 0;
    set_slot_value(0x2B, -1);
    sprite_set_action((struct SpriteObj *)body, 5, -1, 0);
    body->sprite->flags.bits.mode = 1;
    placeX = (body == hero_a) ? 0x36 : 0x28;
    placeY = (body == hero_a) ? 0x5C : 0x7C;
    place_targets(body, placeX, placeY, 0, 0x100);
    set_step_and_offsets(body, 0x300, 0x20);
    body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))land_at_target_height;
}

// Pair step when the body's sprite has flag 8: spawns up to two linked copies of the body,
// hands the lead to the other hero when the current scene entry allows a switch, then sets the
// sprite actions of the body and its partner (or the chain's tail when they are the same hero)
// and ends the pair state.
void pair_partner_swap(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[6]->body;
    struct Actor *hero_b = &gWorld->slots[7]->body;
    struct Actor *partner = body->owner;
    struct Actor *child;
    struct Actor *tail;
    s32 count;
    s32 action;
    s32 modeBits;

    if (body->sprite->flags.byte & 8)
    {
        for (count = 0; count < 2; count++)
        {
            child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0, (struct PoolObj *)0);
            ((struct Flags78Bits *)&child->flags78)->kind = 1;
            child->posX += 0x1000;
            child->baseX = child->posX;
            child->baseY = child->posY;
            child->posZ += 0x1000;
            child->baseZ = child->posZ;
            if (gWorld->curEntry->switchByte == 0)
            {
                break;
            }
            partner = (partner == hero_a) ? hero_b : hero_a;
            body->owner = partner;
            if ((partner->mode & 6) != 2)
            {
                break;
            }
        }

        tail = body->child;
        while (tail->child != NULL)
        {
            tail = tail->child;
        }
        if (body == partner)
        {
            if ((body->mode & 6) == 2)
            {
                action = 0x2051;
                if (body == hero_a)
                {
                    action -= 0x2F;
                }
                sprite_set_action((struct SpriteObj *)body, 3, action, 0);
                body->sprite->flags.bits.mode = 1;
            }
            sprite_set_action((struct SpriteObj *)tail, 3, 0, 0);
            modeBits = body->mode & 6;
            if (modeBits == 2 || modeBits == 4)
            {
                body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x18);
                body->progress = 0;
                ((struct ActiveBits *)&body->flags)->active = 0;
            }
        }
        else
        {
            if ((body->mode & 6) == 2)
            {
                action = 0x2051;
                if (body == hero_a)
                {
                    action -= 0x2F;
                }
                sprite_set_action((struct SpriteObj *)body, 4, action, 0);
                body->sprite->flags.bits.mode = 1;
            }
            if ((partner->part->unk11E & 0x300) == 0 && (partner->mode & 6) == 2)
            {
                action = 0x2051;
                if (partner == hero_a)
                {
                    action -= 0x2F;
                }
                sprite_set_action((struct SpriteObj *)partner, 9, action, 0);
                partner->sprite->flags.bits.mode = 1;
            }
            sprite_set_action((struct SpriteObj *)tail, 4, 0, 0);
            modeBits = body->mode & 6;
            if (modeBits == 2 || modeBits == 4)
            {
                body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
                body->progress = 0;
                ((struct ActiveBits *)&body->flags)->active = 0;
            }
        }
        body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))pair_children_end;
    }
}



// Actor.flags79: the motion has finished (state_stack_advance_progress went past 0x3FFF).
#define ACTOR_MOTION_DONE 0x20

struct MapEntry
{
    u8 filler0[0x2];
    u8 kind;
};


static inline void child_place(struct Actor *child, struct Actor *src, struct Actor *partner)
{
    s32 px = src->baseX / 0x100 + (s8)(u8)src->ofsX + 4;
    s32 py = src->baseY / 0x100 + (s8)(u8)src->ofsY;
    s32 offZ;

    place_targets(child, px, py, src->baseZ / 0x100 + (s8)(u8)src->ofsZ - 8, -1);
    if (src == (struct Actor *)((u8 *)src->part + 8)) {
        offZ = (s8)(u8)src->ofsZ;
    } else {
        find_frame_entry((struct FrameObj *)src, 0);
        offZ = (s8)src->unk47;
    }
    offZ += partner->baseZ / 0x100;
    offZ += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x640, (offZ * offZ) / 0x40 + 0x28);
    child->arcHeight = offZ;
    set_motion_offsets(child, 0x480);
}

// Waits for the pair's motion to finish, then releases the last actor of the child chain and sends
// every other child to its next pose: each one is placed relative to its partner (to this actor when
// it is the partner) and left to child_hold_settle. This actor's state ends there.
void pair_children_end(struct Actor *obj)
{
    struct Actor *child;

    state_stack_advance_progress(obj);
    if (obj->flags & ACTOR_MOTION_DONE) {
        struct Actor *last = obj->child;

        while (last->child != 0) {
            last = last->child;
        }
        obj_release((struct PoolObj *)last);
        set_slot_value(0xAE, -1);
        child = obj->child;
        while (child != 0) {
            struct Actor *partner = child->owner;

            if ((child->mode & 6) == 2 || (child->mode & 6) == 4) {
                sprite_set_action((struct SpriteObj *)child, 1, ((struct MapEntry *)gWorld->curEntry)->kind + 0x4188, 0);
                child->sprite->flags.bits.mode = 1;
            }
            if (obj == partner) {
                if ((child->mode & 6) == 2 || (child->mode & 6) == 4) {
                    child_place(child, obj, partner);
                }
            } else {
                if ((child->mode & 6) == 2 || (child->mode & 6) == 4) {
                    child_place(child, partner, partner);
                }
            }
            child->state = child_hold_settle;
            child = child->child;
        }
        obj->state = 0;
    }
}

/* Settles a child actor after its hold: steps its motion, and while the motion is inside its
 * window (step and phase against speedLo / speedHi) sets its pose to action 2. When the motion is
 * done, it lets go of the pose and the data body, returns the partner to its pose, and moves on
 * to state_partner_action8. */
void child_hold_settle(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *partner = obj->owner;
    s32 inWindow;
    register s32 window asm("r2");
    s32 speedLo;
    s32 speedHi;
    s32 phase;

    step_motion(obj);
    speedLo = obj->dhStep;
    speedHi = obj->ground;
    window = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speedHi << 14, speedLo);
    if ((s16)obj->timer <= window) {
        phase = (s16)(u16)obj->progress;
        inWindow = 1;
        if (phase >= window)
            goto window_done;
    }
    inWindow = 0;
window_done:
    if (inWindow) {
        if ((obj->mode & 6) == 2 || (obj->mode & 6) == 4) {
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            obj->sprite->flags.bits.mode = 1;
        }
    }
    if (obj->flags & 0x20) {
        struct Actor *dataBody;

        set_slot_value(0x9F, -1);
        obj_detach_active(obj->sprite);
        dataBody = (struct Actor *)((u8 *)obj->part + 8);
        if ((dataBody->mode & 6) == 2 || (dataBody->mode & 6) == 4) {
            sprite_set_action((struct SpriteObj *)dataBody, -1, -1, 0);
            dataBody->sprite->flags.bits.mode = 0;
        }
        if ((partner->part->unk11E & 0x300) == 0 && (partner->mode & 6) == 2) {
            u32 action = 0x2051;

            if (partner == heroA) {
                action -= 0x2F;
            }
            sprite_set_action((struct SpriteObj *)partner, 8, action, 0);
            partner->sprite->flags.bits.mode = 1;
        }
        obj->state = (void (*)(struct Actor *))state_partner_action8;
    }
}

/* Starts the marker child of an actor: a body in the (flags76 & 6) == 2 mode first takes its hero
   animation, ANIM_SET_HERO_B (ANIM_SET_HERO_A for hero A, 0x2F lower), in pose mode 1. Then the
   marker child is spawned, plays 0x208D and gets flags78 mode 1; the actor moves on to
   pair_partner_swap. */
void spawn_marker_child(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *marker;

    if ((obj->mode & 6) == 2) {
        u32 action = ANIM_SET_HERO_B;

        if (obj == heroA) {
            action -= 0x2F;
        }
        sprite_set_action((struct SpriteObj *)obj, 1, action, 0);
        obj->sprite->flags.bits.mode = 1;
    }
    marker = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0, (struct PoolObj *)0);
    sprite_set_action((struct SpriteObj *)marker, 1, 0x208D, 0);
    marker->flags78 = (marker->flags78 & 0x1F) | 0x20;
    obj->state = (void (*)(struct Actor *))pair_partner_swap;
}

/* Each frame advances the actor's motion. Once its height z has reached targetZ, it
   plays action 6 (the landing pose), sets the pose mode to 1 and moves on to
   motion_done_start_wait. */
void land_at_target_height(struct Actor *obj)
{
    step_motion(obj);
    if (obj->baseZ >= obj->posZ) {
        sprite_set_action((struct SpriteObj *)obj, 6, -1, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = motion_done_start_wait;
    }
}

/* Move-end state (set by pose_switch): steps the motion each frame. Once step_motion reports it has
 * stopped, clears the sprite action (-1, -1) and drops the state. */
void wait_motion_end(struct Actor *obj)
{
    u8 moving = step_motion(obj);
    if (moving == 0) {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = 0;
    }
}

// Counts obj->step down one frame at a time. When it runs out, spawns the child object 0x208C
// under obj, gives the child one count less, starts its action 0, and hands obj over to
// child_visible_check.
void pair_countdown_spawn(struct Actor *obj)
{
    u16 frames = (s16)obj->timer;

    if ((s16)(s16)obj->timer > 0) {
        obj->timer = frames - 1;
    } else {
        obj_spawn_linked((struct PoolObj *)obj, 0x208C, (struct PoolObj *)0);
        obj->child->drawDepth = obj->drawDepth - 1;
        sprite_set_action((struct SpriteObj *)obj->child, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))child_visible_check;
    }
}

/* Once the partner is on screen, stops its animation if it is in motion mode 2 or 4 and clears
   its pose mode, then releases this actor. */
void release_partner_when_visible(struct Actor *obj)
{
    struct Actor *partner = obj->owner;

    if (partner->sprite->flags.bits.animDone) {
        u32 motionMode = partner->mode & 6;

        if (motionMode == 2 || motionMode == 4) {
            sprite_set_action((struct SpriteObj *)partner, -1, -1, 0);
            partner->sprite->flags.bits.mode = 0;
        }
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the actor's motion has finished, starts its wait: sprite action 0 with animation 0x2050
 * (0x2003 for hero A, whose body is gWorld->heroA), clears the pose mode, sets a 60-step countdown
 * (0x3C) and hands over to wait_countdown_heroes_anim. */
void motion_done_start_wait(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;

    if (step_motion(obj) == 0) {
        u32 action = 0x2050;

        if (obj == heroA) {
            action -= 0x4D;
        }
        sprite_set_action((struct SpriteObj *)obj, 0, action, 0);
        obj->sprite->flags.bits.mode = 0;
        obj->timer = 0x3C;
        obj->state = wait_countdown_heroes_anim;
    }
}

/* Counts the object's step down to 0; then both heroes switch to sprite action 7 (0x2039 and 0x2068),
   the object's pose mode becomes 1, and it moves on to hero_a_anim_when_visible. */
void wait_countdown_heroes_anim(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    u16 step = (s16)obj->timer;

    if ((s16)(s16)obj->timer > 0) {
        obj->timer = step - 1;
    } else {
        sprite_set_action((struct SpriteObj *)heroA, 7, 0x2039, 0);
        sprite_set_action((struct SpriteObj *)heroB, 7, 0x2068, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = hero_a_anim_when_visible;
    }
}

/* Once obj's pose is visible: clears slot 6, puts hero A on action 8 (image 0x2039) in
   mode 1, and moves obj on to hero_b_anim_and_mode. */
void hero_a_anim_when_visible(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;

    if (obj->sprite->flags.bits.animDone) {
        set_slot_value(6, -1);
        sprite_set_action((struct SpriteObj *)heroA, 8, 0x2039, 0);
        heroA->sprite->flags.bits.mode = 1;
        obj->state = hero_b_anim_and_mode;
    }
}

/* Clears slot 0x18, puts hero B on sprite action 8 (image 0x2068) in mode 1, and moves obj on to
 * heroes_release_anim_when_visible. */
void hero_b_anim_and_mode(struct Actor *obj)
{
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    set_slot_value(0x18, -1);
    sprite_set_action((struct SpriteObj *)heroB, 8, 0x2068, 0);
    heroB->sprite->flags.bits.mode = 1;
    obj->state = heroes_release_anim_when_visible;
}

/* State: waits until obj's pose is visible. Then both heroes' sprite actions are released
   (action -1) and obj drops its state, so the hero animation is no longer driven from here. */
void heroes_release_anim_when_visible(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    if (obj->sprite->flags.bits.animDone) {
        sprite_set_action((struct SpriteObj *)heroA, -1, -1, 0);
        sprite_set_action((struct SpriteObj *)heroB, -1, -1, 0);
        obj->state = 0;
    }
}
