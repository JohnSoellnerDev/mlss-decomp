/* Attacks of the early bosses: Bowser's fire in the first battle, Fawful, Tolstar, Hoohooros and the pillars
 * that copy it, Dragohoho and the Hoho Stones. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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

static void bowser_fire_approach(struct Actor *obj);
static void bowser_fire_arrive(struct Actor *obj);
static void bowser_fire_inhale(struct Actor *obj);
static void bowser_fire_open_mouth(struct Actor *obj);
static void bowser_fire_grow(struct Actor *obj);
static void bowser_fire_burn(struct Actor *obj);
static void bowser_fire_end(struct Actor *obj);
static void fawful_shot_land(struct Actor *obj);
static void fawful_shot_burst(struct Actor *obj);
static void fawful_shoot_mario_turn(struct Actor *obj);
static void fawful_shoot_mario_charge(struct Actor *obj);
static void fawful_shoot_mario_lean(struct Actor *obj);
static void fawful_shoot_mario_end(struct Actor *obj);
static void fawful_shoot_luigi_turn(struct Actor *obj);
static void fawful_shoot_luigi_charge(struct Actor *obj);
static void fawful_shoot_luigi_lean(struct Actor *obj);
static void fawful_shoot_luigi_end(struct Actor *obj);
static void fawful_ram_approach(struct Actor *obj);
static void fawful_ram_charge(struct Actor *obj);
static void fawful_ram_run(struct Actor *obj);
static void fawful_ram_stop(struct Actor *obj);
static void dragohoho_shot_land(struct Actor *shot);
static void dragohoho_spit_mario_turn(struct Actor *obj);
static void dragohoho_spit_mario_inhale(struct Actor *obj);
static void dragohoho_spit_mario_lean(struct Actor *obj);
static void dragohoho_spit_mario_end(struct Actor *obj);
static void dragohoho_spit_luigi_turn(struct Actor *obj);
static void dragohoho_spit_luigi_inhale(struct Actor *obj);
static void dragohoho_spit_luigi_lean(struct Actor *obj);
static void dragohoho_spit_luigi_end(struct Actor *obj);
static void dragohoho_stone_mario_turn(struct Actor *obj);
static void dragohoho_stone_mario_inhale(struct Actor *obj);
static void dragohoho_stone_mario_lean(struct Actor *obj);
static void dragohoho_stone_mario_end(struct Actor *obj);
static void dragohoho_stone_luigi_turn(struct Actor *obj);
static void dragohoho_stone_luigi_inhale(struct Actor *obj);
static void dragohoho_stone_luigi_lean(struct Actor *obj);
static void dragohoho_stone_luigi_end(struct Actor *obj);
static void pillar_beam_reach(struct Actor *obj);
static void pillar_beam_fade(struct Actor *obj);
static void pillar_beam_charge(struct Actor *obj);
static void pillar_beam_end(struct Actor *obj);
static void pillar_beam_burn(struct Actor *obj);
static void sweep_beam_reach(struct Actor *obj);
static void sweep_beam_fade(struct Actor *obj);
static void sweep_beam_wait(struct Actor *obj);
static void spike_ball_start(struct Actor *obj);
static void spike_ball_first_hop(struct Actor *obj);
static void spike_ball_second_hop(struct Actor *obj);
static void hoohooros_beam_charge(struct Actor *obj);
static void hoohooros_beam_close_eyes(struct Actor *obj);
static void hoohooros_beam_end(struct Actor *obj);
static void sweep_beam_sweep(struct Actor *obj);
static void sweep_beam_past(struct Actor *obj);
static void sweep_beam_move_on(struct Actor *obj);
static void tolstar_throw_turn(struct Actor *obj);
static void tolstar_throw_lean(struct Actor *obj);
static void tolstar_throw_end(struct Actor *obj);

static void bowser_fire_start(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        sprite_set_action(obj, BOWSER_BREATHES_FIRE, SAME_SPRITE, 0);
        play_sound(SE_FLARE, -1);
        obj->sprite->endMode = ANIM_LOOP;
        obj->child = actor_spawn(obj->part, SPRITE_BOWSER_FIRE, obj->posX / ONE_PIXEL, obj->posY / ONE_PIXEL,
                                 obj->posZ / ONE_PIXEL, obj->sprite->flipX, 1);
        sprite_set_action(obj->child, BOWSER_FIRE_GROWS, SAME_SPRITE, 0);
        obj->child->sprite->endMode = ANIM_HOLD_LAST;

        obj->child->drawGroup = -1;

        obj->state = bowser_fire_grow;
    }
}

static void bowser_fire_go_home(struct Actor *obj)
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

s32 bowser_fire(struct Actor *obj)
{
    obj->state = bowser_fire_approach;
    return 1;
}

static void bowser_fire_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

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

static void bowser_fire_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        obj->timer = 24;
        actor_play_timed(obj, BOWSER_STANDS_UP, 32);
        obj->savedState = bowser_fire_inhale;
    }
}

static void bowser_fire_inhale(struct Actor *obj)
{
    sprite_set_action(obj, BOWSER_INHALES, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    obj->state = bowser_fire_open_mouth;
    obj->timer = 30;
}

static void bowser_fire_open_mouth(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, BOWSER_OPENS_MOUTH, SAME_SPRITE, 0);
        obj->state = bowser_fire_start;
    }
}

static void bowser_fire_grow(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->sprite->animDone)
    {
        sprite_set_action(child, BOWSER_FIRE_BURNS, SAME_SPRITE, 0);
        obj->child->sprite->endMode = ANIM_LOOP;
        obj->timer = 8;
        obj->state = bowser_fire_burn;
    }
}

/* Hurts the hero in every one of 8 frames, unless they are up in the air or hurt already. */
static void bowser_fire_burn(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->hurt && target->posZ == 0)
        enemy_attack_hit(obj, target, FACE_UNKNOWN);
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, BOWSER_CLOSES_MOUTH, SAME_SPRITE, 0);
        sprite_set_action(obj->child, BOWSER_FIRE_GOES_OUT, SAME_SPRITE, 0);
        obj->child->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = bowser_fire_go_home;
    }
}

