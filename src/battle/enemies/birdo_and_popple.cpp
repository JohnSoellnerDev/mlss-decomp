/* Attacks of Birdo (lays an egg, inhales a hero, shoots in an order it has shown before), its Egg (rolls, or
 * hatches a Bob-omb) and Popple (dashes, strikes with a hammer several times, throws things out of his
 * bag). */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/birdo_and_popple.h"
#include "battle/enemies/popple.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "menu/gear.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum DriftWork
{
    DRIFT_X,
    DRIFT_Y,
    DRIFT_MOVED /* how far it has slid from there */
};

enum SequenceWork
{
    SEQUENCE_ROW,
    SEQUENCE_LAUNCHED,
    SEQUENCE_FRAME,
    SEQUENCE_LOOPS
};

enum BirdoAction
{
    BIRDO_STANDS = 0,
    BIRDO_IS_HIT = 1,
    BIRDO_WALKS = 2,
    BIRDO_INHALES = 3,
    BIRDO_CHEWS = 4,
    BIRDO_TAKES_BREATH = 5,
    BIRDO_SPITS = 6,
    BIRDO_WALKS_HOME = 7,
    BIRDO_TURNS = 8 /* + the step of the turn, BIRDO_TURN_STEPS in all */
};

#define BIRDO_TURN_STEPS 10

enum EggAction
{
    EGG_STANDS = 0,
    EGG_ROLLS = 4, /* the same picture, turned around its middle */
    EGG_BREAKS = 5
};

/* The Bob-omb that hatches from it (SPRITE_EGG_BOB_OMB) */
enum EggBobOmbAction
{
    EGG_BOB_OMB_JUMPS_OUT = 2,
    EGG_BOB_OMB_RUNS = 3,
    EGG_BOB_OMB_BURSTS = 4
};

/* The fire that Birdo's shots leave (SPRITE_BIRDO_FIRE) */
#define BIRDO_FIRE_BURNS 0

enum BirdoAndPoppleSprite
{
    SPRITE_BAG_BOB_OMB = 0x40B2, /* out of Popple's bag */
    SPRITE_EGG = 0x40E3,
    SPRITE_BIRDO_SHOT = 0x40E5,
    SPRITE_BIRDO_FIRE = 0x40E6,
    SPRITE_EGG_BOB_OMB = 0x40E7,
    SPRITE_VOLLEY_MARK = 0x40E8 /* a cross under the hero */
};

enum BirdoAndPoppleEffect
{
    EFFECT_POPPLE_LANDS = 0x2001,   /* his hammer glints */
    EFFECT_POPPLE_STRIKES = 0x200A, /* the map shakes */
    EFFECT_POPPLE_HITS = 0x2012,    /* stars */
    EFFECT_POPPLE_BAG_FLIES_OFF = 0x201C,

    EFFECT_BIRDO_INHALES = 0x202E,    /* specks are drawn in */
    EFFECT_BIRDO_LAYS_EGG = 0x2041,   /* drops fly */
    EFFECT_EGG_LANDS = 0x2049,        /* the map shakes */
    EFFECT_BIRDO_HEALS = 0x2059,      /* a blue flash */
    EFFECT_BIRDO_SHOOTS = 0x2061,     /* drops fly */
    EFFECT_BIRDO_SHOT_LANDS = 0x2069, /* the map shakes */
    EFFECT_BIRDO_SHOT_ENDS = 0x2071,  /* smoke */
    EFFECT_EGG_BOB_OMB_BURSTS = 0x207A,
    EFFECT_EGG_BREAKS = 0x209E, /* pieces of the shell fly */

    EFFECT_BAG_COIN = 0x2375,
    EFFECT_BAG_BOB_OMB_BURSTS = 0x2381
};

enum BirdoSound
{
    SE_BIRDO_INHALE = 0xD2,
    SE_BIRDO_LAY_EGG = 0x13B
};

/* Popple's invisible hammer in gEffectScriptTable */
#define HITBOX_POPPLE_HAMMER 0x17D2

/* What the object of a shot (targetX) and work[SEQUENCE_ROW] say about the hero it is for: one more than in
 * gBirdoVolleyOrders */
enum VolleyAim
{
    VOLLEY_AT_BOTH = 0, /* in no order */
    VOLLEY_AT_MARIO = 1,
    VOLLEY_AT_LUIGI = 2
};

/* What Popple finds in his bag */
enum BagItem
{
    BAG_MUSHROOM = 0,
    BAG_COIN = 1,
    BAG_POISON_MUSHROOM = 2,
    BAG_BOB_OMB = 3,
    BAG_FALSE_MUSHROOM = 4, /* looks like the poison mushroom, but bursts like the Bob-omb */
    BAG_BOB_OMB_LOW = 5
};

/* How he throws it: in high hops, each two thirds of the way to the hero, or in low ones of one third. Bit 0
 * is the hero. */
enum BagThrow
{
    THROW_HIGH_MARIO = 0,
    THROW_HIGH_LUIGI = 1,
    THROW_LOW_MARIO = 2,
    THROW_LOW_LUIGI = 3
};

static u8 gBirdoVolleyRow;
static u8 gBirdoVolleyStep;

#define VOLLEY_END 0xFF

u8 gBirdoVolleyOrders[] = {
#include "data/battle/enemies/birdo_and_popple/gBirdoVolleyOrders.inc"
};

static void birdo_egg_fly(Actor *obj);
static void birdo_shot_fly(Actor *obj);
static void birdo_shot_burst(Actor *obj);
static void birdo_lay_egg_start(Actor *obj);
static void birdo_inhale_approach(Actor *obj);
static void birdo_inhale_start(Actor *obj);
static s32 birdo_inhale_catch(Actor *obj, Actor *partner, s32 face);
static s32 birdo_inhale_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

static void birdo_lay_egg_end(Actor *obj);
static void birdo_egg_landed(Actor *obj);
static void birdo_inhale_swallow(Actor *obj);
static void birdo_inhale_spit_out(Actor *obj);
static void birdo_inhale_end(Actor *obj);
static void birdo_volley_show_next(Actor *obj);
static void birdo_volley_begin_turn(Actor *obj);
static void birdo_volley_turn_wait(Actor *obj);
static void birdo_volley_wait(Actor *obj);

static void egg_roll_left(Actor *obj);
static void egg_roll_return(Actor *obj);
static void egg_roll_stop(Actor *obj);
static void egg_roll_back_stop(Actor *obj);
static void egg_roll_hop(Actor *obj);
static void egg_hatch_start(Actor *obj);
static void egg_hatch_jump_out(Actor *obj);
static s32 egg_roll_touch(Actor *obj, Actor *partner, s32 face);
static s32 egg_roll_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

