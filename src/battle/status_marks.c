/* The small pictures over a battler that show his statuses. Each is one or two OAM entries that are put in
 * front of the ones of his sprite, so they are drawn with it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/status_marks.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/obj_list_head.h"
#include "struct/sprite.h"
#include "struct/world.h"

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

/* Whether the sprite is drawn in this frame, so a mark can join it */
#define SPRITE_IS_DRAWN(sprite) \
    ((sprite)->oamNodes != NULL && (sprite)->oamNodes->attr3 == 0 && !(sprite)->flags.hidden)

/* Takes the nodes from `first` to `last` out of the free ones and puts them in front of the sprite's. */
#define OAM_PUT_BEFORE_SPRITE(first, last, sprite) \
    {                                              \
        struct OamNode *ring;                      \
        struct OamNode *ringPrev;                  \
                                                   \
        (first)->prev->next = (last)->next;        \
        (last)->next->prev = (first)->prev;        \
        ring = (sprite)->oamNodes;                 \
        (last)->next = ring;                       \
        ringPrev = ring->prev;                     \
        (first)->prev = ringPrev;                  \
        ringPrev->next = (first);                  \
        (last)->next->prev = (last);               \
    }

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
        if (unit == NULL || unit->body.mode.side != SIDE_ENEMY)
            continue;

        if ((unit->status & STATUS_DOWN) != 0)
        {
            /* the cached pose is only valid while the unit is linked to itself */
            if (unit != unit->link || unit->body.sprite != unit->frontSprite)
                unit->frontSprite = enemy_front_sprite(&unit->body);
            status_mark_down(unit);
            if (unit->turns.frontCached == 0u)
                continue;
        }
        else
        {
            if (unit->turns.frontCached == 0u)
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
        if (unit != NULL && unit->body.mode.side == SIDE_HERO && unit->turns.frontCached != 0u)
        {
            if ((unit->status & STATUS_HEAVY) != 0)
                status_mark_heavy(unit);
            else if ((unit->status & STATUS_LIGHT) != 0)
                status_mark_light(unit);
        }
    }
}

/* STATUS_DOWN: two stars circle over the head. */
void status_mark_down(struct ActorPart *obj)
{
    struct Sprite *sprite;
    struct OamNode *star;
    struct OamNode *other;
    s32 yA;
    s32 xA;
    s32 yB;
    s32 xB;
    s32 frame;
    u8 step;
    s32 otherStep;

    if (--obj->markTimer == 0)
    {
        frame = (u8)obj->markFrame + 1;
        obj->markFrame = frame;
        obj->markTimer = is_even(frame) * 2 + 2;

        if (obj->markFrame > 7)
            obj->markFrame = 0;
    }

    sprite = obj->body.sprite;
    if (SPRITE_IS_DRAWN(sprite))
    {
        star = gModelCtx->oamCur;
        other = star->next;
        step = gDownStarSteps[obj->markFrame];
        gModelCtx->oamCur = other->next;
        gModelCtx->oamUsed += 2;
        other->attr3 = 0;
        star->attr3 = 0;

        yA = obj->setup->ofsY + (u16)sprite->y - obj->setup->ofsZ;
        star->attr0 = OAM_Y(gDownStarY[step] + yA);
        xA = obj->setup->ofsX + (u16)sprite->x;
        star->attr1 = OAM_X(gDownStarX[step] + xA);
        star->attr2 = OAM_PALETTE(11) | OAM_PRIORITY(2) | 0x9B;

        yB = obj->setup->ofsY + (u16)sprite->y - obj->setup->ofsZ;
        otherStep = step ^ 1;
        other->attr0 = OAM_Y(gDownStarY[otherStep] + yB);
        xB = obj->setup->ofsX + (u16)sprite->x;
        other->attr1 = OAM_X(gDownStarX[otherStep] + xB);
        other->attr2 = OAM_PALETTE(11) | OAM_PRIORITY(2) | 0x9C;

        if (obj->frontSprite == NULL)
            obj->frontSprite = enemy_front_sprite(&obj->body);
        OAM_PUT_BEFORE_SPRITE(star, other, obj->frontSprite);
    }
}

/* Draws a poison mark over the battler; it goes up for five steps and back down for three. */
static inline void draw_poison_mark(struct ActorPart *obj, u32 picture)
{
    struct Sprite *sprite;

    sprite = obj->body.sprite;
    if (SPRITE_IS_DRAWN(sprite))
    {
        struct OamNode *oam = gModelCtx->oamCur;
        struct OamNode *ring;
        struct OamNode *ringPrev;
        s32 top;
        s32 rest;
        s32 screenY;

        gModelCtx->oamCur = oam->next;
        gModelCtx->oamUsed++;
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
        oam->attr2 = picture;
        if (obj->frontSprite == NULL)
            obj->frontSprite = enemy_front_sprite(&obj->body);

        /* move the entry from the free list into the pose's ring */
        oam->prev->next = oam->next;
        oam->next->prev = oam->prev;
        ring = obj->frontSprite->oamNodes;
        oam->next = ring;
        ringPrev = ring->prev;
        oam->prev = ringPrev;
        ring->prev = oam;
        ringPrev->next = oam;
    }
}

