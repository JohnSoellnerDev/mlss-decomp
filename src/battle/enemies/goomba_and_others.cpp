/* Attacks of the Goomba, Fighter Fly, Beanie, Rex, Bill Blaster and Dry Bones. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/goomba_and_others.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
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

#define FIRST_DRY_BONES           16    /* ActorPart.id of the first of the two kinds */
#define EFFECT_BILL_BLASTER_FIRES 0xBDA /* smoke, and the map shakes */

/* Has this frame's step brought obj closer to the home of goal? */
static s32 came_closer(const Actor *obj, const ActorPart *goal)
{
    s32 posDX = (obj->pos.x - goal->homeX) / 16;
    s32 posDY = (obj->pos.y - goal->homeY) / 16;
    s32 posDH = (obj->pos.z - goal->homeZ) / 16;
    s32 baseDX = (obj->baseX - goal->homeX) / 16;
    s32 baseDY = (obj->baseY - goal->homeY) / 16;
    s32 baseDH = (obj->baseZ - goal->homeZ) / 16;
    return posDX * posDX + posDY * posDY + posDH * posDH <
           baseDX * baseDX + baseDY * baseDY + baseDH * baseDH;
}

/* ==========================================================================
 * Generic attack routines: touch, wait and end
 * ========================================================================== */

/* The same for the body of a battler */
static bool part_came_closer(const ActorPart *part, const ActorPart *goal)
{
    s32 posDX = (part->body.pos.x - goal->homeX) / 16;
    s32 posDY = (part->body.pos.y - goal->homeY) / 16;
    s32 posDH = (part->body.pos.z - goal->homeZ) / 16;
    s32 baseDX = (part->body.baseX - goal->homeX) / 16;
    s32 baseDY = (part->body.baseY - goal->homeY) / 16;
    s32 baseDH = (part->body.baseZ - goal->homeZ) / 16;
    return posDX * posDX + posDY * posDY + posDH * posDH <
           baseDX * baseDX + baseDY * baseDY + baseDH * baseDH;
}

static void attack_ram_return(Actor *obj);
static void attack_touch_start(Actor *obj);
static void attack_touch_state(Actor *obj);
static void attack_wait_state(Actor *obj);
static void attack_end_state(Actor *obj);
static void attack_ram_start(Actor *obj);

static void goomba_charge_back_off(Actor *obj);
static void goomba_charge_approach(Actor *obj);
static void goomba_charge_wind_up(Actor *obj);
static void bill_blaster_fire_end(Actor *obj);
static void bullet_bill_start(Actor *obj);
static void bullet_bill_fly(Actor *obj);
static void bullet_bill_fall(Actor *obj);

static void beanie_rush_back_off(Actor *obj);
static void beanie_rush_approach(Actor *obj);
static void beanie_feint_run(Actor *obj);
static void beanie_feint_back_off(Actor *obj);
static void beanie_feint_approach(Actor *obj);
static void beanie_rush_wind_up(Actor *obj);
static void beanie_feint_wind_up(Actor *obj);
static void beanie_feint_first_run(Actor *obj);

static void dry_bones_head_fly(Actor *obj);
static s32 dry_bones_head_hit_by_jump(Actor *obj, Actor *other, s32 face);
static s32 dry_bones_head_hit_by_hammer(Actor *obj, Actor *other, s32 face);
static void dry_bones_throw_wind_up(Actor *obj);
static void dry_bones_throw_swing(Actor *obj);
static void dry_bones_throw_end(Actor *obj);
static void dry_bones_head_knocked_back(Actor *obj);
static void dry_bones_head_return(Actor *obj);

static void rex_charge_back_off(Actor *obj);
static void rex_charge_approach(Actor *obj);
static void rex_charge_wind_up(Actor *obj);
static s32 rex_touch(Actor *obj, Actor *partner, s32 face);
static s32 rex_hit_by_jump(Actor *obj, Actor *partner, s32 face);
static s32 rex_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

static void fighter_fly_hop_halfway(Actor *obj);
static void fighter_fly_hop_halfway_fly(Actor *obj);
static void fighter_fly_hop_at_hero(Actor *obj);
static void fighter_fly_hop_at_hero_fly(Actor *obj);
static void fighter_fly_hop_approach(Actor *obj);
static void fighter_fly_hop_in_place(Actor *obj);
static void fighter_fly_hop_end(Actor *obj);