static void egg_hatch_choose_hero(Actor *obj);
static void egg_hatch_run(Actor *obj);
static void egg_hatch_gone(Actor *obj);
static s32 egg_hatch_touch(Actor *obj, Actor *partner, s32 face);
static s32 egg_hatch_hit_by_jump(Actor *obj, Actor *partner, s32 face);
static void egg_hatch_explode(Actor *obj);
static void egg_hatch_explode_end(Actor *obj);

static void hero_inhaled_wait(Actor *obj);
static void birdo_inhale_hit_wait(Actor *obj);
static void popple_dash_set_off(Actor *obj);
static void popple_dash_walk(Actor *obj);
static void popple_dash_arrive(Actor *obj);
static void popple_blows_land(Actor *obj);
static void popple_blows_next(Actor *obj);

static void popple_item_fly(Actor *obj);
static s32 popple_item_touch(Actor *item, Actor *unit, s32 face);
static void popple_dash_run(Actor *obj);
static void popple_dash_gone(Actor *obj);
static void popple_dash_end(Actor *obj);
static s32 popple_dash_touch(Actor *obj, Actor *partner, s32 face);
static s32 popple_dash_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

static void popple_blows_start(Actor *obj);
static void popple_blows_run(Actor *obj);
static void popple_blows_arrive(Actor *obj);
static void popple_blows_wind_up(Actor *obj);
static void popple_throw_walk(Actor *obj);
static void popple_throw_walk_on(Actor *obj);
static void popple_throw_start(Actor *obj);

static void popple_blows_stepped_back(Actor *obj);
static s32 popple_blows_touch(Actor *obj, Actor *other, s32 face);
static s32 popple_blows_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void popple_throw_recover(Actor *obj);
static void popple_throw_home(Actor *obj);
static void popple_throw_end(Actor *obj);
static void popple_throw_stand_up(Actor *obj);

/* Birdo spits an egg, which flies in an arc to its place on the ground. */
static void birdo_lay_egg_spit(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BIRDO_SPITS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_BIRDO_LAYS_EGG, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        Actor *child = actor_spawn(obj->part, SPRITE_EGG, obj->baseX / ONE_PIXEL - 16, obj->baseY / ONE_PIXEL,
                                   obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        obj->child = child;

        child->drawGroup = obj->drawGroup;
        child->drawDepth = obj->drawDepth;
        child->shadow = obj->shadow;
        child->state = birdo_egg_fly;
        child->targetX = obj->work[PLACE_X];
        child->targetY = obj->work[PLACE_Y];
        child->targetZ = 0;

        child->dx = child->pos.x / ONE_PIXEL;
        child->dy = child->pos.y / ONE_PIXEL;
        child->dh = child->pos.z / ONE_PIXEL;

        /* the arc takes 44 frames, whatever the distance */
        s32 distX = child->targetX - child->dx * ONE_PIXEL;
        s32 distY = child->targetY - child->dy * ONE_PIXEL;
        gSqrt(distX * distX + distY * distY);
        s32 frames = 44;

        child->work[ARC_CURVE] = -33;
        child->work[ARC_FRAMES] = frames;
        child->work[ARC_DX] = distX;
        child->work[ARC_DY] = distY;
        child->timer = 0;
        play_sound(SE_BIRDO_LAY_EGG, -1);
        obj->state = birdo_lay_egg_end;
    }
}

/* ==========================================================================
 * Birdo's eggs, inhaling and volleys
 * ========================================================================== */

