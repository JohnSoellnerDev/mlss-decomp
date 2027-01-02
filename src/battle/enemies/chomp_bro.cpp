/* Attack of the Chomp Bro: he throws his Chomp. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/chomp_bro.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "struct/actor.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* For each hero he turns another way round. */
enum ChompBroAction
{
    CHOMP_BRO_ROARS = 2,
    CHOMP_BRO_WALKS = 3,
    CHOMP_BRO_WHIRLS_MARIO = 4,
    CHOMP_BRO_THROWS_MARIO = 5,
    CHOMP_BRO_LOOKS_AFTER_MARIO = 6,

    CHOMP_BRO_WHIRLS_LUIGI = 7,
    CHOMP_BRO_THROWS_LUIGI = 8,
    CHOMP_BRO_LOOKS_AFTER_LUIGI = 9,
    CHOMP_BRO_CATCHES = 10,

    CHOMP_BRO_MOURNS = 12,      /* is shocked, then lets his head hang */
    CHOMP_BRO_STANDS_EMPTY = 13 /* without the Chomp, although he also goes home so after he has caught it */
};

#define SPRITE_THROWN_CHOMP 0x4135
#define THROWN_CHOMP_IS_HIT 1

/* His enemyState once the Chomp is gone */
#define CHOMP_BRO_LOST_CHOMP 1

static void chomp_bro_throw_release(Actor *obj);
static void thrown_chomp_fly(Actor *obj);
static void chomp_bro_throw_start(Actor *obj);
static void chomp_bro_throw_approach(Actor *obj);
static void chomp_bro_throw_take_aim(Actor *obj);
static void chomp_bro_throw_released(Actor *obj);
static void chomp_bro_throw_wait(Actor *obj);
static void thrown_chomp_return(Actor *obj);
static s32 thrown_chomp_hit(Actor *obj, Actor *partner, s32 face);
static void thrown_chomp_deflected(Actor *obj);

/* He whirls the Chomp faster and faster. */
static void chomp_bro_throw_whirl(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (--obj->timer > 0)
        {
            obj->sprite->animSpeed += 1;
            if (obj->sprite->animSpeed > 32)
                obj->sprite->animSpeed = 32;
        }
        else
        {
            obj->sprite->animSpeed = 16;
            sound_stop_song(SE_ENEMY_THROW);

            if (obj->work[AIM_HERO] == PARTY_MARIO)
                sprite_set_action(obj, CHOMP_BRO_THROWS_MARIO, SAME_SPRITE, 0);
            else
                sprite_set_action(obj, CHOMP_BRO_THROWS_LUIGI, SAME_SPRITE, 0);

            play_sound(SE_QUAKE, -1);
            obj->state = chomp_bro_throw_release;
        }
    }
}

/* The Chomp Bro throws a chomp once its throwing animation is over; the chomp flies at the hero it aims
 * at. */
static void chomp_bro_throw_release(Actor *obj)
{
    /* the throwing animation is over */
    if (obj->sprite->animDone)
    {
        /* the bro looks at the hero it aims at */
        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, CHOMP_BRO_LOOKS_AFTER_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, CHOMP_BRO_LOOKS_AFTER_LUIGI, SAME_SPRITE, 0);

        /* the thrown chomp is a new actor that the bro keeps as its child */
        Actor *shot =
            actor_spawn(obj->part, SPRITE_THROWN_CHOMP, obj->baseX / ONE_PIXEL - 32,
                        obj->baseY / ONE_PIXEL + 5, obj->baseZ / ONE_PIXEL + 20, obj->sprite->flipX, 1);
        obj->child = shot;

        /* the chomp takes over the hurt settings of the bro */
        shot->shadow = 1;
        shot->hitOnce = obj->hitOnce;
        shot->skipHurt = obj->skipHurt;
        shot->onEnd = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;
        contact_list_add_enemy(shot);

        /* a jump or a hammer blow on the chomp has its own effect */
        shot->handlers[CONTACT_JUMP] = thrown_chomp_hit;
        shot->handlers[CONTACT_HAMMER] = thrown_chomp_hit;
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        shot->work[AIM_HERO] = obj->work[AIM_HERO];
        shot->work[AIM_VARIANT] = obj->work[AIM_VARIANT];

        /* the chomp flies from the bro toward the hero's home spot */
        shot->work[LINE_X] = obj->baseX - 32 * ONE_PIXEL;
        shot->work[LINE_Y] = obj->baseY + 5 * ONE_PIXEL;
        shot->targetX = obj->target->part->homeX;
        shot->targetY = obj->target->part->homeY;
        shot->state = thrown_chomp_fly;
        shot->dx = 0x280;
        obj->state = chomp_bro_throw_released;
    }
}

