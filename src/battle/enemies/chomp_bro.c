/* Attack of the Chomp Bro: he throws his Chomp. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/chomp_bro.h"
#include "battle/enemies/shot.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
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
    CHOMP_BRO_MOURNS = 12, /* is shocked, then lets his head hang */
    CHOMP_BRO_STANDS_EMPTY = 13 /* without the Chomp, although he also goes home so after he has caught it */
};

#define SPRITE_THROWN_CHOMP 0x4135
#define THROWN_CHOMP_IS_HIT 1

/* His enemyState once the Chomp is gone */
#define CHOMP_BRO_LOST_CHOMP 1

/* He whirls the Chomp faster and faster. */
void chomp_bro_throw_whirl(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (--obj->timer > 0)
        {
            obj->sprite->animSpeed += 1;
            if (obj->sprite->animSpeed > 0x20)
                obj->sprite->animSpeed = 0x20;
        }
        else
        {
            obj->sprite->animSpeed = 0x10;
            sound_stop_song(SE_ENEMY_THROW);
            if (obj->work.aim.hero == PARTY_MARIO)
                sprite_set_action(obj, CHOMP_BRO_THROWS_MARIO, 0, 0);
            else
                sprite_set_action(obj, CHOMP_BRO_THROWS_LUIGI, 0, 0);
            play_sound(SE_QUAKE, -1);
            obj->state = chomp_bro_throw_release;
        }
    }
}

void chomp_bro_throw_release(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        if (obj->work.aim.hero == PARTY_MARIO)
            sprite_set_action(obj, CHOMP_BRO_LOOKS_AFTER_MARIO, 0, 0);
        else
            sprite_set_action(obj, CHOMP_BRO_LOOKS_AFTER_LUIGI, 0, 0);
        shot = actor_spawn(obj->part, SPRITE_THROWN_CHOMP, TO_PIXELS(obj->baseX) - 32,
                           TO_PIXELS(obj->baseY) + 5, TO_PIXELS(obj->baseZ) + 20, obj->sprite->oam.flipX, 1);
        obj->child = shot;
        shot->showFlags.shadow = 1;
        pass_hit_flags(shot, obj);
        SEND_SHOT(shot, obj);
        shot->handlers[CONTACT_JUMP] = thrown_chomp_hit;
        shot->handlers[CONTACT_HAMMER] = thrown_chomp_hit;
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        shot->work.aim.hero = obj->work.aim.hero;
        shot->work.aim.variant = obj->work.aim.variant;
        shot->work.line.x = obj->baseX - PIXELS(32);
        shot->work.line.y = obj->baseY + PIXELS(5);
        shot->targetX = obj->target->part->homeX;
        shot->targetY = obj->target->part->homeY;
        shot->state = thrown_chomp_fly;
        shot->u.dx = 0x280;
        obj->state = chomp_bro_throw_released;
    }
}

/* It leaves the screen on the left and comes back from the right. */
void thrown_chomp_fly(struct Actor *obj)
{
    s32 screen[3];
    s32 spanX = obj->work.line.x - obj->targetX;
    s32 spanY = obj->work.line.y - obj->targetY;

    DAMP(obj->u.dx, 0x100);
    obj->posX -= obj->u.dx;
    obj->posY = (obj->posX - obj->work.line.x) * spanY / spanX + obj->work.line.y;
    get_screen_pos(obj, screen);
    if (screen[0] < -0x20)
    {
        obj->posX = PIXELS(246);
        obj->posY = obj->part->body.baseY - PIXELS(6);
        obj->posZ = obj->part->body.baseZ + PIXELS(42);
        contact_list_remove(obj);
        obj->state = thrown_chomp_return;
    }
}

/* A hit back takes the Chomp from its owner. */
s32 thrown_chomp_hit(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = jump_contact_check(obj, partner, face);
    u32 ret;

    if (contact == CONTACT_PARRIED)
    {
        obj->u.dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        sprite_set_action(obj, THROWN_CHOMP_IS_HIT, 0, 0);
        play_sound(SE_CLASH, -1);
        sprite_set_action(&obj->part->body, CHOMP_BRO_MOURNS, 0, 0);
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

void thrown_chomp_return(struct Actor *obj)
{
    obj->posX -= obj->u.dx;
    if (obj->posX <= obj->part->body.baseX - PIXELS(10))
    {
        sprite_set_action(&obj->part->body, CHOMP_BRO_CATCHES, 0, 0);
        play_sound(SE_FALL_FLAT, -1);
        obj->part->body.state = chomp_bro_throw_catch;
        actor_release(obj);
    }
}

void chomp_bro_throw_mourn(struct Actor *obj)
{
    if (!obj->sprite->flags.animDone)
    {
        if (obj->sprite->animTime / 16 == 40)
            play_sound(SE_HAMMER_WEAK_HIT, -1);
    }
    else
    {
        obj->part->enemyState = CHOMP_BRO_LOST_CHOMP;
        obj->sprite->flags.hold = 1;
        obj->state = NULL;
    }
}

void chomp_bro_throw_catch(struct Actor *owner)
{
    if (owner->sprite->flags.animDone)
    {
        sprite_set_action(owner, CHOMP_BRO_STANDS_EMPTY, 0, 0);
        owner->state = enemy_go_home_when_there;
    }
}

void chomp_bro_throw_released(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, CHOMP_BRO_STANDS_EMPTY, 0, 0);
        obj->state = chomp_bro_throw_wait;
    }
}

u32 chomp_bro_throw(struct Actor *obj)
{
    obj->part->enemyState = 0;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = chomp_bro_throw_start;
    return 1;
}

void thrown_chomp_deflected(struct Actor *obj)
{
    shot_drop(obj);
}

void chomp_bro_throw_wait(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, CHOMP_BRO_STANDS_EMPTY, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void chomp_bro_throw_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, CHOMP_BRO_ROARS, 0, 0);
        obj->state = chomp_bro_throw_approach;
    }
}

void chomp_bro_throw_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        MOVE_TO(obj, PIXELS(136), PIXELS(104), obj->baseZ, 0x180);
        sprite_set_action(obj, CHOMP_BRO_WALKS, 0, 0);
        play_sound(SE_ENEMY_CHARGE, -1);
        obj->state = chomp_bro_throw_take_aim;
    }
}

void chomp_bro_throw_take_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        if (obj->work.aim.hero == PARTY_MARIO)
            sprite_set_action(obj, CHOMP_BRO_WHIRLS_MARIO, 0, 0);
        else
            sprite_set_action(obj, CHOMP_BRO_WHIRLS_LUIGI, 0, 0);
        obj->timer = 10;
        obj->sprite->animSpeed = 0x10;
        play_sound(SE_ENEMY_THROW, -1);
        obj->state = chomp_bro_throw_whirl;
    }
}