/* The egg flies in an arc toward its landing place and lands on the ground. */
static void birdo_egg_fly(Actor *obj)
{
    /* x and y move in a straight line; the height is an arc */
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
    s32 fromPeak = obj->timer - obj->work[ARC_FRAMES] / 2;
    s32 height = (fromPeak * fromPeak) * obj->work[ARC_CURVE];
    s32 peakHeight = obj->dh * ONE_PIXEL + 64 * ONE_PIXEL;
    obj->pos.z = height + peakHeight;

    /* the egg does not go past its landing point */
    if (obj->pos.x <= obj->targetX)
        obj->pos.x = obj->targetX;

    /* the y position stops at the landing point, from either side */
    if (obj->targetY > obj->dy * ONE_PIXEL)
    {
        if (obj->pos.y >= obj->targetY)
            obj->pos.y = obj->targetY;
    }
    else if (obj->pos.y <= obj->targetY)
    {
        obj->pos.y = obj->targetY;
    }

    obj->timer++;

    /* the egg lands when it is back on the ground */
    if (obj->timer >= obj->work[ARC_FRAMES] / 2 && obj->pos.z <= 0)
    {
        effect_spawn_at(EFFECT_EGG_LANDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        play_sound(SE_LANDING, -1);
        obj->pos.z = 0;
        obj->timer = 32;
        obj->state = birdo_egg_landed;
    }
}

/* A hero who does not hammer in time is drawn in; Birdo heals by 60 % of what the hit would do. */
static void birdo_inhale_pull(Actor *obj)
{
    if (!obj->target->sprite->hidden)
        obj->target->pos.x += ONE_PIXEL;

    /* the inhale effect shows every 10 frames */
    if (--obj->work[TARGET_COUNT] <= 0)
    {
        effect_spawn_at(EFFECT_BIRDO_INHALES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->work[TARGET_COUNT] = 10;
    }

    /* when the timer runs out, Birdo chews and the heal shows */
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        play_sound(SE_APPARITION, -1);
        sprite_set_action(obj, BIRDO_CHEWS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_BIRDO_HEALS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        /* the damage the hit would do is worked out first */
        Actor *target = obj->target;
        s32 power = ((const EnemyAttack *)obj->attack)->power;
        s32 powScale = obj->part->powScale;
        ActorPart *targetPart = target->part;
        s32 defense = targetPart->def;

        s32 defScale = targetPart->defScale;
        s32 damage = power * 0x66;
        damage = damage * powScale / 256 - (defScale * 0x33 * defense / 256);
        damage /= 256;
        if (damage <= 0)
            damage = 1;

        s32 heal = (damage * 60) / 100;
        s32 newHp = points_restored(obj->part->hp, obj->part->maxHp, heal);
        s32 popupZ = part_height(obj->part);
        heal_popup_spawn(newHp - obj->part->hp, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, popupZ, 1);
        obj->part->hp = newHp;
        obj->state = birdo_inhale_swallow;
    }
}

/* A mark appears under each hero in the order of the shots. */
static void birdo_volley_show_hero(Actor *obj)
{
    s32 slot = gBirdoVolleyOrders[gBirdoVolleyStep + gBirdoVolleyRow * 6];
    Actor *target = &gWorld->slots[slot + SLOT_MARIO]->body;
    Actor *child = actor_spawn(obj->part, SPRITE_VOLLEY_MARK, target->part->homeX / ONE_PIXEL,
                               target->part->homeY / ONE_PIXEL + 4, target->part->homeZ / ONE_PIXEL,
                               obj->sprite->flipX, 1);

    obj->child = child;
    child->drawGroup = obj->drawGroup;
    child->drawDepth = obj->drawDepth;
    child->noShadow = 1;
    child->state = NULL;

    if (target->part->homeY < 104 * ONE_PIXEL)
        sprite_set_action(obj, BIRDO_TURNS + 2, SAME_SPRITE, 0);
    else
        sprite_set_action(obj, BIRDO_TURNS, SAME_SPRITE, 0);

    obj->timer = 18;
    obj->state = birdo_volley_show_next;
}

/* Turns twice per shot, through ten pictures; in the second turn it lets go of the egg in the picture that
 * faces the hero. */
static void birdo_volley_turn(Actor *obj)
{
    sprite_set_action(obj, BIRDO_TURNS + obj->work[SEQUENCE_FRAME], SAME_SPRITE, 0);
    obj->timer = 2;
    obj->state = birdo_volley_turn_wait;

    if (obj->work[SEQUENCE_LOOPS] != 0)
    {
        s32 hero = 0; /* enum VolleyAim, 0 in all other pictures */

        /* frame 0 shoots at Luigi, frame 2 at Mario */
        if (obj->work[SEQUENCE_FRAME] == 0)
        {
            if (obj->work[SEQUENCE_ROW] == VOLLEY_AT_BOTH || obj->work[SEQUENCE_ROW] == VOLLEY_AT_LUIGI)
                hero = VOLLEY_AT_LUIGI;
        }
        else if (obj->work[SEQUENCE_FRAME] == 2 &&
                 (obj->work[SEQUENCE_ROW] == VOLLEY_AT_BOTH || obj->work[SEQUENCE_ROW] == VOLLEY_AT_MARIO))
        {
            hero = VOLLEY_AT_MARIO;
        }

        if (hero != 0)
        {
            Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
            Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
            Actor *child =
                actor_spawn(obj->part, SPRITE_BIRDO_SHOT, obj->baseX / ONE_PIXEL - 8, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL + 24, obj->sprite->flipX, 1);

            /* the shot is a child of Birdo */
            obj->child = child;
            child->drawGroup = obj->drawGroup;
            child->drawDepth = obj->drawDepth;
            child->shadow = obj->shadow;
            child->state = birdo_shot_fly;

            /* the shot goes to Mario's home place, or to Luigi's */
            if (hero == VOLLEY_AT_MARIO)
            {
                child->targetX = mario->part->homeX + 8 * ONE_PIXEL;
                child->targetY = mario->part->homeY + 3 * ONE_PIXEL;
                child->targetZ = mario->part->homeZ;
            }
            else
            {
                child->targetX = luigi->part->homeX + 16 * ONE_PIXEL;
                child->targetY = luigi->part->homeY;
                child->targetZ = luigi->part->homeZ;
            }

            /* the shot starts where it was spawned */
            child->dx = child->pos.x / ONE_PIXEL;
            child->dy = child->pos.y / ONE_PIXEL;
            child->dh = child->pos.z / ONE_PIXEL;

            /* distance and flight time of the shot, in frames */
            s32 distX = child->targetX - child->dx * ONE_PIXEL;
            s32 distY = child->targetY - child->dy * ONE_PIXEL;
            s32 frames = gSqrt(distX * distX + distY * distY) / 0x180;
            s32 curve = 48 * ONE_PIXEL / ((frames / 2) * (frames / 2));
            if (curve == 1)
                curve = 2;

            child->work[ARC_CURVE] = -curve;
            child->work[ARC_FRAMES] = frames;
            child->work[ARC_DX] = distX;
            child->work[ARC_DY] = distY;

            /* the shot keeps which hero it aims at in targetX */
            child->timer = 0;
            child->targetZ = 0;
            child->targetX = hero;
            child->attack = obj->attack;
            effect_spawn_at(EFFECT_BIRDO_SHOOTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
            play_sound(SE_ENEMY_SHOOT, -1);
        }
    }

    /* the first turn counts up, the second counts down */
    if (obj->work[SEQUENCE_LAUNCHED] == 0)
    {
        if (++obj->work[SEQUENCE_FRAME] >= BIRDO_TURN_STEPS)
        {
            obj->work[SEQUENCE_FRAME] = 0;

            /* after the second loop of turns, Birdo waits */
            if (++obj->work[SEQUENCE_LOOPS] > 1)
                obj->state = birdo_volley_wait;
        }
    }
    else
    {
        if (--obj->work[SEQUENCE_FRAME] < 0)
            obj->work[SEQUENCE_FRAME] = BIRDO_TURN_STEPS - 1;
        if (obj->work[SEQUENCE_FRAME] == 0 && ++obj->work[SEQUENCE_LOOPS] > 1)
            obj->state = birdo_volley_wait;
    }
}

static void birdo_shot_fly(Actor *obj)
{
    obj->sprite->rotation = obj->targetZ;
    obj->targetZ += 0x400;
    s32 fromMiddle;
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    if (obj->timer >= obj->work[ARC_FRAMES] / 2 && obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        play_sound(SE_FIRE_BALL, -1);
        effect_spawn_at(EFFECT_BIRDO_SHOT_LANDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        obj->dx = 0;
        obj->sprite->rotation = 0;
        sprite_set_action(obj, BIRDO_FIRE_BURNS, SPRITE_BIRDO_FIRE, 0);
        obj->timer = 14;
        obj->state = birdo_shot_burst;
    }
}

/* The explosion hurts whoever stands on the ground. */
static void birdo_shot_burst(Actor *obj)
{
    Actor *hero = &gWorld->slots[SLOT_MARIO + obj->targetX - VOLLEY_AT_MARIO]->body;

    if (hero->pos.z == 0 && obj->dx == 0)
    {
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);
        obj->dx = 1;
    }

    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_BIRDO_SHOT_ENDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        actor_release(obj);
    }
}

/* The arguments: where the egg lands, in pixels (both 0: somewhere on the right). */
bool birdo_lay_egg(Actor *obj)
{
    if (obj->work[PLACE_X] == 0 && obj->work[PLACE_Y] == 0)
    {
        obj->work[PLACE_X] = ((mt19937_next() & 3) << 4) + 96;
        obj->work[PLACE_Y] = ((mt19937_next() & 3) << 4) + 96;
    }

    obj->work[PLACE_X] <<= 8;
    obj->work[PLACE_Y] <<= 8;
    obj->state = birdo_lay_egg_start;
    return true;
}

static void birdo_lay_egg_start(Actor *obj)
{
    sprite_set_action(obj, BIRDO_TAKES_BREATH, SAME_SPRITE, 0);
    obj->state = birdo_lay_egg_spit;
}

bool birdo_inhale(Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[TARGET_HERO] = PARTY_MARIO;
    else
        obj->work[TARGET_HERO] = PARTY_LUIGI;

    obj->state = birdo_inhale_approach;
    return true;
}

static void birdo_inhale_approach(Actor *obj)
{
    sprite_set_action(obj, BIRDO_WALKS, SAME_SPRITE, 0);
    obj->targetX = obj->target->part->homeX + 80 * ONE_PIXEL;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = 0x180;
    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);

    play_sound(SE_ENEMY_WALK, -1);
    obj->state = birdo_inhale_start;
}

static void birdo_inhale_start(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_WALK);
        play_sound(SE_BIRDO_INHALE, -1);
        sprite_set_action(obj, BIRDO_INHALES, SAME_SPRITE, 0);
        obj->timer = 10;
        obj->work[TARGET_COUNT] = 10;

        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = birdo_inhale_catch;
        obj->handlers[CONTACT_HAMMER] = birdo_inhale_hit_by_hammer;
        obj->state = birdo_inhale_pull;
    }
}