static void bowser_fire_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        obj->sprite->flipX = 1;
        actor_end_attack(obj);
    }
}

/* A new shot becomes the child of the one who shoots and takes its script arguments */
static void shot_attach(struct Actor *obj, struct Actor *shot)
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
static void shot_fly(struct Actor *shot, struct Actor *obj)
{
    shot->arrived = 1;
    shot->motionSpeed = 0x300;
    shot->motionStart = 0;
    start_motion(shot);

    shot->attack = obj->attack;
    contact_list_add(shot, NULL);
}

static void fawful_shoot_mario_fire(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FAWFUL_FIRES_AT_MARIO, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_SHOOT, -1);
        obj->state = fawful_shoot_mario_end;

        /* The shot leaves the headgear for the place of the hero. */
        struct Actor *target;
        struct Actor *shot;

        target = obj->target;
        shot = actor_spawn(obj->part, SPRITE_ENERGY_BALL, obj->posX / ONE_PIXEL - 12, obj->posY / ONE_PIXEL,
                           obj->posZ / ONE_PIXEL + 50, 1, 1);
        shot_attach(obj, shot);

        shot->targetX = target->part->homeX;
        shot->targetY = target->part->homeY;
        shot->targetZ = target->part->homeZ;

        shot_fly(shot, obj);

        shot->state = fawful_shot_land;
    }
}

static void fawful_shot_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_SHOT_BURST, -1);
        sprite_set_action(obj, FAWFUL_SHOT_BURSTS, SAME_SPRITE, 0);
        contact_list_remove(obj);
        obj->state = fawful_shot_burst;
    }
}

static void fawful_shot_burst(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_release(obj);
}

static void fawful_shoot_luigi_fire(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FAWFUL_FIRES_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = fawful_shoot_luigi_end;
        play_sound(SE_ENEMY_SHOOT, -1);

        /* The shot leaves the headgear for the place of the hero. */
        struct Actor *target;
        struct Actor *shot;

        target = obj->target;
        shot = actor_spawn(obj->part, SPRITE_ENERGY_BALL, obj->posX / ONE_PIXEL - 12, obj->posY / ONE_PIXEL,
                           obj->posZ / ONE_PIXEL + 50, 1, 1);
        shot_attach(obj, shot);

        shot->targetX = target->part->homeX;
        shot->targetY = target->part->homeY;
        shot->targetZ = target->part->homeZ;

        shot_fly(shot, obj);

        shot->state = fawful_shot_land;
    }
}

s32 fawful_shoot_mario(struct Actor *obj)
{
    obj->state = fawful_shoot_mario_turn;
    return 1;
}

static void fawful_shoot_mario_turn(struct Actor *obj)
{
    obj->timer = 3;
    actor_play_timed(obj, FAWFUL_LIFTS_HEADGEAR_AT_MARIO, 3);
    obj->savedState = fawful_shoot_mario_charge;
}

