#include "global.h"
#include "struct/actor_pose.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/flags79_bits.h"
#include "struct/pose_bits.h"
#include "struct/world.h"
#include "struct/actor_obj.h"
#include "actor/actor_motion.h"
#include "actor/owner_moves.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "hero/pair_tracked.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "struct/actor_part.h"
#include "actor/actor_candidates.h"

struct PartBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct Unk11Bits
{
    u8 low6 : 6;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct HighBitByte
{
    u8 low7 : 7;
    u8 high : 1;
};

struct Unk111Bit3
{
    u8 low3 : 3;
    u8 b3 : 1;
    u8 high4 : 4;
};

struct ActorInfo
{
    u8 filler0[0x1C];
    u8 flags1C; // 0x80: the root part of a linked actor
    u8 flags1D; // 0x10: can't be knocked back
};

struct Hero
{
    u8 filler0[0x08];
    struct ActorObj body;
    u8 filler0D0[0xD2 - 0xD0];
    u16 unkD2;  // the current hit's value, for resolve_contact_action
    u8 unkD4;   // low 7 bits: the current hit's kind
    u8 filler0D5[0x110 - 0xD5];
    u8 unk110;
};

/* Actor mode bits 1-2: 2 or 4 means the actor is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* ActorPose.flags12 bit set once the pose's current animation has played out. */
#define HERO_SPRITE_ANIM_DONE 8

/* ActorObj.flags79 bit set once the current motion (or state-stack progress) has finished. */
#define HERO_FLAG_MOTION_DONE 0x20

/* sprite_set_action arguments for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F

extern struct World *gWorld;
extern u8 gRoom149Layer0[];
extern u8 gText[];



/*
 * Hero B state: advances B's progress and, once obj's owner has a partner and B has risen above the
 * owner's base height (progress * B's height offset), links the owner (hero_b_link_a). When B's
 * motion is done, B jumps in an arc 0x20 high (speed 0x600) to the owner's base spot plus its
 * offsets (24 pixels to the left), B and its child take action 0x13 (0x2066 and 0x2095) and obj
 * moves on to hero_b_follow_child_pos_then_next.
 */
void hero_b_partner_place_height(struct ActorObj *obj)
{
    struct ActorObj *body = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorObj *owner = obj->owner;
    u32 mode;

    state_stack_advance_progress((struct Actor *)body);
    if ((struct ActorObj *)owner->paramA8 != 0 && (owner->baseH << 6) < body->unkC5 * body->progress)
    {
        if (HERO_MODE_ACTIVE(owner->mode))
        {
            owner->state = hero_b_link_a;
        }
    }
    if (body->flags & HERO_FLAG_MOTION_DONE)
    {
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            place_targets((struct Actor *)body, owner->baseX / 0x100 + owner->offsetC3 - 24,
                          owner->baseY / 0x100 + owner->offsetC4, 0, -1);
            body->unk92 = 0x20; /* arc height */
            set_motion_offsets((struct Actor *)body, 0x600);
        }
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            sprite_set_action((struct SpriteObj *)body, 0x13, 0x2066, 0);
            ((struct PoseBits *)&body->pose->flags)->mode = 1;
        }
        if (body->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body->child, 0x13, 0x2095, 0);
            ((struct PoseBits *)&body->child->pose->flags)->mode = 0;
        }
        obj->state = hero_b_follow_child_pos_then_next;
    }
}

/*
 * Hero B state: steps B's jump while carrying its child along (the child takes B's position).
 * Once obj's owner has a partner and B is above the owner's base height, links the owner
 * (hero_b_link_a). When the jump has landed, plays sound 0x65, B takes action 0 (0x2005) and
 * obj moves on to hero_pair_active_finish_both.
 */