static s32 birdo_inhale_catch(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_BIRDO_INHALE);
    if (obj->target->onEnd != NULL)
        obj->target->onEnd(obj->target);

    obj->target->state = hero_inhaled_wait;
    sprite_hide(obj->target->sprite);
    obj->state = birdo_inhale_pull;
    return 0;
}

static s32 birdo_inhale_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = enemy_hit_by_hammer(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    sound_stop_song(SE_BIRDO_INHALE);
    sprite_set_action(obj, BIRDO_IS_HIT, SAME_SPRITE, 0);
    obj->targetX = 60; /* a wait, probably: birdo_inhale_hit_wait counts timer */
    obj->state = birdo_inhale_hit_wait;
    obj->target->state = enemy_go_home_when_there;
    return CONTACT_PARRIED;
}

/* The argument is the row of the table with the orders. */
bool birdo_volley(Actor *obj)
{
    gBirdoVolleyRow = obj->work[SEQUENCE_ROW];
    gBirdoVolleyStep = 0;
    obj->state = birdo_volley_show_hero;
    return true;
}

static void birdo_lay_egg_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BIRDO_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void birdo_egg_landed(Actor *obj)
{
    if (--obj->timer <= 0)
        actor_release(obj);
}

static void birdo_inhale_swallow(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BIRDO_TAKES_BREATH, SAME_SPRITE, 0);
        obj->state = birdo_inhale_spit_out;
    }
}

static void birdo_inhale_spit_out(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BIRDO_SPITS, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_SHOOT, -1);
        effect_spawn_at(EFFECT_BIRDO_SHOOTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
        sprite_show(obj->target->sprite);
        obj->target->state = enemy_go_home_when_there;
        obj->state = birdo_inhale_end;
    }
}

static void birdo_inhale_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BIRDO_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
        obj->target->state = NULL;
    }
}

static void birdo_volley_show_next(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        actor_release(obj->child);

        gBirdoVolleyStep++;
        if (gBirdoVolleyStep > 3 || gBirdoVolleyOrders[gBirdoVolleyRow * 6 + gBirdoVolleyStep] == VOLLEY_END)
        {
            gBirdoVolleyStep = 0;
            obj->state = birdo_volley_begin_turn;
        }
        else
        {
            obj->state = birdo_volley_show_hero;
        }
    }
}

static void birdo_volley_begin_turn(Actor *obj)
{
    obj->work[SEQUENCE_FRAME] = 0;
    obj->work[SEQUENCE_LOOPS] = 0;
    obj->work[SEQUENCE_ROW] = gBirdoVolleyOrders[gBirdoVolleyStep + gBirdoVolleyRow * 6] + VOLLEY_AT_MARIO;
    obj->state = birdo_volley_turn;
    play_sound(SE_APPARITION, -1);
}

