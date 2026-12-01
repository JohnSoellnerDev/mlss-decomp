#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x0C];
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags;
};

struct ActorPart
{
    u8 filler0[0xB4];
    u8 flagB4;
    u8 fillerB5[0xBA - 0xB5];
    s16 valueBA;
    u8 fillerBC[0xD8 - 0xBC];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler1[0xEC - 0xE4];
    s16 slot;
    u8 filler2[0x11E - 0xEE];
    u16 unk11E;
};

struct ActorObj
{
    u8 filler0[0x08];
    struct ActorPose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x28 - 0x1C];
    struct ActorPart *part;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActorObj *);
    u8 filler50[0x58 - 0x50];
    s32 (*handler58)(struct ActorObj *, u32);
    s32 (*handler5C)(struct ActorObj *);
    s32 (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    s32 link;
    u8 filler70[0x74 - 0x70];
    u8 byte74;
    u8 byte75;
    u8 filler76;
    u8 mode;
    u8 dir;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x9C - 0x90];
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 paramA8;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

struct PoseModeBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

// A trail node (as in code_080DD204.c); ActorObj embeds the head of its chain at 0x0C.
struct TrailNode
{
    struct TrailNode *next;
    s32 x;
    s32 y;
    s32 h;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void obj_release(struct ActorObj *obj);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);

void obj_orbit_place(struct ActorObj *obj, s32 cx, s32 cy, s32 ch, s32 radius, s32 angle, s32 tilt);
void obj_set_sprite_offsets(struct ActorObj *obj, s32 x, s32 y, s32 h, s32 depthOfs);
extern u8 gUnk_03000E15; /* the sprite action obj_orbit_place should show (set by the callers) */

static inline void obj_release_chain(struct ActorObj *obj)
{
    struct ActorObj *child = obj->child;
    struct ActorObj *grandchild = child->child;

    grandchild->param9C = 1;
    grandchild->child->param9C = 1;
    obj_release(child);
    obj_release(obj);
}

/* Drifts a map object along x at its speed (dx) and places it on its orbit. Near its end point
   (paramA0 - 0x3000) the sprite action switches to 2 and the orbit radius (dy) shrinks step by step until
   it is zero, then the chain is released; past the end point the chain is released at once. */
void map_obj_drift_x(struct ActorObj *obj)
{
    register s16 *speed asm("r1") = &obj->dx;

    obj->targetX += *speed;
    obj_orbit_place(obj, obj->targetX, obj->targetY, obj->targetH, obj->dy, (s16)obj->timer, obj->param9C / 0x100);
    obj_set_sprite_offsets(obj, obj->targetX, obj->targetY, obj->targetH, obj->dy);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->targetX > obj->paramA0 - 0x3000)
    {
        gUnk_03000E15 = 2;
        if (obj->dy > 0)
        {
            obj->dy--;
        }
        else
        {
            obj_release_chain(obj);
        }
    }
    if (obj->targetX > obj->paramA0)
    {
        obj_release_chain(obj);
    }
}

extern u8 gUnk_03000E14; /* the sprite action obj_orbit_place last showed */
/* Places obj on an orbit around the centre (cx, cy, ch): the angle sets how high it is and how far
 * round it swings, and the tilt sets the direction. Each trail node follows the same orbit, a little
 * further round than the one before it. A changed sprite action (gUnk_03000E15) is applied first. */
void obj_orbit_place(struct ActorObj *obj, s32 cx, s32 cy, s32 ch, s32 radius, s32 angle, s32 tilt)
{
    s32 screen[3];
    struct TrailNode *node;
    s32 i;
    s32 spread;
    s32 ringY;
    s32 nodeAngle;
    s32 nodeX;
    s32 nodeY;
    s32 nodeH;

    if (obj->pose->flags & 8)
    {
        if (gUnk_03000E14 != gUnk_03000E15)
        {
            sprite_set_action(obj, gUnk_03000E15, 0, 0);
            if ((gUnk_03000E14 = gUnk_03000E15) == 2)
                ((struct PoseModeBits *)&obj->pose->flags)->mode = 1;
        }
    }
    spread = (gCosineTable[angle & 0xFF] / 0x40) * radius;
    ringY = (gCosineTable[tilt & 0xFF] / 0x40) * (spread / 0x100);
    obj->posX = (gSineTable[tilt & 0xFF] / 0x40) * (spread / 0x100) + cx;
    obj->posY = ringY + cy;
    obj->posH = (gSineTable[angle & 0xFF] / 0x40) * radius + ch;
    screen[0] = obj->posX / 0x100;
    screen[1] = obj->posY / 0x100;
    screen[2] = obj->posH / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    obj->child->posX = cx;
    obj->child->posY = cy;
    obj->child->posH = 0;
    for (node = (struct TrailNode *)obj->filler0C, i = 0; node != NULL; node = node->next, i++)
    {
        nodeAngle = (angle + (i << 8) / 11) & 0xFF;

        spread = (gCosineTable[nodeAngle] / 0x40) * radius;
        ringY = (gCosineTable[tilt & 0xFF] / 0x40) * (spread / 0x100);
        nodeX = (gSineTable[tilt & 0xFF] / 0x40) * (spread / 0x100) + cx;
        nodeY = ringY + cy;
        nodeH = (gSineTable[nodeAngle] / 0x40) * radius + ch;
        node->x = nodeX;
        node->y = nodeY;
        node->h = nodeH;
    }
}

/* Places a map object at its offsets dx, dy, dh (whole pixels): stores its position in 8.8 fixed
 * point, converts it back to pixels for the camera offset, and releases the object when param9C is set. */
void map_obj_place_from_offsets(struct ActorObj *obj)
{
    s32 screenPos[3];

    obj->posX = obj->dx * 0x100;
    obj->posY = obj->dy * 0x100;
    obj->posH = obj->dh * 0x100;
    screenPos[0] = obj->posX / 0x100;
    screenPos[1] = obj->posY / 0x100;
    screenPos[2] = obj->posH / 0x100;
    offset_three_words_camera(&screenPos[0], &screenPos[1], &screenPos[2], 0);
    if (obj->param9C != 0)
    {
        obj_release(obj);
    }
}

/* Sets the screen offsets of the two sprite children of obj from its 8.8 fixed-point
   position x, y and height h: both children take x and y, and their heights split h by +-depthOfs. */
void obj_set_sprite_offsets(struct ActorObj *obj, s32 x, s32 y, s32 h, s32 depthOfs)
{
    struct ActorObj *child = obj->child;
    struct ActorObj *grandchild = child->child;

    child->dx = grandchild->dx = x / 0x100;
    child->dy = grandchild->dy = y / 0x100;
    child->dh = h / 0x100 + depthOfs;
    grandchild->dh = h / 0x100 - depthOfs;
}