static void fawful_shoot_mario_charge(struct Actor *obj)
{
    sprite_set_action(obj, FAWFUL_CHARGES_AT_MARIO, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    obj->timer = 12;
    obj->state = fawful_shoot_mario_lean;
}

static void fawful_shoot_mario_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, FAWFUL_AIMS_AT_MARIO, SAME_SPRITE, 0);
        obj->state = fawful_shoot_mario_fire;
    }
}

static void fawful_shoot_mario_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

s32 fawful_shoot_luigi(struct Actor *obj)
{
    obj->state = fawful_shoot_luigi_turn;
    return 1;
}

static void fawful_shoot_luigi_turn(struct Actor *obj)
{
    obj->timer = 3;
    actor_play_timed(obj, FAWFUL_LIFTS_HEADGEAR_AT_LUIGI, 3);
    obj->savedState = fawful_shoot_luigi_charge;
}

static void fawful_shoot_luigi_charge(struct Actor *obj)
{
    sprite_set_action(obj, FAWFUL_CHARGES_AT_LUIGI, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    obj->timer = 12;
    obj->state = fawful_shoot_luigi_lean;
}

static void fawful_shoot_luigi_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, FAWFUL_AIMS_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = fawful_shoot_luigi_fire;
    }
}

static void fawful_shoot_luigi_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

static void fawful_ram_back_off(struct Actor *obj)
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

s32 fawful_ram(struct Actor *obj)
{
    obj->state = fawful_ram_approach;
    obj->onHit = fawful_ram_stop;
    return 1;
}

static void fawful_ram_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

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

static void fawful_ram_charge(struct Actor *obj)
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

static void fawful_ram_run(struct Actor *obj)
{
    struct Actor *target = obj->target;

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
static void fawful_ram_stop(struct Actor *obj)
{
    obj->motionLeft = 0;
    obj->timer = 0;
    sprite_set_action(obj, FAWFUL_WALKS, SAME_SPRITE, 0);
    obj->state = fawful_ram_back_off;
}

static void dragohoho_spit_mario_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, DRAGOHOHO_SPITS_AT_MARIO, SAME_SPRITE, 0);
        obj->state = dragohoho_spit_mario_end;
        play_sound(SE_ENEMY_SHOOT, -1);

        x = obj->posX / ONE_PIXEL;
        y = obj->posY / ONE_PIXEL;
        z = obj->posZ / ONE_PIXEL;
        target = obj->target;
        shot = actor_spawn(obj->part, SPRITE_DRAGOHOHO_SHOT, x - 12, y, z + 50, 1, 1);
        effect_spawn_at(EFFECT_DRAGOHOHO_SPITS, x, y, z, obj);
        shot_attach(obj, shot);

        shot->timer = 0;

        shot->targetX = target->part->homeX - 32 * ONE_PIXEL;
        shot->targetY = target->part->homeY - 4 * ONE_PIXEL;
        shot->targetZ = target->part->homeZ + 16 * ONE_PIXEL;

        shot->arrived = 1;
        shot->motionSpeed = 0x400;
        shot->motionStart = 0;
        start_motion(shot);

        shot->attack = obj->attack;
        contact_list_add(shot, NULL);

        shot->state = dragohoho_shot_land;
    }
}

static void dragohoho_shot_land(struct Actor *shot)
{
    if (shot->motionLeft == 0)
    {
        play_sound(SE_SHOT_BURST, -1);
        effect_spawn_at(EFFECT_DRAGOHOHO_SHOT_BREAKS, shot->posX / ONE_PIXEL, shot->posY / ONE_PIXEL,
                        shot->posZ / ONE_PIXEL, shot);
        actor_release(shot);
    }
}

static void dragohoho_spit_luigi_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, DRAGOHOHO_SPITS_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = dragohoho_spit_luigi_end;
        play_sound(SE_ENEMY_SHOOT, -1);

        x = obj->posX / ONE_PIXEL;
        y = obj->posY / ONE_PIXEL;
        z = obj->posZ / ONE_PIXEL;
        target = obj->target;
        shot = actor_spawn(obj->part, SPRITE_DRAGOHOHO_SHOT, x - 10, y, z + 40, 1, 1);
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

s32 dragohoho_spit_mario(struct Actor *obj)
{
    obj->state = dragohoho_spit_mario_turn;
    return 1;
}