static void birdo_volley_next(Actor *obj)
{
    gBirdoVolleyStep++;
    if (gBirdoVolleyStep > 3 || gBirdoVolleyOrders[gBirdoVolleyRow * 6 + gBirdoVolleyStep] == VOLLEY_END)
    {
        sprite_set_action(obj, BIRDO_TURNS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
    else
    {
        obj->state = birdo_volley_begin_turn;
    }
}

static void birdo_volley_turn_wait(Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = birdo_volley_turn;
}

static void birdo_volley_wait(Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = birdo_volley_next;
}

/* ==========================================================================
 * The egg rolls and hatches
 * ========================================================================== */

static void egg_roll_start(Actor *obj)
{
    obj->dx = obj->pos.x / ONE_PIXEL;
    obj->dy = obj->pos.y / ONE_PIXEL;
    obj->work[ARC_DX] = obj->target->part->homeX - obj->dx * ONE_PIXEL;
    obj->work[ARC_DY] = obj->target->part->homeY - obj->dy * ONE_PIXEL;
    sprite_set_action(obj, EGG_ROLLS, SAME_SPRITE, 0);
    obj->pos.z = 16 * ONE_PIXEL;

    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = egg_roll_touch;
    obj->handlers[CONTACT_HAMMER] = egg_roll_hit_by_hammer;
    play_sound(SE_ENEMY_CHARGE, -1);
    obj->state = egg_roll_left;
}

/* An egg is not round: it rolls faster on its long side. */
static void egg_roll_left(Actor *obj)
{
    obj->pos.z = 14 * ONE_PIXEL - gSineTable[(obj->targetZ / 256 - 64) & 0xFF] / 64 * 2;

    if (((obj->targetZ / 256) & 0x7F) >= 0 && ((obj->targetZ / 256) & 0x7F) < 64)
    {
        obj->pos.x -= 0x199;
        obj->targetZ += 0x400;
    }
    else
    {
        obj->pos.x -= 0x133;
        obj->targetZ += 0x300;
    }

    obj->pos.y =
        obj->work[ARC_DY] * (obj->pos.x - obj->dx * ONE_PIXEL) / obj->work[ARC_DX] + obj->dy * ONE_PIXEL;
    obj->sprite->rotation = obj->targetZ;

    if (obj->pos.x / ONE_PIXEL <= -32)
    {
        contact_list_remove(obj);
        obj->pos.x = 256 * ONE_PIXEL;
        obj->pos.y = obj->part->homeY;
        obj->state = egg_roll_return;
        obj->targetZ = 0xF000;
    }
}

static void egg_roll_return(Actor *obj)
{
    obj->pos.z = 14 * ONE_PIXEL - gSineTable[(obj->targetZ / 256 - 64) & 0xFF] / 64 * 2;

    u8 angle = (obj->targetZ / 256) & 0x7F;
    if (angle < 64)
    {
        obj->pos.x -= 0x199;
        obj->targetZ += 0x400;
    }
    else
    {
        obj->pos.x -= 0x133;
        obj->targetZ += 0x300;
    }

    obj->sprite->rotation = obj->targetZ;

    if (obj->pos.x <= obj->part->homeX)
    {
        obj->pos.x = obj->part->homeX;
        obj->state = egg_roll_stop;
    }
}

static void egg_roll_stop(Actor *obj)
{
    s32 oldAngle = obj->targetZ & 0xFF00;

    obj->targetZ += 0x400;
    obj->sprite->rotation = obj->targetZ;
    s32 sine = gSineTable[(obj->targetZ / 256 - 64) & 0xFF];
    obj->pos.z = 14 * ONE_PIXEL - (sine / 64) * 2;

    if ((obj->targetZ & 0xFF00) <= oldAngle)
    {
        sprite_set_action(obj, EGG_STANDS, SAME_SPRITE, 0);
        obj->pos.z = 0;
        obj->sprite->rotation = 0;
        obj->state = NULL;
        sound_stop_song(SE_ENEMY_CHARGE);
    }
}

/* The egg rolls back to its home place on a curve and turns as it goes. */
static void egg_roll_back(Actor *obj)
{
    /* the egg bounces up and down with a sine wave */
    obj->pos.z = 14 * ONE_PIXEL - gSineTable[(obj->targetZ / 256 - 64) & 0xFF] / 64 * 2;

    /* the egg rolls faster in the first half of its turn */
    u8 angle = (obj->targetZ / 256) & 0x7F;
    if (angle < 64)
    {
        obj->pos.x += 6 * ONE_PIXEL;
        obj->targetZ -= 0xC00;
    }
    else
    {
        obj->pos.x += 4 * ONE_PIXEL;
        obj->targetZ -= 0x900;
    }

    /* the egg's y follows its x on the way back */
    obj->pos.y =
        obj->work[ARC_DY] * (obj->pos.x - obj->dx * ONE_PIXEL) / obj->work[ARC_DX] + obj->dy * ONE_PIXEL;
    obj->sprite->rotation = obj->targetZ;

    /* the egg is back at its place */
    if (obj->pos.x >= obj->part->homeX)
    {
        obj->pos.x = obj->part->homeX;
        obj->pos.y = obj->part->homeY;
        obj->state = egg_roll_back_stop;
    }
}

static void egg_roll_back_stop(Actor *obj)
{
    s32 oldAngle = obj->targetZ & 0xFF00;

    obj->targetZ -= 0xC00;
    obj->sprite->rotation = obj->targetZ;
    s32 sine = gSineTable[(obj->targetZ / 256 - 64) & 0xFF];
    obj->pos.z = 14 * ONE_PIXEL - (sine / 64) * 2;

    if ((obj->targetZ & 0xFF00) >= oldAngle)
    {
        sprite_set_action(obj, EGG_STANDS, SAME_SPRITE, 0);
        obj->pos.z = 0;
        obj->sprite->rotation = 0;
        obj->state = NULL;
    }
}

/* It hops once if it aims at Luigi, twice for Mario. */
bool egg_roll(Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->targetZ = 3 * ONE_PIXEL;
    obj->state = egg_roll_hop;
    return true;
}

static void egg_roll_hop(Actor *obj)
{
    obj->pos.z += obj->targetZ;
    obj->targetZ -= 0x80;

    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        obj->work[AIM_HERO]--;

        if (obj->work[AIM_HERO] == 0)
            obj->targetZ = 3 * ONE_PIXEL;
        else
            obj->state = egg_roll_start;
    }
}

/* The egg falls to the ground and hatches into a Bob-omb, which then chooses a hero. */
static void egg_hatch_land(Actor *obj)
{
    /* the egg falls under gravity */
    obj->pos.z += obj->work[FALL_SPEED];
    obj->work[FALL_SPEED] -= obj->work[FALL_GRAVITY];

    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        sprite_set_action(obj, EGG_BOB_OMB_RUNS, SPRITE_EGG_BOB_OMB, 0);
        Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
        Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

        /* the Bob-omb picks Mario or Luigi by chance */
        if (mt19937_next() & 1)
            obj->targetY = mario->part->homeY;
        else
            obj->targetY = luigi->part->homeY;

        obj->targetX = obj->target->part->homeX + 64 * ONE_PIXEL;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x280;
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        play_sound(SE_DIVE, -1);

        obj->state = egg_hatch_choose_hero;
    }
}

bool egg_hatch(Actor *obj)
{
    obj->state = egg_hatch_start;
    return true;
}

static void egg_hatch_start(Actor *obj)
{
    sprite_set_action(obj, EGG_BREAKS, SAME_SPRITE, 0);
    play_sound(SE_SWALLOW, -1);
    obj->state = egg_hatch_jump_out;
}

static void egg_hatch_jump_out(Actor *obj)
{
    effect_spawn_at(EFFECT_EGG_BREAKS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL,
                    obj);
    sprite_set_action(obj, EGG_BOB_OMB_JUMPS_OUT, SPRITE_EGG_BOB_OMB, 0);
    obj->work[FALL_SPEED] = 0x300;
    obj->work[FALL_GRAVITY] = 0x33;
    obj->state = egg_hatch_land;
}

static s32 egg_roll_touch(Actor *obj, Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = egg_roll_left;
    return 0;
}

static s32 egg_roll_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    contact_list_remove(obj);
    obj->dx = obj->pos.x / ONE_PIXEL;
    obj->dy = obj->pos.y / ONE_PIXEL;
    obj->work[ARC_DX] = obj->part->homeX - obj->dx * ONE_PIXEL;
    obj->work[ARC_DY] = obj->part->homeY - obj->dy * ONE_PIXEL;
    obj->targetZ += 0x3000;
    obj->state = egg_roll_back;
    return CONTACT_PARRIED;
}

static void egg_hatch_choose_hero(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->targetX = obj->target->part->homeX + 48 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x280;
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = egg_hatch_run;
    }
}

static void egg_hatch_run(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = egg_hatch_touch;
        obj->handlers[CONTACT_JUMP] = egg_hatch_hit_by_jump;

        obj->targetX = -32 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x280;
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = egg_hatch_gone;
    }
}

static void egg_hatch_gone(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_DIVE);
        contact_list_remove(obj);
        part_release(obj->part);
        part_leave_ring(obj->part);
    }
}

