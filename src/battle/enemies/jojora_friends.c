/* Attacks of Jojora's friends Chucklissa, Hoohoolia, Oholina and Teeheena (a hug, and a roll that carries the
 * hero away) and of Jojora, who freezes the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/jojora_friends.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

#define SPRITE_SISTER_0 0x4112 /* by sister.look; the other half of her hangs on the child */
#define SPRITE_SISTER_0_HALF 0x4113
#define SPRITE_SISTER_1 0x4114
#define SPRITE_SISTER_1_HALF 0x4115

#define SE_FREEZE_WALK 0x99

#define EFFECT_SISTER_BUMP 0x1FCF

/* Both halves of a sister */
#define SISTER_ACTION(obj, action)                     \
    {                                                  \
        sprite_set_action(obj, action, 0, 0);          \
        sprite_set_action((obj)->child, action, 0, 0); \
    }

void sister_hug_step_back(struct Actor *obj)
{
    gEffectFollower = NULL;
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    SISTER_ACTION(obj, 3);
    WALK_TO(obj, obj->baseX + PIXELS(16), obj->baseY, obj->baseZ, 0x100);
    obj->state = sister_hug_wait;
}

void sister_hug_approach(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        SISTER_ACTION(obj, 4);
        WALK_TO(obj, obj->target->part->homeX + PIXELS(104), obj->target->part->homeY, obj->baseZ, 0x100);
        play_sound(SE_ENEMY_CHARGE, -1);
        obj->state = sister_hug_arrive;
    }
}

void sister_hug_leap(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        SISTER_ACTION(obj, 7);
        obj->touchFlags.hitOnce = 1;
        obj->touchFlags.skipHurt = 1;
        obj->onEnd = actor_end_attack;
        gEffectFollower = actor_spawn_hitbox(obj, 0x178E);
        obj->handlers[CONTACT_BODY] = sister_hug_touch;
        obj->work.sister.caught = 0;
        WALK_TO(obj, obj->target->part->homeX + PIXELS(24), obj->target->part->homeY, obj->baseZ, 0x199);
        obj->state = sister_hug_reach;
    }
}

/* The hero ends up between the sister's two halves. */
void sister_hug_reach(struct Actor *obj)
{
    gEffectFollower->posX = obj->posX;
    gEffectFollower->posY = obj->posY;
    gEffectFollower->posZ = obj->posZ;
    obj->drawDepth = obj->target->drawDepth - 1;
    obj->child->drawDepth = obj->target->drawDepth + 5;
    if (obj->motionLeft == 0)
    {
        obj->drawDepth = obj->target->drawDepth;
        obj->child->drawDepth = obj->target->drawDepth + 1;
        obj->state = sister_hug_grab;
    }
}

/* Both halves show the pictures of the hero she holds; those of the other half are in the next set. */
#define SISTER_ACTION_SET(obj, set)                       \
    {                                                     \
        sprite_set_action((obj)->child, 0, (set) + 1, 0); \
        sprite_set_action(obj, 0, set, 0);                \
    }

/* The picture has the hero in it: one set for each look of the sister, and again for a poisoned hero. */
#define SISTER_SHOW_CAUGHT(obj, poisoned, set)     \
    {                                              \
        if ((obj)->work.sister.look == 0)          \
        {                                          \
            if (poisoned != 0)                     \
            {                                      \
                SISTER_ACTION_SET(obj, (set) + 8); \
            }                                      \
            else                                   \
            {                                      \
                SISTER_ACTION_SET(obj, set);       \
            }                                      \
        }                                          \
        else if (poisoned != 0)                    \
        {                                          \
            SISTER_ACTION_SET(obj, (set) + 12);    \
        }                                          \
        else                                       \
        {                                          \
            SISTER_ACTION_SET(obj, (set) + 4);     \
        }                                          \
    }

