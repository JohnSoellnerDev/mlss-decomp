/* Attacks of the early bosses: Bowser's fire in the first battle, Fawful, Tolstar, Hoohooros and the pillars
 * that copy it, Dragohoho and the Hoho Stones. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/beam.h"
#include "battle/enemies/early_bosses.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* the beam of a Pillar */
enum BeamShotWork
{
    BEAM_SHOT_SPEED /* 1/2 pixel per frame */
};

enum BowserAction
{
    BOWSER_WALKS = 2,
    BOWSER_STANDS_UP = 3,
    BOWSER_INHALES = 4,
    BOWSER_OPENS_MOUTH = 5,
    BOWSER_BREATHES_FIRE = 6,
    BOWSER_CLOSES_MOUTH = 7
};

enum BowserFireAction
{
    BOWSER_FIRE_GROWS = 0,
    BOWSER_FIRE_BURNS = 1,
    BOWSER_FIRE_GOES_OUT = 2
};

/* Fawful in his flying headgear, whose head opens its mouth and shoots */
enum FawfulShootAction
{
    FAWFUL_LIFTS_HEADGEAR_AT_MARIO = 2,
    FAWFUL_CHARGES_AT_MARIO = 3,
    FAWFUL_AIMS_AT_MARIO = 5,
    FAWFUL_FIRES_AT_MARIO = 6,
    FAWFUL_LIFTS_HEADGEAR_AT_LUIGI = 7,
    FAWFUL_CHARGES_AT_LUIGI = 8,
    FAWFUL_AIMS_AT_LUIGI = 9,
    FAWFUL_FIRES_AT_LUIGI = 10
};

/* Fawful on his feet */
enum FawfulRamAction
{
    FAWFUL_WALKS = 2,
    FAWFUL_LAUGHS = 3,
    FAWFUL_RAMS = 4 /* head first */
};

enum FawfulShotAction
{
    FAWFUL_SHOT_FLIES = 0,
    FAWFUL_SHOT_BURSTS = 1
};

enum TolstarAction
{
    TOLSTAR_TAKES_BALL_FOR_MARIO = 2,
    TOLSTAR_HOLDS_BALL_FOR_MARIO = 3,
    TOLSTAR_THROWS_AT_MARIO = 4,
    TOLSTAR_RECOVERS_FROM_MARIO = 5, /* the ball is on its way */
    TOLSTAR_TAKES_BALL_FOR_LUIGI = 6,
    TOLSTAR_HOLDS_BALL_FOR_LUIGI = 7,
    TOLSTAR_THROWS_AT_LUIGI = 8,
    TOLSTAR_RECOVERS_FROM_LUIGI = 9
};

enum HoohoorosAction
{
    HOOHOOROS_PUFFS_UP = 2,
    HOOHOOROS_SHOOTS = 4, /* his eye glows */
    HOOHOOROS_SHRINKS = 5
};

enum PillarAction
{
    PILLAR_STANDS_STILL = 4,
    PILLAR_SHOOTS = 6 /* its letters glow */
};

/* Dragohoho; the Hoho Stones have only pictures without movement. */
enum DragohohoAction
{
    DRAGOHOHO_PUFFS_UP_AT_MARIO = 2,
    DRAGOHOHO_HOLDS_BREATH_AT_MARIO = 3,
    DRAGOHOHO_AIMS_AT_MARIO = 4,
    DRAGOHOHO_SPITS_AT_MARIO = 5,
    DRAGOHOHO_PUFFS_UP_AT_LUIGI = 6,
    DRAGOHOHO_HOLDS_BREATH_AT_LUIGI = 7,
    DRAGOHOHO_AIMS_AT_LUIGI = 8,
    DRAGOHOHO_SPITS_AT_LUIGI = 9
};

enum EarlyBossSprite
{
    SPRITE_BOWSER_FIRE = 0x405A,
    SPRITE_TOLSTAR_BALL = 0x405D,
    SPRITE_BEAM = 0x4066,
    SPRITE_DRAGOHOHO_SHOT = 0x4068
};

#define SE_BEAM_STARTS 0x5C /* before the long SE_ENEMY_BEAM */

enum EarlyBossEffect
{
    EFFECT_DRAGOHOHO_SHOT_BREAKS = 0xC4B,
    EFFECT_DRAGOHOHO_SPITS = 0xC52,       /* glowing pebbles from its mouth */
    EFFECT_DRAGOHOHO_SPITS_STONE = 0xC59, /* the same lower */
    EFFECT_TOLSTAR_BALL_BURSTS = 0xC67
};

/* How Tolstar throws; Actor.ground keeps it. */
enum TolstarThrow
{
    THROW_LOW_MARIO,
    THROW_LOW_LUIGI,
    THROW_HIGH_MARIO,
    THROW_HIGH_LUIGI,
};

static void bowser_fire_approach(Actor *obj);
static void bowser_fire_arrive(Actor *obj);
static void bowser_fire_inhale(Actor *obj);
static void bowser_fire_open_mouth(Actor *obj);
static void bowser_fire_grow(Actor *obj);
static void bowser_fire_burn(Actor *obj);
static void bowser_fire_end(Actor *obj);

static void fawful_shot_land(Actor *obj);
static void fawful_shot_burst(Actor *obj);
static void fawful_shoot_mario_turn(Actor *obj);
static void fawful_shoot_mario_charge(Actor *obj);
static void fawful_shoot_mario_lean(Actor *obj);
static void fawful_shoot_mario_end(Actor *obj);

static void fawful_shoot_luigi_turn(Actor *obj);
static void fawful_shoot_luigi_charge(Actor *obj);
static void fawful_shoot_luigi_lean(Actor *obj);
static void fawful_shoot_luigi_end(Actor *obj);
static void fawful_ram_approach(Actor *obj);
static void fawful_ram_charge(Actor *obj);
static void fawful_ram_run(Actor *obj);
static void fawful_ram_stop(Actor *obj);

static void dragohoho_shot_land(Actor *shot);
static void dragohoho_spit_mario_turn(Actor *obj);
static void dragohoho_spit_mario_inhale(Actor *obj);
static void dragohoho_spit_mario_lean(Actor *obj);
static void dragohoho_spit_mario_end(Actor *obj);
static void dragohoho_spit_luigi_turn(Actor *obj);
static void dragohoho_spit_luigi_inhale(Actor *obj);
static void dragohoho_spit_luigi_lean(Actor *obj);
static void dragohoho_spit_luigi_end(Actor *obj);

