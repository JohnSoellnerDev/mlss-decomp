/* Attacks of the Goomba, Fighter Fly, Beanie, Rex, Bill Blaster and Dry Bones. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/goomba_and_others.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "math/motion.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum GoombaAction
{
    GOOMBA_WALKS = 2,
    GOOMBA_THREATENS = 6, /* opens its mouth */
    GOOMBA_CHARGES = 7
};

enum FighterFlyAction
{
    FIGHTER_FLY_FLIES_HOME = 2,
    FIGHTER_FLY_HOPS = 3,
    FIGHTER_FLY_WAITS = 4
};

enum BillBlasterAction
{
    BILL_BLASTER_SWELLS = 2,
    BILL_BLASTER_FIRES = 3
};

enum BulletBillAction
{
    BULLET_BILL_IS_HIT = 1
};

enum DryBonesAction
{
    DRY_BONES_WALKS = 2,
    DRY_BONES_AIMS_AT_MARIO = 3, /* turns its head */
    DRY_BONES_AIMS_AT_LUIGI = 4, /* holds its head up behind it */
    DRY_BONES_HEADLESS = 5,
    DRY_BONES_CATCHES_HEAD = 6,
    DRY_BONES_THROWS_AT_MARIO = 7,
    DRY_BONES_THROWS_AT_LUIGI = 8
};

enum RexAction
{
    REX_WALKS = 2,
    REX_WINDS_UP = 3,
    REX_CHARGES = 4
};

#define ENEMY_WALKS 2 /* of nearly every enemy */

enum GoombaAndOthersSprite
{
    SPRITE_BULLET_BILL = 0x4004,
    SPRITE_FIRST_DRY_BONES_HEAD_AT_MARIO = 0x405F,
    SPRITE_FIRST_DRY_BONES_HEAD_AT_LUIGI = 0x4060
};

#define FIRST_DRY_BONES 16 /* ActorPart.id of the first of the two kinds */

#define EFFECT_BILL_BLASTER_FIRES 0xBDA /* smoke, and the map shakes */

/* Has this frame's step brought obj closer to the home of goal? */
static inline s32 came_closer(const struct Actor *obj, const struct ActorPart *goal)
{
    s32 posDX = (obj->posX - goal->homeX) / 0x10;
    s32 posDY = (obj->posY - goal->homeY) / 0x10;
    s32 posDH = (obj->posZ - goal->homeZ) / 0x10;
    s32 baseDX = (obj->baseX - goal->homeX) / 0x10;
    s32 baseDY = (obj->baseY - goal->homeY) / 0x10;
    s32 baseDH = (obj->baseZ - goal->homeZ) / 0x10;

    return posDX * posDX + posDY * posDY + posDH * posDH <
           baseDX * baseDX + baseDY * baseDY + baseDH * baseDH;
}

/* Turns back once it no longer comes closer to the target. */
void attack_ram_fly(struct Actor *obj)
{
    struct Actor *target = obj->target;

    apply_velocity(obj);
    if (!came_closer(obj, target->part))
    {
        struct ActorPart *part = obj->part;

        set_velocity_3d(&obj->u.dx, &obj->dy, &obj->dh, part->homeX - obj->baseX, part->homeY - obj->baseY,
                        part->homeZ - obj->baseZ, 0x500);
        obj->state = attack_ram_return;
    }
}

static inline bool part_came_closer(const struct ActorPart *part)
{
    s32 posDX = (part->body.posX - part->homeX) / 0x10;
    s32 posDY = (part->body.posY - part->homeY) / 0x10;
    s32 posDH = (part->body.posZ - part->homeZ) / 0x10;
    s32 baseDX = (part->body.baseX - part->homeX) / 0x10;
    s32 baseDY = (part->body.baseY - part->homeY) / 0x10;
    s32 baseDH = (part->body.baseZ - part->homeZ) / 0x10;

    return posDX * posDX + posDY * posDY + posDH * posDH <
           baseDX * baseDX + baseDY * baseDY + baseDH * baseDH;
}

