#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite_entry.h"
#include "struct/actor_part.h"
#include "struct/cc_bits.h"
#include "struct/orbit_node.h"
#include "struct/body_flag_bits.h"
#include "struct/sprite_mirror_byte.h"
#include "struct/world.h"
#include "actor/ellipse_group.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_to_partner.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "hero/world_mode.h"
#include "struct/actor.h"

extern struct Sys gSys;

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

struct Hero
{
    u8 filler0[8];
    struct Actor body;
};

extern struct World *gWorld;
extern u8 *gParty;
extern u8 gEllipseStepScript[];

/* An orbiting body keeps its angle in targetX (8.8 fixed point, 256 = a full turn), its angular
   speed in targetY and its radius in targetZ. */

struct PoseTable
{
    u8 filler0[0x2A];
    u16 value2A;
};

/* from + delta * step / 5 */
static inline s32 lerp_fifths(s32 from, s32 delta, s32 step)
{
    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(delta * step, 5) + from;
}

void set_motion_from_value(struct Actor *body, u32 value);
u32 step_motion(struct Actor *body);
struct Actor;
u32 state_stack_advance_progress(struct Actor *obj);
void enter_finish_rebuild(struct Actor *body);
void set_motion_start(struct Actor *body, u32 speed);
struct Actor;
void place_targets(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed);
void set_motion_offsets(struct Actor *obj, u32 value);
void schedule_pose_task(struct Actor *body);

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
    owner = &((struct Hero *)body->part)->body;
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

/* Pairs hero A and hero B with the body's partner: they share its pose value, anim and speed, get count 0, then the body moves to hero_pose_and_fx and the partner's pose task is scheduled. */
u32 pair_heroes_with_partner(struct Actor *body)
{
    struct Hero *heroB;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct Actor *partner;
    u8 *poseEntry;
    u32 anim;

    poseEntry = gParty - (body->part->slot * 60 + 0x3C);
    body->part->damageScale = ((struct PoseTable *)poseEntry)->value2A;
    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    partner = body->owner;
    bodyB->owner = partner;
    bodyA->owner = partner;
    anim = (u32)body->anim;
    bodyB->anim = (const u8 *)anim;
    bodyA->anim = (const u8 *)anim;
    partner->savedState = 0;
    bodyB->savedState = 0;
    bodyA->savedState = 0;
    partner->motionSpeed = 0x100;
    bodyB->motionSpeed = 0x100;
    bodyA->motionSpeed = 0x100;
    body->state = (void (*))(u32)hero_pose_and_fx;
    bodyB->count = 0;
    bodyA->count = 0;
    schedule_pose_task(partner);
    return 1;
}

/*
 * Cutscene step: sets the body's playback speed from its data flags (0x400: 0x199
 * with sprite frame 25, 0x800: 0x66 with frame 6; 0x100 is normal), spawns effect 1
 * on hero A and walks hero A to 24 px right of its data target at speed 0x300, with
 * its walk action (0x2002 with no pose, else 0x204F) and facing the way it walks.
 * Hero A is only touched while its mode is 2 or 4. Goes on to hero_step_and_set_pose.
 */
void hero_pose_and_fx(struct Actor *body)
{
    struct Hero *hero;
    struct Actor *bodyA;
    s16 *move_x;

    hero = gWorld->slots[HERO_SLOT_A];
    bodyA = &hero->body;
    if (body->part->unk11E & 0x400)
    {
        body->motionSpeed = 0x199;
        ((struct SpriteEntry *)body->sprite)->frame = 0x19;
    }
    if (body->part->unk11E & 0x800)
    {
        body->motionSpeed = 0x66;
        ((struct SpriteEntry *)body->sprite)->frame = 6;
    }
    effect_spawn_at(1, bodyA->posX / 0x100, bodyA->posY / 0x100, bodyA->posZ / 0x100, (struct Actor *)bodyA);
    if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
    {
        place_targets((struct Actor *)bodyA, bodyA->part->targetX / 0x100 + 0x18, bodyA->part->targetY / 0x100,
                      bodyA->part->targetH / 0x100, -1);
        set_motion_start(bodyA, 0x300);
    }
    if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
    {
        if (bodyA->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
        }
        /* face left when the walk goes towards smaller X */
        ((struct SpriteMirrorByte *)&((struct SpriteEntry *)bodyA->sprite)->unk11)->mirror = (move_x = &HERO_WORK(bodyA)->span.a)[0] >= move_x[1];
        ((struct SpriteModeByte *)&((struct SpriteEntry *)bodyA->sprite)->flags)->mode = 0;
    }
    body->state = (void (*))(u32)hero_step_and_set_pose;
}