static void dragohoho_stone_mario_turn(Actor *obj);
static void dragohoho_stone_mario_inhale(Actor *obj);
static void dragohoho_stone_mario_lean(Actor *obj);
static void dragohoho_stone_mario_end(Actor *obj);
static void dragohoho_stone_luigi_turn(Actor *obj);
static void dragohoho_stone_luigi_inhale(Actor *obj);
static void dragohoho_stone_luigi_lean(Actor *obj);
static void dragohoho_stone_luigi_end(Actor *obj);

static void pillar_beam_reach(Actor *obj);
static void pillar_beam_fade(Actor *obj);
static void pillar_beam_charge(Actor *obj);
static void pillar_beam_end(Actor *obj);
static void pillar_beam_burn(Actor *obj);
static void sweep_beam_reach(Actor *obj);
static void sweep_beam_fade(Actor *obj);
static void sweep_beam_wait(Actor *obj);

static void spike_ball_start(Actor *obj);
static void spike_ball_first_hop(Actor *obj);
static void spike_ball_second_hop(Actor *obj);

static void hoohooros_beam_charge(Actor *obj);
static void hoohooros_beam_close_eyes(Actor *obj);
static void hoohooros_beam_end(Actor *obj);
static void sweep_beam_sweep(Actor *obj);
static void sweep_beam_past(Actor *obj);
static void sweep_beam_move_on(Actor *obj);

static void tolstar_throw_turn(Actor *obj);
static void tolstar_throw_lean(Actor *obj);
static void tolstar_throw_end(Actor *obj);

static void bowser_fire_start(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        sprite_set_action(obj, BOWSER_BREATHES_FIRE, SAME_SPRITE, 0);
        play_sound(SE_FLARE, -1);

        obj->sprite->endMode = ANIM_LOOP;
        obj->child = actor_spawn(obj->part, SPRITE_BOWSER_FIRE, obj->pos.x / ONE_PIXEL,
                                 obj->pos.y / ONE_PIXEL, obj->pos.z / ONE_PIXEL, obj->sprite->flipX, 1);
        sprite_set_action(obj->child, BOWSER_FIRE_GROWS, SAME_SPRITE, 0);
        obj->child->sprite->endMode = ANIM_HOLD_LAST;
        obj->child->drawGroup = -1;
        obj->state = bowser_fire_grow;
    }
}

/* ==========================================================================
 * Bowser's fire breath
 * ========================================================================== */

static void bowser_fire_go_home(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        actor_release(obj->child);
        play_sound(SE_ENEMY_CHARGE, -1);

        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, BOWSER_WALKS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->sprite->flipX = 0;
        obj->state = bowser_fire_end;
    }
}

bool bowser_fire(Actor *obj)
{
    obj->state = bowser_fire_approach;
    return true;
}

static void bowser_fire_approach(Actor *obj)
{
    Actor *target = obj->target;

    play_sound(SE_ENEMY_CHARGE, -1);
    obj->targetX = target->baseX + 72 * ONE_PIXEL;
    obj->targetY = target->baseY;
    obj->targetZ = target->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;

    start_motion(obj);
    sprite_set_action(obj, BOWSER_WALKS, SAME_SPRITE, 0);
    obj->state = bowser_fire_arrive;
}

static void bowser_fire_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        obj->timer = 24;
        actor_play_timed(obj, BOWSER_STANDS_UP, 32);
        obj->savedState = bowser_fire_inhale;
    }
}

static void bowser_fire_inhale(Actor *obj)
{
    sprite_set_action(obj, BOWSER_INHALES, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->state = bowser_fire_open_mouth;
    obj->timer = 30;
}

static void bowser_fire_open_mouth(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, BOWSER_OPENS_MOUTH, SAME_SPRITE, 0);
        obj->state = bowser_fire_start;
    }
}

static void bowser_fire_grow(Actor *obj)
{
    if (obj->child->sprite->animDone)
    {
        sprite_set_action(obj->child, BOWSER_FIRE_BURNS, SAME_SPRITE, 0);
        obj->child->sprite->endMode = ANIM_LOOP;
        obj->timer = 8;
        obj->state = bowser_fire_burn;
    }
}

/* Hurts the hero in every one of 8 frames, unless they are up in the air or hurt already. */
static void bowser_fire_burn(Actor *obj)
{
    Actor *target = obj->target;

    if (!target->hurt && target->pos.z == 0)
        enemy_attack_hit(obj, target, FACE_UNKNOWN);

    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, BOWSER_CLOSES_MOUTH, SAME_SPRITE, 0);
        sprite_set_action(obj->child, BOWSER_FIRE_GOES_OUT, SAME_SPRITE, 0);
        obj->child->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = bowser_fire_go_home;
    }
}

static void bowser_fire_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        obj->sprite->flipX = 1;
        actor_end_attack(obj);
    }
}

/* A new shot becomes the child of the one who shoots and takes its script arguments */
static void shot_attach(Actor *obj, Actor *shot)
{
    obj->child = shot;
    shot->drawGroup = -1;
    shot->shadow = 1;
    shot->work[0] = obj->work[0];
    shot->work[1] = obj->work[1];
    shot->work[2] = obj->work[2];
    shot->work[3] = obj->work[3];
}

/* The shot flies to its target point */
static void shot_fly(Actor *shot, Actor *obj)
{
    shot->arrived = 1;
    shot->motionSpeed = 0x300;
    shot->motionStart = 0;
    start_motion(shot);
    shot->attack = obj->attack;
    contact_list_add(shot, NULL);
}

/* ==========================================================================
 * Fawful's shots at Mario and Luigi
 * ========================================================================== */

static void fawful_shoot_mario_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FAWFUL_FIRES_AT_MARIO, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_SHOOT, -1);
        obj->state = fawful_shoot_mario_end;

        /* The shot leaves the headgear for the place of the hero. */
        Actor *target;
        Actor *shot;

        target = obj->target;
        shot = actor_spawn(obj->part, SPRITE_ENERGY_BALL, obj->pos.x / ONE_PIXEL - 12, obj->pos.y / ONE_PIXEL,
                           obj->pos.z / ONE_PIXEL + 50, 1, 1);
        shot_attach(obj, shot);

        shot->targetX = target->part->homeX;
        shot->targetY = target->part->homeY;
        shot->targetZ = target->part->homeZ;
        shot_fly(shot, obj);
        shot->state = fawful_shot_land;
    }
}

static void fawful_shot_land(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_SHOT_BURST, -1);
        sprite_set_action(obj, FAWFUL_SHOT_BURSTS, SAME_SPRITE, 0);
        contact_list_remove(obj);
        obj->state = fawful_shot_burst;
    }
}

static void fawful_shot_burst(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_release(obj);
}

