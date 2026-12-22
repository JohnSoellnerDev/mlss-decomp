/* What all battle actors share: starting an enemy's attack, going home after it, being defeated, moves along a
 * path (path_*), and the contact handlers of attacks the heroes can hit back.
 * Then the attacks of the Goomba, Fighter Fly, Bill Blaster, Beanie, Dry Bones and Rex. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/task.h"
#include "struct/world.h"
#include "struct/actor_touch_flags.h"
#include "struct/slot_entry.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_setup.h"
#include "hero/partner_chase.h"
#include "menu/result_screen.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "actor/actor_inline.h"

#define POSE_FREE 0x20 /* Sprite.flags: it has been released */

/* Swings back to its home position (x and height) on a damped spring. */
void actor_spring_home(struct Actor *obj)
{
    struct ActorPart *rec = obj->part;
    s32 distX = rec->homeX - obj->baseX;
    s32 pullX;
    s32 pullH;

    pullX = distX / 0x20;
    pullH = (rec->homeZ - obj->baseZ) / 0x20;
    obj->u.dx += pullX;
    obj->dh += pullH;
    obj->u.dx = (obj->u.dx * 0xF2) / 0x100;
    obj->dh = (obj->dh * 0xF2) / 0x100;
    obj->posX += obj->u.dx;
    obj->posZ += obj->dh;
    if (obj->u.dx * obj->u.dx + pullX * pullX <= 0x40 && obj->dh * obj->dh + pullH * pullH <= 0x40)
    {
        obj->posX = obj->part->homeX;
        obj->posZ = obj->part->homeZ;
        obj->state = NULL;
    }
}

/* Starts attack `index` of the enemy's template on `target`. Everything attached to the enemy and the
 * other parts of its ring do the attack's damage, too. */
void enemy_start_attack(struct Actor *obj, struct Actor *target, u32 index)
{
    struct EnemyAttack *attack;
    struct ActorPart *rec;
    s32 unset;

    if (obj->mode.bits.side != SIDE_ENEMY)
        return;
    gWorld->turnFlags.bits.canDodge = 1;
    obj->target = target;
    obj->touchFlags.bits.hitMario = 0;
    obj->touchFlags.bits.hitLuigi = 0;
    attack = &obj->part->template->attacks[index];
    unset = (attack->attack.flags8 & 0x60) ^ 0x60;
    obj->touchFlags.bits.hitOnce = (unset >> 5) & 1;
    obj->touchFlags.bits.skipHurt = (unset >> 6) & 1;
    obj->attack = &attack->attack;
    rec = obj->part;
    if (rec != NULL && (&rec->body == obj || obj->flags.bits.attached))
    {
        struct Actor *part = rec->body.child;
        struct ActorPart *cur;

        for (; part != NULL; part = part->child)
        {
            if (part->flags.bits.attached)
                part->attack = &attack->attack;
        }
        cur = rec->link;
        if (cur != NULL && cur != rec)
        {
            do
            {
                cur->body.attack = &attack->attack;
                part = cur->body.child;
                for (; part != NULL; part = part->child)
                {
                    if (part->flags.bits.attached)
                        part->attack = &attack->attack;
                }
                cur = cur->link;
            } while (cur != rec);
        }
    }
    obj->part->attackFlags.bits.attack = index;
    obj->handler68 = actor_end_attack;
    obj->handler54 = enemy_go_home;
    obj->work.args.delay = attack->delay;
    obj->work.args.speed = attack->speed;
    obj->work.args.x = attack->x;
    if (obj->statusArg.bits.keep != 0)
    {
        obj->statusArg.bits.keep = 0;
    }
    else
    {
        obj->hitStatus = 0;
        obj->statusArg.bits.value = 0;
        obj->statusExtra = 0;
    }
    copy_obj_mode_to_world(obj);
    run_sequence_of_obj(obj);
    obj->state = enemy_wait_attack;
}

/* The same for this object only: the rest of the enemy stays as it is. */
void enemy_start_attack_alone(struct Actor *obj, struct Actor *target, s32 index)
{
    struct EnemyAttack *attack;
    s32 unset;

    if (obj->mode.bits.side != SIDE_ENEMY)
        return;
    gWorld->turnFlags.bits.canDodge = 1;
    obj->target = target;
    obj->touchFlags.bits.hitMario = 0;
    obj->touchFlags.bits.hitLuigi = 0;
    attack = &obj->part->template->attacks[index];
    unset = (attack->attack.flags8 & 0x60) ^ 0x60;
    obj->touchFlags.bits.hitOnce = (unset >> 5) & 1;
    obj->touchFlags.bits.skipHurt = (unset >> 6) & 1;
    obj->attack = &attack->attack;
    obj->part->attackFlags.bits.attack = index;
    obj->handler68 = actor_end_attack;
    obj->handler54 = enemy_go_home;
    obj->work.args.delay = attack->delay;
    obj->work.args.speed = attack->speed;
    obj->work.args.x = attack->x;
    if (obj->statusArg.bits.keep != 0)
    {
        obj->statusArg.bits.keep = 0;
    }
    else
    {
        obj->hitStatus = 0;
        obj->statusArg.bits.value = 0;
        obj->statusExtra = 0;
    }
    run_sequence_of_obj(obj);
    obj->state = enemy_wait_attack;
}

/* Sets the step (stepX/Y/Z) to the direction (dx, dy, dh) scaled to length 0x200. */
static inline void set_step_toward(s16 *stepX, s16 *stepY, s16 *stepZ, s32 dx, s32 dy, s32 dh)
{
    s32 speed = 0x200;
    s32 len;

    dx /= 4;
    dy /= 4;
    dh /= 4;
    if (dx == 0 && dy == 0 && dh == 0)
    {
        *stepX = 0;
        *stepY = 0;
        *stepZ = 0;
    }
    else
    {
        len = SQRT(dx * dx + dy * dy + dh * dh);
        *stepX = DIV(speed * dx, len);
        *stepY = DIV(speed * dy, len);
        *stepZ = DIV(speed * dh, len);
    }
}

/* Turns towards its home position and walks there; when it is there already, goes back to the state it had
 * before. */
