#ifndef GUARD_BATTLE_BROS_HERO_MOVES_H
#define GUARD_BATTLE_BROS_HERO_MOVES_H

#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "system/ram_routines.h"
#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"

/* The last steps of a hero's action. They are macros because the compiler orders the arguments of the calls
 * differently in inline functions. */

/* Starts an action of a picture (0: the picture stays): as the picture says, from a frame on, once holding
 * the last frame, or over and over */
#define ACTOR_PLAY(actor, action, picture) sprite_set_action(actor, action, picture, 0)
#define ACTOR_PLAY_FROM(actor, action, picture, frame) sprite_set_action(actor, action, picture, frame)
#define ACTOR_PLAY_ONCE(actor, action, picture)            \
    {                                                      \
        sprite_set_action(actor, action, picture, 0);      \
        (actor)->sprite->flags.bits.mode = ANIM_HOLD_LAST; \
    }
#define ACTOR_PLAY_LOOP(actor, action, picture)       \
    {                                                 \
        sprite_set_action(actor, action, picture, 0); \
        (actor)->sprite->flags.bits.mode = ANIM_LOOP; \
    }

/* Bends the path the actor has just got (path_set_end) into a jump that rises to `height` pixels */
#define SET_JUMP_ARC(actor, height, speed) \
    {                                      \
        u16 peak = height;                 \
                                           \
        (actor)->arcHeight = peak;         \
        path_set_jump_speed(actor, speed); \
    }

/* An effect at the point others aim at */
#define SPAWN_EFFECT_ON(effect, actor)                    \
    {                                                     \
        s32 aimX = AIM_X(actor);                          \
        s32 aimY = AIM_Y(actor);                          \
        s32 aimZ = AIM_Z(actor);                          \
                                                          \
        effect_spawn_at(effect, aimX, aimY, aimZ, actor); \
    }

/* The same at the height z, dx pixels to the right */
#define SPAWN_EFFECT_AT(effect, actor, dx, z)          \
    {                                                  \
        s32 aimX = AIM_X(actor) + (dx);                \
        s32 aimY = AIM_Y(actor);                       \
                                                       \
        effect_spawn_at(effect, aimX, aimY, z, actor); \
    }

/* Both for a hit, as long as the target is still standing */
#define SPAWN_HIT_EFFECT(effect, target)                                        \
    {                                                                           \
        if ((target)->part->hp > 0 || (target)->part->battleFlags.bits.staysUp) \
            SPAWN_EFFECT_ON(effect, target);                                    \
    }

#define SPAWN_HIT_EFFECT_AT(effect, target, dx, z)                              \
    {                                                                           \
        if ((target)->part->hp > 0 || (target)->part->battleFlags.bits.staysUp) \
            SPAWN_EFFECT_AT(effect, target, dx, z);                             \
    }

/* Bends the path the actor has just got (path_set_end) into a jump onto the target's top. The jump rises
 * `rise` pixels above a target without any height, and the less above it the higher the target is. */
#define JUMP_ON_TOP(actor, target, rise, speed)               \
    {                                                         \
        s32 top;                                              \
                                                              \
        if ((target) == &(target)->part->body)                \
            top = (target)->ofsZ;                             \
        else                                                  \
        {                                                     \
            actor_load_touch_box(target, 0);                  \
            top = (target)->boxMaxZ;                          \
        }                                                     \
        top += (target)->baseZ / 0x100;                       \
        top += DIV((rise) * (rise), (rise) + top * top / 64); \
        (actor)->arcHeight = top;                             \
        path_set_jump_speed(actor, speed);                    \
    }

/* What a hero does as long as it is in play */
#define HERO_PLAY_ONCE(hero, action, picture)       \
    {                                               \
        if (ACTOR_ACTIVE(hero))                     \
            ACTOR_PLAY_ONCE(hero, action, picture); \
    }