/* Turns back once it no longer comes closer to the target. */
static void attack_ram_fly(Actor *obj)
{
    Actor *target = obj->target;

    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (!came_closer(obj, target->part))
    {
        ActorPart *part = obj->part;

        set_velocity_3d(&obj->dx, &obj->dy, &obj->dh, part->homeX - obj->baseX, part->homeY - obj->baseY,
                        part->homeZ - obj->baseZ, 0x500);
        obj->state = attack_ram_return;
    }
}

static void attack_ram_return(Actor *obj)
{
    ActorPart *part = obj->part;

    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (!part_came_closer(part, part))
    {
        obj->pos.x = part->homeX;
        obj->pos.y = part->homeY;
        obj->pos.z = part->homeZ;
        actor_end_attack(obj);
    }
}

/* Routine of an attack that only hurts who touches the enemy. */
bool attack_touch(Actor *obj)
{
    obj->state = attack_touch_start;
    return true;
}

static void attack_touch_start(Actor *obj)
{
    contact_list_add_enemy(obj);
    obj->state = attack_touch_state;
}

static void attack_touch_state(Actor *obj) {}

/* Routine of an attack that does nothing until something else changes the enemy's state. */
s32 attack_wait(Actor *obj)
{
    obj->state = attack_wait_state;
    return 1;
}

static void attack_wait_state(Actor *obj) {}

/* Routine of an attack that is over at once. */
bool attack_end(Actor *obj)
{
    obj->state = attack_end_state;
    return true;
}

static void attack_end_state(Actor *obj)
{
    obj->state = NULL;
}

/* An unused attack: flies straight at the hero and home again. */
s32 attack_ram(Actor *obj)
{
    obj->timer = 16;
    obj->state = attack_ram_start;
    return 1;
}

static void attack_ram_start(Actor *obj)
{
    ActorPart *part = obj->part;
    Actor *target = obj->target;

    obj->pos.z = part->homeZ;
    set_velocity_3d(&obj->dx, &obj->dy, &obj->dh, target->pos.x - obj->baseX, target->pos.y - obj->baseY,
                    target->pos.z - obj->baseZ, 0x300);
    sprite_set_action(obj, ENEMY_WALKS, SAME_SPRITE, 0);
    contact_list_add_enemy(obj);
    obj->state = attack_ram_fly;
}

/* ==========================================================================
 * The Goomba's charge
 * ========================================================================== */

static void goomba_charge_run(Actor *obj)
{
    Actor *target = obj->target;

    obj->targetX = target->part->homeX;
    obj->targetY = target->part->homeY;
    obj->targetZ = obj->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);

    obj->timer = obj->work[ARG_DELAY];
    contact_list_add_enemy(obj);
    sprite_set_action(obj, GOOMBA_CHARGES, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    sound_stop_song(SE_ENEMY_RUN);
    play_sound(SE_ENEMY_STRIKE, -1);
    obj->state = goomba_charge_back_off;
}

/* A little after it has run into the hero, it steps back 48 pixels and goes home. */
static void goomba_charge_back_off(Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        obj->targetX = obj->baseX + 48 * ONE_PIXEL;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, GOOMBA_WALKS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = enemy_go_home_when_there;
    }
}

/* The Goomba's attack: walks up to the hero, winds up and runs into it. */
bool goomba_charge(Actor *obj)
{
    obj->state = goomba_charge_approach;
    return true;
}

static void goomba_charge_approach(Actor *obj)
{
    Actor *target = obj->target;

    obj->targetX = target->part->homeX + 48 * ONE_PIXEL;
    obj->targetY = target->part->homeY;
    obj->targetZ = target->part->homeZ;
    obj->arrived = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, GOOMBA_WALKS, SAME_SPRITE, 0);
    play_sound(SE_ENEMY_RUN, -1);
    obj->state = goomba_charge_wind_up;
}

static void goomba_charge_wind_up(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 24;
        actor_play_timed(obj, GOOMBA_THREATENS, 0);
        obj->savedState = goomba_charge_run;
    }
}

