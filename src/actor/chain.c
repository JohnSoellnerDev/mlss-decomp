/* Chained actors: chain link growth and aim, the chain's end state, and the child spawns and
 * placement effects. */

#include "global.h"
#include "struct/actor.h"
#include "struct/obj_flags77.h"
#include "struct/action_bits.h"
#include "struct/half_bit0.h"
#include "struct/chain_node.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/spline_path.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "actor/chain.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "actor/actor_inline.h"
#include "system/link_window.h"
#include "system/mt19937.h"

extern struct World *gWorld;

extern struct Sys gSys;

struct HalfBits1_2
{
    u16 lo : 1;
    u16 bits1_2 : 2;
    u16 hi : 13;
};

/* gSys offsets: two 1 KiB OAM buffers, and the byte whose bit 3 picks the one being filled */
#define SYS_OAM_BUFFER 0x80
#define SYS_OAM_BANK 0x888

/* The child takes over bits 5 and 6 of the flag byte at +0x7F of its part. */
static inline void copy_part_flags(struct Actor *child, struct ActorPart *part)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)&part->body)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)&part->body)->bit5;
}

/* When the actor's pose has flag 8, starts its chain: plays action 0xC, spawns the chain-link child
   (kind 0x40D9) with the actor's owner and params, gives it 11 link nodes, follows the owner part's
   target, and waits for the chain to finish. */
void obj_begin_chain(struct Actor *obj)
{
    struct Actor *child;
    struct ChainNode *node;
    struct ChainNode **nextLink;
    struct ActorPart *ownerPart;
    s32 i;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40D9, obj->posX / 0x100 - 8, obj->posY / 0x100,
                          obj->posZ / 0x100 + 0x18, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        child->dx = 0;
        ((struct HalfBit0 *)&child->flags)->bit0 = 1;
        child->targetX = child->baseX;
        child->targetY = child->baseY;
        child->targetZ = child->baseZ;
        child->drawGroup = 0;
        ((struct HalfBits1_2 *)&child->mode)->bits1_2 = 3;
        child->owner = obj->owner;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        nextLink = (struct ChainNode **)&child->nodes;
        child->node = (struct SpriteNode *)sprite_node_take();
        ((struct ActorDesc *)child->node)->pose = child->sprite;
        ((struct ActorDesc *)child->node)->node = nextLink;
        ((struct Lo5Bits *)&((struct ActorDesc *)child->node)->order)->lo5 = gWorld->affine.bits.affineNext--;
        for (i = 0; i < 11; i++)
        {
            node = (struct ChainNode *)sprite_node_alloc(child->posX, child->posY, child->posZ);
            *nextLink = node;
            nextLink = &node->next;
        }
        *nextLink = 0;
        child->state = chain_link_step;
        ownerPart = obj->owner->part;
        obj->targetX = ownerPart->targetX;
        obj->targetY = ownerPart->targetY;
        obj->targetZ = ownerPart->targetH;
        set_slot_value(0x10B, -1);
        obj->state = obj_chain_wait;
    }
}

/* The OAM affine matrix of the chain's object, in the OAM buffer being filled: bit 3 of the bank
   byte picks the buffer, and the low 5 bits of desc->order pick one of 32 matrices. */
static inline struct OamAffineParams *chain_oam_matrix(struct Actor *obj)
{
    u8 *sys = (u8 *)&gSys;
    u32 bankOffset = (((u32)*(sys + SYS_OAM_BANK) << 28) >> 31) << 10;
    u32 matrixOffset = ((u32)((struct ActorDesc *)obj->node)->order << 27) >> 22;
    u8 *oamBuffer = sys + SYS_OAM_BUFFER;

    return (struct OamAffineParams *)(bankOffset + (matrixOffset + (u32)oamBuffer));
}

/* Aims the object's chain: from its target towards its child (or its part's target when it has no
 * child), sets the direction of the chain's OAM affine matrix and the part's dx/dy, and spaces the
 * chain's nodes evenly along the way. Without a child the spacing is set by obj->dx (how far the chain
 * has grown). Returns the chain's length metric, which chain_link_step compares with its growth. */