void actor_walk_home(struct Actor *obj)
{
    struct ActorPart *rec = obj->part;
    s32 none = -1;

    set_step_toward(&obj->u.dx, &obj->dy, &obj->dh, rec->homeX - obj->baseX, rec->homeY - obj->baseY,
                    rec->homeZ - obj->baseZ);
    if (obj->u.dx == 0 && *(s32 *)&obj->dy == 0)
    {
        sprite_set_action(obj, none, none, 0);
        obj->sprite->oam.bits.flipX = 0;
        obj->handlers[0] = NULL;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
    else
    {
        if (obj->part->id == PART_ID_MARIO && SPRITE_ID(obj->sprite) != SPRITE_MARIO_REST)
            sprite_set_action(obj, HERO_STAND, SPRITE_MARIO_REST, 0);
        if (obj->part->id == PART_ID_LUIGI && SPRITE_ID(obj->sprite) != SPRITE_LUIGI_REST)
            sprite_set_action(obj, HERO_STAND, SPRITE_LUIGI_REST, 0);
        if (obj->u.dx < 0)
            obj->sprite->oam.bits.flipX = 1;
        obj->state = actor_walk_home_step;
    }
}

/* One step home. It is there once a step no longer brings it closer (the distances are in 1/16 units, their
 * squares would overflow). */
void actor_walk_home_step(struct Actor *obj)
{
    struct ActorPart *rec;
    s32 nextX;
    s32 nextY;
    s32 nextH;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    s32 nextDx;
    s32 nextDy;
    s32 nextDh;
    s32 baseDx;
    s32 baseDy;
    s32 baseDh;
    s32 nextDist2;
    s32 baseDist2;

    nextX = obj->baseX + obj->u.dx;
    obj->posX = nextX;
    nextY = obj->baseY + obj->dy;
    obj->posY = nextY;
    nextH = obj->baseZ + obj->dh;
    obj->posZ = nextH;
    rec = obj->part;
    targetX = rec->homeX;
    nextDx = (nextX - targetX) / 16;
    targetY = rec->homeY;
    nextDy = (nextY - targetY) / 16;
    targetH = rec->homeZ;
    nextDh = (nextH - targetH) / 16;
    baseDx = (obj->baseX - targetX) / 16;
    baseDy = (obj->baseY - targetY) / 16;
    baseDh = (obj->baseZ - targetH) / 16;
    nextDist2 = nextDx * nextDx + nextDy * nextDy + nextDh * nextDh;
    baseDist2 = baseDx * baseDx + baseDy * baseDy + baseDh * baseDh;
    if (nextDist2 >= baseDist2)
    {
        obj->posX = targetX;
        obj->posY = rec->homeY;
        obj->posZ = rec->homeZ;
        sprite_set_action(obj, -1, -1, 0);
        obj->sprite->oam.bits.flipX = 0;
        obj->handlers[0] = NULL;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Takes an enemy out of the battle. Does nothing for heroes, for what is out already and while the part stays
 * up in spite of its last hit. Returns 1 when it is out. */
s32 enemy_defeat(struct Actor *obj)
{
    struct ActorPart *part;

    if (obj->mode.bits.side == SIDE_OUT)
        return 0;
    if (obj->mode.bits.side == SIDE_HERO)
        return 0;
    part = obj->part;
    if (part == NULL)
        return 0;
    if (part->battleFlags.bits.staysUp)
        return 0;
    obj->state = enemy_defeated_wait;
    obj->motionLeft = 0;
    task_create_list_4c(enemy_defeat_land, part);
    part->battleFlags.bits.goingDown = 1;
    release_object(obj->part);
    return 1;
}

/* Starts a hero's way back after a bros attack. The partner goes home as well: on foot when it is on the
 * ground, else it drops off the hero when both are to return. */
void hero_start_return(struct Actor *obj)
{
    struct ActorPart *luigi;
    struct ActorPart *mario;

    if (obj->part->id == PART_ID_MARIO)
    {
        mario = obj->part;
        if (gWorld->fig[1] != NULL)
            luigi = OTHER_HERO_SLOT(obj->part);
        else
            luigi = NULL;
    }
    else
    {
        luigi = obj->part;
        if (gWorld->fig[1] != NULL)
            mario = OTHER_HERO_SLOT(obj->part);
        else
            mario = NULL;
    }
    if (obj->part == mario)
    {
        if (luigi->body.mode.bits.side == SIDE_HERO)
        {
            if (luigi->body.baseZ <= 0)
                actor_walk_home(&luigi->body);
            else if (gWorld->brosFlags.bits.bothReturn)
                luigi->body.state = hero_drop_back;
        }
    }
    else if (mario->body.mode.bits.side == SIDE_HERO)
    {
        if (mario->body.baseZ <= 0)
            actor_walk_home(&mario->body);
        else if (gWorld->brosFlags.bits.bothReturn)
            mario->body.state = hero_drop_back;
    }
    gWorld->brosFlags.bits.bothReturn = 0;
    obj->state = hero_hop_home;
}

/* Spawns an invisible object that does the attack's damage where obj's current action has its weapon. The row
 * of gLightShapePoints gives its box and its offset from obj for every picture of the action. */
struct Actor *actor_spawn_hitbox(struct Actor *obj, u32 row)
{
    s32 i;
    struct Actor *follower;
    void (*follow)(struct Actor *);
    const u16 *header;

    follower = obj_spawn(obj->part, 0, BASE_PX(obj), 0, 1);
    header = &gLightShapePoints[row];
    follower->mode.bits.noContact = 1;
    follower->boxMinX = header[0];
    follower->boxMaxX = header[1];
    follower->boxMinZ = header[2];
    follower->boxMaxZ = header[3];
    follower->boxMinY = header[4];
    follower->boxMaxY = header[5];
    follower->target = obj->target;
    follower->targetX = obj->posX;
    follower->targetY = obj->posY;
    follower->targetZ = obj->posZ;
    follower->motionSpeed = obj->sprite->anim; /* the action it belongs to */
    follower->child = obj;
    follower->motionStart = row;
    follower->sprite->oam.bits.flipX = obj->sprite->oam.bits.flipX;
    follower->flags.bits.noShadow = 1;
    follower->attack = obj->attack;
    follow = hitbox_follow;
    follower->state = follow;
    obj_list_push_default(follower);
    follow(follower);
    follower->baseX = follower->posX;
    follower->baseY = follower->posY;
    follower->baseZ = follower->posZ;
    for (i = 0; i < 4; i++)
        obj->handlers[i] = follower->handlers[i];
    return follower;
}

/* Stays with the picture its actor shows; gone once the actor plays another action or no other attack object is
 * left. */
void hitbox_follow(struct Actor *obj)
{
    struct Sprite *pose;
    struct Actor *cur;
    const s16 *offset;
    s32 anchorX;
    s32 x;
    const u8 *row;

    pose = obj->child->sprite;
    if (pose == NULL || pose->anim != obj->motionSpeed || (pose->flags.byte & POSE_FREE) != 0)
    {
        obj_release(obj);
        return;
    }
    cur = gWorld->layers;
    for (;;)
    {
        if (cur == NULL)
        {
            obj_release(obj);
            return;
        }
        if (cur != obj && cur->state != NULL)
            break;
        cur = cur->next;
    }
    /* the row starts with a 6-halfword header, then (x, y, z) per frame */
    row = (const u8 *)gLightShapePoints + (obj->motionStart << 1);
    offset = (const s16 *)(row + (pose->frame * 6 + 12));
    anchorX = obj->targetX;
    if (pose->oam.bits.flipX)
        x = anchorX - (offset[0] << 8);
    else
        x = anchorX + (offset[0] << 8);
    obj->posX = x;
    obj->posY = obj->targetY + (offset[1] << 8);
    obj->posZ = obj->targetZ + (offset[2] << 8);
}

/* A hero goes home in three hops. */
void hero_hop_home(struct Actor *obj)
{
    s32 action = gActionCodes[0][1][2];
    s32 x;
    s32 y;

    if (obj->part->id == PART_ID_LUIGI)
        action += 1;
    sprite_set_action(obj, 0, action, 0);
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    obj->work.vars[3] = 3;
    x = DIV((obj->part->homeX + obj->baseX * 2) / 0x100, 3);
    y = DIV((obj->part->homeY + obj->baseY * 2) / 0x100, 3);
    path_set_end(obj, x, y, 0, 0x100);
    path_set_jump(obj, 0x700, (obj->baseZ / 0x100) + 0x18);
    obj->work.vars[3]--;
    obj->state = hero_hop_home_step;
}

/* Each hop covers an equal part of the way that is left. */
void hero_hop_home_step(struct Actor *obj)
{
    s32 jumpsLeft;
    s32 x;
    s32 y;

    if (path_step(obj) == 0)
    {
        jumpsLeft = obj->work.vars[3];
        if (jumpsLeft != 0)
        {
            x = DIV((obj->part->homeX + obj->baseX * (jumpsLeft - 1)) / 0x100, jumpsLeft);
            y = DIV((obj->part->homeY + obj->baseY * (jumpsLeft - 1)) / 0x100, jumpsLeft);
            path_set_end(obj, x, y, 0, 0x100);
            path_set_jump(obj, 0x700, (obj->baseZ / 0x100) + 0x14);
            obj->work.vars[3]--;
        }
        else
        {
            obj->work.vars[3] = 0x14;
            obj->state = hero_hop_home_wait;
        }
    }
}

/* Gets up and walks home. */
void hero_drop_back_walk(struct Actor *obj)
{
    struct ActorPart *hero;

    if (obj->sprite->flags.bits.animDone)
    {
        hero = obj->part;
        path_set_end(obj, HOME_PX(hero), 0x100);
        path_set_speed(obj, 0x400);
        sprite_set_action(obj, 0, (hero->id == PART_ID_MARIO) ? 0x2002 : 0x204F, 0);
        obj->sprite->oam.bits.flipX = 1;
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        obj->state = NULL;
        hero_finish_walk(obj);
    }
}

/* inlined copy of jump_contact_check (defined further down) */
static inline s32 query_contact_inline(struct Actor *obj, struct Actor *other, s32 kind)
{
    if (kind != 3)
        return 1;
    if ((obj->mode.byte & MODE_SIDE) == 4 && obj->attack != NULL && (obj->attack->flags9 & 0x80) == 0)
        return 1;
    play_sound(0x2A, -1);
    if (other->part->id == PART_ID_MARIO)
    {
        gWorld->attackKinds = 1;
    }
    if (other->part->id == PART_ID_LUIGI)
    {
        gWorld->attackKinds = 4;
    }
    return 0;
}

/* Contact handler of an attack that can be jumped on: the enemy takes the counter hit and breaks off its
 * attack. */
s32 enemy_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct ActorPart *rec;
    struct Actor *part;
    s32 result;
    u8 isPart;

    result = query_contact_inline(obj, partner, kind);
    if (result != 0)
        return result;
    result = resolve_contact_action(partner, obj, 0, 0,
                                    partner->part->id == PART_ID_MARIO ? HIT_MARIO | HIT_COUNTER_JUMP
                                                                       : HIT_LUIGI | HIT_COUNTER_JUMP);
    if (result > 0)
        return result;
    rec = obj->part;
    if (rec == NULL)
        return 0;
    isPart = 0;
    if (obj != &rec->body)
    {
        for (part = rec->body.child; part != NULL; part = part->child)
        {
            if (obj == part)
            {
                isPart = 1;
                break;
            }
        }
        if (!isPart)
            return 0;
    }
    obj->motionLeft = 0;
    if (gWorld->dodge == DODGE_JUMP)
    {
        obj->state = enemy_go_home_when_standing;
        return 0;
    }
    obj->target = partner;
    actor_init_linked(obj);
    return -1;
}

/* Whether a hero's hammer (partner, its angle is in work.vars[1]) hits obj: only in the half circle in front of
 * it. 0: yes, 1: not a hammer, -1: missed. */
s32 hammer_contact_check(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 partnerX;
    s32 partnerH;
    s32 objX;
    s32 objH;
    s32 angle;
    s32 facing;

    if (partner != partner->part->body.child)
        return 1;
    partnerX = partner->posX / 0x100;
    partnerH = (-partner->posZ) / 0x100;
    objX = obj->posX / 0x100;
    objH = (-obj->posZ) / 0x100;
    angle = arc_tan2(objX - partnerX, objH - partnerH);
    /* degrees (8.8) to a 16-bit binary angle */
    facing = DIV((-partner->work.vars[1]) << 8, 360) & 0xFFFF;
    if (partner->part->body.sprite->oam.bits.flipX)
        angle = (angle + 0x8000) & 0xFFFF;
    if (angle < facing)
        angle += 0xFFFF;
    if (angle - facing > 0x8000)
        return -1;
    play_sound(0x7D, -1);
    if (partner->part->id == PART_ID_MARIO)
    {
        gWorld->attackKinds = 1;
    }
    if (partner->part->id == PART_ID_LUIGI)
    {
        gWorld->attackKinds = 4;
    }
    return 0;
}

/* The sprite drawn in front of all others of an enemy that consists of several. */
struct Sprite *enemy_front_sprite(struct Actor *obj)
{
    struct Sprite *lowest = obj->sprite;
    struct Actor *child;
    struct ActorPart *head;
    struct ActorPart *rec;

    for (child = obj->child; child != NULL; child = child->child)
    {
        if (child->flags.bits.attached && child->sprite->depth < lowest->depth)
            lowest = child->sprite;
    }
    head = obj->part;
    rec = head->link;
    if (rec != NULL)
    {
        while (rec != head)
        {
            if (rec->body.sprite->depth < lowest->depth)
                lowest = rec->body.sprite;
            child = rec->body.child;
            for (; child != NULL; child = child->child)
            {
                if (child->flags.bits.attached && child->sprite->depth < lowest->depth)
                    lowest = child->sprite;
            }
            rec = rec->link;
        }
    }
    return lowest;
}

/* Keeps the heroes in front of the sprite task->obj, the lower one on the screen before the other, until both
 * have finished what they do. */
void heroes_in_front_step(struct TaskNode *task)
{
    struct Sprite *sprite;
    struct Actor *mario;
    struct Actor *luigi;
    struct ActorPart *marioPart;
    struct ActorPart *luigiPart;
    s32 marioDepth;
    s32 luigiDepth;

    sprite = task->obj;
    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    if (mario->mode.bits.side == SIDE_HERO)
        mario->sprite->depth = sprite->depth - 2;
    if (luigi->mode.bits.side == SIDE_HERO)
        luigi->sprite->depth = sprite->depth - 2;
    if (mario->mode.bits.side == SIDE_HERO)
    {
        if (luigi->mode.bits.side == SIDE_HERO)
        {
            marioDepth = marioPart->body.drawGroup + (s8)marioPart->body.drawDepth;
            luigiDepth = luigiPart->body.drawGroup + (s8)luigiPart->body.drawDepth;
            if (marioDepth < luigiDepth)
                luigi->sprite->depth++;
            else if (luigiDepth < marioDepth)
                mario->sprite->depth++;
            else if (mario->posY < luigi->posY)
                mario->sprite->depth++;
            else
                luigi->sprite->depth++;
        }
        if (mario->mode.bits.side == SIDE_HERO && mario->state != NULL)
            return;
    }
    if (luigi->mode.bits.side == SIDE_HERO && luigi->state != NULL)
        return;
    mario->drawGroup = 0;
    mario->drawDepth = 0;
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    mario->flags.bits.ownDepth = 0;
    luigi->flags.bits.ownDepth = 0;
    task->fn = NULL;
}

/* Gives the heroes their normal depth back once both have finished what they do. */
void heroes_in_front_end(struct TaskNode *task)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (marioPart->body.mode.bits.side == SIDE_HERO && mario->state != NULL)
        return;
    if (luigiPart->body.mode.bits.side == SIDE_HERO && luigi->state != NULL)
        return;
    marioPart->body.drawGroup = 0;
    marioPart->body.drawDepth = 0;
    luigiPart->body.drawGroup = 0;
    luigiPart->body.drawDepth = 0;
    marioPart->body.flags.bits.ownDepth = 0;
    luigiPart->body.flags.bits.ownDepth = 0;
    task->fn = NULL;
}

/* Draws the heroes in front of an enemy they touch. Only an enemy of several sprites needs the task that
 * watches its frontmost one. */
void heroes_draw_in_front(struct Actor *obj)
{
    struct ActorPart *part;
    struct Actor *child;
    s32 single; /* bit 0: no other parts, bit 1: no attached objects */

    if (obj == NULL)
        return;
    single = 0;
    part = obj->part;
    if (part->link == NULL)
        single = 1;
    else if (part->link == part)
        single = 1;
    for (child = obj->child;; child = child->child)
    {
        if (child == NULL)
        {
            single |= 2;
            break;
        }
        if (child->flags.bits.attached)
            break;
    }
    if (single == 3)
        task_create_list_4c(heroes_in_front_end, obj);
    else
        task_create_list_4c(heroes_in_front_start, enemy_front_sprite(obj));
}

/* Routine of an attack that does nothing. */
s32 attack_routine_none(struct Actor *obj)
{
    obj->state = NULL;
    return 1;
}

/* Contact handler of an attack that can be hit back with the hammer. */
s32 enemy_hit_by_hammer(struct Actor *a, struct Actor *partner, s32 kind)
{
    struct ActorPart *rec;
    struct Actor *cur;
    s32 result;
    u8 found;

    result = hammer_contact_check(a, partner, kind);
    if (result != 0)
        return result;
    result = resolve_contact_action(partner, a, 0, 0,
                                    partner->part->id == PART_ID_MARIO ? HIT_MARIO | HIT_COUNTER_HAMMER
                                                                       : HIT_LUIGI | HIT_COUNTER_HAMMER);
    if (result > 0)
        return result;
    rec = a->part;
    if (rec != NULL)
    {
        found = 0;
        if (a != &rec->body)
        {
            for (cur = rec->body.child; cur != NULL; cur = cur->child)
            {
                if (a == cur)
                {
                    found = 1;
                    break;
                }
            }
            if (!found)
                return 0;
        }
        a->motionLeft = 0;
        a->state = enemy_go_home_when_standing;
    }
    return 0;
}

/* Whether a hero comes down on obj (kind 3) while obj's attack can be jumped on. 0: yes, 1: no. */
u32 jump_contact_check(struct Actor *obj, struct Actor *other, u32 kind)
{
    if (kind != 3)
        return 1;
    if (obj->mode.bits.side == SIDE_ENEMY && obj->attack != NULL && (obj->attack->flags9 & 0x80) == 0)
        return 1;
    play_sound(0x2A, -1);
    if (other->part->id == PART_ID_MARIO)
    {
        gWorld->attackKinds = 1;
    }
    if (other->part->id == PART_ID_LUIGI)
    {
        gWorld->attackKinds = 4;
    }
    return 0;
}

/* The hero on top of the other falls off backwards and lands on the ground. */
void hero_drop_back(struct Actor *obj)
{
    path_set_end(obj, (obj->baseX / 0x100) - 0x40, obj->baseY / 0x100, 0, 0x100);
    path_set_jump(obj, 0x700, (obj->baseZ / 0x100) + 0x18);
    sprite_set_action(obj, 0, gActionCodes[0][0][0] + ~obj->part->id, 0);
    obj->sprite->flags.bits.hold = 1;
    obj->state = hero_drop_back_land;
}

/* Stands up after the hops; a hero without HP is taken out of the battle instead. */
void hero_hop_home_wait(struct Actor *obj)
{
    void (*nextState)(struct Actor *);

    if (obj->part->hp == 0)
    {
        obj->part->battleFlags.bits.goingDown = 1;
        task_create_list_4c(task_release_obj, obj);
        obj->work.vars[3] = 0;
        nextState = hero_defeated_wait;
    }
    else
    {
        if (obj->work.vars[3] > 0)
        {
            obj->work.vars[3]--;
            return;
        }
        sprite_set_action(obj, 0, -1, 0);
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        nextState = NULL;
    }
    obj->state = nextState;
}

/* Jumps up and lands on the same spot. */
void hero_jump_in_place(struct Actor *obj, u32 heightStep, u32 offsets)
{
    path_set_end(obj, obj->baseX / 0x100, obj->baseY / 0x100, 0, 0x100);
    path_set_jump(obj, offsets, heightStep);
    obj->state = NULL;
    hero_jump(obj);
}

/* Starts the bros attack: from the ground, or with the partner already carried. */
void bros_start_setup(void)
{
    if (gWorld->brosFlags.bits.carrying)
        pair_begin_setup_b(&gWorld->active->body);
    else
        pair_begin_setup(&gWorld->active->body);
}

/* Takes a part out of the battle for good; the copy of its template is free again. */
void part_remove(struct ActorPart *obj)
{
    if (obj != NULL)
    {
        release_object(obj);
        task_list_remove(obj);
        if (obj->slot <= 5)
            obj->template = NULL;
    }
}

/* Plays an action for obj->timer frames and then goes on to savedState. With a duration the action is stretched
 * to it and played once, else it is repeated. */
void actor_play_timed(struct Actor *obj, s32 action, s32 duration)
{
    struct Sprite *pose;

    sprite_set_action(obj, action, 0, 0);
    pose = obj->sprite;
    if (duration != 0)
    {
        duration = DIV(duration << 4, obj->timer);
        if (duration <= 0)
            duration = 1;
        if (duration > 0x7E)
            duration = 0x7F;
        pose->animSpeed = duration;
        pose->flags.bits.mode = ANIM_HOLD_LAST;
    }
    else
    {
        pose->flags.bits.mode = ANIM_LOOP;
    }
    obj->state = actor_play_timed_wait;
}

/* Task of a defeated enemy, first frame. */
void enemy_defeat_land(struct TaskNode *task)
{
    ((struct ActorPart *)task->obj)->body.dh = 0;
    task->fn = enemy_defeat_effect;
}

void enemy_defeated_wait(struct Actor *obj)
{
}

/* Defeats all parts of an enemy, those that stay up in spite of their last hit when that ends. */
s32 enemy_defeat_all_parts(struct Actor *obj)
{
    register struct ActorPart *next asm("r1");
    struct ActorPart *head = obj->part;
    struct ActorPart *cur;
    if ((next = head->link) != NULL)
    {
        do
        {
            cur = next;
            if (cur->battleFlags.bits.staysUp)
                task_create_list_4c(enemy_defeat_when_down, cur);
            else
                enemy_defeat(&cur->body);
        } while ((next = cur->link) != head);
    }
    if (head->battleFlags.bits.staysUp)
        task_create_list_4c(enemy_defeat_when_down, head);
    else
        enemy_defeat(obj);
    return 1;
}

/* Slides back to its home position; that ends the attack. */
void enemy_go_home(struct Actor *obj)
{
    MOVE_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x800);
    obj->state = enemy_go_home_wait;
}