static void fawful_shoot_luigi_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FAWFUL_FIRES_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = fawful_shoot_luigi_end;
        play_sound(SE_ENEMY_SHOOT, -1);

        /* The shot leaves the headgear for the place of the hero. */
        Actor *target;
        Actor *shot;

        target = obj->target;
        shot = actor_spawn(obj->part, SPRITE_ENERGY_BALL, obj->pos.x / ONE_PIXEL - 12, obj->pos.y / ONE_PIXEL,
                           obj->pos.z / ONE_PIXEL + 50, 1, 1);
        shot_attach(obj, shot);

        shot->targetX = target->part->homeX;
        shot->targetY = target->part->homeY;
        shot->targetZ = target->part->homeZ;
        shot_fly(shot, obj);
        shot->state = fawful_shot_land;
    }
}

bool fawful_shoot_mario(Actor *obj)
{
    obj->state = fawful_shoot_mario_turn;
    return true;
}

static void fawful_shoot_mario_turn(Actor *obj)
{
    obj->timer = 3;
    actor_play_timed(obj, FAWFUL_LIFTS_HEADGEAR_AT_MARIO, 3);
    obj->savedState = fawful_shoot_mario_charge;
}

static void fawful_shoot_mario_charge(Actor *obj)
{
    sprite_set_action(obj, FAWFUL_CHARGES_AT_MARIO, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->timer = 12;
    obj->state = fawful_shoot_mario_lean;
}

static void fawful_shoot_mario_lean(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, FAWFUL_AIMS_AT_MARIO, SAME_SPRITE, 0);
        obj->state = fawful_shoot_mario_fire;
    }
}

static void fawful_shoot_mario_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

bool fawful_shoot_luigi(Actor *obj)
{
    obj->state = fawful_shoot_luigi_turn;
    return true;
}

static void fawful_shoot_luigi_turn(Actor *obj)
{
    obj->timer = 3;
    actor_play_timed(obj, FAWFUL_LIFTS_HEADGEAR_AT_LUIGI, 3);
    obj->savedState = fawful_shoot_luigi_charge;
}

static void fawful_shoot_luigi_charge(Actor *obj)
{
    sprite_set_action(obj, FAWFUL_CHARGES_AT_LUIGI, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->timer = 12;
    obj->state = fawful_shoot_luigi_lean;
}

static void fawful_shoot_luigi_lean(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, FAWFUL_AIMS_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = fawful_shoot_luigi_fire;
    }
}

static void fawful_shoot_luigi_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

/* ==========================================================================
 * Fawful's ram
 * ========================================================================== */

static void fawful_ram_back_off(Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        obj->targetX = obj->baseX + 48 * ONE_PIXEL;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x600;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, FAWFUL_WALKS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = enemy_go_home_when_there;
    }
}

bool fawful_ram(Actor *obj)
{
    obj->state = fawful_ram_approach;
    obj->onHit = fawful_ram_stop;
    return true;
}

static void fawful_ram_approach(Actor *obj)
{
    Actor *target = obj->target;

    obj->targetX = target->baseX + 48 * ONE_PIXEL;
    obj->targetY = target->baseY;
    obj->targetZ = target->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, FAWFUL_WALKS, SAME_SPRITE, 0);
    play_sound(SE_ENEMY_RUN, -1);
    obj->sprite->endMode = ANIM_LOOP;
    obj->state = fawful_ram_charge;
}

static void fawful_ram_charge(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        contact_list_add_enemy(obj);
        obj->timer = 24;
        actor_play_timed(obj, FAWFUL_LAUGHS, 0);
        obj->savedState = fawful_ram_run;
    }
}

static void fawful_ram_run(Actor *obj)
{
    Actor *target = obj->target;

    obj->targetX = target->baseX;
    obj->targetY = target->baseY;
    obj->targetZ = obj->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);

    obj->timer = 10;
    sprite_set_action(obj, FAWFUL_RAMS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    play_sound(SE_APPARITION, -1);
    obj->state = fawful_ram_back_off;
}

/* The hit ends the run. */
static void fawful_ram_stop(Actor *obj)
{
    obj->motionLeft = 0;
    obj->timer = 0;
    sprite_set_action(obj, FAWFUL_WALKS, SAME_SPRITE, 0);
    obj->state = fawful_ram_back_off;
}

/* ==========================================================================
 * Dragohoho spits fire at the heroes
 * ========================================================================== */

/* Dragohoho spits a shot at Mario once its spit animation is over; the shot flies to a spot near him. */
static void dragohoho_spit_mario_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, DRAGOHOHO_SPITS_AT_MARIO, SAME_SPRITE, 0);
        obj->state = dragohoho_spit_mario_end;
        play_sound(SE_ENEMY_SHOOT, -1);

        /* the shot starts at Dragohoho's position */
        s32 x = obj->pos.x / ONE_PIXEL;
        s32 y = obj->pos.y / ONE_PIXEL;
        s32 z = obj->pos.z / ONE_PIXEL;
        Actor *target = obj->target;
        Actor *shot = actor_spawn(obj->part, SPRITE_DRAGOHOHO_SHOT, x - 12, y, z + 50, 1, 1);
        effect_spawn_at(EFFECT_DRAGOHOHO_SPITS, x, y, z, obj);
        shot_attach(obj, shot);

        /* the shot is set to fly to a spot near Mario */
        shot->timer = 0;
        shot->targetX = target->part->homeX - 32 * ONE_PIXEL;
        shot->targetY = target->part->homeY - 4 * ONE_PIXEL;
        shot->targetZ = target->part->homeZ + 16 * ONE_PIXEL;
        shot->arrived = 1;
        shot->motionSpeed = 0x400;
        shot->motionStart = 0;
        start_motion(shot);

        /* the shot hurts like Dragohoho does */
        shot->attack = obj->attack;
        contact_list_add(shot, NULL);
        shot->state = dragohoho_shot_land;
    }
}

static void dragohoho_shot_land(Actor *shot)
{
    if (shot->motionLeft == 0)
    {
        play_sound(SE_SHOT_BURST, -1);
        effect_spawn_at(EFFECT_DRAGOHOHO_SHOT_BREAKS, shot->pos.x / ONE_PIXEL, shot->pos.y / ONE_PIXEL,
                        shot->pos.z / ONE_PIXEL, shot);
        actor_release(shot);
    }
}

