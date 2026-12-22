/* The statuses a battler can get, the jumps of the bros while they choose, and what the battle shows on top of
 * the picture: the ring of command blocks, the lists of attacks and items, the line at the top (info_line), the
 * scrolling hints at the bottom (hint_window), the panels with HP and BP, the signs over the bros in the
 * enemies' turn and the target cursor. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/party.h"
#include "struct/bros_attack.h"
#include "struct/world.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "actor/actor_candidates.h"
#include "battle/battle_display.h"
#include "gfx/sprite_objects.h"
#include "math/motion.h"
#include "gfx/archive.h"
#include "system/ram_routines.h"
#include "gfx/sprite_list.h"
#include "system/agb_main.h"
#include "actor/actor_motion.h"
#include "gfx/model_parts.h"
#include "gfx/tile_slots.h"
#include "menu/result_screen.h"
#include "gfx/sprite_parts.h"
#include "system/mt19937.h"
#include "text/text_printer.h"
#include "system/interwork_glue.h"
#include "struct/items.h"
#include "globals.h"
#include "struct/obj_list_head.h"
#include "struct/task.h"
#include "struct/actor_part.h"
#include "actor/actor_inline.h"

extern s8 gPoisonChancePct[];

/* Looks up and caches the figure's lowest-order pose once (flags bit 6 marks it cached). */
static inline void anim_cache_lowest_pose(struct ActorPart *obj)
{
    if (!obj->turns.b.flags.bits.poseCached)
    {
        obj->lowestPose = enemy_front_sprite(&obj->body);
        obj->turns.b.flags.bits.poseCached = 1;
    }
}

/* Tries to inflict the first status that `mask` (enum BattleStatus) names; returns 1 when it takes hold.
 * `value` is the chance in percent, or for the stats the factor, with the chance in `extra`. */
s32 status_inflict(struct ActorPart *obj, u32 mask, s32 value, u32 extra)
{
    if (mask & STATUS_POISON_SHORT)
    {
        return status_try_poison_short(obj, value);
    }
    if (mask & STATUS_POISON)
    {
        return status_try_poison(obj, value);
    }
    if (mask & STATUS_POW)
    {
        return status_change_pow(obj, value, extra);
    }
    if (mask & STATUS_SPEED)
    {
        return status_change_speed(obj, value, extra);
    }
    if (mask & STATUS_DEF)
    {
        return status_change_def(obj, value, extra);
    }
    if (mask & STATUS_DOWN)
    {
        return status_try_down(obj, value);
    }
    if (mask & STATUS_TRIPPED)
    {
        return status_try_tripped(obj, value);
    }
    if (mask & STATUS_HEAVY)
    {
        return status_try_heavy(obj, value);
    }
    if (mask & STATUS_LIGHT)
    {
        return status_try_light(obj, value);
    }
    if (mask & STATUS_NO_JUMP)
    {
        return status_try_no_jump(obj, value);
    }
    if (mask & STATUS_NO_HAMMER)
    {
        return status_try_no_hammer(obj, value);
    }
    if (mask & STATUS_NO_HAND)
    {
        return status_try_no_hand(obj, value);
    }
    if (mask & STATUS_NO_ITEMS)
    {
        return status_try_no_items(obj, value);
    }
    return 0;
}

/* Copies the statuses of a battler, their turns and the state of its marks. */
void status_copy(struct ActorPart *src, struct ActorPart *dst)
{
    dst->powScale = src->powScale;
    dst->defScale = src->defScale;
    dst->status = src->status;
    dst->turns.bits.poison = src->turns.bits.poison;
    dst->turns.bits.pow = src->turns.bits.pow;
    dst->turns.bits.def = src->turns.bits.def;
    dst->turns.bits.speed = src->turns.bits.speed;
    dst->turns.bits.down = src->turns.bits.down;
    dst->turns.bits.weight = src->turns.bits.weight;
    dst->turns.bits.sealed = src->turns.bits.sealed;
    dst->turns.bits.statusEnds = src->turns.bits.statusEnds;
    dst->markTimer = src->markTimer;
    dst->markFrame = src->markFrame;
    dst->statMark = src->statMark;
    dst->unk12A = src->unk12A;
}

/* Some trousers take 30 or 60 off the chance on a bro. An enemy is immune, always hit or in between by its
 * class (gPoisonChancePct); the mark shows at once unless one of STATUS_NO_TURN is there. */
s32 status_try_poison_short(struct ActorPart *obj, s32 chance)
{
    u8 gear;
    s32 resist;
    s32 roll;
    s32 hit;

    if (obj->status & STATUS_POISON_SHORT)
    {
        return 0;
    }
    if (obj->id < 0)
    {
        gear = gParty->bros[~obj->id].gearStat[3];
        if (gear != GEAR_EFFECT_POISON_DODGE_30)
        {
            if (gear == GEAR_EFFECT_POISON_DODGE_60)
            {
                chance -= 60;
            }
        }
        else
        {
            chance -= 30;
        }
        roll = rand_below(100, mt19937_next());
        if (chance < roll)
        {
            return 0;
        }
    }
    else
    {
        resist = 100 - gPoisonChancePct[(obj->template->status.byte >> 2) & 3];
        if (resist == 100)
        {
            return 0;
        }
        if (resist != 0)
        {
            s32 adjusted = chance - resist / 3;

            roll = rand_below(100, mt19937_next());
            hit = 1;
            if (adjusted < roll)
            {
                hit = 0;
            }
            if (hit == 0)
            {
                return 0;
            }
        }
        if ((obj->status & STATUS_NO_TURN) == 0)
        {
            obj->markFrame = 0xFF;
            obj->markTimer = 1;
        }
    }
    obj->status = (obj->status & ~STATUS_POISONED & 0xFFFF) | STATUS_POISON_SHORT;
    obj->turns.bits.poison = 4;
    return 1;
}

s32 status_try_poison(struct ActorPart *obj, s32 chance)
{
    u8 gear;
    s32 resist;
    s32 roll;
    s32 hit;

    if (obj->status & STATUS_POISON)
    {
        return 0;
    }
    if (obj->id < 0)
    {
        gear = gParty->bros[~obj->id].gearStat[3];
        if (gear != GEAR_EFFECT_POISON_DODGE_30)
        {
            if (gear == GEAR_EFFECT_POISON_DODGE_60)
            {
                chance -= 60;
            }
        }
        else
        {
            chance -= 30;
        }
        roll = rand_below(100, mt19937_next());
        if (chance < roll)
        {
            return 0;
        }
    }
    else
    {
        resist = 100 - gPoisonChancePct[(obj->template->status.byte >> 2) & 3];
        if (resist == 100)
        {
            return 0;
        }
        if (resist != 0)
        {
            s32 adjusted = chance - resist / 3;

            roll = rand_below(100, mt19937_next());
            hit = 1;
            if (adjusted < roll)
            {
                hit = 0;
            }
            if (hit == 0)
            {
                return 0;
            }
        }
        if ((obj->status & STATUS_NO_TURN) == 0)
        {
            obj->markFrame = 0xFF;
            obj->markTimer = 1;
        }
    }
    obj->status = (obj->status & ~STATUS_POISONED & 0xFFFF) | STATUS_POISON;
    obj->turns.bits.poison = 0;
    return 1;
}

extern s8 gDownChancePct[];

/* How long the battler stays down (0-2 turns) depends on two rolls. For a bro the stache of the attacker
 * against its own counts as well. */
s32 status_try_down(struct ActorPart *obj, s32 value)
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

    if (obj->status & STATUS_DOWN)
    {
        return 0;
    }
    if (obj->id < 0)
    {
        kind = gParty->bros[~obj->id].gearStat[3];
        world = gWorld;
        if (kind != GEAR_EFFECT_DOWN_DODGE_30)
        {
            penalty = 0;
            if (kind == GEAR_EFFECT_DOWN_DODGE_60)
            {
                penalty = 0x3C;
            }
        }
        else
        {
            penalty = 0x1E;
        }
        stat = &world->active->stache;
        divisor = *stat;
        stat = &obj->stache;
        rate = (*stat << 8) / divisor;
        chance = 100 - value;
        chance = (rate * chance) / 0x100;
        limit = penalty / 3;
        if (chance > rand_below(100 - limit, mt19937_next()))
        {
            result = 0;
        }
        else
        {
            limit = 100 - penalty;
            if (chance > rand_below(limit, mt19937_next()))
            {
                result = 1;
            }
            else
            {
                result = 2;
            }
        }
        obj->turns.bits.down = result;
        if (!obj->turns.b.byte1.bits.down)
        {
            return 0;
        }
    }
    else
    {
        limit = 100 - gDownChancePct[(obj->template->status.byte >> 4) & 3];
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
                {
                    result = 1;
                }
                else
                {
                    result = 2;
                }
            }
        }
        obj->turns.bits.down = result;
        if (!obj->turns.b.byte1.bits.down)
        {
            return 0;
        }
        obj->markFrame = 0xFF;
        obj->markTimer = 1;
        if (!obj->turns.b.flags.bits.poseCached)
        {
            anim_cache_lowest_pose(obj);
        }
    }
    obj->status = (obj->status & ~STATUS_NO_TURN) | STATUS_DOWN;
    return 1;
}

extern s8 gStatChancePct[];

/* Only for a bro: with half the chance, for one turn, and not while it can't act already. */
s32 status_try_tripped(struct ActorPart *obj, s32 chance)
{
    u8 kind;

    if (obj->status & STATUS_NO_TURN)
    {
        return 0;
    }
    kind = gParty->bros[~obj->id].gearStat[3];
    if (kind != GEAR_EFFECT_DOWN_DODGE_30)
    {
        if (kind == GEAR_EFFECT_DOWN_DODGE_60)
        {
            chance -= 0x3C;
        }
    }
    else
    {
        chance -= 0x1E;
    }
    if ((chance / 2) < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->status |= STATUS_TRIPPED;
    obj->turns.bits.down = 1;
    return 1;
}

/* Returns 1 when the roll succeeds. A battler with STATUS_LIGHT only loses that: for good or, when it comes
 * from its trousers, for the 4 turns the new status would have lasted (status_end_weight). */
s32 status_try_heavy(struct ActorPart *obj, s32 chance)
{
    u16 oldBits;

    if (obj->status & STATUS_HEAVY)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    oldBits = obj->status;
    obj->status = oldBits & ~STATUS_WEIGHT & 0xFFFF;
    if ((oldBits & STATUS_LIGHT) == 0)
    {
        if (!obj->turns.b.flags.bits.poseCached)
        {
            obj->lowestPose = enemy_front_sprite(&obj->body);
            obj->turns.bits.poseCached = 1;
        }
        obj->markFrame = 0xFF;
        obj->markTimer = 1;
        obj->unk12A = 1;
        obj->status |= STATUS_HEAVY;
    }
    else if ((u8)(obj->gearEffect[1] - GEAR_EFFECT_LIGHT) > GEAR_EFFECT_HEAVY - GEAR_EFFECT_LIGHT)
    {
        return 1;
    }
    obj->turns.bits.weight = 4;
    return 1;
}

/* The same the other way round */
s32 status_try_light(struct ActorPart *obj, s32 chance)
{
    u16 oldBits;

    if (obj->status & STATUS_LIGHT)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    oldBits = obj->status;
    obj->status = oldBits & ~STATUS_WEIGHT & 0xFFFF;
    if ((oldBits & STATUS_HEAVY) == 0)
    {
        if (!obj->turns.b.flags.bits.poseCached)
        {
            obj->lowestPose = enemy_front_sprite(&obj->body);
            obj->turns.bits.poseCached = 1;
        }
        obj->markFrame = 0xFF;
        obj->markTimer = 1;
        obj->unk12A = 1;
        obj->status |= STATUS_LIGHT;
    }
    else if ((u8)(obj->gearEffect[1] - GEAR_EFFECT_LIGHT) > GEAR_EFFECT_HEAVY - GEAR_EFFECT_LIGHT)
    {
        return 1;
    }
    obj->turns.bits.weight = 4;
    return 1;
}

static inline void motion_prepare(struct ActorPart *obj)
{
    if (!obj->turns.b.flags.bits.poseCached)
    {
        obj->lowestPose = enemy_front_sprite(&obj->body);
        obj->turns.b.flags.bits.poseCached = 1;
    }
    obj->statMark = 0xFF;
}

/* `factor` (8.8) becomes powScale for 5 turns. A factor of 1 or more always works; a lower one needs a roll,
 * from whose chance an enemy takes a third of what its class in gStatChancePct lacks to 100% (0%: it is
 * immune). */
s32 status_change_pow(struct ActorPart *obj, u16 factor, s32 chance)
{
    s32 resist;
    s32 roll;

    if (factor <= 0xFF)
    {
        if (obj->id < 0)
        {
            roll = rand_below(100, mt19937_next());
            if (chance < roll)
            {
                return 0;
            }
        }
        else
        {
            resist = 100 - gStatChancePct[obj->template->status.byte & 3];
            if (resist == 100)
            {
                return 0;
            }
            if (resist != 0)
            {
                s32 odds = chance - resist / 3;
                s32 hit;

                roll = rand_below(100, mt19937_next());
                hit = 1;
                if (odds < roll)
                {
                    hit = 0;
                }
                if (hit == 0)
                {
                    return 0;
                }
            }
            motion_prepare(obj);
        }
        obj->status = (obj->status & ~STATUS_POW) | STATUS_POW_DOWN;
    }
    else
    {
        if (obj->id >= 0)
        {
            motion_prepare(obj);
        }
        obj->status = (obj->status & ~STATUS_POW) | STATUS_POW_UP;
    }
    obj->powScale = factor;
    obj->turns.bits.pow = 5; /* turns left */
    return 1;
}

s32 status_change_def(struct ActorPart *obj, u16 factor, s32 chance)
{
    s32 resist;
    s32 roll;

    if (factor <= 0xFF)
    {
        if (obj->id < 0)
        {
            roll = rand_below(100, mt19937_next());
            if (chance < roll)
            {
                return 0;
            }
        }
        else
        {
            resist = 100 - gStatChancePct[obj->template->status.byte & 3];
            if (resist == 100)
            {
                return 0;
            }
            if (resist != 0)
            {
                s32 odds = chance - resist / 3;
                s32 hit;

                roll = rand_below(100, mt19937_next());
                hit = 1;
                if (odds < roll)
                {
                    hit = 0;
                }
                if (hit == 0)
                {
                    return 0;
                }
            }
            motion_prepare(obj);
        }
        obj->status = (obj->status & ~STATUS_DEF) | STATUS_DEF_DOWN;
    }
    else
    {
        if (obj->id >= 0)
        {
            motion_prepare(obj);
        }
        obj->status = (obj->status & ~STATUS_DEF) | STATUS_DEF_UP;
    }
    obj->defScale = factor;
    obj->turns.bits.def = 5; /* turns left */
    return 1;
}

s32 status_change_speed(struct ActorPart *obj, u16 factor, s32 chance)
{
    s32 resist;
    s32 roll;

    if (factor <= 0xFF)
    {
        if (obj->id < 0)
        {
            roll = rand_below(100, mt19937_next());
            if (chance < roll)
            {
                return 0;
            }
        }
        else
        {
            resist = 100 - gStatChancePct[obj->template->status.byte & 3];
            if (resist == 100)
            {
                return 0;
            }
            if (resist != 0)
            {
                s32 odds = chance - resist / 3;
                s32 hit;

                roll = rand_below(100, mt19937_next());
                hit = 1;
                if (odds < roll)
                {
                    hit = 0;
                }
                if (hit == 0)
                {
                    return 0;
                }
            }
            motion_prepare(obj);
        }
        obj->status = (obj->status & ~STATUS_SPEED) | STATUS_SPEED_DOWN;
    }
    else
    {
        if (obj->id >= 0)
        {
            motion_prepare(obj);
        }
        obj->status = (obj->status & ~STATUS_SPEED) | STATUS_SPEED_UP;
    }
    obj->speedScale = factor;
    obj->turns.bits.speed = 5; /* turns left */
    return 1;
}

void status_end_down(struct ActorPart *obj)
{
    if (obj->status & STATUS_DOWN)
    {
        obj->status &= ~STATUS_DOWN;
        obj->turns.bits.down = 0;
        if (obj->id < 0)
        {
            if (!obj->turns.b.flags.bits.statusEnds)
            {
                struct TaskNode *task = blocking_task_add(bro_get_up_start);

                task->obj = obj;
                obj->turns.bits.statusEnds = 1;
            }
        }
        else
        {
            sprite_set_action(&obj->body, -1, -1, 0);
        }
    }
}

/* a figure jump's vertical speed (dh, added to its height) drops by this each frame */
#define FIGURE_JUMP_GRAVITY 0xB3

/* A bro with trousers that make it heavy or light gets that back. */
void status_end_weight(struct ActorPart *obj)
{
    if (obj->turns.word & TURNS_WEIGHT)
    {
        obj->status &= ~STATUS_WEIGHT & 0xFFFF;
        if (obj->id < 0)
        {
            u32 kind = obj->gearEffect[1];
            u32 bits = obj->status;
            u32 next;

            if (kind != GEAR_EFFECT_LIGHT)
            {
                next = bits;
                if (kind == GEAR_EFFECT_HEAVY)
                {
                    next |= STATUS_HEAVY;
                }
            }
            else
            {
                next = STATUS_LIGHT | bits;
            }
            obj->status = next;
            obj->markFrame = 0xFF;
            obj->markTimer = 1;
            obj->unk12A = 1;
            obj->turns.bits.poseCached = 1;
        }
        obj->turns.bits.weight = 0;
    }
}

void bro_get_up_finish(struct TaskNode *owner)
{
    struct ActorPart *obj = owner->obj;
    struct Actor *body = &obj->body;

    if (body->sprite->flags.bits.animDone)
    {
        u32 song;
        s32 index;

        sprite_set_action(body, -1, -1, 0);
        obj->turns.bits.statusEnds = 0;
        owner->fn = NULL;
        index = obj->id;
        song = 0xF5;
        if (index == PART_ID_MARIO)
        {
            song += 0x52;
        }
        sound_stop_song(song);
    }
}

void bro_get_up_start(struct TaskNode *owner)
{
    struct ActorPart *obj = owner->obj;

    if (obj->body.mode.bits.side == SIDE_HERO)
    {
        struct Actor *body = &obj->body;
        s32 index;
        s32 noIndex;
        u32 action;
        u32 slot;

        index = obj->id;
        noIndex = -1;
        action = 0x2057;
        if (index == noIndex)
        {
            action -= 0x2F;
        }
        sprite_set_action(body, 2, action, 0);
        owner->fn = bro_get_up_finish;
        if (obj->id == noIndex)
        {
            slot = 0x147;
        }
        else
        {
            slot = 0xF5;
        }
        play_sound(slot, noIndex);
    }
    else
    {
        obj->turns.bits.statusEnds = 0;
        owner->fn = NULL;
    }
}

void bro_cured_finish(struct TaskNode *owner)
{
    struct ActorPart *obj = owner->obj;
    struct Actor *body = &obj->body;

    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, -1, -1, 0);
        obj->turns.bits.statusEnds = 0;
        owner->fn = NULL;
    }
}

