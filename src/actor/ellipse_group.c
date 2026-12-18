/* Ellipse group of orbiting bodies: spiral in and out around a centre, the twin part chain and
 * the link effects. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite_entry.h"
#include "struct/orbit_node.h"
#include "system/ram_routines.h"
#include "actor/ellipse_group.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "structs.h"
#include "battle/partner_contact.h"

struct FlagBit1
{
    u8 lo : 1;
    u8 bit1 : 1;
    u8 hi : 6;
};

struct MemberData
{
    u8 filler0[0x1C];
    u8 flags;
};

struct ChainMember
{
    struct ChainMember *next;
    u8 filler4[0x10 - 0x4];
    u8 *anim;
    u8 fillerR14[0xF0 - 0x14];
    struct MemberData *mdata;
};
extern s32 step_motion(struct Actor *body);
void place_targets(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed);
extern s32 candidates_advance_progress(struct Actor *body);
extern void set_motion_start(struct Actor *body, u32 speed);

/* Ellipse radii in 1/256 pixel units, and the table index of each orbit slot. */
#define ELLIPSE_RADIUS_X 0xA0
#define ELLIPSE_RADIUS_Y 0x8C
#define ELLIPSE_SLOT_A 216
#define ELLIPSE_SLOT_B 40
/* Offset of an ellipse point from the centre, scaled by the table's 0x4000 unit. */
#define ELLIPSE_OFFSET_X(slot) (((gCosineTable[slot] / 0x40) * ELLIPSE_RADIUS_X) / 0x100)
#define ELLIPSE_OFFSET_Y(slot) ((((gSineTable[slot] / 0x40) * ELLIPSE_RADIUS_X) / 0x100) * ELLIPSE_RADIUS_Y / 0x100)
extern s8 gScriptA[];

/* If the body's sprite has flag 8 set, the body starts action 0x19 and spawns linked parts
   0x4032, 0x4031 and 0x4033. The first gets the arrange_group_on_ellipse state, the third
   gets a chain of eight sprite nodes and the place_chain_nodes state, and one more 0x4033
   part is added. Then slot 0xD5 is set to -1 and the body's state is cleared. */
void build_part_chain(struct Actor *body)
{
    struct Actor *part;
    struct SpriteNode *chainHead;
    struct SpriteNode *node;
    struct SpriteNode **link;
    s32 i;

    if ((body->sprite->flags.byte & 8) != 0)
    {
        sprite_set_action((struct SpriteObj *)body, 0x19, 0, 0);
        body->sprite->flags.bits.mode = 0;
        part = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x4032, (struct PoolObj *)0);
        part->flags78 = (part->flags78 & 0x1F) | 0x40;
        ((struct FlagBit1 *)&part->flags)->bit1 = 1;
        part->state = (void *)arrange_group_on_ellipse;
        part = (struct Actor *)obj_spawn_linked((struct PoolObj *)part, 0x4031, (struct PoolObj *)0);
        part->flags78 = (part->flags78 & 0x1F) | 0x40;
        ((struct FlagBit1 *)&part->flags)->bit1 = 1;
        part = (struct Actor *)obj_spawn_linked((struct PoolObj *)part, 0x4033, (struct PoolObj *)0);
        part->flags78 = (part->flags78 & 0x1F) | 0x40;
        ((struct FlagBit1 *)&part->flags)->bit1 = 1;
        obj_list_push_default((struct SpriteObj *)part);
        link = &part->nodes;
        chainHead = sprite_node_take();
        part->node = chainHead;
        chainHead->callback = (void (*))part->sprite;
        chainHead->unk8 = link;
        for (i = 0; i < 8; i++)
        {
            node = sprite_node_alloc(part->posX, part->posY, part->posZ);
            *link = node;
            link = &node->next;
        }
        node->next = 0;
        part->state = (void *)place_chain_nodes;
        part = (struct Actor *)obj_spawn_linked((struct PoolObj *)part, 0x4033, (struct PoolObj *)0);
        part->flags78 = (part->flags78 & 0x1F) | 0x40;
        ((struct FlagBit1 *)&part->flags)->bit1 = 1;
        obj_list_push_default((struct SpriteObj *)part);
        set_slot_value(0xD5, -1);
        body->state = 0;
    }
}

/* Puts the body and its child on the two orbit slots of an ellipse around the group's
 * position, starts both moving there, then hands the body to settle_members_then_orbit. */