/* Fires a Bullet Bill that carries the attack from here on. */
static void bill_blaster_fire_shoot(Actor *obj)
{
    /* the bullet appears at the blaster's mouth */
    Actor *child = actor_spawn(obj->part, SPRITE_BULLET_BILL, obj->baseX / ONE_PIXEL - 32,
                               obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL + 14, obj->sprite->flipX, 1);

    obj->child = child;
    child->shadow = 1;
    child->hitOnce = obj->hitOnce;
    child->skipHurt = obj->skipHurt;

    child->state = bullet_bill_start;
    child->onEnd = actor_end_attack;
    child->attack = obj->attack;
    child->target = obj->target;
    contact_list_add_enemy(child);

    /* a jump and a hammer hit on the bullet each have their own reaction */
    child->handlers[CONTACT_JUMP] = bullet_bill_hit_by_jump;
    child->handlers[CONTACT_HAMMER] = bullet_bill_hit_by_hammer;
    child->dx = -ONE_PIXEL;
    child->timer = 0;

    /* the attack's own values go on with it (Actor.work) */
    child->work[0] = obj->work[0];
    child->work[1] = obj->work[1];
    child->work[2] = obj->work[2];
    child->work[3] = obj->work[3];
    child->drawGroup = -1;

    /* the blaster shows its firing effect */
    effect_spawn_at(EFFECT_BILL_BLASTER_FIRES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    sprite_set_action(obj, BILL_BLASTER_FIRES, SAME_SPRITE, 0);
    obj->attack = NULL;
    obj->state = bill_blaster_fire_end;
}

/* The Bill Blaster's attack. */
bool bill_blaster_fire(Actor *obj)
{
    obj->timer = 16;
    actor_play_timed(obj, BILL_BLASTER_SWELLS, 0);
    obj->savedState = bill_blaster_fire_shoot;
    return true;
}

static void bill_blaster_fire_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

static void bullet_bill_start(Actor *obj)
{
    obj->pos.x = obj->baseX + obj->dx;
    if (--obj->timer <= 0)
        obj->state = bullet_bill_fly;
}

static void bullet_bill_fly(Actor *obj)
{
    s32 screen[3];

    obj->dx -= 8;
    obj->pos.x = obj->baseX + obj->dx;
    screen[0] = obj->pos.x / ONE_PIXEL;
    screen[1] = obj->pos.y / ONE_PIXEL;
    screen[2] = obj->pos.z / ONE_PIXEL;
    world_to_screen(&screen[0], &screen[1], &screen[2], 0);

    if (screen[0] < -16)
        actor_release(obj);
}

s32 bullet_bill_hit_by_jump(Actor *obj, Actor *other, s32 face)
{
    u32 contact = jump_contact_check(obj, other, face);

    if (contact == CONTACT_PARRIED)
    {
        obj->state = bullet_bill_fall;
        obj->dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        sprite_set_action(obj, BULLET_BILL_IS_HIT, SAME_SPRITE, 0);
    }

    return contact;
}

s32 bullet_bill_hit_by_hammer(Actor *obj, Actor *other, s32 face)
{
    u32 contact = hammer_contact_check(obj, other, face);

    if (contact == CONTACT_PARRIED)
    {
        obj->state = bullet_bill_fall;
        obj->dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        sprite_set_action(obj, BULLET_BILL_IS_HIT, SAME_SPRITE, 0);
    }

    return contact;
}

static void bullet_bill_fall(Actor *obj)
{
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.z = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;

    s32 x = obj->pos.x / ONE_PIXEL;
    s32 y = obj->pos.y / ONE_PIXEL;
    s32 z = obj->pos.z / ONE_PIXEL;
    world_to_screen(&x, &y, &z, 0);

    if (y > 272)
        actor_release(obj);
    else if (x < -16)
        actor_release(obj);
}

/* ==========================================================================
 * The Beanie's rush and feint
 * ========================================================================== */

static void beanie_rush_run(Actor *obj)
{
    Actor *target = obj->target;

    obj->state = beanie_rush_back_off;
    obj->targetX = target->part->homeX;
    obj->targetY = target->part->homeY;
    obj->targetZ = obj->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = obj->work[ARG_SPEED] * ONE_PIXEL;
    obj->motionStart = 0;
    start_motion(obj);

    obj->timer = 16;
    sprite_set_action(obj, BEANIE_RUNS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->state = beanie_rush_back_off;
}

static void beanie_rush_back_off(Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        contact_list_remove(obj);
        obj->targetX = obj->baseX + 40 * ONE_PIXEL;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, BEANIE_WALKS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = enemy_go_home_when_there;
    }
}

/* The Beanie's first attack: runs at the hero. */
bool beanie_rush(Actor *obj)
{
    obj->state = beanie_rush_approach;
    return true;
}

static void beanie_rush_approach(Actor *obj)
{
    Actor *target = obj->target;

    obj->targetX = target->part->homeX + 40 * ONE_PIXEL;
    obj->targetY = target->part->homeY;
    obj->targetZ = target->part->homeZ;
    obj->arrived = 1;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, BEANIE_WALKS, SAME_SPRITE, 0);
    play_sound(SE_ENEMY_RUN, -1);
    obj->state = beanie_rush_wind_up;
}

