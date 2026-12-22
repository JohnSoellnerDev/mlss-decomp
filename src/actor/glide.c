/* Attacks of the Eeker (lobs drops at the hero, or lunges at it) and the Mecha-Chomp (shoots its head out on a
 * chain). */

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "actor/actor_motion.h"
#include "actor/glide.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "actor/actor_inline.h"
#include "effect/particle_points.h"
#include "battle/partner_contact.h"
#include "struct/sprite_node.h"

void eeker_lob_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x1800, obj->target->part->homeY, obj->baseZ, 0x200);
        obj->state = eeker_lob_arrive;
        play_sound(0x81, -1);
    }
}

void eeker_lob_charge(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        play_sound(0x116, -1);
        obj->work.eeker.step = 0;
        sprite_set_action(obj, 5, 0, 0);
        child = obj_spawn(obj->part, 0x40A5, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100,
                          obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->flags.bits.noShadow = 1;
        child->flags.bits.attached = 1;
        obj->sprite->animSpeed = obj->work.eeker.animSpeed;
        obj_list_push_default(obj);
        obj->handlers[2] = eeker_hit_by_hammer;
        obj->state = eeker_lob_charge_on;
    }
}

void eeker_lob_charge_on(struct Actor *obj)
{
    struct Actor *child;

    if (obj->work.eeker.step == 1)
    {
        obj_list_push_default(obj);
        obj->handlers[2] = eeker_hit_by_hammer;
        obj->work.eeker.step++;
    }
    if (obj->sprite->flags.bits.animDone)
    {
        obj_release(obj->child);
        obj->work.eeker.step |= 0x10;
        sprite_set_action(obj, 6, 0, 0);
        child = obj_spawn(obj->part, 0x40A5, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100,
                          obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->flags.bits.noShadow = 1;
        child->flags.bits.attached = 1;
        obj->state = eeker_lob_step_back;
    }
}

void eeker_lob_step_back(struct Actor *obj)
{
    struct Actor *child;

    if (obj->work.eeker.step == 0x11)
    {
        obj_list_push_default(obj);
        obj->handlers[2] = eeker_hit_by_hammer;
        obj->work.eeker.step++;
    }
    if (obj->sprite->flags.bits.animDone)
    {
        obj_release(obj->child);
        obj_list_remove(obj);
        sprite_set_action(obj, 7, 0, 0);
        obj->sprite->animSpeed = 0x10;
        child = obj_spawn(obj->part, 0x40A5, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100,
                          obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->flags.bits.noShadow = 1;
        child->flags.bits.attached = 1;
        MOVE_TO(obj, obj->target->part->homeX + 0x3000, obj->target->part->homeY, obj->baseZ, 0x200);
        obj->state = eeker_lob_ready;
    }
}

void eeker_spawn_drop(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *walk;
    s32 offsetX;
    s32 frames;
    s32 curve;

    child = obj_spawn(obj->part, 0x40A4, obj->baseX / 0x100, obj->baseY / 0x100 + 2,
                      obj->baseZ / 0x100 + 0x20, obj->sprite->oam.bits.flipX, 1);
    /* walks to the end of the child list (the result is unused) */
    walk = obj->child;
    while (walk != NULL)
    {
        walk = walk->child;
    }
    obj_child_flags(obj, child, 1);
    child->handler68 = actor_end_attack;
    share_attack(child, obj);
    obj_list_push_default(child);
    child->handlers[2] = eeker_drop_hit_by_hammer;
    child->drawGroup = obj->drawGroup;
    child->targetX = obj->target->part->homeX;
    child->u.dx = child->baseX / 0x100;
    child->dh = child->baseZ / 0x100;
    offsetX = (child->u.dx << 8) - child->targetX;
    frames = offsetX / 0x200;
    curve = 0x3000 / ((frames / 2) * (frames / 2));
    if (curve == 1)
    {
        curve = 2;
    }
    child->work.arc.curve = -curve;
    child->work.arc.frames = frames;
    child->work.arc.dx = -offsetX;
    child->timer = 0;
    child->state = eeker_drop_fly;
}

/* work.eeker.step while it charges: which step it is, and how often it was hit in it */
#define EEKER_STEP_MASK 0xF0
#define EEKER_HITS_MASK 0x0F
#define EEKER_CHARGE 0x00
#define EEKER_CHARGE_ON 0x10

/* After a hit it takes up the step it was in again; the second hit in the same step sends it home. */
void eeker_hit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        switch (obj->work.eeker.step & EEKER_STEP_MASK)
        {
        case EEKER_CHARGE:
            if ((obj->work.eeker.step & EEKER_HITS_MASK) == 0)
            {
                sprite_set_action(obj, 5, 0, 0);
                obj->work.eeker.step++;
                obj->state = eeker_lob_charge_on;
            }
            else
            {
                sprite_set_action(obj, 0xC, 0, 0);
                obj->state = enemy_go_home_when_there;
            }
            break;
        case EEKER_CHARGE_ON:
            if ((obj->work.eeker.step & EEKER_HITS_MASK) == 0)
            {
                sprite_set_action(obj, 6, 0, 0);
                obj->work.eeker.step++;
                obj->state = eeker_lob_step_back;
            }
            else
            {
                sprite_set_action(obj, 0xC, 0, 0);
                obj->state = enemy_go_home_when_there;
            }
            break;
        default:
            sprite_set_action(obj, 0xC, 0, 0);
            obj->sprite->animSpeed = 0x10;
            obj->state = enemy_go_home_when_there;
            break;
        }
    }
}

