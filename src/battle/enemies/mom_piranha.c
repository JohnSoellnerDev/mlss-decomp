/* Attacks of Mom Piranha: a fireball, and lashes with a vine from close up. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/mom_piranha.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

enum MomPiranhaAction
{
    MOM_PIRANHA_STANDS = 0,
    MOM_PIRANHA_OPENS_MOUTH = 2,
    MOM_PIRANHA_GATHERS_FIRE = 3,
    MOM_PIRANHA_SPITS = 4,
    MOM_PIRANHA_WALKS = 5,

    /* the lashes that start above */
    MOM_PIRANHA_HALTS = 6,
    MOM_PIRANHA_RAISES_VINE = 7,
    MOM_PIRANHA_HOLDS_VINE_HIGH = 8,
    MOM_PIRANHA_LASHES_DOWN = 9,
    MOM_PIRANHA_STOPS_VINE_LOW = 10,
    MOM_PIRANHA_LASHES_BACK_UP = 11,
    MOM_PIRANHA_TAKES_BACK_HIGH_VINE = 12,

    MOM_PIRANHA_WALKS_HOME = 13,

    /* the lashes that start below */
    MOM_PIRANHA_HALTS_VINE_DOWN = 14,
    MOM_PIRANHA_LOWERS_VINE = 15,
    MOM_PIRANHA_HOLDS_VINE_LOW = 16,
    MOM_PIRANHA_LASHES_UP = 17,
    MOM_PIRANHA_STOPS_VINE_HIGH = 18,
    MOM_PIRANHA_LASHES_BACK_DOWN = 19,
    MOM_PIRANHA_TAKES_BACK_LOW_VINE = 20
};

/* All enemies have these; for the others in her battle */
enum EnemyAnyAction
{
    ENEMY_STANDS = 0,
    ENEMY_IS_HIT = 1
};

#define SPRITE_MOM_PIRANHA_VINE 0x40D0 /* its thorns */

enum MomPiranhaEffect
{
    EFFECT_MOM_PIRANHA_GATHERS_FIRE = 0x1BFE, /* the ball grows in her mouth */
    EFFECT_MOM_PIRANHA_SPITS = 0x1C07, /* the map shakes */
    EFFECT_MOM_FIREBALL_BURSTS = 0x1C19,
    EFFECT_LASH_HITS = 0x1C4A,
    EFFECT_MOM_PIRANHA_DUST = 0x1C52, /* on her way to the bros */
    EFFECT_MOM_PIRANHA_DUST_HOME = 0x1C5B
};

/* Rows for actor_spawn_hitbox */
enum MomPiranhaHitbox
{
    HITBOX_LASH_DOWN = 0x1534,
    HITBOX_LASH_BACK_UP = 0x1569,
    HITBOX_LASH_UP = 0x159E,
    HITBOX_LASH_BACK_DOWN = 0x15D3
};

/* ActorWork.turn.side */
enum LashSide
{
    LASH_FROM_ABOVE = 0,
    LASH_FROM_BELOW = 1
};

/* Up above the hero, then straight down. */
void mom_piranha_fireball_spit(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MOM_PIRANHA_SPITS, 0, 0);
        play_sound(SE_ENEMY_FIRE, -1);
        effect_spawn_at(EFFECT_MOM_PIRANHA_SPITS, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, FX_SPRITE_PINK_ORB, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ) + 0x20, obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->showFlags.shadow = 6;
        pass_hit_flags(child, obj);
        SEND_SHOT(child, obj);
        child->handlers[CONTACT_BODY] = mom_fireball_touch;
        child->handlers[CONTACT_HAMMER] = mom_fireball_hit_by_hammer;
        MOVE_TO(child, obj->target->part->homeX, obj->target->part->homeY,
                obj->target->part->homeZ + PIXELS(128), 0x400);
        child->drawGroup = obj->drawGroup;
        child->state = mom_fireball_top;
        obj->state = mom_piranha_fireball_end;
    }
}

void mom_fireball_fall(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x166);
        obj->state = mom_fireball_gone;
    }
}

void mom_fireball_fly_back(struct Actor *obj)
{
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    ARC_FROM_BASE(obj);
    START_ARC(obj, PIXELS(56), 0x500);
    obj->timer = 0;
    obj->state = mom_fireball_return;
}

