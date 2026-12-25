/* What all battle actors share: starting an enemy's attack, going home after it, being defeated, moves along
 * a path (path_*), and the contact handlers of attacks the heroes can hit back. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_steps.h"
#include "battle/bros/flee.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/shell.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/bros_attack.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Actor.motionStart of a path is at most this: 11 frames at normal speed */
#define PATH_FASTEST 0x600

#define POSE_FREE 0x20 /* Sprite.flags: it has been released */

/* Swings back to its home position (x and height) on a damped spring. */
void actor_spring_home(struct Actor *obj)
{
    struct ActorPart *part = obj->part;
    s32 pullX = (part->homeX - obj->baseX) / 32;
    s32 pullH = (part->homeZ - obj->baseZ) / 32;

    obj->u.dx += pullX;
    obj->dh += pullH;
    obj->u.dx = (obj->u.dx * 242) / 256;
    obj->dh = (obj->dh * 242) / 256;
    obj->posX += obj->u.dx;
    obj->posZ += obj->dh;

    if (obj->u.dx * obj->u.dx + pullX * pullX <= 0x40 && obj->dh * obj->dh + pullH * pullH <= 64)
    {
        obj->posX = obj->part->homeX;
        obj->posZ = obj->part->homeZ;
        obj->state = NULL;
    }
}

static inline void enemy_attack_set_args(struct Actor *obj, const struct EnemyAttack *attack, s32 index)
{
    obj->part->attackFlags.attack = index;
    obj->onEnd = actor_end_attack;
    obj->onHit = enemy_go_home;
    obj->work.args.delay = attack->delay;
    obj->work.args.speed = attack->speed;
    obj->work.args.x = attack->x;

    if (obj->statusArg.keep != 0)
    {
        obj->statusArg.keep = 0;
    }
    else
    {
        obj->hitStatus = 0;
        obj->statusArg.value = 0;
        obj->statusExtra = 0;
    }
}

static inline void enemy_attack_aim(struct Actor *obj, struct Actor *target)
{
    gWorld->turnFlags.canDodge = 1;
    obj->target = target;
    obj->touchFlags.hitMario = 0;
    obj->touchFlags.hitLuigi = 0;
}

static inline void enemy_set_attack(struct Actor *obj, const struct Attack *attack)
{
    s32 unset;

    unset = (attack->hitFlags & (ATTACK_HITS_AGAIN | ATTACK_HURTS)) ^ (ATTACK_HITS_AGAIN | ATTACK_HURTS);
    obj->touchFlags.hitOnce = (unset >> 5) & 1;
    obj->touchFlags.skipHurt = (unset >> 6) & 1;
    obj->attack = attack;
}

/* The objects attached to a part carry out the same attack. */
static inline void children_set_attack(struct Actor *child, const struct Attack *attack)
{
    for (; child != NULL; child = child->child)
    {
        if (child->flags.attached)
            child->attack = attack;
    }
}

/* Starts attack `index` of the enemy's template on `target`. Everything attached to the enemy and the
 * other parts of its ring do the attack's damage, too. */
void enemy_start_attack(struct Actor *obj, struct Actor *target, u32 index)
{
    struct EnemyAttack *attack;
    struct ActorPart *part;

    if (obj->mode.side != SIDE_ENEMY)
        return;

    enemy_attack_aim(obj, target);
    attack = &obj->part->template->attacks[index];

    enemy_set_attack(obj, &attack->attack);
    part = obj->part;
    if (part != NULL && (&part->body == obj || obj->flags.attached))
    {
        struct ActorPart *cur;

        children_set_attack(part->body.child, &attack->attack);
        cur = part->link;
        if (cur != NULL && cur != part)
        {
            do
            {
                cur->body.attack = &attack->attack;
                children_set_attack(cur->body.child, &attack->attack);
                cur = cur->link;
            } while (cur != part);
        }
    }

    enemy_attack_set_args(obj, attack, index);
    dodge_signs_show_attack(obj);
    load_attack_sprites(obj);
    obj->state = enemy_wait_attack;
}

/* The same for this object only: the rest of the enemy stays as it is. */
void enemy_start_attack_alone(struct Actor *obj, struct Actor *target, s32 index)
{
    struct EnemyAttack *attack;

    if (obj->mode.side != SIDE_ENEMY)
        return;

    enemy_attack_aim(obj, target);
    attack = &obj->part->template->attacks[index];
    enemy_set_attack(obj, &attack->attack);
    enemy_attack_set_args(obj, attack, index);
    load_attack_sprites(obj);

    obj->state = enemy_wait_attack;
}