#define HERO_PLAY_LOOP(hero, action, picture)       \
    {                                               \
        if (ACTOR_ACTIVE(hero))                     \
            ACTOR_PLAY_LOOP(hero, action, picture); \
    }
#define HERO_START_PATH(hero, frames) \
    {                                 \
        if (ACTOR_ACTIVE(hero))       \
            START_PATH(hero, frames); \
    }

/* Starts an action of the hero's own sprite */
#define HERO_SET_ACTION(body, action)                         \
    {                                                         \
        if ((body)->part->id == PART_ID_MARIO)                \
            sprite_set_action(body, action, SPRITE_MARIO, 0); \
        else                                                  \
            sprite_set_action(body, action, SPRITE_LUIGI, 0); \
    }

/* One of them, once, as long as the hero is in play */
#define HERO_ACT_ONCE(hero, action)                           \
    {                                                         \
        if (ACTOR_ACTIVE(hero))                               \
        {                                                     \
            HERO_SET_ACTION(hero, action);                    \
            (hero)->sprite->flags.bits.mode = ANIM_HOLD_LAST; \
        }                                                     \
    }

/* The hero stands at rest */
#define HERO_SET_REST(body)                                            \
    {                                                                  \
        if ((body)->part->id == PART_ID_MARIO)                         \
            sprite_set_action(body, HERO_STAND, SPRITE_MARIO_REST, 0); \
        else                                                           \
            sprite_set_action(body, HERO_STAND, SPRITE_LUIGI_REST, 0); \
    }

/* Sends the hero back to its place in the line-up */
#define HERO_WALK_HOME(body, speed)            \
    {                                          \
        struct ActorPart *home = (body)->part; \
        path_set_end(body, HOME_PX(home), -1); \
        path_set_speed(body, speed);           \
    }

#define HERO_GO_HOME(body, speed)        \
    {                                    \
        if (ACTOR_ACTIVE(body))          \
            HERO_WALK_HOME(body, speed); \
    }

/* The hero stops where it is and looks at the enemies */
#define HERO_STAND(body)                                 \
    {                                                    \
        if (ACTOR_ACTIVE(body))                          \
        {                                                \
            sprite_set_action(body, 0, -1, 0);           \
            (body)->sprite->oam.bits.flipX = 0;          \
            (body)->sprite->flags.bits.mode = ANIM_LOOP; \
        }                                                \
    }

/* Gives the hero its resting pose, turned the way it is going */
#define HERO_REST_POSE(body)                                   \
    {                                                          \
        HERO_SET_REST(body);                                   \
        (body)->sprite->oam.bits.flipX = PATH_GOES_LEFT(body); \
        (body)->sprite->flags.bits.mode = ANIM_LOOP;           \
    }

#define HERO_REST(hero)           \
    {                             \
        if (ACTOR_ACTIVE(hero))   \
            HERO_REST_POSE(hero); \
    }

/* Ends the hero's action once its last move is over */
#define HERO_END_ACTION(body)   \
    {                           \
        (body)->state = NULL;   \
        hero_finish_walk(body); \
    }

#define HERO_END(body)             \
    {                              \
        if (ACTOR_ACTIVE(body))    \
            HERO_END_ACTION(body); \
    }

/* The hero (if it is in play) takes its resting pose and ends its action */
#define HERO_REST_AND_END(body)    \
    {                              \
        if (ACTOR_ACTIVE(body))    \
            HERO_REST_POSE(body);  \
        if (ACTOR_ACTIVE(body))    \
            HERO_END_ACTION(body); \
    }

/* The hero (if it is in play) goes back to its place and ends its action */
#define HERO_RETURN_HOME(body, speed) \
    {                                 \
        HERO_GO_HOME(body, speed);    \
        HERO_REST_AND_END(body);      \
    }