void arrange_group_on_ellipse(struct Actor *body)
{
    place_targets(body, body->part->body.baseX / 0x100 - ELLIPSE_OFFSET_X(ELLIPSE_SLOT_A),
                  body->part->body.baseY / 0x100 - ELLIPSE_OFFSET_Y(ELLIPSE_SLOT_A),
                  0x3C, 0x100);
    place_targets(body->child, body->part->body.baseX / 0x100 - ELLIPSE_OFFSET_X(ELLIPSE_SLOT_B),
                  body->part->body.baseY / 0x100 - ELLIPSE_OFFSET_Y(ELLIPSE_SLOT_B),
                  0x3C, 0x100);
    set_motion_start(body, 0x200);
    set_motion_start(body->child, 0x200);
    body->state = (void *)settle_members_then_orbit;
}

void orbit_parts_step(struct Actor *body)
{
    struct Actor *group;
    struct Actor *child;
    s16 *cb;
    s16 *sb;
    s32 t;
    s32 modeA;
    s32 modeB;
    s32 pos;
    s32 count;
    s16 byte;
    s32 cmd;

    group = (struct Actor *)((u8 *)body->part + 8);
    t = body->targetX * 0xCC + 0x270000;
    if (t < 0)
        t += 0xFF;
    body->targetX = t >> 8;
    cb = gCosineTable;
    body->posX = group->baseX - (cb[(body->targetX / 0x100) & 0xFF] / 0x40) * 0xA0;
    sb = gSineTable;
    body->posY = group->baseY - ((sb[(body->targetX / 0x100) & 0xFF] / 0x40) * 0x5780) / 0x100;
    child = body->child;
    t = child->targetX * 0xCC + 0xD0000;
    if (t < 0)
        t += 0xFF;
    child->targetX = t >> 8;
    child->posX = group->baseX - (cb[(child->targetX / 0x100) & 0xFF] / 0x40) * 0xA0;
    child->posY = group->baseY - ((sb[(child->targetX / 0x100) & 0xFF] / 0x40) * 0x5780) / 0x100;
    if ((candidates_advance_progress(body) << 24) != 0)
        return;
    pos = 0;
    for (count = body->param9C; count > 0; count--)
    {
        while ((byte = gScriptA[pos++]) != 0)
            ;
    }
    body->paramA8 = pos;
    body->targetY = 0;
    cmd = gScriptA[body->paramA8 + 1];
    switch (cmd)
    {
    case 1:
        modeA = 0;
        break;
    case 2:
        modeA = 0;
        break;
    case 3:
        modeA = 0x50;
        break;
    case 4:
        modeA = 0x50;
        break;
    }
    body->dh = modeA;
    cmd = gScriptA[body->paramA8 + 1];
    switch (cmd)
    {
    case 1:
        modeB = 0;
        break;
    case 2:
        modeB = 0x50;
        break;
    case 3:
        modeB = 0;
        break;
    case 4:
        modeB = 0x50;
        break;
    }
    (body->child)->dh = modeB;
    body->dy = gScriptA[body->paramA8] << 4;
    body->paramA8 += 2;
    if (body->dy < 0)
        body->dx = (u8)(body->targetX / 0x100) <= 0xC0 ? -0x40 : 0xC0;
    else
        body->dx = (u8)(body->targetX / 0x100) > 0xBF ? 0x1C0 : 0xC0;
    body->state = (void *)orbit_parts_sway;
}

static inline struct Actor *sway_group(struct Actor *body)
{
    return (struct Actor *)((u8 *)body->part + 8);
}

/* One frame of a body that sways on its jump arc (landX is its angle, landY its swing speed):
   moves the swing, plays the swing sound when it crosses the middle, picks the animation of the
   member that faces the arc, places the body and its child on the group's ellipse, and when the
   arc ends, starts the next jump from the script (or lands the group). */
