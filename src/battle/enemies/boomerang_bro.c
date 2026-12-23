/* Attack of the Boomerang Bro. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/boomerang_bro.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "math/spline_path.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/spline_path.h"
#include "struct/sprite.h"
#include "system/heap.h"
#include "system/sound.h"

/* work.aim.variant, and the action of the boomerang */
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
    BOOMERANG_BRO_SWINGS_WIDE = 9, /* turned away, sideways */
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

void boomerang_bro_throw_show_hero(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.aim.hero == PARTY_MARIO)
        {
            sprite_set_action(obj, BOOMERANG_BRO_AIMS_AT_MARIO, 0, 0);
            effect_spawn_at(EFFECT_BOOMERANG_BRO_AIMS_AT_MARIO, BASE_PX(obj), obj);
        }
        else
        {
            sprite_set_action(obj, BOOMERANG_BRO_AIMS_AT_LUIGI, 0, 0);
            effect_spawn_at(EFFECT_BOOMERANG_BRO_AIMS_AT_LUIGI, BASE_PX(obj), obj);
        }
        if (obj->work.aim.variant == THROW_STRAIGHT)
            play_sound(SE_NOTICE, -1);
        else
            play_sound(SE_NOTICE, -1);
        obj->state = boomerang_bro_throw_swing;
    }
}

/* u.dx and dy: the way of the boomerang in pixels. */
void boomerang_bro_throw_release(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        if (obj->work.aim.variant == THROW_STRAIGHT)
            sprite_set_action(obj, BOOMERANG_BRO_THROWS_STRAIGHT, 0, 0);
        else
            sprite_set_action(obj, BOOMERANG_BRO_THROWS_WIDE, 0, 0);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->timer = 0;
        shot =
            actor_spawn(obj->part, SPRITE_BOOMERANG, TO_PIXELS(obj->baseX) - 0x10, TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ) + 0x20, obj->sprite->oam.flipX, 1);
        obj->child = shot;
        obj_child_flags(obj, shot, 1);
        SEND_SHOT(shot, obj);
        shot->drawGroup = obj->drawGroup;
        if (obj->work.aim.variant == THROW_STRAIGHT)
        {
            shot->u.dx = TO_PIXELS(shot->baseX - obj->target->part->homeX);
            shot->dy = TO_PIXELS(shot->baseY - obj->target->part->homeY);
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->work.velocity.x = 0x500;
            shot->timer = 0;
            shot->work.velocity.y = 0x500;
            shot->state = boomerang_fly_straight;
            play_sound(SE_ENEMY_THROW, -1);
        }
        else
        {
            sprite_set_action(shot, THROW_WIDE, 0, 0);
            shot->u.dx = TO_PIXELS(shot->baseX - PIXELS(64));
            shot->dy = TO_PIXELS(shot->baseY - obj->target->part->homeY);
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->work.velocity.x = 0x480;
            shot->state = boomerang_fly_out;
            play_sound(SE_ENEMY_THROW, -1);
        }
        obj->state = boomerang_bro_throw_wait;
    }
}

extern s16 gBoomerangPathPoints[][2];
extern const s16 gBoomerangPathOffsets[][2];
extern const u8 gHeapTagBoomerangPath[];

/* No attack uses the boomerang_loop states: a curve in x and height around the hero, then straight back. */
void boomerang_loop_start(struct Actor *obj)
{
    s32 i;

    gActorSplinePath =
        NEW(spline_path_clear(heap_new(sizeof(struct SplinePath), 0, gHeapTagBoomerangPath, 0)));
    gBoomerangPathPoints[0][0] = TO_PIXELS(obj->baseX);
    gBoomerangPathPoints[0][1] = TO_PIXELS(obj->baseZ);
    for (i = 1; i <= 4; i++)
    {
        gBoomerangPathPoints[i][0] = TO_PIXELS(obj->target->part->homeX) + gBoomerangPathOffsets[i - 1][0];
        gBoomerangPathPoints[i][1] = TO_PIXELS(obj->target->part->homeZ) + gBoomerangPathOffsets[i - 1][1];
    }
    spline_path_start(gActorSplinePath, gBoomerangPathPoints, 5, 0x300);
    obj->state = boomerang_loop_fly;
}

extern s32 gBoomerangPathX;
extern s32 gBoomerangPathZ;

void boomerang_loop_fly(struct Actor *obj)
{
    s32 pos[3];

    obj->sprite->rotation += ANGLE_TO_SPIN(16);
    if (spline_path_step(gActorSplinePath, &gBoomerangPathX, &gBoomerangPathZ) == true)
    {
        obj->posX = gBoomerangPathX;
        obj->posZ = gBoomerangPathZ;
        pos[0] = TO_PIXELS(obj->posX);
        pos[1] = TO_PIXELS(obj->posY);
        pos[2] = TO_PIXELS(obj->posZ) + 0x20;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
    }
    else
    {
        heap_delete(gActorSplinePath);
        obj->timer = 0;
        obj->state = boomerang_loop_turn;
    }
}

void boomerang_loop_turn(struct Actor *obj)
{
    obj->sprite->rotation += ANGLE_TO_SPIN(16);
    if (--obj->timer <= 0)
    {
        MOVE_HOME(obj, 0x900);
        obj->state = boomerang_loop_return;
    }
}

