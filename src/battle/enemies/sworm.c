/* Attacks of the Sworm: it digs up to the hero and bites. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/enemies/sworm.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* The sand around it belongs to all of the pictures. */
enum SwormAction
{
    SWORM_STANDS = 0,
    SWORM_DIGS_IN = 2,
    SWORM_MOUND_COMES_UP = 3, /* only the sand is seen */
    SWORM_MOUND_CREEPS = 4,
    SWORM_COMES_OUT = 5,
    SWORM_STANDS_IN_ATTACK = 6,
    SWORM_STRETCHES = 7, /* its neck gets long and short again */
    SWORM_BITES = 8,
    SWORM_BURSTS_OUT = 9,
    SWORM_AMBUSH_WAITS = 10,
    SWORM_AMBUSH_BARES_TEETH = 11
};

enum SwormHitbox
{
    HITBOX_SWORM_BITES = 0x1349,
    HITBOX_SWORM_BURSTS_OUT = 0x138A,
    HITBOX_SWORM_AMBUSH_TEETH = 0x13CA
};

/* A mound of earth creeps to the hero. */
void sworm_ambush_tunnel(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x100);
        sprite_set_action(obj, SWORM_MOUND_CREEPS, 0, 0);
        obj->timer = 8;
        obj->state = sworm_ambush_burst_out;
    }
}

void sworm_ambush_burst_out(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0 && --obj->timer < 0)
    {
        obj->work.sworm.noSecondHit = 0;
        sprite_set_action(obj, SWORM_BURSTS_OUT, 0, 0);
        actor_spawn_hitbox(obj, HITBOX_SWORM_BURSTS_OUT);
        play_sound(SE_SWING, -1);
        obj->handlers[CONTACT_JUMP] = sworm_hit_by_jump;
        obj->onHit = (void(*))index;
        obj->timer = 0;
        obj->state = sworm_ambush_hang;
    }
}

s32 sworm_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *link = &obj->part->body;
    u32 missed = enemy_hit_by_jump(link, partner, kind);

    if (missed == 0)
        sworm_retreat(link);
    return missed;
}

/* It digs itself in and shoots out of the ground under the hero. */
u32 sworm_ambush(struct Actor *obj)
{
    obj->state = sworm_ambush_dig;
    return 1;
}

/* It comes up in front of the hero and bites. */
u32 sworm_bite(struct Actor *obj)
{
    obj->state = sworm_bite_dig;
    return 1;
}

u32 sworm_random(struct Actor *obj)
{
    obj->state = sworm_bite_dig;
    if (RANDOM(2) != 0)
        obj->state = sworm_ambush_dig;
    return 1;
}

void sworm_ambush_hang(struct Actor *obj)
{
    if (--obj->timer < 0)
        obj->state = sworm_ambush_fall;
}

void sworm_ambush_dig(struct Actor *obj)
{
    sprite_set_action(obj, SWORM_DIGS_IN, 0, 0);
    play_sound(SE_ENEMY_DIG, -1);
    obj->sprite->flags.mode = ANIM_HOLD_LAST;
    obj->state = sworm_ambush_go_under;
}

void sworm_bite_dig(struct Actor *obj)
{
    obj->timer = 0;
    sprite_set_action(obj, SWORM_DIGS_IN, 0, 0);
    play_sound(SE_ENEMY_DIG, -1);
    obj->sprite->flags.mode = ANIM_HOLD_LAST;
    obj->state = sworm_bite_go_under;
}

void sworm_retreat(struct Actor *obj)
{
    if (obj->part->hp != 0)
        obj->state = sworm_retreat_when_calm;
}

void sworm_ambush_fall(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        s32 flag = obj->work.sworm.noSecondHit;

        if (flag != 0)
        {
            sprite_set_action(obj, SWORM_AMBUSH_WAITS, 0, 0);
        }
        else
        {
            sprite_set_action(obj, SWORM_AMBUSH_BARES_TEETH, 0, 0);
            actor_spawn_hitbox(obj, HITBOX_SWORM_AMBUSH_TEETH);
            obj->handlers[CONTACT_JUMP] = sworm_hit_by_jump;
            obj->onHit = (void(*))flag;
        }
        obj->timer = 0x18;
        obj->state = sworm_dig_home;
    }
}