/* Goes home once the move under way has ended. */
void enemy_go_home_when_there(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        obj->state = enemy_go_home;
}

/* Goes home once the enemy stands (action 0) again after a hit. */
void enemy_go_home_when_standing(struct Actor *obj)
{
    if (obj->sprite->anim == 0)
        obj->state = enemy_go_home;
}

/* Ends an attack: the actor stands again, touches nobody any more and is ready for its next action. */
void actor_end_attack(struct Actor *obj)
{
    struct ActorPart *rec = obj->part;

    if (rec != NULL && obj == &rec->body && obj->sprite != NULL)
    {
        rec->body.returnSprite = 0;
        sprite_set_action(obj, -1, -1, 0);
    }
    obj_list_remove(obj);
    obj->handler68 = NULL;
    obj->handler54 = NULL;
    obj->state = NULL;
    obj->attack = NULL;
    obj->target = NULL;
    if (obj->mode.bits.side == SIDE_HERO)
        set_cur_flags_both(0x40000);
}

/* Runs the routine of the attack as soon as the battle is not busy. */
void enemy_wait_attack(struct Actor *obj)
{
    if (is_state_busy() == 0)
        obj->attack->routine(obj);
}

void actor_spring_home_delayed(struct Actor *obj)
{
    if (obj->timer > 0)
        obj->timer--;
    else
        obj->state = actor_spring_home;
}

