/* Attacks of Trunkle: he throws his fists at one row or both, or breathes in, which draws things past the
 * heroes. The little Trunkles creep through the ground and punch the heroes again and again, or roll at
 * one. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/trunkle.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "menu/gear.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

enum SpinWork
{
    SPIN_KIND,
    SPIN_ROTATION,
    SPIN_SCALE
};

/* one of Trunkle's shots */
enum RowShotWork
{
    ROW_SHOT_CROSSES, /* changes the row in front of the heroes */
    ROW_SHOT_SPEED
};

/* Trunkle */
enum ShootWork
{
    SHOOT_SPEED, /* of his shots */
    SHOOT_LOOPS  /* of his arms before he shoots */
};

/* Trunkle rolling */
enum TumbleWork
{
    TUMBLE_ROTATION
};

/* At whom he throws (u.dx) */
enum TrunkleTarget
{
    TRUNKLE_AT_MARIO = 0,
    TRUNKLE_AT_LUIGI = 1,
    TRUNKLE_AT_BOTH = 2
};

enum TrunkleAction
{
    TRUNKLE_STANDS = 0,
    TRUNKLE_DRAWS_BACK_FOR_MARIO = 2, /* a fist, or both */
    TRUNKLE_WHIRLS_FOR_MARIO = 3,
    TRUNKLE_THROWS_AT_MARIO = 4,
    TRUNKLE_HAS_THROWN_AT_MARIO = 5, /* without the fist, which then comes back */

    TRUNKLE_DRAWS_BACK_FOR_LUIGI = 6,
    TRUNKLE_WHIRLS_FOR_LUIGI = 7,
    TRUNKLE_THROWS_AT_LUIGI = 8,
    TRUNKLE_HAS_THROWN_AT_LUIGI = 9,

    TRUNKLE_DRAWS_BACK_FOR_BOTH = 10,
    TRUNKLE_WHIRLS_FOR_BOTH = 11,
    TRUNKLE_THROWS_AT_BOTH = 12,
    TRUNKLE_HAS_THROWN_AT_BOTH = 13,

    TRUNKLE_OPENS_MOUTH = 14,
    TRUNKLE_INHALES = 15,
    TRUNKLE_CHEWS = 16
};

enum LittleTrunkleAction
{
    LITTLE_TRUNKLE_STANDS = 0,
    LITTLE_TRUNKLE_IS_HURT = 1,
    LITTLE_TRUNKLE_DIGS_IN = 2,
    LITTLE_TRUNKLE_CREEPS = 3,   /* only the sprout is seen */
    LITTLE_TRUNKLE_COMES_UP = 4, /* as far as its face */
    LITTLE_TRUNKLE_WAITS = 5,
    LITTLE_TRUNKLE_PUNCHES = 6, /* a fist flies round it */
    LITTLE_TRUNKLE_DIGS_IN_AGAIN = 7,
    LITTLE_TRUNKLE_CREEPS_HOME = 8,
    LITTLE_TRUNKLE_COMES_OUT = 9,

    LITTLE_TRUNKLE_CURLS_UP = 10, /* behind its fists */
    LITTLE_TRUNKLE_ROLLS = 11,
    LITTLE_TRUNKLE_UNCURLS = 12,
    LITTLE_TRUNKLE_WALKS_HOME = 13
};

enum TrunkleSprite
{
    SPRITE_TRUNKLE_FIST_1 = 0x4051,         /* flies to Mario */
    SPRITE_TRUNKLE_FIST_2 = 0x4052,         /* to Luigi */
    SPRITE_TRUNKLE_ROLLING_FIST_1 = 0x4053, /* the same, on the ground */
    SPRITE_TRUNKLE_ROLLING_FIST_2 = 0x4054,
    SPRITE_INHALED_SHARPEA = 0x4055 /* one picture */
};

enum TrunkleEffect
{
    EFFECT_TRUNKLE_THROWS_AT_MARIO = 0x23A9, /* chips of rock, the map shakes */
    EFFECT_TRUNKLE_THROWS_AT_LUIGI = 0x23B6,
    EFFECT_TRUNKLE_FIST_FLIES = 0x23C3,       /* dust behind it */
    EFFECT_TRUNKLE_FIST_ROLLS = 0x23CC,       /* the same */
    EFFECT_TRUNKLE_INHALES = 0x23D5,          /* brown specks fly to his mouth */
    EFFECT_TRUNKLE_CHEWS = 0x23DE,            /* chips of rock, then a blue flash */
    EFFECT_TRUNKLE_FIST_BREAKS = 0x2423,      /* chips of rock */
    EFFECT_TRUNKLE_WHIRLS_FOR_MARIO = 0x242B, /* dust to both sides */
    EFFECT_TRUNKLE_WHIRLS_FOR_LUIGI = 0x2434,

