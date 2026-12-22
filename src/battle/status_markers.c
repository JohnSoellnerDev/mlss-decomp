/* The small pictures over a battler that show his statuses. Each is one or two OAM entries that are put in
 * front of the ones of his sprite, so they are drawn with it. */

#include "global.h"
#include "struct/sprite.h"
#include "battle/status_markers.h"
#include "actor/actor_candidates.h"
#include "struct/world.h"
#include "globals.h"
#include "struct/obj_list_head.h"

/* The two stars of STATUS_DOWN stand half a circle apart (steps 2n and 2n + 1). */
extern u8 gDownStarSteps[];
extern s8 gDownStarX[];
extern s8 gDownStarY[];

/* How far the weight of STATUS_HEAVY has come down in each frame, and how long the frame lasts */
extern s8 gHeavyMarkY[];
extern s8 gHeavyMarkTimes[];

/* The five feathers of STATUS_LIGHT: when each appears and goes, where it starts and where in its swaying */
extern s8 gFeatherFirstFrame[];
extern u8 gFeatherLastFrame[];
extern s8 gFeatherX[];
extern u8 gFeatherY[];
extern u8 gFeatherPhase[];

/* The swaying in ten steps: picture, distance to the side and flip */
extern u8 gFeatherTiles[];
extern s8 gFeatherSway[];
extern u8 gFeatherFlip[];

/* Whether the sprite is drawn in this frame, so a mark can join it */
#define SPRITE_IS_DRAWN(sprite) \
    ((sprite)->oamNodes != NULL && (sprite)->oamNodes->attr3 == 0 && !(sprite)->flags.bits.hidden)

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

/* One mark for each battler, and for an enemy also the arrows of changed stats. The stars of STATUS_DOWN go on
 * turning while nothing is drawn. */
void status_marks_update(void)
{
    struct ActorPart **slot;
    struct ActorPart *unit;
    s32 i;

    slot = gWorld->slots;
    for (i = 6; i > 0; slot++, i--)
    {
        unit = *slot;
        if (unit == NULL || unit->body.mode.bits.side != SIDE_ENEMY)
        {
            continue;
        }
        if ((unit->status & STATUS_DOWN) != 0)
        {
            /* the cached pose is only valid while the unit is linked to itself */
            if (unit != unit->link || unit->body.sprite != unit->lowestPose)
            {
                unit->lowestPose = enemy_front_sprite(&unit->body);
            }
            status_mark_down(unit);
            if (!unit->turns.b.flags.bits.poseCached)
            {
                continue;
            }
        }
        else
        {
            if (!unit->turns.b.flags.bits.poseCached)
            {
                continue;
            }
            if ((unit->status & STATUS_POISON_SHORT) != 0)
            {
                status_mark_poison_short(unit);
            }
            else if ((unit->status & STATUS_POISON) != 0)
            {
                status_mark_poison(unit);
            }
        }
        if ((unit->status & STATUS_STATS) != 0)
        {
            status_mark_stats(unit);
        }
    }
    /* slot now points at the heroes, slots[6] and [7] */
    for (i = 0; i < 2; i++, slot++)
    {
        unit = *slot;
        if (unit != NULL && unit->body.mode.bits.side == SIDE_HERO && unit->turns.b.flags.bits.poseCached)
        {
            if ((unit->status & STATUS_HEAVY) != 0)
            {
                status_mark_heavy(unit);
            }
            else if ((unit->status & STATUS_LIGHT) != 0)
            {
                status_mark_light(unit);
            }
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
        obj->markTimer = (((frame ^ 1) & 1) << 1) + 2;
        if (obj->markFrame > 7)
        {
            obj->markFrame = 0;
        }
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
        star->attr0 = (gDownStarY[step] + yA) & 0xFF;
        xA = obj->setup->ofsX + (u16)sprite->x;
        star->attr1 = (gDownStarX[step] + xA) & 0x1FF;
        star->attr2 = 0xB89B;
        yB = obj->setup->ofsY + (u16)sprite->y - obj->setup->ofsZ;
        otherStep = step ^ 1;
        other->attr0 = (gDownStarY[otherStep] + yB) & 0xFF;
        xB = obj->setup->ofsX + (u16)sprite->x;
        other->attr1 = (gDownStarX[otherStep] + xB) & 0x1FF;
        other->attr2 = 0xB89C;
        if (obj->lowestPose == NULL)
        {
            obj->lowestPose = enemy_front_sprite(&obj->body);
        }
        OAM_PUT_BEFORE_SPRITE(star, other, obj->lowestPose);
    }
}

/* Draws a poison mark over the battler; it goes up for five frames and back down for three. */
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
        /* up by one pixel a frame for frames 0-4, back down for 5-7 */
        if (obj->markFrame <= 4)
        {
            screenY = rest - obj->markFrame;
            oam->attr0 = screenY & 0xFF;
        }
        else
        {
            s32 low = top - 0x10;

            screenY = low + obj->markFrame;
            oam->attr0 = screenY & 0xFF;
        }
        oam->attr1 = (obj->setup->ofsX + sprite->x - 3) & 0x1FF;
        oam->attr2 = picture;
        if (obj->lowestPose == NULL)
            obj->lowestPose = enemy_front_sprite(&obj->body);
        /* move the entry from the free list into the pose's ring */
        oam->prev->next = oam->next;
        oam->next->prev = oam->prev;
        ring = obj->lowestPose->oamNodes;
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
        obj->markTimer = 0xC;
        if (obj->markFrame > 7)
        {
            obj->markFrame = 0;
        }
    }
    draw_poison_mark(obj, 0xB899);
}