void orbit_parts_sway(struct Actor *body)
{
    s32 poseA;
    s32 poseB;
    struct Actor *group;
    struct ChainMember *member;
    u16 angle;
    s32 velocity;
    s16 offset;
    u16 oldOffset;

    group = sway_group(body);
    velocity = body->targetY * 31;
    velocity = (body->dy + velocity) * 8;
    body->targetY = velocity / 0x100;

    angle = body->targetX;
    body->targetX += body->targetY;
    offset = body->targetX - 0x2000;
    oldOffset = angle - 0x2000;
    if ((offset < 0 && (s16)oldOffset > 0) || (offset > 0 && (s16)oldOffset < 0))
        set_slot_value(0x47, -1);

    member = (struct ChainMember *)body->part;
    if ((member->mdata->flags & 0x80) == 0)
    {
        do
        {
            member = member->next;
        } while ((member->mdata->flags & 0x80) == 0);
    }

    angle = body->targetX;
    if ((u16)(angle - 1) <= 0x57FE && body->dy < 0)
    {
        if ((s16)body->dh < 30)
        {
            if (member->anim[0x21] != 0x28)
                sprite_set_action((struct SpriteObj *)((u8 *)member + 8), 0x28, 0, 0);
        }
        else
        {
            if (member->anim[0x21] != 0x27)
                sprite_set_action((struct SpriteObj *)((u8 *)member + 8), 0x27, 0, 0);
        }
    }

    if ((u16)(angle - 0x2801) <= 0x57FE && body->dy > 0)
    {
        if ((s16)(body->child)->dh < 30)
        {
            if (member->anim[0x21] != 0x28)
                sprite_set_action((struct SpriteObj *)((u8 *)member + 8), 0x28, 0, 0);
        }
        else
        {
            if (member->anim[0x21] != 0x27)
                sprite_set_action((struct SpriteObj *)((u8 *)member + 8), 0x27, 0, 0);
        }
    }

    if (angle > 0xA800 && body->dy > 0)
    {
        if ((s16)body->dh < 30)
        {
            if (member->anim[0x21] != 0x28)
                sprite_set_action((struct SpriteObj *)((u8 *)member + 8), 0x28, 0, 0);
        }
        else
        {
            if (member->anim[0x21] != 0x27)
                sprite_set_action((struct SpriteObj *)((u8 *)member + 8), 0x27, 0, 0);
        }
    }

    if ((u16)(angle + 0x7FFF) <= 0x67FE && body->dy < 0)
    {
        if ((s16)(body->child)->dh < 30)
        {
            if (member->anim[0x21] != 0x28)
                sprite_set_action((struct SpriteObj *)((u8 *)member + 8), 0x28, 0, 0);
        }
        else
        {
            if (member->anim[0x21] != 0x27)
                sprite_set_action((struct SpriteObj *)((u8 *)member + 8), 0x27, 0, 0);
        }
    }

    body->posX = group->baseX - gCosineTable[(body->targetX / 0x100) & 0xFF] / 0x40 * 160;
    body->posY = group->baseY - gSineTable[(body->targetX / 0x100) & 0xFF] / 0x40 * 0x5780 / 0x100;
    body->posZ = (body->posZ * 0xF3 + (s16)body->dh * 0xD00) / 0x100;

    (body->child)->targetX = ((body->child)->targetX * 0xCC + (body->targetX - 0x8000) * 0x34) / 0x100;
    (body->child)->posX = group->baseX - gCosineTable[((body->child)->targetX / 0x100) & 0xFF] / 0x40 * 160;
    (body->child)->posY = group->baseY - gSineTable[((body->child)->targetX / 0x100) & 0xFF] / 0x40 * 0x5780 / 0x100;
    (body->child)->posZ = ((body->child)->posZ * 0xF3 + (s16)(body->child)->dh * 0xD00) / 0x100;

    if (body->dy < 0)
    {
        if (((s16)body->dx << 8) < body->targetX)
            return;
    }
    else
    {
        if (body->targetX < ((s16)body->dx << 8))
            return;
    }

    body->dy = *(gScriptA + body->paramA8) << 4;
    if (body->dy != 0)
    {
        if (body->dy > 0)
            body->dx += 0x100;
        else
            body->dx -= 0x100;

        switch (gScriptA[body->paramA8 + 1])
        {
        case 1:
            poseA = 0;
            break;
        case 2:
            poseA = 0;
            break;
        case 3:
            poseA = 0x50;
            break;
        case 4:
            poseA = 0x50;
            break;
        }
        body->dh = poseA;
        switch (gScriptA[body->paramA8 + 1])
        {
        case 1:
            poseB = 0;
            break;
        case 2:
            poseB = 0x50;
            break;
        case 3:
            poseB = 0;
            break;
        case 4:
            poseB = 0x50;
            break;
        }
        (body->child)->dh = poseB;
        body->paramA8 += 2;
    }
    else
    {
        place_targets(body, body->part->body.baseX / 0x100, body->part->body.baseY / 0x100, 0x20, 0x100);
        place_targets(body->child, body->part->body.baseX / 0x100, body->part->body.baseY / 0x100, 0x20, 0x100);
        set_motion_start(body, 0x400);
        set_motion_start(body->child, 0x400);
        body->state = (void *)land_group_with_effect;
    }
}