void hero_b_follow_child_pos_then_next(struct ActorObj *obj)
{
    struct ActorObj *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorObj *owner = obj->owner;
    u32 mode;

    step_motion((struct Actor *)heroB);
    heroB->child->posX = heroB->posX;
    heroB->child->posY = heroB->posY;
    heroB->child->posH = heroB->posH;
    if ((struct ActorObj *)owner->paramA8 != 0 && owner->baseH < heroB->posH + heroB->unkC5)
    {
        mode = owner->mode & 6;
        if (mode == 2 || mode == 4)
        {
            owner->state = hero_b_link_a;
        }
    }
    if (heroB->flags & HERO_FLAG_MOTION_DONE)
    {
        set_slot_value(0x65, -1);
        mode = heroB->mode & 6;
        if (mode == 2 || mode == 4)
        {
            sprite_set_action((struct SpriteObj *)heroB, 0, 0x2005, 0);
            ((struct PoseBits *)&heroB->pose->flags)->mode = 1;
        }
        obj->state = hero_pair_active_finish_both;
    }
}

/*
 * Hero pair state: once hero B's pose has finished (pose flag 8), releases B's child, clears slot
 * 0x53 and, for hero A and then hero B (each only in mode 2 or 4), sends the hero to its part's
 * target position (8.8 fixed point, speed 0x400), sets the standing action (0x2002, or 0x204F
 * when it has a slot), faces it along the two halves of its targetX word, clears its pose mode
 * and hands it to enter_finish_rebuild.
 */
void hero_pair_active_finish_both(struct ActorObj *obj)
{
    struct Hero *heroA;
    struct ActorObj *bodyA;
    struct ActorObj *bodyB;
    struct ActorPart *part;
    s16 *facing;
    s32 fixed;
    s32 x;
    s32 y;
    s32 h;

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    bodyB = &gWorld->slots[HERO_SLOT_B]->body;
    if (bodyB->pose->flags & 8)
    {
        obj_release((struct PoolObj *)bodyB->child);
        set_slot_value(0x53, -1);

        /* hero A */
        if ((heroA->body.mode & 6) == 2 || (heroA->body.mode & 6) == 4)
        {
            part = bodyA->part;
            fixed = part->targetX;
            if (fixed < 0)
                fixed += 0xff;
            x = fixed >> 8;
            fixed = part->targetY;
            if (fixed < 0)
                fixed += 0xff;
            y = fixed >> 8;
            fixed = part->targetH;
            if (fixed < 0)
                fixed += 0xff;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyA, x, y, h, -1);
            set_motion_start((struct Actor *)bodyA, 0x400);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND_POSED, 0);
            }
            ((struct Unk11Bits *)&bodyA->pose->unk11)->b6 = (facing = (s16 *)&bodyA->targetX)[0] >= facing[1];
            ((struct PoseBits *)&bodyA->pose->flags)->mode = 0;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild((struct Actor *)bodyA);
        }

        /* hero B */
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            part = bodyB->part;
            fixed = part->targetX;
            if (fixed < 0)
                fixed += 0xff;
            x = fixed >> 8;
            fixed = part->targetY;
            if (fixed < 0)
                fixed += 0xff;
            y = fixed >> 8;
            fixed = part->targetH;
            if (fixed < 0)
                fixed += 0xff;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyB, x, y, h, -1);
            set_motion_start((struct Actor *)bodyB, 0x400);
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND_POSED, 0);
            }
            ((struct Unk11Bits *)&bodyB->pose->unk11)->b6 = (facing = (s16 *)&bodyB->targetX)[0] >= facing[1];
            ((struct PoseBits *)&bodyB->pose->flags)->mode = 0;
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            bodyB->state = 0;
            enter_finish_rebuild((struct Actor *)bodyB);
        }
    }
}

/* Hero B's hit lands on obj: unless obj's actor can't be knocked back, marks its part as hit by B
 * and knocked back, resolves the hit (kind 0x46, value 0xCC), counts it on B and, while the actor
 * is still alive or knocked back, spawns effect 0x6C4 at it. Then the actor's root part (obj, or
 * for a multi-part actor the part flagged as root, which takes obj's motion speed) jumps back to
 * its target position in an arc 0x30 above it and stops in obj_stop_b. */