/* Dragohoho spits a shot at Luigi once its spit animation is over; the shot flies to a spot near him. */
static void dragohoho_spit_luigi_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, DRAGOHOHO_SPITS_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = dragohoho_spit_luigi_end;
        play_sound(SE_ENEMY_SHOOT, -1);

        s32 x = obj->pos.x / ONE_PIXEL;
        s32 y = obj->pos.y / ONE_PIXEL;
        s32 z = obj->pos.z / ONE_PIXEL;
        Actor *target = obj->target;
        Actor *shot = actor_spawn(obj->part, SPRITE_DRAGOHOHO_SHOT, x - 10, y, z + 40, 1, 1);
        effect_spawn_at(EFFECT_DRAGOHOHO_SPITS, x, y, z, obj);
        shot_attach(obj, shot);

        shot->timer = 0;
        shot->targetX = target->part->homeX - 32 * ONE_PIXEL;
        shot->targetY = target->part->homeY + 4 * ONE_PIXEL;
        shot->targetZ = target->part->homeZ + 18 * ONE_PIXEL;
        shot->arrived = 1;
        shot->motionSpeed = 0x400;
        shot->motionStart = 0;
        start_motion(shot);

        shot->attack = obj->attack;
        contact_list_add(shot, NULL);
        shot->state = dragohoho_shot_land;
    }
}

bool dragohoho_spit_mario(Actor *obj)
{
    obj->state = dragohoho_spit_mario_turn;
    return true;
}

static void dragohoho_spit_mario_turn(Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, DRAGOHOHO_PUFFS_UP_AT_MARIO, 5);
    obj->savedState = dragohoho_spit_mario_inhale;
}

static void dragohoho_spit_mario_inhale(Actor *obj)
{
    sprite_set_action(obj, DRAGOHOHO_HOLDS_BREATH_AT_MARIO, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->timer = 45;
    obj->state = dragohoho_spit_mario_lean;
}

static void dragohoho_spit_mario_lean(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, DRAGOHOHO_AIMS_AT_MARIO, SAME_SPRITE, 0);
        obj->state = dragohoho_spit_mario_fire;
    }
}

static void dragohoho_spit_mario_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

bool dragohoho_spit_luigi(Actor *obj)
{
    obj->state = dragohoho_spit_luigi_turn;
    return true;
}

static void dragohoho_spit_luigi_turn(Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, DRAGOHOHO_PUFFS_UP_AT_LUIGI, 5);
    obj->savedState = dragohoho_spit_luigi_inhale;
}

static void dragohoho_spit_luigi_inhale(Actor *obj)
{
    sprite_set_action(obj, DRAGOHOHO_HOLDS_BREATH_AT_LUIGI, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->timer = 45;
    obj->state = dragohoho_spit_luigi_lean;
}

static void dragohoho_spit_luigi_lean(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, DRAGOHOHO_AIMS_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = dragohoho_spit_luigi_fire;
    }
}

static void dragohoho_spit_luigi_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

/* ==========================================================================
 * Dragohoho throws stones
 * ========================================================================== */

static void dragohoho_stone_mario_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, DRAGOHOHO_SPITS_AT_MARIO, SAME_SPRITE, 0);
        obj->state = dragohoho_stone_mario_end;
        play_sound(SE_ENEMY_SHOOT, -1);

        s32 x = obj->pos.x / ONE_PIXEL;
        s32 y = obj->pos.y / ONE_PIXEL;
        s32 z = obj->pos.z / ONE_PIXEL;
        Actor *target = obj->target;
        Actor *shot = actor_spawn(obj->part, SPRITE_DRAGOHOHO_SHOT, x - 12, y, z + 50, 1, 1);
        effect_spawn_at(EFFECT_DRAGOHOHO_SPITS_STONE, x, y, z, obj);
        shot_attach(obj, shot);

        shot->timer = 0;
        shot->targetX = target->part->homeX + obj->work[PLACE_X] * ONE_PIXEL;
        shot->targetY = target->part->homeY + obj->work[PLACE_Y] * ONE_PIXEL;
        shot->targetZ = target->part->homeZ + obj->work[PLACE_Z] * ONE_PIXEL;
        shot_fly(shot, obj);
        shot->state = dragohoho_shot_land;
    }
}

/* The arguments: where the stone lands, in pixels from the hero. The Hoho Stones use this too. */
bool dragohoho_stone_mario(Actor *obj)
{
    obj->state = dragohoho_stone_mario_turn;
    return true;
}

static void dragohoho_stone_mario_turn(Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, DRAGOHOHO_PUFFS_UP_AT_MARIO, 5);
    obj->savedState = dragohoho_stone_mario_inhale;
}

static void dragohoho_stone_mario_inhale(Actor *obj)
{
    sprite_set_action(obj, DRAGOHOHO_HOLDS_BREATH_AT_MARIO, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->timer = 45;
    obj->state = dragohoho_stone_mario_lean;
}

static void dragohoho_stone_mario_lean(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, DRAGOHOHO_AIMS_AT_MARIO, SAME_SPRITE, 0);
        obj->state = dragohoho_stone_mario_fire;
    }
}

static void dragohoho_stone_mario_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

static void dragohoho_stone_luigi_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, DRAGOHOHO_SPITS_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = dragohoho_stone_luigi_end;
        play_sound(SE_ENEMY_SHOOT, -1);

        s32 x = obj->pos.x / ONE_PIXEL;
        s32 y = obj->pos.y / ONE_PIXEL;
        s32 z = obj->pos.z / ONE_PIXEL;
        Actor *target = obj->target;
        Actor *shot = actor_spawn(obj->part, SPRITE_DRAGOHOHO_SHOT, x - 10, y, z + 22, 1, 1);
        effect_spawn_at(EFFECT_DRAGOHOHO_SPITS_STONE, x, y, z, obj);
        shot_attach(obj, shot);

        shot->timer = 0;
        shot->targetX = target->part->homeX + obj->work[PLACE_X] * ONE_PIXEL;
        shot->targetY = target->part->homeY + obj->work[PLACE_Y] * ONE_PIXEL;
        shot->targetZ = target->part->homeZ + obj->work[PLACE_Z] * ONE_PIXEL;
        shot_fly(shot, obj);
        shot->hitOnce = obj->hitOnce;
        shot->skipHurt = obj->skipHurt;
        shot->state = dragohoho_shot_land;
    }
}

bool dragohoho_stone_luigi(Actor *obj)
{
    obj->state = dragohoho_stone_luigi_turn;
    return true;
}

static void dragohoho_stone_luigi_turn(Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, DRAGOHOHO_PUFFS_UP_AT_LUIGI, 5);
    obj->savedState = dragohoho_stone_luigi_inhale;
}

static void dragohoho_stone_luigi_inhale(Actor *obj)
{
    sprite_set_action(obj, DRAGOHOHO_HOLDS_BREATH_AT_LUIGI, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->timer = 45;
    obj->state = dragohoho_stone_luigi_lean;
}

static void dragohoho_stone_luigi_lean(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, DRAGOHOHO_AIMS_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = dragohoho_stone_luigi_fire;
    }
}

