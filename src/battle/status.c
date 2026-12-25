/* The statuses a battler can get: how they begin, what they do and how they end. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/bros/hero_moves.h"
#include "battle/status.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/sound.h"

extern s8 gPoisonChancePct[];

/* Looks up the sprite in front of all others of the battler, once. */
static inline void status_find_front_sprite(struct ActorPart *obj)
{
    if (obj->turns.frontCached == 0u)
    {
        obj->frontSprite = enemy_front_sprite(&obj->body);
        obj->turns.frontCached = 1;
    }
}

static inline void part_show_stat_mark(struct ActorPart *battler)
{
    if (battler->turns.frontCached == 0u)
    {
        battler->frontSprite = enemy_front_sprite(&battler->body);
        battler->turns.frontCached = 1;
    }

    battler->statMark = -1;
}

/* An enemy whose class has `percent` 0 is immune, one with 100 gets the status always, and the others take a
 * third of what is missing to 100 off the chance. */
#define STATUS_RESIST_ROLL(chance, percent)         \
    {                                               \
        s32 resist = 100 - (percent);               \
        s32 roll;                                   \
        s32 hit;                                    \
                                                    \
        if (resist == 100)                          \
            return 0;                               \
                                                    \
        if (resist != 0)                            \
        {                                           \
            s32 lowered = chance - resist / 3;      \
                                                    \
            roll = rand_below(100, mt19937_next()); \
            hit = 1;                                \
            if (lowered < roll)                     \
                hit = 0;                            \
            if (hit == 0)                           \
                return 0;                           \
        }                                           \
    }

/* Its mark shows at once */
#define STATUS_SHOW_MARK(battler) \
    {                             \
        battler->markFrame = -1;  \
        battler->markTimer = 1;   \
    }

#define STATUS_CACHE_FRONT_SPRITE(battler)                             \
    {                                                                  \
        if (battler->turns.frontCached == 0u)                          \
        {                                                              \
            battler->frontSprite = enemy_front_sprite(&battler->body); \
            battler->turns.frontCached = 1;                            \
        }                                                              \
    }

/* A battler has only one kind of poison at a time.
 *
 * A bug: gearStat is a GEAR_EFFECT_* less 1, but it is compared with the effect itself. So the trousers whose
 * effect comes next in the enum help: against poison the ones against STATUS_DOWN, against that the ones for
 * poison and, with 60 %, GEAR_EFFECT_LIGHT. */
#define STATUS_TRY_POISON(battler, chance, newStatus, turnCount)                                   \
    {                                                                                              \
        if (battler->status & (newStatus))                                                         \
            return 0;                                                                              \
                                                                                                   \
        if (battler->id < 0)                                                                       \
        {                                                                                          \
            u8 gear = gParty->bros[~battler->id].gearStat[WORN_PANTS_EFFECT];                      \
                                                                                                   \
            if (gear != GEAR_EFFECT_POISON_DODGE_30)                                               \
            {                                                                                      \
                if (gear == GEAR_EFFECT_POISON_DODGE_60)                                           \
                    chance -= 60;                                                                  \
            }                                                                                      \
            else                                                                                   \
            {                                                                                      \
                chance -= 30;                                                                      \
            }                                                                                      \
                                                                                                   \
            if (chance < rand_below(100, mt19937_next()))                                          \
                return 0;                                                                          \
        }                                                                                          \
        else                                                                                       \
        {                                                                                          \
            STATUS_RESIST_ROLL(chance, gPoisonChancePct[POISON_CLASS(battler->template->status)]); \
            if ((battler->status & STATUS_NO_TURN) == 0)                                           \
                STATUS_SHOW_MARK(battler);                                                         \
        }                                                                                          \
                                                                                                   \
        battler->status = (battler->status & ALL_BUT(STATUS_POISONED)) | (newStatus);              \
        battler->turns.poison = turnCount;                                                         \
        return 1;                                                                                  \
    }