void bro_cured_wait(struct TaskNode *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        s32 remaining = timer - 1;

        owner->timer = remaining;
        if ((remaining << 16) != 0)
        {
            return;
        }
    }
    play_sound(0x151, -1);
    owner->fn = bro_cured_finish;
}

void bro_cured_start(struct TaskNode *owner)
{
    if (!(u8)is_unpacking())
    {
        struct ActorPart *obj = owner->obj;
        struct Actor *body = &obj->body;
        u32 action;
        u32 slot;

        if (obj->id == PART_ID_MARIO)
        {
            action = 0x202B;
        }
        else
        {
            action = 0x205A;
        }
        sprite_set_action(body, 0, action, 0);
        if (obj->id == PART_ID_MARIO)
        {
            slot = 0xF0;
        }
        else
        {
            slot = 0xFE;
        }
        play_sound(slot, -1);
        owner->timer = 0x10;
        owner->fn = bro_cured_wait;
    }
}

/* The bro shakes off the poison: loads the picture first, then plays it. */
void bro_cured_load(struct TaskNode *owner)
{
    struct ActorPart *obj = owner->obj;

    if (obj->body.mode.bits.side == SIDE_HERO)
    {
        s32 index;
        s32 mario;
        u32 action;

        index = obj->id;
        mario = PART_ID_MARIO;
        action = 0x205A;
        if (index == mario)
        {
            action -= 0x2F;
        }
        load_sprite_tiles(action);
        owner->fn = bro_cured_start;
    }
    else
    {
        obj->turns.bits.statusEnds = 0;
        owner->fn = NULL;
    }
}

void status_end_speed_down(struct ActorPart *obj)
{
    if (obj->status & STATUS_SPEED_DOWN)
    {
        obj->status &= ~STATUS_SPEED_DOWN;
        obj->speedScale = 0x100;
    }
}

void status_end_def_down(struct ActorPart *obj)
{
    if (obj->status & STATUS_DEF_DOWN)
    {
        obj->status &= ~STATUS_DEF_DOWN;
        obj->defScale = 0x100;
    }
}

void status_end_pow_down(struct ActorPart *obj)
{
    if (obj->status & STATUS_POW_DOWN)
    {
        obj->status &= ~STATUS_POW_DOWN;
        obj->powScale = 0x100;
    }
}

void status_end_sealed(struct ActorPart *obj)
{
    obj->status &= ~STATUS_SEALED;
}

void status_end_poison(struct ActorPart *obj)
{
    if (obj->status & STATUS_POISONED)
    {
        if (obj->id < 0 && !obj->turns.b.flags.bits.statusEnds)
        {
            struct TaskNode *task = blocking_task_add(bro_cured_load);

            task->obj = obj;
            obj->turns.bits.statusEnds = 1;
        }
        obj->status &= ~STATUS_POISONED;
    }
}

s32 status_try_no_items(struct ActorPart *obj, s32 chance)
{
    if (obj->status & STATUS_NO_ITEMS)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->status = (obj->status & ~STATUS_SEALED) | STATUS_NO_ITEMS;
    obj->turns.bits.sealed = 3;
    return 1;
}

s32 status_try_no_hand(struct ActorPart *obj, s32 chance)
{
    if (obj->status & STATUS_NO_HAND)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->status = (obj->status & ~STATUS_SEALED) | STATUS_NO_HAND;
    obj->turns.bits.sealed = 3;
    return 1;
}

s32 status_try_no_hammer(struct ActorPart *obj, s32 chance)
{
    if (obj->status & STATUS_NO_HAMMER)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->status = (obj->status & ~STATUS_SEALED) | STATUS_NO_HAMMER;
    obj->turns.bits.sealed = 3;
    return 1;
}

s32 status_try_no_jump(struct ActorPart *obj, s32 chance)
{
    if (obj->status & STATUS_NO_JUMP)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->status = (obj->status & ~STATUS_SEALED) | STATUS_NO_JUMP;
    obj->turns.bits.sealed = 3;
    return 1;
}

/* Remembers which sprite of the battler is in front: its marks go before that one. */
void part_cache_front_sprite(struct ActorPart *anim)
{
    if (!anim->turns.b.flags.bits.poseCached)
    {
        anim->lowestPose = enemy_front_sprite(&anim->body);
        anim->turns.bits.poseCached = 1;
    }
}

/* `mask`: STATUS_POW, STATUS_DEF, STATUS_SPEED */
void status_end_stats(struct ActorPart *obj, u32 clearMask)
{
    if (clearMask & STATUS_POW)
    {
        obj->powScale = 0x100;
    }
    if (clearMask & STATUS_DEF)
    {
        obj->defScale = 0x100;
    }
    if (clearMask & STATUS_SPEED)
    {
        obj->speedScale = 0x100;
    }
    obj->status &= ~clearMask;
}

/* A bro that isn't there or can't jump only gets a buzz. */
void bro_jump_try(s32 slot)
{
    struct ActorPart *hero = gWorld->fig[slot];
    struct Sprite *pose;

    if (hero == NULL)
    {
        if (!gWorld->hitFlags.bits.blocksKeys)
            play_sound(0x15F, -1);
        return;
    }
    /* control mode (bits 1-2) must be 1 */
    if (hero->body.mode.bits.side != SIDE_HERO)
    {
        if (!gWorld->hitFlags.bits.blocksKeys)
            play_sound(0x15F, -1);
        return;
    }
    pose = hero->body.sprite;
    if ((pose->anim == 0 || pose->anim == 0xE || pose->anim == 1) &&
        (hero->id != PART_ID_MARIO || SPRITE_ID(pose) == SPRITE_MARIO) &&
        (hero->id != PART_ID_LUIGI || SPRITE_ID(pose) == SPRITE_LUIGI))
    {
        gWorld->displayFlags.bits.heroJumps = 1;
        late_task_add(bro_jump_wait, &hero->body);
    }
}

void bro_jump_wait(struct TaskNode *owner)
{
    struct Actor *obj = owner->obj;
    struct Sprite *sprite;

    gWorld->displayFlags.bits.heroJumps = 1;
    sprite = obj->sprite;
    if (!((sprite->anim == 0 || sprite->anim == 0xE || sprite->anim == 1) &&
          (obj->part->id != PART_ID_MARIO || SPRITE_ID(sprite) == SPRITE_MARIO) &&
          (obj->part->id != PART_ID_LUIGI || SPRITE_ID(sprite) == SPRITE_LUIGI)))
    {
        owner->fn = NULL;
        gWorld->displayFlags.bits.heroJumps = 0;
    }
    else
    {
        enter_task_state(owner, bro_jump_start);
    }
}

void bro_jump_start(struct TaskNode *owner)
{
    struct Actor *obj = owner->obj;

    gWorld->displayFlags.bits.heroJumps = 1;
    if (obj->state != 0)
    {
        gWorld->displayFlags.bits.heroJumps = 0;
        owner->fn = NULL;
        return;
    }
    play_sound(0x2B, -1);
    obj->dh = jump_speed(32 << 8, FIGURE_JUMP_GRAVITY);
    if (obj == &gWorld->active->body)
    {
        sprite_set_action(obj, gWorld->active->body.touchFlags.bits.hitMario ? 5 : 0xA, 0, 0);
    }
    else
    {
        sprite_set_action(obj, 5, 0, 0);
    }
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    owner->fn = bro_jump_rise;
}

void bro_jump_rise(struct TaskNode *owner)
{
    struct Actor *obj = owner->obj;

    gWorld->displayFlags.bits.heroJumps = 1;
    if (obj->state != 0)
    {
        gWorld->displayFlags.bits.heroJumps = 0;
        owner->fn = NULL;
        return;
    }
    obj->dh -= FIGURE_JUMP_GRAVITY;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh > 0)
    {
        return;
    }
    if (obj != &gWorld->active->body)
    {
        sprite_set_action(obj, 6, 0, 0);
    }
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->touchFlags.bits.contact = CONTACT_JUMP;
    owner->fn = bro_jump_fall;
}

void bro_jump_fall(struct TaskNode *owner)
{
    struct Actor *obj = owner->obj;

    gWorld->displayFlags.bits.heroJumps = 1;
    if (obj->state != 0)
    {
        gWorld->displayFlags.bits.heroJumps = 0;
        owner->fn = NULL;
        return;
    }
    obj->dh -= FIGURE_JUMP_GRAVITY;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ > obj->part->homeZ)
    {
        return;
    }
    obj->handlers[0] = 0;
    obj->touchFlags.bits.contact = CONTACT_BODY;
    obj->posZ = obj->part->homeZ;
    if (obj != &gWorld->active->body)
    {
        sprite_set_action(obj, 8, 0, 0);
    }
    owner->fn = bro_jump_land;
}

void bro_jump_land(struct TaskNode *owner)
{
    struct Actor *obj = owner->obj;

    gWorld->displayFlags.bits.heroJumps = 1;
    if (obj->state != 0)
    {
        gWorld->displayFlags.bits.heroJumps = 0;
        owner->fn = NULL;
        return;
    }
    if (obj == &gWorld->active->body)
    {
        u32 flagBits = gWorld->active->body.touchFlags.byte >> 3;
        u32 action = 1;

        action &= ~flagBits;
        sprite_set_action(obj, action, 0, 0);
    }
    else
    {
        if (!obj->sprite->flags.bits.animDone)
        {
            return;
        }
        sprite_set_action(obj, 0, 0, 0);
    }
    gWorld->displayFlags.bits.heroJumps = 0;
    owner->fn = NULL;
}

