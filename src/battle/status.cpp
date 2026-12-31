/* The statuses a battler can get: how they begin, what they do and how they end, and the small pictures over
 * the battler that show them, one or two OAM entries in front of the ones of his sprite. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_vram.h"
#include "battle/status.h"
#include "battle/status_marks.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/sound.h"

/* The two stars of STATUS_DOWN stand half a circle apart (steps 2n and 2n + 1). */
extern u8 gDownStarSteps[];

extern s8 gDownStarX[];
extern s8 gDownStarY[];

/* How far the weight of STATUS_HEAVY has come down in each frame, and how long the frame lasts */
extern s8 gHeavyMarkY[];

extern s8 gHeavyMarkTimes[];

/* The five feathers of STATUS_LIGHT: when each appears and goes, where it starts and where in its swaying */
extern s8 gFeatherFirstFrame[];

extern s8 gFeatherLastFrame[];
extern s8 gFeatherX[];
extern s8 gFeatherY[];
extern s8 gFeatherPhase[];

/* The swaying in ten steps: picture, distance to the side and flip */
extern s8 gFeatherTiles[];

extern s8 gFeatherSway[];
extern s8 gFeatherFlip[];
extern s8 gPoisonChancePct[];
extern s8 gDownChancePct[];
extern s8 gStatChancePct[];

static void status_mark_down(struct ActorPart *obj);
static void status_mark_poison_short(struct ActorPart *obj);
static void status_mark_poison(struct ActorPart *obj);
static void status_mark_stats(struct ActorPart *obj);
static void status_mark_heavy(struct ActorPart *obj);
static void status_mark_light(struct ActorPart *obj);
static bool status_try_poison(struct ActorPart *battler, s32 chance);
static bool status_try_no_jump(struct ActorPart *battler, s32 chance);
static bool status_try_no_hammer(struct ActorPart *battler, s32 chance);
static bool status_try_no_hand(struct ActorPart *battler, s32 chance);
static bool status_try_no_items(struct ActorPart *battler, s32 chance);
static void bro_get_up_start(struct TaskNode *task);

/* One mark for each battler, and for an enemy also the arrows of changed stats. The stars of STATUS_DOWN go
 * on turning while nothing is drawn. */
void status_marks_update(void)
{
    struct ActorPart **slot;
    struct ActorPart *unit;
    s32 i;

    slot = gWorld->slots;
    for (i = 6; i > 0; slot++, i--)
    {
        unit = *slot;
        if (unit == NULL || unit->body.side != SIDE_ENEMY)
            continue;

        if ((unit->status & STATUS_DOWN) != 0)
        {
            /* the cached pose is only valid while the unit is linked to itself */
            if (unit != unit->link || unit->body.sprite != unit->frontSprite)
                unit->frontSprite = enemy_front_sprite(&unit->body);
            status_mark_down(unit);
            if (unit->turns.frontCached == 0)
                continue;
        }
        else
        {
            if (unit->turns.frontCached == 0)
                continue;
            if ((unit->status & STATUS_POISON_SHORT) != 0)
                status_mark_poison_short(unit);
            else if ((unit->status & STATUS_POISON) != 0)
                status_mark_poison(unit);
        }

        if ((unit->status & STATUS_STATS) != 0)
            status_mark_stats(unit);
    }

    /* slot now points at the heroes, slots[6] and [7] */
    for (i = 0; i < 2; i++, slot++)
    {
        unit = *slot;
        if (unit != NULL && unit->body.side == SIDE_HERO && unit->turns.frontCached != 0)
        {
            if ((unit->status & STATUS_HEAVY) != 0)
                status_mark_heavy(unit);
            else if ((unit->status & STATUS_LIGHT) != 0)
                status_mark_light(unit);
        }
    }
}