s32 chain_metric(struct Actor *obj)
{
    struct Actor *partObj;
    struct ChainNode *node;
    s32 fromX;
    s32 fromY;
    s32 fromH;
    s32 toX;
    s32 toY;
    s32 toH;
    s32 dx;
    s32 dy;
    s32 len;
    s32 cosScaled;
    s32 sinScaled;
    u8 *matrix;
    s32 metric;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 weight;

    partObj = &obj->part->body;
    fromX = obj->targetX / 0x100;
    fromY = obj->targetY / 0x100;
    fromH = obj->targetZ / 0x100;
    if (obj->child != NULL)
    {
        toX = obj->child->baseX / 0x100;
        toY = obj->child->baseY / 0x100;
        toH = obj->child->baseZ / 0x100;
    }
    else
    {
        toX = obj->part->body.targetX / 0x100;
        toY = obj->part->body.targetY / 0x100;
        toH = obj->part->body.targetZ / 0x100;
    }
    offset_three_words_camera(&fromX, &fromY, &fromH, 0);
    offset_three_words_camera(&toX, &toY, &toH, 0);
    dx = fromX - toX;
    dy = fromY - toY;
    len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx << 8, len);
    sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 8, len);
    partObj->dx = cosScaled;
    partObj->dy = sinScaled;
    matrix = (u8 *)chain_oam_matrix(obj);
    ((struct OamAffineParams *)matrix)->pa = cosScaled;
    ((struct OamAffineParams *)matrix)->pb = sinScaled;
    ((struct OamAffineParams *)matrix)->pc = -sinScaled;
    ((struct OamAffineParams *)matrix)->pd = cosScaled;

    startX = obj->targetX;
    startY = obj->targetY;
    startH = obj->targetZ;
    if (obj->child != NULL)
    {
        s32 endX = obj->child->baseX;
        s32 endY = obj->child->baseY;
        s32 endH = obj->child->baseZ;
        s32 ofsX = endX - startX;
        s32 ofsY = endY - startY;
        s32 ofsH = endH - startH;

        for (node = (struct ChainNode *)&obj->nodes, weight = 1; node != NULL; node = node->next, weight += 2)
        {
            node->x = startX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsX * weight, 0x1A);
            node->y = startY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsY * weight, 0x1A);
            node->h = startH + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsH * weight, 0x1A);
        }
    }
    else
    {
        s32 endX = partObj->targetX;
        s32 endY = partObj->targetY;
        s32 endH = partObj->targetZ;
        s32 stepX = (endX - startX) / 8;
        s32 stepY = (endY - startY) / 8;
        s32 stepH = (endH - startH) / 8;
        s32 chainLen;
        s32 grow;

        chainLen = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(stepX * stepX + stepY * stepY + stepH * stepH);
        metric = chainLen << 3;
        grow = obj->dx;
        stepX *= grow;
        stepY *= grow;
        stepH *= grow;
        chainLen *= 13;
        for (node = (struct ChainNode *)&obj->nodes, weight = 1; node != NULL; node = node->next, weight += 2)
        {
            node->x = startX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepX * weight, chainLen);
            node->y = startY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepY * weight, chainLen);
            node->h = startH + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepH * weight, chainLen);
        }
    }
    return metric;
}

/* Chain state: the chain grows by 0x280 a frame; once twice its length reaches chain_metric, it
 * spawns object 0x40D9 at the part's target (action 1, culled by obj_chain_cull after 6 frames,
 * taking the part's owner and flags), keeps it as its child and goes on to chain_link_end
 * with a 0x10-frame timer. */
void chain_link_step(struct Actor *obj)
{
    struct ActorPart *part;
    struct Actor *partObj;
    struct Actor *child;
    s32 metric;

    obj->dx += 0x280;
    metric = chain_metric(obj);
    if (((s16)obj->dx << 1) < metric)
        return;
    part = obj->part;
    partObj = &part->body;
    child = (struct Actor *)obj_spawn((struct PoolObj *)part, 0x40D9, part->body.targetX / 0x100, part->body.targetY / 0x100,
                      part->body.targetZ / 0x100, 0, 1);
    sprite_set_action((struct SpriteObj *)child, 1, 0, 0);
    child->drawGroup = 0xFF;
    ((struct Flags79Bit0 *)&child->flags)->bit0 = 1;
    ((struct ActionBits *)&child->mode)->mode = 3;
    child->owner = partObj->owner;
    child->anim = (const u8 *)(u32)partObj->anim;
    obj_list_push_arg((struct SpriteObj *)child, 0);
    copy_part_flags(child, part);
    child->sprite->flags.bits.mode = 0;
    child->state = obj_chain_cull;
    child->timer = 6;
    obj->child = child;
    obj->timer = 0x10;
    obj->state = chain_link_end;
}