/* Sets the step (stepX/Y/Z) to the direction (dx, dy, dh) scaled to length 0x200. */
static inline void set_step_toward(s16 *stepX, s16 *stepY, s16 *stepZ, s32 dx, s32 dy, s32 dh)
{
    s32 speed = FIXED(2);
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
    struct ActorPart *part = obj->part;

    set_step_toward(&obj->u.dx, &obj->dy, &obj->dh, part->homeX - obj->baseX, part->homeY - obj->baseY,
                    part->homeZ - obj->baseZ);
    if (obj->u.dx == 0 && obj->dy == 0 && obj->dh == 0)
    {
        PLAY_SPRITE(obj, REST_ACTION, OWN_SPRITE);
        obj->sprite->oam.flipX = 0;
        obj->handlers[CONTACT_BODY] = NULL;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
    else
    {
        if (obj->part->id == PART_ID_MARIO && SPRITE_ID(obj->sprite) != SPRITE_MARIO_WALK)
            PLAY_SPRITE(obj, ONLY_ACTION, SPRITE_MARIO_WALK);
        if (obj->part->id == PART_ID_LUIGI && SPRITE_ID(obj->sprite) != SPRITE_LUIGI_WALK)
            PLAY_SPRITE(obj, ONLY_ACTION, SPRITE_LUIGI_WALK);

        if (obj->u.dx < 0)
            obj->sprite->oam.flipX = 1;
        obj->state = actor_walk_home_step;
    }
}

/* One step home. It is there once a step no longer brings it closer (the distances are in 1/16 units, their
 * squares would overflow). */
void actor_walk_home_step(struct Actor *obj)
{
    struct ActorPart *part;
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

    obj->posX = obj->baseX + obj->u.dx;
    obj->posY = obj->baseY + obj->dy;
    nextH = obj->baseZ + obj->dh;
    obj->posZ = nextH;

    part = obj->part;
    targetX = part->homeX;
    nextDx = (obj->posX - targetX) / 16;
    targetY = part->homeY;
    nextDy = (obj->posY - targetY) / 16;
    targetH = part->homeZ;
    nextDh = (nextH - targetH) / 16;

    baseDx = (obj->baseX - targetX) / 16;
    baseDy = (obj->baseY - targetY) / 16;
    baseDh = (obj->baseZ - targetH) / 16;

    if (nextDx * nextDx + nextDy * nextDy + nextDh * nextDh >=
        baseDx * baseDx + baseDy * baseDy + baseDh * baseDh)
    {
        obj->posX = targetX;
        obj->posY = part->homeY;
        obj->posZ = part->homeZ;

        PLAY_SPRITE(obj, REST_ACTION, OWN_SPRITE);
        obj->sprite->oam.flipX = 0;
        obj->handlers[CONTACT_BODY] = NULL;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Takes an enemy out of the battle. Does nothing for heroes, for what is out already and while the part stays
 * up in spite of its last hit. Returns true when it is out. */
bool enemy_defeat(struct Actor *obj)
{
    struct ActorPart *part;

    if (obj->mode.side == SIDE_OUT)
        return false;
    if (obj->mode.side == SIDE_HERO)
        return false;

    part = obj->part;
    if (part == NULL)
        return false;
    if (part->battleFlags.staysUp)
        return false;

    obj->state = enemy_defeated_wait;
    obj->motionLeft = 0;
    late_task_add(enemy_defeat_land, part);
    part->battleFlags.goingDown = 1;
    part_release(obj->part);

    return true;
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
        if (gWorld->heroes[1] != NULL)
            luigi = OTHER_HERO_SLOT(obj->part);
        else
            luigi = NULL;
    }
    else
    {
        luigi = obj->part;
        if (gWorld->heroes[1] != NULL)
            mario = OTHER_HERO_SLOT(obj->part);
        else
            mario = NULL;
    }

    if (obj->part == mario)
    {
        if (luigi->body.mode.side == SIDE_HERO)
        {
            if (luigi->body.baseZ <= 0)
                actor_walk_home(&luigi->body);
            else if (gWorld->brosFlags.bothReturn)
                luigi->body.state = hero_drop_back;
        }
    }
    else if (mario->body.mode.side == SIDE_HERO)
    {
        if (mario->body.baseZ <= 0)
            actor_walk_home(&mario->body);
        else if (gWorld->brosFlags.bothReturn)
            mario->body.state = hero_drop_back;
    }

    gWorld->brosFlags.bothReturn = 0;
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

    follower = actor_spawn(obj->part, 0, BASE_PX(obj), 0, 1);
    header = &gLightShapePoints[row];
    follower->mode.noContact = 1;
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
    follower->sprite->oam.flipX = obj->sprite->oam.flipX;
    follower->flags.noShadow = 1;
    follower->attack = obj->attack;

    follow = hitbox_follow;
    follower->state = follow;
    contact_list_add_enemy(follower);
    follow(follower);
    follower->baseX = follower->posX;
    follower->baseY = follower->posY;
    follower->baseZ = follower->posZ;

    for (i = 0; i < 4; i++)
        obj->handlers[i] = follower->handlers[i];

    return follower;
}

/* Stays with the picture its actor shows; gone once the actor plays another action or no other attack object
 * is left. */
void hitbox_follow(struct Actor *obj)
{
    struct Sprite *pose = obj->child->sprite;
    struct Actor *cur;
    const s16 *offset;
    s32 anchorX;
    s32 x;
    const u8 *row;

    if (pose == NULL || pose->anim != obj->motionSpeed || pose->flags.hidden)
    {
        actor_release(obj);
        return;
    }

    cur = gWorld->layers;
    for (;;)
    {
        if (cur == NULL)
        {
            actor_release(obj);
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

    if (pose->oam.flipX)
        x = anchorX - PIXELS(offset[0]);
    else
        x = anchorX + PIXELS(offset[0]);

    obj->posX = x;
    obj->posY = obj->targetY + PIXELS(offset[1]);
    obj->posZ = obj->targetZ + PIXELS(offset[2]);
}

/* A hero goes home in three hops. */
void hero_hop_home(struct Actor *obj)
{
    s32 spriteId = gHeroPoseSprites[0][1][HURT_UPWARDS];
    s32 x;
    s32 y;

    if (obj->part->id == PART_ID_LUIGI)
        spriteId += 1;
    PLAY_SPRITE_LOOP(obj, ONLY_ACTION, spriteId);
    obj->work.hopHome.left = 3;
    x = DIV(TO_PIXELS(obj->part->homeX + obj->baseX * 2), 3);
    y = DIV(TO_PIXELS(obj->part->homeY + obj->baseY * 2), 3);
    path_set_end(obj, x, y, 0, FIXED(1));
    path_set_jump(obj, PIXELS(7), TO_PIXELS(obj->baseZ) + 24);
    obj->work.hopHome.left--;

    obj->state = hero_hop_home_step;
}

/* Each hop covers an equal part of the way that is left. */
void hero_hop_home_step(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        s32 jumpsLeft = obj->work.hopHome.left;

        if (jumpsLeft != 0)
        {
            s32 x = DIV(TO_PIXELS(obj->part->homeX + obj->baseX * (jumpsLeft - 1)), jumpsLeft);
            s32 y = DIV(TO_PIXELS(obj->part->homeY + obj->baseY * (jumpsLeft - 1)), jumpsLeft);

            path_set_end(obj, x, y, 0, FIXED(1));
            path_set_jump(obj, PIXELS(7), TO_PIXELS(obj->baseZ) + 20);
            obj->work.hopHome.left--;
        }
        else
        {
            obj->work.hopHome.left = 20;
            obj->state = hero_hop_home_wait;
        }
    }
}

/* Gets up and walks home. */
void hero_drop_back_walk(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *hero = obj->part;

        path_set_end(obj, HOME_PX(hero), FIXED(1));
        path_set_speed(obj, FIXED(4));
        PLAY_SPRITE(obj, ONLY_ACTION, (hero->id == PART_ID_MARIO) ? SPRITE_MARIO_WALK : SPRITE_LUIGI_WALK);
        obj->sprite->oam.flipX = 1;
        obj->sprite->flags.mode = ANIM_LOOP;
        obj->state = NULL;
        hero_finish_walk(obj);
    }
}

/* inlined copy of jump_contact_check (defined further down) */
static inline s32 query_contact_inline(struct Actor *obj, struct Actor *other, s32 face)
{
    if (face != FACE_TOP)
        return CONTACT_HITS;
    if (obj->mode.side == SIDE_ENEMY && obj->attack != NULL && (obj->attack->openFlags & ATTACK_OPEN) == 0)
        return CONTACT_HITS;

    play_sound(SE_STOMP, -1);
    if (other->part->id == PART_ID_MARIO)
        gWorld->attackKinds = MARIO_ATTACKS(ATTACK_KIND_JUMP);
    if (other->part->id == PART_ID_LUIGI)
        gWorld->attackKinds = LUIGI_ATTACKS(ATTACK_KIND_JUMP);

    return CONTACT_PARRIED;
}

/* found: whether actor is one of the objects attached to part */
#define FIND_PART_CHILD(found, part, actor)                           \
    {                                                                 \
        struct Actor *cur;                                            \
                                                                      \
        for (cur = (part)->body.child; cur != NULL; cur = cur->child) \
        {                                                             \
            if ((actor) == cur)                                       \
            {                                                         \
                found = true;                                         \
                break;                                                \
            }                                                         \
        }                                                             \
    }

/* Contact handler of an attack that can be jumped on: the enemy takes the counter hit and breaks off its
 * attack. */
s32 enemy_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 result = query_contact_inline(obj, partner, face);
    struct ActorPart *part;
    u8 found;

    if (result != 0)
        return result;

    result = bro_attack_hit(partner, obj, 0, 0,
                            partner->part->id == PART_ID_MARIO ? HIT_MARIO | HIT_COUNTER_JUMP
                                                               : HIT_LUIGI | HIT_COUNTER_JUMP);
    if (result > 0)
        return result;

    part = obj->part;
    if (part == NULL)
        return CONTACT_PARRIED;

    found = false;

    if (obj != &part->body)
    {
        FIND_PART_CHILD(found, part, obj);
        if (!found)
            return CONTACT_PARRIED;
    }

    obj->motionLeft = 0;

    if (gWorld->dodge == DODGE_JUMP)
    {
        obj->state = enemy_go_home_when_standing;
        return CONTACT_PARRIED;
    }

    obj->target = partner;
    shell_start_bouncing(obj);
    return CONTACT_IGNORED;
}

/* Whether a hero's hammer (partner) hits obj: only in the half circle in front of
 * it (else CONTACT_IGNORED). */
s32 hammer_contact_check(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 partnerX;
    s32 partnerH;
    s32 objX;
    s32 objH;
    s32 angle;
    s32 facing;

    if (partner != partner->part->body.child)
        return CONTACT_HITS;

    partnerX = TO_PIXELS(partner->posX);
    partnerH = TO_PIXELS(-partner->posZ);
    objX = TO_PIXELS(obj->posX);
    objH = TO_PIXELS(-obj->posZ);
    angle = arc_tan2(objX - partnerX, objH - partnerH);

    /* degrees (8.8) to a 16-bit binary angle */
    facing = DIV((-partner->work.swing.angle) << 8, 360) & 0xFFFF;
    if (partner->part->body.sprite->oam.flipX)
        angle = (angle + FULL_TURN / 2) & 0xFFFF;
    if (angle < facing)
        angle += 0xFFFF; /* FULL_TURN - 1 */
    if (angle - facing > FULL_TURN / 2)
        return CONTACT_IGNORED;

    play_sound(SE_HAMMER_HIT, -1);

    /* A bug: the hammer counts as a jump. */
    if (partner->part->id == PART_ID_MARIO)
        gWorld->attackKinds = MARIO_ATTACKS(ATTACK_KIND_JUMP);
    if (partner->part->id == PART_ID_LUIGI)
        gWorld->attackKinds = LUIGI_ATTACKS(ATTACK_KIND_JUMP);
    return CONTACT_PARRIED;
}

/* The sprite drawn in front of all others of an enemy that consists of several. */
struct Sprite *enemy_front_sprite(struct Actor *obj)
{
    struct Sprite *lowest = obj->sprite;
    struct Actor *child;
    struct ActorPart *head;
    struct ActorPart *part;

    for (child = obj->child; child != NULL; child = child->child)
    {
        if (child->flags.attached && child->sprite->depth < lowest->depth)
            lowest = child->sprite;
    }

    head = obj->part;
    part = head->link;
    if (part != NULL)
    {
        while (part != head)
        {
            if (part->body.sprite->depth < lowest->depth)
                lowest = part->body.sprite;

            child = part->body.child;
            for (; child != NULL; child = child->child)
            {
                if (child->flags.attached && child->sprite->depth < lowest->depth)
                    lowest = child->sprite;
            }

            part = part->link;
        }
    }

    return lowest;
}

/* Keeps the heroes in front of the sprite task->obj, the lower one on the screen before the other, until both
 * have finished what they do. */
void heroes_in_front_step(struct TaskNode *task)
{
    struct Sprite *sprite = task->obj;
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->mode.side == SIDE_HERO)
        mario->sprite->depth = sprite->depth - 2;
    if (luigi->mode.side == SIDE_HERO)
        luigi->sprite->depth = sprite->depth - 2;

    if (mario->mode.side == SIDE_HERO)
    {
        if (luigi->mode.side == SIDE_HERO)
        {
            s32 marioDepth = mario->drawGroup + mario->drawDepth;
            s32 luigiDepth = luigi->drawGroup + luigi->drawDepth;

            if (marioDepth < luigiDepth)
                luigi->sprite->depth++;
            else if (luigiDepth < marioDepth)
                mario->sprite->depth++;
            else if (mario->posY < luigi->posY)
                mario->sprite->depth++;
            else
                luigi->sprite->depth++;
        }

        if (mario->mode.side == SIDE_HERO && mario->state != NULL)
            return;
    }

    if (luigi->mode.side == SIDE_HERO && luigi->state != NULL)
        return;

    mario->drawGroup = 0;
    mario->drawDepth = 0;
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    mario->flags.ownDepth = 0;
    luigi->flags.ownDepth = 0;

    task->fn = NULL;
}