/* The same with one jump; the hero lands there (hero_crouch_and_jump) after the attack is over */
#define HERO_JUMP_HOME(body)                                         \
    {                                                                \
        if (ACTOR_ACTIVE(body))                                      \
        {                                                            \
            path_set_end(body, HOME_PX((body)->part), -1);           \
            SET_JUMP_ARC(body, (body)->baseZ / 0x100 + 0x28, 0x7CC); \
        }                                                            \
        if (ACTOR_ACTIVE(body))                                      \
        {                                                            \
            (body)->state = NULL;                                    \
            hero_crouch_and_jump(body);                              \
        }                                                            \
    }

/* The same with a jump of any height and speed; `land` ends the action (hero_jump, hero_crouch_and_jump) */
#define HERO_JUMP_HOME_BY(body, height, speed, land)       \
    {                                                      \
        if (ACTOR_ACTIVE(body))                            \
        {                                                  \
            path_set_end(body, HOME_PX((body)->part), -1); \
            SET_JUMP_ARC(body, height, speed);             \
        }                                                  \
        if (ACTOR_ACTIVE(body))                            \
        {                                                  \
            (body)->state = NULL;                          \
            land(body);                                    \
        }                                                  \
    }

/* What the actor's next hit does if it inflicts a status: how likely in percent, and how strong (8.8) */
#define SET_HIT_STATUS(actor, percent, amount)     \
    {                                              \
        (actor)->statusArg.bits.value = (percent); \
        (actor)->statusExtra = (amount);           \
    }

/* Both bros' way home at the end of an attack */
#define BROS_RETURN_HOME(mario, luigi, speed) \
    HERO_RETURN_HOME(mario, speed);           \
    HERO_RETURN_HOME(luigi, speed)

/* Somebody who was pressed flat grows back, by `step` of 0x100 each frame. */
#define SPRING_BACK(actor, step)             \
    if ((actor)->sprite->scaleY <= 0xFF)     \
    {                                        \
        (actor)->sprite->scaleY += step;     \
        if ((actor)->sprite->scaleY > 0x100) \
            (actor)->sprite->scaleY = 0x100; \
    }

/* The way to a place near the bro's own one in the battle */
#define AIM_NEAR_HOME(bro, dx, dy)                                                                          \
    {                                                                                                       \
        struct ActorPart *part = (bro)->part;                                                               \
                                                                                                            \
        path_set_end(bro, part->homeX / 0x100 + (dx), part->homeY / 0x100 + (dy), part->homeZ / 0x100, -1); \
    }

/* Puts an actor where another one is. */
#define PUT_AT_ACTOR(actor, other) \
    (actor)->posX = (other)->posX; \
    (actor)->posY = (other)->posY; \
    (actor)->posZ = (other)->posZ

/* The actor strikes its target (hits: HIT_ flags). Returns 1 when it gets hurt itself, by spikes or fire. */
static inline s32 hit_target(struct Actor *actor, struct Actor *target, u32 hits)
{
    SET_HIT_STATUS(actor, 0, 0x100);
    return bro_attack_hit(actor, target, 0, 0, hits);
}

/* The same when what comes of it does not matter to the attack */
#define HIT_TARGET(actor, target, hits)            \
    {                                              \
        SET_HIT_STATUS(actor, 0, 0x100);           \
        bro_attack_hit(actor, target, 0, 0, hits); \
        (actor)->count++;                          \
    }

/* Heavy or light gravity (Red and Green Peppers) changes how fast a solo attack goes, in percent */
#define SET_SPEED_BY_WEIGHT(hero, heavy, light)               \
    {                                                         \
        if ((hero)->part->status & STATUS_HEAVY)              \
        {                                                     \
            (hero)->motionSpeed = (heavy) * 0x100 / 100;      \
            (hero)->sprite->animSpeed = (heavy) * 0x10 / 100; \
        }                                                     \
        if ((hero)->part->status & STATUS_LIGHT)              \
        {                                                     \
            (hero)->motionSpeed = (light) * 0x100 / 100;      \
            (hero)->sprite->animSpeed = (light) * 0x10 / 100; \
        }                                                     \
    }

#endif /* GUARD_BATTLE_BROS_HERO_MOVES_H */