static s32 egg_hatch_touch(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_DIVE);
    sprite_set_action(obj, EGG_BOB_OMB_BURSTS, SPRITE_EGG_BOB_OMB, 0);
    obj->motionLeft = 0;
    obj->state = egg_hatch_explode;
    play_sound(SE_BUMP, -1);
    return 0;
}

static s32 egg_hatch_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = jump_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    sound_stop_song(SE_DIVE);
    sprite_set_action(obj, EGG_BOB_OMB_BURSTS, SPRITE_EGG_BOB_OMB, 0);
    obj->motionLeft = 0;
    obj->state = egg_hatch_explode;
    play_sound(SE_BUMP, -1);
    return CONTACT_PARRIED;
}

static void egg_hatch_explode(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        effect_spawn_at(EFFECT_EGG_BOB_OMB_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
        obj->timer = 5;
        obj->state = egg_hatch_explode_end;
    }
}

static void egg_hatch_explode_end(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        part_release(obj->part);
        part_leave_ring(obj->part);
    }
}

/* State of the hero in Birdo's mouth. */
static void hero_inhaled_wait(Actor *obj) {}

static void birdo_inhale_hit_wait(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, BIRDO_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* ==========================================================================
 * Popple's dash and blows
 * ========================================================================== */

static void popple_dash_turn(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        if (obj->target->part->id == PART_ID_MARIO)
            sprite_set_action(obj, POPPLE_DASH_AIMS_AT_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, POPPLE_DASH_AIMS_AT_LUIGI, SAME_SPRITE, 0);

        obj->sprite->flipX = 0;
        obj->timer = 60;
        obj->state = popple_dash_set_off;
    }
}

static void popple_dash_set_off(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->sprite->flipX = 1;
        play_sound(SE_ENEMY_SCURRY, -1);
        sprite_set_action(obj, POPPLE_DASHES_GRINNING, SAME_SPRITE, 0);
        obj->work[DRIFT_X] = obj->baseX;
        obj->work[DRIFT_Y] = obj->baseY;
        obj->work[DRIFT_MOVED] = 0;

        obj->targetX = obj->baseX - obj->target->pos.x;
        obj->targetY = obj->target->pos.y - obj->baseY;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = popple_dash_touch;
        obj->handlers[CONTACT_HAMMER] = popple_dash_hit_by_hammer;
        obj->state = popple_dash_run;
    }
}

bool popple_dash(Actor *obj)
{
    obj->state = popple_dash_walk;
    return true;
}

static void popple_dash_walk(Actor *obj)
{
    sprite_set_action(obj, POPPLE_WALKS_AWAY, SAME_SPRITE, 0);
    obj->targetX = 120 * ONE_PIXEL;
    obj->targetY = 104 * ONE_PIXEL;
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = 0x100;
    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);

    obj->state = popple_dash_arrive;
    play_sound(SE_ENEMY_SCURRY, -1);
}

static void popple_dash_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        sprite_set_action(obj, POPPLE_STANDS_TURNED_AWAY, SAME_SPRITE, 0);
        obj->timer = 4;
        obj->state = popple_dash_turn;
    }
}

static void popple_blows_jump(Actor *obj)
{
    sprite_set_action(obj, POPPLE_HAMMER_JUMPS, SAME_SPRITE, 0);
    obj->targetZ = obj->work[BLOWS_LEFT]; /* the jump needs its place */
    obj->targetX = 112 * ONE_PIXEL;
    obj->targetY = 104 * ONE_PIXEL;
    obj->dx = obj->pos.x / ONE_PIXEL;
    obj->dy = obj->pos.y / ONE_PIXEL;
    obj->dh = obj->pos.z / ONE_PIXEL;

    s32 distX = obj->targetX - obj->dx * ONE_PIXEL;
    s32 distY = obj->targetY - obj->dy * ONE_PIXEL;
    s32 frames = gSqrt(distX * distX + distY * distY) / 0x280;
    s32 curve = 48 * ONE_PIXEL / ((frames / 2) * (frames / 2));
    if (curve == 1)
        curve = 2;

    obj->work[ARC_CURVE] = -curve;
    obj->work[ARC_FRAMES] = frames;
    obj->work[ARC_DX] = distX;
    obj->work[ARC_DY] = distY;
    obj->timer = 0;
    obj->state = popple_blows_land;
}

static void popple_blows_land(Actor *obj)
{
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
    s32 fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    if (obj->timer >= obj->work[ARC_FRAMES] / 2 && obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        sprite_set_action(obj, POPPLE_HAMMER_LIFTS, SAME_SPRITE, 0);
        play_sound(SE_COMES_DOWN, -1);
        effect_spawn_at(EFFECT_POPPLE_LANDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->work[BLOWS_LEFT] = obj->targetZ;
        obj->state = popple_blows_start;
    }
}

static void popple_blows_hit(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, POPPLE_HAMMER_STRIKES, SAME_SPRITE, 0);
        play_sound(SE_SWING, -1);
        effect_spawn_at(EFFECT_POPPLE_STRIKES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_POPPLE_HAMMER);

        obj->handlers[CONTACT_BODY] = popple_blows_touch;
        obj->handlers[CONTACT_HAMMER] = popple_blows_hit_by_hammer;
        obj->state = popple_blows_next;
    }
}

static void popple_blows_next(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (--obj->work[BLOWS_LEFT] <= 0)
        {
            sprite_set_action(obj, POPPLE_WALKS_HOME, SAME_SPRITE, 0);
            obj->state = enemy_go_home_when_there;
        }
        else
        {
            sprite_set_action(obj, POPPLE_HAMMER_STEPS_BACK, SAME_SPRITE, 0);
            obj->targetX = 112 * ONE_PIXEL;
            obj->targetY = 104 * ONE_PIXEL;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x100;
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = popple_blows_stepped_back;
        }
    }
}

/* The argument is the number of blows (0: 5). */
bool popple_blows(Actor *obj)
{
    if (obj->work[BLOWS_LEFT] == 0)
        obj->work[BLOWS_LEFT] = 5;

    obj->state = popple_blows_jump;
    return true;
}

/* ==========================================================================
 * Popple throws items
 * ========================================================================== */