/* Last chain state: counts the timer down, setting the chain's OAM affine matrix (number
 * desc->order, in the OAM buffer being filled) to the part's direction (dx, dy) rotated and
 * scaled by 18 / timer, so the link shrinks away; at 1 it clears the part's timer and releases
 * the object. */
void chain_link_end(struct Actor *obj)
{
    u8 *matrix;
    s32 cosScaled;
    s32 sinScaled;

    chain_metric(obj);
    obj->timer--;
    if ((s16)obj->timer <= 0x12)
    {
        cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->body.dx * 18, (s16)obj->timer);
        sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->body.dy * 18, (s16)obj->timer);
                  matrix = (u8 *)chain_oam_matrix(obj);
          ((struct OamAffineParams *)matrix)->pa = cosScaled;
        ((struct OamAffineParams *)matrix)->pb = sinScaled;
        ((struct OamAffineParams *)matrix)->pc = -sinScaled;
        ((struct OamAffineParams *)matrix)->pd = cosScaled;
        if ((s16)obj->timer == 1)
        {
            obj->part->body.timer = 0;
            obj_release((struct PoolObj *)obj);
        }
    }
}

/* ActorPose.flags bit: the current animation has finished. */
#define POSE_FLAG_ANIM_DONE 0x08

static inline void set_rebuild_flag(struct Actor *obj)
{
    u8 *flags = &obj->flags;

    *flags = *flags | 0x20;
}


/* Per-frame update of a chained effect object: while its owner is not hidden (unk76 bit 7) and has
   no height, it is linked to the owner (partner_link_update). Its timer counts down, and when it
   reaches zero the object's part timer is cleared if the part has no child, and the object is released. */
void obj_chain_cull(struct Actor *obj)
{
    s32 t;

    if ((((obj->owner)->mode & 0x80) == 0) && (obj->owner)->posZ == 0)
    {
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    }
    t = obj->timer;
    obj->timer = t - 1;
    if ((t << 16) <= 0)
    {
        if (obj->part->body.child == 0)
        {
            obj->part->body.timer = 0;
        }
        obj_release((struct PoolObj *)obj);
    }
}

/* Waits until the object's child has finished, then stops song 0x10B and sets sprite action 0xD. One
 * placement is used up (paramA0 counts the placements left): with more to go it waits 12 frames
 * and places again, otherwise it goes idle. */
void obj_chain_wait(struct Actor *obj)
{
    if (obj->child == 0)
    {
        sound_stop_song(0x10B);
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->paramA0--;
        if (obj->paramA0 > 0)
        {
            obj->timer = 0xC;
            obj->state = (void (*)(struct Actor *))obj_timer_place_a;
        }
        else
        {
            obj->state = (void (*)(struct Actor *))obj_action_e_idle;
        }
    }
}

/* Records in param9C whether the owner's part has a slot (slot != -1), marks the object as one step
   from placing (paramA0 = 1) and moves it to obj_place_and_notify. */
u32 obj_check_target_slot(struct Actor *obj)
{
    if ((obj->owner)->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->paramA0 = 1;
    obj->state = (void (*)(struct Actor *))obj_place_and_notify;
    return 1;
}

/* Random wait step: param9C is 0 when the owner's part has no slot (slot -1), 1 otherwise. paramA0 gets a
   random 2 or 3, and the object waits for the ready action 2 state. */
u32 unknown_code_0806355c(struct Actor *obj)
{
    if ((obj->owner)->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->paramA0 = (mt19937_next() & 1) + 2;
    obj->state = (void (*)(struct Actor *))chain_obj_wait_ready_action2;
    return 1;
}

/* Plays sprite action 0xE on obj and moves it to wait_for_index. */
void obj_action_e_idle(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
}

/* Counts the object's place timer down one frame at a time. When it runs out, plays
 * sprite action 0xA, spawns effect 0x105D at the object's base (in 0x100 units), and
 * moves on to obj_pose_action_b. */
void obj_timer_place_a(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        effect_spawn_at(0x105D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_pose_action_b;
    }
}

/* When the pose's flag bit 3 is set, switches the sprite to action 0xB and starts obj_begin_chain. */
void obj_pose_action_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_begin_chain;
    }
}