/* Moves the body and its child to their landing spot; once both have arrived, releases the body
   and its chain of three children, and the object that owns them (data + 8) plays action 0x18
   with its sprite mode cleared, spawns effect 0x2AB7 where it stands and waits in
   end_anim_when_active_b. */
void land_group_with_effect(struct Actor *body)
{
    s32 bodyMoving = step_motion(body);
    s32 childMoving = step_motion(body->child);
    s32 negBody;
    s32 negChild;

    /* both step_motion calls returned 0 (arrived) */
    negBody = -(u8)bodyMoving;
    negChild = -(u8)childMoving;
    if ((negChild | negBody) >= 0)
    {
        s32 bits;
        s32 flags;
        struct Sprite *sprite;

        obj_release((struct PoolObj *)((body->child)->child)->child);
        obj_release((struct PoolObj *)(body->child)->child);
        obj_release((struct PoolObj *)body->child);
        obj_release((struct PoolObj *)body);
        /* from here on `body` is the group's owner */
        body = (struct Actor *)((u8 *)body->part + 8);
        sprite_set_action((struct SpriteObj *)body, 0x18, 0, 0);
        sprite = body->sprite;
        flags = sprite->flags.byte;
        bits = ~6; /* SpriteModeBits.mode = 0 */
        bits &= flags;
        sprite->flags.byte = bits;
        effect_spawn_at(0x2AB7, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        body->state = (void *)end_anim_when_active_b;
    }
}

struct OrbitFlagBits
{
    u8 lo7 : 7;
    u8 bit7 : 1;
} __attribute__((packed));

struct BodyFlag0Bits
{
    u8 bit0 : 1;
    u8 hi : 7;
};

/* A body's trail of sprite nodes (sprite_node_take). */
struct NodeList
{
    u8 filler0[4];
    struct SpriteEntry *sprite;
    struct OrbitNode *head;
};
extern u8 gEllipseStepScript[];

void set_motion_from_value(struct Actor *body, u32 value);

void place_chain_nodes(struct Actor *body)
{
    struct OrbitNode *node;
    struct Actor *owner;
    struct Actor *other;
    s32 progress;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 len;
    s32 ofsX;
    s32 ofsY;
    s32 stepX;
    s32 step;
    register s32 i asm("r5");

    node = (struct OrbitNode *)&body->nodes;
    owner = &(body->part)->body;
    other = owner->child;
    other->rate += 6;
    if ((s16)other->rate > 0x100)
        other->rate = 0x100;
    progress = (s16)other->rate;

    dx = other->posX - owner->posX;
    dy = other->posY - owner->posY;
    dz = other->posZ - (owner->posZ + 0x2000);
    len = ((s32 (*)(s32))gMathRoutines)((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16;
    if (len < 0x24)
        len = 0x24;
    ofsX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * 36 * progress, len);
    ofsY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * 0x2400, len) * 0x8C / 0x100;
    i = 4;
    stepX = dx - ofsX;
    step = 4;
    do
    {
        node->unk4 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepX * step, 5) + ofsX + owner->posX;
        node->y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dy - ofsY) * i, 5) + ofsY + owner->posY;
        node->unkC = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dz * step, 5) + owner->posZ + 0x2000;
        node = node->next;
        step--;
    } while (--i >= 0);

    other = other->child;
    dx = other->posX - owner->posX;
    dy = other->posY - owner->posY;
    dz = other->posZ - (owner->posZ + 0x2000);
    len = ((s32 (*)(s32))gMathRoutines)((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16;
    if (len < 0x24)
        len = 0x24;
    ofsX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * 36 * progress, len);
    ofsY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * 0x2400, len) * 0x8C / 0x100;
    body->child->posX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dx - ofsX) * 4, 5) + ofsX + owner->posX;
    body->child->posY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dy - ofsY) * 4, 5) + ofsY + owner->posY;
    body->child->posZ = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dz * 4, 5) + owner->posZ + 0x2000;
    i = 3;
    stepX = dx - ofsX;
    step = 3;
    do
    {
        node->unk4 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepX * step, 5) + ofsX + owner->posX;
        node->y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dy - ofsY) * i, 5) + ofsY + owner->posY;
        node->unkC = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dz * step, 5) + owner->posZ + 0x2000;
        node = node->next;
        step--;
    } while (--i >= 0);
}

/* Twin-part chain: once the sprite's flag 8 is set, spawns two parts that orbit a centre at
   (0x2F00, 0x6C00) on opposite sides of a 0x5000 radius, and a trail body whose 20 sprite nodes
   are laid along the two parts (nodes 0-9 follow partA, 10-19 partB), then waits for the end anim. */