    EFFECT_LITTLE_TRUNKLE_DIGS_IN = 0x243D, /* a ring of dust, the map shakes */
    EFFECT_LITTLE_TRUNKLE_CREEPS = 0x244B,  /* dust behind it */
    EFFECT_LITTLE_TRUNKLE_COMES_UP = 0x2454,
    EFFECT_LITTLE_TRUNKLE_COMES_OUT = 0x2462,
    EFFECT_LITTLE_TRUNKLE_PUNCHES = 0x2470, /* dust */
    EFFECT_LITTLE_TRUNKLE_DIGS_IN_AGAIN = 0x2479,
    EFFECT_LITTLE_TRUNKLE_CREEPS_HOME = 0x2487,
    EFFECT_LITTLE_TRUNKLE_ROLLS = 0x2490,
    EFFECT_LITTLE_TRUNKLE_ROLLS_BACK = 0x2499
};

enum TrunkleHitbox
{
    HITBOX_LITTLE_TRUNKLE_FIST = 0x183E
};

/* What he breathes in (work[SPIN_KIND]) */
enum InhaledItem
{
    INHALED_MUSHROOM,
    INHALED_POISON_MUSHROOM,
    INHALED_SHARPEA
};

static void trunkle_shoot_fire(Actor *obj);
static void trunkle_shot_1_approach(Actor *obj);
static void trunkle_shot_1_pass(Actor *obj);
static void trunkle_shot_2_approach(Actor *obj);
static void trunkle_shot_2_pass(Actor *obj);
static void inhaled_item_hop(Actor *obj);
static s32 inhaled_item_touch(Actor *obj, Actor *owner, s32 face);

static void trunkle_punch_run(Actor *obj);
static void trunkle_punch_run_home(Actor *obj);
static void trunkle_roll_run(Actor *obj);
static void trunkle_roll_turn(Actor *obj);
static void trunkle_roll_back(Actor *obj);
static void trunkle_shoot(Actor *obj);
static void trunkle_shoot_aim(Actor *obj);

static void trunkle_inhale_start(Actor *obj);
static void trunkle_inhale_open(Actor *obj);
static void trunkle_inhale_scroll_in(Actor *obj);
static void trunkle_punch_start(Actor *obj);
static void trunkle_roll_crouch(Actor *obj);
static void trunkle_shoot_end(Actor *obj);
static s32 trunkle_shot_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void trunkle_shot_1_cross(Actor *obj);
static void trunkle_shot_2_cross(Actor *obj);

static void inhaled_item_vanish(Actor *obj);
static void trunkle_inhale_swallow(Actor *obj);
static void trunkle_inhale_scroll_out(Actor *obj);
static void trunkle_punch_raise(Actor *obj);
static void trunkle_punch_turn(Actor *obj);
static void trunkle_punch_end(Actor *obj);
static s32 trunkle_punch_touch(Actor *obj, Actor *partner, s32 face);
static s32 trunkle_punch_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

static void trunkle_roll_end(Actor *obj);
static s32 trunkle_roll_touch(Actor *obj, Actor *partner, s32 face);
static s32 trunkle_roll_hit_by_jump(Actor *obj, Actor *partner, s32 face);
static void trunkle_roll_walk_home(Actor *obj);

/* Trunkle swings its arms; after some rounds it throws. */
static void trunkle_shoot_charge(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        /* every 8 frames a whirl at each arm that is going to throw */
        if (obj->dx == TRUNKLE_AT_MARIO || obj->dx == TRUNKLE_AT_BOTH)
            effect_spawn_at(EFFECT_TRUNKLE_WHIRLS_FOR_MARIO, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        if (obj->dx == TRUNKLE_AT_LUIGI || obj->dx == TRUNKLE_AT_BOTH)
            effect_spawn_at(EFFECT_TRUNKLE_WHIRLS_FOR_LUIGI, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);

        obj->timer = 8;
    }

    if (obj->sprite->animDone)
    {
        /* targetX counts the rounds */
        obj->targetX -= 1;

        if (obj->targetX <= 0)
        {
            sound_stop_song(SE_ENEMY_CHARGE);

            switch (obj->dx)
            {
            case TRUNKLE_AT_MARIO:
                sprite_set_action(obj, TRUNKLE_THROWS_AT_MARIO, SAME_SPRITE, 0);
                break;
            case TRUNKLE_AT_LUIGI:
                sprite_set_action(obj, TRUNKLE_THROWS_AT_LUIGI, SAME_SPRITE, 0);
                break;
            default:
                sprite_set_action(obj, TRUNKLE_THROWS_AT_BOTH, SAME_SPRITE, 0);
                break;
            }

            obj->state = trunkle_shoot_fire;
        }
    }
}

/* ==========================================================================
 * Trunkle fires fists at the heroes
 * ========================================================================== */