void sworm_ambush_go_under(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_hide(obj->sprite);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(32), obj->target->part->homeY,
                obj->target->part->homeZ, 0x200);
        obj->state = sworm_ambush_surface;
    }
}

void sworm_bite_go_under(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_hide(obj->sprite);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(32), obj->target->part->homeY,
                obj->target->part->homeZ, 0x200);
        obj->state = sworm_bite_surface;
    }
}

void sworm_dig_home(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        play_sound(SE_ENEMY_DIG, -1);
        PLAY_ONCE(obj, SWORM_DIGS_IN);
        obj->state = sworm_home_go_under;
    }
}

void sworm_retreat_when_calm(struct Actor *obj)
{
    if (obj->sprite->anim == SWORM_STANDS)
    {
        obj->timer = 0;
        obj->state = sworm_dig_home;
    }
}

void sworm_ambush_surface(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY_ONCE(obj, SWORM_MOUND_COMES_UP);
        obj->timer = 8;
        obj->state = sworm_ambush_surfaced;
    }
}

void sworm_bite_surface(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY_ONCE(obj, SWORM_MOUND_COMES_UP);
        obj->timer = 0x20;
        obj->state = sworm_bite_surfaced;
    }
}

void sworm_home_go_under(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_hide(obj->sprite);
        MOVE_HOME(obj, 0x400);
        obj->state = sworm_home_surface;
    }
}

void sworm_ambush_surfaced(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        obj->state = sworm_ambush_tunnel;
}

void sworm_bite_surfaced(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        obj->state = sworm_bite_rise;
}

void sworm_home_surface(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_SWING, -1);
        PLAY_ONCE(obj, SWORM_MOUND_COMES_UP);
        obj->state = sworm_home_rise;
    }
}

void sworm_bite_rise(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = sworm_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = sworm_hit_by_hammer;
        obj->handlers[3] = sworm_hit_by_hammer;
        sprite_set_action(obj, SWORM_COMES_OUT, 0, 0);
        play_sound(SE_ENEMY_DIG, -1);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = sworm_bite_risen;
    }
}

void sworm_home_rise(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, SWORM_COMES_OUT);
        obj->state = sworm_home_stand;
    }
}

s32 sworm_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *link = &obj->part->body;
    u32 result = enemy_hit_by_hammer(link, partner, kind);

    if (result == 0)
        sworm_retreat(link);
    return result;
}

void sworm_bite_risen(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        obj->state = sworm_bite_stand;
}

void sworm_home_stand(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SWORM_STANDS_IN_ATTACK, 0, 0);
        actor_end_attack(obj);
    }
}

void sworm_bite_stand(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, SWORM_STANDS_IN_ATTACK, 0, 0);
        obj->timer = 0;
        obj->state = sworm_bite_rear_up;
    }
}

void sworm_bite_rear_up(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        PLAY_ONCE(obj, SWORM_STRETCHES);
        obj->timer = 0;
        obj->state = sworm_bite_reared_up;
    }
}

void sworm_bite_reared_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        obj->state = sworm_bite_snap;
}

void sworm_bite_snap(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, SWORM_BITES, 0, 0);
        play_sound(SE_ENEMY_STRIKE, -1);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        actor_spawn_hitbox(obj, HITBOX_SWORM_BITES);
        obj->handlers[CONTACT_HAMMER] = sworm_hit_by_hammer;
        obj->onHit = NULL;
        obj->state = sworm_bite_snapped;
    }
}

void sworm_bite_snapped(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->timer = 0;
        obj->state = sworm_bite_end;
    }
}

void sworm_bite_end(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_remove(obj);
        sprite_set_action(obj, SWORM_STANDS_IN_ATTACK, 0, 0);
        obj->timer = 8;
        obj->state = sworm_dig_home;
    }
}