static void dragohoho_stone_luigi_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

/* ==========================================================================
 * Beams: a chain of nodes between two points
 * ========================================================================== */

/* Lays the chain between the eyes and the beam's end and turns its sprite that way. Returns the whole length
 * while the beam still grows. */
static s32 beam_stretch(Actor *obj)
{
    s32 length;

    /* Lays the nodes between the start and the front of the beam and turns the sprite that way. length
     * becomes the whole length while the beam still grows; once it has arrived (child is the hit actor) it is
     * not set. */
    SpriteNode *node;
    s32 toX, toY;
    s32 toH;
    s32 odd;

    /* the beam runs from its source to the hit actor, or to the aim point while it grows */
    Actor *tmpl = &obj->part->body;
    s32 fromX = obj->targetX / ONE_PIXEL;
    s32 fromY = obj->targetY / ONE_PIXEL;
    s32 fromH = obj->targetZ / ONE_PIXEL;

    /* the beam has arrived: its end is the hit actor */
    if (obj->child != NULL)
    {
        toX = obj->child->baseX / ONE_PIXEL;
        toY = obj->child->baseY / ONE_PIXEL;
        toH = obj->child->baseZ / ONE_PIXEL;
    }
    else
    {
        toX = tmpl->targetX / ONE_PIXEL;
        toY = tmpl->targetY / ONE_PIXEL;
        toH = tmpl->targetZ / ONE_PIXEL;
    }

    /* the two ends are turned to screen positions */
    world_to_screen(&fromX, &fromY, &fromH, 0);
    world_to_screen(&toX, &toY, &toH, 0);
    s32 dx = fromX - toX;
    s32 dy = fromY - toY;
    s32 len = gSqrt(dx * dx + dy * dy);
    s32 cosScaled = DIV(dx << 8, len);
    s32 sinScaled = DIV(dy << 8, len);

    /* the direction of the beam is stored for the sprite */
    tmpl->dx = cosScaled;
    tmpl->dy = sinScaled;

    /* the sprite is turned the same way */
    OamAffineParams *affine = &gSys.affine[gSys.oamBank][obj->node->layer];
    affine->pa = cosScaled;
    affine->pb = sinScaled;
    affine->pc = -sinScaled;
    affine->pd = cosScaled;

    s32 startX = obj->targetX;
    s32 startY = obj->targetY;
    s32 startH = obj->targetZ;

    /* the beam has arrived: its nodes are spread evenly on the line to the hit actor */
    if (obj->child != NULL)
    {
        s32 endX = obj->child->baseX;
        s32 endY = obj->child->baseY;
        s32 endH = obj->child->baseZ;
        s32 ofsX = endX - startX;
        s32 ofsY = endY - startY;
        s32 ofsH = endH - startH;

        for (node = &obj->pos, odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + DIV(ofsX * odd, 26);
            node->y = startY + DIV(ofsY * odd, 26);
            node->z = startH + DIV(ofsH * odd, 26);
        }
    }
    else
    {
        s32 endX = tmpl->targetX;
        s32 endY = tmpl->targetY;
        s32 endH = tmpl->targetZ;
        s32 stepX = (endX - startX) / 8;
        s32 stepY = (endY - startY) / 8;
        s32 stepH = (endH - startH) / 8;

        /* the length is eight steps of the way to the aim point */
        s32 dist = gSqrt(stepX * stepX + stepY * stepY + stepH * stepH);
        length = dist << 3;
        s32 speed = obj->dx;
        stepX *= speed;
        stepY *= speed;
        stepH *= speed;
        dist *= 13;

        /* the nodes move out along the way at the beam's speed */
        for (node = &obj->pos, odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + DIV(stepX * odd, dist);
            node->y = startY + DIV(stepY * odd, dist);
            node->z = startH + DIV(stepH * odd, dist);
        }
    }

    return length;
}

/* Makes a new object the beam of obj, still without length (u.dx) */
static void beam_init(Actor *obj, Actor *beam)
{
    obj->child = beam;
    beam->dx = 0;
    beam->noShadow = 1;
    beam->targetX = beam->baseX;
    beam->targetY = beam->baseY;
    beam->targetZ = beam->baseZ;
    beam->drawGroup = 0;
    beam->side = SIDE_OUT;
    beam->target = obj->target;

    /* the attack's own values go on with it (Actor.work) */
    beam->work[0] = obj->work[0];
    beam->work[1] = obj->work[1];
    beam->work[2] = obj->work[2];
    beam->work[3] = obj->work[3];
}

/* ==========================================================================
 * Pillar and Hoohooros beams
 * ========================================================================== */

/* A Pillar fires its beam at the hero when its timer has run out; the beam then reaches toward the hero. */
static void pillar_beam_shoot(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        /* Creates the beam of a Hoohooros or a Pillar at its eyes. */
        Actor *beam = actor_spawn(obj->part, SPRITE_BEAM, obj->pos.x / ONE_PIXEL - 10, obj->pos.y / ONE_PIXEL,
                                  obj->pos.z / ONE_PIXEL + 24, obj->sprite->flipX, 1);

        /* the beam belongs to the pillar that shoots it */
        beam_init(obj, beam);
        draw_node_take_for_actor(beam);
        beam->node->layer = gWorld->affineNext--;

        /* The nodes of a beam, all at its start */
        SpriteNode *link = &beam->pos;
        s32 i;

        for (i = 0; i < 11; i++)
        {
            link->next = sprite_node_alloc(beam->pos.x, beam->pos.y, beam->pos.z);
            link = link->next;
        }

        /* the last node ends the chain */
        link->next = NULL;
        beam->state = pillar_beam_reach;

        /* the beam aims at the hero's home spot */
        ActorPart *targetPart = obj->target->part;
        obj->targetX = targetPart->homeX;
        obj->targetY = targetPart->homeY;
        obj->targetZ = targetPart->homeZ;
        sprite_set_action(obj, PILLAR_SHOOTS, SAME_SPRITE, 0);

        /* the pillar goes on to its end, with a short wait */
        obj->state = pillar_beam_end;
        obj->timer = 6;
        play_sound(SE_BEAM_STARTS, -1);
        play_sound(SE_ENEMY_BEAM, -1);
    }
}