/* Gives the heroes their normal depth back once both have finished what they do. */
void heroes_in_front_end(struct TaskNode *task)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (marioPart->body.mode.side == SIDE_HERO && mario->state != NULL)
        return;
    if (luigiPart->body.mode.side == SIDE_HERO && luigi->state != NULL)
        return;

    marioPart->body.drawGroup = 0;
    marioPart->body.drawDepth = 0;
    luigiPart->body.drawGroup = 0;
    luigiPart->body.drawDepth = 0;
    marioPart->body.flags.ownDepth = 0;
    luigiPart->body.flags.ownDepth = 0;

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

        if (child->flags.attached)
            break;
    }

    if (single == 3)
        late_task_add(heroes_in_front_end, obj);
    else
        late_task_add(heroes_in_front_start, enemy_front_sprite(obj));
}

/* Routine of an attack that does nothing. */
s32 attack_routine_none(struct Actor *obj)
{
    obj->state = NULL;
    return 1;
}

/* Contact handler of an attack that can be hit back with the hammer. */
s32 enemy_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 result = hammer_contact_check(obj, partner, face);
    struct ActorPart *part;

    if (result != CONTACT_PARRIED)
        return result;

    result = bro_attack_hit(partner, obj, 0, 0,
                            partner->part->id == PART_ID_MARIO ? HIT_MARIO | HIT_COUNTER_HAMMER
                                                               : HIT_LUIGI | HIT_COUNTER_HAMMER);
    if (result > 0)
        return result;

    part = obj->part;
    if (part != NULL)
    {
        u8 found = false;

        if (obj != &part->body)
        {
            FIND_PART_CHILD(found, part, obj);
            if (!found)
                return CONTACT_PARRIED;
        }

        obj->motionLeft = 0;
        obj->state = enemy_go_home_when_standing;
    }

    return CONTACT_PARRIED;
}