/* Gives the ring one block for each entry of `kinds` (0x7F: the blank block); without a list there is just the
 * block to go back. A block the bro has picked goes back to its place first. */
void command_ring_fill(struct CommandRing *task)
{
    s32 count;
    s32 kindBase;
    u8 *kinds;
    struct Actor *picked;
    struct Actor *slot;
    s32 kind;
    s32 i;

    count = task->count;
    kindBase = task->base;
    kinds = task->kinds;
    if (gWorld->affine.bits.movingBlock)
    {
        picked = gWorld->takenBlock[gWorld->affine.bits.movingBlock - 5];
        for (i = 0;; i++)
        {
            if (kinds != NULL)
                kind = kinds[i];
            else
                kind = 5;
            if (kind == 0x7F)
                kind = 4;
            else if (kinds != NULL)
                kind += kindBase;
            if (kind == picked->work.icon.kind)
                break;
        }
        if (gWorld->commandBlocks[i] != NULL)
            actor_release(gWorld->commandBlocks[i]);
        gWorld->commandBlocks[i] = picked;
        gWorld->takenBlock[gWorld->affine.bits.movingBlock - 5] = NULL;
        gWorld->affine.bits.movingBlock = i + 1;
    }
    for (i = 0; i < count; i++)
    {
        slot = gWorld->commandBlocks[i];
        if (slot == NULL)
        {
            slot = actor_spawn(NULL, 0x7001, gWorld->active->body.baseX / 0x100,
                               gWorld->active->body.baseY / 0x100, 0x30, 0, 1);
            slot->drawGroup = 0xFF;
            slot->showFlags.bits.shadow = 1;
            gWorld->commandBlocks[i] = slot;
        }
        if (kinds != NULL)
            kind = kinds[i];
        else
            kind = 5;
        if (kind == 0x7F)
            kind = 4;
        else if (kinds != NULL)
            kind += kindBase;
        slot->work.icon.kind = kind;
        slot->work.icon.state = 0;
    }
    for (i = count; i < 4; i++)
    {
        if (gWorld->commandBlocks[i] != NULL)
            actor_release(gWorld->commandBlocks[i]);
        gWorld->commandBlocks[i] = NULL;
    }
    task->shown = count;
    gWorld->blockRadius = 0;
    gWorld->blockAngle = DIV(gWorld->commandRing->index << 8, count);
    task->fn = command_ring_open;
}

/* Obj.state of a command block (set by command_ring_update) */
#define CMD_BLOCK_STATE_DISABLED 1 /* greyed out: a jump bounces off it but can't pick it */
#define CMD_BLOCK_STATE_PASS_THROUGH 2 /* a jump goes through it */
#define CMD_BLOCK_TOP_Z 0x3000 /* height (8.8) a bro's head reaches when it hits a command block */

extern u8 gCommandLabelTiles[];
/* Per list-window kind (ListWindow.kind & 0xF): the box's tile column, tile row, width and
   height in tiles. */
extern u8 gListWindowX[];
extern u8 gListWindowY[];
extern u8 gListWindowWidth[];
extern u8 gListWindowHeight[];

/* Like draw_number (gfx/sprite_objects.c), inlined, with OBJ palette 11 built in: writes the BCD
 * digits of `tiles` right to left as 8x8 OBJs (tile 0x49 + 2 * digit) ending at x. The palette is
 * a literal here (its 0xFFFFB000 pool constant), not prio << 12. */
static inline void oam_write_tiles_pal11(u32 tiles, s32 x, s32 y, u32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(tiles, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (tiles & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        tiles >>= 4;
    } while (tiles != 0);
    gSys.oamCur = oam;
}

/* The same with the big digit tiles (0xC0 + 2 * digit), no right alignment: what
 * draw_big_number_rolling inlines when it has no angle. */
static inline void oam_write_big_tiles(u32 tiles, s32 x, s32 y)
{
    u16 *oam;

    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (tiles & 0xF) * 2 + 0xC0;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        tiles >>= 4;
    } while (tiles != 0);
    gSys.oamCur = oam;
}

void command_ring_open(struct CommandRing *owner)
{
    command_ring_update(owner);
    if (((gWorld->blockRadius += 0x400) << 16) > 0x1FFF0000)
    {
        gWorld->blockRadius = 0x2000;
        if (gWorld->commandBlocks[gWorld->commandRing->index]->state != NULL)
        {
            owner->fn = command_ring_wait_block;
        }
        else
        {
            gWorld->affine.bits.movingBlock = 0;
            owner->fn = command_ring_update;
        }
    }
}

void command_ring_close(struct CommandRing *owner)
{
    struct Actor *slot;
    s32 i;

    while (owner == NULL)
        ;
    command_ring_update(owner);
    owner->fn = command_ring_close;
    if (((gWorld->blockRadius -= 0x400) << 16) <= 0)
    {
        for (i = 0; i < 5; i++)
        {
            slot = gWorld->commandBlocks[i];
            if (slot != NULL)
            {
                ((struct BlockFlight *)slot->state)->fn = NULL;
                actor_release(slot);
                gWorld->commandBlocks[i] = NULL;
            }
        }
        if (gWorld->commandRing != NULL)
        {
            owner->fn = NULL;
            gWorld->commandRing = NULL;
        }
        gSys.keys[1].interval = 4;
    }
}

/* Turns the ring until the chosen block is in front, places the blocks in perspective and greys out the
 * commands that are not possible now. The chosen one bobs. */
void command_ring_update(struct CommandRing *owner)
{
    struct ActorPart *active;
    struct Actor *slot;
    struct ActorPart *fig;
    s32 activeX;
    s32 activeY;
    s32 timer;
    s32 counter;
    s32 statusSlot;
    s32 scroll;
    s32 scrollTarget;
    s32 delta;
    s32 half;
    s32 i;
    s32 state;
    s32 anim;
    s32 radius;
    s32 sineIdx;
    s32 dx;
    s32 dy;

    active = gWorld->active;
    activeX = active->body.posX;
    activeY = active->body.posY;
    timer = owner->shown;
    counter = (s16)gWorld->blockRadius;
    statusSlot = gWorld->commandRing->index;
    scroll = (s16)gWorld->blockAngle;

    scrollTarget = DIV(statusSlot << 8, timer);
    delta = (scrollTarget - scroll) & 0xFF;
    half = DIV((timer / 2) + 0x20, timer);
    if (delta <= 0x7F)
    {
        if (delta < half)
        {
            scroll = scrollTarget;
        }
        else
        {
            scroll += half;
        }
    }
    else
    {
        delta -= 0x100;
        if (delta > -half)
        {
            scroll = scrollTarget;
        }
        else
        {
            scroll -= half;
        }
    }
    scroll &= 0xFF;
    gWorld->blockAngle = scroll;
    if (timer > 1)
    {
        gSys.keys[1].interval = 8;
    }
    else
    {
        gSys.keys[1].interval = 4;
    }

    for (i = 0; i < 4; i++)
    {
        slot = gWorld->commandBlocks[i];
        if (slot == NULL)
        {
            continue;
        }
        state = 0;
        switch (slot->work.icon.kind)
        {
        case COMMAND_SOLO:
        case 4:
            break;
        case COMMAND_BROS:
            fig = gWorld->fig[0];
            if (fig->body.mode.bits.side != SIDE_HERO || gWorld->fig[1]->body.mode.bits.side != 1 ||
                gWorld->brosCount == 0 || (fig->status & STATUS_NO_TURN) != 0 ||
                (gWorld->fig[1]->status & STATUS_NO_TURN) != 0)
            {
                state = 1;
            }
            break;
        case COMMAND_ITEM:
            if (gWorld->itemCount == 0 || (active->status & STATUS_NO_ITEMS) != 0)
            {
                state = 1;
            }
            break;
        case COMMAND_FLEE:
            if ((gWorld->pickedBattle->flags & BATTLE_NO_FLEE) != 0 ||
                (gWorld->fig[0]->body.mode.bits.side == 1 &&
                 (gWorld->fig[0]->status & STATUS_NO_TURN) != 0) ||
                (gWorld->fig[1]->body.mode.bits.side == 1 && (gWorld->fig[1]->status & STATUS_NO_TURN) != 0))
            {
                state = 1;
            }
            break;
        case 5:
            gWorld->commandRing->index = 0;
            statusSlot = 0;
            if (active->body.target != 0)
            {
                state = 2;
            }
            break;
        }
        slot->work.icon.state = state;
        if (i == gWorld->affine.bits.movingBlock - 1)
        {
            continue;
        }
        anim = slot->work.icon.kind;
        if (anim == 5)
        {
            anim = 4;
        }
        if (state == 1)
        {
            anim += 5;
        }
        if (slot->sprite->anim != anim)
        {
            sprite_set_action(slot, anim, 0, 0);
        }

        if (timer > 1)
        {
            sineIdx = DIV(i << 8, timer) - scroll;
            dx = (counter * (gSineTable[sineIdx & 0xFF] / 64)) / 256;
            dy = (counter * (gCosineTable[sineIdx & 0xFF] / 64)) / 256 - 0x2000;
            radius = DIV(0xC80000, 0xC80 - dy / 16);
            slot->posX = activeX + (dx * radius) / 0x1000;
            slot->posY = activeY + (radius * 25 * 0x400) / 0x1000 - 0x6400;
            slot->targetX = activeX + dx;
            slot->targetY = activeX + dy;
        }
        else
        {
            radius = DIV(0xC80000, 0xC80 - (counter - 0x2000) / 16);
            slot->posX = activeX;
            slot->posY = activeY + (radius * 25 * 0x400) / 0x1000 - 0x6400;
        }

        if (i == statusSlot && state == 0)
        {
            if (owner->hopSpeed != 0)
            {
                slot->posZ += owner->hopSpeed;
                owner->hopSpeed -= 0x80;
                if (((gSineTable[1] / 64) * 2 + 0x3000) >= slot->posZ)
                {
                    slot->timer = state;
                    owner->hopSpeed = state;
                }
            }
            else
            {
                slot->posZ = (gSineTable[(slot->timer++ * 4 + 1) & 0xFF] / 64) * 2 + 0x3000;
            }
        }
        else
        {
            slot->posZ = 0x3000;
        }

        if (state == 2)
        {
            slot->sprite->oam.bits.objMode = 1;
            slot->sprite->scaleX = 0x80;
            slot->sprite->scaleY = 0x80;
        }
        else
        {
            slot->sprite->oam.bits.objMode = 0;
            slot->sprite->scaleX = radius / 0x10;
            slot->sprite->scaleY = radius / 0x10;
        }
        if (i != statusSlot)
        {
            slot->sprite->oam.bits.objMode = 1;
        }
    }
}

/* The words on the blocks: each goes right in front of the sprite of its block. */
void command_ring_draw_labels(void)
{
    struct OamNode *entry;
    struct OamNode *next;
    struct OamNode *prev;
    struct OamNode *anchorPrev;
    struct OamNode *anchor;
    struct Actor *slot;
    struct Sprite *pic;
    s32 i;
    s32 kind;
    s32 posX;
    s32 posY;
    s32 attrX;
    s32 tile;

    entry = gModelCtx->oamCur;
    for (i = 0; i < 5; i++)
    {
        slot = gWorld->commandBlocks[i];
        if (slot != NULL)
        {
            pic = slot->sprite;
            kind = pic->anim;
            if (kind == 5)
            {
                kind = 4;
            }
            if (kind > 4)
            {
                kind -= 5;
            }
            posX = pic->x;
            posY = pic->y;
            tile = gCommandLabelTiles[kind] + 0x5D;
            if (kind == 3)
            {
                attrX = (posX - 8) & 0x1FF;
                entry->attr0 = ((posY - 4) & 0xFF) | 0x4000;
                entry->attr1 = attrX;
            }
            else
            {
                attrX = (posX - 0x10) & 0x1FF;
                entry->attr0 = ((posY - 4) & 0xFF) | 0x4000;
                entry->attr1 = attrX | 0x4000;
            }
            entry->attr2 = tile | 0xD800;
            next = entry->next;
            prev = entry->prev;
            anchor = slot->sprite->oamNodes;
            anchorPrev = anchor->prev;
            entry->attr3 = 0;
            entry->key = anchorPrev->key;
            next->prev = prev;
            prev->next = next;
            entry->prev = anchorPrev;
            entry->next = anchor;
            anchorPrev->next = entry;
            anchor->prev = entry;
            gModelCtx->oamUsed++;
            entry = next;
        }
    }
    gModelCtx->oamCur = entry;
}

struct BlockFlight *command_block_fly(struct Actor *obj, s32 x, s32 y, s32 height, s32 kind)
{
    struct BlockFlight *motion;
    s32 offsetX;
    s32 offsetY;

    motion = (struct BlockFlight *)obj->state;
    if (motion == NULL)
    {
        motion = late_task_add(command_block_fly_step, obj);
        obj->state = (void (*)(struct Actor *))motion;
    }
    arc_through_peak(&offsetX, &offsetY, obj->posZ, height, kind);
    obj->work.vars[2] = offsetX;
    obj->work.vars[3] = offsetY;
    obj->motionSpeed = DIV(0x2CC000, offsetX / 32 * offsetX / 64);
    obj->targetX = x;
    obj->targetY = y;
    obj->targetZ = height;
    obj->ground = kind;
    obj->dhStep = obj->sprite->scaleX;
    motion->startX = obj->baseX / 256;
    motion->startY = obj->baseY / 256;
    motion->progress = 0;
    return motion;
}

/* On a straight line, in an arc and growing to full size */
void command_block_fly_step(struct BlockFlight *task)
{
    struct Actor *obj;
    struct Sprite *pic;
    s32 progress;
    s32 t;
    s32 frac;
    s32 fromX;
    s32 fromY;
    s32 toX;
    s32 toY;
    s32 startScale;

    obj = task->obj;
    progress = (u16)obj->motionSpeed + task->progress;
    task->progress = progress;
    if ((progress << 16) > 0x40000000)
    {
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        obj->sprite->scaleX = 0x100;
        obj->sprite->scaleY = 0x100;
        task->fn = NULL;
        obj->state = NULL;
    }
    else
    {
        t = (s16)task->progress;
        fromX = task->startX << 8;
        fromY = task->startY << 8;
        toX = obj->targetX;
        toY = obj->targetY;
        /* the part of the way done, 0x100 = all */
        frac = t / 0x40;
        obj->posX = fromX + (frac * (toX - fromX)) / 0x100;
        obj->posY = fromY + (frac * (toY - fromY)) / 0x100;
        obj->posZ = parabola_height(t, obj->work.vars[2], obj->work.vars[3], obj->ground);
        startScale = obj->dhStep;
        pic = obj->sprite;
        pic->scaleY = pic->scaleX = startScale + (frac * (0x100 - startScale)) / 0x100;
    }
}