static void dragohoho_spit_mario_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, DRAGOHOHO_PUFFS_UP_AT_MARIO, 5);
    obj->savedState = dragohoho_spit_mario_inhale;
}

static void dragohoho_spit_mario_inhale(struct Actor *obj)
{
    sprite_set_action(obj, DRAGOHOHO_HOLDS_BREATH_AT_MARIO, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    obj->timer = 45;
    obj->state = dragohoho_spit_mario_lean;
}

static void dragohoho_spit_mario_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, DRAGOHOHO_AIMS_AT_MARIO, SAME_SPRITE, 0);
        obj->state = dragohoho_spit_mario_fire;
    }
}

static void dragohoho_spit_mario_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

s32 dragohoho_spit_luigi(struct Actor *obj)
{
    obj->state = dragohoho_spit_luigi_turn;
    return 1;
}

static void dragohoho_spit_luigi_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, DRAGOHOHO_PUFFS_UP_AT_LUIGI, 5);
    obj->savedState = dragohoho_spit_luigi_inhale;
}

static void dragohoho_spit_luigi_inhale(struct Actor *obj)
{
    sprite_set_action(obj, DRAGOHOHO_HOLDS_BREATH_AT_LUIGI, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    obj->timer = 45;
    obj->state = dragohoho_spit_luigi_lean;
}

static void dragohoho_spit_luigi_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, DRAGOHOHO_AIMS_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = dragohoho_spit_luigi_fire;
    }
}

static void dragohoho_spit_luigi_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

static void dragohoho_stone_mario_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, DRAGOHOHO_SPITS_AT_MARIO, SAME_SPRITE, 0);
        obj->state = dragohoho_stone_mario_end;
        play_sound(SE_ENEMY_SHOOT, -1);

        x = obj->posX / ONE_PIXEL;
        y = obj->posY / ONE_PIXEL;
        z = obj->posZ / ONE_PIXEL;
        target = obj->target;
        shot = actor_spawn(obj->part, SPRITE_DRAGOHOHO_SHOT, x - 12, y, z + 50, 1, 1);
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
s32 dragohoho_stone_mario(struct Actor *obj)
{
    obj->state = dragohoho_stone_mario_turn;
    return 1;
}

static void dragohoho_stone_mario_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, DRAGOHOHO_PUFFS_UP_AT_MARIO, 5);
    obj->savedState = dragohoho_stone_mario_inhale;
}

static void dragohoho_stone_mario_inhale(struct Actor *obj)
{
    sprite_set_action(obj, DRAGOHOHO_HOLDS_BREATH_AT_MARIO, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    obj->timer = 45;
    obj->state = dragohoho_stone_mario_lean;
}

static void dragohoho_stone_mario_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, DRAGOHOHO_AIMS_AT_MARIO, SAME_SPRITE, 0);
        obj->state = dragohoho_stone_mario_fire;
    }
}

static void dragohoho_stone_mario_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

static void dragohoho_stone_luigi_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, DRAGOHOHO_SPITS_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = dragohoho_stone_luigi_end;
        play_sound(SE_ENEMY_SHOOT, -1);

        x = obj->posX / ONE_PIXEL;
        y = obj->posY / ONE_PIXEL;
        z = obj->posZ / ONE_PIXEL;
        target = obj->target;
        shot = actor_spawn(obj->part, SPRITE_DRAGOHOHO_SHOT, x - 10, y, z + 22, 1, 1);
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

s32 dragohoho_stone_luigi(struct Actor *obj)
{
    obj->state = dragohoho_stone_luigi_turn;
    return 1;
}

static void dragohoho_stone_luigi_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, DRAGOHOHO_PUFFS_UP_AT_LUIGI, 5);
    obj->savedState = dragohoho_stone_luigi_inhale;
}

static void dragohoho_stone_luigi_inhale(struct Actor *obj)
{
    sprite_set_action(obj, DRAGOHOHO_HOLDS_BREATH_AT_LUIGI, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    obj->timer = 45;
    obj->state = dragohoho_stone_luigi_lean;
}

static void dragohoho_stone_luigi_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, DRAGOHOHO_AIMS_AT_LUIGI, SAME_SPRITE, 0);
        obj->state = dragohoho_stone_luigi_fire;
    }
}

static void dragohoho_stone_luigi_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

/* Lays the chain between the eyes and the beam's end and turns its sprite that way. Returns the whole length
 * while the beam still grows. */
