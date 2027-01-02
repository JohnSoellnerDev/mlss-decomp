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
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/party.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/sound.h"

/* The two stars of STATUS_DOWN stand half a circle apart (steps 2n and 2n + 1). */
extern const u8 gDownStarSteps[] = {
#include "data/battle/status/gDownStarSteps.inc"
};

extern const s8 gDownStarX[] = {
#include "data/battle/status/gDownStarX.inc"
};

extern const s8 gDownStarY[] = {
#include "data/battle/status/gDownStarY.inc"
};

/* How far the weight of STATUS_HEAVY has come down in each frame, and how long the frame lasts */
extern const s8 gHeavyMarkY[] = {
#include "data/battle/status/gHeavyMarkY.inc"
};

extern const s8 gHeavyMarkTimes[] = {
#include "data/battle/status/gHeavyMarkTimes.inc"
};

/* The five feathers of STATUS_LIGHT: when each appears and goes, where it starts and where in its swaying */
extern const s8 gFeatherFirstFrame[] = {
#include "data/battle/status/gFeatherFirstFrame.inc"
};

extern const s8 gFeatherLastFrame[] = {
#include "data/battle/status/gFeatherLastFrame.inc"
};

extern const s8 gFeatherX[] = {
#include "data/battle/status/gFeatherX.inc"
};

extern const s8 gFeatherY[] = {
#include "data/battle/status/gFeatherY.inc"
};

extern const s8 gFeatherPhase[] = {
#include "data/battle/status/gFeatherPhase.inc"
};

/* The swaying in ten steps: picture, distance to the side and flip */
extern const s8 gFeatherTiles[] = {
#include "data/battle/status/gFeatherTiles.inc"
};

extern const s8 gFeatherSway[] = {
#include "data/battle/status/gFeatherSway.inc"
};

extern const s8 gFeatherFlip[] = {
#include "data/battle/status/gFeatherFlip.inc"
};

extern const s8 gPoisonChancePct[] = {
#include "data/battle/status/gPoisonChancePct.inc"
};

s8 gDownChancePct[] = {
#include "data/battle/status/gDownChancePct.inc"
};

extern const s8 gStatChancePct[] = {
#include "data/battle/status/gStatChancePct.inc"
};

static void status_mark_down(ActorPart *obj);
static void status_mark_poison_short(ActorPart *obj);
static void status_mark_poison(ActorPart *obj);
static void status_mark_stats(ActorPart *obj);
static void status_mark_heavy(ActorPart *obj);
static void status_mark_light(ActorPart *obj);

static bool status_try_poison(ActorPart *battler, s32 chance);
static bool status_try_no_jump(ActorPart *battler, s32 chance);
static bool status_try_no_hammer(ActorPart *battler, s32 chance);
static bool status_try_no_hand(ActorPart *battler, s32 chance);
static bool status_try_no_items(ActorPart *battler, s32 chance);
static void bro_get_up_start(TaskNode *task);

/* ==========================================================================
 * Marks above the battlers
 * ========================================================================== */

/* One mark for each battler, and for an enemy also the arrows of changed stats. The stars of STATUS_DOWN go
 * on turning while nothing is drawn. */
