/* Attack of the Boomerang Bro. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/boomerang_bro.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "math/spline_path.h"
#include "struct/actor.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sound_ids.h"
#include "struct/spline_path.h"
#include "struct/sprite.h"
#include "system/heap.h"
#include "system/sound.h"

/* work[AIM_VARIANT], and the action of the boomerang */
enum BoomerangThrow
{
    THROW_STRAIGHT = 0,
    THROW_WIDE = 1
};

enum BoomerangBroAction
{
    BOOMERANG_BRO_STANDS = 0,
    BOOMERANG_BRO_NODS = 2,
    BOOMERANG_BRO_AIMS_AT_MARIO = 3, /* no different from the next one */
    BOOMERANG_BRO_AIMS_AT_LUIGI = 4,
    BOOMERANG_BRO_SWINGS_STRAIGHT = 5, /* over his head */

    BOOMERANG_BRO_THROWS_STRAIGHT = 6,
    BOOMERANG_BRO_CATCHES_STRAIGHT = 7,
    BOOMERANG_BRO_CATCHES_STRAIGHT_2 = 8, /* not used: the boomerang always sets body.timer to 1 */
    BOOMERANG_BRO_SWINGS_WIDE = 9,        /* turned away, sideways */

    BOOMERANG_BRO_THROWS_WIDE = 10,
    BOOMERANG_BRO_CATCHES_WIDE = 11,
    BOOMERANG_BRO_CATCHES_WIDE_2 = 12
};

#define SPRITE_BOOMERANG 0x40F6

/* A glint on his glasses, at another place for each hero */
enum BoomerangBroEffect
{
    EFFECT_BOOMERANG_BRO_AIMS_AT_MARIO = 0x1284,
    EFFECT_BOOMERANG_BRO_AIMS_AT_LUIGI = 0x128D
};

static s32 gBoomerangPathX;
static s32 gBoomerangPathZ;
static s16 gBoomerangPathPoints[5][2];

s16 gBoomerangPathOffsets[][2] = {
#include "data/battle/enemies/boomerang_bro/gBoomerangPathOffsets.inc"
};

static void boomerang_bro_throw_start(Actor *obj);
static void boomerang_bro_throw_swing(Actor *obj);
static void boomerang_bro_throw_wait(Actor *obj);
static void boomerang_bro_throw_catch(Actor *obj);
static void boomerang_loop_fly(Actor *obj);
static void boomerang_loop_turn(Actor *obj);
static void boomerang_loop_return(Actor *obj);
static void boomerang_fly_straight(Actor *obj);
static void boomerang_fly_out(Actor *obj);
static void boomerang_turn(Actor *obj);
static void boomerang_fly_back(Actor *obj);

static void boomerang_bro_throw_show_hero(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[AIM_HERO] == PARTY_MARIO)
        {
            sprite_set_action(obj, BOOMERANG_BRO_AIMS_AT_MARIO, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_BOOMERANG_BRO_AIMS_AT_MARIO, obj->baseX / ONE_PIXEL,
                            obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj);
        }
        else
        {
            sprite_set_action(obj, BOOMERANG_BRO_AIMS_AT_LUIGI, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_BOOMERANG_BRO_AIMS_AT_LUIGI, obj->baseX / ONE_PIXEL,
                            obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj);
        }

        if (obj->work[AIM_VARIANT] == THROW_STRAIGHT)
            play_sound(SE_NOTICE, -1);
        else
            play_sound(SE_NOTICE, -1);

        obj->state = boomerang_bro_throw_swing;
    }
}