void attack_ram_return(struct Actor *obj)
{
    struct ActorPart *part = obj->part;

    apply_velocity(obj);
    if (!part_came_closer(part))
    {
        obj->posX = part->homeX;
        obj->posY = part->homeY;
        obj->posZ = part->homeZ;
        actor_end_attack(obj);
    }
}

void goomba_charge_run(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX, target->part->homeY, obj->baseZ, 0x200);
    obj->timer = obj->work.args.delay;
    contact_list_add_enemy(obj);
    PLAY_LOOP(obj, GOOMBA_CHARGES);
    sound_stop_song(SE_ENEMY_RUN);
    play_sound(SE_ENEMY_STRIKE, -1);
    obj->state = goomba_charge_back_off;
}

/* A little after it has run into the hero, it steps back 48 pixels and goes home. */
void goomba_charge_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        MOVE_TO(obj, obj->baseX + PIXELS(48), obj->baseY, obj->baseZ, 0x400);
        PLAY_LOOP(obj, GOOMBA_WALKS);
        obj->state = enemy_go_home_when_there;
    }
}

/* Fires a Bullet Bill that carries the attack from here on. */
void bill_blaster_fire_shoot(struct Actor *obj)
{
    struct Actor *child;

    child = actor_spawn(obj->part, SPRITE_BULLET_BILL, TO_PIXELS(obj->baseX) - 32, TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ) + 14, obj->sprite->oam.flipX, 1);
    obj->child = child;
    obj_child_flags(obj, child, 1);
    child->state = bullet_bill_start;
    SEND_SHOT(child, obj);
    child->handlers[CONTACT_JUMP] = bullet_bill_hit_by_jump;
    child->handlers[CONTACT_HAMMER] = bullet_bill_hit_by_hammer;
    child->u.dx = -ONE_PIXEL;
    child->timer = 0;
    pass_work(child, obj);
    child->drawGroup = 0xFF;
    effect_spawn_at(EFFECT_BILL_BLASTER_FIRES, BASE_PX(obj), obj);
    sprite_set_action(obj, BILL_BLASTER_FIRES, 0, 0);
    obj->attack = NULL;
    obj->state = bill_blaster_fire_end;
}

void beanie_rush_run(struct Actor *obj)
{
    struct Actor *target = obj->target;

    obj->state = beanie_rush_back_off;
    MOVE_TO(obj, target->part->homeX, target->part->homeY, obj->baseZ, PIXELS(obj->work.args.speed));
    obj->timer = 16;
    PLAY_LOOP(obj, BEANIE_RUNS);
    obj->state = beanie_rush_back_off;
}

void beanie_rush_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        contact_list_remove(obj);
        MOVE_TO(obj, obj->baseX + PIXELS(40), obj->baseY, obj->baseZ, 0x400);
        PLAY_LOOP(obj, BEANIE_WALKS);
        obj->state = enemy_go_home_when_there;
    }
}

/* Jumps back before it has reached the hero. */
void beanie_feint_hop_back(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct Actor *target = obj->target;

        obj->targetX = target->part->homeX + PIXELS(48);
        obj->targetY = target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->flags.absTarget = 1;
        obj->motionSpeed = 0;
        obj->motionStart = obj->work.args.x;
        start_motion(obj);
        obj->dh = PIXELS(3);
        sprite_set_action(obj, BEANIE_SOMERSAULTS, 0, 0);
        sound_stop_song(SE_ENEMY_RUN);
        play_sound(SE_ENEMY_HOP, -1);
        obj->state = beanie_feint_run;
    }
}