/* Jumps back before it has reached the hero. */
static void beanie_feint_hop_back(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        Actor *target = obj->target;

        obj->targetX = target->part->homeX + 48 * ONE_PIXEL;
        obj->targetY = target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = 0;
        obj->motionStart = obj->work[ARG_X];
        start_motion(obj);

        obj->dh = 3 * ONE_PIXEL;
        sprite_set_action(obj, BEANIE_SOMERSAULTS, SAME_SPRITE, 0);
        sound_stop_song(SE_ENEMY_RUN);
        play_sound(SE_ENEMY_HOP, -1);
        obj->state = beanie_feint_run;
    }
}

/* Lands and runs again, all the way this time. */
static void beanie_feint_run(Actor *obj)
{
    ActorPart *part = obj->part;

    obj->dh -= 0x5E;
    obj->pos.z += obj->dh;
    if (obj->pos.z < part->homeZ)
        obj->pos.z = part->homeZ;

    if (obj->motionLeft == 0)
    {
        Actor *target = obj->target;

        obj->dh = 0;
        obj->pos.z = obj->part->homeZ;
        obj->targetX = target->part->homeX;
        obj->targetY = target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;

        obj->motionSpeed = obj->work[ARG_SPEED] * ONE_PIXEL;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, BEANIE_RUNS, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_RUN, -1);
        obj->state = beanie_feint_back_off;
    }
}

static void beanie_feint_back_off(Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        sound_stop_song(SE_ENEMY_RUN);

        obj->targetX = obj->baseX + 56 * ONE_PIXEL;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, BEANIE_WALKS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = enemy_go_home_when_there;
    }
}

/* The Beanie's second attack: runs at the hero, hops back and runs again. */
bool beanie_feint(Actor *obj)
{
    obj->state = beanie_feint_approach;
    return true;
}

static void beanie_feint_approach(Actor *obj)
{
    Actor *target = obj->target;

    obj->targetX = target->part->homeX + 56 * ONE_PIXEL;
    obj->targetY = target->part->homeY;
    obj->targetZ = target->part->homeZ;
    obj->arrived = 1;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, BEANIE_WALKS, SAME_SPRITE, 0);
    play_sound(SE_ENEMY_RUN, -1);
    obj->state = beanie_feint_wind_up;
}

static s32 beanie_touch(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_attack_hit(obj, partner, face);
}

static s32 beanie_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_jump(obj, partner, face);
}

static s32 beanie_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_hammer(obj, partner, face);
}

static void beanie_rush_wind_up(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = beanie_touch;
        obj->handlers[CONTACT_JUMP] = beanie_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = beanie_hit_by_hammer;
        obj->timer = obj->work[ARG_DELAY];
        actor_play_timed(obj, BEANIE_RUNS_ON_THE_SPOT, 0);
        obj->savedState = beanie_rush_run;
    }
}

static void beanie_feint_wind_up(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = beanie_touch;
        obj->handlers[CONTACT_JUMP] = beanie_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = beanie_hit_by_hammer;
        obj->timer = obj->work[ARG_DELAY];
        actor_play_timed(obj, BEANIE_RUNS_ON_THE_SPOT, 0);
        obj->savedState = beanie_feint_first_run;
    }
}