/* Once the pose has flag 8 set: plays sprite action 0xA, spawns effect 0x105D at the object's base
 * position (0x100 units), starts sound 0x10A at its last volume, and moves on to obj_pose_action_b. */
void obj_place_and_notify(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        effect_spawn_at(0x105D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        set_slot_value(0x10A, -1);
        obj->state = (void (*)(struct Actor *))obj_pose_action_b;
    }
}

/* Chain step: waits until the object is no longer busy, then plays animation action 2 and moves to obj_motion_fast_start. */
void chain_obj_wait_ready_action2(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_motion_fast_start;
    }
}

/* Once the actor's pose has finished its animation, sends it on a fast motion to the fixed
   target (0x7000, 0x6800) and sets the state that waits for it to arrive. */
void obj_motion_fast_start(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        obj->targetX = 0x7000;
        obj->targetY = 0x6800;
        obj->targetZ = obj->baseZ;
        set_rebuild_flag(obj);
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = (void (*)(struct Actor *))chain_obj_index_wait_action4;
    }
}

/* Waiting for the chain: once the object's index reaches 0, it plays action 4 (or 7 when param9C
 * is set) and hands over to the timer state. */
void chain_obj_index_wait_action4(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        }
        obj->state = (void (*)(struct Actor *))obj_timer_action5;
    }
}

/* When the pose's flag 8 is set, plays action 5 (action 8 if param9C is set), waits 30
   frames, then hands over to obj_timer_action6. */
void obj_timer_action5(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        }
        obj->timer = 0x1E;
        obj->state = (void (*)(struct Actor *))obj_timer_action6;
    }
}

/* Counts the object's timer down one frame at a time. When it runs out, plays sprite action 6
 * (action 9 if param9C is set) and moves on to obj_place_and_notify. */
void obj_timer_action6(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        }
        obj->state = (void (*)(struct Actor *))obj_place_and_notify;
    }
}

/* Once the current animation ends: action 7, effect 0x12AB at the base point, and spawns child
   object 0x40F4 12 px left of, 2 px below and 16 px above it, facing the same way. The child
   inherits the owner, tag, flags and paramA8, gets its contact handlers and starts in
   obj_alloc_anim; sound 0x11C plays and obj idles in obj_idle_action8. */
void obj_spawn_child_11c(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        effect_spawn_at(0x12AB, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40F4, obj->baseX / 0x100 - 12, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 16, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
        obj->child = child;
        obj_child_flags(obj, child, 0x20);
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(u32)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler58 = (void (*)(struct Actor *))obj_unlink_end;
        child->handler5C = (void (*)(struct Actor *))obj_query_part3;
        child->drawGroup = obj->drawGroup;
        child->timer = 0;
        child->paramA8 = obj->paramA8;
        child->state = (void (*)(struct Actor *))obj_alloc_anim;
        set_slot_value(0x11C, -1);
        obj->state = (void (*)(struct Actor *))obj_idle_action8;
    }
}

extern struct SplinePath *gUnk_03000E18;
extern s16 gUnk_03000E48[][2];
extern const s16 gAnimOffsetTableA[][4][2];
extern const s16 gAnimTableSpeed[];
extern const u8 gHeapTagAnimBuf[];
/* Starts the object's animation: a new anim record (gUnk_03000E18) is set up with five points, the base
 * position (in 1/256 units) and four points offset from the owner's part target, picked by paramA8. The
 * object then polls that record in obj_poll_anim. */