/* A chance of 40 % for shots that change the row in front of the heroes; the others fly straight on. */
static void trunkle_shoot_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        Actor *child;

        /* the pose shows which hero the fists go to */
        switch (obj->dx)
        {
        case TRUNKLE_AT_MARIO:
            sprite_set_action(obj, TRUNKLE_HAS_THROWN_AT_MARIO, SAME_SPRITE, 0);
            break;
        case TRUNKLE_AT_LUIGI:
            sprite_set_action(obj, TRUNKLE_HAS_THROWN_AT_LUIGI, SAME_SPRITE, 0);
            break;
        default:
            sprite_set_action(obj, TRUNKLE_HAS_THROWN_AT_BOTH, SAME_SPRITE, 0);
            break;
        }

        /* the sound as the fists leave */
        play_sound(SE_VANISH, -1);

        if (mt19937_next() % 10 < 4)
            obj->dy = 1;
        else
            obj->dy = 0;

        Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
        Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

        /* the fist for Mario, when Trunkle aims at him or at both */
        if (obj->dx == TRUNKLE_AT_MARIO || obj->dx == TRUNKLE_AT_BOTH)
        {
            s32 heightBias;

            effect_spawn_at(EFFECT_TRUNKLE_THROWS_AT_MARIO, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);

            /* Four of ten shots cross over to the other row on their way (dy); the others fly higher. */
            heightBias = 0;

            if (obj->dy != 0)
            {
                child =
                    actor_spawn(obj->part, SPRITE_TRUNKLE_ROLLING_FIST_1, obj->baseX / ONE_PIXEL - 29,
                                obj->baseY / ONE_PIXEL - 6, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
                child->work[ROW_SHOT_CROSSES] = 1;
            }
            else
            {
                child =
                    actor_spawn(obj->part, SPRITE_TRUNKLE_FIST_1, obj->baseX / ONE_PIXEL - 29,
                                obj->baseY / ONE_PIXEL - 6, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
                child->work[ROW_SHOT_CROSSES] = 0;
                heightBias = 12 * ONE_PIXEL;
            }

            /* the fist starts to approach the hero */
            child->state = trunkle_shot_1_approach;
            obj->child = child;

            child->shadow = 1;
            child->hitOnce = obj->hitOnce;
            child->skipHurt = obj->skipHurt;
            child->onEnd = actor_end_attack;
            child->attack = obj->attack;
            child->target = obj->target;

            /* the fist can be hit with the hammer */
            contact_list_add_enemy(child);
            child->handlers[CONTACT_HAMMER] = trunkle_shot_hit_by_hammer;
            child->work[ROW_SHOT_SPEED] = obj->work[SHOOT_SPEED];
            child->targetX = obj->pos.x - 32 * ONE_PIXEL;
            child->targetY = mario->part->homeY;
            child->targetZ = obj->pos.z + heightBias;

            /* the fist starts to move along its line */
            child->arrived = 1;
            child->motionSpeed = child->work[ROW_SHOT_SPEED];
            child->motionStart = 0;
            start_motion(child);
            child->timer = 10;
        }

        /* the fist for Luigi, when Trunkle aims at him or at both */
        if (obj->dx == TRUNKLE_AT_LUIGI || obj->dx == TRUNKLE_AT_BOTH)
        {
            s32 heightBias;

            effect_spawn_at(EFFECT_TRUNKLE_THROWS_AT_LUIGI, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
            heightBias = 0;

            if (obj->dy != 0)
            {
                child =
                    actor_spawn(obj->part, SPRITE_TRUNKLE_ROLLING_FIST_2, obj->baseX / ONE_PIXEL,
                                obj->baseY / ONE_PIXEL + 3, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
                child->work[ROW_SHOT_CROSSES] = 1;
            }
            else
            {
                child =
                    actor_spawn(obj->part, SPRITE_TRUNKLE_FIST_2, obj->baseX / ONE_PIXEL,
                                obj->baseY / ONE_PIXEL + 3, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
                child->work[ROW_SHOT_CROSSES] = 0;
                heightBias = 12 * ONE_PIXEL;
            }

            child->state = trunkle_shot_2_approach;
            child->child = obj->child;
            obj->child = child;

            child->shadow = 1;
            child->hitOnce = obj->hitOnce;
            child->skipHurt = obj->skipHurt;
            child->onEnd = actor_end_attack;
            child->attack = obj->attack;
            child->target = obj->target;

            contact_list_add_enemy(child);
            child->handlers[CONTACT_HAMMER] = trunkle_shot_hit_by_hammer;
            child->work[ROW_SHOT_SPEED] = obj->work[SHOOT_SPEED];
            child->targetX = obj->pos.x - 48 * ONE_PIXEL;
            child->targetY = luigi->part->homeY;
            child->targetZ = obj->pos.z + heightBias;

            child->arrived = 1;
            child->motionSpeed = child->work[ROW_SHOT_SPEED];
            child->motionStart = 0;
            start_motion(child);
            child->timer = 10;
        }

        /* the shot is done: Trunkle waits at the end */
        obj->state = trunkle_shoot_end;
        play_sound(SE_QUAKE, -1);
    }
}

/* The dust behind the fist, every 10 frames */
static void fist_dust(Actor *obj)
{
    if (obj->work[ROW_SHOT_CROSSES] == 0)
    {
        effect_spawn_at(EFFECT_TRUNKLE_FIST_FLIES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL - 12, obj);
    }
    else
    {
        effect_spawn_at(EFFECT_TRUNKLE_FIST_ROLLS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    }

    obj->timer = 10;
}

/* The first fist flies toward the hero. When it arrives, a fist that crosses the rows moves to Luigi's
 * row; the others pass by. */
static void trunkle_shot_1_approach(Actor *obj)
{
    if (obj->work[ROW_SHOT_CROSSES] == 0)
    {
        /* a fist that does not cross spins as it flies */
        obj->sprite->rotation += 0x600;
    }

    /* the dust behind the fist, every 10 frames */
    if (--obj->timer <= 0)
    {
        fist_dust(obj);
    }

    /* once the fist has arrived at its goal */
    if (obj->motionLeft == 0)
    {
        if (obj->work[ROW_SHOT_CROSSES] == 0)
        {
            obj->state = trunkle_shot_1_pass;
        }
        else
        {
            ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

            obj->targetX = obj->target->part->homeX + 32 * ONE_PIXEL;
            obj->targetY = luigiPart->body.part->homeY;
            obj->targetZ = obj->pos.z;
            obj->arrived = 1;
            obj->motionSpeed = obj->work[ROW_SHOT_SPEED];
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = trunkle_shot_1_cross;
        }
    }
}

static void trunkle_shot_1_pass(Actor *obj)
{
    if (obj->work[ROW_SHOT_CROSSES] == 0)
    {
        obj->sprite->rotation += 0x400;
    }

    if (--obj->timer <= 0)
    {
        fist_dust(obj);
    }

    obj->pos.x -= obj->work[ROW_SHOT_SPEED];

    if (obj->pos.x / ONE_PIXEL <= -32)
    {
        sound_stop_song(SE_QUAKE);
        actor_release(obj);
    }
}

/* The second fist flies toward the hero like the first one. A fist that crosses the rows goes to Mario's
 * row at the end. */
static void trunkle_shot_2_approach(Actor *obj)
{
    if (obj->work[ROW_SHOT_CROSSES] == 0)
    {
        obj->sprite->rotation += 0x600;
    }

    if (--obj->timer <= 0)
    {
        fist_dust(obj);
    }

    /* once the fist has arrived at its goal */
    if (obj->motionLeft == 0)
    {
        if (obj->work[ROW_SHOT_CROSSES] == 0)
        {
            obj->state = trunkle_shot_2_pass;
        }
        else
        {
            ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

            obj->targetX = obj->target->part->homeX + 32 * ONE_PIXEL;
            obj->targetY = marioPart->body.part->homeY;
            obj->targetZ = obj->pos.z;
            obj->arrived = 1;
            obj->motionSpeed = obj->work[ROW_SHOT_SPEED];
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = trunkle_shot_2_cross;
        }
    }
}

static void trunkle_shot_2_pass(Actor *obj)
{
    if (obj->work[ROW_SHOT_CROSSES] == 0)
    {
        obj->sprite->rotation += 0x400;
    }

    if (--obj->timer <= 0)
    {
        fist_dust(obj);
    }

    obj->pos.x -= obj->work[ROW_SHOT_SPEED];

    if (obj->pos.x / ONE_PIXEL <= -32)
    {
        actor_release(obj);
        sound_stop_song(SE_QUAKE);
    }
}

/* 30 % mushrooms, 10 % poison mushrooms, 60 % Sharpeas. They come from the left edge, on a line
 * through the place of one of the bros to Trunkle's mouth. (A third place, between them, is never chosen.) */
static void trunkle_inhale_add_item(Actor *obj)
{
    u8 roll = mt19937_next() % 100;
    s32 kind = INHALED_MUSHROOM;
    Actor *child;
    s32 rowX, rowY;

    /* the roll picks the kind of item */
    if (roll < 10)
        kind = INHALED_POISON_MUSHROOM;
    else if (roll < 70)
        kind = INHALED_SHARPEA;

    /* the mouth, where the items go in */
    s32 mouthX = obj->part->homeX - 48 * ONE_PIXEL;
    s32 mouthY = obj->part->homeY + ONE_PIXEL;
    u8 row = mt19937_next() & 3;
    s32 startX = -64 * ONE_PIXEL;

    /* one of the two lines, chosen at random */
    switch (row)
    {
    case 0:
    case 1:
        rowX = 54 * ONE_PIXEL;
        rowY = 92 * ONE_PIXEL;
        break;

    case 2:
    case 3:
        rowX = 40 * ONE_PIXEL;
        rowY = 124 * ONE_PIXEL;
        break;

    default:
        rowX = 48 * ONE_PIXEL;
        rowY = 108 * ONE_PIXEL;
        break;
    }

    /* the item starts at the left edge, on the line to the mouth */
    s32 lineX = mouthX - rowX;
    s32 lineY = mouthY - rowY;
    s32 startY = mouthY + ((mouthX - startX) * lineY) / lineX;

    /* the sprite of the item that was picked */
    switch (kind)
    {
    case INHALED_MUSHROOM:
        child = actor_spawn(obj->part, SPRITE_ITEM, startX / ONE_PIXEL, startY / ONE_PIXEL, 0, 0, 1);
        break;

    case INHALED_POISON_MUSHROOM:
        child =
            actor_spawn(obj->part, SPRITE_POISON_MUSHROOM, startX / ONE_PIXEL, startY / ONE_PIXEL, 0, 0, 1);
        break;

    default:
        child =
            actor_spawn(obj->part, SPRITE_INHALED_SHARPEA, startX / ONE_PIXEL, startY / ONE_PIXEL, 0, 0, 1);
        break;
    }

    /* the item is linked into Trunkle's list of items */
    child->shadow = 1;
    child->child = obj->child;
    obj->child = child;

    child->hitOnce = obj->hitOnce;
    child->skipHurt = obj->skipHurt;
    child->onEnd = actor_end_attack;
    child->attack = obj->attack;
    child->target = obj->target;
    contact_list_add_enemy(child);

    /* touching it: a mushroom heals, the poison one poisons, the Sharpea hits */
    child->handlers[CONTACT_BODY] = inhaled_item_touch;
    child->state = inhaled_item_hop;
    child->targetX = lineX;
    child->targetY = lineY;
    child->dx = mouthX / ONE_PIXEL;
    child->dy = mouthY / ONE_PIXEL;
    child->targetZ = 2 * ONE_PIXEL;

    /* the kind stays with the item; it decides what touching it does */
    child->work[SPIN_KIND] = kind;
    child->sprite->rotation = child->work[SPIN_ROTATION] = 0;
    child->sprite->scaleX = child->sprite->scaleY = child->work[SPIN_SCALE] = Q8(1.0);
}

/* The item flies from the left edge in on a curve. A Sharpea spins as it goes. Past the mouth it flies to
 * Trunkle's place and vanishes. */
static void inhaled_item_hop(Actor *obj)
{
    if (obj->work[SPIN_KIND] == INHALED_SHARPEA)
    {
        obj->work[SPIN_ROTATION] -= 0x600;
        obj->sprite->rotation = obj->work[SPIN_ROTATION];
    }

    /* the item moves right, along the line to the mouth */
    obj->pos.x += 2 * ONE_PIXEL;
    obj->pos.y = obj->dy * ONE_PIXEL + ((obj->dx * ONE_PIXEL - obj->pos.x) * obj->targetY) / obj->targetX;
    obj->pos.z += obj->targetZ;
    obj->targetZ -= 0x80;

    /* the item bounces on the floor: at 8 pixels for a Sharpea, at 0 for the mushrooms */
    if (obj->work[SPIN_KIND] == INHALED_SHARPEA)
    {
        if (obj->pos.z < 8 * ONE_PIXEL)
        {
            obj->targetZ = 2 * ONE_PIXEL;
            obj->pos.z = 8 * ONE_PIXEL;
        }
    }
    else if (obj->pos.z < 0)
    {
        obj->targetZ = 2 * ONE_PIXEL;
        obj->pos.z = 0;
    }

    /* past the mouth: the item flies to Trunkle's place */
    if (obj->pos.x > obj->dx * ONE_PIXEL)
    {
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY + ONE_PIXEL;
        obj->targetZ = obj->part->homeZ + 32 * ONE_PIXEL;
        obj->arrived = 1;
        obj->motionSpeed = Q8(2.0);
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = inhaled_item_vanish;
    }
}

/* Something new comes flying every second as long as no hero is on the move. */
static void trunkle_inhale_pull(Actor *obj)
{
    ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (marioPart->body.motionLeft == 0 && luigiPart->body.motionLeft == 0 && --obj->targetZ <= 0)
    {
        trunkle_inhale_add_item(obj);
        obj->targetZ = 60;
    }

    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_TRUNKLE_INHALES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 16;
    }

    if (obj->sprite->animDone && --obj->targetX <= 0)
    {
        sound_stop_song(SE_FIRE_CHARGE);
        obj->state = trunkle_inhale_swallow;
    }
}

static void trunkle_inhale_heal(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        s32 newHp = points_restored(obj->part->hp, obj->part->maxHp, 10);

        heal_popup_spawn(newHp - obj->part->hp, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                         part_height(obj->part), 1);
        obj->part->hp = newHp;
        sprite_set_action(obj, TRUNKLE_STANDS, SAME_SPRITE, 0);
        obj->state = trunkle_inhale_scroll_out;
        obj->frameCount = 32; /* pixels the picture still moves */
    }
}

/* A hero who touches an inhaled item gets its effect: a mushroom heals, a poison mushroom poisons, and
 * anything else hurts. */
static s32 inhaled_item_touch(Actor *obj, Actor *owner, s32 face)
{
    s32 newHp;
    s32 popupZ;

    switch (obj->work[SPIN_KIND])
    {
    case INHALED_MUSHROOM:
        /* the mushroom gives back HP, and the number pops up */
        newHp = points_restored(owner->part->hp, owner->part->maxHp, 5);
        popupZ = part_height(owner->part);
        heal_popup_spawn(newHp - owner->part->hp, owner->baseX / ONE_PIXEL, owner->baseY / ONE_PIXEL, popupZ,
                         1);

        owner->part->hp = newHp;
        effect_spawn_at(EFFECT_ITEM_HEALS, owner->baseX / ONE_PIXEL, owner->baseY / ONE_PIXEL,
                        owner->baseZ / ONE_PIXEL, owner);
        actor_release(obj);
        return 1;

    case INHALED_POISON_MUSHROOM:
        /* the poison mushroom tries to poison the hero */
        status_try_poison_short(owner->part, 200);
        effect_spawn_at(EFFECT_ITEM_POISONS, owner->baseX / ONE_PIXEL, owner->baseY / ONE_PIXEL,
                        owner->baseZ / ONE_PIXEL, owner);
        actor_release(obj);
        return 1;

    default:
        /* the Sharpea hurts the hero and then stops touching */
        enemy_attack_hit(obj, owner, FACE_UNKNOWN);
        contact_list_remove(obj);
        return 0;
    }
}

static void trunkle_punch_set_off(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_CREEPS, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX + 28 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(1.5);
        obj->motionStart = 0;
        start_motion(obj);

        obj->timer = 8;
        play_sound(SE_GROUND_WAVE, -1);
        obj->state = trunkle_punch_run;
    }
}

static void trunkle_punch_run(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_CREEPS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 8;
    }

    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_GROUND_WAVE);
        play_sound(SE_HEAVY_BLOW, -1);
        sprite_set_action(obj, LITTLE_TRUNKLE_COMES_UP, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_COMES_UP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = trunkle_punch_raise;
    }
}

