/* Three attacks of the Glurp at close range. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/glurp.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

#define SE_GLURP_SLIDE 0x5C

/* Where it stops: in front of the hero to strike, 64 pixels away to spit, or right on the hero. */
void glurp_attack_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *ownerPart;
        s32 mode;

        switch (obj->work.pick.variant)
        {
        case 0:
            obj->targetX = (ownerPart = obj->target->part)->homeX + PIXELS(24);
            obj->targetY = ownerPart->homeY - 2;
            obj->targetZ = ownerPart->homeZ;
            break;
        case 1:
            obj->targetX = (ownerPart = obj->target->part)->homeX + PIXELS(64);
            obj->targetY = ownerPart->homeY - 2;
            obj->targetZ = ownerPart->homeZ;
            break;
        case 2:
            obj->targetX = (ownerPart = obj->target->part)->homeX;
            obj->targetY = ownerPart->homeY + 2;
            obj->targetZ = ownerPart->homeZ;
            break;
        }
        START_MOVE(obj, 0x180);
        sprite_set_action(obj, 3, 0, 0);
        mode = obj->work.pick.variant;
        if (mode == 0)
        {
            play_sound(SE_GLURP_SLIDE, -1);
            obj->state = glurp_strike_arrive;
        }
        else if (mode == 1)
        {
            play_sound(SE_GLURP_SLIDE, -1);
            obj->state = glurp_spit_arrive;
        }
        else
        {
            play_sound(SE_GLURP_SLIDE, -1);
            obj->state = glurp_cover_arrive;
        }
    }
}

void glurp_spit_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        shot = actor_spawn(obj->part, 0x410E, TO_PIXELS(obj->baseX) - 0x10, TO_PIXELS(obj->baseY),
                           TO_PIXELS(obj->baseZ) + 8, obj->sprite->oam.flipX, 1);
        obj->child = shot;
        shot->flags.noShadow = 1;
        pass_hit_flags(shot, obj);
        shot->state = glurp_spittle_start;
        SEND_SHOT(shot, obj);
        shot->handlers[CONTACT_BODY] = glurp_spittle_touch;
        shot->handlers[CONTACT_JUMP] = glurp_spittle_hit_by_jump;
        shot->drawGroup = obj->drawGroup;
        play_sound(SE_LAUNCH, -1);
        obj->state = glurp_attack_go_home;
    }
}

s32 glurp_spittle_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 contact = jump_contact_check(obj);

    if (contact != 0)
        return contact;
    effect_spawn_at(0x110F, BASE_PX(obj), obj);
    actor_release(obj);
    return 0;
}

s32 glurp_spittle_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(obj, partner, 0xFF);
    effect_spawn_at(0x1118, BASE_PX(obj), obj);
    actor_release(obj);
    return 0;
}

void glurp_spittle_start(struct Actor *obj)
{
    obj->posX -= 0x166;
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->timer = 8;
        obj->state = glurp_spittle_fly;
    }
}

void glurp_cover_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_GLURP_SLIDE);
        sprite_set_action(obj, 4, 0, 0);
        obj->state = glurp_cover_wind_up;
    }
}

void glurp_spit_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_GLURP_SLIDE);
        sprite_set_action(obj, 4, 0, 0);
        obj->state = glurp_spit_wind_up;
    }
}

void glurp_attack_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        MOVE_HOME(obj, 0x180);
        obj->state = glurp_attack_back_home;
    }
}

/* Only this attack can be stopped with the hammer. */
void glurp_strike_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_GLURP_SLIDE);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = glurp_hit_by_hammer;
        sprite_set_action(obj, 4, 0, 0);
        obj->state = glurp_strike_wind_up;
    }
}

s32 glurp_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 slot = enemy_hit_by_hammer(obj, partner, kind);

    if (slot != 0)
        return slot;
    obj->motionLeft = 0;
    sprite_set_action(obj, 1, 0, 0);
    obj->timer = 0x1E;
    obj->state = glurp_hit_wait;
    return 0;
}

/* No Glurp uses this one: it stands over the hero. */
s32 glurp_cover(struct Actor *obj)
{
    obj->work.pick.variant = 2;
    obj->state = glurp_attack_start;
    return 1;
}

s32 glurp_spit(struct Actor *obj)
{
    obj->work.pick.variant = 1;
    obj->state = glurp_attack_start;
    return 1;
}

s32 glurp_strike(struct Actor *obj)
{
    obj->work.pick.variant = 0;
    obj->state = glurp_attack_start;
    return 1;
}

void glurp_spittle_fly(struct Actor *obj)
{
    obj->posX -= 0x166;
    if (TO_PIXELS(obj->posX) <= -0x20)
        actor_release(obj);
}

void glurp_cover_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xC, 0, 0);
        obj->timer = 8;
        obj->state = glurp_cover_hit;
    }
}

void glurp_spit_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = glurp_spit_inhale;
    }
}

void glurp_attack_back_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = glurp_attack_end;
    }
}

void glurp_strike_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = glurp_strike_raise;
    }
}

void glurp_attack_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = glurp_attack_approach;
    }
}

void glurp_hit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = enemy_go_home_when_there;
}

void glurp_cover_hit(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer < 0)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        play_sound(SE_ENEMY_STRIKE, -1);
        obj->state = glurp_attack_recover;
    }
}

void glurp_spit_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->timer = 4;
        sprite_set_action(obj, 9, 0, 0);
        effect_spawn_at(0x10F5, BASE_PX(obj), obj);
        obj->state = glurp_spit_open_mouth;
    }
}

void glurp_attack_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void glurp_attack_recover(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = glurp_attack_go_home;
    }
}

void glurp_strike_raise(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->timer = 1;
        obj->state = glurp_strike_hit;
    }
}

void glurp_spit_open_mouth(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer < 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        effect_spawn_at(0x1107, BASE_PX(obj), obj);
        obj->state = glurp_spit_shoot;
    }
}

void glurp_strike_hit(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer < 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, 0x1428);
        obj->handlers[CONTACT_HAMMER] = glurp_hit_by_hammer;
        play_sound(SE_ENEMY_STRIKE, -1);
        obj->state = glurp_attack_recover;
    }
}