/* STATUS_DOWN: two stars circle over the head. */
static void status_mark_down(struct ActorPart *obj)
{
    struct Sprite *sprite;
    struct OamNode *star;
    struct OamNode *other;
    u8 step;

    if (--obj->markTimer == 0)
    {
        obj->markFrame++;
        obj->markTimer = !(obj->markFrame & 1) * 2 + 2;

        if (obj->markFrame > 7)
            obj->markFrame = 0;
    }

    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        star = gActiveObjList->oamCur;
        other = star->next;
        step = gDownStarSteps[obj->markFrame];
        gActiveObjList->oamCur = other->next;
        gActiveObjList->oamUsed += 2;
        other->attr3 = 0;
        star->attr3 = 0;

        star->attr0 = OAM_Y(sprite->y + obj->setup->ofsY - obj->setup->ofsZ + gDownStarY[step]);
        star->attr1 = OAM_X(sprite->x + obj->setup->ofsX + gDownStarX[step]);
        star->attr2 = OAM_PALETTE(11) | OAM_PRIORITY(2) | 0x9B;

        other->attr0 = OAM_Y(sprite->y + obj->setup->ofsY - obj->setup->ofsZ + gDownStarY[step ^ 1]);
        other->attr1 = OAM_X(sprite->x + obj->setup->ofsX + gDownStarX[step ^ 1]);
        other->attr2 = OAM_PALETTE(11) | OAM_PRIORITY(2) | 0x9C;

        if (obj->frontSprite == NULL)
            obj->frontSprite = enemy_front_sprite(&obj->body);

        star->prev->next = other->next;
        other->next->prev = star->prev;
        other->next = obj->frontSprite->oamNodes;
        star->prev = other->next->prev;
        star->prev->next = star;
        other->next->prev = other;
    }
}

/* STATUS_POISON_SHORT: a picture that goes up and down. */
static void status_mark_poison_short(struct ActorPart *obj)
{
    if (--obj->markTimer == 0)
    {
        obj->markFrame++;
        obj->markTimer = 12;
        if (obj->markFrame > 7)
            obj->markFrame = 0;
    }

    /* Draws a poison mark over the battler; it goes up for five steps and back down for three. */
    struct Sprite *sprite;
    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        struct OamNode *oam = gActiveObjList->oamCur;
        struct OamNode *ringPrev;
        s32 top;
        s32 rest;
        s32 screenY;
        gActiveObjList->oamCur = oam->next;
        gActiveObjList->oamUsed++;
        oam->attr3 = 0;
        top = sprite->y + obj->setup->ofsY - obj->setup->ofsZ;
        rest = top - 8;
        /* one pixel up in each of the steps 0-4, back down in 5-7 */
        if (obj->markFrame <= 4)
        {
            screenY = rest - obj->markFrame;
            oam->attr0 = OAM_Y(screenY);
        }
        else
        {
            s32 low = top - 16;
            screenY = low + obj->markFrame;
            oam->attr0 = OAM_Y(screenY);
        }
        oam->attr1 = OAM_X(obj->setup->ofsX + sprite->x - 3);
        oam->attr2 = OAM_PALETTE(11) | OAM_PRIORITY(2) | 0x99;
        if (obj->frontSprite == NULL)
            obj->frontSprite = enemy_front_sprite(&obj->body);
        /* move the entry from the free list into the pose's ring */
        oam->prev->next = oam->next;
        oam->next->prev = oam->prev;
        oam->next = obj->frontSprite->oamNodes;
        ringPrev = oam->next->prev;
        oam->prev = ringPrev;
        oam->next->prev = oam;
        ringPrev->next = oam;
    }
}