void eeker_drop_fly(struct Actor *obj)
{
    s32 fromPeak;

    obj->posX = obj->work.arc.dx * obj->timer / obj->work.arc.frames + (obj->u.dx << 8);
    fromPeak = obj->timer - obj->work.arc.frames / 2;
    obj->posZ = (fromPeak * fromPeak) * obj->work.arc.curve + 0x3000 + (obj->dh << 8);
    obj->timer++;
    if (obj->posZ <= 0x800)
    {
        effect_spawn_at(0x113D, BASE_PX(obj), obj);
        obj_release(obj);
    }
}

void eeker_lunge_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x3000, obj->target->part->homeY, obj->baseZ, 0x180);
        obj->state = eeker_lunge_arrive;
        play_sound(0x81, -1);
    }
}

void eeker_lunge_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0xE, 0, 0);
        obj->timer = obj->work.eeker.count;
        obj->state = eeker_lunge_threaten;
        sound_stop_song(0x81);
        play_sound(0xAF, -1);
    }
}

s32 eeker_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 status = hammer_contact_check(obj, partner, kind);
    if (status != 0)
    {
        return status;
    }
    effect_spawn_at(0x113D, BASE_PX(obj), obj);
    obj_release(obj);
    return 0;
}

s32 eeker_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = enemy_hit_by_hammer(obj, partner, kind);
    if (result != 0)
    {
        return result;
    }
    if (obj->child != NULL)
    {
        obj_release(obj->child);
    }
    sprite_set_action(obj, 1, 0, 0);
    obj->timer = 8;
    obj->state = eeker_hit_wait;
    return 0;
}

void eeker_lob_ready(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj_release(obj->child);
        obj->timer = 3;
        obj->state = eeker_lob_aim;
    }
}

void eeker_lob_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = eeker_lob_charge;
        sound_stop_song(0x81);
    }
}

/* The argument says how often it threatens before it strikes (0: twice). */
s32 eeker_lunge(struct Actor *obj)
{
    if (obj->work.eeker.step == 0)
    {
        obj->work.eeker.step = 2;
    }
    obj->work.eeker.count = obj->work.eeker.step;
    obj->state = eeker_lunge_start;
    return 1;
}