#define STATUS_CHANGE_STAT(battler, factor, chance, stat, up, down, scaleField, turnsField)         \
    {                                                                                               \
        if (factor < 256)                                                                           \
        {                                                                                           \
            if (battler->id < 0)                                                                    \
            {                                                                                       \
                if (chance < rand_below(100, mt19937_next()))                                       \
                    return 0;                                                                       \
            }                                                                                       \
            else                                                                                    \
            {                                                                                       \
                STATUS_RESIST_ROLL(chance, gStatChancePct[STATS_CLASS(battler->template->status)]); \
                part_show_stat_mark(battler);                                                       \
            }                                                                                       \
                                                                                                    \
            battler->status = (battler->status & ~(stat)) | (down);                                 \
        }                                                                                           \
        else                                                                                        \
        {                                                                                           \
            if (battler->id >= 0)                                                                   \
                part_show_stat_mark(battler);                                                       \
            battler->status = (battler->status & ~(stat)) | (up);                                   \
        }                                                                                           \
                                                                                                    \
        battler->scaleField = factor;                                                               \
        battler->turns.turnsField = 5;                                                              \
        return 1;                                                                                   \
    }

#define STATUS_TRY_WEIGHT(battler, chance, newStatus, opposite)          \
    {                                                                    \
        u16 before;                                                      \
                                                                         \
        if (battler->status & (newStatus))                               \
            return 0;                                                    \
        if (chance < rand_below(100, mt19937_next()))                    \
            return 0;                                                    \
                                                                         \
        before = battler->status;                                        \
        battler->status = before & ALL_BUT(STATUS_WEIGHT);               \
                                                                         \
        if ((before & (opposite)) == 0)                                  \
        {                                                                \
            STATUS_CACHE_FRONT_SPRITE(battler);                          \
            STATUS_SHOW_MARK(battler);                                   \
            battler->hadStatus = 1;                                      \
            battler->status |= newStatus;                                \
        }                                                                \
        else if (battler->gearEffect[WORN_PANTS] != GEAR_EFFECT_LIGHT && \
                 battler->gearEffect[WORN_PANTS] != GEAR_EFFECT_HEAVY)   \
        {                                                                \
            return 1;                                                    \
        }                                                                \
                                                                         \
        battler->turns.weight = 4;                                       \
        return 1;                                                        \
    }

/* Only one of the commands is taken away at a time. */
#define STATUS_TRY_SEAL(battler, chance, seal)                         \
    {                                                                  \
        if (battler->status & (seal))                                  \
            return 0;                                                  \
        if (chance < rand_below(100, mt19937_next()))                  \
            return 0;                                                  \
                                                                       \
        battler->status = (battler->status & ~STATUS_SEALED) | (seal); \
        battler->turns.sealed = 3;                                     \
        return 1;                                                      \
    }

/* Tries to inflict the first status that `mask` (enum BattleStatus) names; returns 1 when it takes hold.
 * `value` is the chance in percent, or for the stats the factor, with the chance in `extra`. */
bool status_inflict(struct ActorPart *battler, u32 mask, s32 value, u32 extra)
{
    if (mask & STATUS_POISON_SHORT)
        return status_try_poison_short(battler, value);
    if (mask & STATUS_POISON)
        return status_try_poison(battler, value);
    if (mask & STATUS_POW)
        return status_change_pow(battler, value, extra);
    if (mask & STATUS_SPEED)
        return status_change_speed(battler, value, extra);
    if (mask & STATUS_DEF)
        return status_change_def(battler, value, extra);
    if (mask & STATUS_DOWN)
        return status_try_down(battler, value);
    if (mask & STATUS_TRIPPED)
        return status_try_tripped(battler, value);
    if (mask & STATUS_HEAVY)
        return status_try_heavy(battler, value);
    if (mask & STATUS_LIGHT)
        return status_try_light(battler, value);
    if (mask & STATUS_NO_JUMP)
        return status_try_no_jump(battler, value);
    if (mask & STATUS_NO_HAMMER)
        return status_try_no_hammer(battler, value);
    if (mask & STATUS_NO_HAND)
        return status_try_no_hand(battler, value);
    if (mask & STATUS_NO_ITEMS)
        return status_try_no_items(battler, value);
    return 0;
}