/* STATUS_POISON: the same with another picture, which passes the middle of its way faster. */
static void status_mark_poison(struct ActorPart *obj)
{
    if (--obj->markTimer == 0)
    {
        obj->markFrame++;
        if (obj->markFrame == 2 || obj->markFrame == 6)
            obj->markTimer = 6;
        else
            obj->markTimer = 12;

        if (obj->markFrame > 7)
            obj->markFrame = 0;
    }

    /* Draws a poison mark over the battler; it goes up for five steps and back down for three. */
    struct Sprite *sprite;
    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        struct OamNode *oam = gActiveObjList->oamCur;
        struct OamNode *ringPrev;
        s32 top;
        s32 rest;
        s32 screenY;
        gActiveObjList->oamCur = oam->next;
        gActiveObjList->oamUsed++;
        oam->attr3 = 0;
        top = sprite->y + obj->setup->ofsY - obj->setup->ofsZ;
        rest = top - 8;
        /* one pixel up in each of the steps 0-4, back down in 5-7 */
        if (obj->markFrame <= 4)
        {
            screenY = rest - obj->markFrame;
            oam->attr0 = OAM_Y(screenY);
        }
        else
        {
            s32 low = top - 16;
            screenY = low + obj->markFrame;
            oam->attr0 = OAM_Y(screenY);
        }
        oam->attr1 = OAM_X(obj->setup->ofsX + sprite->x - 3);
        oam->attr2 = OAM_PALETTE(11) | OAM_PRIORITY(2) | 0x9A;
        if (obj->frontSprite == NULL)
            obj->frontSprite = enemy_front_sprite(&obj->body);
        /* move the entry from the free list into the pose's ring */
        oam->prev->next = oam->next;
        oam->next->prev = oam->prev;
        oam->next = obj->frontSprite->oamNodes;
        ringPrev = oam->next->prev;
        oam->prev = ringPrev;
        oam->next->prev = oam;
        ringPrev->next = oam;
    }
}

/* The changed stats take turns, 64 frames each: the stat's name and an arrow up or down that hops. */
static void status_mark_stats(struct ActorPart *obj)
{
    s16 stat = obj->statMark;
    struct Sprite *sprite;
    s32 attr2;

    if (!gWorld->marksHeld && gWorld->frameCount % 64 == 32)
    {
        s32 mask = (obj->status & STATUS_STATS) >> 2;

        do
        {
            stat++;
            if (stat > 5)
                stat = 0;
        } while (!(mask & (1 << stat)));

        obj->statMark = stat;
    }

    if (stat < 0)
        return;

    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        struct OamNode *name = gActiveObjList->oamCur;
        struct OamNode *arrow = name->next;
        s32 bob;
        s32 arrowY;

        gActiveObjList->oamCur = arrow->next;
        gActiveObjList->oamUsed += 2;
        arrow->attr3 = 0;
        name->attr3 = 0;
        name->attr0 = OAM_Y(obj->setup->markY + sprite->y - 12);
        name->attr1 = OAM_X(obj->setup->markX + sprite->x - 8) | OAM_SIZE(1);

        attr2 = (stat > 3 ? OAM_PALETTE(12) | OAM_PRIORITY(2) : OAM_PALETTE(11) | OAM_PRIORITY(2)) |
                ((stat >> 1) * 4 + 137);
        name->attr2 = attr2;
        stat &= 1;
        bob = 0;

        if (gWorld->frameCount % 64 < 32)
            bob = 1;
        arrowY = sprite->y + obj->setup->markY - 12 + (stat ? 2 : -2) * bob;
        arrowY = OAM_Y(arrowY) | OAM_TALL;
        arrow->attr0 = arrowY;
        arrow->attr1 = OAM_X(obj->setup->markX + sprite->x + 8);
        arrow->attr2 = (stat * 2 + 149) | (OAM_PALETTE(11) | OAM_PRIORITY(2));

        if (obj->frontSprite == NULL)
            obj->frontSprite = enemy_front_sprite(&obj->body);

        name->prev->next = arrow->next;
        arrow->next->prev = name->prev;
        arrow->next = obj->frontSprite->oamNodes;
        name->prev = arrow->next->prev;
        name->prev->next = name;
        arrow->next->prev = arrow;
    }
}