/* The face on which one of self's boxes touches one of other's, 0: none do. */
u32 actors_touch(struct Actor *self, struct Actor *other)
{
    s32 selfIdx;
    s32 otherIdx;
    s32 face;

    selfIdx = 0;
    while (selfIdx >= 0)
    {
        selfIdx = find_frame_entry(self, selfIdx);
        otherIdx = 0;
        while (otherIdx >= 0)
        {
            otherIdx = find_frame_entry(other, otherIdx);
            face = contact_face(self, other);
            if (face != 0)
                return face;
        }
    }
    return 0;
}

/* The other hero, NULL when there is only one. */
struct ActorPart *other_hero(struct ActorPart *obj)
{
    if (gWorld->fig[1] != NULL)
        return OTHER_HERO_SLOT(obj);
    return NULL;
}

/* The other hero when it can still act, else NULL. For an enemy's part: Mario, or whoever leads. */
struct ActorPart *other_active_hero(struct ActorPart *rec)
{
    struct ActorPart *cand = gWorld->fig[0];

    if (cand == rec)
        cand = gWorld->fig[1];
    if (cand != NULL && cand->body.mode.bits.side == SIDE_HERO)
        return cand;
    return NULL;
}

/* Height of the top of the actor's sprite as it is scaled at the moment (8.8). */
s32 actor_top_z(struct Actor *obj)
{
    s32 height = obj->part->setup->ofsZ;

    if (obj->sprite != NULL)
    {
        s32 scaled = height * obj->sprite->scaleY * obj->sprite->stretchY;
        height = scaled / 0x100;
    }
    else
    {
        height <<= 8;
    }
    height += obj->posZ;
    return height;
}

void actor_carry_other_hero(struct Actor *actor)
{
    struct Actor *body = &other_active_hero(actor->part)->body;

    body->posX = actor->posX;
    body->posY = actor->posY;
    body->posZ = actor->posZ;
}

void actor_set_progress(struct Actor *obj, s32 progress)
{
    obj->progress = progress;
}

/* Counts down; returns 1 at the end. */
u32 actor_tick_progress(struct Actor *obj)
{
    s32 value;
    u32 done;

    if (obj->progress > 0)
    {
        obj->progress--;
    }
    value = obj->progress;
    done = 1;
    if (value != 0)
    {
        done = 0;
    }
    return done;
}

u32 actor_progress_done(struct Actor *obj)
{
    if (obj->progress != 0)
        return 0;
    return 1;
}

/* Speed of a glide (glide_step_to_base) that covers `speed` a frame of the way (dx, dy, dh). */
void actor_set_glide_speed(struct Actor *obj, s32 speed)
{
    s32 len = SQRT(obj->u.dx * obj->u.dx + obj->dy * obj->dy + obj->dh * obj->dh);

    obj->motionSpeed = DIV(speed << 12, len);
}

/* Speed of a glide that takes `divisor` frames. */
void actor_set_glide_frames(struct Actor *obj, s32 divisor)
{
    obj->motionSpeed = DIV(0x4000, divisor);
}

/* One frame of a fall: returns 1 once it has landed on `ground`. */
u8 actor_fall_step(struct Actor *obj)
{
    obj->arcHeight += obj->dhStep;
    obj->posZ = obj->baseZ + obj->arcHeight;
    if (obj->ground < obj->posZ)
        return 0;
    obj->posZ = obj->ground;
    obj->dhStep = 0;
    return 1;
}

/* Height on a jump's curve at `fraction` (0x4000: the end) of the way. span and offset are the square roots of
 * the fall and rise around its top; a negative offset turns the curve upside down. */
s32 parabola_height(s32 fraction, s32 span, s32 offset, s32 baseHeight)
{
    s32 sq;
    if (offset < 0)
    {
        s32 scaled = span * (0x4000 - fraction);
        s32 a;
        s32 b;
        s32 c;
        s32 d;

        a = scaled / 0x4000 - offset;
        b = span - offset;
        sq = offset * offset;

        c = baseHeight - sq / 0x100;
        {
            s32 e = b * b;

            d = c - e / 0x100;
        }
        {
            s32 e = a * a;

            return d + e / 0x100;
        }
    }
    else
    {
        s32 scaled = span * fraction;
        s32 a;

        a = scaled / 0x4000 - offset;
        return baseHeight - (a * a) / 0x100;
    }
}

/* Works out the curve of a jump from height lo to height hi over the peak v: outA gets the square roots of fall
 * and rise added up, outB that of the rise, both negative for a curve that hangs through. Returns the peak in
 * pixels, at least the higher end. */
u32 arc_through_peak(s32 *outA, s32 *outB, s32 lo, s32 hi, s32 v)
{
    s32 flip = 0;
    s32 distHi;
    s32 distLo;

    if (v < lo)
    {
        if (v < hi)
        {
            v = lo + hi - v;
            flip = 1;
        }
        else
        {
            v = lo;
        }
    }
    else if (v < hi)
    {
        v = hi;
    }
    distHi = SQRT((v - hi) << 8);
    distLo = SQRT((v - lo) << 8);
    *outA = distLo + distHi;
    *outB = distLo;
    if (flip)
    {
        *outA = -*outA;
        *outB = -*outB;
    }
    return v / 0x100;
}

/* Frames until something with the speed x and the acceleration y has moved by z (the later root of the
 * quadratic equation). */
s32 fall_frames(s32 x, s32 y, s32 z)
{
    s32 halfB = (x << 1) + y;
    u32 root = SQRT(halfB * halfB + ((z * y) << 3));
    s32 numer = -root - halfB;

    return DIV(numer, y << 1);
}

s32 actor_fall_frames(struct Actor *obj)
{
    return fall_frames(obj->dh, obj->dhStep, obj->ground - obj->baseZ);
}

/* Sets the velocity to `speed` in the direction (dx, dy, dh); returns the distance / 4. The distances are taken
 * / 4 so that their squares don't overflow. */
s32 set_velocity_3d(u16 *outX, u16 *outY, u16 *outH, s32 dx, s32 dy, s32 dh, s32 speed)
{
    s32 qx = dx;
    s32 qy = dy;
    s32 qh = dh;
    s32 dist;

    qx /= 4;
    qy /= 4;
    qh /= 4;
    if (qx == 0 && qy == 0 && qh == 0)
    {
        *outX = 0;
        *outY = 0;
        *outH = 0;
        return 0;
    }
    dist = SQRT(qx * qx + qy * qy + qh * qh);
    *outX = DIV(qx * speed, dist);
    *outY = DIV(qy * speed, dist);
    *outH = DIV(qh * speed, dist);
    return dist;
}

/* The same on the ground. */
s32 set_velocity_2d(u16 *outX, u16 *outY, s32 dx, s32 dy, s32 speed)
{
    s32 qx = dx;
    s32 qy = dy;
    s32 length;

    qx /= 4;
    qy /= 4;
    if (qx == 0 && qy == 0)
    {
        *outX = qy;
        *outY = qy;
        return 0;
    }
    length = SQRT(qx * qx + qy * qy);
    *outX = DIV(qx * speed, length);
    *outY = DIV(qy * speed, length);
    return length;
}

void heroes_in_front_start(struct TaskNode *task)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (marioPart->body.mode.bits.side == SIDE_HERO)
    {
        marioPart->body.flags.bits.ownDepth = 1;
    }
    if (luigiPart->body.mode.bits.side == SIDE_HERO)
    {
        luigiPart->body.flags.bits.ownDepth = 1;
    }
    task->fn = heroes_in_front_step;
}

void hero_drop_back_land(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        play_sound(0x2E, -1);
        obj->sprite->flags.bits.hold = 0;
        effect_spawn_at(0x33, BASE_PX(obj), obj);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = hero_drop_back_walk;
    }
}

void hero_defeated_wait(struct Actor *obj)
{
}

void actor_play_timed_wait(struct Actor *obj)
{
    if (--obj->timer <= 1)
    {
        obj->sprite->animSpeed = 0x10;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Second frame: the enemy bursts. */
void enemy_defeat_effect(struct TaskNode *task)
{
    struct ActorPart *part = task->obj;

    if (part->setup->tileBlockList != 0)
    {
        effect_spawn_at(part->setup->tileBlockList, part->body.baseX / 0x100, part->body.baseY / 0x100,
                        part->body.baseZ / 0x100, &part->body);
    }
    part->body.state = NULL;
    task->fn = NULL;
}

/* Task: waits until the part no longer stays up, then defeats it. */
void enemy_defeat_when_down(struct TaskNode *task)
{
    struct ActorPart *part = task->obj;

    if (!part->battleFlags.bits.staysUp)
    {
        enemy_defeat(&part->body);
        task->fn = NULL;
    }
}

void enemy_go_home_wait(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->handler68 != NULL)
            obj->handler68(obj);
        obj->attack = NULL;
    }
}

