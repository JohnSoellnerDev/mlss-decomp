#include "global.h"
#include "ram_routines.h"

struct HalfBits1_2
{
    u16 lo : 1;
    u16 bits1_2 : 2;
    u16 hi : 13;
};

struct HalfBit0
{
    u16 bit0 : 1;
    u16 hi : 15;
};

struct ActorDesc
{
    u8 filler0[0x04];
    struct ActorPose *pose;
    void *node;
    u8 order;
};

struct ChainNode
{
    struct ChainNode *next;
    s32 x;
    s32 y;
    s32 h;
};

struct Lo5Bits
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

/* gSys offsets: two 1 KiB OAM buffers, and the byte whose bit 3 picks the one being filled */
#define SYS_OAM_BUFFER 0x80
#define SYS_OAM_BANK 0x888

/* One OAM affine matrix (32 bytes): its four parameters sit in attr3 of four OAM entries. */
struct OamAffineParams
{
    u8 filler0[0x6];
    vu16 pa : 16;
    u8 filler8[0x6];
    vu16 pb : 16;
    u8 filler10[0x6];
    vu16 pc : 16;
    u8 filler18[0x6];
    vu16 pd : 16;
};

struct ActorPose
{
    u8 filler0[0x0C];
    u16 counter0C;
    u8 filler0E[0x11 - 0x0E];
    u8 flip;
    u8 flags;
};

struct ActorObj
{
    u8 filler0[0x04];
    struct ActorDesc *desc;
    struct ActorPose *pose;
    struct ChainNode *chainHead;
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
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 counter;
    u8 unk76;
    u8 flags77;
    u8 flags78;
    u8 flags79;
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

/* The part holds a nested object at +0x08 with the same layout as struct ActorObj. */
struct ActorPart
{
    u8 filler0[0x08];
    struct ActorObj sub8;
    u8 filler0BC[0xD8 - 0xBC];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
    u8 filler0EE[0xF6 - 0xEE];
    s16 unkF6;
};

static inline void set_rebuild_flag(struct ActorObj *obj)
{
    u8 *flags = &obj->flags79;

    *flags = *flags | 0x20;
}

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Flags79Bit0
{
    u8 bit0 : 1;
    u8 unk1 : 7;
};

struct ActionBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct PoseBits12
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

/* The child takes over bits 5 and 6 of the flag byte at +0x7F of its part. */
static inline void copy_part_flags(struct ActorObj *child, struct ActorPart *part)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)&part->sub8)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)&part->sub8)->bit5;
}