/* u.dx and dy: the way of the boomerang in pixels. */
static void boomerang_bro_throw_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        /* a straight or a wide throw, by the aim */
        if (obj->work[AIM_VARIANT] == THROW_STRAIGHT)
            sprite_set_action(obj, BOOMERANG_BRO_THROWS_STRAIGHT, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, BOOMERANG_BRO_THROWS_WIDE, SAME_SPRITE, 0);

        /* the throw pose holds until the boomerang is thrown */
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->timer = 0;
        Actor *shot =
            actor_spawn(obj->part, SPRITE_BOOMERANG, obj->baseX / ONE_PIXEL - 16, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL + 32, obj->sprite->flipX, 1);
        obj->child = shot;

        /* the boomerang gets the bro's attack, target and hit settings */
        shot->shadow = 1;
        shot->hitOnce = obj->hitOnce;
        shot->skipHurt = obj->skipHurt;
        shot->onEnd = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;
        contact_list_add_enemy(shot);
        shot->drawGroup = obj->drawGroup;

        /* a straight throw: the boomerang flies on a straight way */
        if (obj->work[AIM_VARIANT] == THROW_STRAIGHT)
        {
            shot->dx = (shot->baseX - obj->target->part->homeX) / ONE_PIXEL;
            shot->dy = (shot->baseY - obj->target->part->homeY) / ONE_PIXEL;
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;

            shot->work[VELOCITY_X] = Q8(5.0);
            shot->timer = 0;
            shot->work[VELOCITY_Y] = Q8(5.0);
            shot->state = boomerang_fly_straight;
            play_sound(SE_ENEMY_THROW, -1);
        }
        else
        {
            sprite_set_action(shot, THROW_WIDE, SAME_SPRITE, 0);
            shot->dx = (shot->baseX - 64 * ONE_PIXEL) / ONE_PIXEL;
            shot->dy = (shot->baseY - obj->target->part->homeY) / ONE_PIXEL;
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->work[VELOCITY_X] = Q8(4.5);
            shot->state = boomerang_fly_out;
            play_sound(SE_ENEMY_THROW, -1);
        }

        /* the bro waits until the boomerang comes back */
        obj->state = boomerang_bro_throw_wait;
    }
}

bool boomerang_bro_throw_wide(Actor *obj)
{
    obj->work[AIM_VARIANT] = THROW_WIDE;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = boomerang_bro_throw_start;
    return true;
}

bool boomerang_bro_throw_straight(Actor *obj)
{
    obj->work[AIM_VARIANT] = THROW_STRAIGHT;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = boomerang_bro_throw_start;
    return true;
}

static void boomerang_bro_throw_start(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, BOOMERANG_BRO_NODS, SAME_SPRITE, 0);
        obj->state = boomerang_bro_throw_show_hero;
    }
}

static void boomerang_bro_throw_swing(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[AIM_VARIANT] == THROW_STRAIGHT)
            sprite_set_action(obj, BOOMERANG_BRO_SWINGS_STRAIGHT, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, BOOMERANG_BRO_SWINGS_WIDE, SAME_SPRITE, 0);

        obj->state = boomerang_bro_throw_release;
    }
}

/* Boomerang Bro waits for the boomerang and catches it with the pose that fits. */
static void boomerang_bro_throw_wait(Actor *obj)
{
    s16 caught = obj->timer;

    /* the boomerang has come back: the catch starts */
    if (caught != 0)
    {
        /* the first catch stops the throw sound and shows the catch pose */
        if (caught == 1)
        {
            if (obj->work[AIM_VARIANT] == THROW_STRAIGHT)
            {
                sound_stop_song(SE_ENEMY_THROW);
                sprite_set_action(obj, BOOMERANG_BRO_CATCHES_STRAIGHT, SAME_SPRITE, 0);
            }
            else
            {
                sound_stop_song(SE_ENEMY_THROW);
                sprite_set_action(obj, BOOMERANG_BRO_CATCHES_WIDE, SAME_SPRITE, 0);
            }
        }
        else if (obj->work[AIM_VARIANT] == THROW_STRAIGHT)
        {
            sprite_set_action(obj, BOOMERANG_BRO_CATCHES_STRAIGHT_2, SAME_SPRITE, 0);
        }
        else
        {
            sprite_set_action(obj, BOOMERANG_BRO_CATCHES_WIDE_2, SAME_SPRITE, 0);
        }

        /* the catch state takes over */
        obj->state = boomerang_bro_throw_catch;
    }
}