/* While she holds the hero, one picture for both of them: by hero, sister and state of health. */
void sister_hug_grab(struct Actor *obj)
{
    struct Actor *target;
    u32 poisoned;

    if (obj->work.sister.caught == 0)
    {
        SISTER_ACTION(obj, 9);
        WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x300);
        obj->state = sister_hug_home;
        return;
    }
    if (obj->target->onEnd != NULL)
        obj->target->onEnd(obj->target);
    target = obj->target;
    target->state = hero_held_wait;
    poisoned = (target->part->status & STATUS_POISONED) != 0;
    sprite_hide(target->sprite);
    if (obj->work.sister.hero == 0)
    {
        SISTER_SHOW_CAUGHT(obj, poisoned, 0x4116);
        effect_spawn_at(0x1F5B, BASE_PX(obj), obj);
    }
    else
    {
        SISTER_SHOW_CAUGHT(obj, poisoned, 0x4118);
        effect_spawn_at(0x1F74, BASE_PX(obj), obj);
    }
    play_sound(SE_TAKE_HOLD, -1);
    obj->state = sister_hug_release;
}

void sister_hug_release(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_show(obj->target->sprite);
        obj->target->state = NULL;
        enemy_attack_hit(obj, obj->target, 0xFF);
        if (obj->work.sister.look == 0)
        {
            sprite_set_action(obj, 0, SPRITE_SISTER_0, 0);
            sprite_set_action(obj->child, 0, SPRITE_SISTER_0_HALF, 0);
            SISTER_ACTION(obj, 9);
        }
        else
        {
            sprite_set_action(obj, 0, SPRITE_SISTER_1, 0);
            sprite_set_action(obj->child, 0, SPRITE_SISTER_1_HALF, 0);
            SISTER_ACTION(obj, 9);
        }
        WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x300);
        obj->state = sister_hug_home;
    }
}

void sister_roll_start(struct Actor *obj)
{
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth;
    obj->child->drawDepth = obj->target->drawDepth + 1;
    if (obj->work.sister.hero == 0)
    {
        SISTER_ACTION(obj, 0xA);
        effect_spawn_at(0x1F8D, BASE_PX(obj), obj);
    }
    else
    {
        SISTER_ACTION(obj, 0xB);
        effect_spawn_at(0x1F95, BASE_PX(obj), obj);
    }
    play_sound(SE_WIND_UP, -1);
    obj->state = sister_roll_walk_off;
}

static inline u16 sister_ball_sprite(struct Actor *obj)
{
    if (obj->work.sister.hero == 0)
    {
        if (obj->work.sister.look == 0)
            return 0x4126;
        return 0x4128;
    }
    if (obj->work.sister.look == 0)
        return 0x4127;
    return 0x4129;
}

/* u.dx keeps the shadow for sister_roll_toss_hero. */
void sister_roll_launch(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_hide(obj->child->sprite);
        obj->child->flags.attached = 0;
        sprite_set_action(obj, 0, sister_ball_sprite(obj), 0);
        obj->posY = obj->target->part->homeY;
        obj->posZ += PIXELS(48);
        obj->dh = 0;
        obj->targetZ = PIXELS(3);
        obj->u.dx = obj->showFlags.shadow;
        obj->flags.noShadow = 0;
        obj->showFlags.shadow = 3;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = sister_roll_touch;
        obj->handlers[CONTACT_HAMMER] = sister_roll_hit_by_hammer;
        obj->state = sister_roll_fall;
    }
}

void sister_roll_fall(struct Actor *obj)
{
    obj->posX -= PIXELS(3);
    obj->posZ += obj->targetZ;
    obj->targetZ -= 0x33;
    obj->sprite->rotation += 0x100;
    if (obj->posZ <= PIXELS(48))
    {
        play_sound(SE_THUD, -1);
        play_sound(SE_ENEMY_CHARGE, -1);
        effect_spawn_at(0x1FC7, BASE_PX(obj), obj);
        obj->posZ = PIXELS(48);
        obj->timer = 10;
        obj->state = sister_roll_run;
    }
}