/* STATUS_HEAVY: a weight that comes down on the bro; its frames differ in length (gHeavyMarkTimes). */
static void status_mark_heavy(struct ActorPart *obj)
{
    struct Sprite *sprite;
    struct OamNode *left;
    struct OamNode *right;
    s32 remaining = obj->markTimer - 1;
    s16 bank;
    s32 y;
    s32 x;

    obj->markTimer = remaining;

    if ((remaining << 16) == 0)
    {
        obj->markFrame++;
        if (obj->markFrame > 9)
            obj->markFrame = 0;
        obj->markTimer = gHeavyMarkTimes[obj->markFrame];
    }

    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        bank = 0;
        while (bank < 16 && ((sprite->palMask >> bank) & 1) == 0)
            bank++;

        left = gActiveObjList->oamCur;
        x = sprite->x;
        y = sprite->y + gHeavyMarkY[obj->markFrame];
        right = left->next;
        gActiveObjList->oamCur = right->next;
        gActiveObjList->oamUsed += 2;
        right->attr3 = 0;
        left->attr3 = 0;

        left->attr0 = OAM_Y(y);
        left->attr1 = OAM_X(x - 12) | OAM_SIZE(1);
        left->attr2 = OAM_PALETTE(bank) | (OAM_PRIORITY(2) | 0xBA);
        right->attr0 = OAM_Y(y) | OAM_TALL;
        right->attr1 = OAM_X(x + 4);
        right->attr2 = OAM_PALETTE(bank) | (OAM_PRIORITY(2) | 0xBE);

        left->prev->next = right->next;
        right->next->prev = left->prev;
        right->next = sprite->oamNodes;
        left->prev = right->next->prev;
        left->prev->next = left;
        right->next->prev = right;
    }
}

/* STATUS_LIGHT: five feathers rise beside the bro one after the other, swaying as they go. */
static void status_mark_light(struct ActorPart *obj)
{
    struct Sprite *sprite;
    struct OamNode *firstNode;
    struct OamNode *node;
    s32 x;
    s32 y;
    s16 bank;
    s32 i;
    s32 frameNow;
    s32 first;
    s32 age;
    s32 swayStep;
    s32 startX;

    if (--obj->markTimer == 0)
    {
        obj->markTimer = 5;
        obj->markFrame++;
        if (obj->markFrame > 25)
            obj->markFrame = 0;
    }

    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        for (bank = 0; bank < 16 && ((sprite->palMask >> bank) & 1) == 0; bank++)
            ;

        firstNode = gActiveObjList->oamCur;
        node = firstNode;
        x = sprite->x;
        y = sprite->y;

        for (i = 0; i <= 4; i++)
        {
            frameNow = obj->markFrame;
            first = gFeatherFirstFrame[i];
            if (frameNow >= first && frameNow <= gFeatherLastFrame[i])
            {
                age = frameNow - first;
                swayStep = (age + gFeatherPhase[i]) % 10;
                node->attr0 = OAM_Y(gFeatherY[i] + y - age);
                startX = gFeatherX[i] + x;
                node->attr1 = OAM_X(gFeatherSway[swayStep] + startX) | (gFeatherFlip[swayStep] << 12);
                node->attr2 = (((bank << 16) >> 4) | OAM_PRIORITY(2)) | (gFeatherTiles[swayStep] + 184);
                gActiveObjList->oamUsed += 1;
                node->attr3 = 0;
                node = node->next;
            }
        }

        gActiveObjList->oamCur = node;
        node = node->prev;

        firstNode->prev->next = node->next;
        node->next->prev = firstNode->prev;
        node->next = sprite->oamNodes;
        firstNode->prev = node->next->prev;
        firstNode->prev->next = firstNode;
        node->next->prev = node;
    }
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

/* If a status gets through the resistance of the target. */
static bool status_takes_hold(s32 chance, s32 resist)
{
    s32 lowered = chance - resist / 3;
    s32 roll = rand_below(100, mt19937_next());

    if (lowered < roll)
        return false;

    return true;
}

/* Some trousers take 30 or 60 off the chance on a bro. An enemy is immune, always hit or in between by its
 * class (gPoisonChancePct); the mark shows at once unless one of STATUS_NO_TURN is there. */
