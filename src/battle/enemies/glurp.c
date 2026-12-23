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

enum GlurpAction
{
    GLURP_STANDS = 0,
    GLURP_IS_HIT = 1,
    GLURP_MELTS = 2, /* into a puddle */
    GLURP_SLIDES = 3,
    GLURP_RISES = 4,
    GLURP_LEANS_BACK = 5, /* its mouth wide open */
    GLURP_WAITS_TO_SLAM = 6,
    GLURP_SLAMS = 7, /* falls forward, mouth first */
    GLURP_PAUSES = 8,
    GLURP_INHALES = 9,
    GLURP_OPENS_MOUTH = 10,
    GLURP_SPITS = 11,
    GLURP_WAITS_TO_COVER = 12, /* like GLURP_WAITS_TO_SLAM */
    GLURP_COVERS = 13 /* like GLURP_SLAMS */
};

enum SpittleAction
{
    SPITTLE_FLIES = 1
};

#define SPRITE_SPITTLE 0x410E /* a pink cloud */

enum GlurpEffect
{
    EFFECT_GLURP_INHALES = 0x10F5, /* particles */
    EFFECT_GLURP_SPITS = 0x1107, /* particles */
    EFFECT_SPITTLE_SQUASHED = 0x110F, /* pink smoke */
    EFFECT_SPITTLE_HITS = 0x1118 /* pink smoke */
};

/* work.pick.variant */
enum GlurpAttack
{
    GLURP_ATTACK_STRIKE = 0,
    GLURP_ATTACK_SPIT = 1,
    GLURP_ATTACK_COVER = 2
};

#define SE_GLURP_SLIDE 0x5C

#define HITBOX_GLURP_SLAM 0x1428

/* Where it stops: in front of the hero to strike, 64 pixels away to spit, or right on the hero. */
void glurp_attack_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *heroPart;
        s32 attack;

        switch (obj->work.pick.variant)
        {
        case GLURP_ATTACK_STRIKE:
            obj->targetX = (heroPart = obj->target->part)->homeX + PIXELS(24);
            obj->targetY = heroPart->homeY - 2;
            obj->targetZ = heroPart->homeZ;
            break;
        case GLURP_ATTACK_SPIT:
            obj->targetX = (heroPart = obj->target->part)->homeX + PIXELS(64);
            obj->targetY = heroPart->homeY - 2;
            obj->targetZ = heroPart->homeZ;
            break;
        case GLURP_ATTACK_COVER:
            obj->targetX = (heroPart = obj->target->part)->homeX;
            obj->targetY = heroPart->homeY + 2;
            obj->targetZ = heroPart->homeZ;
            break;
        }
        START_MOVE(obj, 0x180);
        sprite_set_action(obj, GLURP_SLIDES, 0, 0);
        attack = obj->work.pick.variant;
        if (attack == GLURP_ATTACK_STRIKE)
        {
            play_sound(SE_GLURP_SLIDE, -1);
            obj->state = glurp_strike_arrive;
        }
        else if (attack == GLURP_ATTACK_SPIT)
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
        sprite_set_action(obj, GLURP_SPITS, 0, 0);
        shot = actor_spawn(obj->part, SPRITE_SPITTLE, TO_PIXELS(obj->baseX) - 16, TO_PIXELS(obj->baseY),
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

s32 glurp_spittle_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 contact = jump_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;
    effect_spawn_at(EFFECT_SPITTLE_SQUASHED, BASE_PX(obj), obj);
    actor_release(obj);
    return CONTACT_PARRIED;
}

s32 glurp_spittle_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    effect_spawn_at(EFFECT_SPITTLE_HITS, BASE_PX(obj), obj);
    actor_release(obj);
    return 0;
}

void glurp_spittle_start(struct Actor *obj)
{
    obj->posX -= 0x166;
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SPITTLE_FLIES, 0, 0);
        obj->timer = 8;
        obj->state = glurp_spittle_fly;
    }
}