void build_twin_part_chain(struct Actor *body)
{
    struct Actor *partA;
    struct Actor *partB;
    struct Actor *trail;
    s32 *angle;
    s32 *radius;
    struct SpriteEntry *sprite;
    struct NodeList *list;
    struct OrbitNode *node;
    s32 i;

    if (((struct SpriteEntry *)body->sprite)->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0x21, 0, 0);
        ((struct SpriteModeByte *)&((struct SpriteEntry *)body->sprite)->flags)->mode = 1;
        set_slot_value(0x118, -1); /* plays sound 0x118 */

        partA = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x4034, (struct PoolObj *)0);
        ((struct BodyFlag0Bits *)&partA->flags)->bit0 = 1;
        angle = &partA->targetX;
        *angle = 0x4000;
        radius = &partA->targetZ;
        *radius = 0x5000;
        partA->posX = 0x2F00 - (*radius * (gCosineTable[(*angle / 0x100) & 0xFF] / 0x40)) / 0x100;
        partA->posY = 0x6C00 - (*radius * (gSineTable[(*angle / 0x100) & 0xFF] / 0x40)) / 0x100;
        partA->posZ = 0;
        sprite = (struct SpriteEntry *)partA->sprite;
        sprite->unk6 = 4;
        sprite->unk4 = 4;
        partA->state = (void (*))(u32)start_script_step;

        /* partB sits half a turn (0x80 of 0x100) from partA */
        partB = (struct Actor *)obj_spawn_linked((struct PoolObj *)partA, 0x4034, (struct PoolObj *)0);
        ((struct BodyFlag0Bits *)&partB->flags)->bit0 = 1;
        partB->posX = 0x2F00 - (*radius * (gCosineTable[((*angle / 0x100) + 0x80) & 0xFF] / 0x40)) / 0x100;
        partB->posY = 0x6C00 - (*radius * (gSineTable[((*angle / 0x100) + 0x80) & 0xFF] / 0x40)) / 0x100;
        partB->posZ = 0;
        sprite = (struct SpriteEntry *)partB->sprite;
        sprite->unk6 = 4;
        sprite->unk4 = 4;
        partB->state = (void (*))(u32)place_members_on_orbit;

        /* the trail's node list: 20 nodes, each placed on the part it follows */
        trail = (struct Actor *)obj_spawn_linked((struct PoolObj *)partB, 0x4034, (struct PoolObj *)0);
        ((struct BodyFlag0Bits *)&trail->flags)->bit0 = 1;
        sprite = (struct SpriteEntry *)trail->sprite;
        sprite->unk6 = 4;
        sprite->unk4 = 4;
        node = (struct OrbitNode *)&trail->nodes;
        list = (struct NodeList *)sprite_node_take();
        trail->node = (struct SpriteNode *)list;
        list->sprite = (struct SpriteEntry *)trail->sprite;
        list->head = node;
        for (i = 1; i < 20; i++)
        {
            /* flag every node whose index is not a multiple of 10 (% through the IWRAM routine) */
            if (MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(i - 1, 10) != 0)
                ((struct OrbitFlagBits *)&node->unk1B)->bit7 = 1;
            if (i < 10)
                node->next = (struct OrbitNode *)sprite_node_alloc(partA->posX, partA->posY, partA->posZ);
            else
                node->next = (struct OrbitNode *)sprite_node_alloc(partB->posX, partB->posY, partB->posZ);
            node = node->next;
        }
        if (MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(19, 10) != 0)
            ((struct OrbitFlagBits *)&node->next->unk1B)->bit7 = 1;
        node->next = NULL;
        body->state = (void (*))(u32)end_anim_when_active;
    }
}

/* Starts an orbiting body's spiral-in: gEllipseStepScript holds 0-terminated scripts and body->height
   picks one. Reads its first step (its sign is the turn direction), sets the radius to close in to
   (sqrt(0x4C4) / 2 = 17), the angle where the step ends (the next half turn in the turn direction) and
   the angular speed (step * 8), then hands over to move_base_toward_target. */