bool status_try_poison_short(struct ActorPart *battler, s32 chance)
{
    /* A battler has only one kind of poison at a time. A bug: gearStat is a GEAR_EFFECT_* less 1, but it is
     * compared with the effect itself. So the trousers whose effect comes next in the enum help: against
     * poison the ones against STATUS_DOWN, against that the ones for poison and, with 60 %,
     * GEAR_EFFECT_LIGHT. */
    if (battler->status & STATUS_POISON_SHORT)
        return 0;

    if (battler->id < 0)
    {
        u8 gear = gParty->bros[~battler->id].gearStat[WORN_PANTS_EFFECT];

        if (gear != GEAR_EFFECT_POISON_DODGE_30)
        {
            if (gear == GEAR_EFFECT_POISON_DODGE_60)
                chance -= 60;
        }
        else
        {
            chance -= 30;
        }

        s32 roll = rand_below(100, mt19937_next());
        if (chance < roll)
            return 0;
    }
    else
    {
        s32 resist = 100 - gPoisonChancePct[(battler->tmpl->status >> 2) & 3];

        if (resist == 100)
            return 0;

        if (resist != 0)
        {
            if (!status_takes_hold(chance, resist))
                return 0;
        }

        if ((battler->status & STATUS_NO_TURN) == 0)
        {
            battler->markFrame = -1;
            battler->markTimer = 1;
        }
    }

    battler->status = (battler->status & ~STATUS_POISONED) | STATUS_POISON_SHORT;
    battler->turns.poison = 4;
    return 1;
}

static bool status_try_poison(struct ActorPart *battler, s32 chance)
{
    /* A battler has only one kind of poison at a time. A bug: gearStat is a GEAR_EFFECT_* less 1, but it is
     * compared with the effect itself. So the trousers whose effect comes next in the enum help: against
     * poison the ones against STATUS_DOWN, against that the ones for poison and, with 60 %,
     * GEAR_EFFECT_LIGHT. */
    if (battler->status & STATUS_POISON)
        return 0;

    if (battler->id < 0)
    {
        u8 gear = gParty->bros[~battler->id].gearStat[WORN_PANTS_EFFECT];

        if (gear != GEAR_EFFECT_POISON_DODGE_30)
        {
            if (gear == GEAR_EFFECT_POISON_DODGE_60)
                chance -= 60;
        }
        else
        {
            chance -= 30;
        }

        s32 roll = rand_below(100, mt19937_next());
        if (chance < roll)
            return 0;
    }
    else
    {
        s32 resist = 100 - gPoisonChancePct[(battler->tmpl->status >> 2) & 3];

        if (resist == 100)
            return 0;

        if (resist != 0)
        {
            if (!status_takes_hold(chance, resist))
                return 0;
        }

        if ((battler->status & STATUS_NO_TURN) == 0)
        {
            battler->markFrame = -1;
            battler->markTimer = 1;
        }
    }

    battler->status = (battler->status & ~STATUS_POISONED) | STATUS_POISON;
    battler->turns.poison = 0;
    return 1;
}

/* `mask`: STATUS_POW, STATUS_DEF, STATUS_SPEED */
void status_end_stats(struct ActorPart *battler, u32 mask)
{
    if (mask & STATUS_POW)
        battler->powScale = 0x100;
    if (mask & STATUS_DEF)
        battler->defScale = 0x100;
    if (mask & STATUS_SPEED)
        battler->speedScale = 0x100;
    battler->status &= ~mask;
}

/* Remembers which sprite of the battler is in front: its marks go before that one. */
void part_cache_front_sprite(struct ActorPart *obj)
{
    if (obj->turns.frontCached == 0)
    {
        obj->frontSprite = enemy_front_sprite(&obj->body);
        obj->turns.frontCached = 1;
    }
}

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
        /* the same bug as with the poison */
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
        s32 roll = rand_below(100 - limit, mt19937_next());
        if (chance > roll)
        {
            result = 0;
        }
        else
        {
            limit = 100 - penalty;
            s32 roll = rand_below(limit, mt19937_next());
            if (chance > roll)
                result = 1;
            else
                result = 2;
        }

        battler->turns.down = result;
        if (battler->turns.down == 0)
            return false;
    }
    else
    {
        limit = 100 - gDownChancePct[(battler->tmpl->status >> 4) & 3];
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
            s32 roll = rand_below(100, mt19937_next());
            if (chance < roll)
            {
                result = 0;
            }
            else
            {
                chance = value - limit;
                s32 roll = rand_below(100, mt19937_next());
                if (chance < roll)
                    result = 1;
                else
                    result = 2;
            }
        }

        battler->turns.down = result;
        if (battler->turns.down == 0)
            return false;

        battler->markFrame = -1;
        battler->markTimer = 1;
        if (battler->turns.frontCached == 0)
            part_cache_front_sprite(battler);
    }

    battler->status = (battler->status & ~STATUS_NO_TURN) | STATUS_DOWN;
    return true;
}