void hero_jump_wait_landing(struct Actor *obj)
{
    path_step(obj);
    if (obj->flags.motion.done)
    {
        if (ACTOR_ACTIVE(obj))
        {
            HERO_SET_ACTION(obj, HERO_LAND);
            obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        obj->state = hero_jump_landed;
    }
}

/* One step along the path from PATH_ENDS()->from to ->to, straight or, with `ground` set, on a jump's curve.
 * Returns 0 at the end. */
u8 path_step(struct Actor *obj)
{
    s32 progress;
    s32 height;

    progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 0x100;
    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress <= 0x3FFF && obj->motionStart != 0)
    {
        obj->posX = (PATH_TO(obj->targetX) * progress + PATH_FROM(obj->targetX) * (0x4000 - progress)) / 0x40;
        obj->posY = (PATH_TO(obj->targetY) * progress + PATH_FROM(obj->targetY) * (0x4000 - progress)) / 0x40;
        if (obj->ground == 0)
            height =
                (PATH_TO(obj->targetZ) * progress + PATH_FROM(obj->targetZ) * (0x4000 - progress)) / 0x40;
        else
            height = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight << 8);
        obj->posZ = height;
        return 1;
    }
    obj->posX = PATH_ENDS(obj->targetX)->to << 8;
    obj->posY = PATH_ENDS(obj->targetY)->to << 8;
    obj->posZ = PATH_ENDS(obj->targetZ)->to << 8;
    obj->flags.bits.absTarget = 1;
    return 0;
}

/* The same for a jump that may end above the ground: past the end of the path the actor goes on falling. */
u32 path_jump_step(struct Actor *obj)
{
    s32 progress;
    s32 height;

    progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 0x100;
    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress <= 0x3FFF)
    {
        obj->posX = (PATH_TO(obj->targetX) * progress + PATH_FROM(obj->targetX) * (0x4000 - progress)) / 0x40;
        obj->posY = (PATH_TO(obj->targetY) * progress + PATH_FROM(obj->targetY) * (0x4000 - progress)) / 0x40;
        obj->posZ = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight << 8);
        return 1;
    }
    obj->posX = PATH_ENDS(obj->targetX)->to << 8;
    obj->posY = PATH_ENDS(obj->targetY)->to << 8;
    height = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight << 8);
    obj->posZ = height;
    if (height < 0)
    {
        /* landed */
        obj->posX = PATH_ENDS(obj->targetX)->to << 8;
        obj->posY = PATH_ENDS(obj->targetY)->to << 8;
        obj->posZ = 0;
        obj->flags.bits.absTarget = 1;
        return 0;
    }
    obj->flags.bits.absTarget = 0;
    return 1;
}

/* The same with a changing speed: the way covered is ground * p^2 + dhStep * p (path_set_accel). */
u32 path_accel_step(struct Actor *obj)
{
    s32 p;
    s32 dist;
    s32 dx;
    s32 dy;
    s32 dh;
    s32 quadWeight;
    s32 linWeight;

    p = obj->progress + (obj->motionStart * obj->motionSpeed) / 0x100;
    obj->timer = obj->progress;
    obj->progress = p;
    if (p <= 0x3FFF && obj->motionStart != 0)
    {
        quadWeight = obj->ground;
        linWeight = obj->dhStep;
        dist = ((quadWeight * p) / 0x100 * p) / 0x40 + linWeight * p;
        dx = PATH_TO(obj->targetX) - PATH_FROM(obj->targetX);
        dy = PATH_TO(obj->targetY) - PATH_FROM(obj->targetY);
        dh = PATH_TO(obj->targetZ) - PATH_FROM(obj->targetZ);
        obj->posX = (PATH_FROM(obj->targetX) << 8) + (dx * dist) / 0x4000;
        obj->posY = (PATH_FROM(obj->targetY) << 8) + (dy * dist) / 0x4000;
        obj->posZ = (PATH_FROM(obj->targetZ) << 8) + (dh * dist) / 0x4000;
        return 1;
    }
    obj->posX = PATH_ENDS(obj->targetX)->to << 8;
    obj->posY = PATH_ENDS(obj->targetY)->to << 8;
    obj->posZ = PATH_ENDS(obj->targetZ)->to << 8;
    obj->flags.bits.absTarget = 1;
    return 0;
}

/* A straight path whose end is at progress 0x800. The actor isn't put on the end point. */
u32 path_coarse_step(struct Actor *obj)
{
    s32 progress;

    progress = obj->progress;
    progress += (obj->motionStart * obj->motionSpeed) / 0x800;
    obj->timer = obj->progress;
    obj->progress = progress;

    obj->posX = (PATH_TO(obj->targetX) * progress + PATH_FROM(obj->targetX) * (0x800 - progress)) / 0x8;

    obj->posY = (PATH_TO(obj->targetY) * progress + PATH_FROM(obj->targetY) * (0x800 - progress)) / 0x8;

    obj->posZ = (PATH_TO(obj->targetZ) * progress + PATH_FROM(obj->targetZ) * (0x800 - progress)) / 0x8;

    if (progress <= 0x7FF)
        return 1;
    return 0;
}

/* Sets the progress per frame for a straight path at `speed`. */
void path_set_speed(struct Actor *obj, u32 speed)
{
    s32 dx = PATH_TO(obj->targetX) - PATH_FROM(obj->targetX);
    s32 dy = PATH_TO(obj->targetY) - PATH_FROM(obj->targetY);
    s32 dh = PATH_TO(obj->targetZ) - PATH_FROM(obj->targetZ);
    s32 distance = SQRT(dx * dx + dy * dy + dh * dh);
    s32 rate;

    if (distance != 0)
        rate = DIV((speed << 6) + distance / 2, distance);
    else
        rate = 0x4000;
    if (rate > 0x4000)
        rate = 0x4000;
    obj->motionStart = rate;
    obj->flags.bits.absTarget = 0;
}

/* Works out the curve of a jump to the height arcHeight and the progress per frame at the speed `value`,
 * measured along the ground and over the peak. */
void path_set_jump_speed(struct Actor *obj, u32 value)
{
    s32 outA;
    s32 outB;
    struct PathEnds *th;
    s32 lo;
    s32 hi;
    u32 clamped;
    s32 step;
    s32 dx;
    s32 dy;
    s32 sum;
    s32 root;

    th = PATH_ENDS(obj->targetZ);
    lo = th->from << 8;
    hi = th->to << 8;
    step = obj->arcHeight;
    clamped = arc_through_peak(&outA, &outB, lo, hi, step << 8);
    obj->arcHeight = clamped;
    step = (s16)clamped;
    {
        s32 key = obj->targetX;
        s32 keyHi = key >> 16;
        s16 keyLo = key;
        dx = keyHi - keyLo;
    }
    {
        s32 key = obj->targetY;
        s32 keyHi = key >> 16;
        s16 keyLo = key;
        dy = keyHi - keyLo;
    }
    sum = DIV(((outA * (step - th->from)) / 0x40) * outA, outB * (outB / 0x40));
    root = SQRT(dx * dx + dy * dy + sum * sum);
    obj->motionStart = root != 0 ? DIV((value << 6) + root / 2, root) : 0x4000;
    obj->flags.bits.absTarget = 0;
    obj->dhStep = outA;
    obj->ground = outB;
}

/* Sets up a path that begins at startSpeed and gets faster by accel every frame (8.8). */
void path_set_accel(struct Actor *obj, u32 startSpeed, u32 accel)
{
    s32 dx = PATH_TO(obj->targetX) - PATH_FROM(obj->targetX);
    s32 dy = PATH_TO(obj->targetY) - PATH_FROM(obj->targetY);
    s32 dz = PATH_TO(obj->targetZ) - PATH_FROM(obj->targetZ);
    s32 dist = SQRT(dx * dx + dy * dy + dz * dz);
    s32 endSpeed = SQRT((((dist << 1) * accel) << 8) + startSpeed * startSpeed);
    s32 gain;
    s32 step;

    obj->ground = DIV((gain = endSpeed - startSpeed) << 8, endSpeed + startSpeed);
    obj->dhStep = DIV(startSpeed << 9, endSpeed + startSpeed);
    if (accel != 0)
    {
        /* frames = gain / accel */
        if (gain != 0)
            step = DIV((accel << 14) + gain / 2, gain);
        else
            step = 0x4000;
    }
    else
    {
        /* frames = distance / speed */
        if (dist != 0)
            step = DIV((startSpeed << 6) + dist / 2, dist);
        else
            step = 0x4000;
    }
    if (step > 0x600)
        step = 0x600;
    obj->motionStart = step;
    obj->flags.bits.absTarget = 0;
}

/* Makes the path take `value` frames. */
void path_set_frames(struct Actor *obj, s32 value)
{
    if (value != 0)
    {
        obj->progress = 0;
        obj->motionSpeed = 0x100;
        obj->motionStart = DIV(value / 2 + 0x4000, value);
    }
}

/* Advances only the progress; returns 0 at the end. */
u8 path_advance(struct Actor *actor)
{
    u16 *progress = &actor->progress;
    s32 step = actor->motionStart * actor->motionSpeed;
    s32 value;

    if (step < 0)
        step += 0xFF;
    step >>= 8;
    value = step + *progress;
    *progress = value;
    if ((value << 16) <= 0x3FFF0000)
        return 1;
    return 0;
}