/* STATUS_POISON: the same with another picture, which stays shorter at both ends. */
void status_mark_poison(struct ActorPart *obj)
{
    if (--obj->markTimer == 0)
    {
        obj->markFrame++;
        if (obj->markFrame == 2 || obj->markFrame == 6)
            obj->markTimer = 6;
        else
            obj->markTimer = 0xC;
        if (obj->markFrame > 7)
        {
            obj->markFrame = 0;
        }
    }
    draw_poison_mark(obj, 0xB89A);
}

/* The changed stats take turns, 64 frames each: the stat's name and an arrow up or down that hops. */
void status_mark_stats(struct ActorPart *obj)
{
    s16 stat = obj->statMark;
    struct Sprite *sprite;
    s32 attr2;

    if (!gWorld->ko.bits.marksHeld && (gWorld->frameCount & 0x3F) == 0x20)
    {
        s32 mask = (obj->status & STATUS_STATS) >> 2;
        u8 off;

        do
        {
            stat++;
            if (stat > 5)
            {
                stat = 0;
            }
            off = ((mask >> stat) ^ 1) & 1;
        } while (off != 0);
        obj->statMark = stat;
    }
    if (stat < 0)
    {
        return;
    }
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
        name->attr0 = (obj->setup->markY + sprite->y - 0xC) & 0xFF;
        name->attr1 = ((obj->setup->markX + sprite->x - 8) & 0x1FF) | 0x4000;
        attr2 = (stat > 3 ? 0xC800 : 0xB800) | ((stat >> 1) * 4 + 0x89);
        name->attr2 = attr2;
        stat &= 1;
        bob = 0;
        if ((gWorld->frameCount & 0x3F) < 0x20)
        {
            bob = 1;
        }
        arrowY = sprite->y + obj->setup->markY - 0xC + (stat ? 2 : -2) * bob;
        arrowY = (arrowY & 0xFF) | 0x8000;
        arrow->attr0 = arrowY;
        arrow->attr1 = (obj->setup->markX + sprite->x + 8) & 0x1FF;
        arrow->attr2 = (stat * 2 + 0x95) | 0xB800;
        if (obj->lowestPose == NULL)
        {
            obj->lowestPose = enemy_front_sprite(&obj->body);
        }
        OAM_PUT_BEFORE_SPRITE(name, arrow, obj->lowestPose);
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
        {
            obj->markFrame = 0;
        }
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
        left->attr0 = y & 0xFF;
        left->attr1 = ((x - 0xC) & 0x1FF) | 0x4000;
        palette = bank << 12;
        left->attr2 = palette | 0x8BA;
        right->attr0 = (y & 0xFF) | 0x8000;
        right->attr1 = (x + 4) & 0x1FF;
        right->attr2 = palette | 0x8BE;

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
        {
            obj->markFrame = 0;
        }
    }
    sprite = obj->body.sprite;
    if (SPRITE_IS_DRAWN(sprite))
    {
        for (bank = 0; bank <= 15 && ((sprite->palMask >> bank) & 1) == 0; bank++)
            ;
        firstNode = gModelCtx->oamCur;
        node = firstNode;
        x = sprite->x;
        y = sprite->y;
        for (i = 0; i <= 4; i++)
        {
            frameNow = obj->markFrame;
            first = gFeatherFirstFrame[i];
            if (frameNow >= first && frameNow <= (s8)gFeatherLastFrame[i])
            {
                age = frameNow - first;
                swayStep = (age + (s8)gFeatherPhase[i]) % 10;
                node->attr0 = ((s8)gFeatherY[i] + y - age) & 0xFF;
                startX = gFeatherX[i] + x;
                node->attr1 =
                    ((gFeatherSway[swayStep] + startX) & 0x1FF) | ((s8)gFeatherFlip[swayStep] << 12);
                node->attr2 = (((bank << 16) >> 4) | 0x800) | ((s8)gFeatherTiles[swayStep] + 0xB8);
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