/* Only for a bro: with half the chance, for one turn, and not while it can't act already. */
bool status_try_tripped(struct ActorPart *battler, s32 chance)
{
    u8 kind;

    if (battler->status & STATUS_NO_TURN)
        return false;

    kind = gParty->bros[~battler->id].gearStat[WORN_PANTS_EFFECT]; /* the same bug as with the poison */
    if (kind != GEAR_EFFECT_DOWN_DODGE_30)
    {
        if (kind == GEAR_EFFECT_DOWN_DODGE_60)
            chance -= 60;
    }
    else
    {
        chance -= 30;
    }

    if (chance / 2 < (s32)rand_below(100, mt19937_next()))
        return false;

    battler->status |= STATUS_TRIPPED;
    battler->turns.down = 1;
    return true;
}

/* Returns 1 when the roll succeeds. A battler with STATUS_LIGHT only loses that: for good or, when it comes
 * from its trousers, for the 4 turns the new status would have lasted (status_end_weight). */
bool status_try_heavy(struct ActorPart *battler, s32 chance)
{
    u16 before;

    if (battler->status & STATUS_HEAVY)
        return 0;
    s32 roll = rand_below(100, mt19937_next());
    if (chance < roll)
        return 0;

    before = battler->status;
    battler->status = before & ~STATUS_WEIGHT;

    if ((before & STATUS_LIGHT) == 0)
    {
        part_cache_front_sprite(battler);

        /* Its mark shows at once */
        battler->markFrame = -1;
        battler->markTimer = 1;

        battler->hadStatus = 1;
        battler->status |= STATUS_HEAVY;
    }
    else if (battler->gearEffect[WORN_PANTS] != GEAR_EFFECT_LIGHT &&
             battler->gearEffect[WORN_PANTS] != GEAR_EFFECT_HEAVY)
    {
        return 1;
    }

    battler->turns.weight = 4;
    return 1;
}

/* The same the other way round */
bool status_try_light(struct ActorPart *battler, s32 chance)
{
    u16 before;

    if (battler->status & STATUS_LIGHT)
        return 0;
    s32 roll = rand_below(100, mt19937_next());
    if (chance < roll)
        return 0;

    before = battler->status;
    battler->status = before & ~STATUS_WEIGHT;

    if ((before & STATUS_HEAVY) == 0)
    {
        part_cache_front_sprite(battler);

        /* Its mark shows at once */
        battler->markFrame = -1;
        battler->markTimer = 1;

        battler->hadStatus = 1;
        battler->status |= STATUS_LIGHT;
    }
    else if (battler->gearEffect[WORN_PANTS] != GEAR_EFFECT_LIGHT &&
             battler->gearEffect[WORN_PANTS] != GEAR_EFFECT_HEAVY)
    {
        return 1;
    }

    battler->turns.weight = 4;
    return 1;
}

static bool status_try_no_jump(struct ActorPart *battler, s32 chance)
{
    if (battler->status & STATUS_NO_JUMP)
        return 0;
    s32 roll = rand_below(100, mt19937_next());
    if (chance < roll)
        return 0;

    battler->status = (battler->status & ~STATUS_SEALED) | STATUS_NO_JUMP;
    battler->turns.sealed = 3;
    return 1;
}

static bool status_try_no_hammer(struct ActorPart *battler, s32 chance)
{
    if (battler->status & STATUS_NO_HAMMER)
        return 0;
    s32 roll = rand_below(100, mt19937_next());
    if (chance < roll)
        return 0;

    battler->status = (battler->status & ~STATUS_SEALED) | STATUS_NO_HAMMER;
    battler->turns.sealed = 3;
    return 1;
}

static bool status_try_no_hand(struct ActorPart *battler, s32 chance)
{
    if (battler->status & STATUS_NO_HAND)
        return 0;
    s32 roll = rand_below(100, mt19937_next());
    if (chance < roll)
        return 0;

    battler->status = (battler->status & ~STATUS_SEALED) | STATUS_NO_HAND;
    battler->turns.sealed = 3;
    return 1;
}