/* Hit with the hammer it goes back to Mom Piranha and hurts every enemy. */
void mom_fireball_return(struct Actor *obj)
{
    struct Actor *body;
    u32 hit;
    s32 i;

    FLY_ARC(obj, PIXELS(56));
    if (obj->timer > obj->work.arc.frames)
    {
        effect_spawn_at(EFFECT_MOM_FIREBALL_BURSTS, HOME_PX(obj->part), obj);
        body = &obj->part->body;
        hit = HIT_BY(obj->target) | HIT_HAMMER | HIT_COUNTER;
        for (i = 0; i < SLOT_MARIO; i++)
        {
            struct Actor *enemy = &gWorld->slots[i]->body;

            if (enemy->mode.side == SIDE_ENEMY)
            {
                bro_attack_hit(body->target, enemy, TO_PIXELS(enemy->posX), TO_PIXELS(enemy->posZ), hit);
                sprite_set_action(enemy, ENEMY_IS_HIT, 0, 0);
            }
        }
        obj->targetX = 30; /* frames until they recover */
        obj->state = mom_fireball_enemies_wait;
        obj->sprite->flags.hidden = 1;
        obj->posX = PIXELS(300); /* outside the screen */
        play_sound(SE_BLAST, -1);
    }
}

void mom_piranha_lash_walk(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->timer = 0xA;
        effect_spawn_at(EFFECT_MOM_PIRANHA_DUST, BASE_PX(obj), obj);
    }
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        if (obj->work.turn.side == LASH_FROM_ABOVE)
            sprite_set_action(obj, MOM_PIRANHA_HALTS, 0, 0);
        else
            sprite_set_action(obj, MOM_PIRANHA_HALTS_VINE_DOWN, 0, 0);
        obj->timer = 0;
        obj->state = mom_piranha_lash_ready;
    }
}

/* The child is the vine while it lashes; it has the same actions, and no picture in the others. */
void mom_piranha_lash_ready(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if (obj->work.turn.side == LASH_FROM_ABOVE)
            sprite_set_action(obj, MOM_PIRANHA_RAISES_VINE, 0, 0);
        else
            sprite_set_action(obj, MOM_PIRANHA_LOWERS_VINE, 0, 0);
        child = actor_spawn(obj->part, SPRITE_MOM_PIRANHA_VINE, BASE_PX(obj), obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->flags.noShadow = 1;
        pass_hit_flags(child, obj);
        child->onEnd = actor_end_attack;
        share_attack(child, obj);
        child->drawDepth = obj->drawDepth + 1;
        obj->state = mom_piranha_lash_wind_up;
    }
}

/* One lash: the action of her and of the vine and what it hits with, for each side */
#define LASH(obj, highAction, highBox, lowAction, lowBox)     \
    {                                                         \
        u32 hitbox;                                           \
                                                              \
        play_sound(SE_VANISH, -1);                            \
        if (obj->work.turn.side == LASH_FROM_ABOVE)           \
        {                                                     \
            sprite_set_action(obj, highAction, 0, 0);         \
            sprite_set_action(obj->child, highAction, 0, 0);  \
            hitbox = highBox;                                 \
        }                                                     \
        else                                                  \
        {                                                     \
            sprite_set_action(obj, lowAction, 0, 0);          \
            sprite_set_action(obj->child, lowAction, 0, 0);   \
            hitbox = lowBox;                                  \
        }                                                     \
        gEffectFollower = actor_spawn_hitbox(obj, hitbox);    \
        obj->handlers[CONTACT_BODY] = mom_piranha_lash_touch; \
    }

void mom_piranha_lash_first(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        obj->touchFlags.hitOnce = obj->touchFlags.hitOnce; /* changes nothing */
        obj->touchFlags.skipHurt = 0;
        obj->targetX = 0; /* the lash there */
        LASH(obj, MOM_PIRANHA_LASHES_DOWN, HITBOX_LASH_DOWN, MOM_PIRANHA_LASHES_UP, HITBOX_LASH_UP);
        obj->state = mom_piranha_lash_swing_back;
    }
}

void mom_piranha_lash_second(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        obj->targetX = 1; /* the lash back */
        LASH(obj, MOM_PIRANHA_LASHES_BACK_UP, HITBOX_LASH_BACK_UP, MOM_PIRANHA_LASHES_BACK_DOWN,
             HITBOX_LASH_BACK_DOWN);
        obj->state = mom_piranha_lash_repeat;
    }
}

void mom_piranha_lash_repeat(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (--obj->work.turn.time > 0)
        {
            if (obj->work.turn.side == LASH_FROM_ABOVE)
                sprite_set_action(obj, MOM_PIRANHA_HOLDS_VINE_HIGH, 0, 0);
            else
                sprite_set_action(obj, MOM_PIRANHA_HOLDS_VINE_LOW, 0, 0);
            obj->timer = 8;
            obj->state = mom_piranha_lash_first;
        }
        else
        {
            actor_release(obj->child);
            if (obj->work.turn.side == LASH_FROM_ABOVE)
                sprite_set_action(obj, MOM_PIRANHA_TAKES_BACK_HIGH_VINE, 0, 0);
            else
                sprite_set_action(obj, MOM_PIRANHA_TAKES_BACK_LOW_VINE, 0, 0);
            obj->state = mom_piranha_lash_go_home;
        }
    }
}

void mom_piranha_lash_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MOM_PIRANHA_WALKS_HOME, 0, 0);
        MOVE_HOME(obj, 0x180);
        obj->timer = 0xA;
        obj->state = mom_piranha_lash_walk_home;
    }
}