static void trunkle_punch_hit(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_PUNCHES, SAME_SPRITE, 0);
        play_sound(SE_SWING, -1);
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_PUNCHES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_LITTLE_TRUNKLE_FIST);

        obj->handlers[CONTACT_BODY] = trunkle_punch_touch;
        obj->handlers[CONTACT_HAMMER] = trunkle_punch_hit_by_hammer;
        obj->state = trunkle_punch_turn;
    }
}

static void trunkle_punch_leave(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_CREEPS_HOME, SAME_SPRITE, 0);
        obj->timer = 8;
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = Q8(3.0);
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = trunkle_punch_run_home;
    }
}

static void trunkle_punch_run_home(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_CREEPS_HOME, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 8;
    }

    if (obj->motionLeft == 0)
    {
        play_sound(SE_HEAVY_BLOW, -1);
        sprite_set_action(obj, LITTLE_TRUNKLE_COMES_OUT, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_COMES_OUT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = trunkle_punch_end;
    }
}

/* The heroes in turn, as long as they are up. */
static void trunkle_punch_next(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        /* no blows are left: on to the turn */
        if (--obj->work[BLOWS_LEFT] <= 0)
        {
            obj->state = trunkle_punch_turn;
        }
        else
        {
            s32 down;
            Actor *target;

            do
            {
                /* the heroes alternate, and a hero who is down is skipped */
                obj->work[BLOWS_HERO] = (obj->work[BLOWS_HERO] + 1) & 1;

                target = &gWorld->slots[SLOT_MARIO + obj->work[BLOWS_HERO]]->body;
                if (target->part->hp != 0)
                    down = false;
                else
                    down = true;
            } while (down);

            /* a little Trunkle creeps over to the hero, 28 pixels to his side */
            sprite_set_action(obj, LITTLE_TRUNKLE_CREEPS, SAME_SPRITE, 0);
            obj->targetX = target->part->homeX + 28 * ONE_PIXEL;
            obj->targetY = target->part->homeY;
            obj->targetZ = target->part->homeZ;

            obj->arrived = 1;
            obj->motionSpeed = Q8(1.5);
            obj->motionStart = 0;
            start_motion(obj);
            obj->timer = 8;
            obj->state = trunkle_punch_run;
        }
    }
}