static void boomerang_bro_throw_catch(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOOMERANG_BRO_STANDS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* No attack uses these states: a curve in x and height around the hero, then straight back. */
void boomerang_loop_start(Actor *obj)
{
    gActorSplinePath = new (HEAP_IWRAM, "BTSL", false) SplinePath();
    gBoomerangPathPoints[0][0] = obj->baseX / ONE_PIXEL;
    gBoomerangPathPoints[0][1] = obj->baseZ / ONE_PIXEL;

    for (s32 i = 1; i <= 4; i++)
    {
        gBoomerangPathPoints[i][0] = obj->target->part->homeX / ONE_PIXEL + gBoomerangPathOffsets[i - 1][0];
        gBoomerangPathPoints[i][1] = obj->target->part->homeZ / ONE_PIXEL + gBoomerangPathOffsets[i - 1][1];
    }

    gActorSplinePath->start(gBoomerangPathPoints, 5, 0x300);
    obj->state = boomerang_loop_fly;
}

static void boomerang_loop_fly(Actor *obj)
{
    obj->sprite->rotation += 0x1000;

    if (gActorSplinePath->step(&gBoomerangPathX, &gBoomerangPathZ) == true)
    {
        s32 pos[3];

        obj->pos.x = gBoomerangPathX;
        obj->pos.z = gBoomerangPathZ;
        pos[0] = obj->pos.x / ONE_PIXEL;
        pos[1] = obj->pos.y / ONE_PIXEL;
        pos[2] = obj->pos.z / ONE_PIXEL + 32;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
    }
    else
    {
        delete gActorSplinePath;
        obj->timer = 0;
        obj->state = boomerang_loop_turn;
    }
}

static void boomerang_loop_turn(Actor *obj)
{
    obj->sprite->rotation += 0x1000;

    if (--obj->timer <= 0)
    {
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(9.0);
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = boomerang_loop_return;
    }
}

static void boomerang_loop_return(Actor *obj)
{
    obj->sprite->rotation += 0x1000;

    if (obj->motionLeft == 0)
    {
        obj->part->body.timer = 1;
        actor_release(obj);
    }
}

/* Slows down in front of the hero until it flies back; body.timer tells the Bro that it is there. */
static void boomerang_fly_straight(Actor *obj)
{
    obj->sprite->rotation += 0x1000;

    if (obj->pos.z < 8 * ONE_PIXEL && obj->timer != 0)
    {
        obj->timer--;
    }
    else
    {
        obj->pos.x -= obj->work[VELOCITY_X];
        obj->pos.y = (obj->dy * ((obj->pos.x - obj->targetX) << 8)) / (obj->dx * 256) + obj->targetY;

        if (obj->pos.z > 8 * ONE_PIXEL)
        {
            obj->pos.z += obj->work[VELOCITY_Y];
            obj->work[VELOCITY_Y] -= 44;
        }

        if (obj->pos.x - obj->target->part->homeX < 94 * ONE_PIXEL)
            obj->work[VELOCITY_X] -= 25;
        if (obj->work[VELOCITY_X] < Q8(-2.5))
            obj->work[VELOCITY_X] = Q8(-2.5);

        if (obj->pos.x > obj->targetX)
        {
            obj->part->body.timer = 1;
            actor_release(obj);
        }
    }
}

static void boomerang_fly_out(Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    s32 x = obj->pos.x - obj->work[VELOCITY_X];
    obj->pos.x = x;
    obj->pos.y = (obj->dy * ((x - obj->targetX) << 8)) / (obj->dx * 256) + obj->targetY;

    x -= obj->target->part->homeX;
    if (x < 94 * ONE_PIXEL)
        obj->work[VELOCITY_X] -= 17;
    if (obj->pos.z > 8 * ONE_PIXEL)
        obj->pos.z -= Q8(0.9);

    if (obj->pos.x < 64 * ONE_PIXEL)
    {
        if (obj->pos.y > 104 * ONE_PIXEL)
            obj->work[VELOCITY_Y] = -96;
        else
            obj->work[VELOCITY_Y] = 96;

        obj->state = boomerang_turn;
    }
}

/* On the left it changes to the row of the other hero. */
static void boomerang_turn(Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    obj->pos.x -= obj->work[VELOCITY_X];
    obj->work[VELOCITY_X] -= 17;
    obj->pos.y += obj->work[VELOCITY_Y];

    if (obj->pos.x > 64 * ONE_PIXEL)
    {
        obj->dx = (obj->targetX - obj->baseX) / ONE_PIXEL;
        obj->dy = (obj->targetY - obj->baseY) / ONE_PIXEL;
        obj->state = boomerang_fly_back;
    }
}

static void boomerang_fly_back(Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    obj->pos.x -= obj->work[VELOCITY_X];
    obj->pos.y = (obj->dy * ((obj->pos.x - obj->targetX) << 8)) / (obj->dx * 256) + obj->targetY;
    obj->work[VELOCITY_X] -= 17;

    if (obj->pos.z < 16 * ONE_PIXEL)
        obj->pos.z += Q8(0.9);

    if (obj->pos.x > obj->targetX)
    {
        obj->part->body.timer = 1;
        actor_release(obj);
    }
}