/* Whether a hero comes down on obj while obj's attack can be jumped on. */
u32 jump_contact_check(struct Actor *obj, struct Actor *other, u32 face)
{
    if (face != FACE_TOP)
        return CONTACT_HITS;
    if (obj->mode.side == SIDE_ENEMY && obj->attack != NULL && (obj->attack->openFlags & ATTACK_OPEN) == 0)
        return CONTACT_HITS;

    play_sound(SE_STOMP, -1);
    if (other->part->id == PART_ID_MARIO)
        gWorld->attackKinds = MARIO_ATTACKS(ATTACK_KIND_JUMP);
    if (other->part->id == PART_ID_LUIGI)
        gWorld->attackKinds = LUIGI_ATTACKS(ATTACK_KIND_JUMP);

    return CONTACT_PARRIED;
}

/* The hero on top of the other falls off backwards and lands on the ground. */
void hero_drop_back(struct Actor *obj)
{
    path_set_end(obj, TO_PIXELS(obj->baseX) - 64, TO_PIXELS(obj->baseY), 0, FIXED(1));
    path_set_jump(obj, PIXELS(7), TO_PIXELS(obj->baseZ) + 24);
    PLAY_SPRITE(obj, ONLY_ACTION, gHeroPoseSprites[0][0][HURT_BACKWARDS] + ~obj->part->id);
    obj->sprite->flags.hold = 1;

    obj->state = hero_drop_back_land;
}