void hero_b_link_a(struct ActorObj *obj)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct ActorObj *body = &hero->body;
    struct ActorObj *hitObj = obj;
    struct ActorPart *part;
    struct ActorPart *head;

    if (obj->part->info->flags1D & 0x10)
    {
        obj->state = 0;
        return;
    }
    ((struct Unk111Bit3 *)&obj->part->unk111)->b3 = 1;
    ((struct PartBits *)&obj->part->unk111)->b1 = 1;
    ((struct HighBitByte *)&hero->unkD4)->low7 = 0x46;
    hero->unkD2 = 0xCC;
    resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)obj, 0, 0, (u32)(gRoom149Layer0 + 0x59));
    body->unk24++;
    head = obj->part;
    if (head->unkF6 > 0 || (head->unk111 & 2) != 0)
    {
        s32 x = obj->baseX / 0x100 + obj->offsetC3;
        s32 y = obj->baseY / 0x100 + obj->offsetC4;
        effect_spawn_at(0x6C4, x, y, 0, obj);
    }
    obj->paramA8 = 0;
    head = obj->part;
    if (head->link != 0)
    {
        struct ActorPart *root;
        obj->state = 0;
        root = head;
        while ((root->info->flags1C & 0x80) == 0)
        {
            root = root->link;
        }
        obj = (struct ActorObj *)((u8 *)root + 8);
        root->sub8.motionSpeed = hitObj->motionSpeed;
    }
    obj->owner = hitObj;
    if (HERO_MODE_ACTIVE(obj->mode))
    {
        part = obj->part;
        place_targets((struct Actor *)obj, part->targetX / 0x100, part->targetY / 0x100, part->targetH / 0x100, -1);
        obj->unk92 = obj->part->targetH / 0x100 + 0x30;
        set_motion_offsets((struct Actor *)obj, 0x600);
    }
    obj->state = obj_stop_b;
}

/* Ends hero B's link with the actor obj is attached to: plays sound 0x15E, releases B's child object,
   switches the owner (while active) to hero_b_link_b, spawns effect 0x6AF at B, clears B's tag and
   counter bytes, starts action 0x10 on B (0x2066) and its child (0x2095), and moves on to
   hero_b_active_a. */
void hero_b_unlink_a(struct ActorObj *obj)
{
    struct ActorObj *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorObj *owner = obj->owner;
    u32 mode;

    set_slot_value(0x15E, -1);
    obj_release((struct PoolObj *)heroB->child);
    mode = owner->mode & 6;
    if (mode == 2 || mode == 4)
    {
        owner->state = hero_b_link_b;
    }
    effect_spawn_at(0x6AF, heroB->posX / 0x100, heroB->posY / 0x100, heroB->posH / 0x100, heroB);
    heroB->byte74 = 0;
    heroB->byte75 = 0;
    mode = heroB->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)heroB, 0x10, 0x2066, 0);
        ((struct PoseBits *)&heroB->pose->flags)->mode = 1;
    }
    if (heroB->child != 0)
    {
        sprite_set_action((struct SpriteObj *)heroB->child, 0x10, 0x2095, 0);
        ((struct PoseBits *)&heroB->child->pose->flags)->mode = 0;
    }
    obj->state = hero_b_active_a;
}

/*
 * Hero B state: once B's pose animation has played out, B (while active) and its child take
 * action 0x11 (0x2066 and 0x2095), B jumps in an arc 0x30 high (speed 0x600) to its own base
 * spot plus its offsets (24 pixels to the left), and obj moves on to hero_b_flagged_a.
 */
void hero_b_active_a(struct ActorObj *obj)
{
    struct ActorObj *body = &gWorld->slots[HERO_SLOT_B]->body;
    u32 mode;
    u16 arcHeight;

    if (body->pose->flags & HERO_SPRITE_ANIM_DONE)
    {
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            sprite_set_action((struct SpriteObj *)body, 0x11, 0x2066, 0);
            ((struct PoseBits *)&body->pose->flags)->mode = 1;
        }
        if (body->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body->child, 0x11, 0x2095, 0);
            ((struct PoseBits *)&body->child->pose->flags)->mode = 0;
        }
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            place_targets((struct Actor *)body, body->baseX / 0x100 + body->offsetC3 - 24,
                          body->baseY / 0x100 + body->offsetC4, 0, -1);
            arcHeight = 0x30;
            body->unk92 = arcHeight;
            set_motion_offsets((struct Actor *)body, 0x600);
        }
        obj->state = hero_b_flagged_a;
    }
}