/* Takes the hero along to the left edge. */
void sister_roll_run(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(0x1FDC, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ) - 0x30,
                        obj);
        obj->timer = 10;
    }
    obj->drawDepth = obj->target->drawDepth + 5;
    obj->posX -= PIXELS(3);
    obj->sprite->rotation += 0x100;
    if (obj->target->state == hero_held_wait)
        obj->target->posX -= PIXELS(3);
    if (TO_PIXELS(obj->posX) <= -0x40)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        play_sound(SE_BLAST, -1);
        effect_spawn_at(EFFECT_SISTER_BUMP, 0, TO_PIXELS(obj->child->child->baseY),
                        TO_PIXELS(obj->child->child->baseZ) - 0x30, obj);
        obj->state = sister_roll_toss_hero;
    }
}

/* The hero flies back from there; targetZ keeps sister.look, as the arc takes its place. */
void sister_roll_toss_hero(struct Actor *obj)
{
    obj->showFlags.shadow = obj->u.dx;
    obj->flags.noShadow = 0;
    contact_list_remove(obj);
    obj->targetZ = obj->work.sister.look;
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->u.dx = TO_PIXELS(obj->target->posX);
    obj->dy = TO_PIXELS(obj->target->posY);
    obj->dh = TO_PIXELS(obj->target->posZ);
    START_ARC(obj, 0x3000, 0x380);
    obj->timer = 0;
    obj->state = sister_roll_hero_fly;
}

void sister_roll_hero_fly(struct Actor *obj)
{
    struct Actor *owner = obj->target;
    s32 fromApex;
    s32 drop;
    s32 apexH;

    ARC_MOVE(obj, owner);
    fromApex = obj->timer - obj->work.arc.frames / 2;
    drop = (fromApex * fromApex) * obj->work.arc.curve;
    apexH = PIXELS(obj->dh) + PIXELS(48);
    owner->posZ = drop + apexH;
    obj->timer++;
    if (obj->timer >= obj->work.arc.frames / 2)
    {
        struct Actor *carried = obj->target;

        if (carried->posZ <= 0)
        {
            /* landed */
            carried->posZ = carried->part->homeZ;
            obj->work.sister.look = obj->targetZ;
            carried->state = NULL;
            enemy_attack_hit(obj, carried, 0xFF);
            sprite_show(obj->child->sprite);
            if (obj->work.sister.look == 0)
            {
                sprite_set_action(obj, 0, SPRITE_SISTER_0, 0);
                SISTER_ACTION(obj, 0xE);
            }
            else
            {
                sprite_set_action(obj, 0, SPRITE_SISTER_1, 0);
                SISTER_ACTION(obj, 0xE);
            }
            obj->sprite->rotation = 0;
            obj->posX = PIXELS(300);
            obj->posY = obj->part->homeY;
            obj->posZ = obj->part->homeZ;
            obj->child->posX = PIXELS(300);
            obj->child->posY = obj->posY;
            obj->child->posZ = obj->posZ;
            obj->child->flags.attached = 1;
            obj->drawGroup = obj->target->drawGroup;
            obj->child->drawGroup = obj->target->drawGroup;
            obj->drawDepth = obj->target->drawDepth;
            obj->child->drawDepth = obj->target->drawDepth + 1;
            WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x180);
            obj->state = sister_roll_walk_home;
        }
    }
}

void sister_roll_fly_back(struct Actor *obj)
{
    s32 h;
    s32 peakH;

    ARC_MOVE(obj, obj);
    h = ((obj->timer - obj->work.arc.frames / 2) * (obj->timer - obj->work.arc.frames / 2)) *
        obj->work.arc.curve;
    peakH = PIXELS(obj->dh) + PIXELS(40);
    h += peakH;
    obj->posZ = h;
    obj->child->posX = obj->posX;
    obj->child->posY = obj->posY;
    obj->child->posZ = obj->posZ;
    obj->timer++;
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
        obj->state = enemy_go_home_when_there;
}