void start_script_step(struct Actor *body)
{
    s32 scriptsToSkip;
    u32 pos;
    s32 step;
    s32 byte;
    s32 root;
    u8 angle;
    s32 signedAngle;
    register s16 stepEnd asm("r1");

    pos = 0;
    scriptsToSkip = body->param9C;
    if (scriptsToSkip > 0)
    {
        for (;;)
        {
            step = (s8)gEllipseStepScript[pos];
            pos++;
            scriptsToSkip--;
            if (step != 0)
            {
                do
                {
                    byte = (s8)gEllipseStepScript[pos];
                    pos++;
                } while (byte != 0);
            }
            if (scriptsToSkip <= 0)
            {
                break;
            }
        }
    }
    body->paramA8 = pos;
    body->dy = (s8)gEllipseStepScript[pos];
    body->paramA8 = pos + 1;
    /* gMathRoutines + 0 is the square root */
    root = ((s32 (*)(s32))gMathRoutines)(0x4C4);
    body->dh = root / 2;
    if ((s16)body->dy < 0)
    {
        angle = body->targetX / 0x100;
        stepEnd = 0x80;
        if (angle <= 0x80)
            stepEnd = -0x80;
        body->dx = stepEnd;
    }
    else
    {
        signedAngle = (s8)(body->targetX / 0x100);
        stepEnd = 0x80;
        if (signedAngle < 0)
            stepEnd = 0x180;
        body->dx = stepEnd;
    }
    body->targetY = (s16)body->dy << 3;
    body->state = (void (*))(u32)move_base_toward_target;
}

/*
 * Orbiting body, spiral-in phase: eases the angular speed toward the script step's (step * 16) and
 * the radius down toward speedZ; once the radius gets there, the body and its child become
 * collidable (link_to_partner_fx) and sound 0x10F starts. The sprite grows from 0 to full size
 * (min 4) as the radius closes in, and the body is placed on an ellipse around (0x2F, 0x6C),
 * stretched 2.5x horizontally. Each time the angle passes the step's end, the next script step is
 * read (once the radius has settled) and the end moves a full turn on; step 0 stops the sound and
 * switches to swing_then_draw.
 */
void move_base_toward_target(struct Actor *body)
{
    s32 scale;
    s32 angle;
    s32 trig;
    s32 product;
    s32 offsetX;
    s32 stretchedX;
    struct SpriteEntry *sprite;

    body->targetY = (body->targetY * 0xF8 + (s16)body->dy * 0x80) / 0x100;
    if (body->targetZ != (s16)body->dh << 8)
    {
        body->targetZ = (body->targetZ * 0xF8 + (s16)body->dh * 0x800) / 0x100;
        if (body->targetZ - ((s16)body->dh << 8) < 0x100)
        {
            body->targetZ = (s16)body->dh << 8;
        }
        if (body->targetZ == (s16)body->dh << 8)
        {
            obj_list_push_default((struct SpriteObj *)body);
            obj_list_push_default((struct SpriteObj *)body->child);
            body->child->handler58 = (void *)(u32)link_to_partner_fx;
            body->handler58 = (void *)(u32)link_to_partner_fx;
            set_slot_value(0x10F, -1);
        }
    }

    /* the sprite grows as the radius closes in */
    scale = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x5000 - body->targetZ, 0x50 - (s16)body->dh);
    sprite = (struct SpriteEntry *)body->sprite;
    scale = (scale < 4) ? 4 : scale;
    sprite->unk6 = scale;
    sprite->unk4 = scale;

    /* turn, and place the body on the ellipse */
    body->targetX += body->targetY;
    angle = body->targetX;
    trig = gCosineTable[(angle / 0x100) & 0xFF] / 0x40;
    product = body->targetZ * trig;
    if (product < 0)
    {
        product += 0xFF;
    }
    offsetX = product >> 8;
    stretchedX = ((offsetX << 2) + offsetX) << 7;
    if (stretchedX < 0)
    {
        stretchedX += 0xFF;
    }
    body->posX = 0x2F00 - (stretchedX >> 8);
    trig = gSineTable[(body->targetX / 0x100) & 0xFF] / 0x40;
    product = body->targetZ * trig;
    body->posY = 0x6C00 - (product / 0x100);

    /* wait until the angle passes the current step's end */
    if ((s16)body->dy < 0)
    {
        if ((s16)body->dx << 8 < body->targetX)
            return;
    }
    else
    {
        if (body->targetX < (s16)body->dx << 8)
            return;
    }
    if (body->targetZ == (s16)body->dh << 8)
    {
        body->dy = (s8)gEllipseStepScript[body->paramA8++];
    }
    if ((s16)body->dy > 0)
    {
        body->dx += 0x100;
    }
    else if ((s16)body->dy < 0)
    {
        body->dx -= 0x100;
    }
    else
    {
        sound_stop_song(0x10F);
        body->dx = 0;
        body->state = (void (*))(u32)swing_then_draw;
    }
}