static s32 beam_stretch(struct Actor *obj)
{
    s32 length;

    /* Lays the nodes between the start and the front of the beam and turns the sprite that way. length becomes the whole length while the beam still grows; once it has arrived (child is the hit actor) it is not set. */
    struct Actor *tmpl;
    struct SpriteNode *node;
    s32 fromX;
    s32 fromY;
    s32 fromH;
    s32 toX;
    s32 toY;
    s32 toH;
    s32 dx;
    s32 dy;
    s32 len;
    s32 cosScaled;
    s32 sinScaled;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 odd;

    tmpl = &obj->part->body;
    fromX = obj->targetX / ONE_PIXEL;
    fromY = obj->targetY / ONE_PIXEL;
    fromH = obj->targetZ / ONE_PIXEL;

    if (obj->child != NULL)
    {
        toX = obj->child->baseX / ONE_PIXEL;
        toY = obj->child->baseY / ONE_PIXEL;
        toH = obj->child->baseZ / ONE_PIXEL;
    }
    else
    {
        toX = obj->part->body.targetX / ONE_PIXEL;
        toY = obj->part->body.targetY / ONE_PIXEL;
        toH = obj->part->body.targetZ / ONE_PIXEL;
    }

    world_to_screen(&fromX, &fromY, &fromH, 0);
    world_to_screen(&toX, &toY, &toH, 0);
    dx = fromX - toX;
    dy = fromY - toY;
    len = gSqrt(dx * dx + dy * dy);
    cosScaled = DIV(dx << 8, len);
    sinScaled = DIV(dy << 8, len);
    tmpl->dx = cosScaled;
    tmpl->dy = sinScaled;

    struct OamAffineParams *affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + obj->node->layer;
    affine->pa = cosScaled;
    affine->pb = sinScaled;
    affine->pc = -sinScaled;
    affine->pd = cosScaled;

    startX = obj->targetX;
    startY = obj->targetY;
    startH = obj->targetZ;

    if (obj->child != NULL)
    {
        s32 endX = obj->child->baseX;
        s32 endY = obj->child->baseY;
        s32 endH = obj->child->baseZ;
        s32 ofsX = endX - startX;
        s32 ofsY = endY - startY;
        s32 ofsH = endH - startH;

        for (node = (struct SpriteNode *)&obj->nodes, odd = 1; node != NULL; node = node->next, odd += 2)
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
        s32 dist;
        s32 speed;

        dist = gSqrt(stepX * stepX + stepY * stepY + stepH * stepH);
        length = dist << 3;
        speed = obj->dx;
        stepX *= speed;

        stepY *= speed;
        stepH *= speed;
        dist *= 13;
        for (node = (struct SpriteNode *)&obj->nodes, odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + DIV(stepX * odd, dist);
            node->y = startY + DIV(stepY * odd, dist);
            node->z = startH + DIV(stepH * odd, dist);
        }
    }

    return length;
}

/* Makes a new object the beam of obj, still without length (u.dx) */
static void beam_init(struct Actor *obj, struct Actor *beam)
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

    beam->work[0] = obj->work[0];
    beam->work[1] = obj->work[1];
    beam->work[2] = obj->work[2];
    beam->work[3] = obj->work[3];
}

static void pillar_beam_shoot(struct Actor *obj)
{
    struct ActorPart *targetPart;

    if (obj->timer-- <= 0)
    {
        /* Creates the beam of a Hoohooros or a Pillar at its eyes. */
        struct Actor *beam;
        beam = actor_spawn(obj->part, SPRITE_BEAM, obj->posX / ONE_PIXEL - 10, obj->posY / ONE_PIXEL,
                           obj->posZ / ONE_PIXEL + 24, obj->sprite->flipX, 1);
        beam_init(obj, beam);

        draw_node_take_for_actor(beam);
        beam->node->layer = gWorld->affineNext--;

        /* The nodes of a beam, all at its start */
        struct SpriteNode *link = (struct SpriteNode *)&beam->nodes;
        s32 i;
        for (i = 0; i < 11; i++)
        {
            link->next = sprite_node_alloc(beam->posX, beam->posY, beam->posZ);
            link = link->next;
        }
        link->next = NULL;

        beam->state = pillar_beam_reach;

        targetPart = obj->target->part;
        obj->targetX = targetPart->homeX;
        obj->targetY = targetPart->homeY;
        obj->targetZ = targetPart->homeZ;
        sprite_set_action(obj, PILLAR_SHOOTS, SAME_SPRITE, 0);
        obj->state = pillar_beam_end;
        obj->timer = 6;
        play_sound(SE_BEAM_STARTS, -1);
        play_sound(SE_ENEMY_BEAM, -1);
    }
}