void sprite_set_action(struct ActorObj *obj, u32 action, u32 arg, u32 extra);
void sound_stop_song(u32 song);
void wait_for_index(struct ActorObj *obj);
u32 is_state_busy(struct ActorObj *obj);
u32 partner_link_update(struct ActorObj *obj, struct ActorObj *partner, u32 mode);
void obj_wait_ready_action2_next(struct ActorObj *obj);
void obj_action3_place_sprite(struct ActorObj *obj);
void obj_begin_move_fixed_x(struct ActorObj *obj);
void obj_notify_action5_or_7(struct ActorObj *obj);
void obj_timer_action6_or_8(struct ActorObj *obj);
void obj_begin_linked_wait(struct ActorObj *obj);
void obj_timer_action_a_idle(struct ActorObj *obj);
void obj_release(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_list_push_arg(struct ActorObj *obj, u32 arg);
void obj_chain_cull(struct ActorObj *obj);
void chain_link_end(struct ActorObj *obj);
void chain_link_step(struct ActorObj *obj);
extern u8 gSys[];
void offset_three_words_camera(s32 *x, s32 *y, s32 *h, u32 mode);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
void set_slot_value(u32 id, s32 value);
void start_motion(struct ActorObj *obj);
u32 lookup_slot(struct ActorObj *obj, struct ActorObj *partner);
void resolve_contact_action(struct ActorObj *owner, struct ActorObj *obj, u32 a, u32 b, u32 code);
struct ChainNode *sprite_node_alloc(s32 x, s32 y, s32 h);
struct ActorDesc *sprite_node_take(void);
void obj_chain_wait(struct ActorObj *obj);
extern u8 *gWorld;

/* Counts the object's wait timer up. Past 15 it spawns effect 0xED2 at the object's
   base and starts the count again. Object 0 also stops song 0x81, sets the timer to 8
   and moves to obj_timer_action_a_idle. */
void obj_wait_timer_sprite_notify(struct ActorObj *obj)
{
    s32 timer = obj->timer;

    timer++;
    obj->timer = timer;
    if ((s16)timer > 15)
    {
        effect_spawn_at(0xED2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->timer = 0;
    }
    if (obj->index == 0)
    {
        sound_stop_song(0x81);
        obj->timer = 8;
        obj->state = obj_timer_action_a_idle;
    }
}

/* Links obj to a slot through partner. If lookup_slot already finds one, that result is returned.
   Otherwise the song 0x81 is stopped and the contact action is resolved (0x13 when partner's part
   has a slot, 0x12 when it doesn't). obj then waits for its index and 0 is returned. */
u32 obj_try_link_slot(struct ActorObj *obj, struct ActorObj *partner)
{
    u32 found = lookup_slot(obj, partner);

    if (found != 0)
    {
        return found;
    }
    sound_stop_song(0x81);
    resolve_contact_action(partner, obj, obj->posX / 0x100, obj->posH / 0x100,
                           partner->part->slot != -1 ? 0x13 : 0x12);
    obj->state = wait_for_index;
    return 0;
}

/* Releases the link to partner while the object is idle: stops song 0x81, clears the link (mode 0xFF)
 * and goes back to wait_for_index. Returns 0. */
u32 obj_release_link_idle(struct ActorObj *obj, struct ActorObj *partner)
{
    sound_stop_song(0x81);
    partner_link_update(obj, partner, 0xFF);
    obj->state = wait_for_index;
    return 0;
}

/* Counts obj->timer down one frame. When it runs out, obj plays action 0xA and goes back to
 * wait_for_index. */
void obj_timer_action_a_idle(struct ActorObj *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Sets param9C to 0 when the owner part has no link slot (slot == -1), otherwise to 1, then waits
 * for the action-2 ready state in obj_wait_ready_action2_next. Always returns 1. */
u32 obj_param_from_slot_c(struct ActorObj *obj)
{
    if (obj->owner->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_wait_ready_action2_next;
    return 1;
}

/* Waits until no state is busy (is_state_busy), then starts sprite action 2 (the ready pose) and moves
 * on to obj_action3_place_sprite. */
void obj_wait_ready_action2_next(struct ActorObj *obj)
{
    if (is_state_busy(obj) == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_action3_place_sprite;
    }
}

/* Places the sprite once the object's pose is ready (flag 8): spawns the placement effect at its base,
 * plays sprite action 3, hands the object to obj_begin_move_fixed_x, and clears slot 0x127. */
void obj_action3_place_sprite(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        effect_spawn_at(0xE92, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        sprite_set_action(obj, 3, 0, 0);
        obj->state = obj_begin_move_fixed_x;
        set_slot_value(0x127, -1);
    }
}

/* Starts a move to a fixed X target when the object's pose has flag 8:
 * sets the target (X 0x6800, Y from paramA0, height from baseH), starts the
 * motion and sprite action 4, and hands the object to obj_notify_action5_or_7. */
void obj_begin_move_fixed_x(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        obj->targetX = 0x6800;
        obj->targetY = obj->paramA0 << 8;
        obj->targetH = obj->baseH;
        set_rebuild_flag(obj);
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 4, 0, 0);
        obj->state = obj_notify_action5_or_7;
        set_slot_value(0x81, -1);
    }
}

/* Runs when the fixed-X move ends for the first object: stops song 0x81, plays sprite action 5 (or 7
   when param9C is set), and waits 4 frames in obj_timer_action6_or_8. */
void obj_notify_action5_or_7(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x81);
        if (obj->param9C == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 7, 0, 0);
        }
        obj->timer = 4;
        obj->state = obj_timer_action6_or_8;
    }
}

/* While the pose has flag 8, counts the object's timer down. When it runs below zero, plays action 6
 * (or action 8 when param9C is set) and moves the object on to obj_begin_linked_wait. */
void obj_timer_action6_or_8(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) < 0)
        {
            if (obj->param9C == 0)
            {
                sprite_set_action(obj, 6, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 8, 0, 0);
            }
            obj->state = obj_begin_linked_wait;
        }
    }
}

/* When the actor's pose has flag 8, starts its chain: plays action 0xC, spawns the chain-link child
   (kind 0x40D9) with the actor's owner and params, gives it 11 link nodes, follows the owner part's
   target, and waits for the chain to finish. */
void obj_begin_chain(struct ActorObj *obj)
{
    struct ActorObj *child;
    struct ChainNode *node;
    struct ChainNode **nextLink;
    struct ActorPart *ownerPart;
    s32 i;

    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0xC, 0, 0);
        child = obj_spawn(obj->part, 0x40D9, obj->posX / 0x100 - 8, obj->posY / 0x100,
                          obj->posH / 0x100 + 0x18, ((u32)obj->pose->flip << 25) >> 31, 1);
        obj->child = child;
        child->dx = 0;
        ((struct HalfBit0 *)&child->flags79)->bit0 = 1;
        child->targetX = child->baseX;
        child->targetY = child->baseY;
        child->targetH = child->baseH;
        child->tag = 0;
        ((struct HalfBits1_2 *)&child->unk76)->bits1_2 = 3;
        child->owner = obj->owner;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        nextLink = &child->chainHead;
        child->desc = sprite_node_take();
        child->desc->pose = child->pose;
        child->desc->node = nextLink;
        ((struct Lo5Bits *)&child->desc->order)->lo5 = ((struct Lo5Bits *)((u8 *)gWorld + 7))->lo5--;
        for (i = 0; i < 11; i++)
        {
            node = sprite_node_alloc(child->posX, child->posY, child->posH);
            *nextLink = node;
            nextLink = &node->next;
        }
        *nextLink = 0;
        child->state = chain_link_step;
        ownerPart = obj->owner->part;
        obj->targetX = ownerPart->targetX;
        obj->targetY = ownerPart->targetY;
        obj->targetH = ownerPart->targetH;
        set_slot_value(0x10B, -1);
        obj->state = obj_chain_wait;
    }
}