/* Lands and runs again, all the way this time. */
void beanie_feint_run(struct Actor *obj)
{
    struct ActorPart *part = obj->part;

    obj->dh -= 0x5E;
    obj->posZ += obj->dh;
    if (obj->posZ < part->homeZ)
        obj->posZ = part->homeZ;
    if (obj->motionLeft == 0)
    {
        struct Actor *target = obj->target;

        obj->dh = 0;
        obj->posZ = obj->part->homeZ;
        obj->targetX = target->part->homeX;
        obj->targetY = target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->flags.absTarget = 1;
        obj->motionSpeed = PIXELS(obj->work.args.speed);
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, BEANIE_RUNS, 0, 0);
        play_sound(SE_ENEMY_RUN, -1);
        obj->state = beanie_feint_back_off;
    }
}

void beanie_feint_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        sound_stop_song(SE_ENEMY_RUN);
        MOVE_TO(obj, obj->baseX + PIXELS(56), obj->baseY, obj->baseZ, 0x400);
        PLAY_LOOP(obj, BEANIE_WALKS);
        obj->state = enemy_go_home_when_there;
    }
}

/* Goes to a place in front of the two heroes, or of the only one. */
void dry_bones_throw_approach(struct Actor *obj)
{
    AIM_BEFORE_HEROES(obj, obj->work.args.x);
    START_MOVE(obj, 0x600);
    sprite_set_action(obj, DRY_BONES_WALKS, 0, 0);
    obj->state = dry_bones_throw_wind_up;
}

/* The sprite of the thrown head; each kind of Dry Bones has one for either hero. */
static inline u16 dry_bones_head_sprite(struct Actor *obj)
{
    return obj->part->id == FIRST_DRY_BONES
               ? (obj->target->part->id == PART_ID_MARIO ? SPRITE_FIRST_DRY_BONES_HEAD_AT_MARIO
                                                         : SPRITE_FIRST_DRY_BONES_HEAD_AT_LUIGI)
               : (obj->target->part->id == PART_ID_MARIO ? SPRITE_DRY_BONES_HEAD_AT_MARIO
                                                         : SPRITE_DRY_BONES_HEAD_AT_LUIGI);
}

/* Throws its head. It slows down so that it turns around just behind the hero. */
void dry_bones_throw_release(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        child = actor_spawn(obj->part, dry_bones_head_sprite(obj), TO_PIXELS(obj->baseX) - 10,
                            TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ) + 13, obj->sprite->oam.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 1);
        child->state = dry_bones_head_fly;
        child->onEnd = actor_end_attack;
        child->onHit = dry_bones_head_knocked_back;
        child->attack = obj->attack;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_JUMP] = dry_bones_head_hit_by_jump;
        child->handlers[CONTACT_HAMMER] = dry_bones_head_hit_by_hammer;
        pass_work(child, obj);
        child->target = obj->target;
        THROW_AND_RETURN(child, obj->work.toss.speed);
        play_sound(SE_THROW_RELEASE, -1);
        sprite_set_action(obj, DRY_BONES_HEADLESS, 0, 0);
        obj->attack = NULL;
        obj->state = NULL;
        obj->onEnd = NULL;
    }
}

/* Flies out and back; the body puts it on again. */
void dry_bones_head_fly(struct Actor *obj)
{
    DRY_BONES_HEAD_FLY(obj, DRY_BONES_CATCHES_HEAD, dry_bones_throw_end);
}

/* Hitting the head hurts the Dry Bones itself. */
s32 dry_bones_head_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face)
{
    s32 contact = jump_contact_check(obj, other, face);

    if (contact == CONTACT_PARRIED)
    {
        s32 damage = counter_damage(other, obj, other->part->damageScale);

        hit_apply(other, obj, damage, 0, TO_PIXELS(other->posX), TO_PIXELS(other->posZ), 0);
        dry_bones_head_knocked_back(obj);
        obj->timer = 8;
    }
    return contact;
}