/* The thing keeps in targetZ what it is (enum BagItem), in targetY the height of its hops. */
static void popple_throw_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        s32 arc;
        u8 way;
        u32 kind;
        Actor *launched;

        /* Popple throws a bag: the throw sound plays */
        sprite_set_action(obj, POPPLE_BAG_THROWS, SAME_SPRITE, 0);
        play_sound(SE_ITEM_THROWN, -1);

        /* the item is rolled in 100: 10 mushroom, 60 coin, 5 poison, 10 Bob-omb, 5 false mushroom, 10 low
         * Bob-omb */
        u8 roll = mt19937_next() % 100;
        if (roll < 10)
            kind = BAG_MUSHROOM;
        else if (roll < 70)
            kind = BAG_COIN;
        else if (roll < 75)
            kind = BAG_POISON_MUSHROOM;
        else if (roll < 85)
            kind = BAG_BOB_OMB;
        else if (roll < 90)
            kind = BAG_FALSE_MUSHROOM;
        else
            kind = BAG_BOB_OMB_LOW;

        switch (kind)
        {
        case BAG_MUSHROOM:
            launched = actor_spawn(obj->part, SPRITE_ITEM, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                                   obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
            break;

        case BAG_COIN:
            launched = actor_spawn(obj->part, SPRITE_COIN, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                                   obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
            break;

        case BAG_POISON_MUSHROOM:
        case BAG_FALSE_MUSHROOM:
            launched = actor_spawn(obj->part, SPRITE_POISON_MUSHROOM, obj->baseX / ONE_PIXEL,
                                   obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
            break;

        case BAG_BOB_OMB:
        case BAG_BOB_OMB_LOW:
            launched = actor_spawn(obj->part, SPRITE_BAG_BOB_OMB, obj->baseX / ONE_PIXEL,
                                   obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
            break;
        }

        launched->drawGroup = obj->drawGroup;
        launched->drawDepth = obj->drawDepth;
        launched->shadow = 1;

        /* items before the false mushroom are thrown high, the rest low; the way picks Mario or Luigi */
        if (kind < BAG_FALSE_MUSHROOM)
            way = mt19937_next() % 2;
        else
            way = mt19937_next() % 2 + THROW_LOW_MARIO;

        s32 slot = SLOT_MARIO;
        Actor *target = &gWorld->slots[slot | way]->body;
        launched->targetX = target->part->homeX;
        launched->targetY = target->part->homeY;
        launched->dx = launched->baseX / ONE_PIXEL;
        launched->dy = launched->baseY / ONE_PIXEL;
        launched->dh = launched->baseZ / ONE_PIXEL;

        /* the way to the target from where the item starts */
        s32 deltaX = launched->targetX - launched->dx * ONE_PIXEL;
        s32 deltaY = launched->targetY - launched->dy * ONE_PIXEL;
        s32 dist = gSqrt(deltaX * deltaX + deltaY * deltaY);

        /* high throws cover two thirds of the way, low ones a third */
        switch (way)
        {
        case THROW_HIGH_MARIO:
            dist = dist * 2 / 3;
            deltaX = deltaX * 2 / 3;
            deltaY = deltaY * 2 / 3;
            break;

        case THROW_HIGH_LUIGI:
            dist = dist * 2 / 3;
            deltaX = deltaX * 2 / 3;
            deltaY = deltaY * 2 / 3;
            break;

        case THROW_LOW_MARIO:
            dist /= 3;
            deltaX /= 3;
            deltaY /= 3;
            break;

        default: /* THROW_LOW_LUIGI */
            dist /= 3;
            deltaX /= 3;
            deltaY /= 3;
            break;
        }

        /* the flight takes frames by the distance */
        s32 frames = dist / 563;
        s32 halfFrames = frames / 2;

        /* the arc: high throws go up to 64 pixels, low ones to 4 */
        switch (way)
        {
        case THROW_HIGH_MARIO:
            arc = 64 * ONE_PIXEL / (halfFrames * halfFrames);
            launched->targetY = 64 * ONE_PIXEL;
            break;

        case THROW_HIGH_LUIGI:
            arc = 64 * ONE_PIXEL / (halfFrames * halfFrames);
            launched->targetY = 64 * ONE_PIXEL;
            break;

        case THROW_LOW_MARIO:
            arc = 4 * ONE_PIXEL / (halfFrames * halfFrames);
            launched->targetY = 4 * ONE_PIXEL;
            break;

        default: /* THROW_LOW_LUIGI */
            arc = 4 * ONE_PIXEL / (halfFrames * halfFrames);
            launched->targetY = 4 * ONE_PIXEL;
            break;
        }

        if (arc == 1)
            arc = 2;

        /* the item's arc, frames and path are set */
        launched->work[ARC_CURVE] = -arc;
        launched->work[ARC_FRAMES] = frames;
        launched->work[ARC_DX] = deltaX;
        launched->work[ARC_DY] = deltaY;
        launched->timer = 0;
        launched->targetX = dist;
        launched->targetZ = kind;

        /* the item flies; a hero who touches it gets its effect */
        launched->state = popple_item_fly;
        launched->attack = obj->attack;
        launched->onEnd = actor_end_attack;
        launched->hitOnce = 1;
        launched->skipHurt = 0;
        contact_list_add_enemy(launched);
        launched->handlers[CONTACT_JUMP] = launched->handlers[CONTACT_BODY] = popple_item_touch;
        obj->state = popple_throw_recover;
    }
}

static void popple_throw_next(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        if (--obj->targetZ <= 0)
        {
            sprite_set_action(obj, POPPLE_BAG_DRAGS_HOME, SAME_SPRITE, 0);
            obj->targetX = obj->part->homeX;
            obj->targetY = obj->part->homeY;
            obj->targetZ = obj->part->homeZ;
            obj->motionSpeed = 0x180;
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = popple_throw_home;
        }
        else
        {
            sprite_set_action(obj, POPPLE_BAG_SEARCHES, SAME_SPRITE, 0);
            obj->state = popple_throw_release;
        }
    }
}

static void popple_item_fly(Actor *obj)
{
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
    s32 fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + obj->targetY + obj->dh * ONE_PIXEL;
    obj->timer++;

    if (obj->pos.x / ONE_PIXEL < -32)
    {
        actor_release(obj);
    }
    else if (obj->timer >= obj->work[ARC_FRAMES] / 2 && obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        obj->timer = 0;
        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;
    }
}

/* A hero who touches a thrown item gets what it is: a heal, a coin, poison, or a Bob-omb's hit. */
static s32 popple_item_touch(Actor *item, Actor *unit, s32 face)
{
    s32 itemKind = item->targetZ;
    s32 hp;

    switch (itemKind)
    {
    /* a mushroom heals the unit */
    case BAG_MUSHROOM:
        hp = points_restored(unit->part->hp, unit->part->maxHp, 8);
        heal_popup_spawn(hp - unit->part->hp, unit->baseX / ONE_PIXEL, unit->baseY / ONE_PIXEL,
                         part_height(unit->part), 1);
        unit->part->hp = hp;
        effect_spawn_at(EFFECT_ITEM_HEALS, unit->baseX / ONE_PIXEL, unit->baseY / ONE_PIXEL,
                        unit->baseZ / ONE_PIXEL, unit);
        break;

    case BAG_COIN:
        gWorld->coinGain = itemKind; /* 1 */
        effect_spawn_at(EFFECT_BAG_COIN, unit->baseX / ONE_PIXEL, unit->baseY / ONE_PIXEL,
                        unit->baseZ / ONE_PIXEL, unit);
        play_sound(SE_COIN, -1);
        break;

    case BAG_POISON_MUSHROOM:
        status_try_poison_short(unit->part, 200);
        effect_spawn_at(EFFECT_ITEM_POISONS, unit->baseX / ONE_PIXEL, unit->baseY / ONE_PIXEL,
                        unit->baseZ / ONE_PIXEL, unit);
        play_sound(SE_SEED, -1);
        break;

    /* a Bob-omb hits the unit and bursts */
    default:
        enemy_attack_hit(item, unit, FACE_UNKNOWN);
        effect_spawn_at(EFFECT_BAG_BOB_OMB_BURSTS, unit->baseX / ONE_PIXEL, unit->baseY / ONE_PIXEL,
                        unit->baseZ / ONE_PIXEL, unit);
        contact_list_remove(item);
        break;
    }

    actor_release(item);
    return -1;
}

bool popple_throw(Actor *obj)
{
    obj->state = popple_throw_walk;
    return true;
}

static void popple_dash_run(Actor *obj)
{
    obj->work[DRIFT_MOVED] += 460;
    obj->pos.x = obj->work[DRIFT_X] - obj->work[DRIFT_MOVED];
    obj->pos.y = obj->work[DRIFT_Y] + (obj->targetY * obj->work[DRIFT_MOVED]) / obj->targetX;

    if (obj->pos.x / ONE_PIXEL <= -32)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        obj->pos.x = 300 * ONE_PIXEL;
        obj->pos.y = obj->part->homeY;
        obj->state = popple_dash_gone;
    }
}