/*
 * Orbiting body, spiral-out phase (after move_base_toward_target's script ends): the radius grows
 * by a step that speeds up every frame (timer, +0x33 per frame) while the body keeps turning at its
 * last angular speed. The sprite shrinks back down (min 4), and the body is placed on the same
 * ellipse around (0x2F, 0x6C). Once the radius reaches 0x50 pixels, the body, its child and the
 * child's child are released.
 */
void swing_then_draw(struct Actor *body)
{
    s32 radius;
    s32 scale;
    s32 angle;
    s32 trig;
    s32 product;
    s32 offsetX;
    s32 stretchedX;
    struct SpriteEntry *sprite;

    /* timer is the outward speed in this phase */
    body->dx += 0x33;
    radius = body->targetZ + (s16)body->dx;
    body->targetZ = radius;
    if (radius <= 0x4FFF)
    {
        /* the sprite shrinks as the radius grows */
        scale = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x5000 - radius, 0x50 - (s16)body->dh);
        sprite = (struct SpriteEntry *)body->sprite;
        scale = (scale < 4) ? 4 : scale;
        sprite->unk6 = scale;
        sprite->unk4 = scale;

        /* turn, and place the body on the ellipse */
        body->targetX += body->targetY;
        angle = body->targetX;
        trig = gCosineTable[(angle / 0x100) & 0xFF] / 0x40;
        product = body->targetZ * trig;
        if (product < 0)
        {
            product += 0xFF;
        }
        offsetX = product >> 8;
        stretchedX = ((offsetX << 2) + offsetX) << 7;
        if (stretchedX < 0)
        {
            stretchedX += 0xFF;
        }
        body->posX = 0x2F00 - (stretchedX >> 8);
        trig = gSineTable[(body->targetX / 0x100) & 0xFF] / 0x40;
        product = body->targetZ * trig;
        body->posY = 0x6C00 - (product / 0x100);
    }
    else
    {
        obj_release((struct PoolObj *)body->child->child);
        obj_release((struct PoolObj *)body->child);
        obj_release((struct PoolObj *)body);
    }
}

static inline void copy_sprite_unk4(struct Actor *body, struct Actor *head)
{
    struct SpriteEntry *bodySpr;
    struct SpriteEntry *childSpr;
    struct SpriteEntry *headSpr;

    bodySpr = (struct SpriteEntry *)body->sprite;
    childSpr = (struct SpriteEntry *)body->child->sprite;
    headSpr = (struct SpriteEntry *)head->sprite;
    childSpr->unk4 = headSpr->unk4;
    bodySpr->unk4 = headSpr->unk4;
}

static inline void copy_sprite_unk6(struct Actor *body, struct Actor *head)
{
    struct SpriteEntry *bodySpr;
    struct SpriteEntry *childSpr;
    struct SpriteEntry *headSpr;

    bodySpr = (struct SpriteEntry *)body->sprite;
    childSpr = (struct SpriteEntry *)body->child->sprite;
    headSpr = (struct SpriteEntry *)head->sprite;
    childSpr->unk6 = headSpr->unk6;
    bodySpr->unk6 = headSpr->unk6;
}

/*
 * Orbiting pair, follower's update: shifts the child's chain of trail nodes one step (each node
 * takes the next one's position; node 9 restarts at the leader's target, node 19 at this body's
 * target), toggles bit 7 of every 5th node, then puts the body half a turn round the leader's
 * ellipse (centre (0x2F, 0x6C), stretched 2.5x horizontally) at the leader's height, its sprites
 * scaled like the leader's.
 */