/* Copies the statuses of a battler, their turns and the state of its marks. */
void status_copy(struct ActorPart *src, struct ActorPart *dst)
{
    dst->powScale = src->powScale;
    dst->defScale = src->defScale;
    dst->status = src->status;

    dst->turns.poison = src->turns.poison;
    dst->turns.pow = src->turns.pow;
    dst->turns.def = src->turns.def;
    dst->turns.speed = src->turns.speed;
    dst->turns.down = src->turns.down;
    dst->turns.weight = src->turns.weight;
    dst->turns.sealed = src->turns.sealed;
    dst->turns.statusEnds = src->turns.statusEnds;

    dst->markTimer = src->markTimer;
    dst->markFrame = src->markFrame;
    dst->statMark = src->statMark;
    dst->hadStatus = src->hadStatus;
}

/* Some trousers take 30 or 60 off the chance on a bro. An enemy is immune, always hit or in between by its
 * class (gPoisonChancePct); the mark shows at once unless one of STATUS_NO_TURN is there. */
s32 status_try_poison_short(struct ActorPart *battler, s32 chance)
{
    STATUS_TRY_POISON(battler, chance, STATUS_POISON_SHORT, 4);
}

s32 status_try_poison(struct ActorPart *battler, s32 chance)
{
    STATUS_TRY_POISON(battler, chance, STATUS_POISON, 0);
}

extern s8 gDownChancePct[];

/* How long the battler stays down (0-2 turns) depends on two rolls. For a bro the stache of the attacker
 * against its own counts as well. */
bool status_try_down(struct ActorPart *battler, s32 value)
{
    u8 kind;
    struct World *world;
    s32 penalty;
    s32 divisor;
    s32 rate;
    s32 chance;
    s32 limit;
    u32 result;
    s16 *stat;

    if (battler->status & STATUS_DOWN)
        return false;

    if (battler->id < 0)
    {
        /* the same bug as in STATUS_TRY_POISON */
        kind = gParty->bros[~battler->id].gearStat[WORN_PANTS_EFFECT];
        world = gWorld;

        if (kind != GEAR_EFFECT_DOWN_DODGE_30)
        {
            penalty = 0;
            if (kind == GEAR_EFFECT_DOWN_DODGE_60)
                penalty = 60;
        }
        else
        {
            penalty = 30;
        }

        stat = &world->active->stache;
        divisor = *stat;
        stat = &battler->stache;
        rate = (*stat << 8) / divisor;

        chance = 100 - value;
        chance = (rate * chance) / 256;
        limit = penalty / 3;
        if (chance > rand_below(100 - limit, mt19937_next()))
        {
            result = 0;
        }
        else
        {
            limit = 100 - penalty;
            if (chance > rand_below(limit, mt19937_next()))
                result = 1;
            else
                result = 2;
        }

        battler->turns.down = result;
        if (battler->turns.down == 0u)
            return false;
    }
    else
    {
        limit = 100 - gDownChancePct[DOWN_CLASS(battler->template->status)];
        if (limit == 100)
        {
            result = 0;
        }
        else if (limit == 0)
        {
            result = 2;
        }
        else
        {
            chance = value - (limit / 3);
            if (chance < rand_below(100, mt19937_next()))
            {
                result = 0;
            }
            else
            {
                chance = value - limit;
                if (chance < rand_below(100, mt19937_next()))
                    result = 1;
                else
                    result = 2;
            }
        }

        battler->turns.down = result;
        if (battler->turns.down == 0u)
            return false;

        battler->markFrame = -1;
        battler->markTimer = 1;
        if (battler->turns.frontCached == 0u)
            status_find_front_sprite(battler);
    }

    battler->status = (battler->status & ~STATUS_NO_TURN) | STATUS_DOWN;
    return true;
}

extern s8 gStatChancePct[];

/* Only for a bro: with half the chance, for one turn, and not while it can't act already. */
bool status_try_tripped(struct ActorPart *battler, s32 chance)
{
    u8 kind;

    if (battler->status & STATUS_NO_TURN)
        return false;

    kind = gParty->bros[~battler->id].gearStat[WORN_PANTS_EFFECT]; /* the same bug as in STATUS_TRY_POISON */
    if (kind != GEAR_EFFECT_DOWN_DODGE_30)
    {
        if (kind == GEAR_EFFECT_DOWN_DODGE_60)
            chance -= 60;
    }
    else
    {
        chance -= 30;
    }

    if (chance / 2 < rand_below(100, mt19937_next()))
        return false;

    battler->status |= STATUS_TRIPPED;
    battler->turns.down = 1;
    return true;
}