static void beanie_feint_first_run(Actor *obj)
{
    Actor *target = obj->target;

    obj->state = beanie_feint_hop_back;
    obj->targetX = target->part->homeX + 52 * ONE_PIXEL;
    obj->targetY = target->part->homeY;
    obj->targetZ = obj->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = obj->work[ARG_SPEED] * ONE_PIXEL;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, BEANIE_RUNS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->state = beanie_feint_hop_back;
}

/* ==========================================================================
 * The Dry Bones throws its head
 * ========================================================================== */

/* Goes to a place in front of the two heroes, or of the only one. */
static void dry_bones_throw_approach(Actor *obj)
{
    /* A place in front of the heroes: halfway between their homes, or before the one who still stands. */
    Actor *hero = obj->target;
    ActorPart *second;
    ActorPart *first;

    if (hero->part->id == PART_ID_MARIO)
    {
        first = hero->part;
        second = hero->part + 1;
    }
    else if (hero->part->id == PART_ID_LUIGI)
    {
        first = hero->part - 1;
        second = hero->part;
    }

    if (first->id != 0)
    {
        if (second->id != 0)
        {
            obj->targetX = (first->homeX + second->homeX) / 2 + obj->work[ARG_X] * ONE_PIXEL;
            obj->targetY = (first->homeY + second->homeY) / 2 + 2 * ONE_PIXEL;
        }
        else
        {
            obj->targetX = first->body.baseX + obj->work[ARG_X] * ONE_PIXEL;
            obj->targetY = first->body.baseY + 2 * ONE_PIXEL;
        }
    }
    else
    {
        obj->targetX = second->body.baseX + obj->work[ARG_X] * ONE_PIXEL;
        obj->targetY = second->body.baseY + 2 * ONE_PIXEL;
    }

    obj->targetZ = hero->part->homeZ;
    obj->arrived = 1;
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, DRY_BONES_WALKS, SAME_SPRITE, 0);
    obj->state = dry_bones_throw_wind_up;
}

/* Throws its head. It slows down so that it turns around just behind the hero. */
static void dry_bones_throw_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        u32 spriteId;

        /* each kind of Dry Bones has a sprite of the thrown head for either hero */
        if (obj->part->id == FIRST_DRY_BONES)
            spriteId = obj->target->part->id == PART_ID_MARIO ? SPRITE_FIRST_DRY_BONES_HEAD_AT_MARIO
                                                              : SPRITE_FIRST_DRY_BONES_HEAD_AT_LUIGI;
        else
            spriteId = obj->target->part->id == PART_ID_MARIO ? SPRITE_DRY_BONES_HEAD_AT_MARIO
                                                              : SPRITE_DRY_BONES_HEAD_AT_LUIGI;

        /* the head is a new actor, linked to the body */
        Actor *child = actor_spawn(obj->part, spriteId, obj->baseX / ONE_PIXEL - 10, obj->baseY / ONE_PIXEL,
                                   obj->baseZ / ONE_PIXEL + 13, obj->sprite->flipX, 1);
        obj->child = child;

        /* the head hurts like the body does */
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;

        child->state = dry_bones_head_fly;
        child->onEnd = actor_end_attack;
        child->onHit = dry_bones_head_knocked_back;
        child->attack = obj->attack;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_JUMP] = dry_bones_head_hit_by_jump;
        child->handlers[CONTACT_HAMMER] = dry_bones_head_hit_by_hammer;

        /* the head keeps the toss values of the body */
        child->work[0] = obj->work[0];
        child->work[1] = obj->work[1];
        child->work[2] = obj->work[2];
        child->work[3] = obj->work[3];
        child->target = obj->target;

        /* The head is thrown so that it stops at its target and comes back. */
        ActorPart *targetPart = child->target->part;
        s32 dx = (targetPart->homeX - child->baseX) / 4;
        s32 dy = (targetPart->homeY - child->baseY) / 4;
        s32 dz = (targetPart->homeZ - child->baseZ + 8 * ONE_PIXEL) / 4;
        s32 distance = gSqrt(dx * dx + dy * dy + dz * dz);

        /* the head starts at the toss speed; the distance sets how high it goes */
        child->dx = obj->work[TOSS_SPEED];
        s32 divisor = child->dx + distance * 8;
        child->dy = DIV(-child->dx * child->dx + divisor / 2, divisor);

        /* the throw sound; the body goes headless */
        play_sound(SE_THROW_RELEASE, -1);
        sprite_set_action(obj, DRY_BONES_HEADLESS, SAME_SPRITE, 0);
        obj->attack = NULL;
        obj->state = NULL;
        obj->onEnd = NULL;
    }
}