/* Left and right turn the ring by one block. */
s32 command_ring_move_cursor(u32 cursor, u32 count)
{
    s32 sel;
    s32 next;

    sel = cursor & 0x7F;
    if (gWorld->affine.bits.movingBlock == 0 &&
        (gWorld->commandBlocks[sel] == NULL || gWorld->commandBlocks[sel]->state == NULL) &&
        gWorld->active->body.baseZ == 0)
    {
        if ((gSys.keys[1].fired & DPAD_LEFT) != 0 && count != 1)
        {
            next = count - 1;
            if (sel > 0)
            {
                next = sel - 1;
            }
            sel = next;
            gWorld->blockAngle -= 1;
            play_sound(0x78, -1);
        }
        if ((gSys.keys[1].fired & DPAD_RIGHT) != 0 && count != 1)
        {
            next = count - 1;
            sel = (sel < next) ? sel + 1 : 0;
            gWorld->blockAngle += 1;
            play_sound(0x78, -1);
        }
    }
    gWorld->commandRing->index = sel;
    return sel;
}

/* The bro that jumps bumps its head against the block. Returns 1 when that picks the block, -1 when it is the
 * one to go back, 0 otherwise. */
s32 command_block_check_hit(u32 slot)
{
    struct Actor *block;
    struct Actor *bro;
    s32 topZ;

    block = gWorld->commandBlocks[slot];
    if (gWorld->affine.bits.movingBlock != 0)
    {
        return 0;
    }
    if (block == NULL)
    {
        return 0;
    }
    if (block->state != NULL)
    {
        return 0;
    }
    if (block->work.icon.state == CMD_BLOCK_STATE_PASS_THROUGH)
    {
        return 0;
    }
    bro = &gWorld->active->body;
    if (bro->dh < 0)
    {
        return 0;
    }
    topZ = CMD_BLOCK_TOP_Z - (part_height(bro->part) << 8);
    if (bro->posZ < topZ)
    {
        return 0;
    }
    bro->posZ = topZ;
    bro->dh = -bro->dh / 2;
    if (block->work.icon.state == CMD_BLOCK_STATE_DISABLED)
    {
        return 0;
    }
    if (block->work.icon.kind == 4)
    {
        return -1;
    }
    if (block->work.icon.kind > 4)
    {
        if (block->work.icon.kind == 5)
        {
            return -1;
        }
    }
    play_sound(0x77, -1);
    return 1;
}

/* Squeezes the sprites of OAM affine slot `slot` to height / 0x100 of their height */
static inline void set_affine_height(s32 slot, s32 height)
{
    struct OamAffineParams *affine = OAM_AFFINE(slot);

    affine->pa = 0x100;
    affine->pb = 0;
    affine->pc = 0;
    affine->pd = DIV(0x10000, height);
}

/* One number rolls over to the next, as on a drum: the old one turns away while the new one turns in (`angle`
 * 0-0x40). */
void draw_big_number_rolling(u32 hiDigits, u32 loDigits, s32 x, s32 y, u32 angle)
{
    if (angle == 0)
    {
        oam_write_big_tiles(hiDigits, x, y);
    }
    else
    {
        u16 *oam;
        s32 startX;
        s32 startY;
        s32 sine;
        s32 cosine;
        s32 affineSlot;

        oam = gSys.oamCur;
        startX = x;
        startY = y;
        sine = gSineTable[angle & 0xFF] / 64;
        cosine = gCosineTable[angle & 0xFF] / 64;
        affineSlot = gWorld->affine.bits.affineNext;
        set_affine_height(affineSlot, sine);
        y = (y - cosine * 5 / 256) & 0xFF;
        do
        {
            s32 tile = (hiDigits & 0xF) * 2 + 0xC0;

            x = (x - 8) & 0x1FF;
            oam[0] = y | 0x8100;
            oam[1] = x | (affineSlot << 9);
            oam[2] = tile | 0xB000;
            oam += 4;
            hiDigits >>= 4;
        } while (hiDigits != 0);
        affineSlot--;
        set_affine_height(affineSlot, cosine);
        y = (startY + sine * 5 / 256) & 0xFF;
        x = startX;
        do
        {
            s32 tile = (loDigits & 0xF) * 2 + 0xC0;

            x = (x - 8) & 0x1FF;
            oam[0] = y | 0x8100;
            oam[1] = x | (affineSlot << 9);
            oam[2] = tile | 0xB000;
            oam += 4;
            loDigits >>= 4;
        } while (loDigits != 0);
        gWorld->affine.bits.affineNext = affineSlot - 1;
        gSys.oamCur = oam;
    }
}

/* The same with small digits, and only the digits that change roll. */
void draw_number_rolling(u32 hiDigits, u32 loDigits, s32 x, s32 y, u32 angle)
{
    angle &= 0x3F;
    if (angle == 0)
    {
        oam_write_tiles_pal11(hiDigits, x, y, 0);
    }
    else
    {
        u16 *oam;
        s32 x0;
        s32 y0;
        s32 sine;
        s32 cosine;
        s32 affineSlot;
        s32 attr0;
        s32 hiRest;
        s32 loRest;

        oam = gSys.oamCur;
        x0 = x;
        y0 = y;
        sine = gSineTable[angle & 0xFF] / 64;
        cosine = gCosineTable[angle & 0xFF] / 64;
        affineSlot = gWorld->affine.bits.affineNext;
        set_affine_height(affineSlot, sine);
        attr0 = (y - cosine * 7 / 256) & 0xFF;
        hiRest = hiDigits;
        loRest = loDigits;
        do
        {
            if ((hiRest & 0xF) != (loRest & 0xF))
            {
                s32 tile = (hiRest & 0xF) * 2 + 0x49;

                x = (x - 8) & 0x1FF;
                oam[0] = attr0 | 0x8100;
                oam[1] = x | (affineSlot << 9);
                oam[2] = tile | 0xB000;
                oam += 4;
            }
            hiRest >>= 4;
            loRest >>= 4;
        } while (hiRest != 0);
        affineSlot--;
        set_affine_height(affineSlot, cosine);
        attr0 = (y0 + sine * 7 / 256) & 0xFF;
        x = x0;
        do
        {
            s32 tile = (loDigits & 0xF) * 2 + 0x49;

            x = (x - 8) & 0x1FF;
            if ((hiDigits & 0xF) != (loDigits & 0xF))
            {
                oam[0] = attr0 | 0x8100;
                oam[1] = (affineSlot << 9) | x;
            }
            else
            {
                oam[0] = y0 | 0x8000;
                oam[1] = x;
            }
            oam[2] = tile | 0xB000;
            oam += 4;
            hiDigits >>= 4;
            loDigits >>= 4;
        } while (loDigits != 0);
        gWorld->affine.bits.affineNext = affineSlot - 1;
        gSys.oamCur = oam;
    }
}