/* The arguments: how many drops (0: 3) and the speed of the charging animation. */
s32 eeker_lob(struct Actor *obj)
{
    if (obj->work.eeker.step == 0)
    {
        obj->work.eeker.step = 3;
        obj->work.eeker.speed = 0x20;
    }
    obj->work.eeker.animSpeed = obj->work.eeker.speed;
    obj->work.eeker.count = obj->work.eeker.step;
    obj->state = eeker_lob_start;
    return 1;
}

void eeker_lunge_threaten(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer > 0)
        {
            play_sound(0xAF, -1);
        }
        else
        {
            sprite_set_action(obj, 0xA, 0, 0);
            obj->timer = obj->work.eeker.count - 1;
            obj->state = eeker_lunge_threaten_on;
            play_sound(0xD5, -1);
        }
    }
}

void eeker_lunge_start(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = eeker_lunge_approach;
    }
}

void eeker_lob_aim(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            sprite_set_action(obj, 8, 0, 0);
            obj->timer = obj->work.eeker.count;
            obj->state = eeker_lob_throw;
        }
    }
}

void eeker_lob_start(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->sprite->animSpeed = 0x10;
    obj->state = eeker_lob_approach;
}

void eeker_lunge_threaten_on(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer > 0)
        {
            play_sound(0xD5, -1);
        }
        else
        {
            sprite_set_action(obj, 0xB, 0, 0);
            obj_list_push_default(obj);
            obj->state = eeker_lunge_strike;
        }
    }
}

void eeker_lob_throw(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 9, 0, 0);
        effect_spawn_at(0x112B, BASE_PX(obj), obj);
        eeker_spawn_drop(obj);
        play_sound(0x9C, -1);
        obj->state = eeker_lob_next;
    }
}

void eeker_lunge_strike(struct Actor *obj)
{
    MOVE_TO(obj, obj->target->part->homeX + 0x800, obj->target->part->homeY, obj->baseZ, 0x200);
    obj->state = eeker_lunge_hit;
}

void eeker_lob_next(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer > 0)
        {
            sprite_set_action(obj, 0x10, 0, 0);
            obj->work.eeker.step = 4;
            obj->state = eeker_lob_wait_next;
        }
        else
        {
            sprite_set_action(obj, 0x11, 0, 0);
            obj->state = eeker_lob_done;
        }
    }
}

void eeker_lunge_hit(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x14;
        obj->state = eeker_lunge_end;
    }
}

void eeker_lob_done(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = eeker_lob_wait_drops;
    }
}

void eeker_lob_wait_next(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->work.eeker.step <= 0)
        {
            sprite_set_action(obj, 8, 0, 0);
            obj->state = eeker_lob_throw;
        }
    }
}