/* It leaves the screen on the left and comes back from the right. */
static void thrown_chomp_fly(Actor *obj)
{
    s32 screen[3];
    s32 spanX = obj->work[LINE_X] - obj->targetX;
    s32 spanY = obj->work[LINE_Y] - obj->targetY;

    obj->dx = obj->dx * Q8(1.0) / 256;
    obj->pos.x -= obj->dx;
    obj->pos.y = (obj->pos.x - obj->work[LINE_X]) * spanY / spanX + obj->work[LINE_Y];

    screen[0] = obj->pos.x / ONE_PIXEL;
    screen[1] = obj->pos.y / ONE_PIXEL;
    screen[2] = obj->pos.z / ONE_PIXEL;
    world_to_screen(&screen[0], &screen[1], &screen[2], 0);

    if (screen[0] < -32)
    {
        obj->pos.x = 246 * ONE_PIXEL;
        obj->pos.y = obj->part->body.baseY - 6 * ONE_PIXEL;
        obj->pos.z = obj->part->body.baseZ + 42 * ONE_PIXEL;
        contact_list_remove(obj);
        obj->state = thrown_chomp_return;
    }
}

bool chomp_bro_throw(Actor *obj)
{
    obj->part->enemyState = 0;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = chomp_bro_throw_start;
    return true;
}

static void chomp_bro_throw_start(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, CHOMP_BRO_ROARS, SAME_SPRITE, 0);
        obj->state = chomp_bro_throw_approach;
    }
}

static void chomp_bro_throw_approach(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->targetX = 136 * ONE_PIXEL;
        obj->targetY = 104 * ONE_PIXEL;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(1.5);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, CHOMP_BRO_WALKS, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_CHARGE, -1);
        obj->state = chomp_bro_throw_take_aim;
    }
}

static void chomp_bro_throw_take_aim(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);

        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, CHOMP_BRO_WHIRLS_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, CHOMP_BRO_WHIRLS_LUIGI, SAME_SPRITE, 0);

        obj->timer = 10;
        obj->sprite->animSpeed = 16;
        play_sound(SE_ENEMY_THROW, -1);
        obj->state = chomp_bro_throw_whirl;
    }
}

static void chomp_bro_throw_released(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CHOMP_BRO_STANDS_EMPTY, SAME_SPRITE, 0);
        obj->state = chomp_bro_throw_wait;
    }
}

static void chomp_bro_throw_wait(Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, CHOMP_BRO_STANDS_EMPTY, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void chomp_bro_throw_catch(Actor *owner)
{
    if (owner->sprite->animDone)
    {
        sprite_set_action(owner, CHOMP_BRO_STANDS_EMPTY, SAME_SPRITE, 0);
        owner->state = enemy_go_home_when_there;
    }
}

static void chomp_bro_throw_mourn(Actor *obj)
{
    if (!obj->sprite->animDone)
    {
        if (obj->sprite->animTime / 16 == 40)
            play_sound(SE_HAMMER_WEAK_HIT, -1);
    }
    else
    {
        obj->part->enemyState = CHOMP_BRO_LOST_CHOMP;
        obj->sprite->hold = 1;
        obj->state = NULL;
    }
}

static void thrown_chomp_return(Actor *obj)
{
    obj->pos.x -= obj->dx;

    if (obj->pos.x <= obj->part->body.baseX - 10 * ONE_PIXEL)
    {
        sprite_set_action(&obj->part->body, CHOMP_BRO_CATCHES, SAME_SPRITE, 0);
        play_sound(SE_FALL_FLAT, -1);
        obj->part->body.state = chomp_bro_throw_catch;
        actor_release(obj);
    }
}

/* A hit back takes the Chomp from its owner. */
static s32 thrown_chomp_hit(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = jump_contact_check(obj, partner, face);
    u32 ret;

    if (contact == CONTACT_PARRIED)
    {
        obj->dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        sprite_set_action(obj, THROWN_CHOMP_IS_HIT, SAME_SPRITE, 0);
        play_sound(SE_CLASH, -1);

        sprite_set_action(&obj->part->body, CHOMP_BRO_MOURNS, SAME_SPRITE, 0);
        obj->part->body.state = chomp_bro_throw_mourn;
        obj->state = thrown_chomp_deflected;
        ret = 0;
    }
    else
    {
        ret = contact;
    }

    return ret;
}

/* A shot drops off the screen; dh is how far it has fallen in this frame, dx its speed to the left. */
static void thrown_chomp_deflected(Actor *obj)
{
    obj->pos.x = obj->baseX - obj->dx;
    obj->pos.z = obj->baseZ - obj->dh;
    obj->dh += 32;

    s32 screenX = obj->pos.x / ONE_PIXEL;
    s32 screenY = obj->pos.y / ONE_PIXEL;
    s32 screenZ = obj->pos.z / ONE_PIXEL;
    world_to_screen(&screenX, &screenY, &screenZ, 0);

    if (screenY > 272)
        actor_release(obj);
    else if (screenX < -16)
        actor_release(obj);
}
