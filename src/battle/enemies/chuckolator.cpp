/* Attacks of the Chuckolator: the end of the wave, a shot from one of its arms, a charge. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/chuckolator.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* The Chuckolator has four forms, each with a sprite of its own and other actions: with a sword and a shield,
 * a gun and the shield, the sword and the gun, and at last without arms. */
enum ChuckolatorAction
{
    /* all forms */
    CHUCKOLATOR_STANDS = 0,
    CHUCKOLATOR_IS_HIT = 1,

    /* with the sword */
    CHUCKOLATOR_WALKS = 4, /* also back home after the wave */
    CHUCKOLATOR_RAISES_SWORD = 5,
    CHUCKOLATOR_STRIKES = 6,
    CHUCKOLATOR_CATCHES_WAVE = 8,

    /* the first of the seven actions of a shot, with the shield or with the sword */
    CHUCKOLATOR_SHOOTS_WITH_SHIELD = 3,
    CHUCKOLATOR_SHOOTS_WITH_SWORD = 9,

    /* without arms */
    CHUCKOLATOR_BARE_GETS_READY = 2,
    CHUCKOLATOR_BARE_WALKS = 3,
    CHUCKOLATOR_BARE_RAMS = 4,
    CHUCKOLATOR_BARE_WALKS_HOME = 5
};

/* The actions of a shot, counted from work[TURN_ACTION] */
enum ChuckolatorShootAction
{
    SHOOT_GETS_READY = 0,
    SHOOT_RAISES_GUN_AT_MARIO = 1,
    SHOOT_AIMS_AT_MARIO = 2,
    SHOOT_FIRES_AT_MARIO = 3,
    SHOOT_RAISES_GUN_AT_LUIGI = 4,
    SHOOT_AIMS_AT_LUIGI = 5,
    SHOOT_FIRES_AT_LUIGI = 6
};

enum ChuckolatorShotAction
{
    CHUCKOLATOR_SHOT_FLIES = 0,
    CHUCKOLATOR_SHOT_SHOWS_FACE = 1 /* behind the hero */
};

enum ChuckolatorSprite
{
    SPRITE_CHUCKOLATOR_WAVE = 0x408A,
    SPRITE_CHUCKOLATOR_SHOT_AT_MARIO = 0x408B,
    SPRITE_CHUCKOLATOR_SHOT_AT_LUIGI = 0x408C
};

enum ChuckolatorEffect
{
    /* drops that splash */
    EFFECT_CHUCKOLATOR_STRIKES = 0xD7A,
    EFFECT_CHUCKOLATOR_WAVE_BREAKS = 0xD82,
    EFFECT_CHUCKOLATOR_FIRES_AT_MARIO = 0xD92,
    EFFECT_CHUCKOLATOR_FIRES_AT_LUIGI = 0xD9A,

    /* dust */
    EFFECT_CHUCKOLATOR_STEP = 0xDB2,
    EFFECT_CHUCKOLATOR_STEP_BACK = 0xDBB
};

static void chuckolator_wave_start(struct Actor *obj);
static void chuckolator_charge_walk(struct Actor *obj);
static void chuckolator_charge_strike(struct Actor *obj);
static void chuckolator_charge_slide(struct Actor *obj);
static void chuckolator_charge_go_home(struct Actor *obj);
static void chuckolator_wave_wait_home(struct Actor *obj);
static void chuckolator_wave_caught(struct Actor *obj);
static void chuckolator_shoot_start(struct Actor *obj);
static void chuckolator_shoot_raise(struct Actor *obj);
static void chuckolator_shoot_aim(struct Actor *obj);
static void chuckolator_wave_roll_home(struct Actor *obj);
static void chuckolator_shoot_end(struct Actor *obj);
static void chuckolator_shot_pass(struct Actor *obj);
static void chuckolator_shot_gone(struct Actor *obj);
static void chuckolator_charge_start(struct Actor *obj);
static s32 chuckolator_shot_touch(struct Actor *obj, struct Actor *partner, s32 face);
static s32 chuckolator_shot_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face);
static void chuckolator_charge_walk_home(struct Actor *obj);
static s32 chuckolator_charge_touch(struct Actor *obj, struct Actor *partner, s32 face);
static s32 chuckolator_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);

void chuckolator_wave_walk_home(struct Actor *obj)
{
    struct Actor *child;

    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_CHUCKOLATOR_STEP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, CHUCKOLATOR_STANDS, SAME_SPRITE, 0);
        if (obj->work[VELOCITY_Y] != 0)
        {
            child = actor_spawn(obj->part, SPRITE_CHUCKOLATOR_WAVE, 1, obj->baseY / ONE_PIXEL + 2,
                                obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
            obj->child = child;
            child->shadow = 4;

            child->hitOnce = obj->hitOnce;
            child->skipHurt = obj->skipHurt;
            child->onEnd = actor_end_attack;
            child->attack = obj->attack;
            child->target = obj->target;

            child->targetX = obj->baseX;
            child->drawGroup = obj->drawGroup;

            child->state = chuckolator_wave_roll_home;
            obj->state = chuckolator_wave_wait_home;
        }
        else
        {
            obj->state = NULL;
        }
    }
}