/*
 * Hero B state: moves B along its jump (from hero_b_active_a). Once it has landed, plays sound
 * 0x2E and spawns effect 0x1E at B, gives B (while active) action 8 (0x2000, or 0x204D for the
 * other hero's sprite set), turns it to face the other way (pose bit 6), and moves obj on to
 * heroes_step.
 */
void hero_b_flagged_a(struct ActorObj *obj)
{
    struct ActorObj *body = &gWorld->slots[HERO_SLOT_B]->body;
    u32 mode;

    step_motion((struct Actor *)body);
    if (body->flags & HERO_FLAG_MOTION_DONE)
    {
        set_slot_value(0x2E, -1);
        effect_spawn_at(0x1E, body->posX / 0x100, body->posY / 0x100, body->posH / 0x100, body);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            if (body->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)body, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)body, 8, 0x204D, 0);
            }
            ((struct PoseBits *)&body->pose->flags)->mode = 1;
        }
        ((struct Unk11Bits *)&body->pose->unk11)->b6 = 1;
        obj->state = heroes_step;
    }
}

/*
 * Hero pair state: once hero B's pose animation has played out, plays sound 0x53 and sends hero A
 * and then hero B (each only while active) to the rest position in its part (8.8 fixed point, speed
 * 0x400), gives it the standing action, faces it along its move, clears its pose mode and hands it
 * to enter_finish_rebuild.
 */
void heroes_step(struct ActorObj *obj)
{
    struct Hero *heroA;
    struct ActorObj *bodyA;
    struct ActorObj *bodyB;
    struct ActorPart *part;
    s16 *span;
    s32 fixed;
    s32 x;
    s32 y;
    s32 h;

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    bodyB = &gWorld->slots[HERO_SLOT_B]->body;
    if (bodyB->pose->flags & HERO_SPRITE_ANIM_DONE)
    {
        set_slot_value(0x53, -1);

        /* hero A */
        if (HERO_MODE_ACTIVE(heroA->body.mode))
        {
            part = bodyA->part;
            fixed = part->targetX;
            if (fixed < 0)
                fixed += 0xff;
            x = fixed >> 8;
            fixed = part->targetY;
            if (fixed < 0)
                fixed += 0xff;
            y = fixed >> 8;
            fixed = part->targetH;
            if (fixed < 0)
                fixed += 0xff;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyA, x, y, h, -1);
            set_motion_start((struct Actor *)bodyA, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND_POSED, 0);
            }
            /* mirror unless the move goes right (low half of targetX = start x, high half = target x) */
            ((struct Unk11Bits *)&bodyA->pose->unk11)->b6 = (span = (s16 *)&bodyA->targetX)[0] >= span[1];
            ((struct PoseBits *)&bodyA->pose->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild((struct Actor *)bodyA);
        }

        /* hero B */
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            part = bodyB->part;
            fixed = part->targetX;
            if (fixed < 0)
                fixed += 0xff;
            x = fixed >> 8;
            fixed = part->targetY;
            if (fixed < 0)
                fixed += 0xff;
            y = fixed >> 8;
            fixed = part->targetH;
            if (fixed < 0)
                fixed += 0xff;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyB, x, y, h, -1);
            set_motion_start((struct Actor *)bodyB, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            if (bodyB->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND_POSED, 0);
            }
            ((struct Unk11Bits *)&bodyB->pose->unk11)->b6 = (span = (s16 *)&bodyB->targetX)[0] >= span[1];
            ((struct PoseBits *)&bodyB->pose->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->state = 0;
            enter_finish_rebuild((struct Actor *)bodyB);
        }
    }
}