void sister_roll_knocked_back(struct Actor *obj)
{
    effect_spawn_at(EFFECT_SISTER_BUMP, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                    TO_PIXELS(obj->baseZ) - 0x30, obj);
    sprite_show(obj->child->sprite);
    obj->child->flags.attached = 1;
    if (obj->work.sister.look == 0)
    {
        sprite_set_action(obj, 0, SPRITE_SISTER_0, 0);
        SISTER_ACTION(obj, 1);
    }
    else
    {
        sprite_set_action(obj, 0, SPRITE_SISTER_1, 0);
        SISTER_ACTION(obj, 1);
    }
    obj->sprite->rotation = 0;
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth;
    obj->child->drawDepth = obj->target->drawDepth + 1;
    obj->posZ -= PIXELS(48);
    if (obj->posZ < 0)
        obj->posZ = 0;

    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;

    ARC_FROM_POS(obj);
    START_ARC(obj, 0x2800, 0x280);
    obj->timer = 0;
    obj->state = sister_roll_fly_back;
}

void jojora_freeze_approach(struct Actor *obj)
{
    obj->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth - 5;
    sprite_set_action(obj, 3, 0, 0);
    WALK_TO(obj, obj->target->part->homeX + PIXELS(24), obj->target->part->homeY, obj->baseZ, 0x199);
    play_sound(SE_FREEZE_WALK, -1);
    obj->state = jojora_freeze_arrive;
}

void jojora_freeze_strike(struct Actor *obj)
{
    struct Actor *companion;

    if (obj->sprite->flags.animDone)
    {
        if (--obj->timer > 0)
            return;
        contact_list_remove(obj);
        if (obj->target->onEnd != NULL)
            obj->target->onEnd(obj->target);
        obj->target->state = hero_held_wait;
        sprite_set_action(obj, 6, 0, 0);
        effect_spawn_at(0x1EC0, HOME_PX(obj->target->part), obj);
        companion = actor_spawn(obj->part, 0x4111, HOME_PX(obj->target->part), obj->sprite->oam.flipX, 1);
        obj->child = companion;
        companion->drawGroup = obj->drawGroup;
        companion->drawDepth = obj->drawDepth;
        companion->flags.noShadow = 1;
        companion->state = jojora_ice_end;
        pass_hit_flags(companion, obj);
        companion->onEnd = actor_end_attack;
        share_attack(companion, obj);
        gEffectFollower = actor_spawn_hitbox(companion, 0x173E);
        companion->handlers[CONTACT_HAMMER] = NULL;
        WALK_TO(obj, obj->target->part->homeX + PIXELS(64), obj->target->part->homeY, obj->baseZ, 0x199);
        play_sound(0x98, -1);
        obj->state = jojora_freeze_end;
    }
}

void jojora_ice_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_release(obj);
}

void jojora_freeze_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->target->state = NULL;
        sprite_set_action(obj, 7, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void jojora_freeze_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_FREEZE_WALK);
        sprite_set_action(obj, 4, 0, 0);
        contact_list_add_enemy(obj);
        play_sound(SE_CAST, -1);
        obj->state = jojora_freeze_wind_up;
    }
}

s32 sister_roll_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 missed = hammer_contact_check(obj, partner, kind);

    if (missed != 0)
        return missed;
    obj->state = sister_roll_knocked_back;
    sound_stop_song(SE_ENEMY_CHARGE);
    play_sound(SE_BLAST, -1);
    return 0;
}

s32 sister_roll_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    void (*callback)(struct Actor *) = obj->target->onEnd;

    if (callback != NULL)
        callback(obj->target);
    obj->target->state = hero_held_wait;
    obj->state = sister_roll_run;
    return 0;
}