/* Stands up after the hops; a hero without HP is taken out of the battle instead. */
void hero_hop_home_wait(struct Actor *obj)
{
    if (obj->part->hp == 0)
    {
        obj->part->battleFlags.goingDown = 1;
        late_task_add(hero_ko_start, obj);
        obj->work.hopHome.left = 0;
        obj->state = hero_defeated_wait;
    }
    else
    {
        if (obj->work.hopHome.left > 0)
        {
            obj->work.hopHome.left--;
            return;
        }

        PLAY_SPRITE_LOOP(obj, HERO_STAND, OWN_SPRITE);
        obj->state = NULL;
    }
}

/* Jumps up and lands on the same spot. */
void hero_jump_in_place(struct Actor *obj, u32 peak, u32 speed)
{
    path_set_end(obj, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), 0, FIXED(1));
    path_set_jump(obj, speed, peak);
    obj->state = NULL;
    hero_jump(obj);
}

/* The bros run from the battle: both, or the one that carries the other. */
void bros_start_fleeing(void)
{
    if (gWorld->brosFlags.carrying)
        flee_carrying_start(&gWorld->active->body);
    else
        flee_start(&gWorld->active->body);
}

/* Takes a part out of the battle for good; the copy of its template is free again. */
void part_remove(struct ActorPart *obj)
{
    if (obj != NULL)
    {
        part_release(obj);
        part_leave_ring(obj);
        if (obj->slot <= 5)
            obj->template = NULL;
    }
}

/* Plays an action for obj->timer frames and then goes on to savedState. With a duration the action is
 * stretched to it and played once, else it is repeated. */
void actor_play_timed(struct Actor *obj, s32 action, s32 duration)
{
    struct Sprite *pose;

    PLAY(obj, action);
    pose = obj->sprite;

    if (duration != 0)
    {
        duration = DIV(duration << 4, obj->timer);
        if (duration <= 0)
            duration = 1;
        if (duration > 126)
            duration = 127;
        pose->animSpeed = duration;

        pose->flags.mode = ANIM_HOLD_LAST;
    }
    else
    {
        pose->flags.mode = ANIM_LOOP;
    }

    obj->state = actor_play_timed_wait;
}

/* Task of a defeated enemy, first frame. */
void enemy_defeat_land(struct TaskNode *task)
{
    struct ActorPart *part = task->obj;

    part->body.dh = 0;
    task->fn = enemy_defeat_effect;
}

void enemy_defeated_wait(struct Actor *obj)
{
}

/* Defeats all parts of an enemy, those that stay up in spite of their last hit when that ends. */
bool enemy_defeat_all_parts(struct Actor *obj)
{
    struct ActorPart *head = obj->part;
    struct ActorPart *cur;

    if (head->link != NULL)
    {
        for (cur = head->link;; cur = cur->link)
        {
            if (cur->battleFlags.staysUp)
                late_task_add(enemy_defeat_when_down, cur);
            else
                enemy_defeat(&cur->body);

            if (cur->link == head)
                break;
        }
    }

    if (head->battleFlags.staysUp)
        late_task_add(enemy_defeat_when_down, head);
    else
        enemy_defeat(obj);

    return true;
}

/* Slides back to its home position; that ends the attack. */
void enemy_go_home(struct Actor *obj)
{
    MOVE_HOME(obj, FIXED(8));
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
    struct ActorPart *part = obj->part;

    if (part != NULL && obj == &part->body && obj->sprite != NULL)
    {
        part->body.returnSprite = 0;
        PLAY_SPRITE(obj, REST_ACTION, OWN_SPRITE);
    }

    contact_list_remove(obj);
    obj->onEnd = NULL;
    obj->onHit = NULL;
    obj->state = NULL;
    obj->attack = NULL;
    obj->target = NULL;

    if (obj->mode.side == SIDE_HERO)
        battle_raise_events(BATTLE_EVENT_BRO_READY);
}

