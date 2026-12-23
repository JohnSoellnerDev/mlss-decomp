/* Attack of the Blue, Red and Yellow Virus: they jump into the hero. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/virus.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* work.aim.variant */
enum VirusColour
{
    VIRUS_BLUE = 0,
    VIRUS_RED = 1,
    VIRUS_YELLOW = 2
};

enum VirusAction
{
    VIRUS_IS_HURT = 1,
    VIRUS_STRETCHES = 2, /* one picture */
    VIRUS_RUNS_UP = 3,
    VIRUS_STEPS = 4, /* back and forth */
    VIRUS_LEAPS = 5,
    VIRUS_LEAPS_BACK = 6,
    VIRUS_RUNS_HOME = 7
};

enum VirusSprite
{
    SPRITE_BLUE_VIRUS_ON_MARIO = 0x4096, /* on his head, over his face */
    SPRITE_BLUE_VIRUS_ON_LUIGI = 0x4097,
    SPRITE_RED_VIRUS_ON_MARIO = 0x409A,
    SPRITE_RED_VIRUS_ON_LUIGI = 0x409B,
    SPRITE_YELLOW_VIRUS_ON_MARIO = 0x409E,
    SPRITE_YELLOW_VIRUS_ON_LUIGI = 0x409F
};

#define POISONED_HERO 2 /* added to these sprites */

enum VirusEffect
{
    EFFECT_BLUE_VIRUS_ON_MARIO = 0x114F, /* yellow sparks, all of them */
    EFFECT_BLUE_VIRUS_ON_LUIGI = 0x115C,
    EFFECT_RED_VIRUS_ON_MARIO = 0x1172,
    EFFECT_RED_VIRUS_ON_LUIGI = 0x117F,
    EFFECT_YELLOW_VIRUS_ON_MARIO = 0x1195,
    EFFECT_YELLOW_VIRUS_ON_LUIGI = 0x11A2
};

void virus_infect_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(56), obj->target->part->homeY, obj->baseZ, 0x200);
        sprite_set_action(obj, VIRUS_RUNS_UP, 0, 0);
        obj->state = virus_infect_arrive;
        play_sound(SE_ENEMY_SCURRY, -1);
    }
}

/* Goes back and forth one to four times before it jumps, so that the hero cannot know when. */
void virus_infect_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        sprite_set_action(obj, VIRUS_STEPS, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(22), obj->target->part->homeY, obj->baseZ, 0x200);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = virus_ignore_touch;
        obj->handlers[CONTACT_HAMMER] = virus_hit_by_hammer;
        obj->timer = (mt19937_next() & 3) + 1;
        obj->state = virus_infect_step;
    }
}

/* targetX and targetZ keep the kind of virus and the hero, as the arc takes their place in work. */
void virus_infect_step(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (--obj->timer < 0)
        {
            s32 toTargetX;
            s32 toTargetY;
            s32 frames;
            s32 curve;

            sprite_set_action(obj, VIRUS_LEAPS, 0, 0);
            obj->targetZ = obj->work.aim.hero;
            obj->targetX = obj->target->part->homeX;
            obj->targetY = obj->target->part->homeY;
            ARC_FROM_BASE(obj);
            toTargetX = obj->targetX - PIXELS(obj->u.dx);
            toTargetY = obj->targetY - PIXELS(obj->dy);
            frames = SQRT(toTargetX * toTargetX + toTargetY * toTargetY) / 0x100;
            curve = PIXELS(48) / ((frames / 2) * (frames / 2));
            if (curve == 1)
                curve = 2;
            obj->work.arc.curve = -curve;
            obj->targetX = obj->work.aim.variant;
            obj->work.arc.frames = frames;
            obj->work.arc.dx = toTargetX;
            obj->work.arc.dy = toTargetY;
            obj->timer = 0;
            obj->state = virus_infect_enter;
        }
        else
        {
            MOVE_TO(obj, obj->target->part->homeX + PIXELS(38) + PIXELS(mt19937_next() & 0x1D),
                    obj->target->part->homeY, obj->baseZ, 0x200);
            obj->state = virus_infect_step_back;
        }
    }
}

static inline struct Actor *virus_spawn_effect(struct Actor *obj, struct ActorPart *target, u32 spriteId,
                                               s32 extra)
{
    struct ActorPart *part = obj->part;
    return actor_spawn(part, spriteId, HOME_PX(target), obj->sprite->oam.flipX, extra);
}

static inline void virus_spawn_sparks(struct Actor *obj, struct Actor *child, u32 id)
{
    s32 x = TO_PIXELS(child->baseX);
    s32 y = TO_PIXELS(child->baseY);
    s32 h = TO_PIXELS(child->baseZ);

    effect_spawn_at(id, x, y, h, obj);
}

/* The hero is seen with the virus on his head; a poisoned one has a sprite of its own. */
#define VIRUS_TAKE_HERO(obj, child, hero, poisoned, set, sparks)             \
    {                                                                        \
        if (poisoned == 0)                                                   \
            child = virus_spawn_effect(obj, hero, set, 1);                   \
        else                                                                 \
            child = virus_spawn_effect(obj, hero, (set) + POISONED_HERO, 1); \
        virus_spawn_sparks(obj, child, sparks);                              \
    }