/* The beam of a Pillar or Hoohooros grows from its eyes toward the hero until it reaches him. */
static void pillar_beam_reach(Actor *obj)
{
    /* each frame the beam grows by its speed */
    obj->dx += obj->work[BEAM_SHOT_SPEED] << 7;

    /* the nodes are laid out; length is how far the beam reaches */
    s32 length = beam_stretch(obj);
    if ((obj->dx << 1) >= length)
    {
        /* The beam has arrived: what burns the hero stands at its front for a while. */
        ActorPart *part = obj->part;
        Actor *owner = &part->body;
        Actor *flame = actor_spawn(part, SPRITE_BEAM, owner->targetX / ONE_PIXEL, owner->targetY / ONE_PIXEL,
                                   owner->targetZ / ONE_PIXEL, 0, 1);

        /* a flame burns the ground where the beam ends */
        sprite_set_action(flame, BEAM_HITS_GROUND, SAME_SPRITE, 0);
        flame->drawGroup = -1;
        flame->noShadow = 1;
        flame->side = SIDE_OUT;
        flame->target = owner->target;
        flame->attack = owner->attack;

        /* the flame hurts like the beam */
        contact_list_add(flame, NULL);
        flame->hitOnce = owner->hitOnce;
        flame->skipHurt = owner->skipHurt;
        flame->sprite->endMode = ANIM_LOOP;
        flame->state = pillar_beam_burn;
        flame->timer = 6;

        /* the flame is the child of the beam; the beam starts to fade */
        obj->child = flame;
        obj->timer = 16;
        obj->state = pillar_beam_fade;
    }
}

/* In the last 18 frames the beam gets thinner. */
static void pillar_beam_fade(Actor *obj)
{
    beam_stretch(obj);
    obj->timer--;

    if (obj->timer <= 18)
    {
        s32 cosScaled = DIV(obj->part->body.dx * 18, obj->timer);
        s32 sinScaled = DIV(obj->part->body.dy * 18, obj->timer);
        OamAffineParams *affine = &gSys.affine[gSys.oamBank][obj->node->layer];

        affine->pa = cosScaled;
        affine->pb = sinScaled;
        affine->pc = -sinScaled;
        affine->pd = cosScaled;

        if (obj->timer == 1)
        {
            obj->part->body.timer = 0;
            sound_stop_song(SE_ENEMY_BEAM);
            actor_release(obj);
        }
    }
}

bool pillar_beam(Actor *obj)
{
    obj->state = pillar_beam_charge;
    return true;
}

static void pillar_beam_charge(Actor *obj)
{
    obj->timer = 24;
    if (obj->target->part->id == PART_ID_MARIO)
        actor_play_timed(obj, PILLAR_STANDS_STILL, 0);
    if (obj->target->part->id == PART_ID_LUIGI)
        actor_play_timed(obj, PILLAR_SHOOTS, 0);

    obj->savedState = pillar_beam_shoot;
}

static void pillar_beam_end(Actor *obj)
{
    if (obj->timer == 0)
        actor_end_attack(obj);
}

static void pillar_beam_burn(Actor *obj)
{
    Actor *target = obj->target;

    if (!target->hurt && target->pos.z == 0)
        enemy_attack_hit(obj, target, FACE_UNKNOWN);

    if (obj->timer-- <= 0)
    {
        if (obj->part->body.child == NULL)
            obj->part->body.timer = 0;

        sound_stop_song(SE_ENEMY_BEAM);
        actor_release(obj);
    }
}

/* The beam is a chain of 13 points. It starts 32 pixels outside the attacked hero and sweeps to the other
 * one. */
static void hoohooros_beam_shoot(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        s16 offsetH;
        s16 offsetY;
        s16 offsetX;
        Actor *beam = actor_spawn(obj->part, SPRITE_BEAM, obj->pos.x / ONE_PIXEL - 10, obj->pos.y / ONE_PIXEL,
                                  obj->pos.z / ONE_PIXEL + 24, obj->sprite->flipX, 1);

        /* the beam belongs to the Hoohooros */
        beam_init(obj, beam);
        SpriteNode *link = &beam->pos;
        beam->node = draw_node_take();
        beam->node->sprite = beam->sprite;
        beam->node->chain = link;
        beam->node->layer = gWorld->affineNext--;
        link = &beam->pos;

        for (s32 i = 0; i < 11; i++)
        {
            link->next = sprite_node_alloc(beam->pos.x, beam->pos.y, beam->pos.z);
            link = link->next;
        }

        link->next = NULL;
        beam->state = sweep_beam_reach;
        ActorPart *mario = obj->target->part;

        /* Mario's part comes right before Luigi's in the list */
        if (mario->id == PART_ID_LUIGI)
            mario--;

        ActorPart *luigi = mario + 1;

        /* (14, -32) is the way from Luigi's place to Mario's */
        s32 dx = 14, dy = -32;
        set_velocity_3d(&offsetX, &offsetY, &offsetH, dx, dy, 0, 0x2000);

        /* aimed at Luigi: the offset is turned around */
        if (obj->target->part == luigi)
        {
            offsetX = -offsetX;
            offsetY = -offsetY;
            offsetH = -offsetH;
        }

        /* the end of the beam is the hero's home spot plus the offset */
        ActorPart *targetPart = obj->target->part;
        obj->targetX = targetPart->homeX + offsetX;
        obj->targetY = targetPart->homeY + offsetY;
        obj->targetZ = targetPart->homeZ + offsetH;
        sprite_set_action(obj, HOOHOOROS_SHOOTS, SAME_SPRITE, 0);

        /* the next step: the eyes close before the beam */
        obj->timer = 1;
        obj->state = hoohooros_beam_close_eyes;
        play_sound(SE_BEAM_STARTS, -1);
        play_sound(SE_ENEMY_BEAM, -1);
    }
}

/* The beam of a sweep grows to its end; there a light burns the ground, and the beam fades. */
static void sweep_beam_reach(Actor *obj)
{
    /* the beam grows by a fixed step each frame */
    obj->dx += 0x300;
    s32 pathLength = beam_stretch(obj);

    /* the beam has not reached its end yet */
    if ((obj->dx << 1) < pathLength)
        return;

    ActorPart *part = obj->part;
    Actor *body = &part->body;
    Actor *light = actor_spawn(part, SPRITE_BEAM, body->targetX / ONE_PIXEL, body->targetY / ONE_PIXEL,
                               body->targetZ / ONE_PIXEL, 0, 1);
    sprite_set_action(light, BEAM_HITS_GROUND, SAME_SPRITE, 0);
    light->sprite->endMode = ANIM_LOOP;

    /* the light has no shadow and hurts like the beam */
    light->drawGroup = -1;
    light->target = body->target;
    light->noShadow = 1;
    light->attack = body->attack;
    contact_list_add(light, NULL);
    light->hitOnce = body->hitOnce;
    light->skipHurt = body->skipHurt;
    light->timer = 60;
    light->state = sweep_beam_wait;

    /* the beam keeps the light as its child and fades */
    obj->child = light;
    obj->timer = 0;
    obj->state = sweep_beam_fade;
}