/* Runs the routine of the attack as soon as the battle is not busy. */
void enemy_wait_attack(struct Actor *obj)
{
    if (is_unpacking() == 0)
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
u32 actors_touch(struct Actor *obj, struct Actor *other)
{
    s32 selfIdx = 0;
    s32 otherIdx;
    s32 face;

    while (selfIdx >= 0)
    {
        selfIdx = actor_load_touch_box(obj, selfIdx);
        otherIdx = 0;
        while (otherIdx >= 0)
        {
            otherIdx = actor_load_touch_box(other, otherIdx);
            face = contact_face(obj, other);
            if (face != 0)
                return face;
        }
    }

    return 0;
}

/* The other hero, NULL when there is only one. */
struct ActorPart *other_hero(struct ActorPart *obj)
{
    if (gWorld->heroes[1] != NULL)
        return OTHER_HERO_SLOT(obj);
    return NULL;
}

/* The other hero when it can still act, else NULL. For an enemy's part: Mario, or whoever leads. */
struct ActorPart *other_active_hero(struct ActorPart *rec)
{
    struct ActorPart *cand = gWorld->heroes[0];

    if (cand == rec)
        cand = gWorld->heroes[1];
    if (cand != NULL && cand->body.mode.side == SIDE_HERO)
        return cand;
    return NULL;
}

/* Height of the top of the actor's sprite as it is scaled at the moment (8.8). */
s32 actor_top_z(struct Actor *obj)
{
    s32 height = obj->part->setup->ofsZ;

    if (obj->sprite != NULL)
        height = (height * obj->sprite->scaleY * obj->sprite->stretchY) / 256;
    else
        height <<= 8;

    height += obj->posZ;
    return height;
}

void actor_carry_other_hero(struct Actor *obj)
{
    struct Actor *body = &other_active_hero(obj->part)->body;

    body->posX = obj->posX;
    body->posY = obj->posY;
    body->posZ = obj->posZ;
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
        obj->progress--;
    value = obj->progress;
    done = 1;

    if (value != 0)
        done = 0;
    return done;
}

bool actor_progress_done(struct Actor *obj)
{
    if (obj->progress != 0)
        return false;
    return true;
}

/* Speed of a glide (glide_step_to_base) that covers `speed` a frame of the way (dx, dy, dh). */
void actor_set_glide_speed(struct Actor *obj, s32 speed)
{
    s32 len = SQRT(obj->u.dx * obj->u.dx + obj->dy * obj->dy + obj->dh * obj->dh);

    obj->motionSpeed = DIV(speed << 12, len);
}

/* Speed of a glide that takes `frames` frames. */
void actor_set_glide_frames(struct Actor *obj, s32 frames)
{
    obj->motionSpeed = DIV(PATH_END, frames);
}

/* One frame of a fall: returns 1 once it has landed on `ground`. */
bool actor_fall_step(struct Actor *obj)
{
    obj->arcHeight += obj->dhStep;
    obj->posZ = obj->baseZ + obj->arcHeight;
    if (obj->ground < obj->posZ)
        return false;

    obj->posZ = obj->ground;
    obj->dhStep = 0;
    return true;
}

/* Height on a jump's curve at `fraction` (PATH_END: the end) of the way. span and offset are the square roots
 * of the fall and rise around its top; a negative offset turns the curve upside down. */
s32 parabola_height(s32 fraction, s32 span, s32 offset, s32 baseHeight)
{
    if (offset < 0)
    {
        s32 rest = span * (PATH_END - fraction) / PATH_END - offset;
        s32 top = span - offset;

        return baseHeight - offset * offset / 256 - top * top / 256 + rest * rest / 256;
    }
    else
    {
        s32 rest = span * fraction / PATH_END - offset;

        return baseHeight - rest * rest / 256;
    }
}

/* Works out the curve of a jump from height lo to height hi over the peak v: outA gets the square roots of
 * fall and rise added up, outB that of the rise, both negative for a curve that hangs through. Returns the
 * peak in pixels, at least the higher end. */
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

    return v / 256;
}

/* Frames until something with this speed and acceleration has moved by `distance` (the later root of the
 * quadratic equation). */
s32 fall_frames(s32 speed, s32 accel, s32 distance)
{
    s32 halfB = (speed << 1) + accel;
    u32 root = SQRT(halfB * halfB + ((distance * accel) << 3));
    s32 numer = -root - halfB;

    return DIV(numer, accel << 1);
}

s32 actor_fall_frames(struct Actor *obj)
{
    return fall_frames(obj->dh, obj->dhStep, obj->ground - obj->baseZ);
}

/* Sets the velocity to `speed` in the direction (dx, dy, dh); returns the distance / 4. The distances are
 * taken / 4 so that their squares don't overflow. */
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

    if (marioPart->body.mode.side == SIDE_HERO)
        marioPart->body.flags.ownDepth = 1;
    if (luigiPart->body.mode.side == SIDE_HERO)
        luigiPart->body.flags.ownDepth = 1;
    task->fn = heroes_in_front_step;
}

void hero_drop_back_land(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        play_sound(SE_FALL_FLAT, -1);
        obj->sprite->flags.hold = 0;
        effect_spawn_at(EFFECT_FALL_FLAT, BASE_PX(obj), obj);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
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
        obj->sprite->animSpeed = ANIM_SPEED(1);
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Second frame: the enemy bursts. */
void enemy_defeat_effect(struct TaskNode *task)
{
    struct ActorPart *part = task->obj;

    if (part->setup->defeatEffect != 0)
    {
        effect_spawn_at(part->setup->defeatEffect, TO_PIXELS(part->body.baseX), TO_PIXELS(part->body.baseY),
                        TO_PIXELS(part->body.baseZ), &part->body);
    }

    part->body.state = NULL;
    task->fn = NULL;
}

/* Task: waits until the part no longer stays up, then defeats it. */
void enemy_defeat_when_down(struct TaskNode *task)
{
    struct ActorPart *part = task->obj;

    if (!part->battleFlags.staysUp)
    {
        enemy_defeat(&part->body);
        task->fn = NULL;
    }
}

void enemy_go_home_wait(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->onEnd != NULL)
            obj->onEnd(obj);
        obj->attack = NULL;
    }
}

void hero_jump_wait_landing(struct Actor *obj)
{
    path_step(obj);
    if (obj->flags.arrived)
    {
        if (ACTOR_ACTIVE(obj))
        {
            HERO_SET_ACTION(obj, HERO_LAND);
            obj->sprite->flags.mode = ANIM_HOLD_LAST;
        }

        obj->state = hero_jump_landed;
    }
}