/* Makes the path a jump over the height heightStep. */
void path_set_jump(struct Actor *obj, s32 offsets, s32 heightStep)
{
    obj->arcHeight = heightStep;
    path_set_jump_speed(obj, offsets);
}

/* Sets a path from the current position to (toX, toY, toH), in pixels. */
void path_set_end(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed)
{
    obj->targetX = (toX << 16) | ((obj->baseX / 0x100) & 0xFFFF);
    obj->targetY = (toY << 16) | ((obj->baseY / 0x100) & 0xFFFF);
    obj->targetZ = (toH << 16) | ((obj->baseZ / 0x100) & 0xFFFF);
    obj->ground = 0;
    obj->progress = 0;
    if (speed > 0)
        obj->motionSpeed = speed;
}

/* Advances only the progress; returns 0 and marks the move as done at the end. */
u32 path_advance_flagged(struct Actor *obj)
{
    s32 current = obj->progress;
    s32 step = obj->motionStart * obj->motionSpeed;
    s32 next;

    next = current + step / 0x100;
    obj->timer = obj->progress;
    obj->progress = next;
    if (next <= 0x3FFF)
        return 1;
    obj->flags.bits.absTarget = 1;
    return 0;
}

void hero_jump_landed(struct Actor *obj)
{
    if (obj->flags.motion.done)
    {
        if (ACTOR_ACTIVE(obj))
        {
            sprite_set_action(obj, 0, 0xFFFFFFFF, 0);
            obj->sprite->oam.bits.flipX = 0;
            obj->sprite->flags.bits.mode = ANIM_LOOP;
        }
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* A hero jumps along its path; the state it has comes back after the landing. */
void hero_jump(struct Actor *obj)
{
    if (ACTOR_ACTIVE(obj))
    {
        HERO_SET_ACTION(obj, HERO_JUMP);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    obj->state = hero_jump_wait_landing;
}

/* The same with a crouch before it. */
void hero_crouch_and_jump(struct Actor *obj)
{
    if (ACTOR_ACTIVE(obj))
    {
        HERO_SET_ACTION(obj, HERO_WIND_UP);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    obj->savedState = obj->state;
    obj->state = hero_crouch_release;
}

/* Moves to the end of the path, then goes back to its state. */
void actor_finish_path(struct Actor *obj)
{
    obj->savedState = obj->state;
    obj->state = actor_finish_path_wait;
}

/* The same for a walking hero, who stands at the end. */
void hero_finish_walk(struct Actor *obj)
{
    obj->savedState = obj->state;
    obj->state = hero_finish_walk_wait;
}

void hero_crouch_release(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(obj))
        {
            HERO_SET_ACTION(obj, HERO_FALL);
            obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        obj->state = hero_jump_wait_landing;
    }
}

void actor_finish_path_wait(struct Actor *obj)
{
    path_step(obj);
    if (obj->flags.motion.done)
    {
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

void hero_finish_walk_wait(struct Actor *obj)
{
    path_step(obj);
    if (obj->flags.motion.done)
    {
        if (ACTOR_ACTIVE(obj))
        {
            sprite_set_action(obj, 0, 0xFFFFFFFF, 0);
            obj->sprite->oam.bits.flipX = 0;
            obj->sprite->flags.bits.mode = ANIM_LOOP;
        }
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Turns back once it no longer comes closer to the target. */
void attack_ram_fly(struct Actor *obj)
{
    struct Actor *target;
    struct ActorPart *targetPart;
    s16 *dxPtr;
    s16 *dyPtr;
    s16 *dhPtr;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    s32 x;
    s32 y;
    s32 h;
    s32 posDX;
    s32 posDY;
    s32 posDH;
    s32 baseDX;
    s32 baseDY;
    s32 baseDH;
    s32 posDistSq;
    s32 baseDistSq;
    s32 closer;

    target = obj->target;
    dxPtr = &obj->u.dx;
    x = *dxPtr + obj->baseX;
    obj->posX = x;
    dyPtr = &obj->dy;
    y = obj->baseY + *dyPtr;
    obj->posY = y;
    dhPtr = &obj->dh;
    h = obj->baseZ + *dhPtr;
    obj->posZ = h;

    targetPart = target->part;
    targetX = targetPart->homeX;
    posDX = (x - targetX) / 0x10;
    targetY = targetPart->homeY;
    posDY = (y - targetY) / 0x10;
    targetH = targetPart->homeZ;
    posDH = (h - targetH) / 0x10;
    baseDX = (obj->baseX - targetX) / 0x10;
    baseDY = (obj->baseY - targetY) / 0x10;
    baseDH = (obj->baseZ - targetH) / 0x10;

    closer = 0;
    posDistSq = posDX * posDX + posDY * posDY + posDH * posDH;
    baseDistSq = baseDX * baseDX + baseDY * baseDY + baseDH * baseDH;
    if (posDistSq < baseDistSq)
        closer = 1;
    if (!closer)
    {
        struct ActorPart *rec = obj->part;

        set_velocity_3d(dxPtr, dyPtr, dhPtr, rec->homeX - obj->baseX, rec->homeY - obj->baseY,
                        rec->homeZ - obj->baseZ, 0x500);
        obj->state = attack_ram_return;
    }
}

void attack_ram_return(struct Actor *obj)
{
    struct ActorPart *rec;
    s32 targetX;
    s32 posDX;
    s32 posDY;
    s32 posDH;
    s32 baseDX;
    s32 baseDY;
    s32 baseDH;
    s32 posDistSq;
    s32 baseDistSq;
    s32 closer;

    rec = obj->part;
    apply_velocity(obj);

    posDX = (rec->body.posX - rec->homeX) / 0x10;
    targetX = rec->homeX;
    posDY = (rec->body.posY - rec->homeY) / 0x10;
    posDH = (rec->body.posZ - rec->homeZ) / 0x10;
    baseDX = (rec->body.baseX - targetX) / 0x10;
    baseDY = (rec->body.baseY - rec->homeY) / 0x10;
    baseDH = (rec->body.baseZ - rec->homeZ) / 0x10;

    closer = 0;
    posDistSq = posDX * posDX + posDY * posDY + posDH * posDH;
    baseDistSq = baseDX * baseDX + baseDY * baseDY + baseDH * baseDH;
    if (posDistSq < baseDistSq)
        closer = 1;
    if (!closer)
    {
        obj->posX = targetX;
        obj->posY = rec->homeY;
        obj->posZ = rec->homeZ;
        actor_end_attack(obj);
    }
}

void goomba_charge_run(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX, target->part->homeY, obj->baseZ, 0x200);
    obj->timer = obj->work.args.delay;
    obj_list_push_default(obj);
    PLAY_LOOP(obj, 7);
    sound_stop_song(0x81);
    play_sound(0x83, -1);
    obj->state = goomba_charge_back_off;
}

/* A little after it has run into the hero, it steps back 48 pixels and goes home. */
void goomba_charge_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (--obj->timer <= 0)
        {
            obj_list_remove(obj);
            MOVE_TO(obj, obj->baseX + 0x3000, obj->baseY, obj->baseZ, 0x400);
            PLAY_LOOP(obj, 2);
            obj->state = enemy_go_home_when_there;
        }
    }
}

/* Fires a Bullet Bill (0x4004) that carries the attack from here on. */
void bill_blaster_fire_shoot(struct Actor *obj)
{
    struct Actor *child;

    child = obj_spawn(obj->part, 0x4004, obj->baseX / 0x100 - 0x20, obj->baseY / 0x100,
                      obj->baseZ / 0x100 + 0xE, obj->sprite->oam.bits.flipX, 1);
    obj->child = child;
    obj_child_flags(obj, child, 1);
    child->state = bullet_bill_start;
    child->handler68 = actor_end_attack;
    share_attack(child, obj);
    obj_list_push_default(child);
    child->handlers[1] = bullet_bill_hit_by_jump;
    child->handlers[2] = bullet_bill_hit_by_hammer;
    child->u.dx = -0x100;
    child->timer = 0;
    child->work.args.delay = obj->work.args.delay;
    child->work.args.speed = obj->work.args.speed;
    child->work.args.x = obj->work.args.x;
    child->work.args.spawnId = obj->work.args.spawnId;
    child->drawGroup = 0xFF;
    effect_spawn_at(0xBDA, BASE_PX(obj), obj);
    sprite_set_action(obj, 3, 0, 0);
    obj->attack = NULL;
    obj->state = bill_blaster_fire_end;
}

void beanie_rush_run(struct Actor *obj)
{
    struct Actor *target = obj->target;

    obj->state = beanie_rush_back_off;
    MOVE_TO(obj, target->part->homeX, target->part->homeY, obj->baseZ, obj->work.args.speed << 8);
    obj->timer = 0x10;
    PLAY_LOOP(obj, 4);
    obj->state = beanie_rush_back_off;
}

void beanie_rush_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (--obj->timer <= 0)
        {
            sound_stop_song(0x81);
            obj_list_remove(obj);
            MOVE_TO(obj, obj->baseX + 0x2800, obj->baseY, obj->baseZ, 0x400);
            PLAY_LOOP(obj, 2);
            obj->state = enemy_go_home_when_there;
        }
    }
}

/* Jumps back before it has reached the hero. */
void beanie_feint_hop_back(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct Actor *target = obj->target;

        obj->targetX = target->part->homeX + 0x3000;
        obj->targetY = target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0;
        obj->motionStart = obj->work.args.x;
        start_motion(obj);
        obj->dh = 0x300;
        sprite_set_action(obj, 5, 0, 0);
        sound_stop_song(0x81);
        play_sound(0x84, -1);
        obj->state = beanie_feint_run;
    }
}

/* Lands and runs again, all the way this time. */
void beanie_feint_run(struct Actor *obj)
{
    struct ActorPart *data = obj->part;

    obj->dh -= 0x5E;
    obj->posZ += obj->dh;
    if (obj->posZ < data->homeZ)
        obj->posZ = data->homeZ;
    if (obj->motionLeft == 0)
    {
        struct Actor *target = obj->target;

        obj->dh = 0;
        obj->posZ = obj->part->homeZ;
        obj->targetX = target->part->homeX;
        obj->targetY = target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = obj->work.args.speed << 8;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 4, 0, 0);
        play_sound(0x81, -1);
        obj->state = beanie_feint_back_off;
    }
}