/* Returns 1 when the roll succeeds. A battler with STATUS_LIGHT only loses that: for good or, when it comes
 * from its trousers, for the 4 turns the new status would have lasted (status_end_weight). */
s32 status_try_heavy(struct ActorPart *battler, s32 chance)
{
    STATUS_TRY_WEIGHT(battler, chance, STATUS_HEAVY, STATUS_LIGHT);
}

/* The same the other way round */
s32 status_try_light(struct ActorPart *battler, s32 chance)
{
    STATUS_TRY_WEIGHT(battler, chance, STATUS_LIGHT, STATUS_HEAVY);
}

/* `factor` (8.8) becomes powScale for 5 turns. A factor of 1 or more always works; a lower one needs a roll,
 * from whose chance an enemy takes a third of what its class in gStatChancePct lacks to 100% (0%: it is
 * immune). */
s32 status_change_pow(struct ActorPart *battler, u16 factor, s32 chance)
{
    STATUS_CHANGE_STAT(battler, factor, chance, STATUS_POW, STATUS_POW_UP, STATUS_POW_DOWN, powScale, pow);
}

s32 status_change_def(struct ActorPart *battler, u16 factor, s32 chance)
{
    STATUS_CHANGE_STAT(battler, factor, chance, STATUS_DEF, STATUS_DEF_UP, STATUS_DEF_DOWN, defScale, def);
}

s32 status_change_speed(struct ActorPart *battler, u16 factor, s32 chance)
{
    STATUS_CHANGE_STAT(battler, factor, chance, STATUS_SPEED, STATUS_SPEED_UP, STATUS_SPEED_DOWN, speedScale,
                       speed);
}

void status_end_down(struct ActorPart *battler)
{
    if (battler->status & STATUS_DOWN)
    {
        battler->status &= ~STATUS_DOWN;
        battler->turns.down = 0;

        if (battler->id < 0)
        {
            if (battler->turns.statusEnds == 0u)
            {
                struct TaskNode *task = blocking_task_add(bro_get_up_start);

                task->obj = battler;
                battler->turns.statusEnds = 1;
            }
        }
        else
        {
            PLAY_SPRITE(&battler->body, REST_ACTION, OWN_SPRITE);
        }
    }
}

/* A bro with trousers that make it heavy or light gets that back. */
void status_end_weight(struct ActorPart *battler)
{
    if (battler->turns.weight != 0u)
    {
        battler->status &= ALL_BUT(STATUS_WEIGHT);

        if (battler->id < 0)
        {
            u32 kind = battler->gearEffect[WORN_PANTS];
            u32 bits = battler->status;
            u32 next;

            if (kind != GEAR_EFFECT_LIGHT)
            {
                next = bits;
                if (kind == GEAR_EFFECT_HEAVY)
                    next |= STATUS_HEAVY;
            }
            else
            {
                next = STATUS_LIGHT | bits;
            }

            battler->status = next;
            battler->markFrame = -1;
            battler->markTimer = 1;
            battler->hadStatus = 1;
            battler->turns.frontCached = 1;
        }

        battler->turns.weight = 0;
    }
}

void bro_get_up_finish(struct TaskNode *task)
{
    struct ActorPart *bro = task->obj;
    struct Actor *body = &bro->body;

    if (body->sprite->flags.animDone)
    {
        PLAY_SPRITE(body, REST_ACTION, OWN_SPRITE);
        bro->turns.statusEnds = 0;
        task->fn = NULL;
        sound_stop_song(bro->id == PART_ID_MARIO ? SE_MARIO_RECOVERS : SE_LUIGI_RECOVERS);
    }
}

void bro_get_up_start(struct TaskNode *task)
{
    struct ActorPart *bro = task->obj;

    if (bro->body.mode.side == SIDE_HERO)
    {
        struct Actor *body = &bro->body;

        PLAY_SPRITE(body, DOWN_RECOVER, bro->id == PART_ID_MARIO ? SPRITE_MARIO_DOWN : SPRITE_LUIGI_DOWN);
        task->fn = bro_get_up_finish;
        play_sound(bro->id == PART_ID_MARIO ? SE_MARIO_RECOVERS : SE_LUIGI_RECOVERS, -1);
    }
    else
    {
        bro->turns.statusEnds = 0;
        task->fn = NULL;
    }
}