/* Steps hero A's motion. When the motion has finished it, a hero whose mode is 2 or 4 (mode bits 1-2
   equal 1 or 2) gets a half-speed rate (0x4000 / 2), its progress is reset and its active flag cleared.
   The state then moves on to hero_advance_and_pose. */
void hero_step_and_set_pose(struct Actor *body)
{
    struct Hero *hero;

    hero = gWorld->slots[HERO_SLOT_A];
    step_motion(&hero->body);
    if (hero->body.flags & 0x20)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 2);
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*))(u32)hero_advance_and_pose;
    }
}

/* Advances hero A's state progress. Once hero A has its move flag set, it poses
 * hero A for the hand-off (image 0x2000 if its data has no pose, else 0x204D),
 * switches it to sprite mode 1 when it is in a mode-2 or mode-4 state, and sends
 * the calling body on to hero_a_move_to_partner_target. */
void hero_advance_and_pose(struct Actor *body)
{
    struct Hero *hero;
    struct Actor *heroBody;

    hero = gWorld->slots[HERO_SLOT_A];
    heroBody = &hero->body;
    state_stack_advance_progress((struct Actor *)heroBody);
    if (hero->body.flags & 0x20)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            if (heroBody->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)heroBody, 4, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)heroBody, 4, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 1;
        }
        body->state = (void (*))(u32)hero_a_move_to_partner_target;
    }
}

/*
 * Once hero A's animation has finished: plays sound 0x2B and sends hero A on an
 * arc onto its target (higher the higher the target stands), in its jump pose,
 * then hands over to hero_a_move_to_partner_step.
 */
void hero_a_move_to_partner_target(struct Actor *body)
{
    struct Hero *hero;
    struct Actor *heroA;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;
    s32 height;

    hero = gWorld->slots[HERO_SLOT_A];
    heroA = &hero->body;
    target = body->owner;
    /* sprite flags bit 3: the animation has finished */
    if (((struct SpriteEntry *)heroA->sprite)->flags & 8)
    {
        set_slot_value(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            z = target->baseZ / 0x100 + target->ofsZ;
            place_targets((struct Actor *)heroA, x, y, z, -1);
            /* the target's own body uses its offset, a part its current frame */
            if ((u8 *)target == (u8 *)target->part + 8)
            {
                height = target->ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)target, 0);
                height = target->unk47;
            }
            height += target->baseZ / 0x100;
            /* the jump's peak: the target's height plus 0x5A4 / (height^2 / 0x40 + 0x26) */
            height += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x5A4, (height * height) / 0x40 + 0x26);
            heroA->arcHeight = height;
            set_motion_offsets((struct Actor *)heroA, 0x680);
        }
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            if (heroA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)heroA, 5, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)heroA, 5, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroA->sprite)->flags)->mode = 1;
        }
        heroA->dx &= 0xFFF;
        body->state = (void (*))(u32)hero_a_move_to_partner_step;
    }
}


void obj_slot_update(struct Actor *body);