/* Hero B's second hit on target: resolves the hit (kind 0x48, value 0xF3), counts it and
   spawns the hit effect. Unless the target can't be knocked back, its root part is then
   knocked back home in an arc, and obj_stop_a waits for it to land. */
void hero_b_link_b(struct ActorObj *target)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct ActorObj *body = &hero->body;
    struct ActorObj *hitObj = target;
    struct ActorPart *part;
    struct ActorPart *head;

    if (target->part->info->flags1D & 0x10)
    {
        ((struct HighBitByte *)&hero->unkD4)->low7 = 0x48;
        hero->unkD2 = 0xF3;
        resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)target, 0, 0, (u32)(gText + 0x5F065));
        body->unk24++;
        head = target->part;
        if (head->unkF6 > 0 || (head->unk111 & 2) != 0)
        {
            s32 x = target->baseX / 0x100 + target->offsetC3;
            s32 y = target->baseY / 0x100 + target->offsetC4;
            effect_spawn_at(0x6C4, x, y, 0, target);
        }
        target->state = 0;
        return;
    }
    ((struct PartBits *)&target->part->unk111)->b1 = 1;
    ((struct HighBitByte *)&hero->unkD4)->low7 = 0x48;
    hero->unkD2 = 0xF3;
    resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)target, 0, 0, (u32)(gText + 0x5F065));
    body->unk24++;
    head = target->part;
    if (head->unkF6 > 0 || (head->unk111 & 2) != 0)
    {
        s32 x = target->baseX / 0x100 + target->offsetC3;
        s32 y = target->baseY / 0x100 + target->offsetC4;
        effect_spawn_at(0x6C4, x, y, 0, target);
    }

    /* A multi-part actor moves as a whole: knock back its root part instead. */
    if (target->part->link != 0)
    {
        struct ActorPart *walk;
        target->state = 0;
        walk = target->part;
        while ((walk->info->flags1C & 0x80) == 0)
        {
            walk = walk->link;
        }
        target = (struct ActorObj *)((u8 *)walk + 8);
        walk->sub8.motionSpeed = hitObj->motionSpeed;
    }
    target->owner = hitObj;
    if ((target->mode & 6) == 2 || (target->mode & 6) == 4)
    {
        part = target->part;
        place_targets((struct Actor *)target, part->targetX / 0x100, part->targetY / 0x100, part->targetH / 0x100, -1);
        target->unk92 = target->part->targetH / 0x100 + 0x40;
        set_motion_offsets((struct Actor *)target, 0x580);
    }
    target->state = obj_stop_a;
}

/* Steps a knocked-back part as it lands home (see hero_b_link_b). When its flag 0x20 is set, it
 * clears slot 0x2E and its state, then frees its owner's part from the knockback (bit 1 of unk111):
 * the owner stops if the part is finished (unkF6 == 0), otherwise only the owner's state is reset. */
void obj_stop_a(struct ActorObj *obj)
{
    struct ActorObj *owner = obj->owner;
    step_motion((struct Actor *)obj);
    if (obj->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        obj->state = 0;
        ((struct PartBits *)&owner->part->unk111)->b1 = 0;
        if (owner->part->unkF6 == 0)
        {
            obj_stop((struct Actor *)owner);
        }
        else
        {
            owner->state = 0;
        }
    }
}

/* Steps the object's motion. When its flag 0x20 is set (it has finished), clears slot 0x2E, drops
 * its state, clears bit 1 of its owner's part, and stops the owner, or only resets the owner's
 * state when the part's flag 0xF6 is set. */
void obj_stop_b(struct ActorObj *obj)
{
    struct ActorObj *owner = obj->owner;

    step_motion((struct Actor *)obj);
    if (obj->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        obj->state = 0;
        ((struct PartBits *)&owner->part->unk111)->b1 = 0;
        if (owner->part->unkF6 == 0)
        {
            obj_stop((struct Actor *)owner);
        }
        else
        {
            owner->state = 0;
        }
    }
}