/* Takes the hero's place for 30 frames: one picture for every virus, hero and state of health. */
void virus_infect_enter(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *target;
    struct ActorPart *targetPart;
    s32 poisoned;

    FLY_ARC(obj, PIXELS(48));
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= PIXELS(16))
    {
        if (obj->target->onEnd != NULL)
            obj->target->onEnd(obj->target);
        target = obj->target;
        target->state = virus_host_wait;
        targetPart = target->part;
        poisoned = (targetPart->status & STATUS_POISONED) != 0;
        switch (obj->targetX)
        {
        case VIRUS_BLUE:
            if (obj->targetZ == PARTY_MARIO)
            {
                VIRUS_TAKE_HERO(obj, child, targetPart, poisoned, SPRITE_BLUE_VIRUS_ON_MARIO,
                                EFFECT_BLUE_VIRUS_ON_MARIO);
            }
            else
            {
                VIRUS_TAKE_HERO(obj, child, targetPart, poisoned, SPRITE_BLUE_VIRUS_ON_LUIGI,
                                EFFECT_BLUE_VIRUS_ON_LUIGI);
            }
            break;
        case VIRUS_RED:
            if (obj->targetZ == PARTY_MARIO)
            {
                VIRUS_TAKE_HERO(obj, child, targetPart, poisoned, SPRITE_RED_VIRUS_ON_MARIO,
                                EFFECT_RED_VIRUS_ON_MARIO);
            }
            else
            {
                VIRUS_TAKE_HERO(obj, child, targetPart, poisoned, SPRITE_RED_VIRUS_ON_LUIGI,
                                EFFECT_RED_VIRUS_ON_LUIGI);
            }
            break;
        case VIRUS_YELLOW:
            if (obj->targetZ == PARTY_MARIO)
            {
                VIRUS_TAKE_HERO(obj, child, targetPart, poisoned, SPRITE_YELLOW_VIRUS_ON_MARIO,
                                EFFECT_YELLOW_VIRUS_ON_MARIO);
            }
            else
            {
                VIRUS_TAKE_HERO(obj, child, targetPart, poisoned, SPRITE_YELLOW_VIRUS_ON_LUIGI,
                                EFFECT_YELLOW_VIRUS_ON_LUIGI);
            }
            break;
        default:
            break;
        }

        obj->child = child;
        obj_child_flags(obj, child, 1);
        child->onEnd = actor_end_attack;
        share_attack(child, obj);
        child->drawGroup = obj->drawGroup;
        child->timer = 30;
        child->state = virus_effect_wait;
        sprite_hide(obj->sprite);
        sprite_hide(obj->target->sprite);
        obj->state = virus_infect_leave;
        play_sound(SE_ENEMY_STRIKE, -1);
    }
}

/* The same arc backwards. */
void virus_infect_fly_back(struct Actor *obj)
{
    s32 fromPeak;
    s32 drop;
    s32 peakH;

    ARC_MOVE(obj, obj);
    fromPeak = obj->timer - obj->work.arc.frames / 2;
    drop = fromPeak * fromPeak * obj->work.arc.curve;
    peakH = PIXELS(obj->dh);
    peakH += PIXELS(48);
    obj->posZ = drop + peakH;
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, VIRUS_RUNS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 virus_ignore_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    return -1;
}

s32 virus_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = enemy_hit_by_hammer(obj, partner, face);

    if (contact != 0)
        return contact;
    sprite_set_action(obj, VIRUS_IS_HURT, 0, 0);
    obj->motionLeft = 0;
    obj->targetX = 20; /* frames */
    obj->state = virus_hit_wait;
    return CONTACT_PARRIED;
}

void virus_effect_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
        actor_release(obj);
}

void virus_infect_leave(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sound_stop_song(SE_ENEMY_STRIKE);
        obj->target->state = NULL;
        sprite_show(obj->sprite);
        sprite_show(obj->target->sprite);
        sprite_set_action(obj, VIRUS_LEAPS_BACK, 0, 0);
        obj->timer--;
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
        obj->state = virus_infect_fly_back;
    }
}

/* State of the hero while the virus is in it. */
void virus_host_wait(struct Actor *obj)
{
}

void virus_infect_step_back(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(22), obj->target->part->homeY, obj->baseZ, 0x200);
        obj->state = virus_infect_step;
    }
}

u32 yellow_virus_infect(struct Actor *obj)
{
    obj->work.aim.variant = VIRUS_YELLOW;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = virus_infect_start;
    return 1;
}

u32 red_virus_infect(struct Actor *obj)
{
    obj->work.aim.variant = VIRUS_RED;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = virus_infect_start;
    return 1;
}

u32 blue_virus_infect(struct Actor *obj)
{
    obj->work.aim.variant = VIRUS_BLUE;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = virus_infect_start;
    return 1;
}

void virus_hit_wait(struct Actor *obj)
{
    if (--obj->targetX <= 0)
    {
        obj->targetZ = PIXELS(3);
        obj->state = virus_knocked_back;
    }
}

void virus_infect_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, VIRUS_STRETCHES, 0, 0);
        obj->state = virus_infect_approach;
    }
}

void virus_knocked_back(struct Actor *obj)
{
    obj->posX += PIXELS(2);
    obj->posZ -= obj->targetZ;
    obj->targetZ += 0x66;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        obj->state = enemy_go_home_when_there;
    }
}