static void trunkle_roll_start(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->pos.z += 12 * ONE_PIXEL;
        sprite_set_action(obj, LITTLE_TRUNKLE_ROLLS, SAME_SPRITE, 0);
        play_sound(SE_QUAKE, -1);

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ + 12 * ONE_PIXEL;
        obj->arrived = 1;
        obj->motionSpeed = Q8(3.5);
        obj->motionStart = 0;
        start_motion(obj);

        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = trunkle_roll_touch;
        obj->handlers[CONTACT_JUMP] = trunkle_roll_hit_by_jump;
        obj->work[TUMBLE_ROTATION] = 0;
        obj->timer = 10;
        obj->state = trunkle_roll_run;
    }
}

static void trunkle_roll_run(Actor *obj)
{
    obj->work[TUMBLE_ROTATION] += 0x1000;
    obj->sprite->rotation = obj->work[TUMBLE_ROTATION];

    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_ROLLS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL - 12, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_QUAKE);
        obj->timer = 16;
        obj->state = trunkle_roll_turn;
    }
}

static void trunkle_roll_turn(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ + 12 * ONE_PIXEL;
        obj->arrived = 1;
        obj->motionSpeed = Q8(2.5);
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 10;
        obj->state = trunkle_roll_back;
    }
}

static void trunkle_roll_back(Actor *obj)
{
    obj->work[TUMBLE_ROTATION] -= 0x1000;
    obj->sprite->rotation = obj->work[TUMBLE_ROTATION];

    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_ROLLS_BACK, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL - 12, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        obj->pos.z = 0;
        obj->sprite->rotation = 0;
        sprite_set_action(obj, LITTLE_TRUNKLE_UNCURLS, SAME_SPRITE, 0);
        obj->state = trunkle_roll_end;
    }
}