/* The argument is the speed of the wave (0: 1.5 pixels per frame). */
u32 chuckolator_wave(struct Actor *obj)
{
    if (obj->work[VELOCITY_X] == 0)
        obj->work[VELOCITY_X] = 0x180;
    obj->state = chuckolator_wave_start;
    return 1;
}

static void chuckolator_wave_start(struct Actor *obj)
{
    sprite_set_action(obj, CHUCKOLATOR_RAISES_SWORD, SAME_SPRITE, 0);
    obj->state = chuckolator_wave_release;
    obj->timer = 0;
}

/* u.dx, dy and dh: the point as far behind the hero as the muzzle is in front. */
static void chuckolator_shoot_fire(struct Actor *obj)
{
    struct Actor *child;
    s32 pastX;
    s32 pastY;

    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        if (obj->work[TURN_SIDE] == PARTY_MARIO)
        {
            sprite_set_action(obj, obj->work[TURN_ACTION] + SHOOT_FIRES_AT_MARIO, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_CHUCKOLATOR_FIRES_AT_MARIO, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        }
        else
        {
            sprite_set_action(obj, obj->work[TURN_ACTION] + SHOOT_FIRES_AT_LUIGI, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_CHUCKOLATOR_FIRES_AT_LUIGI, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        }

        obj->state = chuckolator_shoot_end;

        if (obj->work[TURN_SIDE] == PARTY_MARIO)
        {
            child =
                actor_spawn(obj->part, SPRITE_CHUCKOLATOR_SHOT_AT_MARIO, obj->baseX / ONE_PIXEL - 64,
                            obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 48, obj->sprite->flipX, 1);
        }
        else
        {
            child =
                actor_spawn(obj->part, SPRITE_CHUCKOLATOR_SHOT_AT_LUIGI, obj->baseX / ONE_PIXEL - 60,
                            obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 29, obj->sprite->flipX, 1);
        }

        obj->child = child;
        child->shadow = 2;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = 0;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        child->drawGroup = obj->drawGroup;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_BODY] = chuckolator_shot_touch;
        child->handlers[CONTACT_JUMP] = chuckolator_shot_hit_by_jump;

        child->targetX = obj->target->part->homeX;
        child->targetY = obj->target->part->homeY;
        child->targetZ = obj->baseZ;

        child->arrived = 1;
        child->motionSpeed = 0x300;
        child->motionStart = 0;
        start_motion(child);

        child->state = chuckolator_shot_pass;
        pastY = obj->target->part->homeY - child->baseY;
        pastX = obj->target->part->homeX - child->baseX;
        child->dh = child->baseZ / ONE_PIXEL;
        child->dy = (obj->target->part->homeY + pastY) / ONE_PIXEL;
        child->dx = (obj->target->part->homeX + pastX) / ONE_PIXEL;
        play_sound(SE_ENEMY_SHOOT, -1);
    }
}

/* The argument says what it holds besides the gun: 0 the shield, 1 the sword. turn.side is the hero it shoots
 * at, turn.action the first of the seven actions of the shot. */
u32 chuckolator_shoot(struct Actor *obj)
{
    if (obj->work[TURN_TIME] == 0)
        obj->work[TURN_ACTION] = CHUCKOLATOR_SHOOTS_WITH_SHIELD;
    else
        obj->work[TURN_ACTION] = CHUCKOLATOR_SHOOTS_WITH_SWORD;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[TURN_SIDE] = PARTY_MARIO;
    else
        obj->work[TURN_SIDE] = PARTY_LUIGI;

    obj->state = chuckolator_shoot_start;
    return 1;
}

static void chuckolator_charge_approach(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CHUCKOLATOR_BARE_WALKS, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX + 64 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion(obj);

        obj->timer = 10;
        play_sound(SE_ENEMY_CHARGE, -1);

        obj->state = chuckolator_charge_walk;
    }
}

static void chuckolator_charge_walk(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_CHUCKOLATOR_STEP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        obj->timer = 20;
        obj->state = chuckolator_charge_strike;
    }
}

static void chuckolator_charge_strike(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, CHUCKOLATOR_BARE_RAMS, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX + 16 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);

        obj->timer = 10;
        obj->state = chuckolator_charge_slide;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = chuckolator_charge_touch;
        obj->handlers[CONTACT_HAMMER] = chuckolator_hit_by_hammer;
        play_sound(SE_ENEMY_STRIKE, -1);
    }
}

static void chuckolator_charge_slide(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_CHUCKOLATOR_STEP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        obj->timer = 20;
        obj->state = chuckolator_charge_go_home;
    }
}