void status_marks_update(void)
{
    ActorPart *unit;
    ActorPart **slot = gWorld->slots;

    for (s32 i = 6; i > 0; slot++, i--)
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
    for (s32 i = 0; i < 2; i++, slot++)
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
static void status_mark_down(ActorPart *obj)
{
    /* the stars take a step when the timer runs out */
    if (--obj->markTimer == 0)
    {
        obj->markFrame++;
        obj->markTimer = !(obj->markFrame & 1) * 2 + 2;
        if (obj->markFrame > 7)
            obj->markFrame = 0;
    }

    Sprite *sprite = obj->body.sprite;

    /* the stars are drawn only while the battler is shown */
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        OamNode *star = gActiveObjList->oamCur;
        OamNode *other = star->next;
        u8 step = gDownStarSteps[obj->markFrame];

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

        /* the stars are linked into the list of the sprites in front, so they show on top */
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
static void status_mark_poison_short(ActorPart *obj)
{
    if (--obj->markTimer == 0)
    {
        obj->markFrame++;
        obj->markTimer = 12;
        if (obj->markFrame > 7)
            obj->markFrame = 0;
    }

    /* Draws a poison mark over the battler; it goes up for five steps and back down for three. */
    Sprite *sprite;

    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        OamNode *oam = gActiveObjList->oamCur;
        s32 screenY;

        gActiveObjList->oamCur = oam->next;
        gActiveObjList->oamUsed++;
        oam->attr3 = 0;
        s32 top = sprite->y + obj->setup->ofsY - obj->setup->ofsZ;
        s32 rest = top - 8;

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
        OamNode *ringPrev = oam->next->prev;
        oam->prev = ringPrev;
        oam->next->prev = oam;
        ringPrev->next = oam;
    }
}

/* STATUS_POISON: the same with another picture, which passes the middle of its way faster. */
static void status_mark_poison(ActorPart *obj)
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
    Sprite *sprite;

    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        OamNode *oam = gActiveObjList->oamCur;
        s32 screenY;

        gActiveObjList->oamCur = oam->next;
        gActiveObjList->oamUsed++;
        oam->attr3 = 0;
        s32 top = sprite->y + obj->setup->ofsY - obj->setup->ofsZ;
        s32 rest = top - 8;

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
        OamNode *ringPrev = oam->next->prev;
        oam->prev = ringPrev;
        oam->next->prev = oam;
        ringPrev->next = oam;
    }
}

/* ==========================================================================
 * Marks that take turns: stats, heavy, light
 * ========================================================================== */