/* Flies out and back; the body puts it on again. */
static void dry_bones_head_fly(Actor *obj)
{
    /* The head slows down on its way to the target, turns and is caught by its body. */
    ActorPart *part = obj->part;
    Actor *target = obj->target;
    s16 stepX, stepY;
    s16 stepH;
    s32 heightOffset = 5 * ONE_PIXEL;

    obj->dx += obj->dy;
    set_velocity_3d(&stepX, &stepY, &stepH, target->part->homeX - part->body.baseX,
                    target->part->homeY - part->body.baseY,
                    target->part->homeZ - (part->body.baseZ + heightOffset), obj->dx);
    obj->pos.x = obj->baseX + stepX;
    obj->pos.y = obj->baseY + stepY;
    obj->pos.z = obj->baseZ + stepH;

    if (obj->dx <= -obj->work[TOSS_SPEED])
    {
        Actor *owner = &part->body;

        owner->state = dry_bones_throw_end;
        owner->onEnd = actor_end_attack;
        owner->attack = obj->attack;
        sprite_set_action(owner, DRY_BONES_CATCHES_HEAD, SAME_SPRITE, 0);
        obj->attack = NULL;
        actor_release(obj);
    }
}

/* Hitting the head hurts the Dry Bones itself. */
static s32 dry_bones_head_hit_by_jump(Actor *obj, Actor *other, s32 face)
{
    s32 contact = jump_contact_check(obj, other, face);

    if (contact == CONTACT_PARRIED)
    {
        s32 damage = other->counter_damage(obj, other->part->damageScale);

        hit_apply(other, obj, damage, 0, other->pos.x / ONE_PIXEL, other->pos.z / ONE_PIXEL, 0);
        dry_bones_head_knocked_back(obj);
        obj->timer = 8;
    }

    return contact;
}

static s32 dry_bones_head_hit_by_hammer(Actor *obj, Actor *other, s32 face)
{
    s32 contact = hammer_contact_check(obj, other, face);

    if (contact == CONTACT_PARRIED)
    {
        s32 damage = other->counter_damage(obj, other->part->damageScale);

        hit_apply(other, obj, damage, 0, other->pos.x / ONE_PIXEL, other->pos.z / ONE_PIXEL, 0);
        dry_bones_head_knocked_back(obj);
        obj->timer = 8;
    }

    return contact;
}

static void dry_bones_head_fly_back(Actor *obj)
{
    if (obj->timer != 0)
    {
        obj->timer--;
    }
    else if (obj->sprite->anim == DRY_BONES_HEAD_SPINS)
    {
        ActorPart *part = obj->part;

        obj->targetX = part->body.baseX - 10 * ONE_PIXEL;
        obj->targetY = part->body.baseY;
        obj->targetZ = part->body.baseZ + 13 * ONE_PIXEL;
        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);

        obj->dy = part->body.baseZ + 0x680;
        obj->dh = 0;
        obj->state = dry_bones_head_return;
    }
}

/* The Dry Bones' attack: throws its head, which comes back like a boomerang. */
bool dry_bones_throw_head(Actor *obj)
{
    obj->state = dry_bones_throw_approach;
    return true;
}

/* The action tells who it throws at. */
static void dry_bones_throw_wind_up(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        Actor *target = obj->target;

        obj->timer = obj->work[ARG_SPEED];
        actor_play_timed(obj, DRY_BONES_AIMS_AT_MARIO + PART_ID_MARIO - target->part->id, 0);
        obj->savedState = dry_bones_throw_swing;
        play_sound(SE_LIFT_OFF, -1);
    }
}