void beanie_feint_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (--obj->timer <= 0)
        {
            obj_list_remove(obj);
            sound_stop_song(0x81);
            MOVE_TO(obj, obj->baseX + 0x3800, obj->baseY, obj->baseZ, 0x400);
            PLAY_LOOP(obj, 2);
            obj->state = enemy_go_home_when_there;
        }
    }
}

/* Goes to a place in front of the two heroes, or of the only one. */
void dry_bones_throw_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;
    struct ActorPart *part = target->part;
    struct ActorPart *second;
    struct ActorPart *first;

    if (part->id == PART_ID_MARIO)
    {
        first = part;
        second = part + 1;
    }
    else if (part->id == PART_ID_LUIGI)
    {
        first = part - 1;
        second = part;
    }
    if (first->id != 0)
    {
        if (second->id != 0)
        {
            obj->targetX = (first->homeX + second->homeX) / 2 + obj->work.args.x * 0x100;
            obj->targetY = (first->homeY + second->homeY) / 2 + 0x200;
        }
        else
        {
            obj->targetX = first->body.baseX + obj->work.args.x * 0x100;
            obj->targetY = first->body.baseY + 0x200;
        }
    }
    else
    {
        obj->targetX = second->body.baseX + obj->work.args.x * 0x100;
        obj->targetY = second->body.baseY + 0x200;
    }
    obj->targetZ = target->part->homeZ;
    obj->flags.bits.absTarget = 1;
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = dry_bones_throw_wind_up;
}

/* Throws its head: the red one at Mario, the green one at Luigi. It slows down so that it turns around just
 * behind the hero. */
void dry_bones_throw_release(struct Actor *obj)
{
    struct Actor *target;
    struct Actor *child;
    struct ActorPart *targetPart;
    s32 spriteType;
    s32 val;
    s32 tileX;
    s32 tileY;
    s32 tileH;
    s32 len;

    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->part->id == 0x10)
        {
            s32 neg;

            val = obj->target->part->id;
            neg = -1;
            spriteType = 0x4060;
            if (val == neg)
                spriteType--;
        }
        else
        {
            s32 neg;

            val = obj->target->part->id;
            neg = -1;
            spriteType = 0x4063;
            if (val == neg)
                spriteType--;
        }
        val = spriteType;
        child = obj_spawn(obj->part, val, obj->baseX / 0x100 - 0xA, obj->baseY / 0x100,
                          obj->baseZ / 0x100 + 0xD, obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 1);
        child->state = dry_bones_head_fly;
        child->handler68 = actor_end_attack;
        child->handler54 = dry_bones_head_knocked_back;
        child->attack = obj->attack;
        obj_list_push_default(child);
        child->handlers[1] = dry_bones_head_hit_by_jump;
        child->handlers[2] = dry_bones_head_hit_by_hammer;
        child->work.args.delay = obj->work.args.delay;
        child->work.args.speed = obj->work.args.speed;
        child->work.args.x = obj->work.args.x;
        child->work.args.spawnId = obj->work.args.spawnId;
        target = obj->target;
        child->target = target;
        targetPart = target->part;
        tileX = (targetPart->homeX - child->baseX) / 4;
        tileY = (targetPart->homeY - child->baseY) / 4;
        tileH = (targetPart->homeZ - child->baseZ + 0x800) / 4;
        len = SQRT(tileX * tileX + tileY * tileY + tileH * tileH);
        child->u.dx = obj->work.args.delay;
        child->dy = stop_accel(child->u.dx, len * 4);
        play_sound(0x89, -1);
        sprite_set_action(obj, 5, 0, 0);
        obj->attack = NULL;
        obj->state = NULL;
        obj->handler68 = NULL;
    }
}

/* Flies out and back; the body puts it on again. */
void dry_bones_head_fly(struct Actor *obj)
{
    struct ActorPart *part = obj->part;
    struct Actor *target = obj->target;
    s16 stepX;
    s16 stepY;
    s16 stepH;
    s32 heightOffset = 0x500;

    obj->u.dx += obj->dy;
    set_velocity_3d(&stepX, &stepY, &stepH, target->part->homeX - part->body.baseX,
                    target->part->homeY - part->body.baseY,
                    target->part->homeZ - (part->body.baseZ + heightOffset), obj->u.dx);
    obj->posX = obj->baseX + stepX;
    obj->posY = obj->baseY + stepY;
    obj->posZ = obj->baseZ + stepH;
    if (obj->u.dx <= -obj->work.vars[0])
    {
        struct Actor *spawner = &part->body;

        spawner->state = dry_bones_throw_end;
        spawner->handler68 = actor_end_attack;
        spawner->attack = obj->attack;
        sprite_set_action(spawner, 6, 0, 0);
        obj->attack = NULL;
        obj_release(obj);
    }
}

/* Hitting the head hurts the Dry Bones itself. */
s32 dry_bones_head_hit_by_jump(struct Actor *body, struct Actor *other, s32 kind)
{
    s32 contact = jump_contact_check(body, other, kind);

    if (contact == 0)
    {
        s32 damage = counter_damage(other, body, other->part->damageScale);

        apply_partner_effect(other, body, damage, 0, other->posX / 0x100, other->posZ / 0x100, 0);
        dry_bones_head_knocked_back(body);
        body->timer = 8;
    }
    return contact;
}

s32 dry_bones_head_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind)
{
    s32 contact = hammer_contact_check(obj, other, kind);

    if (contact == 0)
    {
        s32 damage = counter_damage(other, obj, other->part->damageScale);

        apply_partner_effect(other, obj, damage, 0, other->posX / 0x100, other->posZ / 0x100, 0);
        dry_bones_head_knocked_back(obj);
        obj->timer = 8;
    }
    return contact;
}

void dry_bones_head_fly_back(struct Actor *obj)
{
    if (obj->timer != 0)
    {
        obj->timer--;
    }
    else if (obj->sprite->anim == 0)
    {
        struct ActorPart *part = obj->part;

        MOVE_TO(obj, part->body.baseX - 0xA00, part->body.baseY, part->body.baseZ + 0xD00, 0x400);
        obj->dy = part->body.baseZ + 0x680;
        obj->dh = 0;
        obj->state = dry_bones_head_return;
    }
}

void rex_charge_run(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX, target->part->homeY, obj->baseZ, 0x200);
    obj->timer = 0xA;
    obj_list_push_default(obj);
    obj->handlers[0] = rex_touch;
    obj->handlers[1] = rex_hit_by_jump;
    obj->handlers[2] = rex_hit_by_hammer;
    PLAY_LOOP(obj, 4);
    obj->state = rex_charge_back_off;
}

void rex_charge_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (--obj->timer <= 0)
        {
            sound_stop_song(0x6C);
            obj_list_remove(obj);
            MOVE_TO(obj, obj->baseX + 0x3400, obj->baseY, obj->baseZ, 0x400);
            PLAY_LOOP(obj, 2);
            obj->state = enemy_go_home_when_there;
        }
    }
}

void fighter_fly_hop_approach_fly(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    add_velocity(obj);
    if (obj->targetZ >= obj->posZ)
    {
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        obj->sprite->animSpeed = 0x10;
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 0x20;
        obj->ground = 0;
        obj->state = fighter_fly_hop_halfway;
    }
}

/* Hops in place as often as `ground` says, then half the way to the hero. */
void fighter_fly_hop_halfway(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        if (obj->ground < 0)
        {
            /* small hop in place, 4 px high */
            obj->dh = 0x80;
            obj->dhStep = stop_accel(0x80, 4 << 8);
            obj->state = fighter_fly_hop_in_place;
            play_sound(0x8D, -1);
        }
        else
        {
            struct Actor *target;

            obj_list_push_default(obj);
            target = obj->target;
            obj->targetX = (target->part->homeX + obj->baseX) / 2 + 0x100;
            obj->targetY = (target->part->homeY + obj->baseY) / 2;
            obj->targetZ = (target->part->homeZ + obj->baseZ) / 2;
            obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                        obj->targetY - obj->baseY, obj->targetZ - obj->baseZ, 0x400, 0x200,
                                        0x100, NULL);
            play_sound(0x8D, -1);
            obj->state = fighter_fly_hop_halfway_fly;
        }
    }
}

void fighter_fly_hop_halfway_fly(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    add_velocity(obj);
    if (obj->targetZ >= obj->posZ)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        obj->timer = 0x20;
        obj->state = fighter_fly_hop_at_hero;
    }
}

/* The last hop goes at the hero. */
void fighter_fly_hop_at_hero(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        struct Actor *target;

        sprite_set_action(obj, 3, 0, 0);
        target = obj->target;
        obj->targetX = target->part->homeX + 0x200;
        obj->targetY = target->part->homeY;
        obj->targetZ = target->part->homeZ;
        obj->dhStep =
            jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                          obj->targetY - obj->baseY, obj->targetZ - obj->baseZ, 0x400, 0x200, 0x100, NULL);
        play_sound(0x8D, -1);
        obj->state = fighter_fly_hop_at_hero_fly;
    }
}