void draw_battle_number_scaled(u32 digits, s32 x, s32 y, s32 scale, s32 alignRight)
{
    u16 *oam;
    s32 slot;
    s32 invScale;
    struct OamAffineParams *affine;

    if (scale <= 0)
        return;
    if (scale > 0xFF)
    {
        oam_write_tiles_pal11(digits, x, y, 0);
        return;
    }
    oam = gSys.oamCur;
    slot = gWorld->affine.bits.affineNext--;
    invScale = DIV(0x10000, scale);
    affine = OAM_AFFINE(slot);
    affine->pa = invScale;
    affine->pb = 0;
    affine->pc = 0;
    affine->pd = scale;
    y = (y - 8) & 0xFF;
    x -= 4;
    if (alignRight != 0)
        x = number_right_edge(digits, x);
    do
    {
        s32 glyphTile = (digits & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8300;
        oam[1] = x | (slot << 9);
        oam[2] = glyphTile | 0xB000;
        oam += 4;
        digits >>= 4;
    } while (digits != 0);
    gSys.oamCur = oam;
}

/* The hand that points at a target or a line of a list: glides to the place. Its picture is one further in
 * Luigi's turn. */
void cursor_place(s32 x, s32 y, s32 z, s32 mode, u32 kind)
{
    struct Actor *obj;
    struct Sprite *picBits;
    s32 action;
    s32 handle;
    s32 curX;
    s32 *posH;
    s32 *posY;
    s32 *posX;

    action = mode;
    obj = gWorld->cursor;
    if (gWorld->active == gWorld->slots[SLOT_LUIGI])
    {
        action += 1;
    }
    if (obj == NULL)
    {
        obj = actor_spawn(NULL, (u16)kind, x, y, z, 0, 1);
        obj->flags.bits.noShadow = 1;
        sprite_set_action(obj, action, 0, 0);
        obj->drawGroup = 0x80;
        gWorld->cursor = obj;
    }
    else
    {
        if (obj->sprite->flags.bits.hidden)
        {
            sprite_show(obj->sprite);
        }
        picBits = obj->sprite;
        picBits->priority.bits.prio3 = 2;
        picBits->priority.bits.prio2 = 2;
        picBits->priority.bits.prio1 = 2;
        picBits->priority.bits.prio0 = 2;
        if (obj->sprite->anim != action)
        {
            sprite_set_action(obj, action, 0, 0);
        }
    }
    x <<= 8;
    y <<= 8;
    z <<= 8;
    curX = obj->targetX;
    posX = &obj->targetX;
    posY = &obj->targetY;
    posH = &obj->targetZ;
    if (curX != x || *posY != y || *posH != z)
    {
        *posX = x;
        *posY = y;
        *posH = z;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x1000;
        handle = obj->motionLeft;
        start_motion(obj);
        if (handle == 0)
        {
            late_task_add(cursor_glide_step, obj);
        }
    }
}

/* Pictures over 16 point from the right side, the others from above. */
void cursor_point_at_part(struct ActorPart *fig, s32 action)
{
    s32 x;
    s32 y;
    s32 z;

    if (action > 16)
    {
        x = fig->body.baseX / 0x100 + 0x20;
        y = fig->body.baseY / 0x100;
        z = 4;
    }
    else if (fig->body.mode.bits.side == SIDE_OUT)
    {
        x = fig->body.baseX / 0x100 + fig->setup->ofsX;
        y = fig->body.baseY / 0x100 + fig->setup->ofsY;
        z = fig->body.baseZ / 0x100 + 0x10;
    }
    else
    {
        x = fig->body.baseX / 0x100 + fig->setup->ofsX;
        y = fig->body.baseY / 0x100 + fig->setup->ofsY;
        z = fig->body.baseZ / 0x100 + part_height(fig);
    }
    cursor_place(x, y, z, action, 0x7001);
}

/* The lists show 5 lines at once and wrap around. */
void cursor_place_in_list(s32 index, s32 list, s32 highlighted, s32 modeBase)
{
    s16 count;
    s32 top;
    s16 mode;
    s32 x;
    s16 y;
    s32 rowOffset;

    switch (list)
    {
    case LIST_SOLO:
        count = gWorld->soloCount;
        break;
    case LIST_BROS:
        count = gWorld->brosCount;
        break;
    case LIST_ITEMS:
        count = gWorld->itemCount;
        break;
    default:
        break;
    }
    if (count > 5)
    {
        top = gWorld->listRow[list];
        index = index - gWorld->listScroll[list];
        if (index < 0)
        {
            index += count;
        }
        if (index - 1 > top)
        {
            index = top - 1;
        }
        if ((u32)index > 4)
        {
            index = top;
        }
    }
    gWorld->listRow[list] = index;
    if (highlighted != 0)
    {
        mode = modeBase + 9;
    }
    else
    {
        mode = 0xB;
    }
    x = (gListWindowX[list] << 3) + 4 + battle_map_camera_x(gWorld->battleMap);
    y = battle_map_camera_y(gWorld->battleMap);
    rowOffset = index * 0xB + (gListWindowY[list] << 3);
    cursor_place(x, 0, y - rowOffset - 0x18, mode, 0x7001);
}

/* A 2-frame OBJ tile animation: each frame is 8 tiles (0x100 bytes) of a 16-tile block in gWorkBuf,
 * copied to the same OBJ VRAM tiles. gWorld->uploadState counts the frames down. */
#define ANIM_TILES_VRAM 0x060113A0 /* OBJ VRAM the current frame is copied to */
#define ANIM_FRAME_BYTES 0x100 /* 8 tiles of 4bpp */
#define ANIM_PERIOD 0x26 /* frames per animation cycle */
#define ANIM_SECOND_HALF 0x13 /* countdown value that shows the second frame */

/* The icon for the level of a Bros. Attack in its list has two pictures that take turns. */
void bros_level_icon_step(u16 block)
{
    u8 countdown;

    countdown = gWorld->uploadState;
    if (countdown == 0)
    {
        dma_copy_or_queue(gWorkBuf->lines.tiles.animTiles[block * 16], (void *)ANIM_TILES_VRAM,
                          ANIM_FRAME_BYTES, 0x20, 0);
        gWorld->uploadState = ANIM_PERIOD;
    }
    else if (countdown == ANIM_SECOND_HALF)
    {
        dma_copy_or_queue((u8 *)gWorkBuf->lines.tiles.animTiles + (((block << 4) + 8) << 5),
                          (void *)ANIM_TILES_VRAM, ANIM_FRAME_BYTES, 0x20, 0);
    }
    gWorld->uploadState--;
}

/* If the text is wider than the window it scrolls from 90 frames on. */
void hint_window_show_text(struct HintWindow *owner)
{
    void *tiles;
    struct TextPrinter *voice;
    u8 *text;
    s16 more;

    owner->scroll = 0x40;
    owner->holdTime = 0;
    tile_slot_set(gWorld->tileWindow, 4, 0, 0xf, 0x11, 0x11, 2);
    tile_slot_draw_frame(gWorld->tileWindow, 5, 4, 4);
    tile_slot_fill(gWorld->tileWindow, 4, 0x90);
    tiles = tile_slot_tiles(gWorld->tileWindow, 4);
    voice = &gWorld->hintText;
    text_printer_setup(voice, tiles, 0x11, 0, 0, 0, 1, 2, 1, 3);
    text = next_text_id();
    owner->fits = measure_text(3, text, 0) < 0x68;
    /* gMemRoutines + 0: the IWRAM fill routine (value, dst, bytes) */
    MEM_FILL(0, tiles, 0x440);
    voice->text = text;
    voice->x = 0;
    voice->y = 0xd;
    voice->inLine = 1;
    do
    {
        if ((s8)voice->x < 0)
            break;
        more = text_print_char(voice);
    } while (more != 0);
    gWorld->displayFlags.bits.textChanged = 0;
    owner->fn = hint_window_step;
    owner->holdTime = 90;
}

/* Each 8 pixels the text moves one tile to the left and the next letters are drawn into the free column. 10
 * columns after its end the next text starts. */
void hint_window_scroll_text(struct RasterNode *owner)
{
    struct HintWindow *timerObj;
    struct TextPrinter *voice;
    u32 *tiles;
    s16 more;
    u16 timerNext;

    timerObj = gWorld->hintWindow;
    timerNext = timerObj->scroll;
    if (timerObj->scroll > 0x7FF)
    {
        timerNext -= 0x800;
        timerObj->scroll = timerNext;
        /* the text moves one tile to the left, the last column is cleared */
        tiles = tile_slot_tiles(gWorld->tileWindow, 4);
        MEM_COPY(tiles + 8, tiles, 0x420);
        CLEAR_TILE(tiles, 0x10);
        CLEAR_TILE(tiles, 0x21);
        voice = &gWorld->hintText;
        if (*voice->text != 0)
        {
            voice->x -= 8;
            do
            {
                if ((s8)voice->x < 0)
                {
                    break;
                }
                more = text_print_char(voice);
            } while (more != 0);
            owner->ticks = 0;
        }
        else if (++owner->ticks > 10)
        {
            voice->text = next_text_id();
        }
    }
}

/* Draws the list again, one line after the other as time allows. */
void list_window_show(s32 kind)
{
    struct ListWindow *effect;

    effect = gWorld->listWindow;
    if (effect != NULL)
    {
        effect->fn = list_window_fill;
    }
    else
    {
        effect = draw_task_add(list_window_fill, NULL);
        effect->kind = -1;
    }
    gWorld->listWindow = effect;
    effect->scroll = 0;
    effect->row = 0;
    if ((effect->kind & 0xF) != (kind & 0xF))
    {
        switch (kind)
        {
        case LIST_SOLO:
            effect->items = gWorld->soloAttacks;
            break;
        case LIST_BROS:
            effect->items = gWorld->brosAttacks;
            break;
        case LIST_ITEMS:
            effect->items = gWorld->items;
            break;
        }
        effect->kind = kind | 0x80000000;
    }
}

/* Scrolls BG2 to the list and shows it only inside the frame. */
void list_window_set_registers(void)
{
    struct ListWindow *effect;
    vu16 *win;
    u32 kind;
    s32 scrollY;

    effect = gWorld->listWindow;
    kind = effect->kind & 0xF;
    if (effect->scroll <= 0x3F)
    {
        scrollY = 8;
    }
    else
    {
        scrollY = effect->scroll / 0x100;
    }
    REG_BG2HOFS = 0;
    REG_BG2VOFS = scrollY - 3;
    REG_WININ = WIN_ALL_LAYERS | WIN_OTHER(WIN_ALL_LAYERS);
    REG_WINOUT = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ | WIN_EFFECTS | WIN_OTHER(WIN_ALL_LAYERS);
    win = (vu16 *)REG_ADDR_WIN1H;
    *win = ((gListWindowX[kind] + gListWindowWidth[kind] - 1) << 3) | ((gListWindowX[kind] + 1) << 11);
    win += 2;
    *win = ((gListWindowY[kind] + gListWindowHeight[kind] - 1) << 3) | ((gListWindowY[kind] + 1) << 11);
}

/* A figure's handle: the target pointer stored for it is its Fig record at +8. */
static inline struct Actor *fig_handle(struct ActorPart *f)
{
    return &f->body;
}

extern u32 *gTextLangTable[];

static inline struct TileWindow *world_slot4(void)
{
    return gWorld->tileWindow;
}

/* Pixel height of `rows` list rows (11 pixels each), stored in `dst`. */
#define LIST_PIXELS(dst, rows) \
    do                         \
    {                          \
        (dst) = (rows);        \
        (dst) *= 11;           \
    } while (0)

/* Draws the lines of the list, grey when the entry can't be used now, until the scanline is over 0x46 and goes
 * on in the next frame. */
void list_window_fill(struct ListWindow *obj)
{
    void *bank;
    s32 count;
    u8 *items;
    s16 scroll;
    s32 kind;
    s32 row;
    s32 idx;
    s32 item;
    u32 vslot;

    kind = obj->kind & 0xF;
    bank = gWorld->tileBank;
    row = obj->row;
    items = obj->items;
    switch (kind)
    {
    case LIST_SOLO:
        count = gWorld->soloCount;
        obj->count = count;
        break;
    case LIST_BROS:
        count = gWorld->brosCount;
        obj->count = count;
        break;
    case LIST_ITEMS:
        count = gWorld->itemCount;
        obj->count = count;
        break;
    }
    if (row == 0)
    {
        MEM_FILL(0, bank, 0x10E0);
    }
    scroll = gWorld->listScroll[kind];

    while (1)
    {
        idx = scroll + row;
        if (idx >= count)
        {
            idx -= count;
        }
        item = items[idx];

        switch (kind)
        {
        case LIST_SOLO:
        {
            struct ActorPart *active = gWorld->active;
            u32 pal;

            if ((row == 0 && (active->status & STATUS_NO_JUMP)) ||
                (row == 1 && (active->status & STATUS_NO_HAMMER)) ||
                (row == 2 && (active->status & STATUS_NO_HAND)))
            {
                pal = 3;
            }
            else
            {
                pal = 1;
            }
            draw_text(bank, 9, 0, row * 0xB + 1, (u8 *)gTextLangTable[gSys.lang][item], pal);
            break;
        }
        case 1:
        {
            struct ActorPart *active = gWorld->active;
            struct BrosAttack *attack = &gWorld->brosAttackRows[item];
            u32 pal;
            u32 y;
            s32 frame;

            if ((gWorld->brosLevels >> (item << 1)) & 2)
            {
                frame = attack->cost;
            }
            else
            {
                frame = attack->costEarly;
            }
            if (frame > active->bp ||
                (((active->status & STATUS_SEALED) >> 12) & (item > 2 ? (item <= 5 ? 2 : 4) : 1)))
            {
                pal = 3;
            }
            else
            {
                pal = 1;
            }
            y = row * 0xB + 1;
            draw_text(bank, 0xC, 0, y, (u8 *)attack->text[gSys.lang][0], pal);
            draw_text_number(bank, 0xC, 0x60, y, frame, pal, 1, NULL);
            break;
        }
        case 2:
        {
            u32 heroValue;
            u32 pal;
            u32 marked;
            s32 slot;
            u32 y;

            heroValue = gParty->items[item];
            pal = 3;
            if (heroValue != 0)
            {
                pal = 1;
            }
            marked = 0;
            for (slot = 0; slot < 2; slot++)
            {
                struct ActorPart *fig = gWorld->fig[slot];

                if (fig == NULL)
                {
                    continue;
                }
                switch (gItemTable[item].kind)
                {
                case ITEM_KIND_HEAL_HP:
                    if (fig->body.mode.bits.side == SIDE_HERO && fig->hp < fig->maxHp)
                    {
                        marked = 1;
                    }
                    break;
                case ITEM_KIND_REVIVE:
                    if (fig->body.mode.bits.side == SIDE_OUT)
                    {
                        marked = 1;
                    }
                    break;
                case ITEM_KIND_HEAL_BP:
                    if (fig->body.mode.bits.side == SIDE_HERO && fig->bp < fig->maxBp)
                    {
                        marked = 1;
                    }
                    break;
                case ITEM_KIND_HEAL_HP_BP:
                    if (fig->body.mode.bits.side == SIDE_HERO &&
                        (fig->hp < fig->maxHp || fig->bp < fig->maxBp))
                    {
                        marked = 1;
                    }
                    break;
                case ITEM_KIND_CURE:
                    if (fig->body.mode.bits.side == SIDE_HERO)
                    {
                        switch (fig->gearEffect[1])
                        {
                        default:
                            if ((fig->status & STATUS_WEIGHT) != 0 && (fig->turns.word & TURNS_WEIGHT) != 0)
                            {
                                marked = 1;
                            }
                            break;
                        case GEAR_EFFECT_LIGHT:
                            if ((fig->status & STATUS_LIGHT) == 0)
                            {
                                marked = 1;
                            }
                            break;
                        case GEAR_EFFECT_HEAVY:
                            if ((fig->status & STATUS_HEAVY) == 0)
                            {
                                marked = 1;
                            }
                            break;
                        }
                        if ((fig->status & STATUS_CURABLE) != 0)
                        {
                            marked = 1;
                        }
                    }
                    break;
                case ITEM_KIND_BOOST_A:
                case ITEM_KIND_BOOST_B:
                    marked = 1;
                    break;
                }
            }
            if (marked == 0)
            {
                pal = 3;
            }
            y = row * 0xB + 1;
            draw_text(bank, 0xF, 8, y, *gItemTable[item].names[gSys.lang], pal);
            draw_text_number(bank, 0xF, 0x78, y, heroValue, pal, 1, NULL);
            break;
        }
        }

        row++;
        if (count <= row || row > 4)
        {
            if ((s32)obj->kind < 0)
            {
                s32 units;
                u32 height;

                obj->kind &= 0x7FFFFFFF;
                obj->row = 0;
                switch (kind)
                {
                case LIST_SOLO:
                {
                    u32 pixels;

                    LIST_PIXELS(pixels, gWorld->soloCount);
                    height = pixels + 8;
                    units = height >> 3;
                    break;
                }
                case 1:
                {
                    u32 pixels;

                    LIST_PIXELS(pixels, gWorld->brosCount);
                    height = pixels + 8;
                    units = height >> 3;
                    break;
                }
                case 2:
                {
                    u32 pixels;

                    LIST_PIXELS(pixels, gWorld->itemCount);
                    height = pixels + 8;
                    units = height >> 3;
                    break;
                }
                }
                tile_slot_set(gWorld->tileWindow, 2, 0, gListWindowX[kind] + 1, gListWindowY[kind] + 1,
                              gListWindowWidth[kind], gListWindowHeight[kind] - 2 < units ? 9 : units + 2);
                tile_slot_draw_frame(gWorld->tileWindow, 3, 2, 2);
                tile_slot_fill(gWorld->tileWindow, 2, 0x90);
                obj->fn = list_window_upload;
            }
            else
            {
                list_window_upload(obj);
            }
            break;
        }
        if (vcount_store((u8 *)&vslot) > 0x46)
        {
            obj->row = row;
            break;
        }
    }
    list_window_draw_sprites(obj);
}

/* The icons, the arrows for more lines, and the scroll position that keeps the cursor in sight */
void list_window_draw_sprites(struct ListWindow *list)
{
    s32 kind;
    s8 *scroll;
    s32 sel;

    kind = list->kind & 0xF;
    scroll = &gWorld->listScroll[kind];
    switch (kind)
    {
    case LIST_SOLO:
        sel = gWorld->soloCursor & CURSOR_ENTRY;
        break;
    case LIST_BROS:
    {
        u16 *oam;
        s32 top;

        sel = gWorld->brosCursor & CURSOR_ENTRY;
        oam = gSys.oamCur;
        top = gListWindowY[1] * 8;
        *oam++ = ((gWorld->listRow[LIST_BROS] * 11 + top + 6) & 0xFF) | 0x4000;
        *oam++ = ((gListWindowX[1] * 8 + 0x68) & 0x1FF) | 0x8000;
        *oam++ = 0xD09D;
        oam++;
        gSys.oamCur = oam;
        break;
    }
    case 2:
    {
        u16 *oam;
        s32 shown;
        s32 i;

        oam = gSys.oamCur;
        shown = gWorld->itemCount;
        if (shown > 5)
            shown = 5;
        for (i = 0; i < shown; i++)
        {
            s32 y = i * 11;
            s32 idx = *scroll + i;
            u32 icon;

            if (idx >= gWorld->itemCount)
                idx -= gWorld->itemCount;
            icon = gItemTable[gWorld->items[idx]].icon;
            *oam++ = (y + 0x21) & 0xFF;
            *oam++ = 0x6E;
            *oam = (icon + 0xA8) | (((icon == 5 || icon == 7) ? 1 : 0) + 11) << 12;
            oam += 2;
        }
        gSys.oamCur = oam;
        sel = gWorld->itemCursor & CURSOR_ENTRY;
        break;
    }
    }
    if ((s16)list->count > 5)
    {
        u16 *oam;
        u16 x;
        u16 y;

        oam = gSys.oamCur;
        x = (gListWindowX[kind] + (gListWindowWidth[kind] >> 1)) * 8;
        y = gListWindowY[kind] * 8;
        *oam++ = y & 0xFF;
        *oam++ = x = (x + 8) & 0x1FF;
        *oam++ = 0xB0A7;
        oam++;
        *oam++ = (y + (gListWindowHeight[kind] - 1) * 8) & 0xFF;
        *oam++ = x | 0x2000;
        *oam++ = 0xB0A7;
        oam++;
        gSys.oamCur = oam;
        if (gWorld->listRow[kind] == 0)
        {
            if (*scroll == (s16)list->count - 1 && sel == 0)
                return;
            if (sel < *scroll)
            {
                *scroll = sel;
                list_window_show(list->kind);
            }
            else if (*scroll < sel - 4)
            {
                *scroll = sel;
                list_window_show(list->kind);
            }
        }
        else if (gWorld->listRow[kind] == 4)
        {
            if (sel < *scroll && sel + (s16)list->count - 5 == *scroll)
            {
                (*scroll)++;
                if (*scroll >= (s16)list->count)
                    *scroll = 0;
                list_window_show(list->kind);
            }
            else if (*scroll < sel - 4)
            {
                *scroll = sel - 4;
                list_window_show(list->kind);
            }
        }
    }
}

/* At the end it closes the window. */
void hint_window_slide_out(struct RasterNode *obj)
{
    s32 height;
    s32 panelY;
    s32 h;
    s16 slide;
    s32 bottomOfs;
    s32 topOfs;
    s32 scrollA;
    s32 scrollB;
    u32 win;
    vu32 *win0v;

    height = obj->slide + 3;
    obj->slide = height;
    if ((s16)height > 0x20)
    {
        obj->slide = 0x18;
    }
    else if ((s16)height > 0x18)
    {
        obj->slide = 0x20;
        if (gWorld->hintWindow != NULL)
        {
            tile_slot_release(world_slot4(), 4);
            tile_slot_release(world_slot4(), 5);
            gWorld->hintWindow->fn = hint_window_end;
        }
        obj->handler = hint_window_slid_out;
    }
    panelY = (s16)gWorld->hintWindow->windowLine->scroll;
    REG_BG2VOFS = panelY - ((h = obj->slide) + 6);
    REG_BG3VOFS = REG_BUF_BG3VOFS - obj->slide;

    /* WIN0V and WIN1V in one write: bottom edge in the low byte, top edge in the high byte. */
    win0v = (vu32 *)REG_ADDR_WIN0V;
    scrollA = REG_BUF_BG2VOFS;
    slide = obj->slide;
    bottomOfs = slide - 0x99;
    win = scrollA - bottomOfs;
    scrollB = REG_BUF_BG2VOFS;
    topOfs = slide - 0x8E;
    win |= (scrollB - topOfs) << 8;
    win |= ((REG_BUF_BG2VOFS - bottomOfs) | ((REG_BUF_BG2VOFS - topOfs) << 8)) << 16;
    *win0v = win;
}

void info_line_open(void)
{
    struct RasterNode *slideOut;
    u32 zero;

    zero = 0;
    info_line_release();
    tile_slot_set(world_slot4(), 0, zero, 0xD, zero, 0x12, 3);
    tile_slot_draw_frame(world_slot4(), 1, 0, 0);
    tile_slot_draw_text(world_slot4(), 0, 7, 6, (void *)zero, 0x91);
    slideOut = raster_line_add(info_line_slide_in, 0, NULL);
    slideOut->slide = 0x18;
    raster_line_add(info_line_slide_in_gap, 2, NULL)->link = slideOut;
    raster_line_add(info_line_slide_in_end, 0x18, NULL)->link = slideOut;
}

static inline struct HintWindow *get_voice_task(void)
{
    return gWorld->hintWindow;
}

void hint_window_open_sliding(void)
{
    struct RasterNode *windowLine;

    if (get_voice_task() == NULL)
    {
        if (gWorld->hintWindow == NULL)
        {
            gWorld->hintWindow = late_task_add(hint_window_step, NULL);
            gWorld->displayFlags.bits.textChanged = 1;
            windowLine = raster_line_add(hint_window_set_registers, 0x86, hint_window_scroll_text);
            gWorld->hintWindow->windowLine = windowLine;
            windowLine->scroll = REG_BUF_BG2VOFS;
            REG_BUF_WININ = WIN_ALL_LAYERS | WIN_OTHER(WIN_ALL_LAYERS);
            REG_BUF_WINOUT = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ | WIN_EFFECTS | WIN_OTHER(WIN_ALL_LAYERS);
        }
        raster_line_add(hint_window_slide_in, 0x88, NULL)->slide = 0x18;
    }
}

void hint_window_slide_in(struct RasterNode *obj)
{
    u16 prevHeight;
    s32 bgBase;
    s32 prevPlus3;
    s32 height;
    s16 y;
    s32 winTop;
    s32 winBottom;
    s32 leftEdge;
    s32 rightEdge;
    u32 winV;
    vu32 *win0;

    prevHeight = obj->slide;
    height = prevHeight - 3;
    obj->slide = height;
    if ((s16)height <= 0)
    {
        obj->fn = NULL;
    }
    else
    {
        bgBase = (s16)gWorld->hintWindow->windowLine->scroll;
        REG_BG2VOFS = bgBase - (prevPlus3 = prevHeight + 3);
        REG_BG3VOFS = REG_BUF_BG3VOFS - obj->slide;
        win0 = (vu32 *)REG_ADDR_WIN0V;
        leftEdge = REG_BUF_BG2VOFS;
        y = obj->slide;
        winTop = y - 0x99;
        winV = leftEdge - winTop;
        rightEdge = REG_BUF_BG2VOFS;
        winBottom = y - 0x8E;
        winV |= (rightEdge - winBottom) << 8;
        winV |= ((REG_BUF_BG2VOFS - winTop) | ((REG_BUF_BG2VOFS - winBottom) << 8)) << 16;
        *win0 = winV;
    }
}

/* The panel with HP and BP of one bro, or NULL without it. It starts below the screen. */
struct TaskNode *hp_panel_create(u32 index)
{
    struct ActorPart *fig;
    struct TaskNode *marker;

    fig = gWorld->fig[index];
    if (fig == NULL)
    {
        return NULL;
    }
    if (gWorld->hpPanels[index] != NULL)
    {
        return gWorld->hpPanels[index];
    }
    marker = task_list_add(&gWorld->drawTasks, hp_panel_slide_in);
    marker->obj = fig;
    if (gWorld->fig[1] == NULL)
    {
        marker->x = 0x20;
    }
    else if (fig->id == PART_ID_MARIO)
    {
        marker->x = 0x3C;
    }
    else
    {
        marker->x = 4;
    }
    marker->y = 0xA0;
    marker->index = 0;
    marker->step = 0xFFFF;
    gWorld->hpPanels[index] = marker;
    return marker;
}

/* Draws the BCD number `value` as 8x8 digit sprites (tiles 0x49 + 2 * digit, palette 11) ending at x. */
static inline void draw_digits_49(u32 value, u32 x, s32 y)
{
    u16 *oam;

    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamCur = oam;
}

/* Bit `bit` of `mask` is clear. */
static inline u8 bit_clear(s32 mask, s32 bit)
{
    return ((mask >> bit) ^ 1) & 1;
}

/* HP over BP; a value that changed rolls to the new one. The raised and lowered stats show in turn beside it. */
void hp_panel_draw(struct TaskNode *obj)
{
    struct ActorPart *fig = obj->obj;
    s32 pal;
    s32 x;
    s32 y;
    s32 numX;
    s32 nx;
    u16 *oam;
    u16 bits;
    u16 timer;

    if (fig->id == PART_ID_MARIO)
        pal = 11;
    else
        pal = 12;
    x = obj->x;
    y = obj->y;
    if (fig->body.mode.bits.side != SIDE_HERO && (gWorld->displayFlags.byte & 0x80))
        return;
    if (fig->shownHp != fig->hp)
        draw_number_rolling(to_bcd(fig->shownHp), to_bcd(fig->hp), x + 0x14, y - 6, obj->timer);
    else
        draw_digits_49(to_bcd(fig->hp), x + 0x14, y - 6);
    if (fig->shownBp != fig->bp)
    {
        u32 hi;
        u32 lo;

        numX = x + 0x28;
        hi = to_bcd(fig->shownBp);
        lo = to_bcd(fig->bp);
        if (fig->bp < 100)
        {
            nx = numX;
            if (fig->bp < 10)
                nx = x + 0x20;
        }
        else
        {
            nx = x + 0x30;
        }
        draw_number_rolling(hi, lo, nx, y + 6, obj->timer);
    }
    else
    {
        u32 bcd;

        numX = x + 0x28;
        bcd = to_bcd(fig->bp);
        if (fig->bp < 100)
        {
            nx = numX;
            if (fig->bp < 10)
                nx = x + 0x20;
        }
        else
        {
            nx = x + 0x30;
        }
        draw_digits_49(bcd, nx, y + 6);
    }
    timer = obj->timer;
    if (obj->timer > 0)
    {
        obj->timer = timer - 6;
        if ((s16)(timer - 6) <= 0)
        {
            fig->shownHp = fig->hp;
            fig->shownBp = fig->bp;
            obj->timer = 0;
        }
    }
    else if (fig->shownHp != fig->hp || fig->shownBp != fig->bp)
    {
        obj->timer = 0x3A;
    }
    if (gWorld->displayFlags.byte & 0x80)
        return;
    oam = gSys.oamCur;
    bits = fig->status & STATUS_STATS;
    if (bits != 0)
    {
        s16 idx;
        s32 sel;

        if ((gWorld->frameCount & 0x3F) == 0x20)
        {
            do
            {
                u32 next = (u16)obj->step + 1;

                obj->step = next;
                if ((s16)next > 5)
                    obj->step = 0;
            } while (bit_clear(bits >> 2, obj->step));
        }
        idx = obj->step;
        sel = obj->step;
        if (sel >= 0)
        {
            u16 *p = oam;
            s32 bob = 0;
            u32 bobAttr;
            u32 tileAttr;

            oam++;
            if ((gWorld->frameCount & 0x3F) < 0x20)
                bob = 1;
            bobAttr = ((y - 8 + (s8)((sel & 1) ? bob << 1 : -(bob << 1))) & 0xFF) | 0x8000;
            *p = bobAttr;
            *oam++ = (x + 0x27) & 0x1FF;
            *oam = ((idx & 1) * 2 + 0x95) | 0xC000;
            oam += 2;
            *oam++ = (y - 8) & 0xFF;
            *oam++ = ((x + 0x19) & 0x1FF) | 0x4000;
            tileAttr = ((idx / 2) * 4 + 0x89) | (idx <= 3 ? 0xB000 : 0xC000);
            *oam = tileAttr;
            oam += 2;
        }
    }
    else
    {
        obj->step = 0xFFFF;
    }
    *oam++ = (y & 0xFF) | 0x4000;
    *oam++ = (x & 0x1FF) | 0xC000;
    *oam = (pal << 12) | 0x6F;
    gSys.oamCur = oam + 2;
}

/* Only BP (mode 1) or HP (mode 2), with the maximum below */
void hp_panel_draw_with_max(struct TaskNode *obj)
{
    struct ActorPart *fig = obj->obj;
    s32 pal;
    s32 x;
    s32 y;
    s32 cur;
    s32 max;
    s32 shown;
    s32 numX;
    s32 base;
    u32 bcd;
    u16 *oam;
    u32 value;
    s32 dx;
    s32 dy;

    if (fig->id == PART_ID_MARIO)
        pal = 11;
    else
        pal = 12;
    x = obj->x;
    y = obj->y;
    if (fig->body.mode.bits.side != SIDE_HERO && (gWorld->displayFlags.byte & 0x80))
        return;
    if (obj->index == 1)
    {
        cur = fig->bp;
        max = fig->maxBp;
        shown = fig->shownBp;
    }
    else if (obj->index == 2)
    {
        cur = fig->hp;
        max = fig->maxHp;
        shown = fig->shownHp;
    }
    if (shown != cur)
        draw_number_rolling(to_bcd(shown), to_bcd(cur), x + 0x15, y + 4, obj->timer);
    else
        draw_digits_49(to_bcd(cur), x + 0x15, y + 4);

    if (obj->timer > 0)
    {
        obj->timer -= 6;
        if (obj->timer <= 0)
        {
            fig->shownHp = fig->hp;
            fig->shownBp = fig->bp;
            obj->timer = 0;
        }
    }
    else if (fig->shownHp != fig->hp || fig->shownBp != fig->bp)
    {
        obj->timer = 0x3A;
    }

    bcd = to_bcd(max);
    base = x + 0x29;
    if (max < 100)
    {
        numX = base;
        if (max < 10)
            numX = x + 0x21;
    }
    else
    {
        numX = x + 0x31;
    }
    value = bcd;
    dx = numX;
    dy = (y + 4) & 0xFF;

    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0x49;

        dx = (dx - 8) & 0x1FF;
        oam[0] = dy | 0x8000;
        oam[1] = dx;
        oam[2] = tile | 0xB000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamCur = oam;

    if (!(gWorld->displayFlags.byte & 0x80))
    {
        oam[0] = (y & 0xFF) | 0x4000;
        oam[1] = (x & 0x1FF) | 0xC000;
        oam += 2;
        oam[0] = (pal << 12) | 0x6F;
        oam += 2;
        gSys.oamCur = oam;
    }
}

void hp_panel_slide_in(struct TaskNode *obj)
{
    struct ActorPart *fig;
    u16 prevSlide;

    if (gWorld->mode.bits.phase > 1)
    {
        hp_panel_draw(obj);
        prevSlide = obj->y;
        if (obj->y > 0x88)
        {
            obj->y = prevSlide - 4;
            fig = obj->obj;
            if (fig != NULL && fig->body.mode.bits.side != SIDE_HERO)
            {
                fig->body.sprite->y = prevSlide + 0x14;
            }
            if (obj->y > 0x88)
            {
                return;
            }
        }
        obj->y = 0x88;
        obj->fn = hp_panel_draw;
    }
}

void hp_panel_slide_out(struct TaskNode *obj)
{
    struct ActorPart *fig;
    u16 prevSlide;

    hp_panel_draw(obj);
    prevSlide = obj->y;
    if (obj->y <= 0x9F)
    {
        obj->y = prevSlide + 4;
        fig = obj->obj;
        if (fig != NULL && fig->body.mode.bits.side != SIDE_HERO)
        {
            fig->body.sprite->y = prevSlide + 0x1C;
        }
        if (obj->y <= 0x9F)
        {
            return;
        }
    }
    if (obj->obj == gWorld->hpPanels[0]->obj)
    {
        gWorld->hpPanels[0] = NULL;
    }
    else
    {
        gWorld->hpPanels[1] = NULL;
    }
    obj->fn = NULL;
}

/* The sign over a bro in the enemies' turn shows the button and whether it will jump or use the hammer. A new
 * sign shrinks into place. */
void dodge_sign_update(u32 index)
{
    struct TaskNode *obj;
    struct TaskNode *slot;
    struct TaskNode *created;
    struct World *world;
    struct ActorPart *fig;
    struct Sprite *rec;
    s32 frame;
    s32 lastFrame;
    s32 storedState;
    u32 slotOffset;
    u8 *slots;
    u8 *slotBase;
    u8 state;

    world = gWorld;
    slotOffset = index << 2;
    if (world->displayFlags.bits.hidePanels)
    {
        return;
    }
    slots = (u8 *)world->dodgeSigns;
    slot = *(struct TaskNode **)(slots + slotOffset);
    if (slot != NULL)
    {
        obj = slot;
    }
    else
    {
        created = task_list_add(&world->drawTasks, dodge_sign_shrink);
        created->obj = 0;
        created->index = 0;
        slotBase = (u8 *)gWorld->dodgeSigns;
        *(struct TaskNode **)(slotBase + slotOffset) = created;
        obj = created;
    }
    if (obj == NULL)
    {
        return;
    }
    if (gWorld->dodge == 0)
    {
        dodge_sign_release(index);
        return;
    }
    fig = gWorld->fig[index];
    state = gWorld->dodge;
    if (state == DODGE_HAMMER)
    {
        frame = (fig->status & STATUS_NO_HAMMER) ? 0x1D : 0x19;
    }
    else
    {
        frame = (fig->status & STATUS_NO_JUMP) ? 0x1B : 0x17;
    }
    if (frame > 3)
    {
        state |= 0x20;
    }
    lastFrame = frame - 1;
    frame = lastFrame - fig->id;
    storedState = (obj->index >> 1) & 0x1F;
    if (storedState == state)
    {
        return;
    }
    if (obj->obj != NULL)
    {
        rec = obj->obj;
    }
    else
    {
        rec = sprite_create(0x7001, 0, 2, 1);
        obj->obj = rec;
    }
    sprite_set_anim(rec, frame, -1, NULL, 0);
    rec->x = fig->homeX / 0x100 - 0xE;
    rec->y = (fig->homeY - fig->homeZ) / 0x100 - 0x34;
    rec->priority.bits.prio3 = 1;
    rec->priority.bits.prio2 = 1;
    rec->priority.bits.prio1 = 1;
    rec->priority.bits.prio0 = 1;
    if ((fig->status & STATUS_NO_TURN) != 0)
    {
        rec->oam.bits.objMode = 1;
    }
    storedState = (obj->index >> 1) & 0xF;
    if (storedState == gWorld->dodge)
    {
        if (rec->scaleX == 0x100)
        {
            sprite_show(rec);
            obj->fn = dodge_sign_idle;
        }
        else
        {
            rec->flags.bits.hold = 1;
            obj->fn = dodge_sign_shrink;
        }
    }
    else
    {
        rec->scaleY = 0x400;
        rec->scaleX = 0x400;
        rec->flags.bits.hold = 1;
        obj->fn = dodge_sign_shrink;
    }
    obj->index = (state << 1) | index;
}

/* Half transparent while the bro can't dodge */
void dodge_sign_idle(struct TaskNode *obj)
{
    struct Sprite *sprite;
    struct ActorPart *fig;
    struct TaskNode *marker;
    s16 slot;
    s32 translucent;
    s32 slotIdx;

    slot = obj->index & 1;
    if ((gWorld->displayFlags.byte & 0x80) != 0)
    {
        marker = gWorld->dodgeSigns[slot];
        if (marker != NULL)
        {
            hidden_sprite_release(marker->obj);
            gWorld->dodgeSigns[slot] = NULL;
            marker->fn = NULL;
        }
    }
    else
    {
        if (gWorld->dodgeSigns[slot] == NULL)
        {
            return;
        }
        fig = gWorld->fig[slot];
        sprite = obj->obj;
        if (!gWorld->turnFlags.bits.canDodge || (fig->status & STATUS_NO_TURN) != 0)
        {
            translucent = 1;
        }
        else
        {
            translucent = 0;
        }
        sprite->oam.bits.objMode = translucent;
        if (fig->body.mode.bits.side == SIDE_HERO)
        {
            return;
        }
        slotIdx = slot;
        marker = gWorld->dodgeSigns[slotIdx];
        if (marker != NULL)
        {
            hidden_sprite_release(marker->obj);
            gWorld->dodgeSigns[slot] = NULL;
            marker->fn = NULL;
        }
    }
}

void dodge_sign_shrink(struct TaskNode *obj)
{
    struct Sprite *child;
    struct TaskNode *slotObj;
    s32 slot;

    if (gWorld->displayFlags.byte & 0x80)
    {
        slot = obj->index & 1;
        slotObj = gWorld->dodgeSigns[slot];
        if (slotObj != NULL)
        {
            hidden_sprite_release(slotObj->obj);
            gWorld->dodgeSigns[slot] = NULL;
            slotObj->fn = NULL;
        }
    }
    else
    {
        child = obj->obj;
        child->scaleY -= 0x40;
        child->scaleX = child->scaleY;
        if (child->scaleY <= 0x100)
        {
            child->scaleY = 0x100;
            child->scaleX = 0x100;
            child->flags.bits.hold = 0;
            obj->fn = dodge_sign_idle;
        }
        sprite_show(child);
    }
}

/* Moves the target to the nearest one in the direction pressed, or the farthest one the other way when there is
 * none. `mode`: 1 one of the bros or going back (NULL), 3 the other bro, 0x81 the bro itself, else the enemies.
 * Returns 1. */
u8 target_pick_by_dpad(struct ActorPart *actor, s32 mode)
{
    struct Actor *target;
    struct Actor *self;
    struct ActorPart *cand;
    s32 targetX;
    s32 targetY;
    struct ActorPart *bestAhead;
    struct ActorPart *bestBehind;
    s32 bestBehindScore;
    s32 bestScore;
    s32 i;
    s32 k;
    s32 along;
    s32 across;
    s32 distSq;
    s32 score;

    target = actor->body.target;

    for (i = 0; i < 8; i++)
    {
        cand = gWorld->slots[i];
        if (cand->body.mode.bits.side == SIDE_ENEMY)
        {
            bestAhead = cand;
        }
    }

    if (mode == 3)
    {
        if (target == NULL)
        {
            if (gSys.keys[1].fired & 0x80)
            {
                target = fig_handle(other_hero(actor));
            }
        }
        else if (gSys.keys[1].fired & 0x40)
        {
            target = NULL;
        }
    }
    else if (mode == 1)
    {
        self = fig_handle(actor);
        if (target == self && (gSys.keys[1].fired & 0x40))
        {
            target = NULL;
        }
        else if (target == NULL)
        {
            if (gSys.keys[1].fired & 0x80)
            {
                target = self;
            }
        }
        else if (gSys.keys[1].fired & 0xF0)
        {
            if (gWorld->fig[1] != NULL && target == fig_handle(gWorld->fig[0]))
            {
                if (gWorld->fig[1]->body.mode.bits.side == 1)
                {
                    target = fig_handle(gWorld->fig[1]);
                }
            }
            else if (gWorld->fig[0]->body.mode.bits.side == 1)
            {
                target = fig_handle(gWorld->fig[0]);
            }
        }
    }
    else if (mode == 0x81)
    {
        if (gSys.keys[1].fired & 0x40)
        {
            target = NULL;
        }
        else if (gSys.keys[1].fired & 0x80)
        {
            target = fig_handle(actor);
        }
    }
    else if (target == NULL)
    {
        if (gSys.keys[1].fired & 0x10)
        {
            target = gWorld->target;
        }
    }
    else
    {
        targetX = target->baseX / 0x100 + target->part->setup->ofsX;
        targetY = target->baseY / 0x100 + target->part->setup->ofsY;

        bestBehindScore = 0;
        bestScore = 0x7FFFFFFF;
        bestBehind = NULL;
        bestAhead = NULL;

        if (gSys.keys[1].fired & 0x40)
        {
            for (k = 0; k < 8; k++)
            {
                cand = gWorld->slots[k];
                if (cand->body.mode.bits.side == SIDE_OUT)
                {
                    continue;
                }
                along = targetY - cand->body.baseY / 0x100 - cand->setup->ofsY;
                across = cand->body.baseX / 0x100 + cand->setup->ofsX - targetX;
                if (!cand->attackFlags.bits.untargetable && cand->body.mode.bits.side == SIDE_ENEMY)
                {
                    distSq = along * along + across * across;
                    if (along > 0)
                    {
                        score = DIV(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = DIV(along * along, SQRT(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }
        else if (gSys.keys[1].fired & 0x80)
        {
            for (k = 0; k < 8; k++)
            {
                cand = gWorld->slots[k];
                if (cand->body.mode.bits.side == SIDE_OUT)
                {
                    continue;
                }
                along = cand->body.baseY / 0x100 + cand->setup->ofsY - targetY;
                across = cand->body.baseX / 0x100 + cand->setup->ofsX - targetX;
                if (!cand->attackFlags.bits.untargetable && cand->body.mode.bits.side == SIDE_ENEMY)
                {
                    distSq = along * along + across * across;
                    if (along > 0)
                    {
                        score = DIV(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = DIV(along * along, SQRT(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }
        else if (gSys.keys[1].fired & 0x20)
        {
            if (target == gWorld->target)
            {
                target = NULL;
            }
            else
            {
                for (k = 0; k < 8; k++)
                {
                    cand = gWorld->slots[k];
                    if (cand->body.mode.bits.side == SIDE_OUT)
                    {
                        continue;
                    }
                    along = targetX - cand->body.baseX / 0x100 - cand->setup->ofsX;
                    across = cand->body.baseY / 0x100 + cand->setup->ofsY - targetY;
                    if (!cand->attackFlags.bits.untargetable && cand->body.mode.bits.side == SIDE_ENEMY)
                    {
                        distSq = along * along + across * across;
                        if (along > 0)
                        {
                            score = DIV(distSq, along);
                            if (bestScore > score)
                            {
                                bestScore = score;
                                bestAhead = cand;
                            }
                        }
                        else
                        {
                            score = DIV(along * along, SQRT(distSq));
                            if (score > bestBehindScore)
                            {
                                bestBehindScore = score;
                                bestBehind = cand;
                            }
                        }
                    }
                }
            }
        }
        else if (gSys.keys[1].fired & 0x10)
        {
            for (k = 0; k < 8; k++)
            {
                cand = gWorld->slots[k];
                if (cand->body.mode.bits.side == SIDE_OUT)
                {
                    continue;
                }
                along = cand->body.baseX / 0x100 + cand->setup->ofsX - targetX;
                across = cand->body.baseY / 0x100 + cand->setup->ofsY - targetY;
                if (!cand->attackFlags.bits.untargetable && cand->body.mode.bits.side == SIDE_ENEMY)
                {
                    distSq = along * along + across * across;
                    if (along > 0)
                    {
                        score = DIV(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = DIV(along * along, SQRT(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }

        if (bestAhead != NULL)
        {
            target = fig_handle(bestAhead);
        }
        else if (bestBehind != NULL)
        {
            target = fig_handle(bestBehind);
        }
    }

    actor->body.target = target;
    return 1;
}

void dodge_signs_release(void)
{
    struct TaskNode *slot = gWorld->dodgeSigns[0];

    if (slot != NULL)
    {
        hidden_sprite_release(slot->obj);
        gWorld->dodgeSigns[0] = NULL;
        slot->fn = NULL;
    }
    slot = gWorld->dodgeSigns[1];
    if (slot != NULL)
    {
        hidden_sprite_release(slot->obj);
        gWorld->dodgeSigns[1] = NULL;
        slot->fn = NULL;
    }
}

void dodge_sign_release(u32 index)
{
    struct TaskNode *slot = gWorld->dodgeSigns[index];

    if (slot != NULL)
    {
        hidden_sprite_release(slot->obj);
        gWorld->dodgeSigns[index] = NULL;
        slot->fn = NULL;
    }
}

struct TaskNode *dodge_sign_get(u32 index)
{
    struct TaskNode *slot;
    struct TaskNode *node;

    if (gWorld->displayFlags.bits.hidePanels)
    {
        return NULL;
    }
    slot = gWorld->dodgeSigns[index];
    if (slot != NULL)
    {
        return slot;
    }
    node = task_list_add(&gWorld->drawTasks, dodge_sign_shrink);
    node->obj = slot;
    node->index = (u32)slot;
    gWorld->dodgeSigns[index] = node;
    return node;
}

void dodge_signs_update(void)
{
    if (gWorld->fig[0]->body.mode.bits.side == 1)
    {
        dodge_sign_update(0);
    }
    else
    {
        dodge_sign_release(0);
    }
    if (gWorld->fig[1] != NULL)
    {
        if (gWorld->fig[1]->body.mode.bits.side == 1)
        {
            dodge_sign_update(1);
        }
        else
        {
            dodge_sign_release(1);
        }
    }
}

/* Sets how the attack can be dodged (enum DodgeKind) and shows it. */
void dodge_signs_show(u32 state)
{
    gWorld->dodge = state;
    dodge_signs_update();
}

void hp_panel_close(u32 index)
{
    struct TaskNode *mark = gWorld->hpPanels[index];

    if (mark != NULL)
    {
        mark->fn = hp_panel_slide_out;
    }
}

void hp_panels_close(void)
{
    if (gWorld->hpPanels[0] != NULL)
    {
        gWorld->hpPanels[0]->fn = hp_panel_slide_out;
    }
    if (gWorld->hpPanels[1] != NULL)
    {
        gWorld->hpPanels[1]->fn = hp_panel_slide_out;
    }
}

/* 0: HP and BP, 1: BP and its maximum, 2: HP and its maximum */
void hp_panel_set_mode(u32 index, u32 state)
{
    struct TaskNode *mark = gWorld->hpPanels[index];
    void *callback;

    if (mark != NULL && mark->index != state)
    {
        mark->index = state;
        dma_copy_or_queue(gWorld->tileBank + (((state * 3) << 8) + 0x1880), (void *)0x06010DE0, 0x300, 0x20,
                          0);
        switch ((s32)state)
        {
        case 0:
            callback = hp_panel_draw;
            break;
        case 1:
            callback = hp_panel_draw_with_max;
            break;
        case 2:
            callback = hp_panel_draw_with_max;
            break;
        default:
            return;
        }
        mark->fn = callback;
    }
}

void hp_panel_load_tiles(void)
{
    queue_tile_upload(0, map_table_entry(gGlyphIndexTable[7]), gWorld->tileBank + 0x1880, 0x900, NULL, 0);
}

void hp_panels_create(void)
{
    s32 i;

    for (i = 0; i < 2; i++)
        hp_panel_create(i);
}

void info_line_slide_in_end(struct RasterNode *obj)
{
    if (obj->link->fn == NULL)
    {
        obj->fn = NULL;
    }
    else
    {
        REG_BG2VOFS = REG_BUF_BG2VOFS;
        REG_BG3VOFS = REG_BUF_BG3VOFS;
    }
}

void info_line_slide_in_gap(struct RasterNode *obj)
{
    s32 remaining = 0x19 - obj->link->slide;

    obj->line = remaining;
    if ((s16)remaining > 0x17)
    {
        obj->fn = NULL;
    }
    else
    {
        REG_BG2VOFS = REG_BUF_BG2VOFS - 0x18;
        REG_BG3VOFS = REG_BUF_BG3VOFS - 0x18;
    }
}

void info_line_slide_in(struct RasterNode *obj)
{
    s32 offset = obj->slide - 3;

    obj->slide = offset;
    if ((s16)offset <= 0)
    {
        obj->fn = NULL;
    }
    else
    {
        REG_BG2VOFS = REG_BUF_BG2VOFS + offset;
        REG_BG3VOFS = REG_BUF_BG3VOFS + obj->slide;
    }
}

void hint_window_slid_out(struct RasterNode *obj)
{
    *(vs16 *)REG_ADDR_BG2VOFS = -0x1A;
    REG_BG3VOFS = REG_BUF_BG3VOFS - 0x20;
    obj->fn = NULL;
}

void hint_window_start_slide_out(void)
{
    struct RasterNode *child = raster_line_add(hint_window_slide_out, 0x86, NULL);

    child->slide = 0;
}

void info_line_start_slide_out(void)
{
    struct RasterNode *first = raster_line_add(info_line_slide_out, 0, NULL);

    first->slide = 0;
    raster_line_add(info_line_slide_out_end, 0x18, NULL)->link = first;
}

void list_window_close(void)
{
    struct ListWindow *effect = gWorld->listWindow;

    if (effect != NULL)
    {
        gWorld->listWindow = NULL;
        effect->fn = NULL;
        tile_slot_release(gWorld->tileWindow, 2);
        tile_slot_release(gWorld->tileWindow, 3);
    }
}

void list_window_upload(struct ListWindow *obj)
{
    u8 *bank = gWorld->tileBank;
    s32 rows = (s16)obj->count;
    s32 height;
    void *slot;

    if (rows > 5)
    {
        rows = 5;
    }
    slot = gWorld->tileWindow;
    height = (rows * 11 + 8) / 8;
    tile_slot_queue_tiles(slot, 2, bank, 0, gListWindowWidth[obj->kind & 0xF] * height);
    obj->fn = list_window_draw_sprites;
}

void hint_window_end(struct HintWindow *obj)
{
    obj->windowLine->fn = NULL;
    obj->fn = NULL;
    gWorld->hintWindow = NULL;
}

void hint_window_close(void)
{
    if (gWorld->hintWindow != NULL)
    {
        tile_slot_release(gWorld->tileWindow, 4);
        tile_slot_release(gWorld->tileWindow, 5);
        gWorld->hintWindow->fn = hint_window_end;
    }
}

/* At the line where the window starts: it is a part of BG2, moved there and cut out with window 0 and 1. */
void hint_window_set_registers(struct RasterNode *obj)
{
    s32 scroll;

    if (gWorld->hintWindow->scroll <= 0x3F)
    {
        scroll = 8;
    }
    else
    {
        scroll = gWorld->hintWindow->scroll / 0x100;
    }
    *((vu32 *)REG_ADDR_BG2HOFS) = ((u16)(scroll - 7)) | (((s16)obj->scroll - 6) << 16);
    *(vu32 *)REG_ADDR_WININ = 0x3F3B3F3F;
    *(vu32 *)REG_ADDR_WIN0H = 0x7FF07FF0;
    *(vu32 *)REG_ADDR_WIN0V = (REG_BUF_BG2VOFS + 0x99) | ((REG_BUF_BG2VOFS + 0x8E) << 8) |
                              (((REG_BUF_BG2VOFS + 0x99) | ((REG_BUF_BG2VOFS + 0x8E) << 8)) << 16);
}

/* The window slides out, gets the new text and slides in again. */
void hint_window_change_text(struct HintWindow *obj)
{
    struct RasterNode *windowLine = obj->windowLine;

    windowLine->scroll -= 3;
    if (REG_BUF_BG2VOFS - 0xF > (s16)windowLine->scroll)
    {
        windowLine->scroll = REG_BUF_BG2VOFS - 0xF;
        hint_window_show_text(obj);
        obj->fn = hint_window_slide_back;
    }
}

void hint_window_step(struct HintWindow *obj)
{
    if (gWorld->displayFlags.bits.textChanged)
    {
        hint_window_change_text(obj);
    }
    else if (obj->holdTime > 0)
    {
        obj->holdTime--;
    }
    else if (obj->fits == 0)
    {
        obj->scroll += 0x40;
    }
}

void hint_window_open(void)
{
    struct RasterNode *windowLine;

    if (gWorld->hintWindow == NULL)
    {
        gWorld->hintWindow = late_task_add(hint_window_step, NULL);
        gWorld->displayFlags.bits.textChanged = 1;
        windowLine = raster_line_add(hint_window_set_registers, 0x86, hint_window_scroll_text);
        gWorld->hintWindow->windowLine = windowLine;
        windowLine->scroll = REG_BUF_BG2VOFS;
        REG_BUF_WININ = WIN_ALL_LAYERS | WIN_OTHER(WIN_ALL_LAYERS);
        REG_BUF_WINOUT = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ | WIN_EFFECTS | WIN_OTHER(WIN_ALL_LAYERS);
    }
}

static inline void release_slot4_pair(void)
{
    tile_slot_release(gWorld->tileWindow, 0);
    tile_slot_release(gWorld->tileWindow, 1);
}

void info_line_show_centered(void *text)
{
    s32 width;

    release_slot4_pair();
    tile_slot_set(gWorld->tileWindow, 0, 0, 0, 0, 0xE, 3);
    tile_slot_draw_frame(gWorld->tileWindow, 1, 0, 1);
    width = measure_text(3, text, 0);
    tile_slot_draw_text(gWorld->tileWindow, 0, 0x60 - width, 6, text, 0x91);
}

void info_line_release(void)
{
    tile_slot_release(gWorld->tileWindow, 0);
    tile_slot_release(gWorld->tileWindow, 1);
}

void info_line_show(void *text)
{
    info_line_release();
    tile_slot_set(gWorld->tileWindow, 0, 0, 0xD, 0, 0x12, 3);
    tile_slot_draw_frame(gWorld->tileWindow, 1, 0, 0);
    tile_slot_draw_text(gWorld->tileWindow, 0, 7, 6, text, 0x91);
}

/* At once, when the level changes */
void bros_level_icon_show(u32 block)
{
    u16 blockIdx = block;
    u8 countdown = gWorld->uploadState;

    if (countdown > ANIM_SECOND_HALF)
    {
        dma_copy_or_queue(gWorkBuf->lines.tiles.animTiles[blockIdx * 16], (void *)ANIM_TILES_VRAM,
                          ANIM_FRAME_BYTES, 0x20, 0);
    }
    else if ((u8)(countdown - 1) <= 0x11)
    {
        dma_copy_or_queue((u8 *)gWorkBuf->lines.tiles.animTiles + (((blockIdx << 4) + 8) << 5),
                          (void *)ANIM_TILES_VRAM, ANIM_FRAME_BYTES, 0x20, 0);
    }
}

void bros_level_icon_load(void)
{
    queue_tile_upload(0, map_table_entry(gGlyphIndexTable[8]), gWorkBuf->lines.tiles.animTiles, -1, NULL, 0);
    gWorld->uploadState = 0;
}

void cursor_release(void)
{
    struct Actor *marker = gWorld->cursor;

    if (marker != NULL)
    {
        marker->motionLeft = 0;
        actor_release(marker);
        gWorld->cursor = NULL;
    }
}

void cursor_glide_step(struct TaskNode *obj)
{
    struct Actor *sprite = obj->obj;

    sprite->flags.bits.taskMoves = 0;
    if (sprite->motionLeft != 0 && motion_step(sprite) == 0)
    {
        return;
    }
    obj->fn = NULL;
}

void cursor_point_at_active(s32 frame)
{
    struct ActorPart *active = gWorld->active;

    cursor_place(active->body.baseX / 0x100 - 4, active->body.baseY / 0x100, active->homeZ / 0x100 + 0x18,
                 frame, 0x7001);
}

void cursor_set_position(s32 x, s32 y, s32 z)
{
    struct Actor *marker = gWorld->cursor;

    marker->targetX = x << 8;
    marker->posX = x << 8;
    marker->targetY = y << 8;
    marker->posY = y << 8;
    marker->targetZ = z << 8;
    marker->posZ = z << 8;
}

/* Returns x moved right by 4 for each hex digit of value (at least one digit), i.e. where a
 * right-aligned number with that many digits ends. */
s32 number_right_edge(u32 value, s32 x)
{
    s32 width = 0;

    do
    {
        value >>= 4;
        width += 4;
    } while (value != 0);
    return x + width;
}

/* Digits are 8x8 sprites, drawn from the right end of the number; with `centred` set `x` is the middle. */
void draw_big_digits_pal12(u32 value, u32 x, s32 y, s32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(value, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0xC0;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xC000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamCur = oam;
}

void draw_digits_pal12(u32 digits, u32 x, s32 y, s32 rightAlign)
{
    u16 *oam;

    if (rightAlign != 0)
    {
        x = number_right_edge(digits, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (digits & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xC000;
        oam += 4;
        digits >>= 4;
    } while (digits != 0);
    gSys.oamCur = oam;
}

void draw_big_digits_pal11(u32 value, u32 x, s32 y, s32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(value, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0xC0;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamCur = oam;
}

void draw_digits_pal11(u32 value, u32 x, s32 y, s32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(value, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamCur = oam;
}

u32 command_block_put_back(void)
{
    struct Actor *held = gWorld->takenBlock[0];

    gWorld->affine.bits.movingBlock = 5;
    while (held == NULL)
    {
    }
    return (u32)command_block_fly(held, gWorld->active->body.baseX, gWorld->active->body.baseY, 0x3000,
                                  0x3800);
}

/* The picked block leaves the ring and waits at the bro's side. */
u32 command_block_take_out(void)
{
    s32 offset = gWorld->commandRing->index * sizeof(struct Actor *);
    struct Actor **slot = gWorld->commandBlocks;
    struct Actor *block, *none;
    struct ActorPart *active;
    s32 targetY;

    slot = (struct Actor **)((u8 *)slot + offset);
    block = *slot;
    active = gWorld->active;
    targetY = active->body.baseY - 0x800;
    none = NULL;
    gWorld->takenBlock[0] = block;
    *slot = none;
    return (u32)command_block_fly(block, active->body.baseX - 0x2000, targetY, 0, 0x3800);
}

void command_block_hop(void)
{
    gWorld->commandRing->hopSpeed = 0x241;
}

/* Until the picked block has flown back */
void command_ring_wait_block(struct CommandRing *owner)
{
    command_ring_update(owner);
    if (gWorld->commandBlocks[gWorld->commandRing->index]->state == NULL)
    {
        gWorld->affine.bits.movingBlock = 0;
        owner->fn = command_ring_update;
    }
}

/* Opens the ring, or closes it and opens it again with other blocks */
s32 command_ring_show(u32 value, u8 *kinds, u32 flag)
{
    struct CommandRing *obj;

    obj = gWorld->commandRing;
    if (obj == NULL)
    {
        obj = late_task_add(NULL, NULL);
        gWorld->commandRing = obj;
        obj->count = value;
        obj->base = flag;
        obj->kinds = kinds;
        obj->hopSpeed = 0;
        command_ring_fill(obj);
    }
    else
    {
        obj->count = value;
        obj->base = flag;
        obj->kinds = kinds;
        obj->fn = command_ring_refill;
    }
}

/* While the player chooses, A makes Mario jump and B Luigi: that way the bro hits a command block. */
void bros_jump_by_buttons(void)
{
    if (gSys.keys[1].pressed & A_BUTTON)
    {
        if (gWorld->fig[0]->id == PART_ID_MARIO)
        {
            bro_jump_try(0);
        }
        else
        {
            bro_jump_try(1);
        }
    }
    if (gSys.keys[1].pressed & B_BUTTON)
    {
        if (gWorld->fig[0]->id == PART_ID_LUIGI)
        {
            bro_jump_try(0);
        }
        else
        {
            bro_jump_try(1);
        }
    }
}

void info_line_slide_out_end(struct RasterNode *obj)
{
    if (obj->link->fn == NULL)
    {
        obj->fn = NULL;
    }
    REG_BG2VOFS = REG_BUF_BG2VOFS;
    REG_BG3VOFS = REG_BUF_BG3VOFS;
}

void info_line_slide_out(struct RasterNode *obj)
{
    if ((s16)(obj->slide += 3) > 0x18)
    {
        obj->slide = 0x18;
        release_slot4_pair();
        obj->handler = info_line_slid_out;
    }
    REG_BG2VOFS = REG_BUF_BG2VOFS + obj->slide;
    REG_BG3VOFS = REG_BUF_BG3VOFS + obj->slide;
}

void hint_window_slide_back(struct HintWindow *obj)
{
    struct RasterNode *windowLine = obj->windowLine;

    windowLine->scroll += 3;
    if ((s16)windowLine->scroll > REG_BUF_BG2VOFS)
    {
        windowLine->scroll = REG_BUF_BG2VOFS;
        obj->fn = hint_window_step;
    }
}

void command_ring_refill(struct CommandRing *obj)
{
    s16 *counter = &gWorld->blockRadius;

    if ((*counter -= 0x400) > 0)
    {
        command_ring_update(obj);
    }
    else
    {
        *counter = 0;
        command_ring_fill(obj);
        command_ring_update(obj);
    }
}

void info_line_slid_out(struct RasterNode *obj)
{
    REG_BG2VOFS = REG_BUF_BG2VOFS + obj->slide;
    REG_BG3VOFS = REG_BUF_BG3VOFS + obj->slide;
    obj->fn = NULL;
}