static void chuckolator_charge_go_home(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, CHUCKOLATOR_BARE_WALKS_HOME, SAME_SPRITE, 0);

        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);

        obj->timer = 10;
        obj->state = chuckolator_charge_walk_home;
    }
}

u32 chuckolator_charge(struct Actor *obj)
{
    obj->state = chuckolator_charge_start;
    return 1;
}

void chuckolator_wave_walk_on(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_CHUCKOLATOR_STEP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, CHUCKOLATOR_RAISES_SWORD, SAME_SPRITE, 0);
        obj->state = chuckolator_wave_release;
    }
}

static void chuckolator_wave_wait_home(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, CHUCKOLATOR_CATCHES_WAVE, SAME_SPRITE, 0);
        obj->state = chuckolator_wave_caught;
    }
}

static void chuckolator_wave_caught(struct Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = NULL;
}

static void chuckolator_shoot_start(struct Actor *obj)
{
    sprite_set_action(obj, obj->work[TURN_ACTION] + SHOOT_GETS_READY, SAME_SPRITE, 0);
    play_sound(SE_WIND_UP, -1);
    obj->state = chuckolator_shoot_raise;
}

static void chuckolator_shoot_raise(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[TURN_SIDE] == PARTY_MARIO)
            sprite_set_action(obj, obj->work[TURN_ACTION] + SHOOT_RAISES_GUN_AT_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, obj->work[TURN_ACTION] + SHOOT_RAISES_GUN_AT_LUIGI, SAME_SPRITE, 0);

        obj->state = chuckolator_shoot_aim;
    }
}

static void chuckolator_shoot_aim(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[TURN_SIDE] == PARTY_MARIO)
        {
            sprite_set_action(obj, obj->work[TURN_ACTION] + SHOOT_AIMS_AT_MARIO, SAME_SPRITE, 0);
            obj->timer = 8;
            obj->state = chuckolator_shoot_fire;
        }
        else
        {
            sprite_set_action(obj, obj->work[TURN_ACTION] + SHOOT_AIMS_AT_LUIGI, SAME_SPRITE, 0);
            obj->timer = 8;
            obj->state = chuckolator_shoot_fire;
        }
    }
}

void chuckolator_wave_roll(struct Actor *obj)
{
    obj->pos.x -= obj->work[VELOCITY_X];
    if (obj->pos.x / ONE_PIXEL <= -64)
    {
        sound_stop_song(SE_GROUND_WAVE);
        actor_release(obj);
    }
}

static void chuckolator_wave_roll_home(struct Actor *obj)
{
    obj->pos.x -= obj->work[VELOCITY_X];
    if (obj->pos.x <= obj->targetX)
        actor_release(obj);
}

s32 chuckolator_wave_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = chuckolator_wave_roll;
    return 0;
}

s32 chuckolator_wave_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    effect_spawn_at(EFFECT_CHUCKOLATOR_WAVE_BREAKS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);
    sound_stop_song(SE_GROUND_WAVE);

    return CONTACT_PARRIED;
}

static void chuckolator_shoot_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CHUCKOLATOR_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void chuckolator_shot_pass(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, CHUCKOLATOR_SHOT_SHOWS_FACE, SAME_SPRITE, 0);

        obj->targetX = obj->dx * ONE_PIXEL;
        obj->targetY = obj->dy * ONE_PIXEL;
        obj->targetZ = obj->dh * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x300;
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = chuckolator_shot_gone;
        play_sound(SE_APPARITION, -1);
    }
}

static void chuckolator_shot_gone(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_release(obj);
}

static void chuckolator_charge_start(struct Actor *obj)
{
    sprite_set_action(obj, CHUCKOLATOR_BARE_GETS_READY, SAME_SPRITE, 0);
    obj->state = chuckolator_charge_approach;
}

static s32 chuckolator_shot_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    return 0;
}

static s32 chuckolator_shot_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face)
{
    u32 result = jump_contact_check(obj, other, face);

    if (result != CONTACT_PARRIED)
        return result;

    actor_release(obj);
    return CONTACT_PARRIED;
}

static void chuckolator_charge_walk_home(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_CHUCKOLATOR_STEP_BACK, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, CHUCKOLATOR_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 chuckolator_charge_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    sprite_set_action(obj, CHUCKOLATOR_BARE_WALKS_HOME, SAME_SPRITE, 0);

    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->baseZ;

    obj->arrived = 1;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion(obj);

    obj->timer = 10;

    obj->state = chuckolator_charge_walk_home;
    return 0;
}

static s32 chuckolator_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = enemy_hit_by_hammer(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    sprite_set_action(obj, CHUCKOLATOR_IS_HIT, SAME_SPRITE, 0);
    obj->timer = 20;
    obj->motionLeft = 0;
    obj->state = chuckolator_charge_go_home;

    return CONTACT_PARRIED;
}
