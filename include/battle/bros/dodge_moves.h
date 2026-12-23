#ifndef GUARD_BATTLE_BROS_DODGE_MOVES_H
#define GUARD_BATTLE_BROS_DODGE_MOVES_H

#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_sprites.h"
#include "battle/bros/dodge.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "battle/bros/hero_moves.h"
#include "math/motion.h"
#include "struct/battle_sound.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/world.h"

/* The steps of the dodges (dodge.c), shared by all their forms. `bro` is the actor of the bro; PLAY is
 * one of ACTOR_PLAY, ACTOR_PLAY_ONCE and ACTOR_PLAY_LOOP. */

/* Actions of the pictures with a hammer */
enum HammerPose
{
    HAMMER_POSE_RAISE = 0,
    HAMMER_POSE_UP = 1,
    HAMMER_POSE_SWING = 2,
    HAMMER_POSE_REST = 3, /* after the swing */
    HAMMER_POSE_DOWN = 4, /* puts it away */
    HAMMER_POSE_DROP = 5, /* it got too heavy */
    HAMMER_POSE_WAIT = 6  /* carrying the other bro: staggers before the swing */
};

/* Start speed of the swing, in 256ths of a degree per frame */
#define MARIO_SWING_SPEED -460
#define LUIGI_SWING_SPEED (10 << 8)

/* The jump as an attack: its hit data and strength */
#define DODGE_JUMP_SETUP(bro, attacks, party)      \
    {                                              \
        struct BroStats *stats;                    \
                                                   \
        bro->attack = attacks;                     \
        stats = &gParty->bros[party];              \
        bro->touchFlags.bits.hitOnce = 0;          \
        bro->touchFlags.bits.skipHurt = 0;         \
        bro->part->damageScale = stats->jumpScale; \
    }

/* Crouches for a fixed time before the jump */
#define DODGE_WIND_UP_FOR(bro, picture, speed, frames, windUpState) \
    {                                                               \
        sprite_set_action(bro, HERO_WIND_UP, picture, 0);           \
        bro->sprite->animSpeed = speed;                             \
        bro->work.swing.wait = frames;                              \
        bro->state = windUpState;                                   \
    }

/* With the other bro on the back it takes a random time until the jump starts. */
#define DODGE_PAUSE(bro, picture, frames, windUpState, takeOffState) \
    {                                                                \
        s32 wait = frames;                                           \
                                                                     \
        if (wait != 0)                                               \
        {                                                            \
            ACTOR_PLAY_LOOP(bro, HERO_WIND_UP, picture);             \
            bro->work.swing.wait = wait;                             \
            bro->state = windUpState;                                \
        }                                                            \
        else                                                         \
        {                                                            \
            bro->state = takeOffState;                               \
        }                                                            \
    }

/* Jumps off with the speed `dh`. */
#define DODGE_TAKE_OFF(bro, gravity, picture, riseState) \
    {                                                    \
        play_sound(SE_BRO_JUMP, -1);                     \
        bro->dhStep = -(gravity);                        \
        ACTOR_PLAY_ONCE(bro, HERO_JUMP, picture);        \
        bro->state = riseState;                          \
    }

/* Jumps off so that the bro rises to `height` pixels */
#define DODGE_TAKE_OFF_TO(bro, height, gravity, picture, riseState) \
    {                                                               \
        play_sound(SE_BRO_JUMP, -1);                                \
        bro->dh = jump_speed((height) << 8, gravity);               \
        bro->dhStep = -(gravity);                                   \
        ACTOR_PLAY_ONCE(bro, HERO_JUMP, picture);                   \
        bro->state = riseState;                                     \
    }

/* On the way up; from the top on the bro stomps on what it touches. */
#define DODGE_RISE(bro, picture, fallState)                  \
    {                                                        \
        bro->dh += bro->dhStep;                              \
        bro->posZ = bro->baseZ + bro->dh;                    \
        if (bro->dh <= 0)                                    \
        {                                                    \
            bro->state = fallState;                          \
            if (dodge_jump_try_float(bro) == 0)              \
            {                                                \
                ACTOR_PLAY_ONCE(bro, HERO_FALL, picture);    \
                bro->touchFlags.bits.contact = CONTACT_JUMP; \
            }                                                \
        }                                                    \
    }