static void sweep_beam_fade(Actor *obj)
{
    beam_stretch(obj);

    if (obj->timer != 0)
    {
        obj->timer--;
        s32 cosScaled = DIV(obj->part->body.dx << 4, obj->timer);
        s32 sinScaled = DIV(obj->part->body.dy << 4, obj->timer);

        OamAffineParams *affine = &gSys.affine[gSys.oamBank][obj->node->layer];
        affine->pa = cosScaled;
        affine->pb = sinScaled;
        affine->pc = -sinScaled;
        affine->pd = cosScaled;

        if (obj->timer <= 1)
        {
            sound_stop_song(SE_ENEMY_BEAM);
            obj->part->body.timer = 0;
            actor_release(obj->child);
            actor_release(obj);
        }
    }
}

static void sweep_beam_wait(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        ActorPart *part;

        if (obj->target->part->id == PART_ID_LUIGI)
            part = obj->target->part - 1;
        else
            part = obj->target->part + 1;

        obj->targetX = part->homeX;
        obj->targetY = part->homeY;
        obj->targetZ = part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = sweep_beam_sweep;
    }
}

/* ==========================================================================
 * Tolstar throws spiked balls
 * ========================================================================== */

/* How long Tolstar leans back. */
static s32 throw_lean_frames(Actor *obj)
{
    switch (obj->ground)
    {
    case THROW_LOW_LUIGI:
        return 24;
    case THROW_LOW_MARIO:
        return 24;
    case THROW_HIGH_MARIO:
        return 24;
    case THROW_HIGH_LUIGI:
        return 24;
    }
}

static void tolstar_throw_swing(Actor *obj)
{
    play_sound(SE_SWING, -1);

    switch (obj->ground)
    {
    case THROW_LOW_LUIGI:
        sprite_set_action(obj, TOLSTAR_HOLDS_BALL_FOR_LUIGI, SAME_SPRITE, 0);
        break;

    case THROW_LOW_MARIO:
    case THROW_HIGH_MARIO:
        sprite_set_action(obj, TOLSTAR_HOLDS_BALL_FOR_MARIO, SAME_SPRITE, 0);
        break;

    case THROW_HIGH_LUIGI:
        sprite_set_action(obj, TOLSTAR_HOLDS_BALL_FOR_LUIGI, SAME_SPRITE, 0);
        break;
    }

    obj->sprite->endMode = ANIM_LOOP;
    obj->timer = throw_lean_frames(obj);
    obj->state = tolstar_throw_lean;
}

/* How far to the left of Tolstar the ball leaves its hand. */
static s32 ball_offset_x(Actor *obj)
{
    switch (obj->ground)
    {
    case THROW_LOW_LUIGI:
        return 27;
    case THROW_LOW_MARIO:
        return 53;
    case THROW_HIGH_MARIO:
        return 53;
    case THROW_HIGH_LUIGI:
        return 27;
    }
}

/* How far below Tolstar's middle it does. */
static s32 ball_offset_y(Actor *obj)
{
    switch (obj->ground)
    {
    case THROW_LOW_LUIGI:
        return -5;
    case THROW_LOW_MARIO:
        return -9;
    case THROW_HIGH_MARIO:
        return -9;
    case THROW_HIGH_LUIGI:
        return -5;
    }
}

/* Tolstar's throwing animation is over: he recovers, and a spiked ball leaves his hand. */
static void tolstar_throw_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        /* he recovers in the way of the throw: low or high, at Mario or Luigi */
        switch (obj->ground)
        {
        case THROW_LOW_LUIGI:
            sprite_set_action(obj, TOLSTAR_RECOVERS_FROM_LUIGI, SAME_SPRITE, 0);
            break;

        case THROW_LOW_MARIO:
        case THROW_HIGH_MARIO:
            sprite_set_action(obj, TOLSTAR_RECOVERS_FROM_MARIO, SAME_SPRITE, 0);
            break;

        case THROW_HIGH_LUIGI:
            sprite_set_action(obj, TOLSTAR_RECOVERS_FROM_LUIGI, SAME_SPRITE, 0);
            break;
        }

        /* Tolstar's part of the throw ends here */
        obj->state = tolstar_throw_end;
        play_sound(SE_ENEMY_ROLL, -1);
        Actor *target = obj->target;

        /* the ball starts at Tolstar's hand */
        s32 x = obj->pos.x / ONE_PIXEL - ball_offset_x(obj);
        s32 y = obj->pos.y / ONE_PIXEL + ball_offset_y(obj);
        Actor *ball = actor_spawn(obj->part, SPRITE_TOLSTAR_BALL, x, y, obj->pos.z / ONE_PIXEL, 1, 1);
        shot_attach(obj, ball);

        /* the ball takes the attack and the target of the throw */
        ball->attack = obj->attack;
        ball->ground = obj->ground;
        ball->target = target;
        spike_ball_start(ball);
    }
}

/* How far behind the hero a ball would land without its first hop, in pixels. */
static s32 throw_overshoot(Actor *obj)
{
    switch (obj->ground)
    {
    case THROW_LOW_MARIO:
        return 0;
    case THROW_LOW_LUIGI:
        return 0;
    case THROW_HIGH_MARIO:
        return 26;
    case THROW_HIGH_LUIGI:
        return 30;
    }
}

/* The height of the ball's hops, in pixels. */
static s32 throw_apex(Actor *obj)
{
    switch (obj->ground)
    {
    case THROW_LOW_MARIO:
        return 20;
    case THROW_LOW_LUIGI:
        return 20;
    case THROW_HIGH_MARIO:
        return 55;
    case THROW_HIGH_LUIGI:
        return 55;
    }
}

/* How fast the ball flies. */
static s32 throw_speed(Actor *obj)
{
    switch (obj->ground)
    {
    case THROW_LOW_MARIO:
        return 0x400;
    case THROW_LOW_LUIGI:
        return 0x400;
    case THROW_HIGH_MARIO:
        return 0x600;
    case THROW_HIGH_LUIGI:
        return 0x600;
    }
}

/* The factor on that speed. */
static s32 throw_speed_scale(Actor *obj)
{
    switch (obj->ground)
    {
    case THROW_LOW_MARIO:
        return 0x100;
    case THROW_LOW_LUIGI:
        return 0x100;
    case THROW_HIGH_MARIO:
        return 0x100;
    case THROW_HIGH_LUIGI:
        return 0x100;
    }
}

/* ==========================================================================
 * The spiked ball's hops
 * ========================================================================== */