void bro_cured_finish(struct TaskNode *task)
{
    struct ActorPart *bro = task->obj;
    struct Actor *body = &bro->body;

    if (body->sprite->flags.animDone)
    {
        PLAY_SPRITE(body, REST_ACTION, OWN_SPRITE);
        bro->turns.statusEnds = 0;
        task->fn = NULL;
    }
}

void bro_cured_wait(struct TaskNode *task)
{
    if (task->timer != 0 && --task->timer != 0)
        return;

    play_sound(SE_BRO_CURED, -1);
    task->fn = bro_cured_finish;
}

void bro_cured_start(struct TaskNode *task)
{
    if (!(u8)is_unpacking())
    {
        struct ActorPart *bro = task->obj;

        PLAY_SPRITE(&bro->body, ONLY_ACTION,
                    bro->id == PART_ID_MARIO ? SPRITE_MARIO_CURED : SPRITE_LUIGI_CURED);
        play_sound(bro->id == PART_ID_MARIO ? SE_MARIO_CURED : SE_LUIGI_CURED, -1);
        task->timer = 16;
        task->fn = bro_cured_wait;
    }
}

/* The bro shakes off the poison: loads the picture first, then plays it. */
void bro_cured_load(struct TaskNode *task)
{
    struct ActorPart *bro = task->obj;

    if (bro->body.mode.side == SIDE_HERO)
    {
        load_sprite_tiles(bro->id == PART_ID_MARIO ? SPRITE_MARIO_CURED : SPRITE_LUIGI_CURED);
        task->fn = bro_cured_start;
    }
    else
    {
        bro->turns.statusEnds = 0;
        task->fn = NULL;
    }
}

void status_end_speed_down(struct ActorPart *battler)
{
    if (battler->status & STATUS_SPEED_DOWN)
    {
        battler->status &= ~STATUS_SPEED_DOWN;
        battler->speedScale = FIXED(1);
    }
}

void status_end_def_down(struct ActorPart *battler)
{
    if (battler->status & STATUS_DEF_DOWN)
    {
        battler->status &= ~STATUS_DEF_DOWN;
        battler->defScale = FIXED(1);
    }
}

void status_end_pow_down(struct ActorPart *battler)
{
    if (battler->status & STATUS_POW_DOWN)
    {
        battler->status &= ~STATUS_POW_DOWN;
        battler->powScale = FIXED(1);
    }
}

void status_end_sealed(struct ActorPart *battler)
{
    battler->status &= ~STATUS_SEALED;
}

void status_end_poison(struct ActorPart *battler)
{
    if (battler->status & STATUS_POISONED)
    {
        if (battler->id < 0 && battler->turns.statusEnds == 0u)
        {
            struct TaskNode *task = blocking_task_add(bro_cured_load);

            task->obj = battler;
            battler->turns.statusEnds = 1;
        }

        battler->status &= ~STATUS_POISONED;
    }
}

s32 status_try_no_items(struct ActorPart *battler, s32 chance)
{
    STATUS_TRY_SEAL(battler, chance, STATUS_NO_ITEMS);
}

s32 status_try_no_hand(struct ActorPart *battler, s32 chance)
{
    STATUS_TRY_SEAL(battler, chance, STATUS_NO_HAND);
}

s32 status_try_no_hammer(struct ActorPart *battler, s32 chance)
{
    STATUS_TRY_SEAL(battler, chance, STATUS_NO_HAMMER);
}

s32 status_try_no_jump(struct ActorPart *battler, s32 chance)
{
    STATUS_TRY_SEAL(battler, chance, STATUS_NO_JUMP);
}

/* Remembers which sprite of the battler is in front: its marks go before that one. */
void part_cache_front_sprite(struct ActorPart *battler)
{
    status_find_front_sprite(battler);
}

/* `mask`: STATUS_POW, STATUS_DEF, STATUS_SPEED */
void status_end_stats(struct ActorPart *battler, u32 mask)
{
    if (mask & STATUS_POW)
        battler->powScale = FIXED(1);
    if (mask & STATUS_DEF)
        battler->defScale = FIXED(1);
    if (mask & STATUS_SPEED)
        battler->speedScale = FIXED(1);
    battler->status &= ~mask;
}