/* A step of the jumps that fall slower while the button is held (not used) */
#define FLOAT_JUMP_MOVE(bro, button, gravity)                                    \
    {                                                                            \
        bro->dh += bro->dhStep;                                                  \
        bro->posZ = bro->baseZ + bro->dh;                                        \
        if (gSys.keys[1].held & button)                                          \
            bro->dhStep = bro->dhStep + ((-(gravity) - bro->dhStep) * 10) / 256; \
        else                                                                     \
            bro->dhStep = -(gravity);                                            \
    }

/* On the way down */
#define DODGE_FALL(bro, PLAY, picture, landState)        \
    {                                                    \
        bro->dh += bro->dhStep;                          \
        bro->posZ = bro->baseZ + bro->dh;                \
        if (bro->posZ <= bro->part->homeZ)               \
        {                                                \
            bro->touchFlags.bits.contact = CONTACT_BODY; \
            bro->posZ = bro->part->homeZ;                \
            PLAY(bro, HERO_LAND, picture);               \
            bro->state = landState;                      \
        }                                                \
    }

/* Stands again when the landing picture is over */
#define DODGE_LAND(bro, picture)                  \
    {                                             \
        if (bro->sprite->flags.bits.animDone)     \
        {                                         \
            ACTOR_PLAY(bro, HERO_STAND, picture); \
            bro->state = NULL;                    \
        }                                         \
    }

/* Jumps off when the crouching is over */
#define DODGE_WIND_UP(bro, takeOff)        \
    {                                      \
        if (--bro->work.swing.wait <= 0)   \
        {                                  \
            bro->sprite->animSpeed = 0x10; \
            takeOff(bro);                  \
        }                                  \
    }

/* Takes the hammer out: its head is an actor of its own, with a box of `minY` to `maxY` in depth. */
#define HAMMER_TAKE(bro, attacks, minY, maxY, raise)                                                    \
    {                                                                                                   \
        struct Actor *hammer;                                                                           \
                                                                                                        \
        hammer = actor_spawn(bro->part, 0, bro->baseX / 256, bro->baseY / 256, bro->baseZ / 256, 0, 1); \
        bro->child = hammer;                                                                            \
        hammer->mode.bits.side = SIDE_OUT;                                                              \
        hammer->boxMinX = -10;                                                                          \
        hammer->boxMaxX = 8;                                                                            \
        hammer->boxMinZ = -10;                                                                          \
        hammer->boxMaxZ = 10;                                                                           \
        hammer->boxMinY = minY;                                                                         \
        hammer->boxMaxY = maxY;                                                                         \
        hammer->touchFlags.bits.contact = CONTACT_HAMMER;                                               \
        hammer->targetX = bro->baseX;                                                                   \
        hammer->targetZ = hammer->baseZ;                                                                \
        hammer->attack = attacks;                                                                       \
        hammer->mode.bits.noContact = 1;                                                                \
        hammer->onEnd = actor_end_attack;                                                               \
        hammer->flags.bits.noShadow = 1;                                                                \
        bro->timer = 0;                                                                                 \
        play_sound(0x7C, -1);                                                                           \
        raise(bro);                                                                                     \
    }

/* An enemy hit the bro: the hammer is gone. */
#define HAMMER_STOP_IF_HIT(bro)    \
    {                              \
        if (bro->mode.bits.hold)   \
        {                          \
            dodge_hammer_end(bro); \
            return;                \
        }                          \
    }

/* The hammer goes up in four pictures of `frames` frames each. */
#define HAMMER_RAISE_PICTURES(bro, picture, frames)              \
    {                                                            \
        if (bro->timer == 0)                                     \
            ACTOR_PLAY_FROM(bro, HAMMER_POSE_RAISE, picture, 0); \
        if (bro->timer == (frames))                              \
            ACTOR_PLAY_FROM(bro, HAMMER_POSE_RAISE, picture, 1); \
        if (bro->timer == (frames) * 2)                          \
            ACTOR_PLAY_FROM(bro, HAMMER_POSE_RAISE, picture, 2); \
        if (bro->timer == (frames) * 3)                          \
            ACTOR_PLAY_FROM(bro, HAMMER_POSE_RAISE, picture, 3); \
    }

/* Counts on; when the button is let go before the hammer is up it goes down again, with `downFrames` frames a
 * picture. */