static void spike_ball_start(Actor *obj)
{
    Actor *target = obj->target;
    s32 dx = (target->part->homeX - obj->baseX) / 4;
    s32 dy = (target->part->homeY - obj->baseY) / 4;
    s32 dist = gSqrt(dx * dx + dy * dy);

    obj->targetX = obj->baseX + DIV(dx * (dist + throw_overshoot(obj) * 64), dist) * 2;
    obj->targetY = obj->baseY + DIV(dy * (dist + throw_overshoot(obj) * 64), dist) * 2;
    obj->targetZ = target->part->homeZ;

    s32 riseH = throw_apex(obj) * ONE_PIXEL - obj->baseZ;
    if (riseH <= 0)
        riseH = 1;

    s32 speed = throw_speed(obj) * throw_speed_scale(obj) / 256;
    obj->dhStep =
        jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      obj->targetZ - obj->baseZ, riseH, speed, 0x100, NULL);
    contact_list_add(obj, NULL);
    obj->state = spike_ball_first_hop;
}

/* The spiked ball's first hop ends on the ground; from there it aims past the hero and hops on. */
static void spike_ball_first_hop(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x += obj->dx;
    obj->pos.y += obj->dy;
    obj->pos.z += obj->dh;

    /* the ball has come down to the ground */
    if (obj->targetZ >= obj->pos.z)
    {
        obj->pos.x = obj->targetX;
        obj->pos.y = obj->targetY;
        obj->pos.z = obj->targetZ;

        /* the second hop aims past the hero by the overshoot */
        Actor *target = obj->target;
        s32 dx = (target->part->homeX - obj->baseX) / 4;
        s32 dy = (target->part->homeY - obj->baseY) / 4;
        s32 dist = gSqrt(dx * dx + dy * dy);
        obj->targetX = obj->baseX + DIV(dx * (dist + throw_overshoot(obj) * 64), dist) * 4;
        obj->targetY = obj->baseY + DIV(dy * (dist + throw_overshoot(obj) * 64), dist) * 4;
        obj->targetZ = target->part->homeZ;

        /* the height and the speed of the second hop */
        s32 apexH = throw_apex(obj) * ONE_PIXEL;
        s32 speed = throw_speed(obj) * throw_speed_scale(obj) / 256;
        obj->dhStep =
            jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                          obj->targetZ - obj->baseZ, apexH, speed, 0x100, NULL);
        obj->state = spike_ball_second_hop;
    }
}

static void spike_ball_second_hop(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x += obj->dx;
    obj->pos.y += obj->dy;
    obj->pos.z += obj->dh;

    if (obj->targetZ >= obj->pos.z)
    {
        effect_spawn_at(EFFECT_TOLSTAR_BALL_BURSTS, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);
        sound_stop_song(SE_ENEMY_ROLL);
        play_sound(SE_SHOT_BURST, -1);
        actor_release(obj);
    }
}

bool hoohooros_beam(Actor *obj)
{
    obj->state = hoohooros_beam_charge;
    return true;
}

static void hoohooros_beam_charge(Actor *obj)
{
    obj->timer = 12;
    actor_play_timed(obj, HOOHOOROS_PUFFS_UP, 12);
    obj->savedState = hoohooros_beam_shoot;
}

static void hoohooros_beam_close_eyes(Actor *obj)
{
    if (obj->timer == 0)
    {
        sprite_set_action(obj, HOOHOOROS_SHRINKS, SAME_SPRITE, 0);
        obj->child->timer = 16;
        obj->state = hoohooros_beam_end;
    }
}

static void hoohooros_beam_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

/* Keeps the whole way as its velocity. */
static void sweep_beam_sweep(Actor *obj)
{
    obj->dx = obj->pos.x - obj->baseX;
    obj->dy = obj->pos.y - obj->baseY;
    obj->dh = obj->pos.z - obj->baseZ;
    obj->state = sweep_beam_past;
}

static void sweep_beam_past(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_BEAM);
        obj->part->body.timer = 0;
        obj->state = sweep_beam_move_on;
    }
}

static void sweep_beam_move_on(Actor *obj)
{
    obj->pos.x += obj->dx;
    obj->pos.y += obj->dy;
    obj->pos.z += obj->dh;
}

bool tolstar_throw_low_mario(Actor *obj)
{
    obj->state = tolstar_throw_turn;
    bool started = true;
    obj->ground = THROW_LOW_MARIO;
    return started;
}

bool tolstar_throw_low_luigi(Actor *obj)
{
    obj->state = tolstar_throw_turn;
    bool started = true;
    obj->ground = THROW_LOW_LUIGI;
    return started;
}

bool tolstar_throw_high_mario(Actor *obj)
{
    obj->state = tolstar_throw_turn;
    bool started = true;
    obj->ground = THROW_HIGH_MARIO;
    return started;
}

bool tolstar_throw_high_luigi(Actor *obj)
{
    obj->state = tolstar_throw_turn;
    bool started = true;
    obj->ground = THROW_HIGH_LUIGI;
    return started;
}

/* How long Tolstar takes to turn to the target with the ball. */
static s32 throw_turn_frames(Actor *obj)
{
    switch (obj->ground)
    {
    case THROW_LOW_MARIO:
        return 8;
    case THROW_LOW_LUIGI:
        return 8;
    case THROW_HIGH_MARIO:
        return 8;
    case THROW_HIGH_LUIGI:
        return 8;
    }
}

static void tolstar_throw_turn(Actor *obj)
{
    Actor *target = obj->target;

    obj->timer = throw_turn_frames(obj);
    if (target->part->id == PART_ID_MARIO)
        actor_play_timed(obj, TOLSTAR_TAKES_BALL_FOR_MARIO, 8);
    if (target->part->id == PART_ID_LUIGI)
        actor_play_timed(obj, TOLSTAR_TAKES_BALL_FOR_LUIGI, 8);

    obj->savedState = tolstar_throw_swing;
}

static void tolstar_throw_lean(Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        play_sound(SE_ITEM_THROWN, -1);

        switch (obj->ground)
        {
        case THROW_LOW_LUIGI:
            sprite_set_action(obj, TOLSTAR_THROWS_AT_LUIGI, SAME_SPRITE, 0);
            break;

        case THROW_LOW_MARIO:
        case THROW_HIGH_MARIO:
            sprite_set_action(obj, TOLSTAR_THROWS_AT_MARIO, SAME_SPRITE, 0);
            break;

        case THROW_HIGH_LUIGI:
            sprite_set_action(obj, TOLSTAR_THROWS_AT_LUIGI, SAME_SPRITE, 0);
            break;
        }

        obj->state = tolstar_throw_release;
    }
}

static void tolstar_throw_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}