void obj_alloc_anim(struct Actor *obj)
{
    s32 i;

    gUnk_03000E18 = clear_anim_record(heap_alloc2(0x10, 0, gHeapTagAnimBuf, 0));
    gUnk_03000E48[0][0] = obj->baseX / 0x100;
    gUnk_03000E48[0][1] = obj->baseY / 0x100;
    for (i = 1; i <= 4; i++)
    {
        gUnk_03000E48[i][0] = (obj->owner)->part->targetX / 0x100 + gAnimOffsetTableA[obj->paramA8][i - 1][0];
        gUnk_03000E48[i][1] = (obj->owner)->part->targetY / 0x100 + gAnimOffsetTableA[obj->paramA8][i - 1][1];
    }
    init_anim_record(gUnk_03000E18, gUnk_03000E48, 5, gAnimTableSpeed[obj->paramA8]);
    obj->state = (void (*)(struct Actor *))obj_poll_anim;
}

/* Sets flag 0x20 of flags79: start_motion's target is an absolute position, not an offset from the actor. */
static inline void set_motion_absolute(struct Actor *obj)
{
    u8 *flags = &obj->flags;

    *flags = *flags | 0x20;
}

extern s32 gUnk_03000E40;
extern s32 gUnk_03000E44;

void obj_poll_anim(struct Actor *obj)
{
    s32 screen[3];
    s32 x;
    s32 y;

    /* Each frame takes the next point of the object's path (gUnk_03000E18, the anim
       record) into the object's position and places it on screen; when the path is
       done, frees the record and releases the object. */
    if (poll_spline_path(gUnk_03000E18, &gUnk_03000E40, &gUnk_03000E44) == 1)
    {
        x = gUnk_03000E40;
        obj->posX = x;
        y = gUnk_03000E44;
        obj->posY = y;
        screen[0] = x / 0x100;
        screen[1] = y / 0x100;
        screen[2] = obj->posZ / 0x100;
        offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    }
    else
    {
        heap_free_b(gUnk_03000E18);
        obj_release((struct PoolObj *)obj);
    }
}

/* Contact handler (handler5C) of a child object: while query_contact finds a contact, returns it. Otherwise the
 * object switches to obj_free_place_remove, stops song 0x11C and returns 0. */
u32 obj_query_part3(struct Actor *obj)
{
    u32 contact = query_contact(obj);

    if (contact != 0)
    {
        return contact;
    }
    obj->state = (void (*)(struct Actor *))obj_free_place_remove;
    sound_stop_song(0x11C);
    return 0;
}

/* End step of a child that was linked to its owner: unlinks it (partner_link_update mode 0xFF), switches it
 * to obj_free_clear_remove and stops the sound it played (song 0x11C). */
u32 obj_unlink_end(struct Actor *obj)
{
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    obj->state = (void (*)(struct Actor *))obj_free_clear_remove;
    sound_stop_song(0x11C);
    return 0;
}

/* Idle step for an object whose pose has flag 0x8 set: sets slot 0xD8 to -1, starts sprite action 8 and
 * moves the object to wait_for_index. Does nothing while the flag is clear. */
void obj_idle_action8(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        set_slot_value(0xD8, -1);
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Starts the object's random action: param9C is 0 when its owner part has no slot (slot -1), 1 otherwise, and
 * paramA8 is a random 0-2. Then it waits for its place (obj_wait_ready_place). Returns 1 (done). */
u32 obj_random_action(struct Actor *obj)
{
    if ((obj->owner)->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->paramA8 = mt19937_next() % 3;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_place;
    return 1;
}

/* Ends the object's path animation once it has reached its place: spawns effect 0x12CD at its base
 * position (in whole units, /0x100), frees the path's anim record (gUnk_03000E18) and releases the object. */
void obj_free_place_remove(struct Actor *obj)
{
    effect_spawn_at(0x12CD, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    heap_free_b(gUnk_03000E18);
    obj_release((struct PoolObj *)obj);
}

/* Ends the object's path animation: spawns effect 0x12CD at its base position (in whole units, /0x100),
 * frees the path's anim record (gUnk_03000E18), and releases the object. */
void obj_free_clear_remove(struct Actor *obj)
{
    effect_spawn_at(0x12CD, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj->state = 0;
    heap_free_b(gUnk_03000E18);
    obj_release((struct PoolObj *)obj);
}

/* Waits until the object is no longer busy, then plays its place-ready action and effect (0x12A3 at its
 * base position, in 1/256 px units) and moves it on to obj_motion_slow_start. */
void obj_wait_ready_place(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        effect_spawn_at(0x12A3, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_motion_slow_start;
    }
}

/* Once the pose has its flag 8 set, plays action 3 and starts a slow move (speed 0x200) to the fixed
 * point (0xC0, 0xD0) at the object's base height; then waits in obj_index_wait_action5. */
void obj_motion_slow_start(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->targetX = 0xC0 << 7;
        obj->targetY = 0xD0 << 7;
        obj->targetZ = obj->baseZ;
        set_motion_absolute(obj);
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_wait_action5;
    }
}

/* Waiting state of the first object in a chain: once its index is 0, it plays action 4 or 5 (by
 * param9C) and moves on to obj_timer_action6_spawn after one frame. */
void obj_index_wait_action5(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        obj->timer = 1;
        obj->state = (void (*)(struct Actor *))obj_timer_action6_spawn;
    }
}

/* Counts the object's timer down each frame; when it runs out, plays action 6
   and sound 0xAE, then hands the object over to obj_spawn_child_11c. */
void obj_timer_action6_spawn(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
            set_slot_value(0xAE, -1);
            obj->state = (void (*)(struct Actor *))obj_spawn_child_11c;
        }
    }
}