static void trunkle_roll_get_up(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_WALKS_HOME, SAME_SPRITE, 0);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = Q8(3.0);
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = trunkle_roll_walk_home;
    }
}

bool trunkle_shoot_mario(Actor *obj)
{
    obj->dx = TRUNKLE_AT_MARIO;
    obj->state = trunkle_shoot;
    return true;
}

bool trunkle_shoot_luigi(Actor *obj)
{
    obj->dx = TRUNKLE_AT_LUIGI;
    obj->state = trunkle_shoot;
    return true;
}

/* The arguments: speed of the shots (0: 256) and how often he whirls his fists before. */
bool trunkle_shoot_both(Actor *obj)
{
    obj->dx = TRUNKLE_AT_BOTH;
    obj->state = trunkle_shoot;
    return true;
}

static void trunkle_shoot(Actor *obj)
{
    if (obj->work[SHOOT_SPEED] == 0)
        obj->work[SHOOT_SPEED] = Q8(1.0);

    switch (obj->dx)
    {
    case TRUNKLE_AT_MARIO:
        sprite_set_action(obj, TRUNKLE_DRAWS_BACK_FOR_MARIO, SAME_SPRITE, 0);
        break;
    case TRUNKLE_AT_LUIGI:
        sprite_set_action(obj, TRUNKLE_DRAWS_BACK_FOR_LUIGI, SAME_SPRITE, 0);
        break;
    default:
        sprite_set_action(obj, TRUNKLE_DRAWS_BACK_FOR_BOTH, SAME_SPRITE, 0);
        break;
    }

    obj->state = trunkle_shoot_aim;
}