static bool status_try_no_items(struct ActorPart *battler, s32 chance)
{
    if (battler->status & STATUS_NO_ITEMS)
        return 0;
    s32 roll = rand_below(100, mt19937_next());
    if (chance < roll)
        return 0;

    battler->status = (battler->status & ~STATUS_SEALED) | STATUS_NO_ITEMS;
    battler->turns.sealed = 3;
    return 1;
}

/* `factor` (8.8) becomes powScale for 5 turns. A factor of 1 or more always works; a lower one needs a roll,
 * from whose chance an enemy takes a third of what its class in gStatChancePct lacks to 100% (0%: it is
 * immune). */
bool status_change_pow(struct ActorPart *battler, u16 factor, s32 chance)
{
    if (factor < 256)
    {
        if (battler->id < 0)
        {
            s32 roll = rand_below(100, mt19937_next());
            if (chance < roll)
                return 0;
        }
        else
        {
            s32 resist = 100 - gStatChancePct[battler->tmpl->status & 3];

            if (resist == 100)
                return 0;

            if (resist != 0)
            {
                if (!status_takes_hold(chance, resist))
                    return 0;
            }

            part_cache_front_sprite(battler);
            battler->statMark = -1;
        }

        battler->status = (battler->status & ~STATUS_POW) | STATUS_POW_DOWN;
    }
    else
    {
        if (battler->id >= 0)
        {
            part_cache_front_sprite(battler);
            battler->statMark = -1;
        }

        battler->status = (battler->status & ~STATUS_POW) | STATUS_POW_UP;
    }

    battler->powScale = factor;
    battler->turns.pow = 5;
    return 1;
}

bool status_change_def(struct ActorPart *battler, u16 factor, s32 chance)
{
    if (factor < 256)
    {
        if (battler->id < 0)
        {
            s32 roll = rand_below(100, mt19937_next());
            if (chance < roll)
                return 0;
        }
        else
        {
            s32 resist = 100 - gStatChancePct[battler->tmpl->status & 3];

            if (resist == 100)
                return 0;

            if (resist != 0)
            {
                if (!status_takes_hold(chance, resist))
                    return 0;
            }

            part_cache_front_sprite(battler);
            battler->statMark = -1;
        }

        battler->status = (battler->status & ~STATUS_DEF) | STATUS_DEF_DOWN;
    }
    else
    {
        if (battler->id >= 0)
        {
            part_cache_front_sprite(battler);
            battler->statMark = -1;
        }

        battler->status = (battler->status & ~STATUS_DEF) | STATUS_DEF_UP;
    }

    battler->defScale = factor;
    battler->turns.def = 5;
    return 1;
}

bool status_change_speed(struct ActorPart *battler, u16 factor, s32 chance)
{
    if (factor < 256)
    {
        if (battler->id < 0)
        {
            s32 roll = rand_below(100, mt19937_next());
            if (chance < roll)
                return 0;
        }
        else
        {
            s32 resist = 100 - gStatChancePct[battler->tmpl->status & 3];

            if (resist == 100)
                return 0;

            if (resist != 0)
            {
                if (!status_takes_hold(chance, resist))
                    return 0;
            }

            part_cache_front_sprite(battler);
            battler->statMark = -1;
        }

        battler->status = (battler->status & ~STATUS_SPEED) | STATUS_SPEED_DOWN;
    }
    else
    {
        if (battler->id >= 0)
        {
            part_cache_front_sprite(battler);
            battler->statMark = -1;
        }

        battler->status = (battler->status & ~STATUS_SPEED) | STATUS_SPEED_UP;
    }

    battler->speedScale = factor;
    battler->turns.speed = 5;
    return 1;
}

void status_end_down(struct ActorPart *battler)
{
    if (battler->status & STATUS_DOWN)
    {
        battler->status &= ~STATUS_DOWN;
        battler->turns.down = 0;

        if (battler->id < 0)
        {
            if (battler->turns.statusEnds == 0)
            {
                struct TaskNode *task = blocking_task_add(bro_get_up_start);

                task->obj = battler;
                battler->turns.statusEnds = 1;
            }
        }
        else
        {
            sprite_set_action(&battler->body, REST_ACTION, OWN_SPRITE, 0);
        }
    }
}