s32 dry_bones_head_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face)
{
    s32 contact = hammer_contact_check(obj, other, face);

    if (contact == CONTACT_PARRIED)
    {
        s32 damage = counter_damage(other, obj, other->part->damageScale);

        hit_apply(other, obj, damage, 0, TO_PIXELS(other->posX), TO_PIXELS(other->posZ), 0);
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
    else if (obj->sprite->anim == DRY_BONES_HEAD_SPINS)
    {
        struct ActorPart *part = obj->part;

        MOVE_TO(obj, part->body.baseX - PIXELS(10), part->body.baseY, part->body.baseZ + PIXELS(13), 0x400);
        obj->dy = part->body.baseZ + 0x680;
        obj->dh = 0;
        obj->state = dry_bones_head_return;
    }
}

void rex_charge_run(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX, target->part->homeY, obj->baseZ, 0x200);
    obj->timer = 10;
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = rex_touch;
    obj->handlers[CONTACT_JUMP] = rex_hit_by_jump;
    obj->handlers[CONTACT_HAMMER] = rex_hit_by_hammer;
    PLAY_LOOP(obj, REX_CHARGES);
    obj->state = rex_charge_back_off;
}

void rex_charge_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        contact_list_remove(obj);
        MOVE_TO(obj, obj->baseX + PIXELS(52), obj->baseY, obj->baseZ, 0x400);
        PLAY_LOOP(obj, REX_WALKS);
        obj->state = enemy_go_home_when_there;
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
        sprite_set_action(obj, FIGHTER_FLY_WAITS, 0, 0);
        obj->timer = 32;
        obj->stayHops = 0;
        obj->state = fighter_fly_hop_halfway;
    }
}

/* Hops in place while stayHops is below 0 (which it never is: it starts at 0), then half the way to the hero. */
void fighter_fly_hop_halfway(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, FIGHTER_FLY_HOPS, 0, 0);
        if (obj->stayHops < 0)
        {
            /* small hop in place, 4 px high */
            obj->dh = 0x80;
            obj->dhStep = stop_accel(0x80, PIXELS(4));
            obj->state = fighter_fly_hop_in_place;
            play_sound(SE_ENEMY_FLAP, -1);
        }
        else
        {
            struct Actor *target;

            contact_list_add_enemy(obj);
            target = obj->target;
            obj->targetX = (target->part->homeX + obj->baseX) / 2 + ONE_PIXEL;
            obj->targetY = (target->part->homeY + obj->baseY) / 2;
            obj->targetZ = (target->part->homeZ + obj->baseZ) / 2;
            obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                        obj->targetY - obj->baseY, obj->targetZ - obj->baseZ, PIXELS(4),
                                        0x200, 0x100, NULL);
            play_sound(SE_ENEMY_FLAP, -1);
            obj->state = fighter_fly_hop_halfway_fly;
        }
    }
}

/* One frame of a hop to the target; the Fighter Fly waits there for some frames. */
#define FIGHTER_FLY_FALL(obj, frames, next)                  \
    {                                                        \
        (obj)->dh += (obj)->dhStep;                          \
        add_velocity(obj);                                   \
        if ((obj)->targetZ >= (obj)->posZ)                   \
        {                                                    \
            sprite_set_action(obj, FIGHTER_FLY_WAITS, 0, 0); \
            (obj)->posX = (obj)->targetX;                    \
            (obj)->posY = (obj)->targetY;                    \
            (obj)->posZ = (obj)->targetZ;                    \
            (obj)->timer = frames;                           \
            (obj)->state = next;                             \
        }                                                    \
    }

void fighter_fly_hop_halfway_fly(struct Actor *obj)
{
    FIGHTER_FLY_FALL(obj, 32, fighter_fly_hop_at_hero);
}

/* The last hop goes at the hero. */
void fighter_fly_hop_at_hero(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        struct Actor *target;

        sprite_set_action(obj, FIGHTER_FLY_HOPS, 0, 0);
        target = obj->target;
        obj->targetX = target->part->homeX + PIXELS(2);
        obj->targetY = target->part->homeY;
        obj->targetZ = target->part->homeZ;
        obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                    obj->targetY - obj->baseY, obj->targetZ - obj->baseZ, PIXELS(4), 0x200,
                                    0x100, NULL);
        play_sound(SE_ENEMY_FLAP, -1);
        obj->state = fighter_fly_hop_at_hero_fly;
    }
}