/*
 * If the object's pose has flag 0x08 set, the object follows its owner's part: it moves to the
 * part's target plus (0x2000, 0x100), keeps its height, starts a motion at speed 0x100 and
 * action 4, sets slot 0x58 (on either side of the if/else), and moves to state obj_index_action5.
 */
void obj_motion_from_owner(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        struct Actor *owner = obj->owner;

        obj->targetX = owner->part->targetX + 0x2000;
        obj->targetY = owner->part->targetY + 0x100;
        obj->targetZ = obj->baseZ;
        set_motion_absolute(obj);
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        if (obj->param9C == 0)
        {
            set_slot_value(0x58, -1);
        }
        else
        {
            set_slot_value(0x58, -1);
        }
        obj->state = (void (*)(struct Actor *))obj_index_action5;
    }
}

/* Waits for the pose's event flag (bit 3). With param9C == 0 the object hops 64 px to the left: it
   spawns a stand-in child (type 0x40F8) that flies there on a parabola 48 px high, spinning a quarter
   turn, hides itself off the map and waits for the child to land (obj_sync_target_place); sound 0x57.
   Otherwise it shows effect 0x129B, plays action 8 and goes on with obj_action_a_timer; sound 0x38. */
void chain_obj_spawn_child_launch(struct Actor *obj)
{
    struct Actor *child;
    s32 deltaX;
    s32 deltaY;
    s32 distance;
    s32 frames;
    s32 curve;

    if (obj->sprite->flags.byte & 8)
    {
        if (obj->param9C == 0)
        {
            effect_spawn_at(0x1296, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
            child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40F8, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100,
                              ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
            obj->child = child;
            obj_child_flags(obj, child, 0x20);
            child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            child->anim = (const u8 *)(u32)(s32)obj->anim;
            child->owner = obj->owner;
            obj_list_push_default((struct SpriteObj *)child);
            child->handler60 = (void (*)(struct Actor *))obj_lookup_action1;
            child->drawGroup = obj->drawGroup;
            child->posZ = obj->posZ + 0x800;
            child->baseZ = child->posZ;
            /* fly 64 px to the left, starting from its whole-pixel position */
            child->targetX = child->baseX - 0x4000;
            child->targetY = child->baseY;
            child->targetZ = child->baseZ;
            child->dx = child->baseX / 0x100;
            child->dy = child->baseY / 0x100;
            child->dh = child->baseZ / 0x100;
            deltaX = child->targetX - ((s16)child->dx << 8);
            deltaY = child->targetY - ((s16)child->dy << 8);
            /* gMathRoutines starts with the integer square root */
            distance = ((s32 (*)(s32))gMathRoutines)(deltaX * deltaX + deltaY * deltaY);
            frames = distance / 0x133;
            /* height = 0x3000 - curve * (t - frames / 2)^2 (obj_arc_motion_step) */
            curve = 0x3000 / ((frames / 2) * (frames / 2));
            if (curve == 1)
                curve = 2;
            child->param9C = -curve;
            child->paramA0 = frames;
            child->paramA4 = deltaX;
            child->paramA8 = deltaY;
            child->timer = 0;
            child->state = (void (*)(struct Actor *))obj_arc_motion_step;
            /* spin speed: a quarter turn over the flight */
            child->targetZ = 0x4000 / frames;
            /* hide off the map until the child has landed */
            obj->targetX = obj->posX - 0x4000;
            obj->targetY = obj->posY;
            obj->posX = 0x10000;
            obj->baseX = 0x10000;
            obj->posY = 0x10000;
            obj->baseY = 0x10000;
            obj->state = (void (*)(struct Actor *))obj_sync_target_place;
            set_slot_value(0x57, -1);
        }
        else
        {
            effect_spawn_at(0x129B, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_action_a_timer;
            set_slot_value(0x38, -1);
        }
    }
}

/* One frame of the parabolic flight set up by chain_obj_spawn_child_launch: spins the pose by
   targetH, moves linearly from the start pixel (dx, dy) by (paramA4, paramA8) over paramA0 frames,
   and sets the height to dh + 0x3000 + param9C * (t - frames / 2)^2 (param9C < 0, so it peaks
   mid-flight). On landing it plays sound 0x45 and removes and frees itself. */
void obj_arc_motion_step(struct Actor *obj)
{
    s32 fromMid;
    s32 drop;
    s32 peakH;

    obj->sprite->rotation += obj->targetZ;
    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
    fromMid = (s16)obj->timer - obj->paramA0 / 2;
    drop = (fromMid * fromMid) * obj->param9C;
    peakH = ((s16)obj->dh << 8) + 0x3000;
    obj->posZ = drop + peakH;
    obj->timer++;
    if ((s16)obj->timer > obj->paramA0)
    {
        set_slot_value(0x45, -1);
        obj_list_remove((struct SpriteObj *)obj);
        obj_release((struct PoolObj *)obj);
    }
}

/* Looks up the contact slot between obj and partner. If none is found, the
 * partner is told to resolve the contact (action 0x13 when its slot is set,
 * 0x12 otherwise), obj switches to action 1, and obj waits 0x1E frames in
 * obj_counter_release before it moves on. */
u32 obj_lookup_action1(struct Actor *obj, struct Actor *partner)
{
    u32 status = lookup_slot(obj, partner);

    if (status != 0)
    {
        return status;
    }
    resolve_contact_action((struct PartnerObj *)partner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posZ / 0x100,
                           partner->part->slot != -1 ? 0x13 : 0x12);
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->targetX = 0x1E;
    obj->state = (void (*)(struct Actor *))obj_counter_release;
    return 0;
}

void obj_action_a_timer(struct Actor *obj)
{
    /* Once the pose's active flag is set, play sprite action 0xA and wait 3 ticks
       in obj_timer_effect_b before the effect goes off. */
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        obj->timer = 3;
        obj->state = (void (*)(struct Actor *))obj_timer_effect_b;
    }
}

/* State while the object hides off the map: once its stand-in child has landed (no child left),
 * moves the object to its target spot, shows the landing effect and switches to action 6 and state obj_action7_wait. */
void obj_sync_target_place(struct Actor *obj)
{
    s32 landX;
    s32 landY;

    if (obj->child == 0)
    {
        landX = obj->targetX;
        obj->posX = landX;
        obj->baseX = landX;
        landY = obj->targetY;
        obj->posY = landY;
        obj->baseY = landY;
        effect_spawn_at(0x1296, landX / 0x100, landY / 0x100 + 2, obj->baseZ / 0x100, obj);
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_action7_wait;
    }
}

/* Once the object is index 0 of its chain, plays sprite action 5 and moves on to chain_obj_spawn_child_launch. */
void obj_index_action5(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = (void (*)(struct Actor *))chain_obj_spawn_child_launch;
    }
}