#define HAMMER_RAISE_STEP(bro, PLAY, frames, downFrames, lowerState, holdState) \
    {                                                                           \
        if (bro->timer != (frames) * 4)                                         \
        {                                                                       \
            if ((gSys.keys[1].held & bro->work.swing.button) == 0)              \
            {                                                                   \
                bro->timer *= downFrames;                                       \
                bro->state = lowerState;                                        \
                return;                                                         \
            }                                                                   \
        }                                                                       \
        else                                                                    \
        {                                                                       \
            PLAY(bro, HAMMER_POSE_UP, 0);                                       \
            bro->timer = 0;                                                     \
            bro->state = holdState;                                             \
        }                                                                       \
        bro->sprite->flags.bits.hold = 1;                                       \
        bro->timer++;                                                           \
    }

/* The button was let go too early: the hammer goes down without a swing. HAMMER_RAISE_STEP has scaled the
 * timer. */
#define HAMMER_LOWER(bro, PLAY, picture, frames, downFrames, speed, finishState) \
    {                                                                            \
        if (bro->timer < 0)                                                      \
        {                                                                        \
            PLAY(bro, HAMMER_POSE_DOWN, 0);                                      \
            bro->sprite->animSpeed = DIV(0xC0, speed);                           \
            bro->sprite->flags.bits.hold = 0;                                    \
            bro->state = finishState;                                            \
            return;                                                              \
        }                                                                        \
        if (bro->timer <= (frames) * (downFrames) - 1)                           \
        {                                                                        \
            if (bro->sprite->frame != 0)                                         \
                ACTOR_PLAY_FROM(bro, HAMMER_POSE_RAISE, picture, 0);             \
        }                                                                        \
        else if (bro->timer <= (frames) * (downFrames) * 2 - 1)                  \
        {                                                                        \
            if (bro->sprite->frame > 1)                                          \
                ACTOR_PLAY_FROM(bro, HAMMER_POSE_RAISE, picture, 1);             \
        }                                                                        \
        else if (bro->timer <= (frames) * (downFrames) * 3 - 1)                  \
        {                                                                        \
            if (bro->sprite->frame > 2)                                          \
                ACTOR_PLAY_FROM(bro, HAMMER_POSE_RAISE, picture, 2);             \
        }                                                                        \
        bro->sprite->flags.bits.hold = 1;                                        \
        bro->timer -= frames;                                                    \
    }

/* The bro holds the hammer up: it starts to shake after `sagTime` frames and drops it after `dropTime`,
 * unless it wears the gear for a firm grip. */
#define HAMMER_TIRE(bro, PLAY, dropTime, sagTime, speed, finishState) \
    {                                                                 \
        if (bro->timer > (dropTime) - 1)                              \
        {                                                             \
            if (bro->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)  \
            {                                                         \
                if (gWorld->busyKinds == 1)                           \
                {                                                     \
                    ACTOR_PLAY_ONCE(bro, HAMMER_POSE_DOWN, 0);        \
                    bro->sprite->animSpeed = DIV(0xC0, speed);        \
                }                                                     \
                else                                                  \
                {                                                     \
                    bro->timer = dropTime;                            \
                    return;                                           \
                }                                                     \
            }                                                         \
            else                                                      \
            {                                                         \
                PLAY(bro, HAMMER_POSE_DROP, 0);                       \
            }                                                         \
            bro->sprite->flags.bits.hold = 0;                         \
            bro->state = finishState;                                 \
            return;                                                   \
        }                                                             \
        if (bro->timer > (sagTime) - 1)                               \
            bro->sprite->flags.bits.hold = 0;                         \
        bro->timer++;                                                 \
    }

/* The head of the hammer starts behind the bro (180 degrees) with the given speed in 256ths of a degree. */
#define HAMMER_START_SWING(bro, startSpeed, swingState) \
    {                                                   \
        struct Actor *hammer;                           \
                                                        \
        hammer = bro->child;                            \
        hammer->work.swing.angle = 180 << 8;            \
        hammer->work.swing.spin = startSpeed;           \
        ACTOR_PLAY(bro, HAMMER_POSE_SWING, 0);          \
        bro->sprite->flags.bits.hold = 1;               \
        bro->state = swingState;                        \
    }

/* The head runs on a circle around the bro, ever faster, and hits what it touches. `time1` and `time2` are
 * the frames of the second and third picture. */