static void dry_bones_throw_swing(Actor *obj)
{
    Actor *target = obj->target;

    if (target->part->id == PART_ID_MARIO)
        sprite_set_action(obj, DRY_BONES_THROWS_AT_MARIO, SAME_SPRITE, 0);
    if (target->part->id == PART_ID_LUIGI)
        sprite_set_action(obj, DRY_BONES_THROWS_AT_LUIGI, SAME_SPRITE, 0);

    obj->state = dry_bones_throw_release;
}

static void dry_bones_throw_end(Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = enemy_go_home_when_there;
}

static void dry_bones_head_knocked_back(Actor *obj)
{
    obj->motionLeft = 0;
    obj->state = dry_bones_head_fly_back;
    obj->timer = 0;
}

/* The head lands on the body, which goes on with the attack's end, or falls apart when the hit has defeated
 * it. */
static void dry_bones_head_return(Actor *obj)
{
    obj->dh += (obj->dy - obj->baseZ) / 8;
    obj->pos.z += obj->dh;

    if (obj->motionLeft == 0)
    {
        /* The head of a Dry Bones comes back: its body goes on, or falls apart when it has no HP left. */
        Actor *owner = &obj->part->body;

        owner->onEnd = actor_end_attack;
        owner->attack = obj->attack;
        obj->attack = NULL;

        if (owner->part->hp != 0)
        {
            owner->state = dry_bones_throw_end;
            sprite_set_action(owner, DRY_BONES_CATCHES_HEAD, SAME_SPRITE, 0);
        }
        else
        {
            enemy_defeat(owner);
        }

        actor_release(obj);
    }
}

/* ==========================================================================
 * The Rex's charge
 * ========================================================================== */

static void rex_charge_run(Actor *obj)
{
    Actor *target = obj->target;

    obj->targetX = target->part->homeX;
    obj->targetY = target->part->homeY;
    obj->targetZ = obj->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);

    obj->timer = 10;
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = rex_touch;
    obj->handlers[CONTACT_JUMP] = rex_hit_by_jump;
    obj->handlers[CONTACT_HAMMER] = rex_hit_by_hammer;
    sprite_set_action(obj, REX_CHARGES, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->state = rex_charge_back_off;
}

static void rex_charge_back_off(Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        contact_list_remove(obj);
        obj->targetX = obj->baseX + 52 * ONE_PIXEL;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, REX_WALKS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = enemy_go_home_when_there;
    }
}

/* The Rex's attack: walks up to the hero and charges. */
bool rex_charge(Actor *obj)
{
    obj->state = rex_charge_approach;
    return true;
}

static void rex_charge_approach(Actor *obj)
{
    Actor *target = obj->target;

    obj->targetX = target->part->homeX + 52 * ONE_PIXEL;
    obj->targetY = target->part->homeY;
    obj->targetZ = target->part->homeZ;
    obj->arrived = 1;
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, REX_WALKS, SAME_SPRITE, 0);
    play_sound(SE_ENEMY_CHARGE, -1);
    obj->state = rex_charge_wind_up;
}

static void rex_charge_wind_up(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 30;
        actor_play_timed(obj, REX_WINDS_UP, 0);
        obj->savedState = rex_charge_run;
    }
}

static s32 rex_touch(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_CHARGE);
    return enemy_attack_hit(obj, partner, face);
}

static s32 rex_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_CHARGE);
    return enemy_hit_by_jump(obj, partner, face);
}

static s32 rex_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_CHARGE);
    return enemy_hit_by_hammer(obj, partner, face);
}

static void fighter_fly_hop_approach_fly(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x += obj->dx;
    obj->pos.y += obj->dy;
    obj->pos.z += obj->dh;

    if (obj->targetZ >= obj->pos.z)
    {
        obj->pos.x = obj->targetX;
        obj->pos.y = obj->targetY;
        obj->pos.z = obj->targetZ;
        obj->sprite->animSpeed = 16;
        sprite_set_action(obj, FIGHTER_FLY_WAITS, SAME_SPRITE, 0);
        obj->timer = 32;
        obj->ground = 0;
        obj->state = fighter_fly_hop_halfway;
    }
}

/* Hops in place while Actor.ground is below 0 (which it never is: it starts at 0), then half the way to the
 * hero. */