void fighter_fly_hop_at_hero_fly(struct Actor *obj)
{
    FIGHTER_FLY_FALL(obj, 10, fighter_fly_hop_end);
}

void fighter_fly_hop_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        PLAY_LOOP(obj, FIGHTER_FLY_FLIES_HOME);
        obj->state = enemy_go_home_when_there;
    }
}

void fighter_fly_hop_in_place(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posZ += obj->dh;
    if (obj->targetZ >= obj->posZ)
    {
        sprite_set_action(obj, FIGHTER_FLY_WAITS, 0, 0);
        obj->posZ = obj->targetZ;
        obj->stayHops++;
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

s32 rex_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_CHARGE);
    return enemy_hit_by_hammer(obj, partner, face);
}

s32 rex_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_CHARGE);
    return enemy_hit_by_jump(obj, partner, face);
}

s32 rex_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_CHARGE);
    return enemy_attack_hit(obj, partner, face);
}

/* The Rex's attack: walks up to the hero and charges. */
s32 rex_charge(struct Actor *obj)
{
    obj->state = rex_charge_approach;
    return 1;
}

/* The head lands on the body, which goes on with the attack's end, or falls apart when the hit has defeated
 * it. */
void dry_bones_head_return(struct Actor *obj)
{
    obj->dh += (obj->dy - obj->baseZ) / 8;
    obj->posZ += obj->dh;
    if (obj->motionLeft == 0)
    {
        DRY_BONES_CATCH_HEAD(obj, DRY_BONES_CATCHES_HEAD, dry_bones_throw_end);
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
    if (obj->sprite->flags.animDone)
        obj->state = enemy_go_home_when_there;
}

/* The action tells who it throws at. */
void dry_bones_throw_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct Actor *target = obj->target;

        PLAY_THEN(obj, DRY_BONES_AIMS_AT_MARIO + PART_ID_MARIO - target->part->id, obj->work.args.speed,
                  dry_bones_throw_swing);
        play_sound(SE_LIFT_OFF, -1);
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

s32 bullet_bill_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face)
{
    u32 missed = hammer_contact_check(obj, other, face);

    if (missed == CONTACT_PARRIED)
    {
        obj->state = bullet_bill_fall;
        obj->u.dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        sprite_set_action(obj, BULLET_BILL_IS_HIT, 0, 0);
    }
    return missed;
}

s32 bullet_bill_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face)
{
    u32 contact = jump_contact_check(obj, other, face);

    if (contact == CONTACT_PARRIED)
    {
        obj->state = bullet_bill_fall;
        obj->u.dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        sprite_set_action(obj, BULLET_BILL_IS_HIT, 0, 0);
    }
    return contact;
}

void bullet_bill_start(struct Actor *obj)
{
    obj->posX = obj->baseX + obj->u.dx;
    if (--obj->timer <= 0)
        obj->state = bullet_bill_fly;
}

void bill_blaster_fire_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

/* The Bill Blaster's attack. */
s32 bill_blaster_fire(struct Actor *obj)
{
    PLAY_THEN(obj, BILL_BLASTER_SWELLS, 16, bill_blaster_fire_shoot);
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
    obj->timer = 16;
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

    obj->targetX = target->part->homeX + PIXELS(48);
    obj->targetY = target->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->dhStep =
        jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      obj->targetZ - obj->baseZ, PIXELS(4), 0x400, 0x100, NULL);
    play_sound(SE_ENEMY_FLAP, -1);
    obj->state = fighter_fly_hop_approach_fly;
}

void rex_charge_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX + PIXELS(52), target->part->homeY, target->part->homeZ, 0x600);
    sprite_set_action(obj, REX_WALKS, 0, 0);
    play_sound(SE_ENEMY_CHARGE, -1);
    obj->state = rex_charge_wind_up;
}