void eeker_lunge_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj_list_remove(obj);
        sprite_set_action(obj, 0xF, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void eeker_lob_wait_drops(struct Actor *obj)
{
    u8 childCount = 0;
    struct Actor *child;
    for (child = obj->child; child != NULL; child = child->child)
    {
        childCount++;
    }
    if (childCount == 0)
    {
        sprite_set_action(obj, 0xC, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void mecha_chomp_launch_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.aim.hero == 0)
        {
            sprite_set_action(obj, 3, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 4, 0, 0);
        }
        MOVE_TO(obj, obj->target->part->homeX + 0x4000, 0x6800, obj->baseZ, 0x14C);
        obj->state = mecha_chomp_launch_arrive;
        if (obj->work.aim.variant == 0)
        {
            play_sound(0x129, -1);
        }
        else
        {
            play_sound(0x12A, -1);
        }
    }
}

/* The head, and behind it a chain of 6 links that hangs between it and the body. */
void mecha_chomp_launch_shoot(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *tail;
    struct DrawNode *node;
    struct SpriteNode *chainLink;
    struct SpriteNode *nextLink;
    s32 i;

    if (!obj->sprite->flags.bits.animDone)
        return;
    if (obj->work.aim.hero == 0)
        sprite_set_action(obj, 7, 0, 0);
    else
        sprite_set_action(obj, 0xB, 0, 0);
    if (obj->work.aim.hero == 0)
        child = obj_spawn(obj->part, 0x4092, obj->baseX / 0x100 - 0xF, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 0x13, obj->sprite->oam.bits.flipX, 1);
    else
        child = obj_spawn(obj->part, 0x4093, obj->baseX / 0x100 - 0xF, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 0x13, obj->sprite->oam.bits.flipX, 1);
    if (obj->work.aim.variant == 1)
        obj->child->child = child;
    else
        obj->child = child;
    obj_child_flags(obj, child, 1);
    child->handler68 = actor_end_attack;
    share_attack(child, obj);
    obj_list_push_default(child);
    child->handlers[1] = chomp_head_hit_by_jump;
    child->drawGroup = obj->drawGroup;
    child->state = chomp_head_fly;

    tail = obj_spawn(obj->part, 0x4094, obj->baseX / 0x100 - 9, obj->baseY / 0x100 + 2,
                     obj->baseZ / 0x100 + 0x10, obj->sprite->oam.bits.flipX, 1);
    child->child = tail;
    obj_child_flags(obj, tail, 0);
    tail->handler68 = actor_end_attack;
    tail->attack = obj->attack;
    tail->target = child;
    tail->drawGroup = obj->drawGroup;
    tail->state = chomp_chain_follow;
    chainLink = ACTOR_NODE(tail);
    node = sprite_node_take();
    tail->node = node;
    node->sprite = tail->sprite;
    node->chain = chainLink;
    for (i = 0; i < 5; i++)
    {
        nextLink = sprite_node_alloc(tail->posX, tail->posY, tail->posZ);
        chainLink->next = nextLink;
        chainLink = nextLink;
    }
    chainLink->next = NULL;
    ARC_FROM_BASE(tail);
    tail->targetX = child->baseX;
    tail->targetY = child->baseY;
    tail->targetZ = child->baseZ;
    obj->state = mecha_chomp_launch_wait;
    if (obj->work.aim.variant == 0)
        play_sound(0x12B, -1);
    else
        play_sound(0x12B, -1);
}

void chomp_head_fly(struct Actor *obj)
{
    ARC_FROM_BASE(obj);
    MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY + 2, obj->target->part->homeZ + 0x1000,
            0x600);
    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    obj->state = chomp_head_arrive;
}

void chomp_head_wait(struct Actor *obj)
{
    struct Actor *partObj;

    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    if (--obj->timer <= 0)
    {
        partObj = &obj->part->body;
        partObj->handler68 = actor_end_attack;
        partObj->attack = obj->attack;
        obj->attack = NULL;
        if (partObj->part->hp == 0)
        {
            enemy_defeat(partObj);
            obj_release(obj->child);
            obj_release(obj);
        }
        else
        {
            MOVE_TO(obj, obj->u.dx << 8, obj->dy << 8, obj->dh << 8, 0x600);
            obj->state = chomp_head_return;
        }
    }
}

/* Spreads the links evenly between the body and the head. */
void chomp_chain_follow(struct Actor *obj)
{
    s32 endX = obj->targetX + 0x1000;
    s32 endY = obj->targetY;
    s32 endZ = obj->targetZ;
    s32 screenX = endX / 0x100;
    s32 screenY = endY / 0x100;
    s32 screenZ = endZ / 0x100;
    s32 startX;
    s32 startY;
    s32 startZ;
    s32 spanX;
    s32 spanY;
    s32 spanZ;
    struct SpriteNode *node;
    s32 i;

    offset_three_words_camera(&screenX, &screenY, &screenZ, 0);
    startX = obj->u.dx << 8;
    startY = obj->dy << 8;
    startZ = obj->dh << 8;
    spanX = endX - startX;
    spanY = endY - startY;
    spanZ = endZ - startZ;
    for (node = ACTOR_NODE(obj), i = 1; node != NULL; node = node->next, i++)
    {
        s32 x = spanX * i / 6 + startX;
        s32 y = spanY * i / 6 + startY;
        s32 z = spanZ * i / 6 + startZ;

        node->x = x;
        node->y = y;
        node->z = z;
    }
}