/* One step along the path from PATH_ENDS()->from to ->to, straight or, with arcBend set, on a jump's curve.
 * Returns false at the end. */
bool path_step(struct Actor *obj)
{
    s32 progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 256;
    s32 height;

    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress < PATH_END && obj->motionStart != 0)
    {
        obj->posX = (PATH_TO(obj->targetX) * progress + PATH_FROM(obj->targetX) * (PATH_END - progress)) / 64;
        obj->posY = (PATH_TO(obj->targetY) * progress + PATH_FROM(obj->targetY) * (PATH_END - progress)) / 64;

        if (obj->arcBend == 0)
        {
            height =
                (PATH_TO(obj->targetZ) * progress + PATH_FROM(obj->targetZ) * (PATH_END - progress)) / 64;
        }
        else
        {
            height = parabola_height(progress, obj->dhStep, obj->arcBend, PIXELS(obj->arcHeight));
        }

        obj->posZ = height;
        return true;
    }

    obj->posX = PIXELS(PATH_ENDS(obj->targetX)->to);
    obj->posY = PIXELS(PATH_ENDS(obj->targetY)->to);
    obj->posZ = PIXELS(PATH_ENDS(obj->targetZ)->to);
    obj->flags.arrived = 1;

    return false;
}

/* The same for a jump that may end above the ground: past the end of the path the actor goes on falling. */
bool path_jump_step(struct Actor *obj)
{
    s32 progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 256;

    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress < PATH_END)
    {
        obj->posX = (PATH_TO(obj->targetX) * progress + PATH_FROM(obj->targetX) * (PATH_END - progress)) / 64;
        obj->posY = (PATH_TO(obj->targetY) * progress + PATH_FROM(obj->targetY) * (PATH_END - progress)) / 64;
        obj->posZ = parabola_height(progress, obj->dhStep, obj->arcBend, PIXELS(obj->arcHeight));
        return true;
    }

    obj->posX = PIXELS(PATH_ENDS(obj->targetX)->to);
    obj->posY = PIXELS(PATH_ENDS(obj->targetY)->to);

    obj->posZ = parabola_height(progress, obj->dhStep, obj->arcBend, PIXELS(obj->arcHeight));
    if (obj->posZ < 0)
    {
        /* landed */
        obj->posX = PIXELS(PATH_ENDS(obj->targetX)->to);
        obj->posY = PIXELS(PATH_ENDS(obj->targetY)->to);
        obj->posZ = 0;
        obj->flags.arrived = 1;
        return false;
    }

    obj->flags.arrived = 0;
    return true;
}

/* The same with a changing speed: the way covered is arcBend * p^2 + dhStep * p (path_set_accel). */
bool path_accel_step(struct Actor *obj)
{
    s32 p = obj->progress + (obj->motionStart * obj->motionSpeed) / 256;

    obj->timer = obj->progress;
    obj->progress = p;

    if (p < PATH_END && obj->motionStart != 0)
    {
        s32 quadWeight = obj->arcBend;
        s32 linWeight = obj->dhStep;
        s32 dist = ((quadWeight * p) / 256 * p) / 64 + linWeight * p;
        s32 dx = PATH_TO(obj->targetX) - PATH_FROM(obj->targetX);
        s32 dy = PATH_TO(obj->targetY) - PATH_FROM(obj->targetY);
        s32 dh = PATH_TO(obj->targetZ) - PATH_FROM(obj->targetZ);

        obj->posX = PIXELS(PATH_FROM(obj->targetX)) + (dx * dist) / PATH_END;
        obj->posY = PIXELS(PATH_FROM(obj->targetY)) + (dy * dist) / PATH_END;
        obj->posZ = PIXELS(PATH_FROM(obj->targetZ)) + (dh * dist) / PATH_END;
        return true;
    }

    obj->posX = PIXELS(PATH_ENDS(obj->targetX)->to);
    obj->posY = PIXELS(PATH_ENDS(obj->targetY)->to);
    obj->posZ = PIXELS(PATH_ENDS(obj->targetZ)->to);
    obj->flags.arrived = 1;

    return false;
}

/* A straight path whose end is at progress 0x800. The actor isn't put on the end point. */
bool path_coarse_step(struct Actor *obj)
{
    s32 progress = obj->progress + ((obj->motionStart * obj->motionSpeed) / 2048);

    obj->timer = obj->progress;
    obj->progress = progress;

    obj->posX = (PATH_TO(obj->targetX) * progress + PATH_FROM(obj->targetX) * (PATH_END / 8 - progress)) / 8;

    obj->posY = (PATH_TO(obj->targetY) * progress + PATH_FROM(obj->targetY) * (PATH_END / 8 - progress)) / 8;

    obj->posZ = (PATH_TO(obj->targetZ) * progress + PATH_FROM(obj->targetZ) * (PATH_END / 8 - progress)) / 8;

    if (progress < PATH_END / 8)
        return true;
    return false;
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
        rate = PATH_END;

    if (rate > PATH_END)
        rate = PATH_END;
    obj->motionStart = rate;
    obj->flags.arrived = 0;
}

/* length = how far a target (PATH_BETWEEN) is from its start */
#define PATH_LENGTH(length, target) \
    {                               \
        s32 ends = target;          \
        s32 to = PATH_TO(ends);     \
        s16 from = PATH_FROM(ends); \
        length = to - from;         \
    }