/* Step handler: sets the object's param9C wait mode to 1 and switches it to the ready-wait state
 * (obj_wait_ready_action3). Returns 1 (step done). */
u32 unknown_part_steps_08064288(struct Actor *obj)
{
    obj->param9C = 1;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_action3;
    return 1;
}

/* Sets the object's wait mode (param9C) to 0 and moves it on to obj_wait_ready_action3. Returns 1 (step done). */
u32 sub_0806429C(struct Actor *obj)
{
    obj->param9C = 0;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_action3;
    return 1;
}

/* Counts down obj's wait (targetX) one frame at a time. When it runs out, the object's sub-part takes over
 * the arrival handler and its pending flag (unk6C). If the part's unkF6 is set, the object goes back to
 * obj_arc_motion_step with action 0; otherwise the sub-part stops and the object is released. */
void obj_counter_release(struct Actor *obj)
{
    s32 counter = obj->targetX - 1;

    obj->targetX = counter;
    if (counter <= 0)
    {
        struct Actor *sub = &obj->part->body;

        sub->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        sub->anim = (const u8 *)(u32)(s32)obj->anim;
        obj->anim = 0;
        if (sub->part->hp != 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_arc_motion_step;
        }
        else
        {
            obj_stop(sub);
            obj_release((struct PoolObj *)obj);
        }
    }
}