void dry_bones_throw_swing(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (target->part->id == PART_ID_MARIO)
        sprite_set_action(obj, DRY_BONES_THROWS_AT_MARIO, 0, 0);
    if (target->part->id == PART_ID_LUIGI)
        sprite_set_action(obj, DRY_BONES_THROWS_AT_LUIGI, 0, 0);
    obj->state = dry_bones_throw_release;
}

void beanie_feint_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX + PIXELS(56), target->part->homeY, target->part->homeZ, 0x400);
    sprite_set_action(obj, BEANIE_WALKS, 0, 0);
    play_sound(SE_ENEMY_RUN, -1);
    obj->state = beanie_feint_wind_up;
}

void beanie_rush_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX + PIXELS(40), target->part->homeY, target->part->homeZ, 0x400);
    sprite_set_action(obj, BEANIE_WALKS, 0, 0);
    play_sound(SE_ENEMY_RUN, -1);
    obj->state = beanie_rush_wind_up;
}

void bullet_bill_fall(struct Actor *obj)
{
    s32 screen[3];

    obj->posX = obj->baseX + obj->u.dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;
    get_screen_pos(obj, screen);
    if (screen[1] > 272)
        actor_release(obj);
    else if (screen[0] < -16)
        actor_release(obj);
}

void bullet_bill_fly(struct Actor *obj)
{
    s32 screen[3];

    obj->u.dx -= 8;
    obj->posX = obj->baseX + obj->u.dx;
    screen[0] = TO_PIXELS(obj->posX);
    screen[1] = TO_PIXELS(obj->posY);
    screen[2] = TO_PIXELS(obj->posZ);
    world_to_screen(&screen[0], &screen[1], &screen[2], 0);
    if (screen[0] < -16)
        actor_release(obj);
}

void goomba_charge_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX + PIXELS(48), target->part->homeY, target->part->homeZ, 0x200);
    sprite_set_action(obj, GOOMBA_WALKS, 0, 0);
    play_sound(SE_ENEMY_RUN, -1);
    obj->state = goomba_charge_wind_up;
}

void attack_ram_start(struct Actor *obj)
{
    struct ActorPart *part = obj->part;
    struct Actor *target = obj->target;

    obj->posZ = part->homeZ;
    set_velocity_3d(&obj->u.dx, &obj->dy, &obj->dh, target->posX - obj->baseX, target->posY - obj->baseY,
                    target->posZ - obj->baseZ, 0x300);
    sprite_set_action(obj, ENEMY_WALKS, 0, 0);
    contact_list_add_enemy(obj);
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
    contact_list_add_enemy(obj);
    obj->state = attack_touch_state;
}

void rex_charge_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY_THEN(obj, REX_WINDS_UP, 30, rex_charge_run);
    }
}

void beanie_feint_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = beanie_touch;
        obj->handlers[CONTACT_JUMP] = beanie_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = beanie_hit_by_hammer;
        PLAY_THEN(obj, BEANIE_RUNS_ON_THE_SPOT, obj->work.args.delay, beanie_feint_first_run);
    }
}

void beanie_rush_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = beanie_touch;
        obj->handlers[CONTACT_JUMP] = beanie_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = beanie_hit_by_hammer;
        PLAY_THEN(obj, BEANIE_RUNS_ON_THE_SPOT, obj->work.args.delay, beanie_rush_run);
    }
}

s32 beanie_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_hammer(obj, partner, face);
}

s32 beanie_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_jump(obj, partner, face);
}

s32 beanie_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_attack_hit(obj, partner, face);
}

void goomba_charge_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY_THEN(obj, GOOMBA_THREATENS, 24, goomba_charge_run);
    }
}

void attack_touch_state(struct Actor *obj)
{
}

void beanie_feint_first_run(struct Actor *obj)
{
    struct Actor *target = obj->target;

    obj->state = beanie_feint_hop_back;
    MOVE_TO(obj, target->part->homeX + PIXELS(52), target->part->homeY, obj->baseZ,
            PIXELS(obj->work.args.speed));
    PLAY_LOOP(obj, BEANIE_RUNS);
    obj->state = beanie_feint_hop_back;
}