static void trunkle_shoot_aim(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        play_sound(SE_ENEMY_CHARGE, -1);

        switch (obj->dx)
        {
        case TRUNKLE_AT_MARIO:
            sprite_set_action(obj, TRUNKLE_WHIRLS_FOR_MARIO, SAME_SPRITE, 0);
            break;
        case TRUNKLE_AT_LUIGI:
            sprite_set_action(obj, TRUNKLE_WHIRLS_FOR_LUIGI, SAME_SPRITE, 0);
            break;
        default:
            sprite_set_action(obj, TRUNKLE_WHIRLS_FOR_BOTH, SAME_SPRITE, 0);
            break;
        }

        obj->targetX = obj->work[SHOOT_LOOPS];
        obj->timer = 8;
        obj->state = trunkle_shoot_charge;
    }
}

bool trunkle_inhale(Actor *obj)
{
    obj->state = trunkle_inhale_start;
    return true;
}

static void trunkle_inhale_start(Actor *obj)
{
    sprite_set_action(obj, TRUNKLE_OPENS_MOUTH, SAME_SPRITE, 0);
    obj->state = trunkle_inhale_open;
}

static void trunkle_inhale_open(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        play_sound(SE_FIRE_CHARGE, -1);
        sprite_set_action(obj, TRUNKLE_INHALES, SAME_SPRITE, 0);
        obj->timer = 16;
        obj->targetX = 50;
        obj->targetZ = 0;
        obj->state = trunkle_inhale_scroll_in;
        obj->frameCount = 32; /* pixels the picture still moves */
    }
}

static void trunkle_inhale_scroll_in(Actor *obj)
{
    gWorld->battleMap->move_camera(-1, 0);
    if (--obj->frameCount <= 0)
        obj->state = trunkle_inhale_pull;
}