static void pillar_beam_reach(struct Actor *obj)
{
    s32 length;

    obj->dx += obj->work[BEAM_SHOT_SPEED] << 7;
    length = beam_stretch(obj);
    if ((obj->dx << 1) >= length)
    {
        /* The beam has arrived: what burns the hero stands at its front for a while. */
        struct ActorPart *part = obj->part;
        struct Actor *owner = &part->body;
        struct Actor *flame =
            actor_spawn(part, SPRITE_BEAM, part->body.targetX / ONE_PIXEL, part->body.targetY / ONE_PIXEL,
                        part->body.targetZ / ONE_PIXEL, 0, 1);

        sprite_set_action(flame, BEAM_HITS_GROUND, SAME_SPRITE, 0);
        flame->drawGroup = -1;
        flame->noShadow = 1;
        flame->side = SIDE_OUT;
        flame->target = owner->target;
        flame->attack = owner->attack;
        contact_list_add(flame, NULL);
        flame->hitOnce = part->body.hitOnce;
        flame->skipHurt = part->body.skipHurt;

        flame->sprite->endMode = ANIM_LOOP;
        flame->state = pillar_beam_burn;
        flame->timer = 6;
        obj->child = flame;
        obj->timer = 16;

        obj->state = pillar_beam_fade;
    }
}