s32 chomp_head_hit_by_jump(struct Actor *obj, struct Actor *owner, s32 kind)
{
    s32 result = jump_contact_check(obj, owner, kind);
    if (result != 0)
    {
        return result;
    }
    resolve_contact_action(owner, obj, obj->posX / 0x100, obj->posZ / 0x100,
                           HIT_BY(owner) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, 1, 0, 0);
    obj->timer = 8;
    obj->state = chomp_head_wait;
    return 0;
}

void chomp_chain_set_end(struct Actor *obj, s32 x, s32 y, s32 h)
{
    obj->targetX = x;
    obj->targetY = y;
    obj->targetZ = h;
}

void chomp_head_return(struct Actor *obj)
{
    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    if (obj->motionLeft == 0)
    {
        obj_release(obj->child);
        obj_release(obj);
    }
}

void chomp_head_arrive(struct Actor *obj)
{
    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        obj->state = chomp_head_wait;
    }
}

void mecha_chomp_launch_wait(struct Actor *obj)
{
    struct Actor *target;

    if (obj->work.aim.variant == 1)
    {
        target = obj->child->child;
    }
    else
    {
        target = obj->child;
    }
    if (target == NULL)
    {
        play_sound(0x114, -1);
        if (obj->work.aim.hero == 0)
        {
            sprite_set_action(obj, 8, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xC, 0, 0);
        }
        obj->state = mecha_chomp_launch_go_home;
    }
}

void mecha_chomp_launch_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.aim.variant == 0)
        {
            sound_stop_song(0x129);
        }
        else
        {
            sound_stop_song(0x12A);
        }
        if (obj->work.aim.hero == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 9, 0, 0);
        }
        obj->state = mecha_chomp_launch_open;
        if (obj->work.aim.variant == 0)
        {
            play_sound(0x123, -1);
        }
        else
        {
            play_sound(0x124, -1);
        }
    }
}

/* Points at the other hero than the one it attacks. */
s32 mecha_chomp_launch_feint(struct Actor *obj)
{
    obj->work.aim.variant = 1;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = mecha_chomp_launch_start;
    return 1;
}

s32 mecha_chomp_launch(struct Actor *obj)
{
    obj->work.aim.variant = 0;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = mecha_chomp_launch_start;
    return 1;
}

void mecha_chomp_init(struct Actor *obj)
{
    obj->handler54 = mecha_chomp_add_part;
}

void mecha_chomp_launch_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        MOVE_TO(obj, obj->u.dx << 8, obj->dy << 8, obj->baseZ, 0x14C);
        obj->state = mecha_chomp_launch_end;
    }
}

void mecha_chomp_launch_open(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.aim.hero == 0)
        {
            sprite_set_action(obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xA, 0, 0);
        }
        obj->state = mecha_chomp_launch_shoot;
    }
}

void mecha_chomp_launch_start(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->u.dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        if (obj->work.aim.variant != 0)
        {
            obj->work.aim.hero = (obj->work.aim.hero + 1) & 1;
        }
        obj->state = mecha_chomp_launch_approach;
    }
}

void mecha_chomp_add_part(struct Actor *obj)
{
    struct Actor *child = obj_spawn_linked(obj, 0x4095, NULL);
    child->flags.bits.noShadow = 1;
    child->flags.bits.attached = 1;
    child->drawDepth = obj->drawDepth - 2;
    sprite_set_action(obj, 0, 0, 0);
    obj->state = NULL;
}

void mecha_chomp_launch_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}