/* Slows down in front of the hero until it flies back; body.timer tells the Bro that it is there. */
void boomerang_fly_straight(struct Actor *obj)
{
    obj->sprite->rotation += ANGLE_TO_SPIN(16);
    if (obj->posZ < PIXELS(8) && obj->timer != 0)
    {
        obj->timer--;
    }
    else
    {
        obj->posX -= obj->work.velocity.x;
        obj->posY = (obj->dy * ((obj->posX - obj->targetX) << 8)) / (obj->u.dx << 8) + obj->targetY;
        if (obj->posZ > PIXELS(8))
        {
            obj->posZ += obj->work.velocity.y;
            obj->work.velocity.y -= 0x2C;
        }
        if (obj->posX - obj->target->part->homeX < PIXELS(94))
            obj->work.velocity.x -= 0x19;
        if (obj->work.velocity.x < -0x280)
            obj->work.velocity.x = -0x280;
        if (obj->posX > obj->targetX)
        {
            obj->part->body.timer = 1;
            actor_release(obj);
        }
    }
}

void boomerang_fly_out(struct Actor *obj)
{
    s32 x;

    obj->sprite->rotation += ANGLE_TO_SPIN(16);
    x = obj->posX - obj->work.velocity.x;
    obj->posX = x;
    obj->posY = (obj->dy * ((x - obj->targetX) << 8)) / (obj->u.dx << 8) + obj->targetY;
    x -= obj->target->part->homeX;
    if (x < PIXELS(94))
        obj->work.velocity.x -= 0x11;
    if (obj->posZ > PIXELS(8))
        obj->posZ -= 0xE6;
    if (obj->posX < PIXELS(64))
    {
        if (obj->posY > PIXELS(104))
            obj->work.velocity.y = -0x60;
        else
            obj->work.velocity.y = 0x60;
        obj->state = boomerang_turn;
    }
}

/* On the left it changes to the row of the other hero. */
void boomerang_turn(struct Actor *obj)
{
    obj->sprite->rotation += ANGLE_TO_SPIN(16);
    obj->posX -= obj->work.velocity.x;
    obj->work.velocity.x -= 0x11;
    obj->posY += obj->work.velocity.y;
    if (obj->posX > PIXELS(64))
    {
        obj->u.dx = TO_PIXELS(obj->targetX - obj->baseX);
        obj->dy = TO_PIXELS(obj->targetY - obj->baseY);
        obj->state = boomerang_fly_back;
    }
}

void boomerang_fly_back(struct Actor *obj)
{
    obj->sprite->rotation += ANGLE_TO_SPIN(16);
    obj->posX -= obj->work.velocity.x;
    obj->posY = (obj->dy * ((obj->posX - obj->targetX) << 8)) / (obj->u.dx << 8) + obj->targetY;
    obj->work.velocity.x -= 0x11;
    if (obj->posZ < PIXELS(16))
        obj->posZ += 0xE6;
    if (obj->posX > obj->targetX)
    {
        obj->part->body.timer = 1;
        actor_release(obj);
    }
}

void boomerang_loop_return(struct Actor *obj)
{
    obj->sprite->rotation += ANGLE_TO_SPIN(16);
    if (obj->motionLeft == 0)
    {
        obj->part->body.timer = 1;
        actor_release(obj);
    }
}

void boomerang_bro_throw_wait(struct Actor *obj)
{
    s16 caught = obj->timer;

    if (caught != 0)
    {
        if (caught == 1)
        {
            if (obj->work.aim.variant == THROW_STRAIGHT)
            {
                sound_stop_song(SE_ENEMY_THROW);
                sprite_set_action(obj, BOOMERANG_BRO_CATCHES_STRAIGHT, 0, 0);
            }
            else
            {
                sound_stop_song(SE_ENEMY_THROW);
                sprite_set_action(obj, BOOMERANG_BRO_CATCHES_WIDE, 0, 0);
            }
        }
        else if (obj->work.aim.variant == THROW_STRAIGHT)
        {
            sprite_set_action(obj, BOOMERANG_BRO_CATCHES_STRAIGHT_2, 0, 0);
        }
        else
        {
            sprite_set_action(obj, BOOMERANG_BRO_CATCHES_WIDE_2, 0, 0);
        }
        obj->state = boomerang_bro_throw_catch;
    }
}

void boomerang_bro_throw_swing(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.aim.variant == THROW_STRAIGHT)
            sprite_set_action(obj, BOOMERANG_BRO_SWINGS_STRAIGHT, 0, 0);
        else
            sprite_set_action(obj, BOOMERANG_BRO_SWINGS_WIDE, 0, 0);
        obj->state = boomerang_bro_throw_release;
    }
}

u32 boomerang_bro_throw_straight(struct Actor *obj)
{
    obj->work.aim.variant = THROW_STRAIGHT;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = boomerang_bro_throw_start;
    return 1;
}

u32 boomerang_bro_throw_wide(struct Actor *obj)
{
    obj->work.aim.variant = THROW_WIDE;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = boomerang_bro_throw_start;
    return 1;
}

void boomerang_bro_throw_catch(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOOMERANG_BRO_STANDS, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void boomerang_bro_throw_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, BOOMERANG_BRO_NODS, 0, 0);
        obj->state = boomerang_bro_throw_show_hero;
    }
}