static void fighter_fly_hop_halfway(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, FIGHTER_FLY_HOPS, SAME_SPRITE, 0);

        if (obj->ground < 0)
        {
            /* small hop in place, 4 px high */
            obj->dh = 0x80;
            s32 divisor = 128 + 8 * ONE_PIXEL;
            obj->dhStep = DIV(-128 * 128 + (128 + 8 * ONE_PIXEL) / 2, divisor);
            obj->state = fighter_fly_hop_in_place;
            play_sound(SE_ENEMY_FLAP, -1);
        }
        else
        {
            contact_list_add_enemy(obj);
            Actor *target = obj->target;
            obj->targetX = (target->part->homeX + obj->baseX) / 2 + ONE_PIXEL;
            obj->targetY = (target->part->homeY + obj->baseY) / 2;
            obj->targetZ = (target->part->homeZ + obj->baseZ) / 2;
            obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                        obj->targetY - obj->baseY, obj->targetZ - obj->baseZ, 4 * ONE_PIXEL,
                                        0x200, 0x100, NULL);

            play_sound(SE_ENEMY_FLAP, -1);
            obj->state = fighter_fly_hop_halfway_fly;
        }
    }
}

static void fighter_fly_hop_halfway_fly(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x += obj->dx;
    obj->pos.y += obj->dy;
    obj->pos.z += obj->dh;

    if (obj->targetZ >= obj->pos.z)
    {
        sprite_set_action(obj, FIGHTER_FLY_WAITS, SAME_SPRITE, 0);
        obj->pos.x = obj->targetX;
        obj->pos.y = obj->targetY;
        obj->pos.z = obj->targetZ;
        obj->timer = 32;
        obj->state = fighter_fly_hop_at_hero;
    }
}

/* The last hop goes at the hero. */
static void fighter_fly_hop_at_hero(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, FIGHTER_FLY_HOPS, SAME_SPRITE, 0);
        Actor *target = obj->target;
        obj->targetX = target->part->homeX + 2 * ONE_PIXEL;
        obj->targetY = target->part->homeY;
        obj->targetZ = target->part->homeZ;
        obj->dhStep =
            jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                          obj->targetZ - obj->baseZ, 4 * ONE_PIXEL, 0x200, 0x100, NULL);

        play_sound(SE_ENEMY_FLAP, -1);
        obj->state = fighter_fly_hop_at_hero_fly;
    }
}

static void fighter_fly_hop_at_hero_fly(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x += obj->dx;
    obj->pos.y += obj->dy;
    obj->pos.z += obj->dh;

    if (obj->targetZ >= obj->pos.z)
    {
        sprite_set_action(obj, FIGHTER_FLY_WAITS, SAME_SPRITE, 0);
        obj->pos.x = obj->targetX;
        obj->pos.y = obj->targetY;
        obj->pos.z = obj->targetZ;
        obj->timer = 10;
        obj->state = fighter_fly_hop_end;
    }
}

/* The Fighter Fly's attack: hops towards the hero and at last onto it. */
bool fighter_fly_hop(Actor *obj)
{
    obj->state = fighter_fly_hop_approach;
    return true;
}

static void fighter_fly_hop_approach(Actor *obj)
{
    Actor *target = obj->target;

    obj->targetX = target->part->homeX + 48 * ONE_PIXEL;
    obj->targetY = target->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->dhStep =
        jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      obj->targetZ - obj->baseZ, 4 * ONE_PIXEL, 0x400, 0x100, NULL);
    play_sound(SE_ENEMY_FLAP, -1);

    obj->state = fighter_fly_hop_approach_fly;
}

static void fighter_fly_hop_in_place(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.z += obj->dh;

    if (obj->targetZ >= obj->pos.z)
    {
        sprite_set_action(obj, FIGHTER_FLY_WAITS, SAME_SPRITE, 0);
        obj->pos.z = obj->targetZ;
        obj->ground++;
        obj->timer = 8;
        obj->state = fighter_fly_hop_halfway;
    }
}

static void fighter_fly_hop_end(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, FIGHTER_FLY_FLIES_HOME, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = enemy_go_home_when_there;
    }
}