#define HAMMER_SWING(bro, picture, radius, height, speedUp, time1, time2, onEnd, endState) \
    {                                                                                      \
        struct Actor *hammer;                                                              \
        u32 turn;                                                                          \
        s32 centerZ;                                                                       \
                                                                                           \
        hammer = bro->child;                                                               \
        hammer->mode.bits.side = SIDE_HERO;                                                \
        hammer->work.swing.angle += hammer->work.swing.spin;                               \
        turn = DIV(hammer->work.swing.angle, 360);                                         \
        hammer->posX = bro->baseX + (gCosineTable[turn & 0xFF] / 64) * (radius);           \
        centerZ = bro->baseZ + ((height) << 8);                                            \
        hammer->posZ = centerZ + (gSineTable[turn & 0xFF] / 64) * (radius);                \
        if (bro->sprite->oam.bits.flipX)                                                   \
            hammer->work.swing.spin += speedUp;                                            \
        else                                                                               \
            hammer->work.swing.spin -= speedUp;                                            \
                                                                                           \
        if (bro->timer == (time1))                                                         \
            ACTOR_PLAY_FROM(bro, HAMMER_POSE_SWING, picture, 1);                           \
        if (bro->timer == (time2))                                                         \
            ACTOR_PLAY_FROM(bro, HAMMER_POSE_SWING, picture, 2);                           \
        if (bro->timer == (time2) + 1)                                                     \
            ACTOR_PLAY_FROM(bro, HAMMER_POSE_SWING, picture, 3);                           \
        if (bro->timer == (time2) + 2)                                                     \
            ACTOR_PLAY_FROM(bro, HAMMER_POSE_SWING, picture, 4);                           \
        if (bro->timer == (time2) + 3)                                                     \
            ACTOR_PLAY_FROM(bro, HAMMER_POSE_SWING, picture, 5);                           \
        if (bro->timer == (time2) + 4)                                                     \
        {                                                                                  \
            hammer->mode.bits.side = SIDE_OUT;                                             \
            onEnd(bro);                                                                    \
            bro->timer = 0;                                                                \
            bro->state = endState;                                                         \
            if (bro->part != NULL)                                                         \
                bro->part->battleFlags.bits.locked = 1;                                    \
        }                                                                                  \
        else                                                                               \
        {                                                                                  \
            bro->sprite->flags.bits.hold = 1;                                              \
            bro->timer++;                                                                  \
        }                                                                                  \
    }

/* Stands `frames` frames with the hammer on the ground */
#define HAMMER_AFTER_SWING(bro, frames)             \
    {                                               \
        if (bro->part != NULL)                      \
            bro->part->battleFlags.bits.locked = 0; \
        if (bro->mode.bits.hold)                    \
            dodge_hammer_end(bro);                  \
        else if (bro->timer++ > (frames) - 1)       \
            dodge_hammer_end(bro);                  \
    }

/* Starts the jump of the bro whose turn it is */
#define DODGE_JUMP_BY(bro, marioStart, luigiStart) \
    {                                              \
        if (bro->part->id == PART_ID_MARIO)        \
            marioStart(bro);                       \
        else if (bro->part->id == PART_ID_LUIGI)   \
            luigiStart(bro);                       \
        bro->onEnd = actor_end_attack;             \
    }

/* The hammer as an attack */
#define DODGE_HAMMER_SETUP(bro, takeState)                                 \
    {                                                                      \
        bro->touchFlags.bits.hitOnce = 0;                                  \
        bro->touchFlags.bits.skipHurt = 0;                                 \
        bro->part->damageScale = gParty->bros[~bro->part->id].hammerScale; \
        bro->state = takeState;                                            \
        bro->onEnd = dodge_hammer_end;                                     \
    }

/* The end of a swing: the hammer rests on the ground. */
#define HAMMER_REST(bro)                      \
    {                                         \
        ACTOR_PLAY(bro, HAMMER_POSE_REST, 0); \
        bro->sprite->flags.bits.hold = 0;     \
    }
#define HAMMER_REST_LOOP(bro)                      \
    {                                              \
        ACTOR_PLAY_LOOP(bro, HAMMER_POSE_REST, 0); \
        bro->sprite->flags.bits.hold = 0;          \
    }

#define HAMMER_REST_THEN_LOOP(bro)                \
    {                                             \
        HAMMER_REST(bro);                         \
        bro->sprite->flags.bits.mode = ANIM_LOOP; \
    }

/* `onEnd` is one of the three macros above. */
#define HAMMER_SWING_MARIO(bro, onEnd, endState) \
    HAMMER_SWING(bro, SPRITE_MARIO_DODGE_HAMMER, 22, 22, 12 << 8, 2, 3, onEnd, endState)
#define HAMMER_SWING_LUIGI(bro, onEnd, endState) \
    HAMMER_SWING(bro, SPRITE_LUIGI_DODGE_HAMMER, 24, 26, 0x998, 3, 5, onEnd, endState)

#endif