/* The OAM affine matrix of the chain's object, in the OAM buffer being filled: bit 3 of the bank
   byte picks the buffer, and the low 5 bits of desc->order pick one of 32 matrices. */
static inline struct OamAffineParams *chain_oam_matrix(struct ActorObj *obj)
{
    u8 *sys = gSys;
    u32 bankOffset = (((u32)*(sys + SYS_OAM_BANK) << 28) >> 31) << 10;
    u32 matrixOffset = ((u32)obj->desc->order << 27) >> 22;
    u8 *oamBuffer = sys + SYS_OAM_BUFFER;

    return (struct OamAffineParams *)(bankOffset + (matrixOffset + (u32)oamBuffer));
}

/* Aims the object's chain: from its target towards its child (or its part's target when it has no
 * child), sets the direction of the chain's OAM affine matrix and the part's dx/dy, and spaces the
 * chain's nodes evenly along the way. Without a child the spacing is set by obj->dx (how far the chain
 * has grown). Returns the chain's length metric, which chain_link_step compares with its growth. */
s32 chain_metric(struct ActorObj *obj)
{
    struct ActorObj *partObj;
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

    partObj = &obj->part->sub8;
    fromX = obj->targetX / 0x100;
    fromY = obj->targetY / 0x100;
    fromH = obj->targetH / 0x100;
    if (obj->child != NULL)
    {
        toX = obj->child->baseX / 0x100;
        toY = obj->child->baseY / 0x100;
        toH = obj->child->baseH / 0x100;
    }
    else
    {
        toX = obj->part->sub8.targetX / 0x100;
        toY = obj->part->sub8.targetY / 0x100;
        toH = obj->part->sub8.targetH / 0x100;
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
    startH = obj->targetH;
    if (obj->child != NULL)
    {
        s32 endX = obj->child->baseX;
        s32 endY = obj->child->baseY;
        s32 endH = obj->child->baseH;
        s32 ofsX = endX - startX;
        s32 ofsY = endY - startY;
        s32 ofsH = endH - startH;

        for (node = (struct ChainNode *)&obj->chainHead, weight = 1; node != NULL; node = node->next, weight += 2)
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
        s32 endH = partObj->targetH;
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
        for (node = (struct ChainNode *)&obj->chainHead, weight = 1; node != NULL; node = node->next, weight += 2)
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
void chain_link_step(struct ActorObj *obj)
{
    struct ActorPart *part;
    struct ActorObj *partObj;
    struct ActorObj *child;
    s32 metric;

    obj->dx += 0x280;
    metric = chain_metric(obj);
    if (((s16)obj->dx << 1) < metric)
        return;
    part = obj->part;
    partObj = &part->sub8;
    child = obj_spawn(part, 0x40D9, part->sub8.targetX / 0x100, part->sub8.targetY / 0x100,
                      part->sub8.targetH / 0x100, 0, 1);
    sprite_set_action(child, 1, 0, 0);
    child->tag = 0xFF;
    ((struct Flags79Bit0 *)&child->flags79)->bit0 = 1;
    ((struct ActionBits *)&child->unk76)->mode = 3;
    child->owner = partObj->owner;
    child->unk6C = partObj->unk6C;
    obj_list_push_arg(child, 0);
    copy_part_flags(child, part);
    ((struct PoseBits12 *)&child->pose->flags)->mode = 0;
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
void chain_link_end(struct ActorObj *obj)
{
    u8 *matrix;
    s32 cosScaled;
    s32 sinScaled;

    chain_metric(obj);
    obj->timer--;
    if ((s16)obj->timer <= 0x12)
    {
        cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->sub8.dx * 18, (s16)obj->timer);
        sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->sub8.dy * 18, (s16)obj->timer);
                  matrix = (u8 *)chain_oam_matrix(obj);
          ((struct OamAffineParams *)matrix)->pa = cosScaled;
        ((struct OamAffineParams *)matrix)->pb = sinScaled;
        ((struct OamAffineParams *)matrix)->pc = -sinScaled;
        ((struct OamAffineParams *)matrix)->pd = cosScaled;
        if ((s16)obj->timer == 1)
        {
            obj->part->sub8.timer = 0;
            obj_release(obj);
        }
    }
}