/* In the last 18 frames the beam gets thinner. */
static void pillar_beam_fade(struct Actor *obj)
{
    beam_stretch(obj);
    obj->timer--;
    if (obj->timer <= 18)
    {
        s32 cosScaled = DIV(obj->part->body.dx * 18, obj->timer);
        s32 sinScaled = DIV(obj->part->body.dy * 18, obj->timer);

        struct OamAffineParams *affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + obj->node->layer;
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

s32 pillar_beam(struct Actor *obj)
{
    obj->state = pillar_beam_charge;
    return 1;
}

static void pillar_beam_charge(struct Actor *obj)
{
    obj->timer = 24;
    if (obj->target->part->id == PART_ID_MARIO)
        actor_play_timed(obj, PILLAR_STANDS_STILL, 0);
    if (obj->target->part->id == PART_ID_LUIGI)
        actor_play_timed(obj, PILLAR_SHOOTS, 0);
    obj->savedState = pillar_beam_shoot;
}

static void pillar_beam_end(struct Actor *obj)
{
    if (obj->timer == 0)
        actor_end_attack(obj);
}

static void pillar_beam_burn(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->hurt && target->posZ == 0)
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
static void hoohooros_beam_shoot(struct Actor *obj)
{
    struct Actor *beam;
    struct SpriteNode *link;
    struct ActorPart *mario;
    struct ActorPart *luigi;
    struct ActorPart *targetPart;
    s16 offsetX;
    s16 offsetY;
    s16 offsetH;
    s32 i;

    if (obj->timer-- <= 0)
    {
        beam = actor_spawn(obj->part, SPRITE_BEAM, obj->posX / ONE_PIXEL - 10, obj->posY / ONE_PIXEL,
                           obj->posZ / ONE_PIXEL + 24, obj->sprite->flipX, 1);

        beam_init(obj, beam);

        link = (struct SpriteNode *)&beam->nodes;
        beam->node = draw_node_take();
        beam->node->sprite = beam->sprite;
        beam->node->chain = link;
        beam->node->layer = gWorld->affineNext--;

        link = (struct SpriteNode *)&beam->nodes;
        for (i = 0; i < 11; i++)
        {
            link->next = sprite_node_alloc(beam->posX, beam->posY, beam->posZ);
            link = link->next;
        }

        link->next = NULL;
        beam->state = sweep_beam_reach;

        mario = obj->target->part;
        if (mario->id == PART_ID_LUIGI)
            mario--;
        luigi = mario + 1;

        /* (14, -32) is the way from Luigi's place to Mario's */
        s32 dx = 14, dy = -32;
        set_velocity_3d(&offsetX, &offsetY, &offsetH, dx, dy, 0, 0x2000);

        if (obj->target->part == luigi)
        {
            offsetX = -offsetX;
            offsetY = -offsetY;
            offsetH = -offsetH;
        }

        targetPart = obj->target->part;
        obj->targetX = targetPart->homeX + offsetX;
        obj->targetY = targetPart->homeY + offsetY;
        obj->targetZ = targetPart->homeZ + offsetH;
        sprite_set_action(obj, HOOHOOROS_SHOOTS, SAME_SPRITE, 0);
        obj->timer = 1;
        obj->state = hoohooros_beam_close_eyes;
        play_sound(SE_BEAM_STARTS, -1);
        play_sound(SE_ENEMY_BEAM, -1);
    }
}

static void sweep_beam_reach(struct Actor *obj)
{
    struct ActorPart *part;
    struct Actor *body;
    struct Actor *light;
    s32 pathLength;

    obj->dx += 0x300;
    pathLength = beam_stretch(obj);
    if ((obj->dx << 1) < pathLength)
        return;

    part = obj->part;
    body = &part->body;

    light = actor_spawn(part, SPRITE_BEAM, part->body.targetX / ONE_PIXEL, part->body.targetY / ONE_PIXEL,
                        part->body.targetZ / ONE_PIXEL, 0, 1);
    sprite_set_action(light, BEAM_HITS_GROUND, SAME_SPRITE, 0);
    light->sprite->endMode = ANIM_LOOP;

    light->drawGroup = -1;
    light->target = body->target;
    light->noShadow = 1;
    light->attack = body->attack;
    contact_list_add(light, NULL);
    light->hitOnce = part->body.hitOnce;
    light->skipHurt = part->body.skipHurt;

    light->timer = 60;
    light->state = sweep_beam_wait;
    obj->child = light;
    obj->timer = 0;

    obj->state = sweep_beam_fade;
}

static void sweep_beam_fade(struct Actor *obj)
{
    s32 cosScaled;
    s32 sinScaled;

    beam_stretch(obj);
    if (obj->timer != 0)
    {
        obj->timer--;
        cosScaled = DIV(obj->part->body.dx << 4, obj->timer);
        sinScaled = DIV(obj->part->body.dy << 4, obj->timer);

        struct OamAffineParams *affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + obj->node->layer;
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

static void sweep_beam_wait(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        struct ActorPart *part;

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

/* How long Tolstar leans back. */
static s32 throw_lean_frames(struct Actor *obj)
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

static void tolstar_throw_swing(struct Actor *obj)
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
static s32 ball_offset_x(struct Actor *obj)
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
static s32 ball_offset_y(struct Actor *obj)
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

static void tolstar_throw_release(struct Actor *obj)
{
    s32 x;
    s32 y;
    struct Actor *ball;
    struct Actor *target;

    if (obj->sprite->animDone)
    {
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

        obj->state = tolstar_throw_end;
        play_sound(SE_ENEMY_ROLL, -1);
        target = obj->target;

        x = obj->posX / ONE_PIXEL - ball_offset_x(obj);
        y = obj->posY / ONE_PIXEL + ball_offset_y(obj);

        ball = actor_spawn(obj->part, SPRITE_TOLSTAR_BALL, x, y, obj->posZ / ONE_PIXEL, 1, 1);
        shot_attach(obj, ball);

        ball->attack = obj->attack;
        ball->ground = obj->ground;
        ball->target = target;
        spike_ball_start(ball);
    }
}

/* How far behind the hero a ball would land without its first hop, in pixels. */
static s32 throw_overshoot(struct Actor *obj)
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
static s32 throw_apex(struct Actor *obj)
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
static s32 throw_speed(struct Actor *obj)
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
static s32 throw_speed_scale(struct Actor *obj)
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

static void spike_ball_start(struct Actor *obj)
{
    struct Actor *target = obj->target;
    struct ActorPart *part = target->part;
    s32 dx = (part->homeX - obj->baseX) / 4;
    s32 dy = (part->homeY - obj->baseY) / 4;
    s32 dist = gSqrt(dx * dx + dy * dy);
    s32 riseH;
    s32 speed;

    obj->targetX = obj->baseX + DIV(dx * (dist + (throw_overshoot(obj) << 6)), dist) * 2;
    obj->targetY = obj->baseY + DIV(dy * (dist + (throw_overshoot(obj) << 6)), dist) * 2;

    obj->targetZ = target->part->homeZ;

    riseH = throw_apex(obj) * ONE_PIXEL - obj->baseZ;
    if (riseH <= 0)
        riseH = 1;

    speed = throw_speed(obj) * throw_speed_scale(obj) / 256;
    obj->dhStep =
        jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      obj->targetZ - obj->baseZ, riseH, speed, 0x100, NULL);
    contact_list_add(obj, NULL);

    obj->state = spike_ball_first_hop;
}

static void spike_ball_first_hop(struct Actor *obj)
{
    struct Actor *target;
    s32 dx;
    s32 dy;
    s32 dist;

    obj->dh += obj->dhStep;

    obj->posX += obj->dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;

    if (obj->targetZ >= obj->posZ)
    {
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        target = obj->target;
        dx = (target->part->homeX - obj->baseX) / 4;
        dy = (target->part->homeY - obj->baseY) / 4;
        dist = gSqrt(dx * dx + dy * dy);
        obj->targetX = obj->baseX + DIV(dx * (dist + (throw_overshoot(obj) << 6)), dist) * 4;
        obj->targetY = obj->baseY + DIV(dy * (dist + (throw_overshoot(obj) << 6)), dist) * 4;

        obj->targetZ = target->part->homeZ;

        s32 apexH = throw_apex(obj) * ONE_PIXEL;
        s32 speed = throw_speed(obj) * throw_speed_scale(obj) / 256;
        obj->dhStep =
            jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                          obj->targetZ - obj->baseZ, apexH, speed, 0x100, NULL);

        obj->state = spike_ball_second_hop;
    }
}

static void spike_ball_second_hop(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posX += obj->dx;
    obj->posY += obj->dy;

    obj->posZ += obj->dh;
    if (obj->targetZ >= obj->posZ)
    {
        effect_spawn_at(EFFECT_TOLSTAR_BALL_BURSTS, obj->posX / ONE_PIXEL, obj->posY / ONE_PIXEL,
                        obj->posZ / ONE_PIXEL, obj);
        sound_stop_song(SE_ENEMY_ROLL);
        play_sound(SE_SHOT_BURST, -1);
        actor_release(obj);
    }
}

s32 hoohooros_beam(struct Actor *obj)
{
    obj->state = hoohooros_beam_charge;
    return 1;
}

static void hoohooros_beam_charge(struct Actor *obj)
{
    obj->timer = 12;
    actor_play_timed(obj, HOOHOOROS_PUFFS_UP, 12);
    obj->savedState = hoohooros_beam_shoot;
}

static void hoohooros_beam_close_eyes(struct Actor *obj)
{
    if (obj->timer == 0)
    {
        sprite_set_action(obj, HOOHOOROS_SHRINKS, SAME_SPRITE, 0);
        obj->child->timer = 16;
        obj->state = hoohooros_beam_end;
    }
}

static void hoohooros_beam_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

/* Keeps the whole way as its velocity. */
static void sweep_beam_sweep(struct Actor *obj)
{
    obj->dx = obj->posX - obj->baseX;
    obj->dy = obj->posY - obj->baseY;
    obj->dh = obj->posZ - obj->baseZ;
    obj->state = sweep_beam_past;
}

static void sweep_beam_past(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_BEAM);
        obj->part->body.timer = 0;
        obj->state = sweep_beam_move_on;
    }
}

static void sweep_beam_move_on(struct Actor *obj)
{
    obj->posX += obj->dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;
}

s32 tolstar_throw_low_mario(struct Actor *obj)
{
    obj->state = tolstar_throw_turn;
    obj->ground = THROW_LOW_MARIO;
    return 1;
}

s32 tolstar_throw_low_luigi(struct Actor *obj)
{
    s32 kind;

    obj->state = tolstar_throw_turn;
    kind = THROW_LOW_LUIGI; /* also the 1 that every attack returns */
    obj->ground = kind;

    return kind;
}

s32 tolstar_throw_high_mario(struct Actor *obj)
{
    obj->state = tolstar_throw_turn;
    obj->ground = THROW_HIGH_MARIO;
    return 1;
}

s32 tolstar_throw_high_luigi(struct Actor *obj)
{
    obj->state = tolstar_throw_turn;
    obj->ground = THROW_HIGH_LUIGI;
    return 1;
}

/* How long Tolstar takes to turn to the target with the ball. */
static s32 throw_turn_frames(struct Actor *obj)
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

static void tolstar_throw_turn(struct Actor *obj)
{
    struct Actor *target = obj->target;

    obj->timer = throw_turn_frames(obj);
    if (target->part->id == PART_ID_MARIO)
        actor_play_timed(obj, TOLSTAR_TAKES_BALL_FOR_MARIO, 8);
    if (target->part->id == PART_ID_LUIGI)
        actor_play_timed(obj, TOLSTAR_TAKES_BALL_FOR_LUIGI, 8);
    obj->savedState = tolstar_throw_swing;
}

static void tolstar_throw_lean(struct Actor *obj)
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

static void tolstar_throw_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}