/* Works out the curve of a jump to the height arcHeight and the progress per frame at `speed`,
 * measured along the ground and over the peak. */
void path_set_jump_speed(struct Actor *obj, u32 speed)
{
    s32 outA;
    s32 outB;
    s32 dx;
    s32 dy;
    s32 sum;
    s32 root;
    struct PathEnds *th = PATH_ENDS(obj->targetZ);
    s32 lo = PIXELS(th->from);
    s32 hi = PIXELS(th->to);
    s32 step = obj->arcHeight;
    u32 clamped = arc_through_peak(&outA, &outB, lo, hi, PIXELS(step));

    obj->arcHeight = clamped;
    step = (s16)clamped;
    PATH_LENGTH(dx, obj->targetX);
    PATH_LENGTH(dy, obj->targetY);
    sum = DIV(((outA * (step - th->from)) / 64) * outA, outB * (outB / 64));
    root = SQRT(dx * dx + dy * dy + sum * sum);

    obj->motionStart = root != 0 ? DIV((speed << 6) + root / 2, root) : PATH_END;
    obj->flags.arrived = 0;
    obj->dhStep = outA;
    obj->arcBend = outB;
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

    obj->arcBend = DIV((gain = endSpeed - startSpeed) << 8, endSpeed + startSpeed);
    obj->dhStep = DIV(startSpeed << 9, endSpeed + startSpeed);

    if (accel != 0)
    {
        /* frames = gain / accel */
        if (gain != 0)
            step = DIV((accel << 14) + gain / 2, gain);
        else
            step = PATH_END;
    }
    else
    {
        /* frames = distance / speed */
        if (dist != 0)
            step = DIV((startSpeed << 6) + dist / 2, dist);
        else
            step = PATH_END;
    }

    if (step > PATH_FASTEST)
        step = PATH_FASTEST;
    obj->motionStart = step;
    obj->flags.arrived = 0;
}

/* Makes the path take `frames` frames. */
void path_set_frames(struct Actor *obj, s32 frames)
{
    if (frames != 0)
    {
        obj->progress = 0;
        obj->motionSpeed = FIXED(1);
        obj->motionStart = DIV(frames / 2 + PATH_END, frames);
    }
}

/* Advances only the progress; returns 0 at the end. */
bool path_advance(struct Actor *obj)
{
    obj->progress += obj->motionStart * obj->motionSpeed / 256;
    if (obj->progress < PATH_END)
        return true;
    return false;
}

/* Makes the path a jump up to the height `peak` (pixels), at `speed` (24.8 pixels a frame). */
void path_set_jump(struct Actor *obj, s32 speed, s32 peak)
{
    obj->arcHeight = peak;
    path_set_jump_speed(obj, speed);
}

/* Sets a path from the current position to (toX, toY, toH), in pixels. */
void path_set_end(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed)
{
    obj->targetX = PATH_BETWEEN(TO_PIXELS(obj->baseX), toX);
    obj->targetY = PATH_BETWEEN(TO_PIXELS(obj->baseY), toY);
    obj->targetZ = PATH_BETWEEN(TO_PIXELS(obj->baseZ), toH);
    obj->arcBend = 0;
    obj->progress = 0;

    if (speed > 0)
        obj->motionSpeed = speed;
}

/* Advances only the progress; returns 0 and marks the move as done at the end. */
bool path_advance_flagged(struct Actor *obj)
{
    s32 next = obj->progress + (obj->motionStart * obj->motionSpeed) / 256;

    obj->timer = obj->progress;
    obj->progress = next;
    if (next < PATH_END)
        return true;

    obj->flags.arrived = 1;
    return false;
}

/* A hero whose move along a path is done stands, and the state it had before comes back. */
#define HERO_STAND_WHEN_DONE(obj)                         \
    {                                                     \
        if ((obj)->flags.arrived)                         \
        {                                                 \
            if (ACTOR_ACTIVE(obj))                        \
            {                                             \
                PLAY_SPRITE(obj, HERO_STAND, OWN_SPRITE); \
                (obj)->sprite->oam.flipX = 0;             \
                (obj)->sprite->flags.mode = ANIM_LOOP;    \
            }                                             \
                                                          \
            (obj)->state = (obj)->savedState;             \
            (obj)->savedState = NULL;                     \
        }                                                 \
    }

void hero_jump_landed(struct Actor *obj)
{
    HERO_STAND_WHEN_DONE(obj);
}

/* A hero jumps along its path; the state it has comes back after the landing. */
void hero_jump(struct Actor *obj)
{
    if (ACTOR_ACTIVE(obj))
    {
        HERO_SET_ACTION(obj, HERO_JUMP);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    obj->state = hero_jump_wait_landing;
}

/* The same with a crouch before it. */
void hero_crouch_and_jump(struct Actor *obj)
{
    if (ACTOR_ACTIVE(obj))
    {
        HERO_SET_ACTION(obj, HERO_WIND_UP);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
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
    if (obj->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(obj))
        {
            HERO_SET_ACTION(obj, HERO_FALL);
            obj->sprite->flags.mode = ANIM_HOLD_LAST;
        }

        obj->state = hero_jump_wait_landing;
    }
}

void actor_finish_path_wait(struct Actor *obj)
{
    path_step(obj);
    if (obj->flags.arrived)
    {
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

void hero_finish_walk_wait(struct Actor *obj)
{
    path_step(obj);
    HERO_STAND_WHEN_DONE(obj);
}