/* The argument is the number of blows (0: 3). */
bool trunkle_punch(Actor *obj)
{
    if (obj->work[BLOWS_LEFT] == 0)
        obj->work[BLOWS_LEFT] = 3;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[BLOWS_HERO] = PARTY_MARIO;
    else
        obj->work[BLOWS_HERO] = PARTY_LUIGI;

    obj->state = trunkle_punch_start;
    return true;
}

static void trunkle_punch_start(Actor *obj)
{
    sprite_set_action(obj, LITTLE_TRUNKLE_DIGS_IN, SAME_SPRITE, 0);
    play_sound(SE_HEAVY_BLOW, -1);
    effect_spawn_at(EFFECT_LITTLE_TRUNKLE_DIGS_IN, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = trunkle_punch_set_off;
}

bool trunkle_roll(Actor *obj)
{
    obj->state = trunkle_roll_crouch;
    return true;
}

static void trunkle_roll_crouch(Actor *obj)
{
    sprite_set_action(obj, LITTLE_TRUNKLE_CURLS_UP, SAME_SPRITE, 0);
    obj->state = trunkle_roll_start;
    play_sound(SE_SWING, -1);
}

static void trunkle_shoot_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, TRUNKLE_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 trunkle_shot_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    effect_spawn_at(EFFECT_TRUNKLE_FIST_BREAKS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);
    sound_stop_song(SE_QUAKE);
    return CONTACT_PARRIED;
}

static void trunkle_shot_1_cross(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_TRUNKLE_FIST_ROLLS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
        obj->state = trunkle_shot_1_pass;
}

static void trunkle_shot_2_cross(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_TRUNKLE_FIST_ROLLS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
        obj->state = trunkle_shot_2_pass;
}

static void inhaled_item_vanish(Actor *obj)
{
    if (obj->work[SPIN_KIND] == INHALED_SHARPEA)
    {
        obj->work[SPIN_ROTATION] -= 0x600;
        obj->sprite->rotation = obj->work[SPIN_ROTATION];
    }

    if (obj->work[SPIN_SCALE] > 0)
    {
        obj->work[SPIN_SCALE] -= 8;
        Sprite *pose = obj->sprite;
        pose->scaleX = pose->scaleY = obj->work[SPIN_SCALE];
    }

    if (obj->motionLeft == 0)
        actor_release(obj);
}

static void trunkle_inhale_swallow(Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, TRUNKLE_CHEWS, SAME_SPRITE, 0);
        obj->state = trunkle_inhale_heal;
        effect_spawn_at(EFFECT_TRUNKLE_CHEWS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        play_sound(SE_CRUNCH, -1);
    }
}

static void trunkle_inhale_scroll_out(Actor *obj)
{
    gWorld->battleMap->move_camera(1, 0);

    if (--obj->frameCount <= 0)
    {
        gWorld->battleMap->set_camera(0, 0);
        obj->state = NULL;
    }
}

static void trunkle_punch_raise(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_WAITS, SAME_SPRITE, 0);
        obj->timer = 4;
        obj->hitOnce = 0;
        obj->skipHurt = 0;
        obj->onEnd = actor_end_attack;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = trunkle_punch_hit_by_hammer;
        obj->state = trunkle_punch_hit;
    }
}

static void trunkle_punch_turn(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_DIGS_IN_AGAIN, SAME_SPRITE, 0);
        play_sound(SE_HEAVY_BLOW, -1);
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_DIGS_IN_AGAIN, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = trunkle_punch_leave;
    }
}

static void trunkle_punch_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 trunkle_punch_touch(Actor *obj, Actor *partner, s32 face)
{
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    obj->state = trunkle_punch_turn;
    return 0;
}

static s32 trunkle_punch_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 slot = enemy_hit_by_hammer(obj, partner, face);

    if (slot != 0)
        return slot;

    contact_list_remove(obj);
    sprite_set_action(obj, LITTLE_TRUNKLE_IS_HURT, SAME_SPRITE, 0);
    obj->timer = 30;
    obj->state = trunkle_punch_next;
    return CONTACT_PARRIED;
}

static void trunkle_roll_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 trunkle_roll_touch(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_QUAKE);
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    obj->timer = 0;
    obj->state = trunkle_roll_turn;
    return 0;
}

static s32 trunkle_roll_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    s32 slot = enemy_hit_by_jump(obj, partner, face);

    if (slot != 0)
        return slot;

    sound_stop_song(SE_QUAKE);
    obj->pos.z = slot;
    obj->sprite->rotation = slot;
    sprite_set_action(obj, LITTLE_TRUNKLE_IS_HURT, SAME_SPRITE, 0);
    obj->timer = 30;
    obj->state = trunkle_roll_get_up;
    return CONTACT_PARRIED;
}

static void trunkle_roll_walk_home(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}