static void popple_dash_gone(Actor *obj)
{
    obj->state = NULL;
}

static void popple_dash_home(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_FUMES, SAME_SPRITE, 0);
        obj->state = popple_dash_end;
    }
}

static void popple_dash_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, POPPLE_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void popple_dash_stop(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, POPPLE_WALKS_AWAY, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 popple_dash_touch(Actor *obj, Actor *partner, s32 face)
{
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    contact_list_remove(obj);
    obj->pos.x = obj->target->part->homeX;
    sprite_set_action(obj, POPPLE_SEARCHES_POCKETS, SAME_SPRITE, 0);
    obj->timer = 2;
    obj->state = popple_dash_stop;
    return 0;
}

static s32 popple_dash_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = enemy_hit_by_hammer(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    sound_stop_song(SE_ENEMY_SCURRY);
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->motionSpeed = 0x280;
    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);

    obj->state = popple_dash_home;
    return CONTACT_PARRIED;
}

/* ==========================================================================
 * Popple's blows and the dash home
 * ========================================================================== */

static void popple_blows_start(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, POPPLE_HAMMER_RUNS, SAME_SPRITE, 0);
        obj->work[BLOWS_HERO] = mt19937_next() & 1;
        gEffectFollower = NULL;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = popple_blows_hit_by_hammer;
        obj->state = popple_blows_run;
    }
}

/* The two heroes in turn. */
static void popple_blows_run(Actor *obj)
{
    ActorPart *hero = gWorld->slots[SLOT_MARIO + (obj->work[BLOWS_HERO] & 1)];

    obj->targetX = hero->body.part->homeX + 32 * ONE_PIXEL;
    obj->targetY = hero->body.part->homeY;
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = 0x180;
    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);

    play_sound(SE_ENEMY_SCURRY, -1);
    obj->state = popple_blows_arrive;
}

static void popple_blows_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        sprite_set_action(obj, POPPLE_HAMMER_RAISES, SAME_SPRITE, 0);
        obj->state = popple_blows_wind_up;
    }
}

static void popple_blows_wind_up(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, POPPLE_HAMMER_WINDS_UP, SAME_SPRITE, 0);
        obj->timer = 5;
        obj->state = popple_blows_hit;
    }
}

static void popple_throw_walk(Actor *obj)
{
    sprite_set_action(obj, POPPLE_FETCHES_BAG, SAME_SPRITE, 0);
    obj->targetX = 280 * ONE_PIXEL;
    obj->targetY = obj->baseY;
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = 0x199;
    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);

    obj->state = popple_throw_walk_on;
    play_sound(SE_ENEMY_SCURRY, -1);
}

static void popple_throw_walk_on(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_BAG_DRAGS, SAME_SPRITE, 0);
        obj->targetX = 168 * ONE_PIXEL;
        obj->targetY = 104 * ONE_PIXEL;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x199;
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = popple_throw_start;
    }
}

static void popple_throw_start(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        obj->targetZ = 20; /* throws */
        sprite_set_action(obj, POPPLE_BAG_SEARCHES, SAME_SPRITE, 0);
        obj->state = popple_throw_release;
    }
}

static void popple_blows_stepped_back(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->work[BLOWS_HERO]++;
        obj->state = popple_blows_run;
    }
}

static void popple_blows_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 popple_blows_touch(Actor *obj, Actor *other, s32 face)
{
    play_sound(SE_HEAVY_BLOW, -1);
    enemy_attack_hit(obj, other, FACE_UNKNOWN);
    effect_spawn_at(EFFECT_POPPLE_HITS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = popple_blows_next;
    return 0;
}

static s32 popple_blows_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = enemy_hit_by_hammer(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    sprite_set_action(obj, POPPLE_WALKS_HOME, SAME_SPRITE, 0);
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->motionSpeed = 0x180;
    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);

    obj->state = popple_blows_end;
    return CONTACT_PARRIED;
}

static void popple_throw_recover(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, POPPLE_BAG_WAITS, SAME_SPRITE, 0);
        obj->timer = 1;
        obj->state = popple_throw_next;
    }
}

static void popple_throw_home(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        /* Nothing in this attack sets work[BLOWS_HERO]: it is left over from an earlier one. */
        if (obj->work[BLOWS_HERO] != 0)
            sprite_set_action(obj, POPPLE_BAG_GRINS, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, POPPLE_BAG_FUMES, SAME_SPRITE, 0);

        obj->state = popple_throw_end;
    }
}

static void popple_throw_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, POPPLE_BAG_KNOCKS_AWAY, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_POPPLE_BAG_FLIES_OFF, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = popple_throw_stand_up;
    }
}

static void popple_throw_stand_up(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, POPPLE_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}