/* The changed stats take turns, 64 frames each: the stat's name and an arrow up or down that hops. */
static void status_mark_stats(ActorPart *obj)
{
    s16 stat = obj->statMark;

    /* every 64 frames the next changed stat comes up, unless the marks are held */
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

    /* the marks are drawn only while the battler is shown */
    Sprite *sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        OamNode *name = gActiveObjList->oamCur;
        OamNode *arrow = name->next;

        gActiveObjList->oamCur = arrow->next;
        gActiveObjList->oamUsed += 2;
        arrow->attr3 = 0;
        name->attr3 = 0;
        name->attr0 = OAM_Y(obj->setup->markY + sprite->y - 12);
        name->attr1 = OAM_X(obj->setup->markX + sprite->x - 8) | OAM_SIZE(1);

        /* the palette: 11 for the first four stats, 12 for the last two */
        s32 attr2 = (stat > 3 ? OAM_PALETTE(12) | OAM_PRIORITY(2) : OAM_PALETTE(11) | OAM_PRIORITY(2)) |
                    ((stat >> 1) * 4 + 137);
        name->attr2 = attr2;
        stat &= 1;
        s32 bob = 0;

        /* the arrow bobs up and down in the first half of each 64 frames */
        if (gWorld->frameCount % 64 < 32)
            bob = 1;

        s32 arrowY = sprite->y + obj->setup->markY - 12 + (stat ? 2 : -2) * bob;
        arrowY = OAM_Y(arrowY) | OAM_TALL;
        arrow->attr0 = arrowY;
        arrow->attr1 = OAM_X(obj->setup->markX + sprite->x + 8);
        arrow->attr2 = (stat * 2 + 149) | (OAM_PALETTE(11) | OAM_PRIORITY(2));

        /* the marks are linked in before the battler's front sprite */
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
static void status_mark_heavy(ActorPart *obj)
{
    s32 remaining = obj->markTimer - 1;

    obj->markTimer = remaining;

    /* when the frame's time is over, the next frame of the weight starts */
    if ((remaining << 16) == 0)
    {
        obj->markFrame++;
        if (obj->markFrame > 9)
            obj->markFrame = 0;

        obj->markTimer = gHeavyMarkTimes[obj->markFrame];
    }

    Sprite *sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        /* the palette of the battler's sprite is used for the mark */
        s16 bank = 0;

        while (bank < 16 && ((sprite->palMask >> bank) & 1) == 0)
            bank++;

        /* the weight is two sprite pieces, left and right */
        OamNode *left = gActiveObjList->oamCur;
        s32 x = sprite->x;
        s32 y = sprite->y + gHeavyMarkY[obj->markFrame];
        OamNode *right = left->next;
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
static void status_mark_light(ActorPart *obj)
{
    /* each frame of the feathers lasts 5 frames, then the count starts again */
    if (--obj->markTimer == 0)
    {
        obj->markTimer = 5;
        obj->markFrame++;
        if (obj->markFrame > 25)
            obj->markFrame = 0;
    }

    Sprite *sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && !sprite->hidden)
    {
        s16 bank;

        for (bank = 0; bank < 16 && ((sprite->palMask >> bank) & 1) == 0; bank++)
            ;

        /* five feathers; each is drawn only in its own frames */
        OamNode *firstNode = gActiveObjList->oamCur;
        OamNode *node = firstNode;
        s32 x = sprite->x;
        s32 y = sprite->y;

        for (s32 i = 0; i <= 4; i++)
        {
            s32 frameNow = obj->markFrame;
            s32 first = gFeatherFirstFrame[i];

            if (frameNow >= first && frameNow <= gFeatherLastFrame[i])
            {
                s32 age = frameNow - first;
                s32 swayStep = (age + gFeatherPhase[i]) % 10;

                /* the feather rises with its age */
                node->attr0 = OAM_Y(gFeatherY[i] + y - age);
                s32 startX = gFeatherX[i] + x;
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

/* ==========================================================================
 * Inflicting a status on a battler
 * ========================================================================== */

/* Tries to inflict the first status that `mask` (enum BattleStatus) names; returns 1 when it takes hold.
 * `value` is the chance in percent. For the stats it is used as the factor (8.8), and `extra` as the chance.
 *
 * BUG: the attacks give the two the other way round, the chance in Actor.statusArg and the factor in
 * Actor.statusExtra. So a hit of the Thunder Bros. that was meant to lower Def to 0.8 times with a chance of
 * 30 percent lowers it to 30 / 256 times, with a chance of 204 percent. */
bool status_inflict(ActorPart *battler, u32 mask, s32 value, u32 extra)
{
    /* poison is tried first */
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

    /* the weight statuses, then the ones that stop a jump */
    if (mask & STATUS_HEAVY)
        return status_try_heavy(battler, value);
    if (mask & STATUS_LIGHT)
        return status_try_light(battler, value);
    if (mask & STATUS_NO_JUMP)
        return status_try_no_jump(battler, value);

    /* the moves that can be stopped: hammer, hand and items */
    if (mask & STATUS_NO_HAMMER)
        return status_try_no_hammer(battler, value);
    if (mask & STATUS_NO_HAND)
        return status_try_no_hand(battler, value);
    if (mask & STATUS_NO_ITEMS)
        return status_try_no_items(battler, value);

    return 0;
}

/* Copies the statuses of a battler, their turns and the state of its marks. */
void status_copy(ActorPart *src, ActorPart *dst)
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

/* ==========================================================================
 * Poison: the chance and the trousers
 * ========================================================================== */

/* Some trousers take 30 or 60 off the chance on a bro. An enemy is immune, always hit or in between by its
 * class (gPoisonChancePct); the mark shows at once unless one of STATUS_NO_TURN is there. */
bool status_try_poison_short(ActorPart *battler, s32 chance)
{
    /* A battler has only one kind of poison at a time. A bug: gearStat is a GEAR_EFFECT_* less 1, but it is
     * compared with the effect itself. So the trousers whose effect comes next in the enum help: against
     * poison the ones against STATUS_DOWN, against that the ones for poison and, with 60 %,
     * GEAR_EFFECT_LIGHT. */
    if (battler->status & STATUS_POISON_SHORT)
        return 0;

    /* a bro: its trousers change the chance, then it rolls */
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

        /* the poison takes when the roll is not above the chance */
        s32 roll = rand_below(100, mt19937_next());
        if (chance < roll)
            return 0;
    }
    else
    {
        /* an enemy resists poison by its class */
        s32 resist = 100 - gPoisonChancePct[PART_POISON_CLASS(battler->tmpl->status)];

        if (resist == 100)
            return 0;

        if (resist != 0)
        {
            if (!status_takes_hold(chance, resist))
                return 0;
        }

        /* the mark shows at once, unless the battler cannot take turns */
        if ((battler->status & STATUS_NO_TURN) == 0)
        {
            battler->markFrame = -1;
            battler->markTimer = 1;
        }
    }

    /* the battler now has the short poison, for 4 turns */
    battler->status = (battler->status & ~STATUS_POISONED) | STATUS_POISON_SHORT;
    battler->turns.poison = 4;
    return 1;
}

/* Poison with the same chances as the short poison. It sets no turn count. */
static bool status_try_poison(ActorPart *battler, s32 chance)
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
        s32 resist = 100 - gPoisonChancePct[PART_POISON_CLASS(battler->tmpl->status)];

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

    /* the battler is poisoned */
    battler->status = (battler->status & ~STATUS_POISONED) | STATUS_POISON;
    battler->turns.poison = 0;
    return 1;
}

/* `mask`: STATUS_POW, STATUS_DEF, STATUS_SPEED */
void status_end_stats(ActorPart *battler, u32 mask)
{
    if (mask & STATUS_POW)
        battler->powScale = Q8(1.0);
    if (mask & STATUS_DEF)
        battler->defScale = Q8(1.0);
    if (mask & STATUS_SPEED)
        battler->speedScale = Q8(1.0);

    battler->status &= ~mask;
}

/* Remembers which sprite of the battler is in front: its marks go before that one. */
void part_cache_front_sprite(ActorPart *obj)
{
    if (obj->turns.frontCached == 0)
    {
        obj->frontSprite = enemy_front_sprite(&obj->body);
        obj->turns.frontCached = 1;
    }
}

/* ==========================================================================
 * Down, tripped and heavy: the chances
 * ========================================================================== */

/* How long the battler stays down (0-2 turns) depends on two rolls. For a bro the stache of the attacker
 * against its own counts as well. */
bool status_try_down(ActorPart *battler, s32 value)
{
    u32 result;

    /* already down: nothing changes */
    if (battler->status & STATUS_DOWN)
        return false;

    /* a bro: the trousers change the rolls */
    if (battler->id < 0)
    {
        s32 penalty;

        /* the same bug as with the poison */
        u8 kind = gParty->bros[~battler->id].gearStat[WORN_PANTS_EFFECT];
        World *world = gWorld;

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

        /* the rate: the battler's stache divided by the active bro's stache */
        s32 divisor = world->active->stache;
        s32 rate = battler->stache_8_8() / divisor;
        s32 chance = 100 - value;
        chance = (rate * chance) / 256;

        /* the trousers narrow the range of the first roll */
        s32 limit = penalty / 3;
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

        /* 0 turns: the battler does not go down */
        battler->turns.down = result;
        if (battler->turns.down == 0)
            return false;
    }
    else
    {
        /* an enemy: its class decides the chances */
        s32 limit = 100 - gDownChancePct[PART_DOWN_CLASS(battler->tmpl->status)];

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
            s32 chance = value - (limit / 3);
            s32 roll = rand_below(100, mt19937_next());

            /* the first roll: if it fails, the battler does not go down */
            if (chance < roll)
            {
                result = 0;
            }
            else
            {
                /* the second roll: one turn, or two */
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

        /* the mark shows at once */
        battler->markFrame = -1;
        battler->markTimer = 1;
        if (battler->turns.frontCached == 0)
            part_cache_front_sprite(battler);
    }

    /* the battler is down now */
    battler->status = (battler->status & ~STATUS_NO_TURN) | STATUS_DOWN;
    return true;
}

/* Only for a bro: with half the chance, for one turn, and not while it can't act already. */
bool status_try_tripped(ActorPart *battler, s32 chance)
{
    if (battler->status & STATUS_NO_TURN)
        return false;

    u8 kind = gParty->bros[~battler->id].gearStat[WORN_PANTS_EFFECT]; /* the same bug as with the poison */
    if (kind != GEAR_EFFECT_DOWN_DODGE_30)
    {
        if (kind == GEAR_EFFECT_DOWN_DODGE_60)
            chance -= 60;
    }
    else
    {
        chance -= 30;
    }

    s32 halfChance = chance / 2;
    s32 roll = rand_below(100, mt19937_next());
    if (halfChance < roll)
        return false;

    battler->status |= STATUS_TRIPPED;
    battler->turns.down = 1;
    return true;
}

/* Returns 1 when the roll succeeds. A battler with STATUS_LIGHT only loses that: for good or, when it comes
 * from its trousers, for the 4 turns the new status would have lasted (status_end_weight). */
bool status_try_heavy(ActorPart *battler, s32 chance)
{
    if (battler->status & STATUS_HEAVY)
        return 0;

    s32 roll = rand_below(100, mt19937_next());
    if (chance < roll)
        return 0;

    u16 before = battler->status;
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
bool status_try_light(ActorPart *battler, s32 chance)
{
    if (battler->status & STATUS_LIGHT)
        return 0;

    s32 roll = rand_below(100, mt19937_next());
    if (chance < roll)
        return 0;

    u16 before = battler->status;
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

static bool status_try_no_jump(ActorPart *battler, s32 chance)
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

static bool status_try_no_hammer(ActorPart *battler, s32 chance)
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

static bool status_try_no_hand(ActorPart *battler, s32 chance)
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

static bool status_try_no_items(ActorPart *battler, s32 chance)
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

/* ==========================================================================
 * Stat changes: Pow, Def and Speed
 * ========================================================================== */

/* `factor` (8.8) becomes powScale for 5 turns. A factor of 1 or more always works; a lower one needs a roll,
 * from whose chance an enemy takes a third of what its class in gStatChancePct lacks to 100% (0%: it is
 * immune). */
bool status_change_pow(ActorPart *battler, u16 factor, s32 chance)
{
    /* a factor under 1 lowers Pow, and that needs a roll first */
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
            s32 resist = 100 - gStatChancePct[PART_STAT_CLASS(battler->tmpl->status)];

            if (resist == 100)
                return 0;

            if (resist != 0)
            {
                if (!status_takes_hold(chance, resist))
                    return 0;
            }

            /* the enemy gets its stat mark above its head */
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

    /* the new factor lasts 5 turns */
    battler->powScale = factor;
    battler->turns.pow = 5;
    return 1;
}

/* Lowers the Def of a battler when the factor is below 256, and raises it otherwise. The change lasts 5
 * turns. */
bool status_change_def(ActorPart *battler, u16 factor, s32 chance)
{
    if (factor < 256)
    {
        /* a bro only rolls against the chance */
        if (battler->id < 0)
        {
            s32 roll = rand_below(100, mt19937_next());

            if (chance < roll)
                return 0;
        }
        else
        {
            /* an enemy's resistance comes from its class */
            s32 resist = 100 - gStatChancePct[PART_STAT_CLASS(battler->tmpl->status)];

            if (resist == 100)
                return 0;

            if (resist != 0)
            {
                if (!status_takes_hold(chance, resist))
                    return 0;
            }

            /* the mark of the change is shown again */
            part_cache_front_sprite(battler);
            battler->statMark = -1;
        }

        /* the battler now has lower Def */
        battler->status = (battler->status & ~STATUS_DEF) | STATUS_DEF_DOWN;
    }
    else
    {
        /* for an enemy the mark of the raise is shown */
        if (battler->id >= 0)
        {
            part_cache_front_sprite(battler);
            battler->statMark = -1;
        }

        battler->status = (battler->status & ~STATUS_DEF) | STATUS_DEF_UP;
    }

    /* the factor and the turns of the change are kept */
    battler->defScale = factor;
    battler->turns.def = 5;
    return 1;
}

/* Lowers the Speed of a battler when the factor is below 256, and raises it otherwise. The change lasts 5
 * turns. */
bool status_change_speed(ActorPart *battler, u16 factor, s32 chance)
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
            s32 resist = 100 - gStatChancePct[PART_STAT_CLASS(battler->tmpl->status)];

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

        /* the battler now has lower Speed */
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

    /* the factor and the turns of the change are kept */
    battler->speedScale = factor;
    battler->turns.speed = 5;
    return 1;
}

/* ==========================================================================
 * Ending the statuses
 * ========================================================================== */

void status_end_down(ActorPart *battler)
{
    if (battler->status & STATUS_DOWN)
    {
        battler->status &= ~STATUS_DOWN;
        battler->turns.down = 0;

        if (battler->id < 0)
        {
            if (battler->turns.statusEnds == 0)
            {
                TaskNode *task = blocking_task_add(bro_get_up_start);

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
void status_end_weight(ActorPart *battler)
{
    /* when the weight status runs out */
    if (battler->turns.weight != 0)
    {
        battler->status &= ~STATUS_WEIGHT;

        /* a bro gets back the weight of his trousers */
        if (battler->id < 0)
        {
            u32 kind = battler->gearEffect[WORN_PANTS];
            u32 bits = battler->status;
            u32 next;

            /* the trousers give their weight back: light, heavy, or none */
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

void status_end_poison(ActorPart *battler)
{
    if (battler->status & STATUS_POISONED)
    {
        if (battler->id < 0 && battler->turns.statusEnds == 0)
        {
            TaskNode *task = blocking_task_add(bro_cured_load);

            task->obj = battler;
            battler->turns.statusEnds = 1;
        }

        battler->status &= ~STATUS_POISONED;
    }
}

void status_end_sealed(ActorPart *battler)
{
    battler->status &= ~STATUS_SEALED;
}

void status_end_pow_down(ActorPart *battler)
{
    if (battler->status & STATUS_POW_DOWN)
    {
        battler->status &= ~STATUS_POW_DOWN;
        battler->powScale = Q8(1.0);
    }
}

void status_end_def_down(ActorPart *battler)
{
    if (battler->status & STATUS_DEF_DOWN)
    {
        battler->status &= ~STATUS_DEF_DOWN;
        battler->defScale = Q8(1.0);
    }
}

void status_end_speed_down(ActorPart *battler)
{
    if (battler->status & STATUS_SPEED_DOWN)
    {
        battler->status &= ~STATUS_SPEED_DOWN;
        battler->speedScale = Q8(1.0);
    }
}

/* ==========================================================================
 * Bros that shake off poison and get up
 * ========================================================================== */

/* The bro shakes off the poison: loads the picture first, then plays it. */
void bro_cured_load(TaskNode *task)
{
    ActorPart *bro = task->obj;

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

void bro_cured_start(TaskNode *task)
{
    if (!is_unpacking())
    {
        ActorPart *bro = task->obj;

        sprite_set_action(&bro->body, ONLY_ACTION,
                          bro->id == PART_ID_MARIO ? SPRITE_MARIO_CURED : SPRITE_LUIGI_CURED, 0);
        play_sound(bro->id == PART_ID_MARIO ? SE_MARIO_SHAKES_OFF : SE_LUIGI_SHAKES_OFF, -1);
        task->timer = 16;
        task->fn = bro_cured_wait;
    }
}

void bro_cured_wait(TaskNode *task)
{
    if (task->timer != 0 && --task->timer != 0)
        return;

    play_sound(SE_BRO_CURED, -1);
    task->fn = bro_cured_finish;
}

void bro_cured_finish(TaskNode *task)
{
    ActorPart *bro = task->obj;
    Actor *body = &bro->body;

    if (body->sprite->animDone)
    {
        sprite_set_action(body, REST_ACTION, OWN_SPRITE, 0);
        bro->turns.statusEnds = 0;
        task->fn = NULL;
    }
}

static void bro_get_up_start(TaskNode *task)
{
    ActorPart *bro = task->obj;

    if (bro->body.side == SIDE_HERO)
    {
        Actor *body = &bro->body;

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

void bro_get_up_finish(TaskNode *task)
{
    ActorPart *bro = task->obj;
    Actor *body = &bro->body;

    if (body->sprite->animDone)
    {
        sprite_set_action(body, REST_ACTION, OWN_SPRITE, 0);
        bro->turns.statusEnds = 0;
        task->fn = NULL;
        sound_stop_song(bro->id == PART_ID_MARIO ? SE_MARIO_RECOVERS : SE_LUIGI_RECOVERS);
    }
}