/* STATUS_POISON_SHORT: a picture that goes up and down. */
void status_mark_poison_short(struct ActorPart *obj)
{
    if (--obj->markTimer == 0)
    {
        obj->markFrame++;
        obj->markTimer = 12;
        if (obj->markFrame > 7)
            obj->markFrame = 0;
    }

    draw_poison_mark(obj, OAM_PALETTE(11) | OAM_PRIORITY(2) | 0x99);
}

/* STATUS_POISON: the same with another picture, which passes the middle of its way faster. */
void status_mark_poison(struct ActorPart *obj)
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

    draw_poison_mark(obj, OAM_PALETTE(11) | OAM_PRIORITY(2) | 0x9A);
}

/* The changed stats take turns, 64 frames each: the stat's name and an arrow up or down that hops. */
void status_mark_stats(struct ActorPart *obj)
{
    s16 stat = obj->statMark;
    struct Sprite *sprite;
    s32 attr2;

    if (!gWorld->ko.marksHeld && gWorld->frameCount % 64 == 32)
    {
        s32 mask = (obj->status & STATUS_STATS) >> 2;

        do
        {
            stat++;
            if (stat > 5)
                stat = 0;
        } while (BIT_IS_CLEAR(mask, stat));

        obj->statMark = stat;
    }

    if (stat < 0)
        return;

    sprite = obj->body.sprite;
    if (SPRITE_IS_DRAWN(sprite))
    {
        struct OamNode *name = gModelCtx->oamCur;
        struct OamNode *arrow = name->next;
        s32 bob;
        s32 arrowY;

        gModelCtx->oamCur = arrow->next;
        gModelCtx->oamUsed += 2;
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
        OAM_PUT_BEFORE_SPRITE(name, arrow, obj->frontSprite);
    }
}

/* STATUS_HEAVY: a weight that comes down on the bro; its frames differ in length (gHeavyMarkTimes). */
void status_mark_heavy(struct ActorPart *obj)
{
    struct Sprite *sprite;
    struct OamNode *left;
    struct OamNode *right;
    s32 remaining = obj->markTimer - 1;
    s16 bank;
    s32 y;
    s32 x;
    s32 palette;

    obj->markTimer = remaining;

    if ((remaining << 16) == 0)
    {
        obj->markFrame++;
        if (obj->markFrame > 9)
            obj->markFrame = 0;
        obj->markTimer = gHeavyMarkTimes[obj->markFrame];
    }

    sprite = obj->body.sprite;
    if (SPRITE_IS_DRAWN(sprite))
    {
        bank = 0;
        while (bank < 16 && !((sprite->palMask >> bank) & 1))
            bank++;

        left = gModelCtx->oamCur;
        x = sprite->x;
        y = sprite->y + gHeavyMarkY[obj->markFrame];
        right = left->next;
        gModelCtx->oamCur = right->next;
        gModelCtx->oamUsed += 2;
        right->attr3 = 0;
        left->attr3 = 0;

        left->attr0 = OAM_Y(y);
        left->attr1 = OAM_X(x - 12) | OAM_SIZE(1);
        palette = OAM_PALETTE(bank);
        left->attr2 = palette | (OAM_PRIORITY(2) | 0xBA);
        right->attr0 = OAM_Y(y) | OAM_TALL;
        right->attr1 = OAM_X(x + 4);
        right->attr2 = palette | (OAM_PRIORITY(2) | 0xBE);

        OAM_PUT_BEFORE_SPRITE(left, right, sprite);
    }
}

/* STATUS_LIGHT: five feathers rise beside the bro one after the other, swaying as they go. */
void status_mark_light(struct ActorPart *obj)
{
    struct Sprite *sprite;
    struct OamNode *firstNode;
    struct OamNode *node;
    s32 x;
    s32 y;
    s32 frame;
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
        frame = (u8)obj->markFrame + 1;
        obj->markFrame = frame;

        if ((s8)frame > 25)
            obj->markFrame = 0;
    }

    sprite = obj->body.sprite;
    if (SPRITE_IS_DRAWN(sprite))
    {
        for (bank = 0; bank < 16 && ((sprite->palMask >> bank) & 1) == 0; bank++)
            ;

        firstNode = gModelCtx->oamCur;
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
                gModelCtx->oamUsed += 1;
                node->attr3 = 0;
                node = node->next;
            }
        }

        gModelCtx->oamCur = node;
        node = node->prev;
        OAM_PUT_BEFORE_SPRITE(firstNode, node, sprite);
    }
}