void fighter_fly_hop_at_hero_fly(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    add_velocity(obj);
    if (obj->targetZ >= obj->posZ)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        obj->timer = 0xA;
        obj->state = fighter_fly_hop_end;
    }
}

void fighter_fly_hop_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        PLAY_LOOP(obj, 2);
        obj->state = enemy_go_home_when_there;
    }
}

void fighter_fly_hop_in_place(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posZ += obj->dh;
    if (obj->targetZ >= obj->posZ)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->posZ = obj->targetZ;
        obj->ground++;
        obj->timer = 8;
        obj->state = fighter_fly_hop_halfway;
    }
}

/* The Fighter Fly's attack: hops towards the hero and at last onto it. */
s32 fighter_fly_hop(struct Actor *obj)
{
    obj->state = fighter_fly_hop_approach;
    return 1;
}

s32 rex_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x6C);
    return enemy_hit_by_hammer(obj, partner, kind);
}

s32 rex_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x6C);
    return enemy_hit_by_jump(obj, partner, kind);
}

s32 rex_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x6C);
    return partner_link_update(obj, partner, kind);
}

/* The Rex's attack: walks up to the hero and charges. */
s32 rex_charge(struct Actor *obj)
{
    obj->state = rex_charge_approach;
    return 1;
}

/* The head lands on the body, which goes on with the attack's end, or falls apart when the hit has defeated it. */
void dry_bones_head_return(struct Actor *obj)
{
    u16 *heightVel = &obj->dh;

    *heightVel += (obj->dy - obj->baseZ) / 8;
    obj->posZ += (s16)*heightVel;
    if (obj->motionLeft == 0)
    {
        struct Actor *partner = &obj->part->body;

        partner->handler68 = actor_end_attack;
        partner->attack = obj->attack;
        obj->attack = NULL;
        if (partner->part->hp != 0)
        {
            partner->state = dry_bones_throw_end;
            sprite_set_action(partner, 6, 0, 0);
        }
        else
        {
            enemy_defeat(partner);
        }
        obj_release(obj);
    }
}

void dry_bones_head_knocked_back(struct Actor *obj)
{
    obj->motionLeft = 0;
    obj->state = dry_bones_head_fly_back;
    obj->timer = 0;
}

void dry_bones_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = enemy_go_home_when_there;
    }
}

/* The action tells who it throws at. */
void dry_bones_throw_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct Actor *target = obj->target;

        PLAY_THEN(obj, 2 - target->part->id, obj->work.args.speed, dry_bones_throw_swing);
        play_sound(0x62, -1);
    }
}

/* The Dry Bones' attack: throws its head, which comes back like a boomerang. */
s32 dry_bones_throw_head(struct Actor *obj)
{
    obj->state = dry_bones_throw_approach;
    return 1;
}

/* The Beanie's second attack: runs at the hero, hops back and runs again. */
s32 beanie_feint(struct Actor *obj)
{
    obj->state = beanie_feint_approach;
    return 1;
}

/* The Beanie's first attack: runs at the hero. */
s32 beanie_rush(struct Actor *obj)
{
    obj->state = beanie_rush_approach;
    return 1;
}

s32 bullet_bill_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind)
{
    u32 found = hammer_contact_check(obj, other, kind);

    if (found == 0)
    {
        obj->state = bullet_bill_fall;
        obj->u.dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        sprite_set_action(obj, 1, 0, 0);
    }
    return found;
}

s32 bullet_bill_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind)
{
    u32 contact = jump_contact_check(obj, other, kind);

    if (contact == 0)
    {
        obj->state = bullet_bill_fall;
        obj->u.dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        sprite_set_action(obj, 1, 0, 0);
    }
    return contact;
}

void bullet_bill_start(struct Actor *obj)
{
    obj->posX = obj->baseX + obj->u.dx;
    if (--obj->timer <= 0)
    {
        obj->state = bullet_bill_fly;
    }
}

void bill_blaster_fire_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_end_attack(obj);
    }
}

/* The Bill Blaster's attack. */
s32 bill_blaster_fire(struct Actor *obj)
{
    PLAY_THEN(obj, 2, 0x10, bill_blaster_fire_shoot);
    return 1;
}

/* The Goomba's attack: walks up to the hero, winds up and runs into it. */
s32 goomba_charge(struct Actor *obj)
{
    obj->state = goomba_charge_approach;
    return 1;
}

/* An unused attack: flies straight at the hero and home again. */
s32 attack_ram(struct Actor *obj)
{
    obj->timer = 0x10;
    obj->state = attack_ram_start;
    return 1;
}

/* Routine of an attack that is over at once. */
s32 attack_end(struct Actor *obj)
{
    obj->state = attack_end_state;
    return 1;
}

/* Routine of an attack that does nothing until something else changes the enemy's state. */
s32 attack_wait(struct Actor *obj)
{
    obj->state = attack_wait_state;
    return 1;
}

/* Routine of an attack that only hurts who touches the enemy. */
s32 attack_touch(struct Actor *obj)
{
    obj->state = attack_touch_start;
    return 1;
}

void fighter_fly_hop_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    obj->targetX = target->part->homeX + 0x3000;
    obj->targetY = target->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->dhStep =
        jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      obj->targetZ - obj->baseZ, 0x400, 0x400, 0x100, NULL);
    play_sound(0x8D, -1);
    obj->state = fighter_fly_hop_approach_fly;
}

void rex_charge_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX + 0x3400, target->part->homeY, target->part->homeZ, 0x600);
    sprite_set_action(obj, 2, 0, 0);
    play_sound(0x6C, -1);
    obj->state = rex_charge_wind_up;
}

void dry_bones_throw_swing(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (target->part->id == PART_ID_MARIO)
    {
        sprite_set_action(obj, 7, 0, 0);
    }
    if (target->part->id == PART_ID_LUIGI)
    {
        sprite_set_action(obj, 8, 0, 0);
    }
    obj->state = dry_bones_throw_release;
}

void beanie_feint_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX + 0x3800, target->part->homeY, target->part->homeZ, 0x400);
    sprite_set_action(obj, 2, 0, 0);
    play_sound(0x81, -1);
    obj->state = beanie_feint_wind_up;
}

void beanie_rush_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX + 0x2800, target->part->homeY, target->part->homeZ, 0x400);
    sprite_set_action(obj, 2, 0, 0);
    play_sound(0x81, -1);
    obj->state = beanie_rush_wind_up;
}

void bullet_bill_fall(struct Actor *obj)
{
    s32 camPos[3];

    obj->posX = obj->baseX + obj->u.dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;
    get_screen_pos(obj, camPos);
    if (camPos[1] > 0x110)
    {
        obj_release(obj);
    }
    else if (camPos[0] < -16)
    {
        obj_release(obj);
    }
}

void bullet_bill_fly(struct Actor *obj)
{
    s32 screen[3];
    s32 pos;

    obj->u.dx -= 8;
    pos = obj->baseX + obj->u.dx;
    obj->posX = pos;
    screen[0] = pos / 0x100;
    screen[1] = obj->posY / 0x100;
    screen[2] = obj->posZ / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    if (screen[0] < -16)
    {
        obj_release(obj);
    }
}

void goomba_charge_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX + 0x3000, target->part->homeY, target->part->homeZ, 0x200);
    sprite_set_action(obj, 2, 0, 0);
    play_sound(0x81, -1);
    obj->state = goomba_charge_wind_up;
}

void attack_ram_start(struct Actor *obj)
{
    struct ActorPart *part = obj->part;
    struct Actor *target = obj->target;

    obj->posZ = part->homeZ;
    set_velocity_3d(&obj->u.dx, &obj->dy, &obj->dh, target->posX - obj->baseX, target->posY - obj->baseY,
                    target->posZ - obj->baseZ, 0x300);
    sprite_set_action(obj, 2, 0, 0);
    obj_list_push_default(obj);
    obj->state = attack_ram_fly;
}

void attack_end_state(struct Actor *obj)
{
    obj->state = NULL;
}

void attack_wait_state(struct Actor *obj)
{
}

void attack_touch_start(struct Actor *obj)
{
    obj_list_push_default(obj);
    obj->state = attack_touch_state;
}

void rex_charge_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY_THEN(obj, 3, 0x1E, rex_charge_run);
    }
}

void beanie_feint_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj_list_push_default(obj);
        obj->handlers[0] = beanie_touch;
        obj->handlers[1] = beanie_hit_by_jump;
        obj->handlers[2] = beanie_hit_by_hammer;
        PLAY_THEN(obj, 3, obj->work.args.delay, beanie_feint_first_run);
    }
}

void beanie_rush_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj_list_push_default(obj);
        obj->handlers[0] = beanie_touch;
        obj->handlers[1] = beanie_hit_by_jump;
        obj->handlers[2] = beanie_hit_by_hammer;
        PLAY_THEN(obj, 3, obj->work.args.delay, beanie_rush_run);
    }
}

s32 beanie_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x81);
    return enemy_hit_by_hammer(obj, partner, kind);
}

s32 beanie_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x81);
    return enemy_hit_by_jump(obj, partner, kind);
}

s32 beanie_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x81);
    return partner_link_update(obj, partner, kind);
}

void goomba_charge_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY_THEN(obj, 6, 0x18, goomba_charge_run);
    }
}

void attack_touch_state(struct Actor *obj)
{
}

void beanie_feint_first_run(struct Actor *obj)
{
    struct Actor *target = obj->target;

    obj->state = beanie_feint_hop_back;
    MOVE_TO(obj, target->part->homeX + 0x3400, target->part->homeY, obj->baseZ, obj->work.args.speed << 8);
    PLAY_LOOP(obj, 4);
    obj->state = beanie_feint_hop_back;
}