/* Step length within x and progress at least x (x clamped to 0..0x7FFF). */
static inline u32 step_reached(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if ((s16)a->timer > x)
    {
        r = 0;
        goto fail;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
fail:
    r = 0;
done:
    return r;
}

/* Step length within x and progress at least x (x not clamped). */
static inline u32 step_reached_at(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if ((s16)a->timer > x)
    {
        r = 0;
        goto fail;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
fail:
    r = 0;
done:
    return r;
}

/* Progress at least lo and step length within hi (clamped, lo at most hi). */
static inline u32 step_in_window(struct Actor *a, s32 lo, s32 hi)
{
    u32 r;
    s32 t;

    if (lo < 0)
        lo = 0;
    if (hi < 0)
        hi = 0;
    if (lo > 0x4000)
        lo = 0x4000;
    if (hi > 0x7FFF)
        hi = 0x7FFF;
    if (hi < lo)
        lo = hi;
    if (a->progress >= lo)
    {
        t = (s16)a->timer;
        r = 1;
        if (t <= hi)
            goto done;
    }
    r = 0;
done:
    return r;
}

void hero_a_move_to_partner_step(struct Actor *body)
{
    struct Hero *hero;
    struct Actor *a;
    struct Actor *partner;
    s32 lo;
    s32 end;
    s32 hi;
    s32 rate;
    s32 result;

    hero = gWorld->slots[HERO_SLOT_A];
    a = &hero->body;
    partner = body->owner;
    lo = 0x4000;
    end = 0x4000;
    step_motion(a);
    rate = (s16)hero->body.motionStart;
    lo -= rate * 8;
    hi = rate * 4 + end;
    if (hero->body.progress < hi)
        ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
    if (hero->body.dx >> 12 != 0)
        goto after;
    if (step_in_window(&hero->body, lo, hi) && (gSys.keys[1].pressed & 1))
        a->dx = ((u16)a->dx & 0xFFF) | 0x2000;
    if (a->dx >> 12 != 0)
        goto after;
    if (step_reached(a, hi))
    {
        world_mode_set_bit4();
        a->dx = ((u16)a->dx & 0xFFF) | 0x1000;
        goto after;
    }
    if (a->progress > hi)
        goto after;
    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after;
    }
    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after;
    a->dx = ((u16)a->dx & 0xFFF) | 0x1000;
after:
    {
        s32 tmode = (u16)a->dx >> 12;

        if (tmode != 0 && step_in_window(a, end, hi) && tmode > 1)
        {
            void (*fn)(struct Actor *);

            a->dx &= 0xFFF;
            fn = hero_a_link_when_ready;
            body->state = (void (*))(u32)fn;
            fn(body);
            return;
        }
    }
    {
        s32 x = lo;
        s32 dx;
        s32 dy;

        if (x < 0)
            x = 0;
        if (x > 0x7FFF)
            x = 0x7FFF;
        if (step_reached_at(a, x))
            set_cur_flags_both(0x40000000);
        dx = a->dhStep;
        dy = a->ground;
        x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 14, dx);
        if (step_reached_at(a, x) && ((a->mode & 6) == 2 || (a->mode & 6) == 4))
        {
            if (a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)a, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)a, 6, 0x204D, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)a->sprite)->flags)->mode = 1;
        }
    }
    if (step_reached(a, 0x4000))
    {
        if ((a->mode & 6) == 2 || (a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)a, 7, 0x2000, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)a->sprite)->flags)->mode = 1;
        }
        if (partner->baseZ > 0x800)
        {
            partner->owner = a;
            if ((partner->mode & 6) == 2 || (partner->mode & 6) == 4)
                partner->state = (void (*))(u32)enter_body_speed_z_step;
        }
    }
    if ((a->flags & 0x20) == 0)
        return;
    set_slot_value(0x2A, -1);
    ((struct CcBits *)&a->cc)->lo7 = 0;
    a->scale = 0x100;
    result = resolve_contact_action((struct PartnerObj *)a, (struct PartnerObj *)partner, 0, 0, 0x040A1000);
    a->count++;
    if (result == 1)
        obj_slot_update(a);
    else
        body->state = (void (*))(u32)hero_a_arm_full_step;
}

/* Once hero A's sprite is visible and hero A is in mode 2 or 4 (the mode bits 1-2),
   sets hero A's rate to full (0x4000), clears its progress and its active flag, then
   moves body on to hero_a_advance_and_place. */
void hero_a_arm_full_step(struct Actor *body)
{
    struct Hero *hero;

    hero = gWorld->slots[HERO_SLOT_A];
    if (((struct SpriteEntry *)hero->body.sprite)->flags & 8)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = 0x4000;
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*))(u32)hero_a_advance_and_place;
    }
}

/* State handler: advances hero A's progress; once it is done (flag 0x20), hero A (if on the field)
 * jumps to 0x2E px left of its own target X/Y plus its offsets, at height 0, in an arc 0x10 above
 * its target height (speed 0x633), and hero_a_step_end_fx takes over. */