void place_members_on_orbit(struct Actor *body)
{
    u32 n;
    struct Actor *leader;
    struct OrbitNode *node;
    s32 *radius;
    s32 *angle;
    const s16 *cosTab;
    s32 a;
    s32 trig;
    s32 product;
    s32 offsetX;
    s32 stretchedX;

    leader = body->part->body.child;
    n = 0;
    node = (struct OrbitNode *)((u8 *)body->child + 0xC);
    while (node != NULL)
    {
        /* n % 5 */
        if (MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(n, 5) == 0)
        {
            ((struct OrbitFlagBits *)&node->unk1B)->bit7 = ((struct OrbitFlagBits *)&node->unk1B)->bit7 ^ 1;
        }
        if (n == 9)
        {
            node->unk4 = leader->baseX;
            node->y = leader->baseY;
        }
        else if (n == 19)
        {
            node->unk4 = body->baseX;
            node->y = body->baseY;
        }
        else
        {
            node->unk4 = node->next->unk4;
            node->y = node->next->y;
        }
        node = node->next;
        n++;
    }

    /* the leader's angle plus half a turn */
    radius = &leader->targetZ;
    cosTab = gCosineTable;
    angle = &leader->targetX;
    a = *angle;
    if (a < 0)
    {
        a += 0xFF;
    }
    trig = cosTab[((a >> 8) + 0x80) & 0xFF] / 0x40;
    product = *radius * trig;
    if (product < 0)
    {
        product += 0xFF;
    }
    offsetX = product >> 8;
    stretchedX = ((offsetX << 2) + offsetX) << 7;
    if (stretchedX < 0)
    {
        stretchedX += 0xFF;
    }
    body->posX = 0x2F00 - (stretchedX >> 8);
    trig = gSineTable[((*angle / 0x100) + 0x80) & 0xFF] / 0x40;
    product = *radius * trig;
    body->posY = 0x6C00 - (product / 0x100);
    body->posZ = leader->posZ;
    copy_sprite_unk4(body, leader);
    copy_sprite_unk6(body, leader);
}

/* Spawns link effect 0x2ADB at the body's position (8.8 fixed point, converted to whole pixels), then
 * links the body to its partner with partner_link_update and returns that result. */
u32 link_to_partner_fx(struct Actor *body, struct Actor *partner, u32 mode)
{
    effect_spawn_at(0x2ADB, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, (struct Actor *)partner);
    return partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, mode);
}

/* Ends the body's animation once its sprite's active flag (8) is set: resets the sprite to action 0 and
   clears the body's state. */
void end_anim_when_active(struct Actor *body)
{
    if (((struct SpriteEntry *)body->sprite)->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
        body->state = 0;
    }
}

/* Same as end_anim_when_active: once the sprite's active flag (8) is set, resets it to action 0 and clears the body's state. */
void end_anim_when_active_b(struct Actor *body)
{
    if (((struct SpriteEntry *)body->sprite)->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
        body->state = 0;
    }
}

/* Waits for a body and its child to stop moving. Once both have stopped, it puts each on its
   settled orbit angle (the child's is 0x2800, the body's 0xD800), starts a 0x3C-frame motion for
   the body and hands over to orbit_parts_step. */
void settle_members_then_orbit(struct Actor *body)
{
    u32 bodyMoved;
    u32 childMoved;
    s32 bodyBusy;
    s32 childBusy;

    body->rate = 0;
    bodyMoved = step_motion(body);
    childMoved = step_motion((struct Actor *)body->child);
    bodyBusy = -(u8)bodyMoved;
    childBusy = -(u8)childMoved;
    if ((childBusy | bodyBusy) >= 0)
    {
        body->targetX = 0xD800;
        body->child->targetX = 0x2800;
        set_motion_from_value(body, 0x3C);
        body->state = (void (*))(u32)orbit_parts_step;
    }
}

/* Sets the body's state to start_fx_then_twin_chain, which starts the effect and then the twin chain. */
s32 set_state_fx_twin_chain(struct Actor *body)
{
    body->state = (void (*))(u32)start_fx_then_twin_chain;
    return 1;
}

/* Step handler: switch the body to start_fx_then_part_chain, which starts the
 * effect and then runs the part chain. Returns 1 so the step runs once. */
s32 set_state_fx_part_chain(struct Actor *body)
{
    body->state = (void (*))(u32)start_fx_then_part_chain;
    return 1;
}

/* Body state: plays action 0x20 with the sprite's mode set to 1, spawns effect 0x2AC7 at the
   body's position (each coordinate divided by 0x100), plays slot 0xD5, and moves on to
   build_twin_part_chain. */
void start_fx_then_twin_chain(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 0x20, 0, 0);
    ((struct SpriteModeByte *)&((struct SpriteEntry *)body->sprite)->flags)->mode = 1;
    effect_spawn_at(0x2AC7, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, (struct Actor *)body);
    set_slot_value(0xD5, -1);
    body->state = (void (*))(u32)build_twin_part_chain;
}

/* Starts the body's sprite action 0x18, clears its sprite mode, spawns effect 0x2AAF at the body's
 * position, and hands the body over to build_part_chain. */
void start_fx_then_part_chain(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 0x18, 0, 0);
    ((struct SpriteModeByte *)&((struct SpriteEntry *)body->sprite)->flags)->mode = 0;
    effect_spawn_at(0x2AAF, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, (struct Actor *)body);
    body->state = (void (*)(struct Actor *))(u32)build_part_chain;
}