s32 mom_piranha_lash_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    effect_spawn_at(EFFECT_LASH_HITS, BASE_PX(partner), obj);
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    if (obj->targetX == 0)
        obj->state = mom_piranha_lash_swing_back;
    else
        obj->state = mom_piranha_lash_repeat;
    return 0;
}

void mom_piranha_lash_walk_home(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->timer = 0xA;
        effect_spawn_at(EFFECT_MOM_PIRANHA_DUST_HOME, BASE_PX(obj), obj);
    }
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, MOM_PIRANHA_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void mom_piranha_lash_swing_back(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.turn.side == LASH_FROM_ABOVE)
        {
            sprite_set_action(obj, MOM_PIRANHA_STOPS_VINE_LOW, 0, 0);
            sprite_set_action(obj->child, MOM_PIRANHA_STOPS_VINE_LOW, 0, 0);
        }
        else
        {
            sprite_set_action(obj, MOM_PIRANHA_STOPS_VINE_HIGH, 0, 0);
            sprite_set_action(obj->child, MOM_PIRANHA_STOPS_VINE_HIGH, 0, 0);
        }
        obj->timer = 8;
        obj->state = mom_piranha_lash_second;
    }
}

void mom_piranha_lash_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.turn.side == LASH_FROM_ABOVE)
            sprite_set_action(obj, MOM_PIRANHA_HOLDS_VINE_HIGH, 0, 0);
        else
            sprite_set_action(obj, MOM_PIRANHA_HOLDS_VINE_LOW, 0, 0);
        obj->timer = 8;
        obj->state = mom_piranha_lash_first;
    }
}

s32 mom_fireball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;
    obj->state = mom_fireball_fly_back;
    return CONTACT_PARRIED;
}

/* Bursts and hurts both heroes. */
s32 mom_fireball_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    struct Actor *mario;
    struct Actor *luigi;

    effect_spawn_at(EFFECT_MOM_FIREBALL_BURSTS, HOME_PX(obj->target->part), obj);
    play_sound(SE_BLAST, -1);
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->mode.side == SIDE_HERO)
        enemy_attack_hit(obj, mario, FACE_UNKNOWN);
    if (luigi->mode.side == SIDE_HERO)
        enemy_attack_hit(obj, luigi, FACE_UNKNOWN);
    obj->state = NULL;
    actor_release(obj);
    return 0;
}

void mom_fireball_enemies_wait(struct Actor *obj)
{
    s32 i;

    if (--obj->targetX <= 0)
    {
        for (i = 0; i < SLOT_MARIO; i++)
        {
            struct Actor *enemy = &gWorld->slots[i]->body;

            if (enemy->mode.side == SIDE_ENEMY)
            {
                if (enemy->part->hp != 0)
                    sprite_set_action(enemy, ENEMY_STANDS, 0, 0);
                else
                    enemy_defeat(enemy);
            }
        }
        obj->state = NULL;
        actor_release(obj);
    }
}

void mom_fireball_gone(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_release(obj);
}

void mom_fireball_top(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 8;
        obj->state = mom_fireball_fall;
    }
}

void mom_piranha_fireball_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MOM_PIRANHA_STANDS, 0, 0);
        obj->state = NULL;
    }
}

/* The same with the vine from below. */
u32 mom_piranha_lash_other_hand(struct Actor *obj)
{
    obj->work.turn.side = LASH_FROM_BELOW;
    obj->state = mom_piranha_lash_approach;
    return 1;
}

/* turn.time, the argument, is how often it lashes there and back. */
u32 mom_piranha_lash(struct Actor *obj)
{
    obj->work.turn.side = LASH_FROM_ABOVE;
    obj->state = mom_piranha_lash_approach;
    return 1;
}

u32 mom_piranha_fireball(struct Actor *obj)
{
    obj->state = mom_piranha_fireball_start;
    return 1;
}

void mom_piranha_lash_approach(struct Actor *obj)
{
    sprite_set_action(obj, MOM_PIRANHA_WALKS, 0, 0);
    MOVE_TO(obj, obj->baseX - PIXELS(72), obj->baseY, obj->baseZ, 0x180);
    obj->timer = 0xA;
    play_sound(SE_ENEMY_CHARGE, -1);
    obj->state = mom_piranha_lash_walk;
}

void mom_piranha_fireball_start(struct Actor *obj)
{
    sprite_set_action(obj, MOM_PIRANHA_OPENS_MOUTH, 0, 0);
    obj->state = mom_piranha_fireball_inhale;
}

void mom_piranha_fireball_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MOM_PIRANHA_GATHERS_FIRE, 0, 0);
        play_sound(SE_ENERGY_CHARGE, -1);
        effect_spawn_at(EFFECT_MOM_PIRANHA_GATHERS_FIRE, BASE_PX(obj), obj);
        obj->state = mom_piranha_fireball_spit;
    }
}