void hero_a_advance_and_place(struct Actor *body)
{
    struct Hero *hero;
    struct Actor *heroA;
    s32 x;
    s32 y;

    hero = gWorld->slots[HERO_SLOT_A];
    heroA = &hero->body;
    state_stack_advance_progress((struct Actor *)heroA);
    if (hero->body.flags & 0x20)
    {
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            x = heroA->baseX / 0x100 + hero->body.ofsX - 0x2E;
            y = heroA->baseY / 0x100 + hero->body.ofsY;
            place_targets((struct Actor *)heroA, x, y, 0, -1);
            heroA->arcHeight = heroA->baseZ / 0x100 + 0x10;
            set_motion_offsets((struct Actor *)heroA, 0x633);
        }
        heroA->dx &= 0xFFF;
        body->state = (void (*))(u32)hero_a_step_end_fx;
    }
}

/*
 * State handler: moves hero A along its jump arc. In the frame the arc passes its
 * apex, hero A switches to its falling pose (action 6); once it has landed it plays
 * sound 0x2E, takes its landing pose, spawns effect 0x33 where it stands and hands
 * over to hero_pair_place_finish_t3cc.
 */
void hero_a_step_end_fx(struct Actor *body)
{
    struct Hero *hero;
    struct Actor *heroA;
    s32 passedApex;
    register s32 apex asm("r2");
    s32 progress;
    s32 span;
    s32 rise;

    hero = gWorld->slots[HERO_SLOT_A];
    heroA = &hero->body;
    step_motion(heroA);
    span = hero->body.dhStep;
    rise = hero->body.ground;
    /* the arc is highest where arcSpan * progress / 0x4000 == arcRise */
    apex = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(rise << 14, span);
    if ((s16)hero->body.timer <= apex)
    {
        progress = hero->body.progress;
        passedApex = 1;
        if (progress >= apex)
            goto done;
    }
    passedApex = 0;
done:
    if (passedApex)
    {
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            if (heroA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)heroA, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)heroA, 6, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroA->sprite)->flags)->mode = 1;
        }
    }
    /* flags bit 5: step_motion has reached the end of the motion */
    if (heroA->flags & 0x20)
    {
        set_slot_value(0x2E, -1); /* plays sound 0x2E */
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 0, 0x2004, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroA->sprite)->flags)->mode = 1;
        }
        effect_spawn_at(0x33, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, (struct Actor *)heroA);
        body->state = (void (*)(struct Actor *))(u32)hero_pair_place_finish_t3cc;
    }
}

/*
 * State handler: once hero A's sprite animation has finished, send both heroes (A first,
 * then B) walking back to the home positions stored in their BodyData at speed 0x3CC.
 * Each hero on the field gets the walk action (0x204F if it has a pose, else 0x2002),
 * faces the way it walks, and then hands over to the finish-rebuild state.
 */
void hero_pair_place_finish_t3cc(struct Actor *body)
{
    struct Actor *hero_a;
    struct Actor *hero_b;
    s16 *move_x;

    hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    if (((struct SpriteEntry *)hero_a->sprite)->flags & 8)
    {
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            place_targets((struct Actor *)hero_a, hero_a->part->targetX / 0x100, hero_a->part->targetY / 0x100,
                          hero_a->part->targetH / 0x100, -1);
            set_motion_start(hero_a, 0x3CC);
        }
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            if (hero_a->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)hero_a, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)hero_a, 0, 0x204F, 0);
            }
            /* face left when the walk goes towards smaller X */
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)hero_a->sprite)->unk11)->mirror = (move_x = &HERO_WORK(hero_a)->span.a)[0] >= move_x[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)hero_a->sprite)->flags)->mode = 0;
        }
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            hero_a->state = 0;
            enter_finish_rebuild(hero_a);
        }
        if ((hero_b->mode & 6) == 2 || (hero_b->mode & 6) == 4)
        {
            place_targets((struct Actor *)hero_b, hero_b->part->targetX / 0x100, hero_b->part->targetY / 0x100,
                          hero_b->part->targetH / 0x100, -1);
            set_motion_start(hero_b, 0x3CC);
        }
        if ((hero_b->mode & 6) == 2 || (hero_b->mode & 6) == 4)
        {
            if (hero_b->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)hero_b, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)hero_b, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)hero_b->sprite)->unk11)->mirror = (move_x = &HERO_WORK(hero_b)->span.a)[0] >= move_x[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)hero_b->sprite)->flags)->mode = 0;
        }
        if ((hero_b->mode & 6) == 2 || (hero_b->mode & 6) == 4)
        {
            hero_b->state = 0;
            enter_finish_rebuild(hero_b);
        }
    }
}