void sister_roll_walk_off(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        SISTER_ACTION(obj, 0xC);
        WALK_TO(obj, obj->baseX + PIXELS(128), obj->baseY, obj->baseZ, 0x200);
        play_sound(SE_ENEMY_CHARGE, -1);
        obj->state = sister_roll_curl_up;
    }
}

s32 sister_hug_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    obj->work.sister.caught = 1;
    obj->motionLeft = 0;
    obj->state = sister_hug_reach;
    return 0;
}

void sister_roll_walk_home(struct Actor *obj)
{
    struct Actor *child = obj->child;

    child->posX = obj->posX;
    child->posY = obj->posY;
    child->posZ = obj->posZ;
    if (obj->motionLeft == 0)
    {
        obj->state = NULL;
        child->state = NULL;
    }
}

void sister_hug_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = NULL;
        obj->child->state = NULL;
    }
}

/* State of a hero whose picture the enemy has taken over. */
void hero_held_wait(struct Actor *obj)
{
}

void sister_hug_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        SISTER_ACTION(obj, 5);
        obj->state = sister_hug_wind_up;
    }
}

void sister_hug_wait(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        obj->state = sister_hug_approach;
    }
}

/* No script starts this one. */
u32 jojora_taunt(struct Actor *obj)
{
    obj->state = jojora_taunt_walk;
    return 1;
}

u32 jojora_freeze(struct Actor *obj)
{
    obj->state = jojora_freeze_approach;
    return 1;
}

u32 sister_roll(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.sister.hero, obj);
    obj->state = sister_roll_start;
    return 1;
}

u32 sister_hug(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.sister.hero, obj);
    obj->state = sister_hug_step_back;
    return 1;
}

void sister_init_look_1(struct Actor *obj)
{
    obj->onHit = sister_add_half_1;
}

void sister_init_look_0(struct Actor *obj)
{
    obj->onHit = sister_add_half_0;
}

void jojora_taunt_walk(struct Actor *obj)
{
    sprite_set_action(obj, 8, 0, 0);
    WALK_TO(obj, obj->target->part->homeX + PIXELS(56), obj->target->part->homeY, obj->baseZ, 0x180);
    obj->state = jojora_taunt_arrive;
}

void jojora_freeze_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->timer = 0xA;
        obj->state = jojora_freeze_strike;
    }
}

void sister_roll_curl_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        SISTER_ACTION(obj, 0xD);
        sound_stop_song(SE_ENEMY_CHARGE);
        play_sound(SE_QUAKE, -1);
        effect_spawn_at(0x1FA6, BASE_PX(obj), obj);
        obj->state = sister_roll_launch;
    }
}

void sister_hug_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        SISTER_ACTION(obj, 6);
        obj->timer = 4;
        obj->state = sister_hug_leap;
    }
}

static inline void sister_add_half(struct Actor *obj, u32 sprite)
{
    struct Actor *child;

    child = actor_spawn_child(obj, sprite, NULL);
    child->flags.noShadow = 1;
    child->flags.attached = 1;
    child->drawDepth = obj->drawDepth + 1;
    sprite_set_action(obj, 0, 0, 0);
    obj->state = NULL;
}

void sister_add_half_1(struct Actor *obj)
{
    sister_add_half(obj, SPRITE_SISTER_1_HALF);
}

/* A sister consists of two pictures, so that she can hold a hero between them. */
void sister_add_half_0(struct Actor *obj)
{
    sister_add_half(obj, SPRITE_SISTER_0_HALF);
}

void jojora_taunt_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        effect_spawn_at(EFFECT_JOJORA_INHALES, BASE_PX(obj), obj);
        obj->state = jojora_taunt_wait;
    }
}

void jojora_taunt_wait(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->timer = 0x3C;
        obj->state = jojora_taunt_end;
    }
}

void jojora_taunt_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}