/* A bro with trousers that make it heavy or light gets that back. */
void status_end_weight(struct ActorPart *battler)
{
    if (battler->turns.weight != 0)
    {
        battler->status &= ~STATUS_WEIGHT;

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

void status_end_poison(struct ActorPart *battler)
{
    if (battler->status & STATUS_POISONED)
    {
        if (battler->id < 0 && battler->turns.statusEnds == 0)
        {
            struct TaskNode *task = blocking_task_add(bro_cured_load);

            task->obj = battler;
            battler->turns.statusEnds = 1;
        }

        battler->status &= ~STATUS_POISONED;
    }
}

void status_end_sealed(struct ActorPart *battler)
{
    battler->status &= ~STATUS_SEALED;
}

void status_end_pow_down(struct ActorPart *battler)
{
    if (battler->status & STATUS_POW_DOWN)
    {
        battler->status &= ~STATUS_POW_DOWN;
        battler->powScale = 0x100;
    }
}

void status_end_def_down(struct ActorPart *battler)
{
    if (battler->status & STATUS_DEF_DOWN)
    {
        battler->status &= ~STATUS_DEF_DOWN;
        battler->defScale = 0x100;
    }
}

void status_end_speed_down(struct ActorPart *battler)
{
    if (battler->status & STATUS_SPEED_DOWN)
    {
        battler->status &= ~STATUS_SPEED_DOWN;
        battler->speedScale = 0x100;
    }
}

/* The bro shakes off the poison: loads the picture first, then plays it. */
void bro_cured_load(struct TaskNode *task)
{
    struct ActorPart *bro = task->obj;

    if (bro->body.side == SIDE_HERO)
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

void bro_cured_start(struct TaskNode *task)
{
    if (!is_unpacking())
    {
        struct ActorPart *bro = task->obj;

        sprite_set_action(&bro->body, ONLY_ACTION,
                          bro->id == PART_ID_MARIO ? SPRITE_MARIO_CURED : SPRITE_LUIGI_CURED, 0);
        play_sound(bro->id == PART_ID_MARIO ? SE_MARIO_CURED : SE_LUIGI_CURED, -1);
        task->timer = 16;
        task->fn = bro_cured_wait;
    }
}

void bro_cured_wait(struct TaskNode *task)
{
    if (task->timer != 0 && --task->timer != 0)
        return;

    play_sound(SE_BRO_CURED, -1);
    task->fn = bro_cured_finish;
}

void bro_cured_finish(struct TaskNode *task)
{
    struct ActorPart *bro = task->obj;
    struct Actor *body = &bro->body;

    if (body->sprite->animDone)
    {
        sprite_set_action(body, REST_ACTION, OWN_SPRITE, 0);
        bro->turns.statusEnds = 0;
        task->fn = NULL;
    }
}

static void bro_get_up_start(struct TaskNode *task)
{
    struct ActorPart *bro = task->obj;

    if (bro->body.side == SIDE_HERO)
    {
        struct Actor *body = &bro->body;

        sprite_set_action(body, DOWN_RECOVER,
                          bro->id == PART_ID_MARIO ? SPRITE_MARIO_DOWN : SPRITE_LUIGI_DOWN, 0);
        task->fn = bro_get_up_finish;
        play_sound(bro->id == PART_ID_MARIO ? SE_MARIO_RECOVERS : SE_LUIGI_RECOVERS, -1);
    }
    else
    {
        bro->turns.statusEnds = 0;
        task->fn = NULL;
    }
}

void bro_get_up_finish(struct TaskNode *task)
{
    struct ActorPart *bro = task->obj;
    struct Actor *body = &bro->body;

    if (body->sprite->animDone)
    {
        sprite_set_action(body, REST_ACTION, OWN_SPRITE, 0);
        bro->turns.statusEnds = 0;
        task->fn = NULL;
        sound_stop_song(bro->id == PART_ID_MARIO ? SE_MARIO_RECOVERS : SE_LUIGI_RECOVERS);
    }
}