/*
 * Counts an effect's timer down while its pose flag 8 is set. When the timer runs out, plays
 * action 0xB, starts effect 0x1471 from the table, switches the end check to obj_query_effect,
 * clears slot 0x83, and moves on to obj_effect_action_c.
 */
void obj_timer_effect_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
            effect_from_table_obj(obj, 0x1471);
            obj->handler5C = (void (*)(struct Actor *))obj_query_effect;
            set_slot_value(0x83, -1);
            obj->state = (void (*)(struct Actor *))obj_effect_action_c;
        }
    }
}

/* While the object's pose has flag 8 set, plays sprite action 7 and moves it on to obj_drift_left. */
void obj_action7_wait(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_drift_left;
    }
}

/* Waits until the world is free (is_state_busy(obj) is 0), then starts the ready action (3) on the
 * object and moves its state on to obj_motion_from_owner. */
void obj_wait_ready_action3(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_motion_from_owner;
    }
}

/* Handler for an effect object's query: returns lookup_part's result. When lookup_part finds nothing
 * (0), the object switches to the 3-frame countdown state that then runs obj_countdown_then_action1. */
u32 obj_query_effect(struct Actor *obj, struct Actor *partner, u32 kind)
{
    u32 result = lookup_part(obj, partner, kind);

    if (result == 0)
    {
        obj->state = (void (*)(struct Actor *))obj_countdown_then_action1;
        obj->targetX = 0x10;
    }
    return result;
}

/* When the object's pose has flag 8 set, plays action 0xC, spawns effect 0x1485 and hands the
   object over to its timer state (3 frames) that then runs obj_query_effect. */
void obj_effect_action_c(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        effect_from_table_obj(obj, 0x1485);
        obj->handler5C = (void (*)(struct Actor *))obj_query_effect;
        obj->timer = 3;
        obj->state = (void (*)(struct Actor *))parts_obj_pose_active_timer_action_d;
    }
}

/* Drifts the object left by 2 pixels (0x200 in 8.8 fixed point) per frame. Once it is 32 pixels past
 * the left edge it jumps to x = 0x10000 and goes back to wait_for_index. */
void obj_drift_left(struct Actor *obj)
{
    s32 x;
    s32 pixel = obj->posX;

    x = pixel - 0x200;
    obj->posX = x;
    if (x < 0)
        x += 0xFF;
    pixel = x >> 8;
    if (pixel < -0x20)
    {
        obj->posX = 0x10000;
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Counts targetX down one frame per call (it holds the frames left). When it reaches zero, starts
   action 1 and sets the pose's mode to 1, then hands over to obj_pose_active_action0_ext. */
void obj_countdown_then_action1(struct Actor *obj)
{
    s32 frames = obj->targetX;

    frames--;
    obj->targetX = frames;
    if (frames <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = (void (*)(struct Actor *))obj_pose_active_action0_ext;
    }
}

/* Once the pose's animation is done, plays sprite action 0 and moves on to set_targets_from_record. */
void obj_pose_active_action0_ext(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))set_targets_from_record;
    }
}

/* While the pose's flag 8 is set, counts the object's timer down. When it reaches zero, the
   object switches to action 0xD and the obj_pose_active_action0_ext state. */
void parts_obj_pose_active_timer_action_d(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        s32 timeLeft = obj->timer;

        timeLeft--;
        obj->timer = timeLeft;
        if ((timeLeft << 16) <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_pose_active_action0_ext;
        }
    }
}