void glurp_cover_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_GLURP_SLIDE);
        sprite_set_action(obj, GLURP_RISES, 0, 0);
        obj->state = glurp_cover_wind_up;
    }
}

void glurp_spit_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_GLURP_SLIDE);
        sprite_set_action(obj, GLURP_RISES, 0, 0);
        obj->state = glurp_spit_wind_up;
    }
}

void glurp_attack_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, GLURP_SLIDES, 0, 0);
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
        sprite_set_action(obj, GLURP_RISES, 0, 0);
        obj->state = glurp_strike_wind_up;
    }
}

s32 glurp_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 missed = enemy_hit_by_hammer(obj, partner, face);

    if (missed != 0)
        return missed;
    obj->motionLeft = 0;
    sprite_set_action(obj, GLURP_IS_HIT, 0, 0);
    obj->timer = 30;
    obj->state = glurp_hit_wait;
    return CONTACT_PARRIED;
}

/* No Glurp uses this one: it stands over the hero. */
s32 glurp_cover(struct Actor *obj)
{
    obj->work.pick.variant = GLURP_ATTACK_COVER;
    obj->state = glurp_attack_start;
    return 1;
}

s32 glurp_spit(struct Actor *obj)
{
    obj->work.pick.variant = GLURP_ATTACK_SPIT;
    obj->state = glurp_attack_start;
    return 1;
}

s32 glurp_strike(struct Actor *obj)
{
    obj->work.pick.variant = GLURP_ATTACK_STRIKE;
    obj->state = glurp_attack_start;
    return 1;
}

void glurp_spittle_fly(struct Actor *obj)
{
    obj->posX -= 0x166;
    if (TO_PIXELS(obj->posX) <= -32)
        actor_release(obj);
}

void glurp_cover_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, GLURP_WAITS_TO_COVER, 0, 0);
        obj->timer = 8;
        obj->state = glurp_cover_hit;
    }
}

void glurp_spit_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, GLURP_PAUSES, 0, 0);
        obj->state = glurp_spit_inhale;
    }
}

void glurp_attack_back_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GLURP_RISES, 0, 0);
        obj->state = glurp_attack_end;
    }
}

void glurp_strike_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, GLURP_LEANS_BACK, 0, 0);
        obj->state = glurp_strike_raise;
    }
}

void glurp_attack_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, GLURP_MELTS, 0, 0);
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
        sprite_set_action(obj, GLURP_COVERS, 0, 0);
        play_sound(SE_ENEMY_STRIKE, -1);
        obj->state = glurp_attack_recover;
    }
}

void glurp_spit_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->timer = 4;
        sprite_set_action(obj, GLURP_INHALES, 0, 0);
        effect_spawn_at(EFFECT_GLURP_INHALES, BASE_PX(obj), obj);
        obj->state = glurp_spit_open_mouth;
    }
}

void glurp_attack_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, GLURP_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void glurp_attack_recover(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, GLURP_MELTS, 0, 0);
        obj->state = glurp_attack_go_home;
    }
}

void glurp_strike_raise(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, GLURP_WAITS_TO_SLAM, 0, 0);
        obj->timer = 1;
        obj->state = glurp_strike_hit;
    }
}

void glurp_spit_open_mouth(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer < 0)
    {
        sprite_set_action(obj, GLURP_OPENS_MOUTH, 0, 0);
        effect_spawn_at(EFFECT_GLURP_SPITS, BASE_PX(obj), obj);
        obj->state = glurp_spit_shoot;
    }
}

void glurp_strike_hit(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer < 0)
    {
        sprite_set_action(obj, GLURP_SLAMS, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_GLURP_SLAM);
        obj->handlers[CONTACT_HAMMER] = glurp_hit_by_hammer;
        play_sound(SE_ENEMY_STRIKE, -1);
        obj->state = glurp_attack_recover;
    }
}
